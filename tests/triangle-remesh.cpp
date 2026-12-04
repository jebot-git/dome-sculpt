// SPDX-License-Identifier: GPL-3.0-or-later
// Reuse the genuine painted/posed fixture and unchanged voxel regression.
#define main legacy_voxel_main
#include "voxel-authoring.cpp"
#undef main
#include "dome/baked-emission.hpp"
#include "dome/mesh-processing.hpp"
#include "dome/polygon-color.hpp"
#include "dome/polygon-scene.hpp"
#include "dome/source-placement.hpp"
#include "cgltf.h"
#include "polygon-conversion.hpp"
#include "polygon-paint.hpp"
#include <condition_variable>
#include <mutex>
int legacy_remesh_main();
namespace triangle_gate {
std::mutex mutex;std::condition_variable changed;bool armed=false,entered=false,released=false;
void arm(){std::lock_guard lock(mutex);armed=true;entered=released=false;}
void wait(){std::unique_lock lock(mutex);if(!changed.wait_for(lock,std::chrono::seconds(10),[]{return entered;}))throw std::runtime_error("Actual remesh worker gate not reached");}
void release(){std::lock_guard lock(mutex);released=true;changed.notify_all();}
struct Release{~Release(){release();}};
}
extern "C" uint64_t real_triangle(dome::Scene&,float,const std::function<bool()>&)
 asm("__real__ZN4dome22create_triangle_remeshERNS_5SceneEfRKSt8functionIFbvEE");
extern "C" uint64_t wrapped_triangle(dome::Scene&,float,const std::function<bool()>&)
 asm("__wrap__ZN4dome22create_triangle_remeshERNS_5SceneEfRKSt8functionIFbvEE");
