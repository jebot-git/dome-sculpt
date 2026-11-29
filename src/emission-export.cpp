// SPDX-License-Identifier: GPL-3.0-or-later
#include "emission-export.hpp"
#include "baked-emission-write-scope.hpp"
#include "emission-paint-access.hpp"
#include "emission-raster-device.hpp"
#include "emission-linear.hpp"
#include "mtoon-uv.hpp"
#include "baked-emission-access.hpp"
#include "emission-fallback-metrics.hpp"
#include "portable-expression-basis.hpp"
#include "emission-authority.hpp"
#include "emission-bake-source.hpp"
#include "paint-overlay-packet.hpp"
#include "paint-overlay-sample.hpp"
#include "source-paint-export.hpp"
#include "source-paint-pairing.hpp"
#include "native-paint-sampling.hpp"
#include "texture-set-export.hpp"
#include "texture-set-paint-access.hpp"
#include "native-paint-export-policy.hpp"
#include "native-paint-frame-export-policy.hpp"
#include "vrm1-export.hpp"
#include "vrm1-expression-layer.hpp"
#include "canonical-paint-export-policy.hpp"
#include "dome/paint-sampling.hpp"
#include "dome/material-bindings.hpp"
#include "dome/source-maps.hpp"
#include "dome/material-visibility.hpp"
#include "dome/humanoid-creator.hpp"
#include <nlohmann/json.hpp>
#include <bit>
#include <map>
#include <mutex>
#include <set>
#include <tuple>
namespace dome::detail {namespace {
void stop(const std::function<bool()> &cancelled){if(cancelled&&cancelled())throw std::runtime_error("HDR emission export cancelled");}
bool object_has_hdr(const SculptObject &object){
 return hdr_emission(object.material.emissive)||
        (object.painted&&object.painted->has_physical_emission())||
        (object.material_bindings&&physical_emission(*object.material_bindings));
}
bool prepared_color_bake(const SculptObject &object) noexcept {
 return object.mesh_active&&!object.texture_sets&&prepared_original_bake(
     object.painted.get(),object.material_bindings.get(),object.appearance.get());
}
float linear(float v){return v<=.04045f?v/12.92f:std::pow((v+.055f)/1.055f,2.4f);}
float srgb(float v){return v<=.0031308f?v*12.92f:1.055f*std::pow(v,1/2.4f)-.055f;}
bool exact(const auto&a,const auto&b){return a.size()==b.size()&&(a.empty()||std::memcmp(a.data(),b.data(),a.size()*sizeof(a[0]))==0);}
bool same_mesh(const Mesh&a,const Mesh&b){return exact(a.positions,b.positions)&&exact(a.normals,b.normals)&&exact(a.uv,b.uv)&&a.indices==b.indices;}
EmissionRgb prepared_background(const SculptObject &object,const PaintSourceTexture *&mapped,
    const std::function<bool()> &cancelled){
 const auto &paint=*object.painted;
 const auto &binding=object.material_bindings;
 if(!object_has_hdr(object)||!paint.source_sampling_prepared()||!paint.valid_source_sampling_attachment()||
    paint.paint_sampling_domain()||paint.color_projection()||paint.normal_projection()||
    object.material.toon||(binding&&binding->has_mtoon)||retained_mtoon(object.appearance.get()))
  throw std::invalid_argument("Standard HDR requires supported prepared Core PBR paint and source roles");
 if(binding&&binding->physical_emission)return *binding->physical_emission;
 auto factor=object.material.emissive;
 const auto &maps=paint.source_maps();
 if(!maps||!maps->emission.image||factor==EmissionRgb{})return factor;
 // A constant emitting background and the authored premultiplied paint can
 // both be filtered on the writable grid, regardless of original UV/sampler.
 const auto &rgba=maps->emission.image->rgba;
 for(size_t i=0;i<rgba.size();i+=4){
  if((i&16383)==0)stop(cancelled);
  for(size_t k=0;k<3;++k)if(factor[k]!=0&&rgba[i+k]!=rgba[k]){
   mapped=&maps->emission;
   return factor;
  }
 }
 for(size_t k=0;k<3;++k)factor[k]*=linear(float(rgba[k])/255);
 return factor;
}
// This offline texture export evaluates an explicit current UV0 view. Original
// animation/samplers and independent coefficient planes remain native owners;
// the standard fallback is not claimed to represent their future evaluations.
EmissionExportRaster raster(const SculptObject &object,const std::function<bool()> &cancelled,
                            bool authored_mtoon,bool native_domain,bool streaming,bool prepared_source=false,
                            bool source_coefficient=false){
 if(!object.mesh_active||!object.painted)
  throw std::invalid_argument("HDR export currently requires an owning editable mesh");
 stop(cancelled);
 const auto &paint=*object.painted;
 const auto packet=streaming?nullptr:PaintOverlayFactory::capture(paint,cancelled);
 const auto padding=packet?std::span<const int32_t>(*packet->padding()):
                           EmissionExportAccess::writable_padding(paint);
 const auto r=paint.resolution();
 const auto count=padding.size();
 // The scene already owns the retained Bake, layers and raster. In the
 // scanline path they are borrowed in place, so only new staging is charged.
 size_t storage=packet?packet->storage_bytes():sizeof(EmissionExportRaster);
 const auto &maps=paint.source_maps();const auto &binding=object.material_bindings;std::optional<MToonMaterial> toon;
 if(authored_mtoon){
  if(binding&&binding->has_mtoon){
   if(streaming)storage+=binding->material.copy_working_bytes(16u*1024*1024,cancelled);
   toon=binding->material;
  }else if(object.appearance){
   toon=retained_mtoon(object.appearance.get());
   if(streaming&&toon)storage+=toon->copy_working_bytes(16u*1024*1024,cancelled);
  }
 }
 constexpr auto emission_slot=MToonSlot::Emission;
 PaintSourceTexture typed_emission;
 float legacy_strength=1;
 EmissionRgb typed_background{};
 if(toon){
  toon->validate();
  const auto &parameters=toon->parameters;
  legacy_strength=parameters.emission_strength;
  if(parameters.scroll!=std::array<float,2>{}||parameters.rotation_speed!=0)
   throw std::invalid_argument("Typed HDR export requires explicit frozen UV animation, not an animated compiled emission texture");
  const auto &slot=toon->textures[size_t(emission_slot)];
  if(slot.index>=0&&!prepared_source&&mtoon_coordinate(slot)!=0)
   throw std::invalid_argument("Typed HDR emission needs its actual alternate-coordinate export raster");
  if(toon->version()==MToonVersion::V0){
   const auto &main=toon->textures[0];
   if(main.offset!=std::array<float,2>{}||main.scale!=std::array<float,2>{1,1}||main.rotation!=0)
    throw std::invalid_argument("VRM0 shared ST requires genuine all-role UV preparation before compiled HDR emission");
  }
  const auto reference=binding?binding->native_reference:native_source(*object.appearance);
  const EmissionRgb source{parameters.emission.x,parameters.emission.y,parameters.emission.z};
  for(size_t k=0;k<3;++k)
   typed_background[k]=mtoon_factor(source[k],reference.emission[k],object.material.emissive[k])*legacy_strength;
  if(slot.index>=0){
   if(binding)typed_emission=binding->roles[size_t(emission_slot)];
   else{
    const auto &appearance=*object.appearance;
    const auto &texture=appearance.asset->textures.at(size_t(slot.index));
    if(texture.image<0||!appearance.decoded_images||size_t(texture.image)>=appearance.decoded_images->size())
     throw std::invalid_argument("Typed HDR emission has no owned original image");
    typed_emission.image=appearance.decoded_images->at(size_t(texture.image));
    typed_emission.wrap_s=texture.wrap_s;
    typed_emission.wrap_t=texture.wrap_t;
    typed_emission.min_filter=texture.min_filter;
    typed_emission.mag_filter=texture.mag_filter;
   }
   if(!typed_emission.image)throw std::invalid_argument("Typed HDR emission role has no image owner");
  }
 }
 if(paint.paint_sampling_domain()&&!native_domain)
  throw std::invalid_argument("Retained HDR paint export requires its exact current/source UV correspondence adapter");
 if(!prepared_source&&maps&&maps->emission.image&&maps->emission.texcoord!=0)
  throw std::invalid_argument("HDR emission source requires its exact alternate-coordinate export raster");
 const auto baked=paint.baked();
 const bool baked_float=baked&&baked->emission_field;
 EmissionRgb original=toon?typed_background:object.material.emissive;
 const PaintSourceTexture *mapped=nullptr;
 const bool physical_background=binding&&binding->physical_emission;
 std::shared_ptr<const std::vector<std::array<float,2>>> typed_uv;
 const bool prepared_color=prepared_source&&prepared_color_bake(object);
 if(prepared_color){
  if(typed_emission.image&&!physical_background)
   mapped=&typed_emission;
  else if(!authored_mtoon&&!physical_background&&maps&&maps->emission.image&&original!=EmissionRgb{})
   mapped=&maps->emission;
 }else if(prepared_source&&authored_mtoon){
  if(!toon||toon->version()!=MToonVersion::V1||!binding||!binding->has_mtoon||
     !paint.source_sampling_prepared()||!paint.valid_source_sampling_attachment()||
     paint.color_projection()||paint.normal_projection())
   throw std::invalid_argument("Prepared HDR requires its actual MToon1 source and paint coordinates");
  if(typed_emission.image&&!physical_background){
   const auto coordinate=mtoon_coordinate(toon->textures[size_t(emission_slot)],7);
   typed_uv=EmissionExportAccess::prepared_role_uv(paint,coordinate,cancelled);
   if(coordinate>=2)storage+=typed_uv->capacity()*sizeof(typed_uv->front());
   typed_emission.texcoord=0;
   mapped=&typed_emission;
  }
 }else if(prepared_source)original=prepared_background(object,mapped,cancelled);
 if(physical_background)original=*binding->physical_emission;
 if(source_coefficient){
  if((!prepared_color&&!(prepared_source&&authored_mtoon))||!toon||physical_background)
   throw std::invalid_argument("VRM1 emission expressions need a prepared source emission factor");
  original.fill(legacy_strength);
 }
 const bool source_overridden=prepared_source||physical_background;
 const bool typed_sampler=toon&&typed_emission.image&&!source_overridden;
 const auto source_uv=typed_uv?std::span(*typed_uv):
     mapped?(prepared_color?std::span<const std::array<float,2>>(paint.mesh().uv):
         source_texture_coordinates(paint.mesh(),*maps,mapped->texcoord)):std::span<const std::array<float,2>>{};
 if(compute_backend()!="CPU"){
  using Sample=EmissionRasterDevice::MappedSample;
  struct State {
   std::mutex mutex;
   std::unique_ptr<EmissionRasterDevice> device;
   std::vector<Sample> samples;
  };
  auto state=std::make_shared<State>();
  PaintSourceTexture source;
  std::optional<MToonTexture> transform;
  if(typed_sampler){
    source=typed_emission;
    // The admitted VRM 0.0 shared transform is identity. At time zero
    // both legacy animation conjugation and the VRM 1.0 pivot are exact
    // identities on the native power-of-two texel centers.
    if(toon->version()==MToonVersion::V1){
      const auto &slot=toon->textures[size_t(MToonSlot::Emission)];
      if(slot.offset!=std::array<float,2>{}||slot.scale!=std::array<float,2>{1,1}||slot.rotation!=0)
        transform=slot;
    }
  }else if(mapped)source=*mapped;
  else if(!toon&&!source_overridden&&maps)source=maps->emission;
  const auto capacity=mapped?std::min(EmissionRasterDevice::mapped_batch,size_t(r)*16):0;
  if(mapped)storage+=mapped->image->rgba.size()+capacity*(2*sizeof(Sample)+sizeof(EmissionExrPixel));
  // Metadata-only qualification does not allocate an upload. Scanline
  // readers retain the same immutable, device-resident grid across passes.
  auto read=[state,owner=paint.snapshot(),padding,source=std::move(source),source_uv,capacity,transform,
             mapped_toon=typed_uv?std::move(toon):std::nullopt,typed_uv=std::move(typed_uv),
             original,legacy_strength,r,cancelled,source_coefficient]
            (uint32_t y0,std::span<EmissionExrPixel> rows){
    const size_t first=size_t(y0)*r;
    if(first>padding.size()||rows.size()>padding.size()-first)
      throw std::logic_error("HDR field read exceeds its owning raster");
    stop(cancelled);
    if(rows.empty())return;
    std::lock_guard lock(state->mutex);
    if(capacity){
      const auto coordinates=typed_uv?std::span(*typed_uv):source_uv;
      if(!state->device){
        state->samples.resize(capacity);
        state->device=create_mapped_emission_field_device(*owner,source,original,legacy_strength,capacity,cancelled,source_coefficient);
      }
      for(size_t offset=0;offset<rows.size();offset+=capacity){
        stop(cancelled);
        auto batch=rows.subspan(offset,std::min(capacity,rows.size()-offset));
        auto samples=std::span(state->samples).first(batch.size());
        for(size_t i=0;i<samples.size();++i){
          if((i&1023)==0)stop(cancelled);
          const auto at=first+offset+i;
          auto uv=EmissionExportAccess::writable_source_uv(*owner,coordinates,at);
          if(mapped_toon&&padding[at]>=0)uv=mtoon_uv_validated(*mapped_toon,emission_slot,uv,0,1);
          samples[i]={uint32_t(at),uv[0],uv[1]};
        }
        state->device->read_mapped_field(samples,batch,cancelled);
      }
      return;
    }
    if(!state->device)
      state->device=create_emission_raster_device(*owner,padding,&source,transform?&*transform:nullptr,
                                                  original,legacy_strength,cancelled,source_coefficient);
    state->device->read(first,rows,cancelled);
  };
  return {r,baked_float?2u:1u,storage+emission_raster_staging_bytes(paint),std::move(read)};
 }
 auto resolved_source=mapped?*mapped:PaintSourceTexture{};
 resolved_source.texcoord=0;
 auto read=[padding,baked,&paint,cancelled,maps,source_overridden,source_uv,typed_uv=std::move(typed_uv),resolved_source=std::move(resolved_source),
            toon=std::move(toon),typed_emission=std::move(typed_emission),legacy_strength,original,baked_float,r,count,source_coefficient]
           (uint32_t y0,std::span<EmissionExrPixel> rows){
 const size_t begin=size_t(y0)*r;
 if(begin>count||rows.size()>count-begin)throw std::logic_error("HDR field read exceeds its owning raster");
 const auto coordinates=typed_uv?std::span(*typed_uv):source_uv;
 for(size_t i=0;i<rows.size();++i){const size_t index=begin+i;if((index&1023)==0)stop(cancelled);auto p=padding[index];const auto source=p<0?index:size_t(p);const auto x=uint32_t(source%r),y=uint32_t(source/r);EmissionOverlay overlay;BakedEmissionSample resolved_base;
  if(baked_float)resolved_base=baked_emission_texel(*baked,source);
  else if(baked){const float c=float(baked->coverage.at(source))/255;overlay.coverage=c;for(size_t k=0;k<3;++k)overlay.legacy[k]=linear(float(baked->maps.emission.rgba.at(source*4+k))/255)*c;}
  for(const auto &layer:paint.layers())if(layer.visible&&layer.opacity>0){const auto &common=paint.pixel(layer.id,x,y);auto value=paint.emission_pixel(layer.id,x,y);const auto opacity=layer.opacity*float(common.data[13])/255*value.coverage;if(opacity>0){if(baked_float){BakedEmissionSample above;above.coverage=opacity;for(size_t k=0;k<3;++k){above.legacy[k]=value.legacy[k]*opacity;above.absolute[k]=value.physical[k]*opacity;}resolved_base=BakedEmissionField::over(resolved_base,above);}else overlay=emission_over(overlay,value,opacity);}}
  auto background=original;
  if(resolved_source.image){
    if(p<0)background={};
    else{
      auto uv=EmissionExportAccess::writable_source_uv(paint,coordinates,index);
      if(toon)uv=mtoon_uv_validated(*toon,emission_slot,uv,0,1);
      const auto sample=sample_source_texture(resolved_source,uv[0],uv[1],true);
      for(size_t k=0;k<3;++k)background[k]*=sample[k];
    }
  }else if(toon&&typed_emission.image&&!source_overridden){auto uv=mtoon_uv(*toon,MToonSlot::Emission,{(float(x)+.5f)/r,(float(y)+.5f)/r},0);auto sample=sample_source_texture(typed_emission,uv[0],uv[1],true);for(size_t k=0;k<3;++k)background[k]*=sample[k];}else if(!toon&&maps&&maps->emission.image&&!source_overridden){auto sample=sample_source_texture(maps->emission,(float(x)+.5f)/r,(float(y)+.5f)/r,true);for(size_t k=0;k<3;++k)background[k]*=sample[k];}
  auto &destination=rows[i];
  destination[9]=baked_float?resolved_base.coverage:overlay.coverage;
  EmissionRgb resolved;
  if(source_coefficient){
   const double remaining=baked_float?1.-destination[9]:double(1.f-destination[9]);
   for(size_t k=0;k<3;++k)resolved[k]=float(background[k]*remaining);
  }else resolved=baked_float?resolved_base.resolve(background,legacy_strength):emission_radiance(overlay,background,legacy_strength);
  for(size_t k=0;k<3;++k){destination[k]=resolved[k];destination[3+k]=baked_float?resolved_base.legacy[k]:overlay.legacy[k];destination[6+k]=baked_float?resolved_base.absolute[k]:overlay.physical[k];}
 }
 };
 return {r,baked_float?2u:1u,storage,std::move(read)};
}
EmissionInterchangeImage materialize(const EmissionExportRaster &raster){
 const auto count=size_t(raster.resolution)*raster.resolution;
 if(raster.working_bytes>256*1024*1024||count*sizeof(EmissionExrPixel)>256*1024*1024-raster.working_bytes)
  throw std::length_error("HDR field extraction exceeds working budget");
 EmissionInterchangeImage image;
 image.width=image.height=raster.resolution;
 image.version=raster.version;
 image.pixels.resize(count);
 raster.read(0,image.pixels);
 image.validate();
 return image;
}

}
class EmissionExportProof final {
 struct Entry {uint64_t id;Material material;std::shared_ptr<const TextureMaps> textures;std::shared_ptr<const SourceMaterialBindings> binding;};
 std::shared_ptr<const Scene> scene;std::vector<Entry> entries;
 std::vector<std::pair<uint64_t,std::shared_ptr<const TextureSetSurfacePlan>>> texture_sets;
 EmissionExportProof()=default;
 friend EmissionExportPrepared prepare_emission_export(std::span<const ObjectSurface>,const NativeEmissionExport &,const std::function<bool()> &,bool,bool);
 friend void validate_native_emission_surfaces(const EmissionExportPrepared &,const std::function<bool()> &);
 friend bool matches_texture_set_emission_surface(const EmissionExportPrepared &,const ObjectSurface &);
 friend bool matches_native_emission_surface(const EmissionExportPrepared &,const ObjectSurface &,const std::function<bool()> &);
 friend void finish_emission_export(GltfDocument &,EmissionExportPrepared &,const NativeEmissionExport &,size_t,const std::function<bool()> &,bool);
};
bool matches_native_emission_surface(const EmissionExportPrepared &prepared,const ObjectSurface &surface,const std::function<bool()> &cancelled){
 stop(cancelled);const auto proof=prepared.proof;if(!proof||!proof->scene)return false;
 const auto entry=std::find_if(proof->entries.begin(),proof->entries.end(),[&](const auto &e){return e.id==surface.id;});if(entry==proof->entries.end())return false;
 auto same=[](const auto &a,const auto &b){return a==b&&!a.owner_before(b)&&!b.owner_before(a);};const auto &owner=proof->scene->object(surface.id);if(!owner.painted||!owner.material_bindings||(!owner.material_bindings->native_paint_sampling&&!owner.material_bindings->canonical_paint_sampling))throw std::invalid_argument("Normalized native HDR lost its actual current Paint owner");const auto &a=surface.material,&b=entry->material;
 if(!same(surface.textures,entry->textures)||!same(surface.material_bindings,entry->binding)||!same(surface.material_bindings,owner.material_bindings)||a.name!=b.name||a.color!=b.color||a.emissive!=b.emissive||a.metallic!=b.metallic||a.roughness!=b.roughness||a.toon!=b.toon||a.double_sided!=b.double_sided||a.alpha!=b.alpha||a.alpha_cutoff!=b.alpha_cutoff||a.unlit!=b.unlit||surface.appearance||!same(surface.deformation,owner.deformation)||!same(surface.rig_source,owner.rig_source)||surface.polygon_colors||!same_mesh(surface.mesh,owner.painted->mesh())||surface.world_matrix().float_matrix()!=proof->scene->world_matrix(owner.id).float_matrix())throw std::invalid_argument("Normalized native HDR view differs from its exact prepared owner");
 const auto native=owner.material_bindings->native_paint_sampling;const auto canonical=owner.material_bindings->canonical_paint_sampling;
 if(bool(native)==bool(canonical))throw std::invalid_argument("Normalized HDR view needs one actual independent writable owner");
 PaintSamplingLimits limits;limits.cancelled=cancelled;
 if(canonical){canonical->validate_binding(*owner.material_bindings,true);canonical->validate_current(*owner.painted,limits);}else native->validate_current(*owner.painted,limits);
 const auto attachment=canonical?canonical->attachment():native->attachment();
 if(!same(surface.paint_sampling_attachment,attachment)||surface.paint_corner_coordinates!=attachment->domain()->corner_coordinates(surface.mesh,limits))throw std::invalid_argument("Normalized native HDR view changed its owning paint corners");return true;
}
bool matches_texture_set_emission_surface(const EmissionExportPrepared &prepared,const ObjectSurface &surface){
 const auto &proof=prepared.proof;
 if(!proof||!surface.texture_set_surface)return false;
 const auto found=std::find_if(proof->texture_sets.begin(),proof->texture_sets.end(),
     [&](const auto &entry){return entry.first==surface.id;});
 if(found==proof->texture_sets.end())return false;
 const auto &plan=surface.texture_set_surface;
 if(plan!=found->second||plan.owner_before(found->second)||found->second.owner_before(plan))
  throw std::invalid_argument("Texture-set HDR compilation borrowed another owning surface plan");
 const auto &object=proof->scene->object(surface.id);
 if(surface.world_matrix().float_matrix()!=proof->scene->world_matrix(object.id).float_matrix())
  throw std::invalid_argument("Texture-set HDR surface changed its owning world placement");
 return true;
}
void validate_native_emission_surfaces(const EmissionExportPrepared &prepared,const std::function<bool()> &cancelled){
 if(!prepared.proof)return;
 for(const auto &[object,plan]:prepared.proof->texture_sets){
  stop(cancelled);
  const auto member=std::find_if(prepared.surfaces.begin(),prepared.surfaces.end(),
      [&](const auto &surface){return surface.id==object;});
  if(member==prepared.surfaces.end()||!matches_texture_set_emission_surface(prepared,*member))
   throw std::invalid_argument("Texture-set HDR lost its exact compiled subject");
 }

 for(const auto &entry:prepared.proof->entries){stop(cancelled);const auto matches=[&](const auto &object){return object.id==entry.id;};
  if(std::count_if(prepared.surfaces.begin(),prepared.surfaces.end(),matches)!=1)throw std::invalid_argument("Native HDR prepared field lost its unique emitted subject");
  const auto surface=std::find_if(prepared.surfaces.begin(),prepared.surfaces.end(),matches);
  if(!matches_native_emission_surface(prepared,*surface,cancelled))throw std::invalid_argument("Native HDR field has no genuine prepared emission authority");
 }
}
static EmissionExportRaster canonical_paint_emission_raster(const SculptObject &object,const std::function<bool()> &cancelled,bool streaming){
 const auto binding=object.material_bindings;const auto owner=binding?binding->canonical_paint_sampling:nullptr;
 if(!object.mesh_active||!object.painted||!owner||!owner->valid_owner(owner)||!owner->matches_current(*object.painted)||
    binding->has_mtoon||binding->native_paint_sampling||binding->native_paint_frames||binding->normal_preparation||object.appearance||object.polygon)
  throw std::invalid_argument("Canonical HDR field needs its genuine independent current normal/paint owners");
 PaintSamplingLimits limits;limits.cancelled=cancelled;binding->validate();owner->validate_current(*object.painted,limits);
 canonical_paint_export_working_bytes(object,512*1024*1024,cancelled);
 // Raster coefficients are the actual retained writable grid. This does not
 // reinterpret the separate normal domain or resample either field into UV0.
 return raster(object,cancelled,false,true,streaming);
}
static EmissionExportRaster native_paint_emission_raster(const SculptObject &object,const std::function<bool()> &cancelled,bool streaming){
 const auto binding=object.material_bindings;const auto owner=binding?binding->native_paint_sampling:nullptr;
 const auto frame=binding?binding->native_paint_frames:nullptr;
 if(!object.mesh_active||!object.painted||!owner||!owner->valid_owner(owner)||binding->has_mtoon||binding->canonical_attributes||binding->canonical_uv||(!frame&&(binding->normal_frames||binding->key_derivation))||binding->normal_preparation||binding->color_preparation||object.appearance||object.polygon)
  throw std::invalid_argument("Native HDR field requires its own supported native paint owner");
 // A physical field is intrinsic to the same writable REST grid. Skinning
 // changes the emitted geometry, not these radiance/coverage coefficients.
 PaintSamplingLimits limits;limits.cancelled=cancelled;binding->validate();owner->validate_current(*object.painted,limits);
 if(frame){
  // A real captured current key frame supplies the normal/morph authority;
  // its older writable paint grid continues to own the radiance field. The
  // downstream normal/paint coordinate compiler refines both exact domains.
  frame->validate_binding(*binding,true,cancelled);
  native_paint_frame_export_working_bytes(object,512*1024*1024,cancelled);
 }else native_paint_export_working_bytes(object.painted->mesh(),object.deformation.get());
 return raster(object,cancelled,false,true,streaming);
}
static EmissionExportRaster owning_raster(const SculptObject &object,
    const std::function<bool()> &cancelled, bool authored_mtoon,bool streaming) {
 if(object.material_bindings&&object.material_bindings->canonical_paint_sampling)
  return canonical_paint_emission_raster(object,cancelled,streaming);
 if(object.material_bindings&&object.material_bindings->native_paint_sampling)
  return native_paint_emission_raster(object,cancelled,streaming);
 return raster(object,cancelled,authored_mtoon,false,streaming);
}
EmissionExportRaster export_emission_raster(const SculptObject &object,
    const std::function<bool()> &cancelled, bool authored_mtoon,bool prepared_source,bool source_coefficient) {
 if(prepared_source)return raster(object,cancelled,authored_mtoon,false,true,true,source_coefficient);
 if(source_coefficient)throw std::invalid_argument("HDR emission coefficients require a prepared atlas");
 return owning_raster(object,cancelled,authored_mtoon,true);
}
Vrm1SourceEmissionAtlas compile_vrm1_source_emission_atlas(const SculptObject &object,
    std::span<const std::array<float,3>> targets,size_t max_bytes,const std::function<bool()> &cancelled) {
 const auto resolved=export_emission_raster(object,cancelled,true,true);
 const size_t pixels=size_t(resolved.resolution)*resolved.resolution;
 const size_t row_count=size_t(resolved.resolution)*std::min(16u,resolved.resolution);
 Vrm1SourceEmissionAtlas result;
 const auto &parameters=object.material_bindings->material.parameters;
 result.initial={parameters.emission.x,parameters.emission.y,parameters.emission.z};
 std::array<double,3> low{result.initial[0],result.initial[1],result.initial[2]},high=low;
 std::array<bool,3> dynamic{};
 for(const auto &target:targets){
  stop(cancelled);
  for(size_t k=0;k<3;++k){
   const double delta=double(target[k])-result.initial[k];
   low[k]+=std::min(delta,0.);
   high[k]+=std::max(delta,0.);
   dynamic[k]|=delta!=0;
  }
 }
 std::optional<EmissionExportRaster> coefficient;
 if(std::ranges::any_of(dynamic,std::identity{})){
  if(std::ranges::any_of(low,[](double v){return v<0;}))
   throw std::invalid_argument("VRM1 painted emission expression exceeds the nonnegative blend range");
  coefficient=export_emission_raster(object,cancelled,true,true,true);
 }
 const size_t scratch=resolved.working_bytes+row_count*sizeof(EmissionExrPixel)+
     (coefficient?coefficient->working_bytes+row_count*sizeof(EmissionExrPixel):0);
 if(scratch>max_bytes||pixels>(max_bytes-scratch)/4)
  throw std::length_error("VRM1 painted emission atlas exceeds its working budget");
 std::vector<EmissionExrPixel> rows(row_count),coefficients(coefficient?row_count:0);
 const auto visit=[&](const auto &sample){
  for(uint32_t y=0;y<resolved.resolution;y+=16){
   stop(cancelled);
   const size_t count=size_t(resolved.resolution)*std::min(16u,resolved.resolution-y);
   resolved.read(y,std::span(rows).first(count));
   if(coefficient)coefficient->read(y,std::span(coefficients).first(count));
   for(size_t i=0;i<count;++i)sample(size_t(y)*resolved.resolution+i,rows[i],coefficient?&coefficients[i]:nullptr);
  }
 };
 std::array<float,3> peak{};
 std::array<PortableExpressionBasis,3> basis{};
 visit([&](size_t,const auto &pixel,const auto *coeff){
  for(size_t k=0;k<3;++k){
   peak[k]=std::max(peak[k],pixel[k]);
   if(dynamic[k]&&!basis[k].include((*coeff)[k],float(double((*coeff)[3+k])*parameters.emission_strength+(*coeff)[6+k])))
    throw Vrm1IndependentEmissionRequired("VRM1 painted emission expression needs independent fixed and responsive textures");
  }
 });
 double strength=std::max({1.,double(peak[0]),double(peak[1]),double(peak[2])});
 for(size_t k=0;k<3;++k)
  strength=std::max(strength,peak[k]+(high[k]-result.initial[k])*basis[k].maximum_source);
 if(!std::isfinite(strength)||strength>std::numeric_limits<float>::max())
  throw std::invalid_argument("VRM1 painted emission strength exceeds finite representation");
 result.strength=float(strength);
 if(result.strength<strength)result.strength=std::nextafter(result.strength,std::numeric_limits<float>::infinity());
 for(size_t k=0;k<3;++k){
  result.factor[k]=peak[k]/result.strength;
  result.response[k]=double(basis[k].maximum_source)/result.strength;
 }
 auto image=std::make_shared<Image>();
 image->width=image->height=resolved.resolution;
 image->rgba.resize(pixels*4);
 visit([&](size_t at,const auto &pixel,const auto *coeff){
  for(size_t k=0;k<3;++k){
   const float value=basis[k].maximum_source?(*coeff)[k]/basis[k].maximum_source:peak[k]?pixel[k]/peak[k]:0;
   const auto encoded=uint8_t(std::clamp(std::lround(srgb(value)*255),0l,255l));
   image->rgba[at*4+k]=encoded;
   result.error.sample(pixel[k],resolved_fallback_radiance(encoded,result.factor[k],result.strength));
  }
  image->rgba[at*4+3]=255;
 });
 result.texture.image=std::move(image);
 result.texture.wrap_s=result.texture.wrap_t=33071;
 result.texture.min_filter=result.texture.mag_filter=9729;
 return result;
}

Vrm1EmissionLayer compile_vrm1_emission_layer(const SculptObject &object,const Vrm1EmissionBase &base,
    std::span<const std::array<float,3>> targets,size_t max_bytes,const std::function<bool()> &cancelled){
 using Texel=std::array<float,4>;
 const auto &paint=*object.painted;
 const unsigned resolution=paint.resolution();
 const size_t pixels=size_t(resolution)*resolution;
 const auto &parameters=object.material_bindings->material.parameters;
 const std::array initial{parameters.emission.x,parameters.emission.y,parameters.emission.z};
 const auto strength=parameters.emission_strength;
 std::array<double,3> lower{initial[0],initial[1],initial[2]},upper=lower;
 for(const auto &target:targets){
  stop(cancelled);
  for(size_t k=0;k<3;++k){
   const double delta=double(target[k])-initial[k];
   lower[k]+=std::min(0.,delta);
   upper[k]+=std::max(0.,delta);
  }
 }
 for(size_t k=0;k<3;++k){
  upper[k]*=strength;
  if(lower[k]<0||!std::isfinite(upper[k])||upper[k]>std::numeric_limits<float>::max())
   throw std::invalid_argument("VRM1 independent emission needs finite nonnegative source expression radiance");
 }
 const size_t batch=std::min(pixels,EmissionRasterDevice::mapped_batch);
 size_t remaining=max_bytes;
 const auto reserve=[&](size_t bytes){
  if(bytes>remaining)throw std::length_error("VRM1 separate HDR paint exceeds its working budget");
  remaining-=bytes;
 };
 reserve(pixels*(sizeof(Texel)+8));
 reserve(batch*(sizeof(EmissionRasterDevice::BakeRadianceSample)+sizeof(EmissionRasterDevice::RadianceProof)));
 reserve(emission_raster_staging_bytes(paint));
 const auto packet=PaintOverlayFactory::capture(paint,cancelled);
 reserve(packet->storage_bytes());
 std::vector<Texel> native(pixels);
 if(compute_backend()!="CPU"){
  auto device=create_bake_radiance_device(packet.get(),nullptr,{},strength,batch,cancelled,reserve,false,true);
  std::vector<EmissionRasterDevice::BakeRadianceSample> samples(batch);
  std::vector<EmissionRasterDevice::RadianceProof> output(batch);
  for(size_t first=0;first<pixels;first+=batch){
   stop(cancelled);
   const auto count=std::min(batch,pixels-first);
   for(size_t i=0;i<count;++i){
    const auto at=first+i;
    samples[i].paint_uv[0]=(float(at%resolution)+.5f)/resolution;
    samples[i].paint_uv[1]=(float(at/resolution)+.5f)/resolution;
   }
   device->read_bake_radiance_proof(std::span(samples).first(count),std::span(output).first(count),cancelled);
   for(size_t i=0;i<count;++i)native[first+i]={output[i][0],output[i][1],output[i][2],output[i][6]};
  }
 }else{
  for(unsigned y=0;y<resolution;++y){
   stop(cancelled);
   for(unsigned x=0;x<resolution;++x){
    const auto values=sample_overlay_texel_values(*packet,int(x),int(y),true);
    auto &texel=native[size_t(y)*resolution+x];
    for(size_t k=0;k<3;++k)texel[k]=float(double(values[2][k])*strength+values[4][k]);
    texel[3]=values[3][3];
   }
  }
 }
 std::array<double,3> straight_peak{},reference_peak=upper;
 for(size_t i=0;i<pixels;++i){
  if(i%resolution==0)stop(cancelled);
  const auto &p=native[i];
  if(!std::isfinite(p[3])||p[3]<0||p[3]>1)throw std::invalid_argument("VRM1 HDR paint coverage is outside unit range");
  for(size_t k=0;k<3;++k){
   if(!std::isfinite(p[k])||p[k]<0||(!p[3]&&p[k]!=0))
    throw std::invalid_argument("VRM1 separate HDR paint has invalid associated radiance");
   if(p[3])straight_peak[k]=std::max(straight_peak[k],double(p[k])/p[3]);
   reference_peak[k]=std::max(reference_peak[k],double(p[k]));
  }
 }
 const double peak=std::max({1.,straight_peak[0],straight_peak[1],straight_peak[2]});
 if(peak>std::numeric_limits<float>::max())
  throw std::invalid_argument("VRM1 straight paint radiance exceeds finite representation");
 Vrm1EmissionLayer result;
 result.source_peak=upper;
 result.paint_peak=straight_peak;
 result.reference_peak=reference_peak;
 result.strength=float(peak);
 if(result.strength<peak)result.strength=std::nextafter(result.strength,std::numeric_limits<float>::infinity());
 for(size_t k=0;k<3;++k)result.factor[k]=float(straight_peak[k]/result.strength);
 auto color=std::make_shared<Image>(Image{resolution,resolution,std::vector<uint8_t>(pixels*4)});
 auto emission=std::make_shared<Image>(Image{resolution,resolution,std::vector<uint8_t>(pixels*4)});
 for(unsigned y=0;y<resolution;++y){
  stop(cancelled);
  for(unsigned x=0;x<resolution;++x){
   const size_t at=size_t(y)*resolution+x;
   const auto &p=native[at];
   std::array<double,4> associated{p[0],p[1],p[2],p[3]};
   if(p[3]==0){
    // Extend straight radiance one texel beyond the paint to preserve
    // bilinear reconstruction at zero-coverage boundaries.
    for(int dy=-1;dy<=1;++dy)for(int dx=-1;dx<=1;++dx){
     const auto nx=std::clamp(int(x)+dx,0,int(resolution)-1),ny=std::clamp(int(y)+dy,0,int(resolution)-1);
     const auto &next=native[size_t(ny)*resolution+size_t(nx)];
     for(size_t k=0;k<4;++k)associated[k]+=next[k];
    }
   }
   for(size_t k=0;k<3;++k){
    color->rgba[at*4+k]=base.painted?base.painted->rgba.at(at*4+k):base.constant[k];
    const double normalized=associated[3]&&straight_peak[k]?associated[k]/associated[3]/straight_peak[k]:0;
    emission->rgba[at*4+k]=uint8_t(std::clamp(std::lround(srgb(float(normalized))*255),0l,255l));
   }
   const auto alpha=uint8_t(std::lround(p[3]*255.f));
   color->rgba[at*4+3]=alpha;
   emission->rgba[at*4+3]=255;
   result.maximum_coverage_error=std::max(result.maximum_coverage_error,std::abs(alpha/255.-p[3]));
  }
 }
 // On a cell, glTF bilinearly filters alpha and straight RGB separately.
 // The difference from interpolating the corner products is their weighted
 // covariance. Its absolute value is at most a quarter of the range product.
 // The texel product error, the covariance and the source attenuation error
 // therefore bound continuous radiance, including clamp-to-edge cells.
 std::array<std::array<double,256>,3> decode;
 for(size_t k=0;k<3;++k)for(size_t i=0;i<256;++i)
  decode[k][i]=resolved_fallback_radiance(uint8_t(i),result.factor[k],result.strength);
 std::array<double,3> error{};
 for(unsigned y=0;y+1<resolution;++y){
  stop(cancelled);
  for(unsigned x=0;x+1<resolution;++x){
   const size_t at=size_t(y)*resolution+x;
   const std::array corners{at,at+1,at+resolution,at+resolution+1};
   const std::array alpha{color->rgba[corners[0]*4+3]/255.,color->rgba[corners[1]*4+3]/255.,
       color->rgba[corners[2]*4+3]/255.,color->rgba[corners[3]*4+3]/255.};
   const auto [min_alpha,max_alpha]=std::minmax_element(alpha.begin(),alpha.end());
   for(size_t k=0;k<3;++k){
    std::array<double,4> straight;
    double local=0;
    for(size_t c=0;c<4;++c){
     straight[c]=decode[k][emission->rgba[corners[c]*4+k]];
     local=std::max(local,std::abs(alpha[c]*straight[c]-native[corners[c]][k]));
    }
    const auto [min_rgb,max_rgb]=std::minmax_element(straight.begin(),straight.end());
    error[k]=std::max(error[k],local+(*max_alpha-*min_alpha)*(*max_rgb-*min_rgb)*.25);
   }
  }
 }
 for(size_t k=0;k<3;++k){
  const double bound=error[k]+upper[k]*result.maximum_coverage_error;
  if(bound>std::max(1.,reference_peak[k])*(3./255.))
   throw std::invalid_argument("VRM1 separate HDR paint exceeds its continuous radiance error budget");
  result.maximum_linear_error=std::max(result.maximum_linear_error,bound);
  result.linear_error[k]=bound;
 }
 if(base.project)result.maximum_base_error=project_vrm1_emission_base(object,*color,reserve,cancelled);
 if(base.painted)result.maximum_base_error=base.painted_error;
 result.coverage.image=std::move(color);
 result.emission.image=std::move(emission);
 for(auto *view:{&result.coverage,&result.emission}){
  view->wrap_s=view->wrap_t=33071;
  view->min_filter=view->mag_filter=9729;
 }
 return result;
}
Vrm1JointPaint compile_vrm1_joint_paint(const Vrm1ExpressionLayer &base,const Vrm1EmissionLayer &hdr,
    size_t max_working_bytes,const std::function<bool()> &cancelled){
 const auto &color=*base.image;
 const auto &emission=*hdr.coverage.image;
 if(color.width!=emission.width||color.height!=emission.height||color.width<2||color.height<2||
    color.rgba.size()!=emission.rgba.size())
  throw std::logic_error("VRM1 independent paint layers lost their shared atlas");
 const size_t cells=size_t(color.width-1)*(color.height-1);
 const size_t work_limit=SourceUvBakeOptions{}.max_sample_operations;
 if(color.rgba.size()>max_working_bytes/2||cells>work_limit/8)
  throw std::length_error("VRM1 joint paint exceeds its working or sampling budget");
 auto color_only=std::make_shared<Image>(color),overlap=std::make_shared<Image>(color);
 for(size_t i=3;i<color.rgba.size();i+=4){
  if((i&16383)==3)stop(cancelled);
  const double c=color.rgba[i]/255.,e=emission.rgba[i]/255.;
  const double joint=c*e;
  const double color_alpha=joint<1?c*(1-e)/(1-joint):0;
  color_only->rgba[i]=uint8_t(std::lround(color_alpha*255));
  overlap->rgba[i]=uint8_t(std::lround(joint*255));
 }
 using Corners=std::array<double,4>;
 const auto elevate=[](const Corners &p,int x,int y){
  return std::lerp(std::lerp(p[0],p[1],x*.5),std::lerp(p[2],p[3],x*.5),y*.5);
 };
 const auto product=[](const Corners &a,const Corners &b,int x,int y){
  double sum=0;
  for(int j=std::max(0,y-1);j<=std::min(1,y);++j)
   for(int i=std::max(0,x-1);i<=std::min(1,x);++i)
    sum+=a[2*j+i]*b[2*(y-j)+x-i];
  return sum*(x==1?.5:1.)*(y==1?.5:1.);
 };
 constexpr std::array choose2{1.,2.,1.};
 constexpr std::array choose3{1.,3.,3.,1.};
 size_t work=cells*8;
 Vrm1JointPaint result;
 for(size_t y=0;y+1<color.height;++y){
  stop(cancelled);
  for(size_t x=0;x+1<color.width;++x){
   const auto at=y*color.width+x;
   const std::array corners{at,at+1,at+color.width,at+color.width+1};
   const auto alpha=[&](const Image &image){
    Corners values;
    for(unsigned k=0;k<4;++k)values[k]=image.rgba[4*corners[k]+3]/255.;
    return values;
   };
   const auto c=alpha(color),e=alpha(emission);
   if(c==Corners{}||e==Corners{})continue;
   if(work_limit-work<144)
    throw std::length_error("VRM1 joint paint exceeds its continuous proof work budget");
   work+=144;
   const auto b=alpha(*color_only),j=alpha(*overlap);
   // Base receives A = j + (1-j)b. Its error against the independently
   // encoded alpha c is degree two on each filter cell. HDR receives
   // e(1-A)+j, so its error is (j-ce) - e(A-c), which is degree three.
   std::array<double,9> color_error,overlap_error;
   for(int v=0;v<3;++v)for(int u=0;u<3;++u){
    const auto combined=elevate(j,u,v);
    const auto index=3*v+u;
    color_error[index]=combined+elevate(b,u,v)-product(b,j,u,v)-elevate(c,u,v);
    overlap_error[index]=combined-product(c,e,u,v);
    result.color_weight_error=std::max(result.color_weight_error,std::abs(color_error[index]));
   }
   // Bernstein controls bound the entire cell. Elevate j-ce and multiply
   // the color residual by e using the same degree-two × degree-one weights.
   for(int v=0;v<4;++v)for(int u=0;u<4;++u){
    double residual=0;
    for(int row=std::max(0,v-2);row<=std::min(1,v);++row)
     for(int col=std::max(0,u-2);col<=std::min(1,u);++col){
      const auto index=3*(v-row)+u-col;
      residual+=choose2[v-row]*choose2[u-col]*
          (overlap_error[index]-e[2*row+col]*color_error[index]);
     }
    result.emission_weight_error=std::max(result.emission_weight_error,
        std::abs(residual)/(choose3[v]*choose3[u]));
   }
  }
 }
 constexpr double round=64*std::numeric_limits<float>::epsilon();
 const auto gain=std::max(base.maximum_background_coefficient,base.maximum_shade_coefficient);
 result.base_error=base.blend_error+base.lighting_bound*gain*(result.color_weight_error+round)+
     (base.maximum_background_coefficient+.25)*hdr.maximum_base_error.value_or(0);
 if(result.base_error>3./255.)
  throw std::invalid_argument("VRM1 joint paint exceeds the continuous base-color error budget");
 for(size_t k=0;k<3;++k){
  const double error=hdr.linear_error[k]+(result.emission_weight_error+round)*
      std::max(hdr.source_peak[k],hdr.paint_peak[k]);
  if(error>std::max(1.,hdr.reference_peak[k])*(3./255.))
   throw std::invalid_argument("VRM1 joint paint exceeds the continuous HDR radiance error budget in channel "+
       std::to_string(k)+": error="+std::to_string(error)+", weight error="+std::to_string(result.emission_weight_error)+
       ", separate-pass error="+std::to_string(hdr.linear_error[k]));
  result.hdr_error=std::max(result.hdr_error,error);
 }
 result.color=hdr.coverage;result.color.image=std::move(color_only);
 result.overlap=hdr.coverage;result.overlap.image=std::move(overlap);
 return result;
}
EmissionInterchangeImage canonical_paint_emission_field(const SculptObject &object,
    const std::function<bool()> &cancelled) {
 return materialize(canonical_paint_emission_raster(object,cancelled,false));
}
EmissionInterchangeImage native_paint_emission_field(const SculptObject &object,
    const std::function<bool()> &cancelled) {
 return materialize(native_paint_emission_raster(object,cancelled,false));
}
EmissionInterchangeImage baked_emission_field(const SculptObject &object,const std::function<bool()> &cancelled,bool authored_mtoon){
 if(!object.mesh_active||!object.painted||!object.painted->baked()||!object.painted->baked()->emission_field)
  throw std::invalid_argument("Resolved FLOAT replay needs its actual current baked field owner");
 return materialize(owning_raster(object,cancelled,authored_mtoon,false));
}
std::shared_ptr<const TextureMaps> EmissionExportAccess::other_channels(const PaintedMesh &paint,Material material,const std::function<bool()> &cancelled){auto detached=without_emission(paint);material.emissive={};return detached->composite(material,cancelled);}
bool requires_native_emission_package(const Scene &scene,const std::function<bool()> &cancelled){
 stop(cancelled);SceneEmissionFeatureProbe feature(scene);const auto value=scene.encode();
 if(feature.float_emitted())return true;
 size_t visited=0;
 auto physical=[&](auto &&self,const nlohmann::json &node)->bool{if((++visited&4095)==0)stop(cancelled);if(node.is_object()){const auto direct=node.find("physical_emission");if(direct!=node.end()&&(direct->is_boolean()?direct->get<bool>():!direct->is_null()))return true;if(node.contains("physical_emission_tiles")&&!node.at("physical_emission_tiles").empty())return true;if(node.contains("emissive")){const auto &v=node.at("emissive");if(v.is_array()&&v.size()==3)for(const auto &n:v)if(n.is_number()&&n.get<double>()>1)return true;}if(node.contains("native_reference")){const auto &v=node.at("native_reference");if(v.is_object()&&v.contains("emission"))for(const auto &n:v.at("emission"))if(n.get<double>()>1)return true;}for(const auto &child:node.items())if(self(self,child.value()))return true;}else if(node.is_array())for(const auto &child:node)if(self(self,child))return true;return false;};const bool result=physical(physical,value);stop(cancelled);return result;
}
bool has_prepared_bake_material(const Scene &scene) noexcept {
 return std::ranges::any_of(scene.objects(),[](const auto &object){
  return object.visible&&prepared_color_bake(object);
 });
}
bool prepared_vrm1_bake_material(const SculptObject &object) noexcept {
 const auto &binding=object.material_bindings;
 return prepared_color_bake(object)&&binding&&binding->has_mtoon&&binding->material.version()==MToonVersion::V1&&
     object.appearance&&object.appearance->asset&&
     std::ranges::find(object.appearance->asset->extensions_used,"VRMC_vrm")!=object.appearance->asset->extensions_used.end();
}
static void validate_texture_set_surface(const ObjectSurface &surface,const SculptObject &owner,
    const Scene &scene,const std::function<bool()> &cancelled){
 const auto &plan=surface.texture_set_surface;
 const auto same=[](const auto &a,const auto &b){return a==b&&!a.owner_before(b)&&!b.owner_before(a);};
 if(!plan||!owner.painted||!owner.visible||plan->object()!=owner.id||
    !same(plan->collection(),owner.texture_sets)||!same(plan->geometry(),owner.painted->mesh_owner())||
    !same(plan->deformation(),owner.deformation)||!same(surface.deformation,owner.deformation)||
    !same(surface.rig_source,owner.rig_source)||
    surface.world_matrix().float_matrix()!=scene.world_matrix(owner.id).float_matrix())
  throw std::invalid_argument("Texture-set HDR surface differs from its immutable native source");
 plan->authenticate_owner(plan);
 const auto material_key=[](const Material &m){
  return std::tie(m.name,m.color,m.metallic,m.roughness,m.emissive,m.toon,m.double_sided,
      m.alpha,m.alpha_cutoff,m.unlit);
 };
 for(const auto &field:plan->fields()){
  stop(cancelled);
  const auto native=texture_set_view(owner,field.id);
  if(field.name!=native.name||material_key(field.material)!=material_key(native.material)||
     !same(field.domain,native.domain)||!same(field.source,native.source)||
     !same(field.appearance,native.appearance)||!same(field.material_bindings,native.material_bindings)||
     !same(field.bake_recipe,native.bake_recipe)||
     !TextureSetPaintAccess::same_current(*field.painted,*native.painted))
   throw std::invalid_argument("Texture-set HDR member differs from the current native scene");
 }
}
EmissionExportPrepared prepare_emission_export(std::span<const ObjectSurface> objects,const NativeEmissionExport &options,const std::function<bool()> &cancelled,bool authored_mtoon,bool independent_normal_roles){
 stop(cancelled);if(!options.scene||!options.allow_measured_core_fallback)throw std::invalid_argument("HDR export needs its immutable Scene and explicit measured fallback permission");options.scene->validate();
 size_t field_pixels=0;
 bool texture_set_hdr=false;
 bool prepared_source_hdr=false;
 std::set<uint64_t> retained_vrm1;
 const auto charge_pixels=[&](uint32_t resolution){
  const auto required=size_t(resolution)*resolution;
  if(required>emission_stream_pixels-field_pixels)
   throw std::length_error("Aggregate HDR sample count exceeds streaming budget");
  field_pixels+=required;
 };
 const auto prepare_colors=[&](const SculptObject &owner){
  return authored_mtoon?prepared_vrm1_bake_material(owner):prepared_color_bake(owner);
 };
 for(const auto &surface:objects){
  stop(cancelled);
  const auto &owner=options.scene->object(surface.id);
  if(owner.texture_sets){
   validate_texture_set_surface(surface,owner,*options.scene,cancelled);
   for(const auto &field:surface.texture_set_surface->fields())
    if(!field.domain->triangles().empty()&&texture_set_physical_emission(field)){
     charge_pixels(field.painted->resolution());
     texture_set_hdr=true;
    }
   continue;
  }
  const bool prepared_color=prepare_colors(owner);
  if(!object_has_hdr(owner)&&!prepared_color)continue;
  if(!owner.mesh_active||!owner.painted)throw std::invalid_argument("HDR export requires its editable mesh owner");
  if(authored_mtoon&&vrm1_source_paint(owner,cancelled)){
   retained_vrm1.insert(owner.id);
   continue;
  }
  prepared_source_hdr|=prepared_color||(!authored_mtoon&&owner.painted->source_sampling_prepared());
  charge_pixels(owner.painted->resolution());
 }
 std::shared_ptr<EmissionExportProof> proof;
 EmissionExportPrepared result;result.authored_mtoon=authored_mtoon;
 result.streaming=texture_set_hdr||prepared_source_hdr||field_pixels>emission_dense_bytes/sizeof(EmissionExrPixel);
 result.surfaces.assign(objects.begin(),objects.end());std::set<uint64_t> identities;
 for(size_t i=0;i<objects.size();++i){stop(cancelled);const auto &surface=objects[i];const auto &owner=options.scene->object(surface.id);if(owner.texture_sets){
  if(!identities.insert(surface.id).second)throw std::invalid_argument("Repeated HDR export object");
  result.ids.push_back(surface.id);
  if(!proof){proof=std::shared_ptr<EmissionExportProof>(new EmissionExportProof);proof->scene=options.scene;}
  proof->texture_sets.emplace_back(surface.id,surface.texture_set_surface);
  for(const auto &field:surface.texture_set_surface->fields())
   if(!field.domain->triangles().empty()&&texture_set_physical_emission(field)){
    EmissionExportImage entry;
    entry.object=owner.id;
    entry.texture_set=field.id;
    entry.image.width=entry.image.height=field.painted->resolution();
    entry.image.version=2;
    result.images.push_back(std::move(entry));
   }
  continue;
 }
 const auto source_mesh=owner.mesh_active?Mesh{}:surface_mesh(*owner.volume,cancelled);
 const auto &expected=owner.mesh_active?owner.painted->mesh():source_mesh;
 if(!identities.insert(surface.id).second||!same_mesh(surface.mesh,expected)||
    surface.material.name!=owner.material.name||surface.material.toon!=owner.material.toon||
    surface.material.color!=owner.material.color||surface.material.emissive!=owner.material.emissive||
    surface.material.metallic!=owner.material.metallic||surface.material.roughness!=owner.material.roughness||
    surface.material.unlit!=owner.material.unlit||surface.material.alpha!=owner.material.alpha||
    surface.material.alpha_cutoff!=owner.material.alpha_cutoff||surface.material.double_sided!=owner.material.double_sided||
    surface.deformation!=owner.deformation||surface.appearance!=owner.appearance||
    surface.material_bindings!=owner.material_bindings||
    surface.world_matrix().float_matrix()!=options.scene->world_matrix(owner.id).float_matrix())
  throw std::invalid_argument("HDR export surface does not match its immutable native source");
 result.ids.push_back(surface.id);
 auto &safe=result.surfaces[i];
 if(retained_vrm1.contains(surface.id)){
  prepare_vrm1_source_emission_view(owner,safe,cancelled);
  continue;
 }
 const bool prepared_color=prepare_colors(owner);
 if(!object_has_hdr(owner)&&!prepared_color){
  if(owner.mesh_active&&owner.painted&&owner.painted->source_sampling_prepared()){
   // The immutable Scene owns the contributions even when two surfaces share source maps.
   auto view=source_baked_preview(owner,cancelled);
   if(!view)view=owner.painted->preview(owner.material,cancelled);
   if(!authored_mtoon||(view->overlay&&view->overlay->empty())){
    safe.textures=std::move(view);
    source_paint_export(*owner.painted,safe,cancelled,SourcePaintExport::Standard);
   }
  }
  continue;
 }
 const bool native_domain=owner.material_bindings&&bool(owner.material_bindings->native_paint_sampling);const auto canonical=owner.material_bindings?owner.material_bindings->canonical_paint_sampling:nullptr;
 if(native_domain||canonical){if(surface.material_bindings.owner_before(owner.material_bindings)||owner.material_bindings.owner_before(surface.material_bindings))throw std::invalid_argument("Native HDR borrowed a foreign material control block");if(surface.deformation.owner_before(owner.deformation)||owner.deformation.owner_before(surface.deformation)||surface.rig_source!=owner.rig_source||surface.rig_source.owner_before(owner.rig_source)||owner.rig_source.owner_before(surface.rig_source))throw std::invalid_argument("Native HDR borrowed a foreign current model control block");const auto attachment=owner.painted->paint_sampling_attachment();if(attachment!=surface.paint_sampling_attachment||attachment.owner_before(surface.paint_sampling_attachment)||surface.paint_sampling_attachment.owner_before(attachment)||surface.paint_corner_coordinates!=attachment->domain()->corner_coordinates(owner.painted->mesh()))throw std::invalid_argument("Native HDR surface borrowed another paint coordinate owner");}
 EmissionExportImage entry;
 entry.object=surface.id;
 entry.native_paint_domain=native_domain;
 entry.canonical_paint_domain=canonical;
 if(prepared_color||(!authored_mtoon&&owner.painted->source_sampling_prepared()))
  entry.prepared_source_mesh=owner.painted->mesh_owner();
 const auto &binding=owner.material_bindings;
 const bool prepared_mtoon=entry.prepared_source_mesh&&binding&&binding->has_mtoon&&
     binding->material.version()==MToonVersion::V1;
 if(prepared_mtoon&&!owner.appearance)
  throw std::invalid_argument("Prepared MToon1 HDR requires its original imported material");
 entry.authored_mtoon=authored_mtoon||(prepared_mtoon&&!prepared_color);
 if(prepared_mtoon)entry.prepared_mtoon_bake=owner.painted->baked();
 auto &image=entry.image;
 if(result.streaming){
  auto source=export_emission_raster(owner,cancelled,entry.authored_mtoon,bool(entry.prepared_source_mesh));
  image.width=image.height=source.resolution;
  image.version=source.version;
 }else image=materialize(owning_raster(owner,cancelled,authored_mtoon,false));
 safe.material.emissive={};
 if(prepared_mtoon&&!prepared_color)safe.material.unlit=false;
 if(prepared_color)prepared_bake_hdr_export(owner,safe,entry,cancelled);
 else if(entry.prepared_source_mesh){
  if(owner.painted->baked())entry.prepared_mtoon_shade=source_baked_hdr_export(owner,safe,cancelled,
      independent_normal_roles?&entry.prepared_core_normal:nullptr);
  else{
   auto paint=EmissionExportAccess::without_emission(*owner.painted);
   safe.textures=paint->preview(safe.material,cancelled);
   source_paint_export(*paint,safe,cancelled,SourcePaintExport::StandardHdr);
  }
 }else safe.textures=EmissionExportAccess::other_channels(*owner.painted,safe.material,cancelled);
 if(safe.material_bindings&&!native_domain&&!canonical){auto binding=std::make_shared<SourceMaterialBindings>(*safe.material_bindings);binding->physical_emission.reset();binding->native_reference.emission={};safe.material_bindings=std::move(binding);}
 if(native_domain||canonical){if(!proof){proof=std::shared_ptr<EmissionExportProof>(new EmissionExportProof);proof->scene=options.scene;}proof->entries.push_back({safe.id,safe.material,safe.textures,safe.material_bindings});}
 result.images.push_back(std::move(entry));}
 if(proof)result.proof=std::move(proof);return result;
}
void finish_emission_export(GltfDocument &document,EmissionExportPrepared &prepared,const NativeEmissionExport &options,size_t max_bytes,const std::function<bool()> &cancelled,bool attach_native){
 using Json=nlohmann::json;if(prepared.proof&&(prepared.proof->scene!=options.scene||prepared.proof->scene.owner_before(options.scene)||options.scene.owner_before(prepared.proof->scene)))throw std::invalid_argument("Native HDR finisher borrowed another owning Scene");auto &j=document.json;auto &binary=document.binary;
 struct EmissionResponse {
  EmissionRgb initial, neutral;
  std::array<double,3> scale;
  bool bound=false;
 };
 std::map<int,EmissionResponse> responses;
 const bool native_domains=std::any_of(prepared.images.begin(),prepared.images.end(),[](const auto &entry){return entry.native_paint_domain||entry.canonical_paint_domain||entry.prepared_source_mesh;});
 for(auto &entry:prepared.images){stop(cancelled);const auto found=std::find(prepared.ids.begin(),prepared.ids.end(),entry.object);if(found==prepared.ids.end())throw std::logic_error("Missing HDR export object");const auto i=size_t(found-prepared.ids.begin());auto &identity=document.objects.at(i);entry.node=identity.node;
  if(entry.texture_set){
   const auto &primitives=j.at("meshes").at(identity.mesh).at("primitives");
   const auto member=std::find_if(primitives.begin(),primitives.end(),[&](const auto &primitive){
    return primitive.at("extras").at("dome_sculpt_texture_set").at("id")==*entry.texture_set;
   });
   if(member==primitives.end())throw std::logic_error("Texture-set HDR lost its emitted material");
   entry.material=member->at("material").get<int>();
   const auto &material=j.at("materials").at(entry.material);
   const auto &receipt=material.at("extras").at("domeSculptPortableEmission");
   entry.texcoord=material.at("emissiveTexture").value("texCoord",0u);
   const auto extensions=material.find("extensions");
   entry.authored_mtoon=extensions!=material.end()&&extensions->contains("VRMC_materials_mtoon");
   if(extensions!=material.end()&&extensions->contains("KHR_materials_emissive_strength"))
    entry.fallback_strength=extensions->at("KHR_materials_emissive_strength").at("emissiveStrength").get<float>();
   entry.fallback_factor=material.at("emissiveFactor").get<std::array<float,3>>();
   entry.maximum_absolute_error=receipt.at("maximumAbsoluteError").get<double>();
   entry.maximum_relative_error=receipt.at("maximumRelativeError").get<double>();
   entry.erased_nonzero_samples=receipt.at("erasedNonzeroSamples").get<size_t>();
   continue;
  }
  if(native_domains){
   if(identity.mesh<0||identity.node<0||j.at("nodes").at(identity.node).at("mesh")!=identity.mesh)throw std::logic_error("Native HDR lost its actual emitted object mapping");
   size_t users=0;for(const auto &node:j.at("nodes"))if(node.contains("mesh")&&node.at("mesh")==identity.mesh)++users;
   if(users>1){if(j.at("meshes").size()>=65536)throw std::length_error("Native HDR mesh table exceeds policy");auto copy=j.at("meshes").at(identity.mesh);identity.mesh=int(j.at("meshes").size());j["meshes"].push_back(std::move(copy));j["nodes"][identity.node]["mesh"]=identity.mesh;}
   auto &primitives=j["meshes"][identity.mesh]["primitives"];
   if(primitives.size()!=1+size_t(identity.prepared_mtoon_back_material.has_value()))
    throw std::invalid_argument("Native HDR lost its emitted surface primitives");
   const auto old=primitives[0].at("material");users=0;for(const auto &mesh:j.at("meshes"))for(const auto &primitive:mesh.at("primitives"))if(primitive.contains("material")&&primitive.at("material")==old)++users;
   if(users>1){if(j.at("materials").size()>=65536)throw std::length_error("Native HDR material table exceeds policy");auto copy=j.at("materials").at(old.get<size_t>());identity.material=int(j.at("materials").size());j["materials"].push_back(std::move(copy));primitives[0]["material"]=identity.material;}
  }
  entry.material=j.at("meshes").at(identity.mesh).at("primitives").at(0).at("material").get<int>();auto &material=j.at("materials").at(entry.material);
  if(entry.native_paint_domain||entry.canonical_paint_domain){const auto &info=material.at("emissiveTexture");entry.texcoord=info.value("texCoord",0u);if(entry.texcoord>7||info.contains("extensions"))throw std::invalid_argument("Native HDR needs its genuine untransformed emitted paint coordinate");}
  if(entry.prepared_source_mesh)entry.texcoord=identity.prepared_emission_texcoord.value();
  const auto write_fallback=[&](EmissionExportImage &entry,Json &material,bool native_record){
  const size_t total=size_t(entry.image.width)*entry.image.height;
  std::optional<EmissionExportRaster> source, coefficients;
  std::vector<EmissionExrPixel> rows, response_rows;
  float source_strength=1;
  if(prepared.streaming){
   const auto &owner=options.scene->object(entry.object);
   source=export_emission_raster(owner,cancelled,entry.authored_mtoon,bool(entry.prepared_source_mesh));
   if(entry.image.width!=source->resolution||entry.image.height!=source->resolution||entry.image.version!=source->version)
    throw std::invalid_argument("HDR raster changed after owning preparation");
   constexpr size_t fallback_bytes=256u*1024*1024;
   const auto scratch=size_t(source->resolution)*16*sizeof(EmissionExrPixel);
   const auto png_forecast=total*4+total/8+1024*1024;
   size_t working=source->working_bytes+scratch;
   if(entry.expression&&std::ranges::any_of(entry.expression->animated,std::identity{})){
    coefficients=raster(owner,cancelled,true,false,true,true,true);
    source_strength=owner.material_bindings->material.parameters.emission_strength;
    working+=coefficients->working_bytes+scratch;
    response_rows.resize(size_t(source->resolution)*16);
   }
   if(working>fallback_bytes||total*4+png_forecast>fallback_bytes-working)
    throw std::length_error("HDR portable fallback exceeds working budget");
   rows.resize(size_t(source->resolution)*16);
  }
  const auto visit=[&](const auto &pixels){
   if(!source){pixels(size_t(0),std::span<const EmissionExrPixel>(entry.image.pixels));return;}
   for(uint32_t y=0;y<entry.image.height;y+=16){
    stop(cancelled);
    const auto count=size_t(entry.image.width)*std::min(16u,entry.image.height-y);
    auto samples=std::span(rows).first(count);
    source->read(y,samples);
    pixels(size_t(y)*entry.image.width,std::span<const EmissionExrPixel>(samples));
   }
  };
  std::array<float,3> peak{};
  visit([&](size_t,std::span<const EmissionExrPixel> pixels){
   for(const auto &pixel:pixels)for(size_t k=0;k<3;++k)peak[k]=std::max(peak[k],pixel[k]);
  });
  std::array<PortableExpressionBasis,3> channels{};
  if(coefficients)for(uint32_t y=0;y<entry.image.height;y+=16){
   const size_t count=size_t(entry.image.width)*std::min(16u,entry.image.height-y);
   auto field=std::span(response_rows).first(count);
   coefficients->read(y,field);
   for(const auto &pixel:field)for(size_t k=0;k<3;++k){
    if(!entry.expression->animated[k])continue;
    const auto slope=pixel[k];
    const auto fixed=float(double(pixel[3+k])*source_strength+pixel[6+k]);
    if(!channels[k].include(slope,fixed))
     throw std::invalid_argument("VRM1 Bake emission expression needs independent fixed and responsive textures");
   }
  }
  const float normalizer=std::max({1.f,peak[0],peak[1],peak[2]});const bool vrm0=prepared.authored_mtoon&&j.contains("extensions")&&j.at("extensions").contains("VRM");const bool unlit=material.contains("extensions")&&material.at("extensions").contains("KHR_materials_unlit");const float strength=unlit?1.f:normalizer;const float typed_strength=vrm0?normalizer:strength;entry.fallback_strength=strength;for(size_t k=0;k<3;++k)entry.fallback_factor[k]=peak[k]/normalizer;Image image;image.width=entry.image.width;image.height=entry.image.height;image.rgba.resize(total*4);
  ResolvedFallbackMetrics measured;
  visit([&](size_t offset,std::span<const EmissionExrPixel> pixels){
   if(coefficients)coefficients->read(uint32_t(offset/entry.image.width),std::span(response_rows).first(pixels.size()));
   for(size_t i=0;i<pixels.size();++i){const auto p=offset+i;if((p&1023)==0)stop(cancelled);for(size_t k=0;k<3;++k){
    const float actual=pixels[i][k];
    const float normalized=channels[k].maximum_source?response_rows[i][k]/channels[k].maximum_source:peak[k]>0?actual/peak[k]:0;
    const auto q=uint8_t(std::clamp(std::lround(srgb(normalized)*255),0l,255l));image.rgba[p*4+k]=q;
    if(entry.image.version==2){
      measured.sample(actual,resolved_fallback_radiance(q,entry.fallback_factor[k],strength,unlit));
    }else{
      // Exact original F32 calculation/wire for legacy interpretation1.
      const float restored=legacy_fallback_radiance(q,entry.fallback_factor[k],strength,unlit);
      const float error=std::abs(actual-restored);
      entry.maximum_absolute_error=std::max(entry.maximum_absolute_error,double(error));
      if(actual>0){entry.maximum_relative_error=std::max(entry.maximum_relative_error,double(error/actual));if(restored==0)++entry.erased_nonzero_samples;}
    }
  }image.rgba[p*4+3]=255;}
  });
  if(entry.expression){
   EmissionResponse response{entry.expression->initial,entry.fallback_factor,{}};
   for(size_t k=0;k<3;++k)response.scale[k]=double(channels[k].maximum_source)/strength;
   responses.emplace(entry.material,response);
   if(identity.prepared_mtoon_back_material)
    responses.emplace(int(*identity.prepared_mtoon_back_material),response);
  }
  if(entry.image.version==2){entry.maximum_absolute_error=measured.maximum_absolute_error;entry.maximum_relative_error=measured.maximum_relative_error;entry.erased_nonzero_samples=measured.erased_nonzero_samples;}

  if(entry.prepared_uv)require_prepared_vrm1_uv_image(image,*entry.prepared_uv,cancelled);
  const auto png=image.png();size_t padding=(4-binary.size()%4)%4;if(binary.size()>max_bytes||padding>max_bytes-binary.size()||png.size()>max_bytes-binary.size()-padding)throw std::length_error("HDR fallback exceeds output budget");binary.insert(binary.end(),padding,0);const auto offset=binary.size();binary.insert(binary.end(),png.begin(),png.end());const auto view=j["bufferViews"].size();j["bufferViews"].push_back({{"buffer",0},{"byteOffset",offset},{"byteLength",png.size()}});const auto im=j["images"].size();j["images"].push_back({{"bufferView",view},{"mimeType","image/png"}});const auto sampler=j["samplers"].size();j["samplers"].push_back({{"wrapS",33071},{"wrapT",33071},{"minFilter",9729},{"magFilter",9729}});const auto texture=j["textures"].size();j["textures"].push_back({{"source",im},{"sampler",sampler}});Json info={{"index",texture}};if(entry.texcoord)info["texCoord"]=entry.texcoord;
  if(entry.prepared_uv)bind_prepared_vrm1_uv(info,*entry.prepared_uv,entry.texcoord,
      identity.prepared_uv_carrier.value_or(entry.texcoord));
  material["emissiveTexture"]=std::move(info);material["emissiveFactor"]=entry.fallback_factor;if(!unlit&&strength>1){material["extensions"]["KHR_materials_emissive_strength"]={{"emissiveStrength",strength}};auto &used=j["extensionsUsed"];if(used.is_null())used=Json::array();if(std::find(used.begin(),used.end(),"KHR_materials_emissive_strength")==used.end())used.push_back("KHR_materials_emissive_strength");}else if(material.contains("extensions"))material["extensions"].erase("KHR_materials_emissive_strength");
  if(vrm0){auto &properties=j.at("extensions").at("VRM").at("materialProperties").at(size_t(entry.material));auto previous=properties["vectorProperties"].value("_EmissionColor",Json::array({0,0,0,1}));const auto alpha=previous.is_array()&&previous.size()==4?previous[3]:Json(1);properties["vectorProperties"]["_EmissionColor"]={entry.fallback_factor[0]*typed_strength,entry.fallback_factor[1]*typed_strength,entry.fallback_factor[2]*typed_strength,alpha};properties["textureProperties"]["_EmissionMap"]=texture;}
  if(!native_record&&(!material.contains("extras")||material.at("extras").is_object()))
   material["extras"]["domeSculptPortableEmission"]={{"version",1},
      {"evaluation","finite-source-bake"},{"errorScope","encoded-texel-quantization"},
      {"maximumAbsoluteTexelQuantizationError",entry.maximum_absolute_error},
      {"maximumRelativeTexelQuantizationError",entry.maximum_relative_error},
      {"erasedNonzeroTexelSamples",entry.erased_nonzero_samples},{"lossless",false}};
  return std::pair{strength,unlit};
  };
  const auto copy_back_emission=[&](const Json &front){
    if(!identity.prepared_mtoon_back_material)return;
    auto &back=j.at("materials").at(*identity.prepared_mtoon_back_material);
    back["emissiveTexture"]=front.at("emissiveTexture");
    back["emissiveFactor"]=front.at("emissiveFactor");
    if(front.contains("extras")&&front.at("extras").contains("domeSculptPortableEmission"))
      back["extras"]["domeSculptPortableEmission"]=front.at("extras").at("domeSculptPortableEmission");
    if(const auto ext=front.at("extensions").find("KHR_materials_emissive_strength");
       ext!=front.at("extensions").end())back["extensions"]["KHR_materials_emissive_strength"]=*ext;
  };
  const auto [strength,unlit]=write_fallback(entry,material,attach_native);
  if(entry.authored_mtoon&&!identity.prepared_mtoon_variant)copy_back_emission(material);
  if(identity.prepared_mtoon_variant){
    auto &variant=j.at("materials").at(*identity.prepared_mtoon_variant);
    if(entry.prepared_mtoon_color.image){
      if(!prepared.streaming)throw std::logic_error("Prepared MToon emission requires its owning stream");
      EmissionExportImage typed;
      typed.object=entry.object;
      typed.material=int(*identity.prepared_mtoon_variant);
      typed.image.width=entry.image.width;typed.image.height=entry.image.height;
      typed.image.version=entry.image.version;
      typed.prepared_source_mesh=entry.prepared_source_mesh;
      typed.authored_mtoon=true;
      typed.texcoord=entry.texcoord;
      write_fallback(typed,variant,false);
      copy_back_emission(variant);
      continue;
    }
    variant["emissiveTexture"]=material.at("emissiveTexture");
    variant["emissiveFactor"]=material.at("emissiveFactor");
    if(!attach_native)variant["extras"]["domeSculptPortableEmission"]=material.at("extras").at("domeSculptPortableEmission");
    if(!unlit&&strength>1)
      variant["extensions"]["KHR_materials_emissive_strength"]={{"emissiveStrength",strength}};
    else variant["extensions"].erase("KHR_materials_emissive_strength");
  }
 }
 if(!responses.empty()){
  auto &definitions=j.at("extensions").at("VRMC_vrm").at("expressions");
  for(const auto *table:{"preset","custom"})if(definitions.contains(table))
   for(auto &expression:definitions.at(table))if(expression.contains("materialColorBinds"))
    for(auto &bind:expression.at("materialColorBinds")){
     stop(cancelled);
     if(bind.at("type")!="emissionColor")continue;
     const auto found=responses.find(bind.at("material").get<int>());
     if(found==responses.end())continue;
     auto &response=found->second;
     response.bound=true;
     auto &target=bind.at("targetValue");
     for(size_t k=0;k<3;++k){
      const double value=response.neutral[k]+response.scale[k]*(double(target.at(k).get<float>())-response.initial[k]);
      if(!std::isfinite(value)||std::abs(value)>1e20)
       throw std::invalid_argument("VRM1 Bake emission expression exceeds finite representation");
      target[k]=value;
     }
    }
  for(const auto &[material,response]:responses)
   if(!response.bound)throw std::invalid_argument("VRM1 Bake emission expression lost its emitted material binding");
 }
 if(attach_native)attach_native_emission(document,options,prepared.ids,prepared.images,max_bytes,cancelled,prepared.streaming);
 const uint64_t complete=28+((uint64_t(document.json.dump().size())+3)&~uint64_t(3))+((uint64_t(document.binary.size())+3)&~uint64_t(3));if(complete>max_bytes)throw std::length_error("Complete HDR GLB/VRM container exceeds output budget");
}
}
namespace dome {
std::vector<ObjectSurface> emission_export_surfaces(const Scene &scene,const std::function<bool()> &cancelled){
 auto detached=scene.snapshot();
 for(const auto &original:scene.objects()){
  if(cancelled&&cancelled())throw std::runtime_error("HDR export surface extraction cancelled");
  if(!original.visible||original.texture_sets)continue;
  if(!detail::object_has_hdr(original))continue;
  if(original.painted&&(original.painted->source_sampling_prepared()||detail::prepared_color_bake(original))&&original.painted->baked())continue;
  auto &object=detached.object(original.id);
  if(object.painted&&object.painted->has_physical_emission())
   object.painted=detail::EmissionExportAccess::without_emission(*object.painted);
  object.material.emissive={};
  if(object.material_bindings){
   auto binding=std::make_shared<SourceMaterialBindings>(*object.material_bindings);
   binding->physical_emission.reset();
   if(!binding->native_paint_sampling&&!binding->canonical_paint_sampling)binding->native_reference.emission={};
   object.material_bindings=std::move(binding);
  }
 }
 auto surfaces=detached.preview_surface_bundles(cancelled,{});
 for(auto &surface:surfaces){
  const auto &original=scene.object(surface.id);
  if(original.texture_sets)continue;
  surface.material=original.material;
  surface.material_bindings=original.material_bindings;
  surface.retopo_mtoon_export=detail::RetopoMToonExport::capture(original,cancelled);
  if(original.painted&&(original.painted->source_sampling_prepared()||detail::prepared_color_bake(original))&&original.painted->baked())continue;
  if(original.painted&&detail::object_has_hdr(original)){
   auto maps=std::make_shared<TextureMaps>(*surface.textures);
   maps->overlay=detail::PaintOverlayFactory::capture(*original.painted,cancelled);
   surface.textures=std::move(maps);
  }
 }
 return surfaces;
}
}
