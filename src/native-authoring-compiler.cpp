// SPDX-License-Identifier: GPL-3.0-or-later
#include "native-authoring-compiler.hpp"
#include "texture-set-export.hpp"
#include "dome/source-paint-bake.hpp"
#include "source-paint-export.hpp"
#include "source-paint-pairing.hpp"
#include "source-paint-physical.hpp"
#include "emission-authority.hpp"
#include "gltf-document.hpp"
#include "raw-source-emission.hpp"
#include "emission-paint-access.hpp"
#include "emission-raster-device.hpp"
#include "paint-emission-sample.hpp"
#include "native-paint-sampling.hpp"
#include "native-grid-composite-work.hpp"
#include "native-paint-export-policy.hpp"
#include "canonical-paint-export-policy.hpp"
#include "native-paint-frame-export-policy.hpp"
#include <cstring>
#include <tuple>
#include "dome/color-paint-sampling.hpp"
#include "dome/brush.hpp"
#include <cmath>
#include <set>
#include <algorithm>
#include <map>
#include <numeric>
namespace dome::detail {
namespace {
bool physical_object(const SculptObject &o) {
  return hdr_emission(o.material.emissive)||(o.painted&&o.painted->has_physical_emission())||
    (o.material_bindings&&physical_emission(*o.material_bindings));
}
bool native_physical(const SculptObject &o) {
  return !o.texture_sets&&physical_object(o)&&(!o.mesh_active||(o.painted&&
    !o.painted->source_sampling_prepared()&&
    !prepared_original_bake(o.painted.get(),o.material_bindings.get(),o.appearance.get())&&
    o.painted->surface_diagnostics().policy!=PaintUvPolicy::SourceAuthored));
}
bool compile_baked_source(const SculptObject &object) {
  return !object.texture_sets&&object.mesh_active&&object.painted&&
      ((object.painted->source_sampling_prepared()&&object.painted->baked()&&physical_object(object))||
       prepared_original_bake(object.painted.get(),object.material_bindings.get(),object.appearance.get()));
}
struct NativeExtractionCost {size_t bytes=0,samples=0,raster=0;};
NativeExtractionCost native_extraction_cost(const Scene &scene,const SourceUvBakeOptions &policy,
    const std::function<bool()> &cancelled) {
  NativeExtractionCost cost;
  if(!policy.max_vertices||policy.max_vertices>2'000'000||
     !policy.max_triangles||policy.max_triangles>2'000'000)
    throw std::length_error("Native physical geometry budget is outside its supported range");
  auto charge=[](size_t &total,size_t n,size_t unit,size_t cap,const char *message){
    if(total>cap||n>(cap-total)/unit)throw std::length_error(message);total+=n*unit;};
  for(const auto &o:scene.objects())if(o.visible&&!o.texture_sets&&o.mesh_active&&(native_physical(o)||(o.material_bindings&&o.material_bindings->native_paint_sampling))){
    if(cancelled&&cancelled())throw std::runtime_error("Native physical extraction cancelled");
    const auto &p=*o.painted;
    if(p.mesh().positions.size()>policy.max_vertices||p.mesh().indices.size()/3>policy.max_triangles)
      throw std::length_error("Native physical geometry budget exceeded before extraction");
    const auto r=p.resolution();const size_t grid=size_t(r)*r;
    if(policy.resolution&&(policy.resolution<64||policy.resolution>2048||(policy.resolution&(policy.resolution-1))))
      throw std::invalid_argument("Native physical finite resolution must be a power of two in64..2048");
    auto bytes=[&](size_t n,size_t unit){charge(cost.bytes,n,unit,policy.max_working_bytes,"Native physical extraction exceeds working budget before allocation");};
    bytes(1,sizeof(PaintedMesh)+sizeof(TextureMaps)+sizeof(SourceMaterialBindings)+4096);
    if(o.material_bindings&&o.material_bindings->native_paint_sampling){
      const auto working=o.material_bindings->native_paint_frames
        ?native_paint_frame_export_working_bytes(o,policy.max_working_bytes-cost.bytes,cancelled)
        :native_paint_export_working_bytes(p.mesh(),o.deformation.get(),retains_mtoon_sampling(o.material_bindings.get()));
      bytes(working,1);
    }else if(o.material_bindings&&o.material_bindings->canonical_paint_sampling){
      bytes(canonical_paint_export_working_bytes(o,policy.max_working_bytes-cost.bytes,cancelled),1);
    }
    const auto maps=p.source_maps();
    auto pixels=[&](std::initializer_list<const PaintSourceTexture*> roles){uint32_t w=r,h=r;
      for(auto role:roles)if(role&&role->image){w=std::max(w,role->image->width);h=std::max(h,role->image->height);}
      const size_t n=size_t(w)*h;if(n>policy.max_image_pixels||n>16*1024*1024)throw std::length_error("Native physical composite image exceeds pixel budget before allocation");return n;};
    const PaintSourceMaps empty;const auto &m=maps?*maps:empty;
    const size_t color=pixels({&m.color}),orm=pixels({&m.metal_rough,&m.occlusion}),emission=pixels({&m.emission});
    const bool physical=native_physical(o);
    const bool native_grid=o.material_bindings&&o.material_bindings->native_paint_sampling&&
        !retains_mtoon_sampling(o.material_bindings.get())&&
        (!physical||(!maps&&!p.color_projection()&&!p.normal_projection()&&
                    (!p.baked()||!p.baked()->normal_field)&&
                    p.surface_diagnostics().policy==PaintUvPolicy::Strict));
    // Colour/emission coverage are conservatively charged at full extent;
    // the compositor may use a singleton when no corresponding coverage exists.
    bytes(color,8);bytes(orm,4);bytes(emission,8);
    if(p.color_projection())bytes(color,4);
    if(p.normal_projection()||(p.baked()&&p.baked()->normal_field))bytes(grid,8);
    else if(p.baked()&&!p.baked()->maps.normal.rgba.empty())bytes(grid,12);
    if(p.baked()&&!p.baked()->maps.mtoon_normal.rgba.empty())bytes(grid,4);
    for(const auto &layer:p.layers()){
      bytes(layer.tiles.capacity()+layer.pbr_tiles.capacity()+layer.emission_tiles.capacity(),sizeof(void*)*2);
      bytes(layer.name.capacity()+1,1);
      for(const auto &tile:layer.tiles)if(tile&&std::any_of(tile->pixels.begin(),tile->pixels.end(),[](const auto &q){return q.data[6]||q.data[7]||q.data[8]||q.data[12];}))bytes(1,sizeof(PaintTile));
    }
    if(physical&&p.baked()&&p.baked()->emission_field){
      // without_emission owns a new byte Bake. The original FLOAT field remains
      // in the validated Scene and is never copied into this temporary.
      bytes(p.baked()->storage_bytes()-p.baked()->emission_field->storage_bytes(),1);
      bytes(grid,4);
    }
    if(native_grid){
      bytes(grid/(PaintTile::size*PaintTile::size),sizeof(uint16_t));
      cost.samples+=native_grid_composite_work(
          p,physical?NativeGridComposite::WithoutEmission:NativeGridComposite::Full,
          policy.max_sample_operations-cost.samples,cancelled);
    }else{
      const size_t per_pixel=16+8*p.layers().size();
      charge(cost.samples,color+orm+emission,per_pixel,policy.max_sample_operations,"Native nonemission compilation exceeds cumulative sample budget");
    }
    charge(cost.raster,color+orm+emission,1,policy.max_raster_samples,"Native nonemission compilation exceeds cumulative raster budget");
  }
  return cost;
}
size_t texture_bytes(const TextureMaps &maps) {
  size_t n=sizeof(TextureMaps);
  for(const auto *image:{&maps.color,&maps.pbr_color,&maps.metal_rough,&maps.emission,&maps.normal,&maps.mtoon_normal,&maps.color_coverage,&maps.emission_coverage,&maps.baked_normal,&maps.baked_coverage}){
    if(image->rgba.size()>SIZE_MAX-n)throw std::length_error("Native physical texture storage overflow");n+=image->rgba.size();}
  return n;
}
// Compilation changes only this temporary view's current emission. Complete
// original float planes and every historical material remain in the capture.
void omit_current_emission(SculptObject &o) {
  if(o.painted&&o.painted->has_physical_emission())
    o.painted=EmissionExportAccess::without_emission(*o.painted);
  o.material.emissive={};
  if(o.material_bindings){auto binding=std::make_shared<SourceMaterialBindings>(*o.material_bindings);
    binding->physical_emission.reset();if(!binding->native_paint_sampling)binding->native_reference.emission={};
    o.material_bindings=std::move(binding);}
}
struct NativePhysicalField {
  NativeAuthoringEmission emission;
  size_t images=0,memory=0,samples=0,raster=0;
};
NativePhysicalField native_physical_field(const SculptObject &o,
    const SourceUvBakeOptions &policy,const std::function<bool()> &cancelled) {
  auto stop=[&]{if(cancelled&&cancelled())throw std::runtime_error("Native physical compilation cancelled");};
  stop();NativePhysicalField out;out.emission.object=o.id;out.emission.unlit=o.material.unlit;
  auto background=o.material.emissive;
  if(o.material_bindings&&o.material_bindings->physical_emission)
    background=*o.material_bindings->physical_emission;
  if(!o.mesh_active){
    out.emission.strength=std::max({1.f,background[0],background[1],background[2]});
    for(size_t k=0;k<3;++k){out.emission.factor[k]=background[k]/out.emission.strength;
      const double error=std::abs(double(background[k])-double(out.emission.factor[k])*out.emission.strength);
      out.emission.maximum_absolute_error=std::max(out.emission.maximum_absolute_error,error);
      if(background[k]>0)out.emission.maximum_relative_error=std::max(out.emission.maximum_relative_error,error/background[k]);}
    return out;
  }
  if(!o.painted)throw std::invalid_argument("Native physical view requires its actual paint owner");
  const auto &paint=*o.painted;
  if(paint.paint_sampling_domain()) {
    const auto binding=o.material_bindings;
    const auto colors=binding?binding->color_preparation:nullptr;
    const auto native=binding?binding->native_paint_sampling:nullptr;
    const auto canonical=binding?binding->canonical_paint_sampling:nullptr;
    if(!paint.valid_paint_sampling_attachment()||
       int(bool(native))+int(bool(canonical))+int(bool(colors&&colors->paint_sampling))!=1)
      throw std::invalid_argument("Native physical paint lost its independently authenticated sampling domain");
    PaintSamplingLimits limits;limits.cancelled=cancelled;
    if(native)native->validate_current(paint,limits);
    else if(canonical){canonical->validate_binding(*binding,true);canonical->validate_current(paint,limits);}
    else {if(!colors->paint_sampling->matches_current(paint))throw std::invalid_argument("Native physical paint borrowed another current owner");colors->paint_sampling->validate_current(paint.mesh(),cancelled);}
  }
  const auto maps=paint.source_maps();
  // A retained paint basis is not an original-image UV certificate. Its source
  // emission image needs an actual face/barycentric adapter before admission.
  if(maps&&maps->emission.image&&(paint.paint_sampling_domain()||maps->emission.texcoord!=0))
    throw std::invalid_argument("Native physical source emission requires its actual paint/source coordinate adapter");
  uint32_t r=policy.resolution?policy.resolution:paint.resolution();
  if(policy.resolution&&(r<64||r>2048||(r&(r-1))))
    throw std::invalid_argument("Native physical finite resolution must be a power of two in64..2048");
  if(!policy.resolution&&maps&&maps->emission.image){const auto largest=std::max(maps->emission.image->width,maps->emission.image->height);
    while(r<largest){if(r>2048)throw std::length_error("Native physical source image requires an explicit bounded finite resolution");r*=2;}}
  const size_t pixels=size_t(r)*r;
  // The finite emission image evaluates four taps of the three emissive
  // roles and encodes RGB once. The color/ORM compositors run separately.
  const PaintEmissionSampler sampler(paint,cancelled);
  const auto work_per_pixel=sampler.work_per_sample();
  if(pixels>policy.max_image_pixels||pixels>policy.max_output_bytes/4||
     sampler.index_work()>policy.max_sample_operations||
     pixels>(policy.max_sample_operations-sampler.index_work())/work_per_pixel||
     pixels>policy.max_raster_samples)
    throw std::length_error("Native physical field exceeds cumulative sample/image budget");
  // Only derived RGB radiance and RGBA fallback are staged. Existing sparse
  // layers, Bake and padding stay borrowed from the authenticated Scene.
  if(pixels>policy.max_working_bytes/(sizeof(std::array<float,3>)+4))
    throw std::length_error("Native physical field exceeds working budget before allocation");
  // A constant background plus independently linear paint coefficients is a
  // bilinear field in the retained grid. Integer upsampling must preserve its
  // original texel-centre breakpoints instead of introducing a second blur.
  const bool sampled_background=maps&&maps->emission.image&&
    !(o.material_bindings&&o.material_bindings->physical_emission);
  if(!sampled_background&&r>paint.resolution()&&r%paint.resolution()==0){
    const float offset=-float(r/paint.resolution()-1)/(2*r);
    out.emission.texture_offset={offset,offset};
  }
  std::vector<EmissionRasterDevice::Radiance> radiance;
  const auto *source_map=sampled_background?&maps->emission:nullptr;
  if(compute_backend()!="CPU"){
    const auto axis_bytes=r*(sizeof(SourceTextureAxis)+(sampled_background?2*sizeof(paint_compute::SourceTerms):0));
    if(axis_bytes+emission_raster_staging_bytes(paint)>policy.max_working_bytes)
      throw std::length_error("Native physical GPU staging exceeds working budget before allocation");
    auto device=create_finite_emission_raster_device(paint,source_map,background,r,
                                                    out.emission.texture_offset[0],cancelled);
    radiance.resize(pixels);
    device->read_finite(0,radiance,cancelled);
  }else{
    // Explicit headless numerical reference build.
    radiance.resize(pixels);
    for(size_t at=0;at<pixels;++at){if((at&1023)==0)stop();
      const float u=(float(at%r)+.5f)/r-out.emission.texture_offset[0],
                  v=(float(at/r)+.5f)/r-out.emission.texture_offset[1];
      const auto overlay=sampler.sample(u,v);
      const auto source=source_map?sample_source_texture(*source_map,u,v,true):std::array<float,4>{1,1,1,1};
      for(size_t k=0;k<3;++k){
        const double value=double(background[k])*source[k]*(1-overlay.coverage)+overlay.legacy[k]+overlay.absolute[k];
        if(!std::isfinite(value)||value<0||value>30000)throw std::invalid_argument("Native physical radiance is outside its finite range");
        radiance[at][k]=float(value);
      }
    }
  }
  std::array<float,3> peak{};
  for(size_t at=0;at<pixels;++at){if((at&1023)==0)stop();
    for(size_t k=0;k<3;++k)peak[k]=std::max(peak[k],radiance[at][k]);}
  auto linear=[](float v){return v<=.04045f?v/12.92f:std::pow((v+.055f)/1.055f,2.4f);};
  auto srgb=[](float v){return v<=.0031308f?v*12.92f:1.055f*std::pow(v,1/2.4f)-.055f;};
  auto &entry=out.emission;entry.strength=std::max({1.f,peak[0],peak[1],peak[2]});
  for(size_t k=0;k<3;++k)entry.factor[k]=peak[k]/entry.strength;
  entry.image={r,r,std::vector<uint8_t>(pixels*4)};
  for(size_t at=0;at<pixels;++at){if((at&1023)==0)stop();
    for(size_t k=0;k<3;++k){const float actual=radiance[at][k];
      const auto q=uint8_t(std::clamp(std::lround(srgb(peak[k]>0?actual/peak[k]:0)*255),0l,255l));
      entry.image.rgba[at*4+k]=q;const double restored=double(linear(q/255.f))*entry.factor[k]*entry.strength;
      const double error=std::abs(double(actual)-restored);
      entry.maximum_absolute_error=std::max(entry.maximum_absolute_error,error);
      if(actual>0){entry.maximum_relative_error=std::max(entry.maximum_relative_error,error/actual);
        if(restored==0)++entry.erased_nonzero_samples;if(entry.unlit)++entry.unlit_ignored_samples;}}
    entry.image.rgba[at*4+3]=255;
  }
  out.images=pixels*4;out.memory=out.images;out.samples=pixels*work_per_pixel+sampler.index_work();out.raster=pixels;
  stop();return out;
}
}
bool native_paint_compiled_emission(const NativeAuthoringCapture &capture,const ObjectSurface &surface,
    const std::function<bool()> &cancelled){
  auto stop=[&]{if(cancelled&&cancelled())throw std::runtime_error("Native paint emitted-view replay cancelled");};stop();
  const auto &object=capture.scene().object(surface.id);const auto binding=object.material_bindings;
  const auto owner=binding?binding->native_paint_sampling:nullptr;
  const auto canonical=binding?binding->canonical_paint_sampling:nullptr;
  if((!owner&&!canonical)||!native_physical(object))return false;
  const auto original=std::find_if(capture.originals().begin(),capture.originals().end(),[&](const auto &s){return s.id==surface.id;});
  auto fail=[] {throw std::invalid_argument("Native emission view differs from its exact captured paint authority");};
  if(original==capture.originals().end()||!object.painted||bool(owner)==bool(canonical)||
     (owner&&!owner->valid_owner(owner))||(canonical&&!canonical->valid_owner(canonical)))fail();
  auto same_owner=[](const auto &a,const auto &b){return a==b&&!a.owner_before(b)&&!b.owner_before(a);};
  auto material=[](const Material &m){return std::tie(m.name,m.color,m.metallic,m.roughness,m.toon,m.double_sided,m.alpha,m.alpha_cutoff,m.unlit);};
  if(surface.name!=original->name||material(surface.material)!=material(original->material)||surface.material.emissive!=std::array<float,3>{}||
      !same_owner(surface.material_bindings,original->material_bindings)||!same_owner(surface.textures,original->textures)||
      !same_owner(surface.appearance,original->appearance)||!same_owner(surface.deformation,original->deformation)||
      !same_owner(surface.paint_sampling_attachment,original->paint_sampling_attachment)||!same_owner(surface.normal_preview_proof,original->normal_preview_proof)||
      !same_owner(surface.polygon_colors,original->polygon_colors)||!same_owner(surface.rig_source,original->rig_source)||!same_owner(surface.affine_edit,original->affine_edit)||
      surface.source_dormant||surface.world_matrix().float_matrix()!=original->world_matrix().float_matrix())fail();
  auto same=[](const auto &a,const auto &b){return a.size()==b.size()&&(a.empty()||!std::memcmp(a.data(),b.data(),a.size()*sizeof(a.front())));};
  const auto &mesh=surface.mesh,&expected=original->mesh;
  if(!same(mesh.positions,expected.positions)||!same(mesh.normals,expected.normals)||!same(mesh.uv,expected.uv)||mesh.indices!=expected.indices||mesh.uv_pins!=expected.uv_pins||mesh.uv_seams!=expected.uv_seams||!same(surface.paint_corner_coordinates,original->paint_corner_coordinates))fail();
  PaintSamplingLimits limits;limits.cancelled=cancelled;
  if(canonical){
    canonical->validate_binding(*binding,true);canonical->validate_current(*object.painted,limits);
    const auto &attachment=canonical->attachment();
    if(!same_owner(surface.paint_sampling_attachment,attachment)||
       surface.paint_corner_coordinates!=attachment->domain()->corner_coordinates(mesh,limits))fail();
  }else{owner->validate_current(*object.painted,limits);owner->validate_mesh(mesh,limits);}
  if(!surface.textures||surface.textures->overlay||surface.textures->source_maps||surface.textures->normal_projection||
     !same_owner(surface.textures->color_projection,object.painted->color_projection())||
     bool(surface.textures->baked_base)!=bool(object.painted->baked()))fail();
  stop();return true;
}
std::vector<ObjectSurface> native_authoring_surfaces(const Scene &scene,
    const std::function<bool()> &cancelled,const SourceUvBakeOptions &policy) {
  native_extraction_cost(scene,policy,cancelled);
  // The capture owns the immutable snapshot. Only explicitly replaced metadata
  // is copied; read-only mesh/Volume/paint owners remain shared.
  auto detached=scene;
  bool sets=false;
  for(const auto &original:scene.objects()){
    if(cancelled&&cancelled())throw std::runtime_error("Native physical surface extraction cancelled");
    sets|=original.visible&&bool(original.texture_sets);
    if(original.visible&&native_physical(original))omit_current_emission(detached.object(original.id));
  }
  auto surfaces=sets?detached.preview_surface_bundles(cancelled,{}):detached.preview_surfaces(cancelled);
  for(auto &surface:surfaces){const auto &original=scene.object(surface.id);
    surface.retopo_mtoon_export=RetopoMToonExport::capture(original,cancelled);
    if(native_physical(original)){
      if(surface.mesh.positions.size()>policy.max_vertices||surface.mesh.indices.size()/3>policy.max_triangles)
        throw std::length_error("Native physical extracted geometry exceeds its budget");
      surface.material=original.material;surface.material_bindings=original.material_bindings;
      // The temporary's normal proof is paired with its temporary binding.
      // Export replays the actual normal recipe; it must not advertise this
      // preview-only proof under the restored original binding identity.
      surface.normal_preview_proof.reset();}}
  return surfaces;
}
NativeAuthoringCompilation compile_native_authoring(
    const NativeAuthoringCapture &capture, const SourceUvBakeOptions &policy,
    size_t output_limit, const std::function<bool()> &cancelled) {
  const auto stop = [first=cancelled,second=policy.cancelled] {
    return (first && first()) || (second && second());
  };
  auto check = [&] {
    if (stop()) throw std::runtime_error("Native authoring compilation cancelled");
  };
  check();
  if(!policy.max_working_bytes||policy.max_working_bytes>512*1024*1024)
    throw std::invalid_argument("Invalid native authoring working budget");
  size_t raw_proof_peak=0;
  size_t fixed = sizeof(Scene) + sizeof(NativeAuthoringCompilation);
  auto reserve = [&](size_t count, size_t unit) {
    if (fixed > policy.max_working_bytes ||
        count > (policy.max_working_bytes-fixed)/unit)
      throw std::length_error("Native authoring geometry staging exceeds working budget");
    fixed += count*unit;
  };
  reserve(capture.originals().size(),sizeof(ObjectSurface));
  reserve(capture.scene().objects().size(),sizeof(SculptObject));
  reserve(capture.scene().groups().size(),sizeof(SceneGroup));
  auto physical=[](const SculptObject &o){return hdr_emission(o.material.emissive)||
      (o.painted&&o.painted->has_physical_emission())||
      (o.material_bindings&&physical_emission(*o.material_bindings));};
  bool painted = false;size_t emission_fields=0;
  for (const auto &surface : capture.originals()) {
    check();
    const auto &mesh = surface.mesh;
    const auto &object = capture.scene().object(surface.id);
    if(surface.texture_set_surface){
      TextureSetLimits limits;limits.cancelled=stop;
      if(fixed>=policy.max_working_bytes)throw std::length_error("Native texture-set export working budget exhausted");
      limits.maximum_bytes=std::min(limits.maximum_bytes,policy.max_working_bytes-fixed);
      reserve(texture_set_export_working_bound(surface,limits,true,true),1);continue;
    }
    if(native_physical(object)&&(mesh.positions.size()>policy.max_vertices||mesh.indices.size()/3>policy.max_triangles))
      throw std::length_error("Native physical captured geometry exceeds its budget before staging");
    reserve(mesh.positions.size()+mesh.normals.size(),sizeof(Vec3));
    reserve(mesh.uv.size(),sizeof(std::array<float,2>));
    reserve(mesh.indices.size(),sizeof(uint32_t));
    reserve(mesh.uv_pins.size()+mesh.uv_seams.size(),sizeof(uint8_t));
    reserve(surface.name.size()+1,sizeof(char));
    reserve(surface.groups.size(),sizeof(SceneGroup));
    for(const auto &group:surface.groups)reserve(group.name.size()+1,sizeof(char));
    if(compile_baked_source(object)&&!object.painted->source_sampling_prepared()){
      painted=true;
      ++emission_fields;
      if(surface.textures)reserve(texture_bytes(*surface.textures),1);
      reserve(mesh.positions.size()+mesh.normals.size(),sizeof(Vec3));
      reserve(mesh.uv.size(),sizeof(std::array<float,2>));reserve(mesh.indices.size(),sizeof(uint32_t));
    }else if(native_physical(object)){
      ++emission_fields;painted=true;
      if(surface.textures)reserve(texture_bytes(*surface.textures),1);
      // The final emitted mesh is a distinct copy of the captured geometry.
      reserve(mesh.positions.size()+mesh.normals.size(),sizeof(Vec3));
      reserve(mesh.uv.size(),sizeof(std::array<float,2>));reserve(mesh.indices.size(),sizeof(uint32_t));
    }
    else if(physical(object)&&(!object.painted||!object.painted->source_sampling_prepared())) {
      if(object.appearance){const auto scratch=raw_emission_proof_bytes(*object.appearance,stop);
        if(scratch>policy.max_working_bytes-fixed)throw std::length_error("Raw source material proof exceeds available working budget");
        raw_proof_peak=std::max(raw_proof_peak,scratch);}
      if(!raw_source_emission(capture,surface,stop))
        throw std::invalid_argument("Physical editable export requires its actual original-source sampling adapter");
      reserve(1,sizeof(TextureMaps)+64+256);
    }
    if (object.painted && object.painted->source_sampling_prepared()) {
      const auto &maps = surface.textures;
      if (!maps || !maps->overlay || !object.painted->valid_source_sampling_attachment())
        throw std::invalid_argument("Native authoring lost its original source paint owner");
      painted |= !maps->overlay->empty()||physical(object);
      if(physical(object)&&!native_physical(object))++emission_fields;
    }
  }
  reserve(raw_proof_peak,1); // Keep the single proof peak available during writer replay.
  reserve(emission_fields,sizeof(NativeAuthoringEmission));
  NativeAuthoringCompilation result;result.emission.reserve(emission_fields);
  const auto set_preview_budget=[&](size_t retained_memory,size_t samples){
    auto &budget=result.texture_set_preview;
    budget.maximum_bytes=std::min(budget.maximum_bytes,policy.max_working_bytes-fixed-retained_memory);
    budget.maximum_work=std::min(budget.maximum_work,policy.max_sample_operations-
        std::min(samples,policy.max_sample_operations));
  };
  if (!painted) {
    result.surfaces = capture.originals();
    for (auto &surface : result.surfaces) {
      check();
      const auto &object = capture.scene().object(surface.id);
      if(surface.texture_set_surface)continue;
      if (object.painted && object.painted->source_sampling_prepared())
        source_paint_export(*object.painted,surface,stop);
      else if(physical(object)) {
        if(!raw_source_emission(capture,surface,stop))
          throw std::invalid_argument("Raw emission lost its captured original sampling authority");
        auto maps=std::make_shared<TextureMaps>(*surface.textures);
        maps->overlay.reset();surface.textures=std::move(maps);
        result.diagnostics.push_back("Object "+std::to_string(object.id)+
          ": original raw emission images/samplers/coordinates retained; current radiance uses explicit factor and strength");
      }
    }
    set_preview_budget(0,0);
    return result;
  }
  // The capture already owns an immutable snapshot. A shallow Scene copy only
  // replaces completed paint/material pointers; it never edits borrowed meshes,
  // volumes, recipes or controls. Reserve vector/string/adoption staging first.
  for(const auto &group:capture.scene().groups())reserve(group.name.size()+1,sizeof(char));
  for (const auto &object : capture.scene().objects()) {
    reserve(object.name.size()+object.material.name.size()+2,sizeof(char));
    if (object.painted) {
      reserve(object.painted->layers().size(),sizeof(PaintLayer));
      for (const auto &layer : object.painted->layers()) {
        reserve(layer.name.size()+1,sizeof(char));
        reserve(layer.tiles.size()+layer.pbr_tiles.size()+layer.emission_tiles.size(),
                sizeof(std::shared_ptr<const PaintTile>));
      }
    }
  }
  auto staged = capture.scene();
  struct View {
    std::shared_ptr<const TextureMaps> textures;
    std::shared_ptr<const SourceMaterialBindings> material;
  };
  std::map<uint64_t,View> views;
  std::vector<ObjectSurface> baked_sources;
  const auto native_cost=native_extraction_cost(capture.scene(),policy,stop);
  size_t retained_images = 0, retained_memory = 0, samples = native_cost.samples, raster = native_cost.raster;
  const size_t maximum_images = std::min(policy.max_output_bytes,output_limit);
  for (const auto &surface : capture.originals()) {
    check();
    const auto &object = capture.scene().object(surface.id);
    if(surface.texture_set_surface||!object.painted||
       (!compile_baked_source(object)&&(!object.painted->source_sampling_prepared()||
        (surface.textures->overlay->empty()&&!physical(object)))))continue;
    SourceUvBakeOptions bounded = policy;
    bounded.cancelled = stop;
    if (retained_images >= maximum_images || fixed >= policy.max_working_bytes ||
        retained_memory >= policy.max_working_bytes-fixed ||
        samples >= policy.max_sample_operations || raster >= policy.max_raster_samples)
      throw std::length_error("Native authoring cumulative material budget exhausted");
    bounded.max_output_bytes = maximum_images-retained_images;
    bounded.max_working_bytes = policy.max_working_bytes-fixed-retained_memory;
    bounded.max_sample_operations = policy.max_sample_operations-samples;
    bounded.max_raster_samples = policy.max_raster_samples-raster;
    if(compile_baked_source(object)){
      // The baked event owns its raster and both normal roles. The common HDR
      // compiler reads the original event and material, including sparse
      // contributions, while creating a separate finite glTF material view.
      const auto &paint=*object.painted;
      const size_t pixels=size_t(paint.resolution())*paint.resolution();
      const size_t per_pixel=64+4*paint.layers().size();
      const size_t bytes_per_texel=object.painted->source_sampling_prepared()?24:32;
      if(surface.mesh.positions.size()>bounded.max_vertices||
         surface.mesh.indices.size()/3>bounded.max_triangles||
         pixels>bounded.max_image_pixels||pixels>bounded.max_output_bytes/bytes_per_texel||
         pixels>bounded.max_working_bytes/bytes_per_texel||
         pixels>bounded.max_sample_operations/per_pixel||pixels>bounded.max_raster_samples)
        throw std::length_error("Baked source authoring view exceeds cumulative material budget");
      retained_images+=pixels*bytes_per_texel;
      retained_memory+=pixels*bytes_per_texel;
      samples+=pixels*per_pixel;
      raster+=pixels;
      baked_sources.push_back(surface);
      continue;
    }
    SourceUvBakeInput input;
    input.paint = object.painted;
    input.appearance = object.appearance;
    input.current_material = object.material_bindings;
    input.current_deformation = object.deformation;
    input.target = object.painted->mesh();
    input.source_vertices.resize(input.target.positions.size());
    std::iota(input.source_vertices.begin(),input.source_vertices.end(),0);
    SourcePaintBakeResult compiled;
    std::optional<SourcePaintPhysicalResult> emission;
    if(physical(object)){
      emission=bake_source_paint_physical(input,object.material,bounded);
      compiled=std::move(emission->material);
    }else compiled=bake_source_paint(input,object.material,bounded);
    const auto &sampling = compiled.sampling;
    const auto available=policy.max_working_bytes-fixed-retained_memory;
    if (sampling.image_bytes > maximum_images-retained_images ||
        sampling.image_bytes > available || sampling.layer_bytes > available-sampling.image_bytes ||
        sampling.baked_bytes > available-sampling.image_bytes-sampling.layer_bytes ||
        sampling.sample_operations > policy.max_sample_operations-samples ||
        sampling.raster_samples > policy.max_raster_samples-raster)
      throw std::length_error("Native authoring material result exceeds cumulative budget");
    retained_images += sampling.image_bytes;
    retained_memory += sampling.image_bytes+sampling.layer_bytes+sampling.baked_bytes;
    samples += sampling.sample_operations;
    raster += sampling.raster_samples;
    auto adopted = adopt_source_uv_bake(sampling,stop);
    auto &next = staged.object(object.id);
    next.painted = std::move(adopted.paint);
    next.deformation = std::move(adopted.deformation);
    next.appearance = std::move(adopted.appearance);
    next.material_bindings = std::move(adopted.material_bindings);
    if(emission){
      next.material.emissive={};
      result.emission.push_back({object.id,std::move(emission->emission),emission->factor,
        emission->strength,emission->maximum_absolute_error,emission->maximum_relative_error,
        emission->erased_nonzero_samples,object.material.unlit,
        object.material.unlit?emission->nonzero_samples:0});
      result.diagnostics.push_back("Object "+std::to_string(object.id)+
        ": finite physical-emission PNG/strength view; maximum texel quantization error "+
        std::to_string(emission->maximum_absolute_error)+
        (object.material.unlit?"; unlit material ignores emission":" linear radiance units"));
    }
    views.emplace(object.id,View{std::move(compiled.textures),
                                 std::move(compiled.material_bindings)});
    result.diagnostics.push_back("Object "+std::to_string(object.id)+
        ": explicit finite PBR paint view, original editable source retained");
  }
  check();
  staged.validate();
  if(!baked_sources.empty()){
    NativeEmissionExport owner;
    owner.scene=capture.scene_owner();
    owner.allow_measured_core_fallback=true;
    result.baked_source_emission=prepare_emission_export(baked_sources,owner,stop,false,true);
    result.baked_source_emission.ids=capture.ids();
  }
  // Reuse the capture's completed native nonemission maps and actual geometry;
  // do not rerasterize/duplicate those buffers during Source4 staging.
  auto extraction=staged;
  for(const auto &surface:capture.originals())if(surface.texture_set_surface||
      native_physical(capture.scene().object(surface.id))||compile_baked_source(capture.scene().object(surface.id)))
    extraction.object(surface.id).visible=false;
  auto changed=extraction.export_surfaces(stop);size_t next=0;
  result.surfaces.reserve(capture.ids().size());
  size_t baked_index=0;
  for(const auto &surface:capture.originals()){
    const auto &object=capture.scene().object(surface.id);
    if(compile_baked_source(object)){
      auto &baked=result.baked_source_emission.surfaces.at(baked_index++);
      if(baked.id!=surface.id)throw std::logic_error("Baked source authoring changed emitted object ordering");
      result.surfaces.push_back(std::move(baked));
      result.diagnostics.push_back("Object "+std::to_string(object.id)+
          " keeps the exact native Bake and exports a finite material atlas");
    }else if(surface.texture_set_surface||native_physical(object))result.surfaces.push_back(surface);
    else {if(next>=changed.size()||changed[next].id!=surface.id)throw std::logic_error("Native authoring staging lost exact object order");result.surfaces.push_back(std::move(changed[next++]));}
  }
  result.baked_source_emission.surfaces.clear();
  if(next!=changed.size())throw std::logic_error("Native authoring staging added an uncaptured object");
  for (auto &surface : result.surfaces) {
    check();
    const auto &object=capture.scene().object(surface.id);
    if(native_physical(object)) {
      SourceUvBakeOptions bounded=policy;bounded.cancelled=stop;
      if(retained_images>=maximum_images||fixed>=policy.max_working_bytes||
         retained_memory>=policy.max_working_bytes-fixed||samples>=policy.max_sample_operations||raster>=policy.max_raster_samples)
        throw std::length_error("Native physical cumulative material budget exhausted");
      bounded.max_output_bytes=maximum_images-retained_images;
      bounded.max_working_bytes=policy.max_working_bytes-fixed-retained_memory;
      bounded.max_sample_operations=policy.max_sample_operations-samples;
      bounded.max_raster_samples=policy.max_raster_samples-raster;
      auto field=native_physical_field(object,bounded,stop);
      retained_images+=field.images;retained_memory+=field.memory;samples+=field.samples;raster+=field.raster;
      // Geometry, retained coordinates, role frames and normal proof come from
      // the actual captured surface. Only this emitted current material changes.
      surface.material.emissive={};
      if(surface.material_bindings&&!surface.material_bindings->native_paint_sampling&&!surface.material_bindings->canonical_paint_sampling){auto binding=std::make_shared<SourceMaterialBindings>(*surface.material_bindings);
        binding->physical_emission.reset();binding->native_reference.emission={};surface.material_bindings=std::move(binding);}
      result.emission.push_back(std::move(field.emission));
      result.diagnostics.push_back("Object "+std::to_string(object.id)+
        ": finite physical-emission view in the actual writable paint domain; exact float project retained");
    }
    if (auto view=views.find(surface.id);view!=views.end()) {
      surface.textures = view->second.textures;
      surface.material_bindings = view->second.material;
    }
  }
  if (result.surfaces.size()!=capture.ids().size())
    throw std::invalid_argument("Native authoring compilation changed emitted object membership");
  for(size_t i=0;i<result.surfaces.size();++i)
    if(result.surfaces[i].id!=capture.ids()[i])
      throw std::invalid_argument("Native authoring compilation changed emitted object ordering");
  set_preview_budget(retained_memory,samples);
  return result;
}
void finish_native_authoring_emission(GltfDocument &document,
    const NativeAuthoringCompilation &compiled,size_t maximum,
    const std::function<bool()> &cancelled) {
  using Json=nlohmann::json;
  auto stop=[&]{if(cancelled&&cancelled())throw std::runtime_error("Physical authoring finish cancelled");};
  auto &j=document.json;auto &binary=document.binary;std::set<uint64_t> identities;
  for(const auto &entry:compiled.emission){
    for(float offset:entry.texture_offset)if(!std::isfinite(offset)||std::abs(offset)>1)
      throw std::invalid_argument("Physical emission sampling offset exceeds its finite unit domain");
    if(!entry.image.width&&entry.texture_offset!=std::array<float,2>{})
      throw std::invalid_argument("Constant physical emission cannot invent a texture sampling transform");
    stop();
    for(const char *table:{"meshes","materials","bufferViews","images","samplers","textures"})
      if(j.contains(table)&&(!j.at(table).is_array()||j.at(table).size()>=65536))
        throw std::length_error("Physical portable resource table exceeds limits");
    const auto found=std::find_if(compiled.surfaces.begin(),compiled.surfaces.end(),
      [&](const auto &surface){return surface.id==entry.object;});
    if(found==compiled.surfaces.end()||!identities.insert(entry.object).second)
      throw std::logic_error("Physical compiler lost its exact object membership");
    const size_t index=size_t(found-compiled.surfaces.begin());
    auto &identity=document.objects.at(index);
    if(identity.node<0||identity.mesh<0||identity.material<0||
       j.at("nodes").at(identity.node).at("mesh")!=identity.mesh)
      throw std::logic_error("Physical compiler object mapping is not its emitted node");
    // A future mesh/material deduplicator must not let this object's field
    // overwrite another object's emission. Rebind an actual unique copy.
    size_t mesh_users=0;for(const auto &node:j.at("nodes"))
      if(node.contains("mesh")&&node.at("mesh")==identity.mesh)++mesh_users;
    if(mesh_users>1){auto mesh=j.at("meshes").at(identity.mesh);identity.mesh=int(j.at("meshes").size());
      j["meshes"].push_back(std::move(mesh));j["nodes"][identity.node]["mesh"]=identity.mesh;}
    auto &primitives=j.at("meshes").at(identity.mesh).at("primitives");
    const auto companion=identity.clipped_mtoon_back_material;
    if(primitives.size()!=1+size_t(bool(companion))||primitives.at(0).at("material")!=identity.material||
       (companion&&primitives.at(1).at("material")!=*companion)||
       (entry.image.width&& !primitives.at(0).at("attributes").contains("TEXCOORD_0")))
      throw std::logic_error("Physical compiler requires its exact emitted primitive mapping");
    unsigned coordinate=0;
    if(entry.image.width&&found->paint_sampling_attachment){
      const auto &material=j.at("materials").at(identity.material);
      if(!material.contains("emissiveTexture"))throw std::logic_error("Retained physical field lacks its compiled paint coordinate association");
      coordinate=material.at("emissiveTexture").value("texCoord",0u);
      if(coordinate>7||!primitives[0].at("attributes").contains("TEXCOORD_"+std::to_string(coordinate)))
        throw std::logic_error("Retained physical field references a missing genuine coordinate accessor");
    }
    size_t material_users=0;for(const auto &mesh:j.at("meshes"))for(const auto &primitive:mesh.at("primitives"))
      if(primitive.contains("material")&&primitive.at("material")==identity.material)++material_users;
    if(material_users>1){auto material=j.at("materials").at(identity.material);identity.material=int(j.at("materials").size());
      j["materials"].push_back(std::move(material));primitives[0]["material"]=identity.material;}
    if(entry.image.width) {
    if(entry.image.rgba.size()>maximum||binary.size()>maximum-entry.image.rgba.size())
      throw std::length_error("Physical portable image exceeds container budget before encoding");
    const auto png=entry.image.png();stop();const size_t padding=(4-binary.size()%4)%4;
    if(binary.size()>maximum||padding>maximum-binary.size()||png.size()>maximum-binary.size()-padding)
      throw std::length_error("Physical portable PNG exceeds output budget");
    binary.insert(binary.end(),padding,0);const size_t offset=binary.size();binary.insert(binary.end(),png.begin(),png.end());
    const size_t view=j["bufferViews"].size();j["bufferViews"].push_back({{"buffer",0},{"byteOffset",offset},{"byteLength",png.size()}});
    const size_t image=j["images"].size();j["images"].push_back({{"bufferView",view},{"mimeType","image/png"}});
    const size_t sampler=j["samplers"].size();j["samplers"].push_back({{"wrapS",33071},{"wrapT",33071},{"minFilter",9729},{"magFilter",9729}});
    const size_t texture=j["textures"].size();j["textures"].push_back({{"source",image},{"sampler",sampler}});
    auto &material=j["materials"].at(identity.material);
    const bool unlit=material.contains("extensions")&&material.at("extensions").contains("KHR_materials_unlit");
    if(unlit!=entry.unlit)throw std::logic_error("Physical finite view changed the actual unlit interpretation");
    material["emissiveTexture"]={{"index",texture}};
    if(coordinate)material["emissiveTexture"]["texCoord"]=coordinate;
    if(entry.texture_offset!=std::array<float,2>{}){
      material["emissiveTexture"]["extensions"]["KHR_texture_transform"]={{"offset",entry.texture_offset}};
      auto &used=j["extensionsUsed"];if(used.is_null())used=Json::array();
      if(std::find(used.begin(),used.end(),"KHR_texture_transform")==used.end())used.push_back("KHR_texture_transform");
    }
    }
    auto &material=j["materials"].at(identity.material);
    const bool unlit=material.contains("extensions")&&material.at("extensions").contains("KHR_materials_unlit");
    if(unlit!=entry.unlit)throw std::logic_error("Physical finite view changed the actual unlit interpretation");
    material["emissiveFactor"]=entry.factor;
    if(entry.strength>1){material["extensions"]["KHR_materials_emissive_strength"]={{"emissiveStrength",entry.strength}};
      auto &used=j["extensionsUsed"];if(used.is_null())used=Json::array();
      if(std::find(used.begin(),used.end(),"KHR_materials_emissive_strength")==used.end())used.push_back("KHR_materials_emissive_strength");}
    else if(material.contains("extensions"))material["extensions"].erase("KHR_materials_emissive_strength");
    material["extras"]["domeSculptPortableEmission"]={{"version",1},
      {"evaluation",entry.image.width?(found->paint_sampling_attachment?"finite-current-core-pbr-paint-domain":"finite-current-core-pbr-uv0"):"current-native-constant"},{"units","native-linear-radiance"},
      {"lossless",false},{"unlitIgnoresEmission",entry.unlit},
      {"errorScope","encoded-texel-quantization"},{"betweenTexelErrorBound",nullptr},
      {"maximumAbsoluteTexelQuantizationError",entry.maximum_absolute_error},
      {"maximumRelativeTexelQuantizationError",entry.maximum_relative_error},
      {"erasedNonzeroTexelSamples",entry.erased_nonzero_samples},{"clampedTexelSamples",0},
      {"unlitIgnoredNonzeroTexelSamples",entry.unlit_ignored_samples},
      {"maximumUnlitIgnoredRadiance",entry.unlit?double(entry.strength)*std::max({entry.factor[0],entry.factor[1],entry.factor[2]}):0.}};
    if(entry.texture_offset!=std::array<float,2>{})
      material["extras"]["domeSculptPortableEmission"]["samplingLattice"]="aligned-native-linear-grid";
    if(!entry.image.width){auto &report=material["extras"]["domeSculptPortableEmission"];
      report["errorScope"]="constant-factor-product";report["maximumAbsoluteFactorProductError"]=entry.maximum_absolute_error;
      report["maximumRelativeFactorProductError"]=entry.maximum_relative_error;
      for(const char *key:{"maximumAbsoluteTexelQuantizationError","maximumRelativeTexelQuantizationError","erasedNonzeroTexelSamples","clampedTexelSamples","unlitIgnoredNonzeroTexelSamples","betweenTexelErrorBound"})report.erase(key);
    }
  }
  stop();
}
} // namespace dome::detail