extern "C" uint64_t wrapped_triangle(dome::Scene &scene,float edge,const std::function<bool()> &cancelled){
 {std::unique_lock lock(triangle_gate::mutex);if(triangle_gate::armed){triangle_gate::armed=false;triangle_gate::entered=true;triangle_gate::changed.notify_all();triangle_gate::changed.wait(lock,[]{return triangle_gate::released;});}}
 return real_triangle(scene,edge,cancelled);
}
namespace {
size_t triangle_checks=0,triangle_failures=0;
void expect(bool ok,const char *message){++triangle_checks;check(ok,message);}
template<class F>bool rejected(F f){try{f();return false;}catch(const std::exception&){return true;}}
Scene shaped(int kind){
 auto s=source_scene();auto &o=s.active();o.name="Původní — 元の形";
 auto d=std::make_shared<DeformationState>(*o.deformation);d->morphs=MorphSet(o.painted->mesh());auto target=o.painted->mesh().positions;
 for(auto &p:target)p.z+=.35f*p.x+.035f;
 d->morphs->set_target(o.painted->mesh(),"slant",target);d->morph_weights={.4f};o.deformation=std::move(d);
 if(kind){std::array<double,16> m{kind==2?-1.15:1.15,.1,.05,0,.2,.8,.12,0,0,.15,1.1,0,0,0,0,1};o.affine_edit=std::make_shared<const NativeAffineEdit>(AffineTransform(m));}
 s.validate();return s;
}
void retained(const Scene &before,const Scene &after,uint64_t source){
 const auto &a=before.object(source),&b=after.object(source);
 expect(!b.visible&&a.name==b.name&&a.group==b.group&&a.affine_edit==b.affine_edit,"New polygon retains the genuine hidden source and placement identity");
 expect(a.painted->encode()==b.painted->encode()&&a.volume->encode()==b.volume->encode()&&a.deformation->encode(a.painted->mesh())==b.deformation->encode(b.painted->mesh()),"All original paint layers, rig, pose, morphs and volume remain exact");
 const auto &out=after.active();expect(out.id!=source&&out.mesh_active&&out.painted&&out.polygon&&out.polygon->active&&!out.deformation&&!out.appearance&&!out.material_bindings,"Actual isotropic kernel produces an independent editable polygon object");
 const auto &topology=out.polygon->topology;
 expect(topology.vertices().size()+topology.faces().size()==topology.edges().size()+2,
        "A closed sculpt becomes one connected logical shell across texture seams");
 const auto &paint=*out.painted;
 const auto &layers=paint.layers(), &original_layers=a.painted->layers();
 expect(paint.resolution()==a.painted->resolution()&&paint.active_layer()==a.painted->active_layer()&&
        layers.size()==original_layers.size()&&std::ranges::equal(layers,original_layers,[](const auto &x,const auto &y){
          return x.id==y.id&&x.name==y.name&&x.visible==y.visible&&x.opacity==y.opacity;
        }),"Remeshing preserves the native atlas resolution and complete editable layer stack");
 size_t color_texels=0,masked_texels=0;
 for(uint32_t y=0;y<paint.resolution();++y)for(uint32_t x=0;x<paint.resolution();++x){
  const auto &ink=paint.pixel(layers[0].id,x,y).data;
  color_texels+=ink[2]>190&&ink[9]>85;
  masked_texels+=paint.pixel(layers[1].id,x,y).data[13]<190;
 }
 expect(color_texels>500&&masked_texels>500,"Reprojected native pixels carry both visible color and the real hidden mask");
 expect(out.transform.position.x==a.transform.position.x&&out.transform.position.y==a.transform.position.y&&out.transform.position.z==a.transform.position.z&&out.transform.scale==a.transform.scale&&out.group==a.group&&out.affine_edit==a.affine_edit,"New authority keeps the real original placement rather than a world-baked identity");
 expect(out.polygon->origin&&out.polygon->origin->source_object==source&&out.polygon->origin->paint->encode()==a.painted->encode(),"Restorable origin is the authentic complete before source");
 auto restored=after.snapshot();restore_polygon_origin(restored,out.id);
 const auto &r=restored.active();expect(r.painted->encode()==a.painted->encode()&&r.deformation->encode(r.painted->mesh())==a.deformation->encode(a.painted->mesh())&&r.group==a.group&&r.affine_edit==a.affine_edit,"Immediate Restore preserves source content, pose and actual affine placement");
 // The deformation and placement are independently invertible affine maps of
 // the original cube. Verify every remeshed corner stays on its analytic shell.
 auto mesh=out.painted->mesh();
 for(auto p:mesh.positions){p.x-=.15f;p.z-=.14f*p.x+.014f;
  const auto boundary=std::max({std::abs(p.x),std::abs(p.y),std::abs(p.z)});
  expect(std::abs(boundary-.1f)<2e-5f,"Remeshed vertices stay on the independent posed/morphed cube surface");}
 for(size_t i=0;i<mesh.indices.size();i+=3){auto a=mesh.positions[mesh.indices[i]],b=mesh.positions[mesh.indices[i+1]],c=mesh.positions[mesh.indices[i+2]];auto n=cross(b-a,c-a);auto center=(a+b+c)/3.f-Vec3{.15f,0,.014f};
  expect(dot(n,center)>0,"Derived local topology keeps outward winding after reflection and inverse placement");}
}

void painted_chart_seam(const std::filesystem::path &output){
 Mesh mesh;
 mesh.positions={{-.16f,-.1f,0},{0,-.1f,0},{0,.1f,0},{-.16f,.1f,0},
                 {0,-.1f,0},{.16f,-.1f,0},{.16f,.1f,0},{0,.1f,0}};
 mesh.normals.assign(mesh.positions.size(),{0,0,1});
 mesh.indices={0,1,2,0,2,3,4,5,6,4,6,7};
 constexpr uint32_t resolution=128;
 unwrap(mesh,resolution);
 Scene scene;
 const auto id=scene.active().id;
 scene.active().mesh_active=true;
 scene.active().painted=std::make_shared<PaintedMesh>(mesh,resolution);
 auto &source=*scene.active().painted;
 Brush brush;
 brush.normal={0,0,1};
 brush.radius=.078f;
 PaintSettings ink;
 for(size_t side=0;side<2;++side){
  brush.from=brush.to={side?.08f:-.08f,0,0};
  ink.channel=PaintChannel::Color;
  ink.color=side?std::array{0.f,0.f,1.f,1.f}:std::array{1.f,0.f,0.f,1.f};
  source.begin_stroke();
  source.stamp(brush,ink);
  ink.channel=PaintChannel::Emission;
  ink.emission_units=PaintEmissionUnits::Physical;
  ink.emission=side?std::array{0.f,0.f,40.f}:std::array{20.f,0.f,0.f};
  source.stamp(brush,ink);
  ink.channel=PaintChannel::Metallic;
  ink.metallic=.70f;
  source.stamp(brush,ink);
  ink.channel=PaintChannel::Roughness;
  ink.roughness=.35f;
  source.stamp(brush,ink);
  expect(source.end_stroke(),"A real source chart owns distinct native color and HDR layer texels");
 }
 const auto solid=[](std::array<uint8_t,4> color){
  Image image{resolution,resolution,std::vector<uint8_t>(4*resolution*resolution)};
  for(size_t i=0;i<image.rgba.size();i+=4)std::copy(color.begin(),color.end(),image.rgba.begin()+i);
  return image;
 };
 BakedTextures bake;
 bake.coverage.assign(resolution*resolution,255);
 bake.maps.color=solid({64,119,193,255});
 bake.maps.metal_rough=solid({182,72,39,255});
 bake.maps.normal=solid({128,128,255,255});
 bake.emission_field=BakedEmissionField::generate_compact(resolution,[](size_t){
  return BakedEmissionSample{{},{24000.f,140.f,3.f},1.f};
 });
 source.install_bake(std::move(bake));
 const auto original=scene.encode();
 auto detached=scene.snapshot();
 create_triangle_remesh(detached,42);
 const auto &paint=*detached.active().painted;
 const auto &result=paint.mesh();
 expect(paint.baked()&&paint.baked()->emission_field&&paint.has_physical_emission(),
        "Native HDR layer emission and independent HDR Bake survive a changed atlas");
 std::array<size_t,2> witnessed{};
 bool correct=true;
 for(size_t corner=0;corner<result.indices.size();corner+=3){
  Vec3 center{};
  std::array<float,2> uv{};
  for(size_t k=0;k<3;++k){
   const auto vertex=result.indices[corner+k];
   center+=result.positions[vertex]/3.f;
   for(size_t axis=0;axis<2;++axis)uv[axis]+=result.uv[vertex][axis]/3.f;
  }
  const bool right=center.x>0;
  if(length(center-Vec3{right?.08f:-.08f,0,0})>.035f)continue;
  const auto x=uint32_t(uv[0]*resolution),y=uint32_t(uv[1]*resolution);
  const auto &pixel=paint.pixel(paint.active_layer(),x,y).data;
  const auto emission=paint.emission_pixel(paint.active_layer(),x,y);
  const auto channel=right?2:0,other=right?0:2;
  const auto at=size_t(y)*resolution+x;
  const auto &maps=*paint.baked();
  correct&=pixel[channel]>190&&pixel[other]<5&&pixel[9]>128&&
           pixel[4]>150&&pixel[5]>65&&pixel[5]<120&&pixel[10]>128&&pixel[11]>128&&
           emission.physical[channel]>10&&emission.physical[other]==0&&
           maps.coverage[at]==255&&maps.maps.color.rgba[4*at+2]==193&&
           maps.maps.metal_rough.rgba[4*at+1]==72&&maps.maps.normal.rgba[4*at+2]>=254&&
           maps.emission_field->texel(at).absolute[0]==24000.f;
  ++witnessed[right];
 }
 expect(correct&&witnessed[0]>1&&witnessed[1]>1,"Independent texel probes keep both seam colors and HDR values on their own faces");
 expect(!detached.object(id).visible&&detached.object(id).painted->encode()==source.encode()&&scene.encode()==original,
        "Seam projection retains the original paint surface and Bake byte for byte");
 const auto file=output/"painted-seam.dsculpt";
 detached.save(file);
 expect(Scene::load(file).encode()==detached.encode(),"The projected HDR atlas saves and cold-opens with its native layers and Bake");
}

void corner_colours(const std::filesystem::path &output, bool reflected, bool overlapping_uvs=false) {
  Mesh rectangle;
  rectangle.positions={{-.12f,-.08f,0},{.12f,-.08f,0},{.12f,.08f,0},{-.12f,.08f,0}};
  rectangle.normals.assign(4,{0,0,1});
  rectangle.uv={{.125f,.125f},{.875f,.125f},{.875f,.875f},{.125f,.875f}};
  rectangle.indices={0,1,2,0,2,3};
  const auto strict_topology=PolygonMesh::from_triangles(rectangle);
  if (overlapping_uvs) rectangle.uv[3]=rectangle.uv[1];
  auto authority=std::make_shared<PolygonAuthority>();
  authority->topology=overlapping_uvs?PolygonMesh::from_triangles(rectangle):strict_topology;
  const auto original_mesh=authority->topology.triangulate();
  const auto rgba=[](Vec3 p, bool upper){
    return PolygonRgba{upper?.8f:.2f,.5f+2*p.x,.5f+3*p.y,upper?.9f:.35f};
  };
  std::vector<PolygonCornerRgba> samples;
  for (size_t corner=0; corner<original_mesh.mesh.indices.size(); ++corner) {
    const auto vertex=original_mesh.mesh.indices[corner];
    samples.push_back({original_mesh.corners[vertex],rgba(original_mesh.mesh.positions[vertex],corner>=3)});
  }
  authority->colors=std::make_shared<const PolygonColorField>(PolygonColorField::from_corners(authority->topology,samples));
  Scene scene;
  auto &object=scene.active();
  const auto source_id=object.id;
  object.polygon=authority;
  object.mesh_active=true;
  object.material.alpha=Material::AlphaMode::Blend;
  PaintSurfaceOptions options;
  if (reflected || overlapping_uvs) options.policy=PaintUvPolicy::PolygonAuthored;
  if (reflected) {
    object.affine_edit=std::make_shared<const NativeAffineEdit>(AffineTransform(
        std::array<double,16>{-1.1,.07,0,0, .13,.9,0,0, 0,0,1,0, .21,0,0,1}));
  }
  constexpr uint32_t resolution=128;
  object.painted=std::make_shared<PaintedMesh>(strict_topology.triangulate().mesh,resolution);
  if (reflected || overlapping_uvs)
    object.painted=polygon_paint_geometry(*object.painted,original_mesh.mesh,options);
  if (overlapping_uvs)
    expect(object.painted->surface_diagnostics().linked_texels>4000,
           "Native polygon paint shares its editable pixels across mirrored UVs");
  Brush brush;
  brush.normal={0,0,1};
  brush.radius=.22f;
  PaintSettings ink;
  ink.channel=PaintChannel::Roughness;
  ink.roughness=.24f;
  object.painted->begin_stroke();
  object.painted->stamp(brush,ink);
  expect(object.painted->end_stroke(),"Source corner tints coexist with real editable paint");
  BakedTextures bake;
  bake.coverage.assign(resolution*resolution,255);
  bake.maps.color={resolution,resolution,std::vector<uint8_t>(4*resolution*resolution,230)};
  bake.maps.metal_rough={resolution,resolution,std::vector<uint8_t>(4*resolution*resolution,110)};
  bake.maps.emission={resolution,resolution,std::vector<uint8_t>(4*resolution*resolution,0)};
  object.painted->install_bake(std::move(bake));
  const auto before=scene.encode();
  const auto stem=output/(overlapping_uvs?"corners-overlap":reflected?"corners-affine":"corners-plain");
  scene.save(stem.string()+"-source.dsculpt");
  Document document;
  document.replace(scene.snapshot());
  document.remesh_to_triangles(50);
  if (!document.wait_asset() || !document.frame().state->error.empty())
    throw std::runtime_error("Native corner remesh failed: "+document.frame().state->error);
  const auto remeshed=document.copy_scene();
  const auto &target=remeshed.active();
  const auto &mesh=target.painted->mesh();
  const auto &field=target.polygon->colors;
  expect(field && field->source_owner()==authority->colors->source_owner(),
         "Remesh composes the original immutable corner identities");
  const auto colors=field->packed(target.polygon->topology);
  size_t triangles[2]{}, seam_corners[2]{};
  for (size_t i=0; i<mesh.indices.size(); i+=3) {
    const auto side=[](Vec3 p){return p.y-p.x*(.08f/.12f);};
    const bool upper=side(mesh.positions[mesh.indices[i]]+mesh.positions[mesh.indices[i+1]]+
                          mesh.positions[mesh.indices[i+2]])>0;
    ++triangles[upper];
    for (size_t k=0; k<3; ++k) {
      const auto v=mesh.indices[i+k];
      const auto expected=rgba(mesh.positions[v],upper);
      for (size_t component=0; component<4; ++component)
        if (std::abs(colors[v][component]-expected[component])>2e-5f)
          throw std::runtime_error("Native remesh mixed colour sides or reordered barycentric corners");
      seam_corners[upper]+=std::abs(side(mesh.positions[v]))<2e-6f;
    }
  }
  expect(triangles[0]>1 && triangles[1]>1 && seam_corners[0]>2 && seam_corners[1]>2,
         "Both sides of the shared edge retain distinct RGBA gradients at newly split corners");
  expect(target.painted->has_paint_data() && target.painted->baked() &&
         target.painted->baked()->color_interpretation==BakedColorInterpretation::VertexComponent &&
         !remeshed.object(source_id).visible && remeshed.object(source_id).polygon->colors==authority->colors,
         "Remesh retains independent paint, Bake and the untouched hidden colour source");

  const auto expected=remeshed.encode();
  const auto native=stem.string()+".dsculpt";
  const auto editable=stem.string()+"-editable.glb";
  const auto standard=stem.string()+"-standard.glb";
  document.save_async(native).get();
  document.export_asset(editable,AssetExportFormat::EditableGlb256).get();
  document.export_asset(standard).get();
  expect(Scene::load(native).encode()==expected && Scene::load(editable).encode()==expected &&
         document.undo() && document.copy_scene().encode()==before &&
         document.redo() && document.copy_scene().encode()==expected,
         "Native and Editable GLB reopen the remeshed colours with exact Undo and Redo");

  cgltf_options gltf_options{};
  cgltf_data *raw=nullptr;
  expect(cgltf_parse_file(&gltf_options,standard.c_str(),&raw)==cgltf_result_success,
         "Independent cgltf parses the Standard GLB");
  const std::unique_ptr<cgltf_data,decltype(&cgltf_free)> gltf(raw,&cgltf_free);
  expect(cgltf_load_buffers(&gltf_options,raw,standard.c_str())==cgltf_result_success &&
         cgltf_validate(raw)==cgltf_result_success && raw->meshes_count==1 && raw->meshes[0].primitives_count==1,
         "Standard GLB validates with one visible mesh");
  const auto &primitive=raw->meshes[0].primitives[0];
  const auto *color=cgltf_find_accessor(&primitive,cgltf_attribute_type_color,0);
  expect(color && color->type==cgltf_type_vec4 && color->count==colors.size() &&
         primitive.material->alpha_mode==cgltf_alpha_mode_blend &&
         primitive.material->pbr_metallic_roughness.base_color_texture.texture,
         "Standard GLB keeps linear COLOR_0, alpha mode and a separate painted base texture");
  std::vector<PolygonRgba> exported(color->count);
  for (size_t i=0; i<color->count; ++i)
    if (!cgltf_accessor_read_float(color,i,exported[i].data(),4))
      throw std::runtime_error("Could not read Standard GLB corner RGBA");
  auto ordered=colors;
  std::sort(ordered.begin(),ordered.end());
  std::sort(exported.begin(),exported.end());
  expect(exported==ordered,"Standard GLB retains every output corner colour and alpha exactly");
  if (overlapping_uvs) {
    auto bake_only=scene.snapshot();
    auto topology=std::make_shared<PolygonAuthority>(*authority);
    topology->colors.reset();
    bake_only.active().polygon=topology;
    const PaintedMesh empty(strict_topology.triangulate().mesh,resolution);
    bake_only.active().painted=polygon_paint_geometry(empty,original_mesh.mesh,options);
    bake_only.active().painted->install_bake(*object.painted->baked());
    create_triangle_remesh(bake_only,50);
    const auto &projected=*bake_only.active().painted;
    expect(projected.layers().size()==1 &&
           std::ranges::none_of(projected.layers().front().tiles,[](const auto &tile){return bool(tile);}) &&
           projected.baked() &&
           std::ranges::count(projected.baked()->coverage,255)>4000,
           "Native Bake alone survives shared-UV remeshing without corner colours or authored layers");
    const auto &baked=*projected.baked();
    bool colour_exact=true;
    for (size_t i=0; i<baked.coverage.size(); ++i)
      if (baked.coverage[i]==255) colour_exact&=baked.maps.color.rgba[i*4]==230;
    expect(colour_exact,"Every fully covered texel retains the analytic Bake colour after atlas repacking");

    auto unpaintable=scene.snapshot();
    rectangle.uv[3]=rectangle.uv[0];
    auto collapsed=std::make_shared<PolygonAuthority>();
    collapsed->topology=PolygonMesh::from_triangles(rectangle);
    unpaintable.active().polygon=collapsed;
    unpaintable.active().painted=polygon_paint_geometry(*object.painted,collapsed->topology.triangulate().mesh,options);
    const auto invalid=unpaintable.encode();
    expect(unpaintable.active().painted->surface_diagnostics().unpaintable_uv_faces.size()==1 &&
           rejected([&]{create_triangle_remesh(unpaintable,50);}) && unpaintable.encode()==invalid,
           "An unpaintable UV face refuses remesh without discarding the other face's paint");
  }
}

void repeat_connected_remesh(const std::filesystem::path &output) {
  Scene scene;
  auto authority=std::make_shared<PolygonAuthority>();
  authority->topology=PolygonMesh::grid(9,9,.42f);
  const auto derivative=authority->topology.triangulate();
  const auto rgba=[](Vec3 p) { return PolygonRgba{.5f+p.x,.3f,.6f+p.z,.75f}; };
  std::vector<PolygonCornerRgba> samples;
  for (size_t i=0; i<derivative.corners.size(); ++i)
    samples.push_back({derivative.corners[i],rgba(derivative.mesh.positions[i])});
  authority->colors=std::make_shared<const PolygonColorField>(PolygonColorField::from_corners(authority->topology,samples));
  auto &source=scene.active();
  source.polygon=authority;
  source.painted=std::make_shared<PaintedMesh>(derivative.mesh,128);
  source.mesh_active=true;
  PaintSettings ink;
  ink.color={.72f,.06f,.19f,.8f};
  Brush brush;
  brush.normal={0,1,0};
  brush.radius=.17f;
  source.painted->begin_stroke();
  source.painted->stamp(brush,ink);
  expect(source.painted->end_stroke(),"Connected source has a real editable paint stroke");
  Document document;
  document.replace(std::move(scene));
  document.remesh_to_triangles(38);
  document.save_async(output/"connected-first.dsculpt").get();
  expect(document.wait_asset() && document.frame().state->error.empty(),"The first remesh publishes a connected painted polygon");
  const auto first=document.copy_scene();
  document.remesh_to_triangles(50);
  document.save_async(output/"connected-repeat.dsculpt").get();
  expect(document.wait_asset() && document.frame().state->error.empty(),"The second remesh edits the first remesh's actual polygon authority");
  const auto second=document.copy_scene();
  const auto &target=second.active();
  const auto &topology=target.polygon->topology;
  const auto &mesh=target.painted->mesh();
  const auto report=inspect_mesh(mesh);
  const auto colors=target.polygon->colors->packed(topology);
  std::cout<<"Connected remesh faces "<<first.active().polygon->topology.faces().size()<<" -> "<<topology.faces().size()<<'\n';
  expect(topology.faces().size()<first.active().polygon->topology.faces().size() && report.components==1 &&
         topology.vertices().size()+topology.faces().size()==topology.edges().size()+1,
         "A repeat remesh can coarsen the continuous chart and retains one connected logical sheet");
  bool tint_exact=true;
  for (size_t i=0; i<colors.size(); ++i) {
    const auto expected=rgba(mesh.positions[i]);
    for (size_t channel=0; channel<4; ++channel)
      tint_exact&=std::abs(colors[i][channel]-expected[channel])<2e-5f;
  }
  expect(tint_exact && target.polygon->colors->source_owner()==authority->colors->source_owner() &&
         std::ranges::any_of(target.painted->layers().front().tiles,[](const auto &tile){return bool(tile);}),
         "Coarsening retains the linear corner field, original colour authority and editable paint");
  expect(Scene::load(output/"connected-repeat.dsculpt").encode()==second.encode() &&
         document.undo() && document.copy_scene().encode()==first.encode() &&
         document.redo() && document.copy_scene().encode()==second.encode(),
         "A repeated remesh keeps exact project Save, Undo and Redo");
}
}
int main(int argc,char **argv)try{
 const std::filesystem::path out=argc>1?argv[1]:std::filesystem::temp_directory_path()/"dome-triangle-remesh-native";std::filesystem::create_directories(out);
 for(int kind=0;kind<3;++kind){auto source=shaped(kind);auto exact=source.encode();auto source_id=source.active().id;auto result=source.snapshot();auto id=create_triangle_remesh(result,140);expect(result.active().id==id,"Pure native remesh publishes the new editable object");retained(source,result,source_id);expect(source.encode()==exact,"Detached remesh never mutates its caller source owners");
  auto path=out/("roundtrip-"+std::to_string(kind)+".dsculpt");result.save(path);expect(Scene::load(path).encode()==result.encode(),"Actual new polygon/origin/placement survives native Save/Open exactly");
  auto cancelled=source.snapshot();size_t polls=0;expect(rejected([&]{create_triangle_remesh(cancelled,140,[&]{return ++polls==8;});})&&cancelled.encode()==exact,"Cancellation during actual world extraction preserves the complete caller");
 }
 painted_chart_seam(out);
 corner_colours(out,false);
 corner_colours(out,true);
 corner_colours(out,true,true);
 repeat_connected_remesh(out);
 expect(legacy_remesh_main()==0,"Unchanged complete triangle kernel regression still passes");
 std::cout<<"STAGE shaped"<<std::endl;auto source=shaped(1);auto exact=source.encode();std::cout<<"STAGE Document ctor"<<std::endl;Document doc;std::cout<<"STAGE replace"<<std::endl;doc.replace(source.snapshot());std::cout<<"STAGE controls"<<std::endl;
 doc.begin_triangle_remesh();doc.edit_triangle_edge(140);expect(doc.frame().state->controls.parameter==VrParameter::TriangleEdge&&doc.copy_scene().encode()==exact&&!doc.frame().state->dirty,"Continuous native controls stage physical edge length without editing the scene");doc.end_triangle_remesh(false);expect(doc.copy_scene().encode()==exact,"Native Cancel leaves exact original source/history");
 doc.begin_triangle_remesh();doc.edit_triangle_edge(140);doc.duplicate_object();expect(doc.copy_scene().objects().size()==2&&!doc.frame().state->asset_busy,"An unrelated command cancels remesh options without implicitly running them");expect(doc.undo()&&doc.copy_scene().encode()==exact,"Only the unrelated command enters history");
 doc.begin_triangle_remesh();doc.edit_triangle_edge(140);doc.end_triangle_remesh(true);auto saved=doc.save_async(out/"immediate-save.dsculpt");saved.get();expect(doc.wait_asset()&&doc.frame().state->error.empty(),"Explicit native Apply queues real remeshing and immediate ordered Save");auto accepted=doc.copy_scene().encode();expect(Scene::load(out/"immediate-save.dsculpt").encode()==accepted,"Following Save contains the accepted polygon rather than the before scene");expect(doc.undo()&&doc.copy_scene().encode()==exact&&doc.redo()&&doc.copy_scene().encode()==accepted,"One Undo/Redo restores exact source visibility, identities, original paint and new topology");
 try {doc.begin_polygon();expect(doc.wait_polygon()&&doc.frame().state->polygon,"Remeshed authority opens the real polygon editor immediately");doc.edit_polygon(PolygonAction::SelectAll);expect(doc.wait_polygon()&&doc.frame().state->polygon->selection->ids.size()>0,"Actual polygon selection operates on the remeshed logical vertices");doc.end_polygon(false);expect(doc.copy_scene().encode()==accepted,"Cancelling real polygon editing preserves accepted remesh exactly");}
 catch(const std::exception &e){++triangle_failures;std::cerr<<"FAIL affine polygon workflow: "<<e.what()<<std::endl;doc.end_polygon(false);}
 doc.replace(source.snapshot());{triangle_gate::Release release;triangle_gate::arm();doc.remesh_to_triangles(140);triangle_gate::wait();auto following=doc.save_async(out/"cancel-save.dsculpt");doc.cancel_background_work();triangle_gate::release();expect(rejected([&]{following.get();})&&doc.wait_asset()&&doc.copy_scene().encode()==exact,"Actual gated worker Cancel rejects dependent Save and rolls back all source state");}
 doc.remesh_to_triangles(140);expect(doc.wait_asset()&&doc.frame().state->error.empty(),"Native remesh recovers after genuine asynchronous cancellation");
 doc.replace(source.snapshot());Driver controller(doc);controller.send();controller.send(0,0,true);controller.send();controller.sector(8);controller.sector(9);controller.sector(5);expect(doc.frame().state->controls.parameter==VrParameter::TriangleEdge,"Controller Mesh tools directly opens isotropic edge controls");controller.send(1);expect(doc.frame().state->controls.value[0]>50,"Joystick changes world edge length continuously");controller.f.focused=false;controller.send();controller.f.focused=true;controller.send();expect(doc.copy_scene().encode()==exact&&doc.frame().state->controls.parameter==VrParameter::None,"Tracking focus loss cancels controller remesh with no unintended geometry");
 for(float bad:{0.f,-1.f,1001.f,std::numeric_limits<float>::quiet_NaN()}){auto copy=source.snapshot();expect(rejected([&]{create_triangle_remesh(copy,bad);})&&copy.encode()==exact,"Invalid edge length refuses before changing original source");}
 std::cout<<"PASS "<<triangle_checks<<" triangle-remesh checks\n";
 expect(legacy_voxel_main()==0,"Unchanged complete voxel remeshing and controller regression still passes");
 expect(triangle_failures==0,"All polygon integration workflows pass");return 0;
}catch(const std::exception &e){triangle_gate::release();std::cerr<<"FAIL "<<e.what()<<'\n';return 1;}
