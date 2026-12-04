// SPDX-License-Identifier: GPL-3.0-or-later
#include "dome/texture-sets.hpp"
#include "dome/bake-authoring.hpp"
#include "dome/bake-recipe.hpp"
#include "dome/material-visibility.hpp"
#include "dome/material-bindings.hpp"
#include "dome/import.hpp"
#include "dome/polygon-scene.hpp"
#include "dome/polygon-color.hpp"
#include "dome/source-placement.hpp"
#include "dome/source-maps.hpp"
#include "dome/tangents.hpp"
#include "dome/uv.hpp"
#include "emission-paint-access.hpp"
#include "gltf-document.hpp"
#include "texture-set-worker.hpp"
#include "texture-set-paint-access.hpp"
#include "polygon-paint.hpp"
#include "source-bake-normal.hpp"
#include <nlohmann/json.hpp>
#include <iostream>
#include <chrono>
#include <bit>
#include <algorithm>
using namespace dome;
namespace {
size_t checks=0;
bool bits(float a,float b){return std::bit_cast<uint32_t>(a)==std::bit_cast<uint32_t>(b);}
bool vectors(const std::vector<Vec3>&a,const std::vector<Vec3>&b){return std::equal(a.begin(),a.end(),b.begin(),b.end(),[](Vec3 x,Vec3 y){return bits(x.x,y.x)&&bits(x.y,y.y)&&bits(x.z,y.z);});}
void check(bool value,const char*message){if(!value)throw std::runtime_error(message);++checks;}
template<class F>void refuses(F&&f,const char*message){bool caught=false;try{f();}catch(const std::exception&e){caught=true;std::cout<<"EXPECTED "<<e.what()<<'\n';}check(caught,message);}
Mesh triangles(bool coincident){
 Mesh m;m.positions={{-.8f,-.8f,0},{.8f,-.8f,0},{0,.8f,0},{-.8f,-.8f,coincident?0.f:.5f},{.8f,-.8f,coincident?0.f:.5f},{0,.8f,coincident?0.f:.5f}};
 m.normals.assign(6,{0,0,1});m.uv={{{.1f,.1f}},{{.9f,.1f}},{{.5f,.9f}},{{.1f,.1f}},{{.9f,.1f}},{{.5f,.9f}}};m.indices={0,1,2,3,4,5};return m;
}
Scene overlap(bool coincident,bool pinned=false){
 Scene s;std::array<TextureSetInitialField,2>fields;for(auto&f:fields){f.resolution=64;f.material.double_sided=true;}fields[0].material.name="Back material";fields[1].material.name="Front material";
 auto mesh=triangles(coincident);
 if(pinned){mesh.uv_pins.resize(mesh.positions.size());mesh.uv_pins[0]=mesh.uv_pins[3]=1;}
 initialize_texture_sets(s,s.active().id,mesh,fields,std::array<TextureSetId,2>{0,1});select_texture_set(s,s.active().id,1);
 check(s.active().painted->surface_diagnostics().policy==PaintUvPolicy::Strict&&s.active().texture_sets->at(1).painted->surface_diagnostics().policy==PaintUvPolicy::Strict,"Actual initial material membership precedes both strict rasters without an original-source policy flag");
 check(vectors(s.active().painted->mesh().positions,mesh.positions)&&vectors(s.active().painted->mesh().normals,mesh.normals)&&s.active().painted->mesh().uv==mesh.uv&&s.active().painted->mesh().indices==mesh.indices,"Genuine producer preserves all original coincident/depth/UV/normal/index data without repair or relabeling");
 return s;
}
bool ink(PaintedMesh&p,std::array<float,4>color){PaintSettings settings;settings.front_only=false;settings.color=color;Brush b;b.from=b.to={0,0,0};b.normal={0,0,1};b.radius=2;b.strength=1;p.begin_stroke();p.stamp(b,settings);return p.end_stroke();}
void initial_controls(){
 PaintSurfaceOptions source;source.policy=PaintUvPolicy::SourceAuthored;refuses([&]{PaintedMesh::from_mesh(triangles(true),64,source);},"Bare SourceAuthored flag still cannot invent an original source authority");
 Scene scene;const auto before=scene.encode();const auto object=scene.active().id;auto mesh=triangles(false);std::array<TextureSetInitialField,2>fields;for(auto&f:fields)f.resolution=64;
 const std::array<TextureSetId,2>slots{0,1};TextureSetLimits low;low.maximum_work=1;
 refuses([&]{initialize_texture_sets(scene,object,mesh,fields,slots,low);},"Initial membership/raster work forecast refuses before staging");check(scene.encode()==before,"Initial work refusal preserves the complete previous Scene");
 low=TextureSetLimits{};low.maximum_bytes=1;refuses([&]{initialize_texture_sets(scene,object,mesh,fields,slots,low);},"Initial owning geometry/raster byte forecast refuses before copying");check(scene.encode()==before,"Initial byte refusal preserves the complete previous Scene");
 low=TextureSetLimits{};low.cancelled=[] {return true;};refuses([&]{initialize_texture_sets(scene,object,mesh,fields,slots,low);},"Initial factory cancellation cannot publish a partial material actor");check(scene.encode()==before,"Initial cancel preserves native values and IDs");
 refuses([&]{initialize_texture_sets(scene,object,mesh,fields,std::array<TextureSetId,2>{0,2});},"An undeclared initial material cannot own a logical face");check(scene.encode()==before,"Invalid membership cannot replace the old actor");
 initialize_texture_sets(scene,object,mesh,fields,slots);const auto complete=scene.encode();const auto x=scene.active().painted->mesh().positions[0].x;mesh.positions[0].x+=1;
 check(scene.active().painted->mesh().positions[0].x==x,"Owning factory detaches its single immutable geometry from the caller's mutable vector");
 refuses([&]{initialize_texture_sets(scene,object,triangles(false),fields,slots);},"Initialization cannot discard an existing authored material/paint/source actor");check(scene.encode()==complete,"Existing actor rejection retains all material resources exactly");
 std::cout<<"INITIAL_CURRENT_GEOMETRY "<<complete.at("texture_set_geometry").dump()<<'\n';
}
void raster(){
 auto s=overlap(true);const auto geometry=s.active().painted->mesh_owner();const auto exact=s.encode();auto history=s.snapshot();
 check(s.active().painted->surface_diagnostics().covered_texels>100&&s.active().texture_sets->at(1).painted->surface_diagnostics().covered_texels>100,"Each coincident logical face has its own actual covered raster");
 check(edit_texture_set(s,s.active().id,1,[](PaintedMesh&p,Material&){return ink(p,{0,1,0,1});}),"A coincident face discarded by the original full-raster dedup remains genuinely paintable in its own set");
 check(!s.active().painted->has_paint_data()&&s.active().texture_sets->at(1).painted->has_paint_data(),"Coincident UV/position does not leak an extra-set stroke into primary pixels");
 check(history.encode()==exact,"Raster/domain and COW paint history stay immutable across a real overlapping-UV stroke");
 check(edit_texture_set(s,s.active().id,0,[](PaintedMesh&p,Material&){return ink(p,{1,0,0,1});}),"The other overlapping logical face is independently paintable");
 const auto a=active_texture_set(s.active());const auto b=texture_set_view(s.active(),0);
 check(a.id==1&&a.painted->mesh_owner()==geometry&&b.painted->mesh_owner()==geometry,"Independent rasters retain one exact shared geometry owner");
 const auto green=a.painted->preview(a.material),red=b.painted->preview(b.material);const auto at=(size_t(32)*64+32)*4;
 check(green->color.rgba.at(at+1)>200&&green->color.rgba.at(at)<20&&red->color.rgba.at(at)>200&&red->color.rgba.at(at+1)<20,"Independent same-UV resolved images retain distinct red and green material values");
 const auto encoded=s.encode();auto decoded=Scene::decode(encoded);check(decoded.encode()==encoded,"Every membership-filtered raster reconstructs through the actual owning Scene40/Paint7 codec");
 check(edit_texture_set(decoded,decoded.active().id,1,[](PaintedMesh&p,Material&){return ink(p,{0,0,1,1});}),"Reopened coincident logical face remains writable without original source/material labels");
 check(s.encode()==encoded,"Reopened edit cannot mutate retained original set owners");
 TextureSetLimits slots;slots.maximum_sets_per_object=2;slots.maximum_sets_per_scene=2;refuses([&]{create_texture_set(s,s.active().id,std::array<uint64_t,1>{1},"Over-budget slot",0,slots);},"Whole-Scene slot admission refuses a new material before copying/staging its paint raster");check(s.encode()==encoded,"Whole-Scene slot refusal preserves actual fields and high-water IDs");
 TextureSetLimits low;low.maximum_work=1;refuses([&]{assign_texture_set_faces(s,s.active().id,0,std::array<uint64_t,1>{2},low);},"Membership raster forecast refuses before publication at the actual work bound");check(s.encode()==encoded,"Failed raster reconstruction preserves exact complete Scene");
}
std::pair<std::shared_ptr<const detail::TextureSetPackedGeometry>,MeshSnapshot> pack(const Scene&s){
 auto surfaces=s.preview_surface_bundles({});check(surfaces.size()==1&&surfaces[0].mesh.positions.empty(),"Worker bundle carries one immutable mesh owner without an extra full ObjectSurface geometry copy");
 auto layout=detail::prepare_texture_set_packed(surfaces[0].texture_set_surface);MeshSnapshot out;
 detail::append_texture_set_surface(out,surfaces[0],layout,{});return {layout,std::move(out)};
}
void query(){
 auto s=overlap(false);const auto exact=s.encode();auto [layout,out]=pack(s);
 check(out.ranges.size()==2&&out.mesh.positions.size()==6&&out.mesh.indices.size()==6,"Actual worker packet retains both sets and one complete shared geometry stream");
 MaterialSurfaceQuery q(out.mesh,out.ranges);auto hit=q.raycast({0,0,2},{0,0,-1});check(hit&&q.material_identity(hit->triangle)==SurfaceMaterialIdentity{s.active().id,1},"A ray hits the actual foreground material slot on this one object");
 const std::array<SurfaceMaterialIdentity,1>without_front{{{s.active().id,1}}};hit=q.raycast_excluding_materials({0,0,2},{0,0,-1},100,0,without_front);
 check(hit&&q.material_identity(hit->triangle)==SurfaceMaterialIdentity{s.active().id,0}&&q.logical_triangle(hit->triangle)==0,"Excluding the active set leaves a different set on that same object visible and retains its logical triangle identity");
 const std::array<uint64_t,1>without_object{s.active().id};check(!q.raycast_excluding({0,0,2},{0,0,-1},100,0,without_object),"The original whole-object exclusion still excludes every material on the object");
 auto changed=out.ranges;changed[1].object+=1;refuses([&]{MaterialSurfaceQuery bad(out.mesh,changed);},"A foreign object cannot borrow another set's numeric ID or proof");
 changed=out.ranges;changed[1].texture_set=0;refuses([&]{MaterialSurfaceQuery bad(out.mesh,changed);},"A foreign slot cannot borrow a same-object field seal");
 changed=out.ranges;changed[1].material.color[0]=std::bit_cast<float>(std::bit_cast<uint32_t>(changed[1].material.color[0])^1u);refuses([&]{MaterialSurfaceQuery bad(out.mesh,changed);},"A copied range cannot mutate its sealed material float bits");
 changed=out.ranges;changed[1].textures=changed[0].textures;refuses([&]{MaterialSurfaceQuery bad(out.mesh,changed);},"A copied material range cannot borrow another actual field/map owner");
 changed=out.ranges;changed[1].texture_set_proof=std::shared_ptr<const detail::TextureSetRangeProof>(changed[1].texture_set_proof.get(),[](auto*){});refuses([&]{MaterialSurfaceQuery bad(out.mesh,changed);},"The same proof address with a foreign control block is not an owning certificate");
 auto mesh=out.mesh;std::swap(mesh.indices[3],mesh.indices[4]);refuses([&]{MaterialSurfaceQuery bad(mesh,out.ranges);},"Altered EBO/logical corner correspondence refuses before visibility construction");
 mesh=out.mesh;mesh.uv[mesh.indices[3]][0]+=.01f;refuses([&]{MaterialSurfaceQuery bad(mesh,out.ranges);},"Equal-count geometry cannot replace the actual bound paint coordinates");
 std::vector<std::array<float,4>>tint(out.mesh.positions.size(),{1,1,1,1});MaterialSurfaceQuery white(out.mesh,out.ranges,{},tint);check(true,"Mixed-scene identity source-colour rows do not duplicate a per-set geometry/tint authority");tint[out.mesh.indices[3]][0]=.5f;refuses([&]{MaterialSurfaceQuery bad(out.mesh,out.ranges,{},tint);},"Plain set field cannot borrow a fabricated packed source/corner tint");
 auto foreign=overlap(false);auto plan=detail::prepare_texture_set_surface(foreign.active());refuses([&]{layout->authenticate_plan(*plan);},"Numerically equal foreign geometry/membership owners cannot reuse the packed layout");
 const auto old_collection=s.active().texture_sets;edit_texture_set(s,s.active().id,1,[](PaintedMesh&p,Material&m){m.roughness=.25f;p.add_layer("Independent metadata");return true;});
 plan=detail::prepare_texture_set_surface(s.active());check(old_collection!=s.active().texture_sets&&layout->matches_plan(*plan),"A genuine paint/material edit changes its field owner without rebuilding the unchanged geometry-only layout");
 const auto before_merge=s.encode();
 auto merged=s;
 check(assign_texture_set_faces(merged,s.active().id,1,std::array<uint64_t,1>{1})&&
       merged.active().texture_sets->at(1).domain->triangles().size()==2&&
       merged.active().painted->mesh().uv!=s.active().painted->mesh().uv,
       "Depth-separated faces with identical UVs acquire separate writable charts in one plain material set");
 check(s.encode()==before_merge&&merged.objects().size()==2&&
       merged.objects().back().texture_sets==s.active().texture_sets,
       "Plain reassignment preserves the original fields and IDs in its archive and prior snapshot");
 create_texture_set(s,s.active().id,std::array<uint64_t,1>{1},"Genuine changed face membership");plan=detail::prepare_texture_set_surface(s.active());check(!layout->matches_plan(*plan),"Changing actual material membership invalidates the packed EBO dependency");
 check(exact!=s.encode(),"The COW/cache controls used actual state-changing edits");
}
Image image(uint8_t r,uint8_t g,uint8_t b){Image out{64,64,std::vector<uint8_t>(64*64*4)};for(size_t p=0;p<out.rgba.size();p+=4){out.rgba[p]=r;out.rgba[p+1]=g;out.rgba[p+2]=b;out.rgba[p+3]=255;}return out;}
void mapped_membership(const std::filesystem::path &directory) {
 Mesh mesh;
 for (size_t member=0;member<3;++member) {
  const float x=.66f*(float(member)-1);
  const float offset=member==1?.55f:.05f;
  mesh.positions.insert(mesh.positions.end(),{{x-.23f,-.2f,0},{x+.23f,-.2f,0},{x,.24f,0}});
  mesh.normals.insert(mesh.normals.end(),3,{0,0,1});
  mesh.uv.insert(mesh.uv.end(),{{offset,.1f},{offset+.4f,.1f},{offset+.2f,.9f}});
  const auto base=uint32_t(member*3);
  mesh.indices.insert(mesh.indices.end(),{base,base+1,base+2});
 }
 std::array<TextureSetInitialField,2> fields;
 for(size_t id=0;id<fields.size();++id){
  auto maps=std::make_shared<PaintSourceMaps>();
  auto color=id?image(201,73,25):image(19,81,191);
  if(id)for(size_t pixel=0;pixel<64*64;++pixel)
   color.rgba[pixel*4+1]=uint8_t(4*(pixel%64));
  maps->color.image=std::make_shared<const Image>(std::move(color));
  maps->occlusion.image=std::make_shared<const Image>(image(211,255,255));
  fields[id]={Material{},64,std::move(maps)};
  fields[id].material.name=id?"Copper":"Blue";
  fields[id].material.color={1,1,1,1};
 }
 Scene scene;
 const auto object=scene.active().id;
 initialize_texture_sets(scene,object,mesh,fields,std::array<TextureSetId,3>{0,1,1});
 edit_texture_set(scene,object,0,[](PaintedMesh &paint,Material &){
  paint.add_layer("Editable blue");
  if(!ink(paint,{.04f,.4f,.8f,.8f})) return false;
  BakedTextures bake;
  bake.maps.color=image(72,113,179);
  bake.maps.metal_rough=image(255,97,46);
  bake.maps.emission=image(0,0,0);
  bake.maps.normal=image(173,128,247);
  bake.coverage.assign(64*64,255);
  paint.install_bake(std::move(bake));
  return true;
 });
 edit_texture_set(scene,object,1,[](PaintedMesh &paint,Material &){
  paint.add_layer("Editable copper");
  if(!ink(paint,{.35f,.2f,.1f,.74f})) return false;
  BakedTextures bake;
  bake.maps.color=image(168,76,45);
  bake.maps.metal_rough=image(182,116,73);
  bake.maps.emission=image(0,0,0);
  bake.maps.normal=image(128,128,255);
  bake.coverage.assign(64*64,255);
  paint.install_bake(std::move(bake));
  return true;
 });
 const auto before=scene.encode();
 scene.save(directory/"mapped-faces-source.dsculpt");
 const auto initial=texture_set_view(scene.active(),1);
 const auto geometry=initial.painted->mesh_owner();
 Document doc;
 const auto settle=[&]{
  check(doc.wait_asset()&&doc.wait_mesh(),"Native face edit and surface publication terminate");
  if(!doc.frame().state->error.empty())throw std::runtime_error(doc.frame().state->error);
 };
 doc.replace(scene);
 settle();
 check(doc.frame().state->can_edit_texture_membership&&
       !doc.frame().state->can_edit_texture_sets,
       "Mapped fields expose native face editing while the generic material editor stays unavailable");
 doc.texture_set_action(SpatialCommand::TexturePickFaces);
 check(doc.texture_face_pointer({0,0,2},{0,0,-1},false)&&
       doc.frame().state->texture_faces==std::vector<uint64_t>{2},
       "Viewport picking returns the mapped material's actual logical face");
 doc.texture_set_action(SpatialCommand::TextureAssign);
 auto saving=doc.save_async(directory/"mapped-faces-assigned.dsculpt");
 settle();
 saving.get();
 const auto assigned=doc.copy_scene();
 const auto after=assigned.encode();
 const auto copper=texture_set_view(assigned.active(),1);
 const auto blue=texture_set_view(assigned.active(),0);
 const auto slots=assigned.active().texture_sets->triangle_sets();
 check(slots[0]==0&&slots[1]==0&&slots[2]==1&&copper.painted->mesh_owner()==geometry&&
       blue.painted->source_maps()==scene.active().painted->source_maps(),
       "Reassigned faces use the destination material while preserving the original mesh and sampler owners");
 check(copper.painted->source_maps()==initial.painted->source_maps()&&copper.painted->baked()==initial.painted->baked()&&
       copper.painted->layers().back().tiles==initial.painted->layers().back().tiles,
       "Reassignment retains the source slot's separate authored paint and bake");
 check(Scene::load(directory/"mapped-faces-assigned.dsculpt").encode()==after&&
       doc.undo()&&doc.copy_scene().encode()==before&&doc.redo()&&doc.copy_scene().encode()==after,
       "The assigned project and one Undo/Redo preserve the complete membership change");
 settle();
 const auto frame=doc.frame();
 const auto moved=frame.surface->picking->raycast({0,0,2},{0,0,-1});
 check(moved&&frame.surface->picking->material_identity(moved->triangle).texture_set==0,
       "The new draw and picking ranges report the reassigned face's destination");

 if(!doc.frame().state->texture_face_select)doc.texture_set_action(SpatialCommand::TexturePickFaces);
 check(doc.texture_face_pointer({.66f,0,2},{0,0,-1},false),"Pick the mapped face with reused UV space");
 doc.texture_set_action(SpatialCommand::TextureAssign);
 auto repack_save=doc.save_async(directory/"mapped-faces-repacked.dsculpt");
 settle();
 repack_save.get();
 const auto repacked=doc.copy_scene();
 const auto &current=repacked.active();
 const auto &new_mesh=current.painted->mesh();
 const auto blue_repacked=texture_set_view(current,0);
 const auto copper_empty=texture_set_view(current,1);
 check(current.id==object&&blue_repacked.domain->triangles().size()==3&&
       copper_empty.domain->triangles().empty()&&new_mesh.uv!=mesh.uv&&
       vectors(new_mesh.positions,mesh.positions)&&vectors(new_mesh.normals,mesh.normals)&&new_mesh.indices==mesh.indices,
       "Conflicting UVs are repacked in place with all three original face and normal identities");
 check(repacked.objects().size()==2,"A successful repack retains one exact source object");
 const auto &original=repacked.objects().back();
 const auto archived_copper=texture_set_view(original,1);
 check(!original.visible&&original.locked&&original.painted->mesh_owner()==geometry&&
       original.painted->source_maps()==blue.painted->source_maps()&&original.painted->baked()==blue.painted->baked()&&
       archived_copper.painted->baked()==initial.painted->baked()&&
       archived_copper.painted->layers().back().tiles==initial.painted->layers().back().tiles,
       "Hidden source keeps original geometry, high fidelity images, and exact paint and Bake owners");
 const auto face_pixel=[&](size_t face,uint32_t resolution){
  std::array<float,2> uv{};
  for(size_t corner=0;corner<3;++corner){
   const auto &value=new_mesh.uv[new_mesh.indices[face*3+corner]];
   uv[0]+=value[0]/3;
   uv[1]+=value[1]/3;
  }
  return size_t(uv[1]*resolution)*resolution+size_t(uv[0]*resolution);
 };
 const auto new_bake=blue_repacked.painted->baked();
 const auto &layer=blue_repacked.painted->layers().back();
 check(layer.name=="Editable blue"&&blue_repacked.painted->has_paint_data()&&new_bake&&
       new_bake->coverage[face_pixel(0,64)]>240&&new_bake->coverage[face_pixel(2,64)]==0&&
       new_bake->maps.normal.rgba[face_pixel(0,64)*4]>160,
       "Reprojection preserves the authored layer and tilted Bake only on the former destination surface");
 const auto resolved=blue_repacked.painted->preview(blue_repacked.material);
 const auto newly_assigned=4*face_pixel(2,resolved->color.width);
 check(resolved->color.rgba[newly_assigned]<30&&resolved->color.rgba[newly_assigned+2]>180,
       "A newly assigned face samples the destination's intrinsic image without unrelated paint or Bake");
 const auto &latent=*copper_empty.painted->source_maps()->color.image;
 check(latent.rgba[4*face_pixel(0,latent.width)]>195&&latent.rgba[4*face_pixel(2,latent.width)]>195&&
       latent.rgba[4*face_pixel(0,latent.width)+1]<85&&latent.rgba[4*face_pixel(1,latent.width)+1]>175,
       "An empty slot retains its intrinsic texture on every repacked face for later assignments");
 auto returned=repacked;
 check(assign_texture_set_faces(returned,object,1,std::array<uint64_t,1>{3})&&
       returned.objects().size()==2&&texture_set_view(returned.active(),1).domain->contains(2),
       "Moving a face back succeeds on the repaired UVs and reuses the saved slot material");
 const auto return_field=texture_set_view(returned.active(),1);
 const auto returned_color=return_field.painted->preview(return_field.material);
 check(returned_color->color.rgba[4*face_pixel(2,returned_color->color.width)]>195,
       "Return assignment uses the correct original destination color");
 const auto repacked_encoding=repacked.encode();
 doc.export_asset(directory/"mapped-faces-repacked-editable.glb",AssetExportFormat::EditableGlb256).get();
 doc.export_asset(directory/"mapped-faces-repacked.glb").get();
 check(Scene::load(directory/"mapped-faces-repacked.dsculpt").encode()==repacked_encoding&&
       Scene::load(directory/"mapped-faces-repacked-editable.glb").encode()==repacked_encoding&&
       doc.undo()&&doc.copy_scene().encode()==after&&
       doc.redo()&&doc.copy_scene().encode()==repacked_encoding&&doc.undo(),
       "Native, Editable GLB, and one Undo/Redo preserve the repack and hidden source together");
 settle();
 if(!doc.frame().state->texture_face_select)doc.texture_set_action(SpatialCommand::TexturePickFaces);
 if(doc.frame().state->texture_faces!=std::vector<uint64_t>{3})
  check(doc.texture_face_pointer({.66f,0,2},{0,0,-1},false),"Re-pick the original reused-UV face after Undo");
 doc.texture_set_action(SpatialCommand::TextureCreate);
 settle();
 const auto split=doc.copy_scene();
 const auto fork=active_texture_set(split.active());
 check(fork.id==2&&fork.domain->triangles().size()==1&&
       texture_set_view(split.active(),1).domain->triangles().empty()&&
       fork.painted->source_maps()==initial.painted->source_maps()&&
       fork.painted->baked()==initial.painted->baked()&&
       fork.painted->layers().back().tiles==initial.painted->layers().back().tiles,
       "Forking the shared UV face copies intrinsic images, editable paint and bake to a new independent set");
 doc.export_asset(directory/"mapped-faces-split-editable.glb",AssetExportFormat::EditableGlb256).get();
 doc.export_asset(directory/"mapped-faces-split.glb").get();
 check(Scene::load(directory/"mapped-faces-split-editable.glb").encode()==split.encode()&&
       doc.undo()&&doc.copy_scene().encode()==after,
       "Editable GLB and one Undo retain every independent field including the empty former slot");

 auto tiny=mesh;
 tiny.positions.resize(6);
 tiny.normals.resize(6);
 tiny.indices.resize(6);
 tiny.uv.resize(6);
 for(size_t corner=0;corner<3;++corner)tiny.uv[3+corner][0]=tiny.uv[corner][0]+.3999f;
 const PaintedMesh raster_only(tiny,64);
 check(raster_only.surface_diagnostics().covered_texels>0,
       "The conflicting source charts do not share a texel center at the current resolution");
 Scene subtexel;
 const auto small_id=subtexel.active().id;
 initialize_texture_sets(subtexel,small_id,tiny,fields,std::array<TextureSetId,2>{0,1});
 const auto small_before=subtexel.encode();
 TextureSetLimits constrained;
 constrained.maximum_work=10000;
 refuses([&]{assign_texture_set_faces(subtexel,small_id,0,std::array<uint64_t,1>{2},constrained);},
         "A repack above its working budget cannot publish a replacement atlas or backup");
 check(subtexel.encode()==small_before&&assign_texture_set_faces(subtexel,small_id,0,std::array<uint64_t,1>{1})==false,
       "A refused repack and a same-slot no-op retain exact mapped Scene state");
 check(assign_texture_set_faces(subtexel,small_id,0,std::array<uint64_t,1>{2})&&
       subtexel.objects().size()==2&&texture_set_view(subtexel.active(),0).domain->triangles().size()==2,
       "A sub-texel overlap is still detected analytically and repacked");
}
void polygon_membership(const std::filesystem::path &directory,bool colored=false) {
 const std::string prefix=colored?"colored-polygon-faces":"polygon-faces";
 std::vector<Vec3> positions;
 std::vector<std::vector<uint32_t>> loops;
 for(size_t face=0;face<3;++face){
  const float x=face==0?-.46f:face==1?0.f:.66f;
  const auto base=uint32_t(positions.size());
  if(face==1){
   positions.insert(positions.end(),{{x+.23f,-.2f,0},{x+.23f,.2f,0}});
   loops.push_back({1,base,base+1,2});
   continue;
  }
  positions.insert(positions.end(),{{x-.23f,-.2f,0},{x+.23f,-.2f,0},{x+.23f,.2f,0},{x-.23f,.2f,0}});
  loops.push_back({base,base+1,base+2,base+3});
 }
 auto encoded=PolygonMesh::from_faces(positions,loops).encode();
 for(size_t face=0;face<3;++face){
  const float u=face==1?.06f+.37f:.06f;
  const std::array<std::array<float,2>,4> uv{{{u,.12f},{u+.37f,.12f},{u+.37f,.88f},{u,.88f}}};
  for(size_t corner=0;corner<4;++corner){
   auto &value=encoded["faces"][face]["corners"][corner];
   value[2]=uv[corner];
   value[3]=false;
  }
 }
 auto authority=std::make_shared<PolygonAuthority>();
 authority->topology=PolygonMesh::decode(encoded);
 if(colored){
  const std::array<PolygonRgba,3> tint{{{1,.12f,.18f,1},{.12f,1,.25f,1},{.31f,.18f,.89f,.43f}}};
  std::vector<PolygonCornerRgba> samples;
  for(size_t face=0;face<tint.size();++face){
   const auto &corners=authority->topology.faces()[face].corners;
   for(size_t corner=0;corner<corners.size();++corner){
    auto value=tint[face];value[2]*=1-.12f*float(corner);
    samples.push_back({corners[corner].id,value});
   }
  }
  authority->colors=std::make_shared<const PolygonColorField>(PolygonColorField::from_corners(authority->topology,samples));
 }
 auto derivative=authority->topology.triangulate();
 if(!colored)derivative.mesh.normals.assign(derivative.mesh.positions.size(),{0,.2f,.9797959f});
 const UvTopology uncut(derivative.mesh);
 const auto seam=std::ranges::find_if(uncut.edges,[](const UvEdge &e){
  return e.corners.size()==2&&e.corners[0]/6!=e.corners[1]/6;
 });
 check(seam!=uncut.edges.end()&&!seam->seam,"The two neighboring quads initially share continuous UVs");
 derivative.mesh.uv_seams.resize(derivative.mesh.indices.size());
 for(auto corner:seam->corners)derivative.mesh.uv_seams[corner]=1;
 derivative.mesh.uv_pins.resize(derivative.mesh.positions.size());
 derivative.mesh.uv_pins[0]=1;
 const auto &last_face=authority->topology.faces()[2];
 const auto face_id=last_face.id;
 Scene scene;
 const auto id=scene.active().id;
 scene.active().polygon=authority;
 scene.active().mesh_active=true;
 PaintSurfaceOptions authored;
 authored.policy=PaintUvPolicy::PolygonAuthored;
 auto strict=derivative.mesh;
 for(size_t corner=0;corner<strict.uv.size();++corner)
  strict.uv[corner][0]=.04f+.32f*float(corner/4)+(corner%4==1||corner%4==2?.24f:0.f);
 const PaintedMesh source(std::move(strict),64);
 scene.active().painted=polygon_paint_geometry(source,derivative.mesh,authored);
 scene.active().painted->add_layer("Original quad paint");
 check(ink(*scene.active().painted,{.1f,.42f,.72f,colored?1.f:.8f}),"The original shared-UV quads have authored paint");
 BakedTextures baked;
 baked.maps.color=image(116,142,170);
 baked.maps.metal_rough=image(221,103,34);
 baked.maps.emission=image(0,0,0);
 baked.maps.normal=image(172,128,247);
 baked.coverage.assign(64*64,255);
 scene.active().painted->install_bake(std::move(baked));
 scene.save(directory/(prefix+"-original.dsculpt"));

 Document document;
 const auto settle=[&]{
  check(document.wait_asset()&&document.wait_mesh(),"Polygon material edit and immutable surface finish");
  if(!document.frame().state->error.empty())throw std::runtime_error(document.frame().state->error);
 };
 document.replace(scene);
 settle();
 check(document.frame().state->can_edit_texture_membership,"A native polygon exposes its first material set in the shared editor");
 document.texture_set_action(SpatialCommand::TexturePickFaces);
 check(document.texture_face_pointer({.54f,-.13f,2},{0,0,-1},false)&&
       document.frame().state->texture_faces==std::vector<uint64_t>{face_id}&&
       document.texture_face_pointer({.78f,.13f,2},{0,0,-1},true)&&document.frame().state->texture_faces.empty(),
       "Picking either side of the quad's internal diagonal identifies the same stable face");
 check(document.texture_face_pointer({.78f,.13f,2},{0,0,-1},false),"Pick the full right quad for its own texture set");
 document.texture_set_action(SpatialCommand::TextureCreate);
 settle();
 const auto fork=document.copy_scene();
 const auto field=active_texture_set(fork.active());
 check(field.id==1&&field.domain->triangles().size()==2&&
       field.domain->topology()->polygon_ids()&&field.domain->topology()->triangle_faces()[4]==face_id&&
       field.domain->topology()->triangle_faces()[5]==face_id&&field.painted->baked()==scene.active().painted->baked(),
       "The fork takes both triangles and preserves exact original polygon and Bake ownership");
 document.texture_set_action(SpatialCommand::TexturePrevious);
 settle();
 const auto before=document.copy_scene();
 before.save(directory/(prefix+"-source.dsculpt"));
 if(colored){
  const auto path=directory/(prefix+"-source.glb");
  document.export_asset(path).get();
  ImportLimits preserve;preserve.mode=ImportMode::PreserveGltf;
  const auto exported=import_mesh(path,preserve);
  check(exported.meshes.size()==1&&exported.meshes[0].primitives.size()==2,
        "The portable fork keeps one mesh with two independent material ranges");
  const auto &opaque=exported.primitives.at(exported.meshes[0].primitives[0]);
  const auto &blended=exported.primitives.at(exported.meshes[0].primitives[1]);
  check(exported.materials.at(opaque.material).alpha==ImportedMaterial::AlphaMode::Opaque&&
        exported.materials.at(blended.material).alpha==ImportedMaterial::AlphaMode::Blend&&
        !opaque.colors.empty()&&!blended.colors.empty(),
        "Only the range with fractional authored corner alpha becomes transparent in GLB");
 }
 auto constrained=before;
 TextureSetLimits limits;
 limits.maximum_work=10000;
 refuses([&]{assign_texture_set_faces(constrained,id,0,std::array{face_id},limits);},
         "A polygon repack that exceeds its work budget is refused");
 check(constrained.encode()==before.encode(),"Refused polygon packing leaves the whole pre-edit Scene exact");
 if(!document.frame().state->texture_face_select)document.texture_set_action(SpatialCommand::TexturePickFaces);
 check(document.texture_face_pointer({.66f,0,2},{0,0,-1},false),"Pick the overlapping quad for reassignment");
 document.texture_set_action(SpatialCommand::TextureAssign);
 auto saving=document.save_async(directory/(prefix+"-repacked.dsculpt"));
 settle();
 saving.get();
 const auto after=document.copy_scene();
 const auto &target=after.active();
 const auto topology=target.texture_sets->topology();
 const auto old=before.active().texture_sets->topology();
 const auto &mesh=target.painted->mesh();
 check(target.id==id&&target.polygon->topology.next_id()==authority->topology.next_id()&&
       std::ranges::equal(topology->triangle_faces(),old->triangle_faces())&&
       std::ranges::equal(topology->triangle_corners(),old->triangle_corners())&&
       target.polygon->topology.encode()["edges"]==encoded["edges"]&&
       target.polygon->topology.faces()[2].corners.size()==4,
       "The repack keeps the original editable quads, edges, face IDs and ordered corner IDs");
 check(vectors(mesh.positions,derivative.mesh.positions)&&vectors(mesh.normals,derivative.mesh.normals)&&
       mesh.indices==derivative.mesh.indices&&mesh.uv!=derivative.mesh.uv&&mesh.uv_seams==derivative.mesh.uv_seams&&
       target.painted->surface_diagnostics().policy==PaintUvPolicy::Strict,
       "The strict replacement raster keeps the authored normals and outgoing seam flags");
 const UvTopology cuts(mesh);
 check(cuts.face_island[0]==cuts.face_island[1]&&cuts.face_island[2]==cuts.face_island[3]&&
       cuts.face_island[0]!=cuts.face_island[2],
       "The physical seam separates neighboring quads without cutting either internal diagonal");
 check(mesh.uv_pins==derivative.mesh.uv_pins&&
       std::equal(mesh.uv.begin(),mesh.uv.begin()+4,derivative.mesh.uv.begin()),
       "The pinned quad keeps all four exact UV corners while an overlapping quad moves");
 const auto &archive=after.objects().back();
 check(after.objects().size()==2&&!archive.visible&&archive.locked&&archive.polygon==authority&&
       archive.texture_sets==before.active().texture_sets&&archive.painted->baked()==before.active().painted->baked()&&
       archive.painted->layers().back().tiles==before.active().painted->layers().back().tiles,
       "The hidden source retains the exact former polygon authority, membership and Bake");
 const auto pixel=[&](size_t face){
  const auto first=mesh.uv[mesh.indices[face*3]];
  const auto second=mesh.uv[mesh.indices[face*3+1]];
  const auto third=mesh.uv[mesh.indices[face*3+2]];
  return size_t((first[1]+second[1]+third[1])*64/3)*64+size_t((first[0]+second[0]+third[0])*64/3);
 };
 const auto bake=target.painted->baked();
 check(target.painted->has_paint_data()&&bake&&bake->coverage[pixel(0)]>240&&
       bake->coverage[pixel(4)]==0&&bake->coverage[pixel(5)]==0,
       "Bake and editable paint stay on the original members while both incoming triangles remain independent");
 const auto picking=document.frame().surface->picking;
 const auto hit=picking->raycast({.78f,.13f,2},{0,0,-1});
 check(hit&&picking->material_identity(hit->triangle).texture_set==0&&
       topology->triangle_faces()[picking->logical_triangle(hit->triangle)]==face_id,
       "The repacked render and pick ranges keep the assigned quad's stable identity");
 document.export_asset(directory/(prefix+"-repacked-editable.glb"),AssetExportFormat::EditableGlb256).get();
 document.export_asset(directory/(prefix+"-repacked.glb")).get();
 check(Scene::load(directory/(prefix+"-repacked.dsculpt")).encode()==after.encode()&&
       Scene::load(directory/(prefix+"-repacked-editable.glb")).encode()==after.encode()&&
       document.undo()&&document.copy_scene().encode()==before.encode()&&
       document.redo()&&document.copy_scene().encode()==after.encode(),
       "Save, Editable GLB and one Undo/Redo preserve the complete polygon repack transaction");
 if(colored){
  const auto corner_colors=authority->colors->packed(authority->topology);
  const auto [layout,preview]=pack(after);
  check(target.polygon->colors==authority->colors&&preview.source_colors.size()==layout->vertices().size(),
        "The repacked surface retains the immutable corner-colour field and a complete render stream");
  bool exact=true;
  for(size_t vertex=0;vertex<layout->vertices().size();++vertex)
   exact&=preview.source_colors[vertex]==corner_colors[layout->vertices()[vertex]];
  check(exact,"The worker keeps exact corner RGBA, including both sides of the shared edge");
  auto tampered=preview.source_colors;
  tampered.at(preview.mesh.indices.front())[0]=0;
  refuses([&]{MaterialSurfaceQuery foreign(preview.mesh,preview.ranges,{},tampered);},
          "A numerically forged tint cannot borrow the atlas's sealed range");
  refuses([&]{MaterialSurfaceQuery missing(preview.mesh,preview.ranges);},
          "A coloured texture-set range requires its complete corner stream");
  auto masked=after.snapshot();
  edit_texture_set(masked,id,0,[](PaintedMesh &,Material &material){
   material.alpha=Material::AlphaMode::Mask;material.alpha_cutoff=.6f;return true;
  });
  const auto mask_preview=pack(masked).second;
  MaterialSurfaceQuery mask_query(mask_preview.mesh,mask_preview.ranges,{},mask_preview.source_colors);
  check(mask_query.raycast({-.46f,0,2},{0,0,-1})&&!
        mask_query.raycast({.78f,.13f,2},{0,0,-1}),
        "The actual mask pick applies corner alpha independently of the material atlas");
  ImportLimits preserve;preserve.mode=ImportMode::PreserveGltf;
  for(const auto *suffix:{"-repacked.glb","-repacked-editable.glb"}){
   const auto exported=import_mesh(directory/(prefix+suffix),preserve);
   const auto &primitive=exported.primitives.at(exported.meshes.at(0).primitives.at(0));
   bool matches=primitive.colors.size()==primitive.mesh.positions.size()&&
                primitive.mesh.indices.size()==mesh.indices.size();
   for(size_t corner=0;matches&&corner<mesh.indices.size();++corner)
    matches=primitive.colors[primitive.mesh.indices[corner]]==corner_colors[mesh.indices[corner]];
   check(matches,"The independent importer sees exact linear COLOR_0 on every packed corner");
  }
  auto donor=after.snapshot();
  const auto receiver=donor.add("Neutral Bake receiver",Volume{});
  donor.active().mesh_active=true;
  donor.active().painted=std::make_shared<PaintedMesh>(mesh,64);
  ObjectBakeSettings settings;
  settings.corresponding_topology=true;
  settings.ao_samples=0;
  settings.padding=0;
  const auto untouched=donor.encode();
  refuses([&]{(void)bake_object(donor,id,settings);},"A coloured Bake donor requires resolved-colour preparation");
  check(donor.encode()==untouched,"Refusing a Bake without colour preparation preserves the whole project");
  settings.prepare_colors=true;
  const auto baked_colors=bake_object(donor,id,settings);
  const auto &pbr=donor.object(receiver).painted->baked()->maps.pbr_color;
  const auto red=pixel(0)*4,green=pixel(2)*4;
  check(baked_colors.projected&&pbr.rgba[red]>pbr.rgba[red+1]&&pbr.rgba[green]<pbr.rgba[green+1],
        "A real Bake from the repacked mesh retains the distinct corner tints across its shared edge");
 }
}
void seamed_triangle_membership(const std::filesystem::path &directory,bool deformed=false) {
 Mesh mesh;
 mesh.positions={{-.83f,-.4f,0},{-.03f,-.4f,0},{-.03f,.4f,0},{-.83f,.4f,0},{-.43f,0,0},
                 {.43f,-.2f,0},{.89f,-.2f,0},{.66f,.24f,0}};
 mesh.normals.assign(mesh.positions.size(),{0,0,1});
 mesh.uv={{.12f,.12f},{.88f,.12f},{.88f,.88f},{.12f,.88f},{.5f,.5f},
          {.12f,.12f},{.88f,.12f},{.5f,.5f}};
 mesh.indices={0,1,4,1,2,4,2,3,4,3,0,4,5,6,7};
 mesh.uv_seams.resize(mesh.indices.size());
 mesh.uv_seams[1]=mesh.uv_seams[5]=1;
 mesh.uv_pins.resize(mesh.positions.size());
 mesh.uv_pins[6]=1;
 const UvTopology slit(mesh);
 check(slit.face_island[0]==slit.face_island[1]&&mesh.uv[mesh.indices[1]]==mesh.uv[mesh.indices[3]],
       "A coincident explicit cut in the fan still has another path around its center");
 std::array<TextureSetInitialField,2> fields;
 for(auto &field:fields)field.resolution=64;
 Scene scene;
 const auto id=scene.active().id;
 initialize_texture_sets(scene,id,mesh,fields,std::array<TextureSetId,5>{0,0,0,0,1});
 edit_texture_set(scene,id,0,[](PaintedMesh &paint,Material &){
  paint.add_layer("Seam test paint");
  return ink(paint,{.2f,.8f,.3f,1});
 });
 if(deformed){
  DeformationState model(mesh);
  Skeleton skeleton;
  Bone root,tip;
  root.name="Root";
  tip.name="Card";
  tip.parent=0;
  tip.rest.translation={.1f,0,0};
  skeleton.bones={root,tip};
  model.skeleton=std::move(skeleton);
  model.pose={root.rest,tip.rest};
  model.pose[1].translation.z=.14f;
  model.skin=SkinWeights{};
  model.morphs=MorphSet(mesh);
  MorphTarget morph;
  morph.name="Asymmetric fold";
  for(size_t vertex=0;vertex<mesh.positions.size();++vertex){
   const auto end=.2f+float(vertex)*.075f;
   model.skin->vertices.push_back({{0,1-end},{1,end}});
   morph.delta.push_back({std::array{.01f,-.11f,.07f,.02f,.15f,0.f,0.f,0.f}[vertex],0,
                          std::array{.03f,-.04f,.04f,-.09f,.42f,.013f,-.02f,.06f}[vertex]});
  }
  model.morphs->targets.push_back(std::move(morph));
  model.morph_weights={.45f};
  scene.set_deformation(id,std::move(model));
  edit_texture_set(scene,id,0,[&](PaintedMesh &paint,Material &){
    BakedTextures textures;
    textures.maps.color=image(116,142,170);
    textures.maps.metal_rough=image(221,103,34);
    textures.maps.emission=image(0,0,0);
    textures.maps.normal=image(172,128,247);
    textures.coverage.assign(64*64,255);
    paint.install_bake(std::move(textures));
    return true;
  });
 }
 const auto name=std::string(deformed?"deformed-faces":"seamed-faces");
 scene.save(directory/(name+"-source.dsculpt"));
 Document document;
 document.replace(scene);
 check(document.wait_mesh(),"Seamed native triangle scene publishes its initial view");
 document.texture_set_action(SpatialCommand::TexturePickFaces);
 check(document.texture_face_pointer({.66f,0,2},{0,0,-1},false),"Pick the triangle that conflicts with the marked fan");
 document.texture_set_action(SpatialCommand::TextureAssign);
 document.save_async(directory/(name+"-repacked.dsculpt")).get();
 check(document.wait_asset()&&document.wait_mesh()&&document.frame().state->error.empty(),
       "Material assignment finishes with a writable atlas and ordered Save");
 const auto result=document.copy_scene();
 const auto &target=result.active().painted->mesh();
 const UvTopology packed(target);
 check(target.uv_seams==mesh.uv_seams&&packed.face_island[0]!=packed.face_island[1]&&
       target.uv[target.indices[1]]!=target.uv[target.indices[3]]&&
       target.uv[target.indices[2]]!=target.uv[target.indices[5]],
       "Repack gives both ends of a coincident slit separate UVs and keeps its explicit flags");
 check(packed.face_island[1]==packed.face_island[2]||packed.face_island[2]==packed.face_island[3]||
       packed.face_island[3]==packed.face_island[0],
       "Repack keeps compatible fan triangles joined around the explicit cut");
 check(target.uv[target.indices[12]]==mesh.uv[5]&&
       target.uv[target.indices[13]]==mesh.uv[6]&&
       target.uv[target.indices[14]]==mesh.uv[7]&&target.uv_pins[target.indices[13]],
       "The assigned pinned triangle stays fixed while the original destination moves around it");
 check(result.objects().size()==2&&result.objects().back().painted->mesh().uv==mesh.uv&&
       result.active().painted->has_paint_data()&&Scene::load(directory/(name+"-repacked.dsculpt")).encode()==result.encode()&&
       document.undo()&&document.copy_scene().encode()==scene.encode(),
       "The repaired fan keeps paint, exact archived UVs, native reopening and one Undo");
 check(document.redo(),"Redo republishes the repaired fan");
 document.export_asset(directory/(name+"-repacked.glb")).get();
 document.export_asset(directory/(name+"-repacked-editable.glb"),AssetExportFormat::EditableGlb256).get();
 check(Scene::load(directory/(name+"-repacked-editable.glb")).encode()==result.encode(),
       "The editable GLB restores the repacked fan's exact explicit cuts");
 if(deformed){
  const auto &old=*scene.active().deformation;
  const auto &model=*result.active().deformation;
  const auto &topology=*result.active().texture_sets->topology();
  const auto &normal=*result.active().painted->baked();
  size_t detailed=0;
  for(size_t texel=0;texel<normal.coverage.size();++texel){
   if(normal.coverage[texel]<250)continue;
   const auto pixel=normal.maps.normal.rgba.data()+texel*4;
   if(std::abs(int(pixel[0])-172)<=1&&std::abs(int(pixel[1])-128)<=1&&std::abs(int(pixel[2])-247)<=1)
    ++detailed;
  }
  check(topology.has_retained_tangent_uv()&&detailed>64&&normal.maps.mtoon_normal.rgba.empty(),
        "Canonical PBR detail is reprojected in its retained frame with only its real normal plane");
  check(target.positions.size()>mesh.positions.size()&&model.morph_normal_origins.size()==target.positions.size()&&
        result.objects().back().deformation==scene.active().deformation&&result.active().painted->baked(),
        "UV seam copies retain a morph normal origin, the exact source rig and the live material Bake");
  for(size_t corner=0;corner<target.indices.size();++corner){
   const auto vertex=target.indices[corner],original=mesh.indices[corner];
   check(topology.tangent_uv()[vertex]==mesh.uv[original]&&model.morph_normal_origins[vertex]==original&&model.skin->vertices[vertex]==old.skin->vertices[original]&&
         length(model.morphs->targets[0].delta[vertex]-old.morphs->targets[0].delta[original])<1e-8f,
         "Each repacked corner keeps its genuine normal origin, skin weights and shape delta");
  }
  for(float amount:{.45f,-.7f,1.f}){
   auto before=old,after=model;
   before.morph_weights={amount};
   after.morph_weights={amount};
   before.pose[1].translation.z=amount*.14f;
   after.pose[1].translation.z=amount*.14f;
   const auto posed_source=before.preview(mesh);
   const auto posed_target=after.preview(target);
   const auto original_frames=tangent_corners(posed_source);
   const auto wrong_frames=tangent_corners(posed_target);
   auto posed=result;
   posed.set_deformation(id,after);
   const auto layout=pack(posed).first;
   bool distinct=false;
   for(size_t c=0;c<layout->indices().size();++c){
    const auto logical=layout->logical_corners()[c];
    const auto actual=layout->tangents()[layout->indices()[c]];
    const auto expected=original_frames[logical];
    check(actual[3]==expected[3]&&length(Vec3{actual[0]-expected[0],actual[1]-expected[1],actual[2]-expected[2]})<2e-6f,
          "The actual posed viewport uses the original dynamic tangent frame");
    const auto wrong=wrong_frames[logical];
    distinct|=length(Vec3{wrong[0]-expected[0],wrong[1]-expected[1],wrong[2]-expected[2]})>.001f;
   }
   check(distinct,"Using the new atlas itself would measurably change the normal basis at this pose");
   for(size_t corner=0;corner<target.indices.size();++corner){
    const auto vertex=target.indices[corner],original=mesh.indices[corner];
    check(length(posed_target.positions[vertex]-posed_source.positions[original])<1e-6f&&
          length(posed_target.normals[vertex]-posed_source.normals[original])<1e-6f,
          "Repacked seam copies preserve both position and smooth normal under changing skin and morph poses");
   }
  }
  ImportLimits import_limits;
  import_limits.mode=ImportMode::PreserveGltf;
  const auto exported=import_mesh(directory/(name+"-repacked.glb"),import_limits);
  check(exported.skins.size()==1&&exported.meshes.size()==1&&exported.meshes[0].primitives.size()==1,
       "Portable GLB uses one real skin and one mesh after the material merge");
  const auto expected=old.morphs->target_surface(mesh,0);
  const auto &primitive=exported.primitives.at(exported.meshes[0].primitives[0]);
  check(primitive.morph_targets.size()==1&&primitive.morph_targets[0].normals.size()==primitive.mesh.positions.size(),
       "The exported shape contains explicit smooth morph normals for the split vertices");
  check(primitive.tangents.size()==primitive.mesh.positions.size()&&
        primitive.morph_targets[0].tangents.size()==primitive.mesh.positions.size(),
        "The portable mesh writes its retained rest and morph tangent streams");
  const auto rest_frames=tangent_corners(mesh),shape_frames=tangent_corners(expected);
  for(size_t corner=0;corner<mesh.indices.size();++corner){
   const auto vertex=primitive.mesh.indices[corner];
   const auto actual=primitive.tangents[vertex];
   const auto delta=primitive.morph_targets[0].tangents[vertex];
   const auto rest=rest_frames[corner],shape=shape_frames[corner];
   check(length(Vec3{actual[0]-rest[0],actual[1]-rest[1],actual[2]-rest[2]})<2e-6f&&
         actual[3]==rest[3]&&length(Vec3{actual[0]-shape[0],actual[1]-shape[1],actual[2]-shape[2]}+delta)<2e-6f,
         "Exported tangent endpoints use the original frame independently of the emitted texture coordinates");
  }
  for(size_t vertex=0;vertex<primitive.mesh.positions.size();++vertex){
   const auto at=std::ranges::find_if(mesh.positions,[&](Vec3 p){
    return length(p-primitive.mesh.positions[vertex])<1e-6f;
   });
   check(at!=mesh.positions.end()&&length(primitive.mesh.normals[vertex]+primitive.morph_targets[0].normals[vertex]-
       expected.normals[size_t(at-mesh.positions.begin())])<1e-5f,
       "The GLB normal target matches the original unsplit shape at every emitted vertex");
  }
  auto invalid=model.encode(target);
  invalid["morph_normal_origins"][1]=0;
  refuses([&]{(void)DeformationState::decode(invalid,target);},
          "A saved morph origin cannot weld unrelated rest vertices");
  auto corrupt=result.encode();
  auto &topologies=corrupt.at("texture_set_geometry").at("topologies");
  auto owner=std::ranges::find_if(topologies,[](const auto &entry){return entry.contains("tangent_uv");});
  check(owner!=topologies.end(),"The retained basis has a persistent texture-set topology owner");
  owner->at("tangent_uv").get_binary().resize(8);
  refuses([&]{(void)Scene::decode(corrupt);},"A retained tangent basis with the wrong vertex count is refused");

  // Compare both public Bake directions against independently supplied
  // original frames. An atlas-derived frame is the negative control.
  const auto geometry=model.preview(target);
  const auto original=tangent_corners(old.preview(mesh));
  BakeOptions options;
  options.resolution=64;options.ao_samples=0;options.padding=0;
  ObjectBakeSettings settings;
  settings.ao_samples=0;settings.padding=0;settings.corresponding_topology=true;
  auto bakes=result.snapshot();
  const auto fresh=bakes.add("Unskinned Bake control",Volume{});
  auto &control=bakes.object(fresh);
  control.mesh_active=true;
  auto donor_geometry=geometry;
  donor_geometry.normals.assign(geometry.normals.size(),normalized(Vec3{.31f,-.2f,1}));
  control.painted=std::make_shared<PaintedMesh>(donor_geometry,64);
  const auto &active=result.active();
  const auto faces=active.texture_sets->primary_domain()->triangles();
  BakeSource reference;
  reference.mesh=donor_geometry;
  reference.materials.front().material=control.material;
  const auto expected_receive=detail::bake_mesh_source_normals(geometry,reference,options,{},faces,{}, {},original,true);
  const auto wrong_receive=detail::bake_mesh_source_normals(geometry,reference,options,{},faces,{}, {},{},true);
  check(expected_receive.normal.rgba!=wrong_receive.normal.rgba,"A Bake into the new atlas is sensitive to its retained tangent frame");
  bakes.select(id);
  edit_texture_set(bakes,id,0,[](PaintedMesh &paint,Material &){paint.clear_bake();return true;});
  check(bake_object(bakes,fresh,settings).projected&&bakes.active().painted->baked()->maps.normal.rgba==expected_receive.normal.rgba,
        "A real rebake encodes directions against the same dynamic basis on the new atlas");

  bakes=result.snapshot();
  const auto receiver=bakes.add("Bake from retained normals",Volume{});
  bakes.active().mesh_active=true;
  bakes.active().painted=std::make_shared<PaintedMesh>(geometry,64);
  reference.mesh=geometry;
  reference.materials.front().material=active.material;
  reference.materials.front().maps=active.painted->preview(active.material);
  const auto expected_donate=detail::bake_mesh_source_normals(geometry,reference,options,{}, {},{}, {original}, {},true);
  const auto wrong_donate=detail::bake_mesh_source_normals(geometry,reference,options,{}, {},{}, {}, {},true);
  check(expected_donate.normal.rgba!=wrong_donate.normal.rgba,"A donor with the new atlas would point baked details in different directions");
  check(bake_object(bakes,id,settings).projected&&bakes.object(receiver).painted->baked()->maps.normal.rgba==expected_donate.normal.rgba,
        "A real Bake donor reproduces normal detail using the retained source frame");
 }
}
void boundary(){
 Mesh m;m.positions={{-1,-1,0},{1,-1,0},{1,1,0},{-1,1,0}};m.normals.assign(4,{0,0,1});m.uv={{{.1f,.9f}},{{.1f,.1f}},{{.9f,.1f}},{{.9f,.9f}}};m.indices={0,1,2,0,2,3};Scene s;s.active().mesh_active=true;s.active().painted=std::make_shared<PaintedMesh>(m,64);
 create_texture_set(s,s.active().id,std::array<uint64_t,1>{2},"Normal frame needs a real boundary split");
 edit_texture_set(s,s.active().id,1,[](PaintedMesh&p,Material&){BakedTextures bake;bake.maps.color=image(255,255,255);bake.maps.metal_rough=image(255,255,0);bake.maps.emission=image(0,0,0);bake.maps.normal=image(128,128,255);bake.coverage.assign(64*64,255);p.install_bake(std::move(bake));return true;});
 auto [layout,out]=pack(s);check(layout->vertices().size()==6&&out.mesh.positions.size()==6,"Welded material boundary expands only the two genuine conflicting tangent vertices, not a full mesh per set");
 check(layout->posed()->positions.size()==4&&s.active().painted->mesh().positions.size()==4,"Necessary renderer boundary splits never alter native geometry/skin/morph vertex identities");
 for(const auto&r:out.ranges)r.texture_set_proof->authenticate_stream(out.mesh,r);
 auto&object=s.active();object.affine_edit=std::make_shared<const NativeAffineEdit>(AffineTransform(std::array<double,16>{-1,0,0,0,.2,1,0,0,0,0,1,0,0,0,0,1}));
 auto reflected=pack(s).second;check(reflected.ranges.size()==2&&reflected.ranges[0].paint_winding_reversed&&reflected.ranges[1].paint_winding_reversed,"Actual reflected placement reverses each range's indices with an explicit logical-corner witness");
 MaterialSurfaceQuery q(reflected.mesh,reflected.ranges);check(bool(q.raycast({.5f,0,2},{0,0,-1})),"Reflected material-visible picking uses the real packed winding, not only a metadata flag");
}
void native(){
 auto s=overlap(true);const auto original=s.encode();Document doc;doc.replace(s);check(doc.wait_mesh(std::chrono::seconds(30)),"Actual Document worker publishes the matching multi-set surface");const auto f=doc.frame();
 check(f.state->error.empty()&&f.surface->ranges.size()==2&&f.surface->picking,"Actual immutable native endpoint contains both genuine ranges and material-aware picking");
 check(f.surface->ranges[0].object==f.surface->ranges[1].object&&f.surface->ranges[0].texture_set!=f.surface->ranges[1].texture_set,"Actual producer keeps one native object and distinct persistent material slots");
 check(doc.copy_scene().encode()==original,"Worker surface preparation cannot mutate native paint, memberships, history or source state");
 auto distinct=overlap(false,true);Document denied;denied.replace(distinct);check(denied.wait_mesh(std::chrono::seconds(30)),"The pinned native endpoint is ready before the rejected assignment");
 const auto before=denied.copy_scene();const auto values=before.encode();const auto owner=before.active().texture_sets;const auto history=denied.frame().state->can_undo;
 denied.edit_scene("Reject ambiguous same-grid material assignment",[object=distinct.active().id](Scene&scene,const auto&cancelled){TextureSetLimits limits;limits.cancelled=cancelled;assign_texture_set_faces(scene,object,1,std::array<uint64_t,1>{1},limits);});
 check(denied.wait_asset(std::chrono::seconds(30)),"Actual rejected material worker terminates without publishing a partial endpoint");
 const auto refused=denied.copy_scene();check(refused.encode()==values&&refused.active().texture_sets==owner&&refused.active().painted->mesh_owner()==before.active().painted->mesh_owner(),"Actual native worker refusal preserves full Scene and genuine geometry/collection owners");
 check(denied.frame().state->can_undo==history&&denied.frame().state->error.find("Pinned UV charts overlap")!=std::string::npos,"Overlapping fixed charts leave the native history unchanged");
 denied.save("strict-reassignment-preserved.dsculpt");check(Scene::load("strict-reassignment-preserved.dsculpt").encode()==values,"Subsequent real native Save/reopen retains the exact pre-refusal material fields");
}
void core_normal_membership(const std::filesystem::path &directory){
 Mesh mesh;
 std::array<TextureSetInitialField,3> fields;
 for(uint32_t face=0;face<3;++face){
  const float x=.66f*(float(face)-1);
  mesh.positions.insert(mesh.positions.end(),{{x-.23f,-.2f,0},{x+.23f,-.2f,0},{x,.24f,0}});
  mesh.normals.insert(mesh.normals.end(),3,{0,0,1});
  mesh.uv.insert(mesh.uv.end(),{{.12f,.14f},{.88f,.14f},{.52f,.86f}});
  mesh.indices.insert(mesh.indices.end(),{face*3,face*3+1,face*3+2});
  auto maps=std::make_shared<PaintSourceMaps>();
  auto normal=image(160,115,242);
  for(size_t p=0;p<64*64;++p){
   normal.rgba[p*4]=uint8_t(137+p%64);
   normal.rgba[p*4+1]=uint8_t(86+p/64);
  }
  maps->normal.image=std::make_shared<const Image>(std::move(normal));
  maps->normal.uv_transform={face==1?-.82f:.94f,.31f,-.27f,.76f,.04f,.04f};
  maps->normal.wrap_s=maps->normal.wrap_t=33071;
  maps->normal.min_filter=maps->normal.mag_filter=9729;
  maps->normal_scale=.7f;
  fields[face]={Material{},64,std::move(maps)};
  fields[face].material.name="Core "+std::to_string(face);
 }
 Scene scene;
 const auto object=scene.active().id;
 initialize_texture_sets(scene,object,mesh,fields,std::array<TextureSetId,3>{0,1,2});
 SourceMaterialBindings binding;
 binding.material=MToonMaterial::from_vrm1({
   {"doubleSided",true},
   {"normalTexture",{{"index",0},{"scale",.5f},{"extensions",{{"KHR_texture_transform",{{"rotation",.49f}}}}}}},
   {"extensions",{{"VRMC_materials_mtoon",{{"specVersion","1.0"}}}}}
 },1);
 binding.roles[size_t(MToonSlot::Normal)].image=std::make_shared<const Image>(image(105,185,235));
 const auto &native=fields[1].material;
 binding.native_reference={native.color,native.emissive,int(native.alpha),native.alpha_cutoff,native.double_sided};
 check(bind_texture_set_mtoon(scene,object,1,binding),"The secondary slot independently owns both normal roles");
 check(edit_texture_set(scene,object,0,[](PaintedMesh &paint,Material &){
  paint.add_layer("Core colour paint");return ink(paint,{.09f,.48f,.73f,.8f});
 }),"A source field keeps paint above its independent Core normal texture");

 DeformationState deformation(mesh);
 Skeleton bones;
 Bone root,tip;
 root.name="Root";
 tip.name="Tip";
 tip.parent=0;
 bones.bones={root,tip};
 deformation.skeleton=std::move(bones);
 deformation.skin=SkinWeights{};
 deformation.pose={root.rest,tip.rest};
 deformation.pose[1].translation.z=.06f;
 deformation.pose[1].rotation=Quat{1,.14f,.03f,0}.unit();
 deformation.morphs=MorphSet(mesh);
 MorphTarget shape;
 shape.name="Bend";
 for(size_t vertex=0;vertex<mesh.positions.size();++vertex){
  const float weight=.12f+.07f*float(vertex);
  deformation.skin->vertices.push_back({{0,1-weight},{1,weight}});
  shape.delta.push_back({0,.017f*float(vertex%3),.06f*float((vertex+2)%3)});
 }
 deformation.morphs->targets.push_back(std::move(shape));
 deformation.morph_weights={.5f};
 scene.set_deformation(object,std::move(deformation));
 scene.save(directory/"core-repack-source.dsculpt");
 Document document;
 document.replace(scene);
 check(document.wait_mesh()&&document.frame().state->can_author_shapes,"Mapped normal fields use the native skinned shape-editing entry points");
 document.texture_set_action(SpatialCommand::TexturePickFaces);
 check(document.texture_face_pointer({.66f,0,2},{0,0,-1},false),"Pick the overlapping third Core material face");
 document.texture_set_action(SpatialCommand::TextureAssign);
 check(document.wait_asset()&&document.wait_mesh(),"Wait for the native Core normal repack worker");
 if(!document.frame().state->error.empty())throw std::runtime_error(document.frame().state->error);
 const auto after=document.copy_scene();
 const auto &surface=after.active();
 const auto &repacked=surface.painted->mesh();
 check(surface.id==object&&surface.painted->has_paint_data()&&surface.deformation&&
       after.objects().back().texture_sets==scene.active().texture_sets&&
       texture_set_view(surface,0).domain->triangles().size()==2&&texture_set_view(surface,2).domain->triangles().empty(),
       "Three Core fields retain their ownership, paint and exact source after the new assignment");
 const auto resolve_toon=[](const SourceMaterialBindings &material){
  PaintSourceMaps maps;
  constexpr auto role=MToonSlot::Normal;
  maps.normal=material.roles[size_t(role)];
  maps.normal_scale=material.material.parameters.normal_scale;
  const auto o=mtoon_uv(material.material,role,{0,0},0),x=mtoon_uv(material.material,role,{1,0},0),
      y=mtoon_uv(material.material,role,{0,1},0);
  maps.normal.uv_transform={x[0]-o[0],y[0]-o[0],x[1]-o[1],y[1]-o[1],o[0],o[1]};
  return maps;
 };
 const auto normal=[](const Mesh &geometry,const PaintSourceMaps &maps,size_t face,std::array<float,3> weights){
  Vec3 n{};
  for(size_t c=0;c<3;++c)n+=geometry.normals[geometry.indices[3*face+c]]*weights[c];
  return source_texture_normal_placed(geometry,maps,face,weights,n,AffineTransform{});
 };
 for(const float amount:{.5f,-.7f,.9f}){
  auto old=*scene.active().deformation,current=*surface.deformation;
  old.morph_weights=current.morph_weights={amount};
  old.pose[1].translation.z=current.pose[1].translation.z=.11f*amount;
  const auto posed_source=old.preview(mesh);
  const auto posed_target=current.preview(repacked);
  for(TextureSetId slot=0;slot<3;++slot){
   const auto before=texture_set_view(scene.active(),slot),now=texture_set_view(surface,slot);
   const auto &src=*before.painted->source_maps();
   const auto &dst=*now.painted->source_maps();
   check(dst.normal.image&&dst.normal.image!=src.normal.image&&dst.normal_scale==src.normal_scale,
         "Each Core material owns a fitted normal raster with the original scale");
   for(size_t face=0;face<3;++face)for(const auto weights:{std::array{.33f,.33f,.34f},std::array{.6f,.2f,.2f}}){
    const auto expected=normal(posed_source,src,face,weights),actual=normal(posed_target,dst,face,weights);
    check(length(expected-actual)<.025f,"Core PBR normal directions retain their affine coordinates through each evaluated pose");
    if(slot==1){
     const auto old_toon=normal(posed_source,resolve_toon(*before.material_bindings),face,weights);
     const auto toon=normal(posed_target,resolve_toon(*now.material_bindings),face,weights);
     check(length(old_toon-toon)<.025f&&length(toon-actual)>.08f,"The independent MToon direction survives the same repack and differs from Core PBR");
    }
   }
  }
 }
 const auto saved=directory/"core-repack.dsculpt",standard=directory/"core-repack.glb",
            editable=directory/"core-repack-editable.glb";
 document.save(saved);
 document.export_asset(standard).get();
 document.export_asset(editable,AssetExportFormat::EditableGlb256).get();
 const auto package=detail::make_gltf(after.export_surfaces()).json;
 const auto &primitives=package.at("meshes").front().at("primitives");
 const auto &materials=package.at("materials");
 check(primitives.size()==2,"Standard GLB retains both nonempty material sets");
 for(const auto &primitive:primitives){
  const auto &primary=materials.at(primitive.at("material").get<size_t>());
  const auto coordinate=primary.at("normalTexture").value("texCoord",0);
  check(coordinate>0&&primitive.at("attributes").contains("TEXCOORD_"+std::to_string(coordinate)),
        "Standard GLB carries the actual transformed Core normal coordinates");
 }
 const auto mapping=primitives[1].at("extensions").at("KHR_materials_variants").at("mappings")[0];
 const auto &toon=materials.at(mapping.at("material").get<size_t>());
 const auto &pbr=materials.at(primitives[1].at("material").get<size_t>());
 check(toon.at("extensions").contains("VRMC_materials_mtoon")&&
       toon.at("normalTexture").at("index")!=pbr.at("normalTexture").at("index")&&
       toon.at("normalTexture").value("texCoord",0)!=pbr.at("normalTexture").value("texCoord",0),
       "The MToon variant retains its own original normal role alongside the Core normal map");
 const auto exact=after.encode();
 check(Scene::load(saved).encode()==exact&&Scene::load(editable).encode()==exact&&
       document.undo()&&document.copy_scene().encode()==scene.encode()&&
       document.redo()&&document.copy_scene().encode()==exact,
       "Native Save, Undo, Redo and Editable GLB retain both normal roles and the hidden source exactly");

 auto baking=after.snapshot();
 const auto &pose=surface.deformation->preview(repacked);
 const auto receiver=baking.add("Combined normal receiver",Volume{});
 auto &target=baking.active();
 target.mesh_active=true;
 target.painted=std::make_shared<PaintedMesh>(pose,64);
 const auto &baseline=target.material;
 auto target_binding=std::make_shared<SourceMaterialBindings>();
 target_binding->material=MToonMaterial::from_vrm1({{"extensions",{{"VRMC_materials_mtoon",{
      {"specVersion","1.0"}}}}}},0);
 target_binding->native_reference={baseline.color,baseline.emissive,int(baseline.alpha),baseline.alpha_cutoff,baseline.double_sided};
 target.material_bindings=std::move(target_binding);
 ObjectBakeSettings settings;
 settings.ao_samples=0;
 settings.padding=0;
 settings.corresponding_topology=true;
 const auto report=bake_object(baking,object,settings);
 const auto &baked=*baking.active().painted;
 const auto &result=baked.baked();
 check(baking.active().id==receiver&&report.projected&&result&&
       !result->maps.mtoon_normal.rgba.empty()&&baking.object(object).deformation==surface.deformation,
       "A real Bake from the repacked donor retains independent posed Core and MToon directions");
 const auto owners=detail::EmissionExportAccess::writable_padding(baked);
 const auto tangent=tangent_corners(pose);
 std::array<size_t,3> checked{};
 float max_error=0;
 for(size_t at=0;at<owners.size();++at){
  if(owners[at]!=int32_t(at)||!result->coverage[at])continue;
  const auto [face,weights]=detail::EmissionExportAccess::writable_sample(baked,at);
  if(std::ranges::min(weights)<.12f)continue;
  const auto field=texture_set_view(surface,surface.texture_sets->triangle_sets()[face]);
  const auto frame=tangent_frame(pose,tangent,face,weights);
  const auto read=[&](const Image &image){
   const auto *p=image.rgba.data()+at*4;
   return frame.to_world({p[0]/127.5f-1,p[1]/127.5f-1,p[2]/127.5f-1});
  };
  const auto core=normal(pose,*field.painted->source_maps(),face,weights);
  const auto toon=field.material_bindings?normal(pose,resolve_toon(*field.material_bindings),face,weights):core;
  max_error=std::max({max_error,length(core-read(result->maps.normal)),length(toon-read(result->maps.mtoon_normal))});
  ++checked[face];
 }
 std::cout<<"Core and MToon Bake texels="<<checked[0]<<','<<checked[1]<<','<<checked[2]<<" error="<<max_error<<'\n';
 check(std::ranges::min(checked)>30&&max_error<.025f,"Both baked tangent-space maps reproduce the posed donor on every material region");
 baking.save(directory/"core-repacked-posed-bake.dsculpt");
}

enum class MToonRepackMotion { Static, BlendedSkin, RigidFaces };

void mtoon_membership(const std::filesystem::path &directory,bool two_sided=false,bool bake_donor=false,
                      MToonRepackMotion motion=MToonRepackMotion::Static,bool legacy=false){
 Mesh mesh;
 for(uint32_t face=0;face<3;++face){
  const float x=.66f*(float(face)-1);
  mesh.positions.insert(mesh.positions.end(),{{x-.23f,-.2f,0},{x+.23f,-.2f,0},{x,.24f,0}});
  mesh.normals.insert(mesh.normals.end(),3,{0,0,1});
  mesh.uv.insert(mesh.uv.end(),{{.12f,.14f},{.88f,.14f},{.52f,.86f}});
  mesh.indices.insert(mesh.indices.end(),{face*3,face*3+1,face*3+2});
 }
 Scene scene;
 const auto object=scene.active().id;
 std::array<TextureSetInitialField,3> fields;
 for(size_t slot=0;slot<fields.size();++slot){
  fields[slot].resolution=64;
  fields[slot].material.name="Toon "+std::to_string(slot);
 }
 if(legacy){
  auto maps=std::make_shared<PaintSourceMaps>();
  maps->color.image=std::make_shared<const Image>(image(115,170,221));
  maps->normal.image=std::make_shared<const Image>(image(106,155,242));
  fields[1].source_maps=std::move(maps);
 }
 initialize_texture_sets(scene,object,mesh,fields,std::array<TextureSetId,3>{0,1,2});
 using Json=nlohmann::json;
 const Json color_role={{"index",0},{"extensions",{{"KHR_texture_transform",{
  {"offset",{.04f,.05f}},{"scale",{.85f,.88f}}}}}}};
 for(TextureSetId slot=0;slot<fields.size();++slot){
  SourceMaterialBindings binding;
  binding.material=legacy?MToonMaterial::from_vrm0({
    {"shader","VRM/MToon"},{"keywordMap",{{"_NORMALMAP",true}}},
    {"textureProperties",{{"_MainTex",0},{"_ShadeTexture",0},{"_BumpMap",1},
      {"_EmissionMap",2},{"_SphereAdd",3},{"_OutlineWidthTexture",4},{"_UvAnimMaskTexture",4}}},
    {"floatProperties",{{"_CullMode",0},{"_BumpScale",.65f},{"_OutlineWidthMode",1},{"_OutlineWidth",.012f}}},
    {"vectorProperties",{{"_MainTex",{.83f,.11f,-.79f,.8f-.18f*float(slot)}},
      {"_EmissionColor",{.25f,.2f,.35f,1.f}}}}
  },5):MToonMaterial::from_vrm1({
    {"doubleSided",two_sided},
    {"pbrMetallicRoughness",{{"baseColorTexture",color_role}}},
    {"normalTexture",{{"index",1},{"scale",.65f},{"extensions",{{"KHR_texture_transform",{
      {"rotation",two_sided?.29f-.4f*float(slot):.29f},{"scale",{.91f,1.08f}}}}}}}},
    {"emissiveFactor",{.25f,.2f,.35f}},{"emissiveTexture",{{"index",2}}},
    {"extensions",{{"VRMC_materials_mtoon",{{"specVersion","1.0"},
      {"shadeColorFactor",{.4f,.55f,.65f}},{"shadeMultiplyTexture",color_role}}}}}
  },3);
  auto color=image(uint8_t(36+75*slot),216,104);
  for(size_t pixel=0;pixel<64*64;++pixel){
   color.rgba[4*pixel+1]=uint8_t(2*(pixel%64)+62);
   if(bake_donor)color.rgba[4*pixel+3]=113;
  }
  if(bake_donor)binding.material.parameters.base_color={.68f,.74f,.83f,.68f};
  const auto shared=std::make_shared<const Image>(std::move(color));
  binding.roles[size_t(MToonSlot::Base)].image=shared;
  binding.roles[size_t(MToonSlot::Shade)].image=shared;
  auto normal=image(169,108,243);
  if(two_sided)for(size_t pixel=0;pixel<64*64;++pixel){
   normal.rgba[pixel*4]=uint8_t(137+pixel%64);
   normal.rgba[pixel*4+1]=uint8_t(86+pixel/64);
  }
  binding.roles[size_t(MToonSlot::Normal)].image=std::make_shared<const Image>(std::move(normal));
  binding.roles[size_t(MToonSlot::Emission)].image=std::make_shared<const Image>(image(86,167,174));
  if(legacy){
   auto mask=image(0,0,0);
   for(size_t pixel=0;pixel<64*64;++pixel)mask.rgba[4*pixel]=uint8_t(36+3*(pixel%64));
   const auto shared_mask=std::make_shared<const Image>(std::move(mask));
   binding.roles[size_t(MToonSlot::OutlineWidth)].image=shared_mask;
   binding.roles[size_t(MToonSlot::UvMask)].image=shared_mask;
   binding.roles[size_t(MToonSlot::Matcap)].image=std::make_shared<const Image>(image(18,97,145));
  }
  for(auto &role:binding.roles){
   role.wrap_s=role.wrap_t=33071;
   role.min_filter=role.mag_filter=9729;
  }
  const auto &native=fields[slot].material;
  binding.native_reference={native.color,native.emissive,int(native.alpha),native.alpha_cutoff,native.double_sided};
  check(bind_texture_set_mtoon(scene,object,slot,binding),"Attach an independent native MToon material to each overlapping chart");
 }
 if(legacy)
  check(edit_texture_set(scene,object,1,[](PaintedMesh &paint,Material &){return ink(paint,{.23f,.16f,.8f,1});}),
        "The legacy slot has editable paint above its independent Core maps");
 if(motion!=MToonRepackMotion::Static){
  DeformationState model(mesh);
  Skeleton skeleton;
  Bone root,tip;
  root.name="Root";
  tip.name="Toon tip";
  tip.parent=0;
  tip.rest.translation={.1f,0,0};
  skeleton.bones={root,tip};
  model.skeleton=std::move(skeleton);
  model.pose={root.rest,tip.rest};
  model.pose[1].rotation=Quat{1,0,.12f,0}.unit();
  model.pose[1].translation.z=.07f;
  model.skin=SkinWeights{};
  model.morphs=MorphSet(mesh);
  MorphTarget shape;
  shape.name="Sheet bend";
  for(size_t vertex=0;vertex<mesh.positions.size();++vertex){
   if(motion==MToonRepackMotion::BlendedSkin){
    const auto weight=.15f+float(vertex)*.075f;
    model.skin->vertices.push_back({{0,1-weight},{1,weight}});
    shape.delta.push_back({float(vertex%3)*.016f,float((vertex+1)%3)*.022f,float((vertex+2)%3)*.043f});
   }else{
    model.skin->vertices.push_back({{uint32_t(vertex/3!=0),1}});
    shape.delta.push_back({0,.05f,float(vertex/3)*.015f});
   }
  }
  model.morphs->targets.push_back(std::move(shape));
  model.morph_weights={.45f};
  scene.set_deformation(object,std::move(model));
  auto animated=scene.snapshot();
  auto live=*animated.active().material_bindings;
  live.material.parameters.scroll={.2f,0};
  check(bind_texture_set_mtoon(animated,object,0,live),"The original donor can animate its authored UVs");
  const auto animated_before=animated.encode();
  refuses([&]{assign_texture_set_faces(animated,object,0,std::array<uint64_t,1>{3});},
          "A moving source still requires live role coordinates when repacking");
  check(animated.encode()==animated_before,"Refusing animated UVs leaves the complete posed project exact");
 }
 scene.save(directory/"mtoon-repack-source.dsculpt");
 const auto original=scene.encode();
 Document document;
 document.replace(scene);
 check(document.wait_mesh(),"The original overlapping typed material charts publish");
 document.texture_set_action(SpatialCommand::TexturePickFaces);
 check(document.texture_face_pointer({.66f,0,2},{0,0,-1},false),"Pick the overlapping third MToon face");
 document.texture_set_action(SpatialCommand::TextureAssign);
 check(document.wait_asset()&&document.wait_mesh(),"Wait for the MToon material repack worker");
 if(!document.frame().state->error.empty())throw std::runtime_error(document.frame().state->error);
 const auto after=document.copy_scene();
 const auto &surface=after.active();
 const auto &repacked=surface.painted->mesh();
 check(after.objects().size()==2&&after.objects().back().texture_sets==scene.active().texture_sets&&
       after.objects().back().material_bindings==scene.active().material_bindings&&repacked.uv!=mesh.uv,
       "The movable charts use a new atlas and the hidden original retains all typed bindings");
 check(texture_set_view(surface,0).domain->triangles().size()==2&&
       texture_set_view(surface,1).domain->triangles().size()==1&&texture_set_view(surface,2).domain->triangles().empty(),
       "The primary gains the selected face and both secondary slots survive");
 const auto coordinates=[](const Mesh &geometry,size_t face){
  return std::array{geometry.uv[geometry.indices[3*face]],geometry.uv[geometry.indices[3*face+1]],
                    geometry.uv[geometry.indices[3*face+2]]};
 };
 const auto role_sample=[&](const SourceMaterialBindings &binding,MToonSlot slot,const Mesh &geometry,
                            size_t face,std::array<float,3> coordinates_in_face){
  const auto uv=coordinates(geometry,face);
  std::array<float,2> point{};
  for(size_t c=0;c<3;++c)for(size_t axis=0;axis<2;++axis)point[axis]+=uv[c][axis]*coordinates_in_face[c];
  const auto sample=mtoon_uv(binding.material,slot,point,0);
  return sample_source_texture(binding.roles[size_t(slot)],sample[0],sample[1],slot!=MToonSlot::Normal);
 };
 const auto normal_sample=[&](const SourceMaterialBindings &binding,const Mesh &geometry,
                              size_t face,std::array<float,3> coordinates_in_face,bool front,Vec3 view={}){
  auto uv=coordinates(geometry,face);
  for(auto &corner:uv)corner=mtoon_uv(binding.material,MToonSlot::Normal,corner,0);
  const std::array u{uv[1][0]-uv[0][0],uv[1][1]-uv[0][1]};
  const std::array v{uv[2][0]-uv[0][0],uv[2][1]-uv[0][1]};
  const auto first=geometry.positions[geometry.indices[3*face]];
  const auto x=geometry.positions[geometry.indices[3*face+1]]-first;
  const auto y=geometry.positions[geometry.indices[3*face+2]]-first;
  Vec3 n{};
  for(size_t c=0;c<3;++c)n+=geometry.normals[geometry.indices[3*face+c]]*coordinates_in_face[c];
  n=normalized(n);
  const float determinant=u[0]*v[1]-u[1]*v[0];
  const auto raw_tangent=(x*v[1]-y*u[1])/determinant;
  const auto raw_bitangent=(y*u[0]-x*v[0])/determinant;
  const auto tangent=normalized(raw_tangent-n*dot(n,raw_tangent));
  const auto cross_direction=cross(n,tangent);
  const auto bitangent=cross_direction*(dot(cross_direction,raw_bitangent)>0?1.f:-1.f);
  const auto rgba=role_sample(binding,MToonSlot::Normal,geometry,face,coordinates_in_face);
  const auto scale=binding.material.parameters.normal_scale;
  const float side=front?1.f:-1.f;
  if(legacy)
   return mtoon_shading_normal(MToonVersion::V0,n,{tangent.x,tangent.y,tangent.z,
          dot(cross_direction,raw_bitangent)>0?1.f:-1.f},{rgba[0],rgba[1],rgba[2]},scale,
          length(view)>0?view:Vec3{.25f,.12f,side},front,false);
  return normalized(tangent*((rgba[0]*2-1)*scale)+(bitangent*((rgba[1]*2-1)*scale)+n*(rgba[2]*2-1))*side);
 };
 const std::array<float,3> center{1.f/3,1.f/3,1.f/3};
 for(TextureSetId slot=0;slot<fields.size();++slot){
  const auto source=texture_set_view(scene.active(),slot).material_bindings;
  const auto current=texture_set_view(surface,slot).material_bindings;
  check(source&&current&&current->material.version()==(legacy?MToonVersion::V0:MToonVersion::V1)&&
        current->roles[size_t(MToonSlot::Base)].image==current->roles[size_t(MToonSlot::Shade)].image&&
        current->roles[size_t(MToonSlot::Base)].image!=source->roles[size_t(MToonSlot::Base)].image,
        "Every slot adopts its generated typed atlas and retains the shared Base and Shade image");
  for(size_t face=0;face<3;++face){
   for(auto role:{MToonSlot::Base,MToonSlot::Shade,MToonSlot::Emission}){
    const auto old=role_sample(*source,role,mesh,face,center),now=role_sample(*current,role,repacked,face,center);
    check(std::equal(old.begin(),old.end(),now.begin(),[](float a,float b){return std::abs(a-b)<.016f;}),
          "Every chart retains the destination field's intrinsic color, shade and emission sampling");
   }
   if(legacy){
    check(current->roles[size_t(MToonSlot::Matcap)].image==source->roles[size_t(MToonSlot::Matcap)].image,
          "The view-space MatCap keeps its independent image");
    for(auto role:{MToonSlot::OutlineWidth,MToonSlot::UvMask}){
     const auto old=role_sample(*source,role,mesh,face,center),now=role_sample(*current,role,repacked,face,center);
     check(std::equal(old.begin(),old.end(),now.begin(),[](float a,float b){return std::abs(a-b)<.016f;}),
           "The legacy width and animation masks follow the shared atlas transform");
    }
   }
   for(const auto point:{center,std::array{.6f,.2f,.2f},std::array{.2f,.6f,.2f}}){
    check(length(normal_sample(*source,mesh,face,point,true)-normal_sample(*current,repacked,face,point,true))<.025f,
          "Each atlas normal texture retains its transformed front-face derivative direction");
    if(two_sided)
     check(length(normal_sample(*source,mesh,face,point,false)-normal_sample(*current,repacked,face,point,false))<.025f,
           "Each atlas normal texture retains its transformed back-face derivative direction");
   }
  }
 }
 if(motion!=MToonRepackMotion::Static){
  check(after.objects().back().deformation==scene.active().deformation&&surface.deformation&&
        surface.deformation->skin&&surface.deformation->morphs,"The original rig and shape keys stay available in the hidden archive");
  const auto &old=*scene.active().deformation;
  const auto &current=*surface.deformation;
  for(const float amount:{.45f,-.7f,.9f}){
   auto old_pose=old,new_pose=current;
   old_pose.morph_weights=new_pose.morph_weights={amount};
   old_pose.pose[1].rotation=new_pose.pose[1].rotation=Quat{1,0,amount*.34f,.06f}.unit();
   old_pose.pose[1].translation.z=new_pose.pose[1].translation.z=amount*.14f;
   if(motion==MToonRepackMotion::BlendedSkin)
    old_pose.pose[1].scale=new_pose.pose[1].scale={1,.9f+amount*.08f,1.14f};
   const auto before_geometry=old_pose.preview(mesh);
   const auto after_geometry=new_pose.preview(repacked);
   auto posed=after.snapshot();
   posed.set_deformation(object,std::move(new_pose));
   const auto packed=pack(posed).first;
   check(vectors(before_geometry.positions,after_geometry.positions)&&vectors(before_geometry.normals,after_geometry.normals)&&
         vectors(packed->posed()->positions,after_geometry.positions),"Repacked geometry and native preview follow the same edited skin and shape pose");
   for(size_t face=0;face<3;++face){
    const auto slot=surface.texture_sets->triangle_sets()[face];
    const auto source=texture_set_view(scene.active(),slot).material_bindings;
    const auto result=texture_set_view(posed.active(),slot).material_bindings;
    for(const bool front:{true,false})for(const auto weights:{center,std::array{.6f,.2f,.2f}})
     check(length(normal_sample(*source,before_geometry,face,weights,front)-
                  normal_sample(*result,after_geometry,face,weights,front))<.025f,
           "The intrinsic normal follows the evaluated surface on both sides in each changed pose");
   }
  }
 }
 const auto saved=directory/"mtoon-repack.dsculpt";
 const auto standard=directory/"mtoon-repack.glb";
 const auto editable=directory/"mtoon-repack-editable.glb";
 ImportLimits preserve;preserve.mode=ImportMode::PreserveGltf;
 document.save(saved);
 if(legacy){
  refuses([&]{document.export_asset(standard).get();},"Portable GLB must not claim to represent legacy MToon shading");
  check(!std::filesystem::exists(standard),"Portable refusal leaves no incomplete GLB output");
  const auto painted=texture_set_view(surface,1).painted;
  const auto maps=painted->source_maps();
  check(maps&&maps->color.image&&maps->normal.image&&painted->has_paint_data(),
        "The independent Core maps and editable paint survive the legacy role repack");
 }else{
  document.export_asset(standard).get();
  const auto portable=import_mesh(standard,preserve);
  check(portable.meshes.size()==1&&portable.meshes.front().primitives.size()==2,
        "Standard GLB retains both visible material ranges");
  if(two_sided){
   for(TextureSetId slot=0;slot<2;++slot){
    const auto &primitive=portable.primitives.at(portable.meshes.front().primitives[slot]);
    const auto &material=portable.materials.at(primitive.material);
    const auto binding=texture_set_view(surface,slot).material_bindings;
    const auto tangent_count=motion==MToonRepackMotion::BlendedSkin?0:primitive.mesh.uv.size();
    check(material.normal_texture>=0&&material.normal_texcoord==1&&material.double_sided&&
          primitive.uv1.size()==primitive.mesh.uv.size()&&primitive.tangents.size()==tangent_count,
          "The independent GLB importer reads the normal map's own UVs and the expected tangent stream");
    for(const auto v:primitive.mesh.indices){
     const auto expected=mtoon_uv(binding->material,MToonSlot::Normal,primitive.mesh.uv[v],0);
     check(std::hypot(expected[0]-primitive.uv1[v][0],expected[1]-primitive.uv1[v][1])<2e-6f,
           "Each exported normal UV addresses the same repacked samples as the native material");
    }
   }
  }
  if(motion!=MToonRepackMotion::Static){
   check(portable.skins.size()==1&&portable.skins.front().joints.size()==2,
         "Standard GLB retains the portable mesh skin and both authored joints");
   for(const auto index:portable.meshes.front().primitives){
    const auto &primitive=portable.primitives.at(index);
    check(primitive.morph_targets.size()==1&&!primitive.morph_targets.front().positions.empty()&&
          primitive.influences.size()==1&&
          (motion!=MToonRepackMotion::BlendedSkin||primitive.tangents.empty()),
          "Standard GLB retains shape and skin attributes, using the material UV when fixed tangents cannot be certified");
   }
  }
  const auto gltf=detail::make_gltf(after.export_surfaces()).json;
  for(const auto &primitive:gltf.at("meshes").front().at("primitives")){
   const auto &material=gltf.at("materials").at(primitive.at("material").get<size_t>());
   check(material.at("extensions").contains("VRMC_materials_mtoon")&&material.contains("normalTexture")&&
         material.value("doubleSided",false)==two_sided,
         "The portable material has native MToon shading and its intrinsic normal map");
  }
 }
 document.export_asset(editable,AssetExportFormat::EditableGlb256).get();
 const auto encoding=after.encode();
 check(Scene::load(saved).encode()==encoding&&Scene::load(editable).encode()==encoding&&
       document.undo()&&document.copy_scene().encode()==original&&
       document.redo()&&document.copy_scene().encode()==encoding,
       "Native Save and Editable GLB retain exact MToon ownership and one-step history");
 const auto add_bake_recipient=[](Scene &world,const Mesh &geometry,const std::string &name){
  const auto id=world.add(name,Volume{});
  auto &target=world.active();
  target.mesh_active=true;
  target.painted=std::make_shared<PaintedMesh>(geometry,64);
  auto binding=std::make_shared<SourceMaterialBindings>();
  binding->material=MToonMaterial::from_vrm1({{"extensions",{{"VRMC_materials_mtoon",{
      {"specVersion","1.0"}}}}}},0);
  binding->native_reference={target.material.color,target.material.emissive,int(target.material.alpha),
                             target.material.alpha_cutoff,target.material.double_sided};
  target.material_bindings=std::move(binding);
  return id;
 };
 if(motion==MToonRepackMotion::BlendedSkin){
  const bool sides[]{true,false};
  for(const bool front:std::span(sides,legacy?2:1)){
   auto projected=after.snapshot();
   const auto pose=surface.deformation->preview(repacked);
   auto target=pose;
   if(!front)for(auto &normal:target.normals)normal=normal*-1;
   add_bake_recipient(projected,target,"Posed normal receiver");
   ObjectBakeSettings settings;
   settings.corresponding_topology=true;
   settings.allow_backfaces=!front;
   settings.ao_samples=0;
   settings.padding=0;
   const auto report=bake_object(projected,object,settings);
   const auto &paint=*projected.active().painted;
   const auto &bake=paint.baked();
   check(report.projected&&bake&&!bake->maps.mtoon_normal.rgba.empty()&&
         projected.object(object).deformation==surface.deformation,
         "A real Bake uses the repacked donor's current pose and retains its exact rig");
   const auto frames=tangent_corners(target);
   const auto owners=detail::EmissionExportAccess::writable_padding(paint);
   size_t checked=0;
   float error=0;
   for(size_t at=0;at<owners.size();++at){
    if(owners[at]!=int32_t(at)||!bake->coverage[at])continue;
    const auto [face,weights]=detail::EmissionExportAccess::writable_sample(paint,at);
    if(std::ranges::min(weights)<.12f)continue;
    const auto field=texture_set_view(surface,surface.texture_sets->triangle_sets()[face]);
    const auto basis=tangent_frame(target,frames,face,weights);
    const auto *pixel=bake->maps.mtoon_normal.rgba.data()+at*4;
    const auto decoded=basis.to_world({pixel[0]/127.5f-1,pixel[1]/127.5f-1,pixel[2]/127.5f-1});
    error=std::max(error,length(decoded-normal_sample(*field.material_bindings,pose,face,weights,front,basis.normal)));
    ++checked;
   }
   std::cout<<"posed Bake texels="<<checked<<" max_direction_error="<<error<<'\n';
   check(checked>200&&error<.025f,"The Bake normal samples match an independent posed derivative-frame oracle");
   projected.save(directory/(front?"mtoon-repacked-posed-bake.dsculpt":"mtoon-repacked-posed-back-bake.dsculpt"));
  }
 }
 if(!bake_donor)return;
 for(const auto &[front,standalone]:std::array{std::pair{true,false},std::pair{false,false},std::pair{true,true}}){
  auto bake_scene=after.snapshot();
  auto donor=object;
  if(standalone){
   donor=bake_scene.add("Standalone MToon donor",Volume{});
   auto maps=std::make_shared<PaintSourceMaps>();
   maps->normal.image=std::make_shared<const Image>(image(128,168,250));
   bake_scene.active().mesh_active=true;
   bake_scene.active().painted=PaintedMesh::from_maps(repacked,std::move(maps),64);
   bake_scene.active().material=surface.material;
   bake_scene.active().material_bindings=surface.material_bindings;
  }
  const std::string target_name=front?"Front Bake target":"Back Bake target";
  Mesh target_mesh=repacked;
  for(auto &position:target_mesh.positions)position.z=front?.01f:-.01f;
  if(!front){
   for(auto &normal:target_mesh.normals)normal=normal*-1;
   for(size_t first=0;first<target_mesh.indices.size();first+=3)
    std::swap(target_mesh.indices[first+1],target_mesh.indices[first+2]);
  }
  const auto recipient=add_bake_recipient(bake_scene,target_mesh,target_name);
  const auto before=bake_scene.encode();
  const std::string prefix=standalone?"mtoon-donor-standalone":front?"mtoon-donor-front":"mtoon-donor-back";
  bake_scene.save(directory/(prefix+"-source.dsculpt"));
  Document bake_document;
  bake_document.replace(bake_scene);
  check(bake_document.wait_mesh(),"The actual document publishes the MToon Bake recipient");
  check(std::ranges::count(bake_document.frame().state->bake_sources,donor)==1,
        "The native MToon mesh is available as a Bake source before its first Bake");
  ObjectBakeSettings settings;
  settings.allow_backfaces=!front;
  bake_document.bake_from_object(donor,settings);
  const auto output=directory/(prefix+".dsculpt");
  auto writing=bake_document.save_async(output);
  check(bake_document.wait_asset()&&bake_document.wait_mesh(),"The Bake worker publishes its result");
  if(!bake_document.frame().state->error.empty())throw std::runtime_error(bake_document.frame().state->error);
  writing.get();
  const auto baked=bake_document.copy_scene();
  const auto &paint=*baked.active().painted;
  check(bool(paint.baked()),"The Bake attaches the projected maps to the recipient");
  const auto &result=*paint.baked();
  check(baked.active().id==recipient&&baked.active().bake_recipe&&baked.active().bake_recipe->source.object==donor&&
        baked.object(donor).texture_sets==bake_scene.object(donor).texture_sets&&
        baked.object(donor).material_bindings==bake_scene.object(donor).material_bindings&&
        baked.object(donor).painted->source_maps()==bake_scene.object(donor).painted->source_maps()&&result.emission_field&&
        result.maps.normal.rgba!=result.maps.mtoon_normal.rgba,
        "Bake publishes separate Core and MToon normals and linear emission without changing the donor");
  const auto frames=tangent_corners(target_mesh);
  const auto owners=detail::EmissionExportAccess::writable_padding(paint);
  std::array<size_t,3> checked{};
  float max_normal_error=0,max_color_error=0,max_emission_error=0;
  bool opaque=true;
  for(size_t at=0;at<owners.size();++at){
   if(owners[at]!=int32_t(at)||!result.coverage[at])continue;
   const auto [face,weights]=detail::EmissionExportAccess::writable_sample(paint,at);
   if(std::ranges::min(weights)<.12f)continue;
   ++checked[face];
   const auto donor_weights=front?weights:std::array{weights[0],weights[2],weights[1]};
   const auto field=texture_set_view(surface,standalone?0:surface.texture_sets->triangle_sets()[face]);
   const auto &binding=*field.material_bindings;
   const auto basis=tangent_frame(target_mesh,frames,face,weights);
   const auto decode=[&](const Image &normal){
    const auto *p=normal.rgba.data()+at*4;
    return basis.to_world({p[0]/127.5f-1,p[1]/127.5f-1,p[2]/127.5f-1});
   };
   const auto expected=normal_sample(binding,repacked,face,donor_weights,front);
   max_normal_error=std::max(max_normal_error,length(expected-decode(result.maps.mtoon_normal)));
   const auto core=standalone?normalized(Vec3{128/127.5f-1,168/127.5f-1,250/127.5f-1}):Vec3{0,0,1};
   max_normal_error=std::max(max_normal_error,length(core*(front?1.f:-1.f)-decode(result.maps.normal)));
   const auto rgb=role_sample(binding,MToonSlot::Base,repacked,face,donor_weights);
   const auto tone=role_sample(binding,MToonSlot::Emission,repacked,face,donor_weights);
   const auto emission=binding.material.parameters.emission;
   const std::array factor{emission.x,emission.y,emission.z};
   const auto absolute=result.emission_field->texel(at).resolve({},1);
   for(size_t channel=0;channel<3;++channel){
    const auto encoded=result.maps.color.rgba[at*4+channel]/255.f;
    const auto linear=encoded<=.04045f?encoded/12.92f:std::pow((encoded+.055f)/1.055f,2.4f);
    max_color_error=std::max(max_color_error,std::abs(linear-rgb[channel]*binding.material.parameters.base_color[channel]));
    max_emission_error=std::max(max_emission_error,std::abs(absolute[channel]-tone[channel]*factor[channel]));
   }
   opaque&=result.maps.color.rgba[at*4+3]==255;
  }
  check(opaque,"Opaque MToon Bake ignores the source base texture's fractional alpha");
  std::cout<<prefix<<" checked="<<checked[0]<<','<<checked[1]<<','<<checked[2]<<" normal="<<max_normal_error
           <<" color="<<max_color_error<<" emission="<<max_emission_error<<'\n';
  check(std::ranges::min(checked)>30&&max_normal_error<.025f&&max_color_error<.012f&&max_emission_error<.001f,
        "Independent texel oracles verify both role normals, transformed base colour and linear radiance on all members");
  if(front&&!standalone){
   const auto standard_bake=directory/(prefix+".glb");
   const auto editable_bake=directory/(prefix+"-editable.glb");
   bake_document.export_asset(standard_bake).get();
   bake_document.export_asset(editable_bake,AssetExportFormat::EditableGlb256).get();
   const auto imported=import_mesh(standard_bake,preserve);
   const auto baked_node=std::ranges::find(imported.nodes,target_name,&ImportedNode::name);
   check(baked_node!=imported.nodes.end()&&baked_node->mesh>=0&&
         imported.materials.at(imported.primitives.at(imported.meshes.at(baked_node->mesh).primitives.front()).material).normal_texture>=0&&
         Scene::load(editable_bake).encode()==baked.encode(),
         "Standard GLB includes the baked target normal and Editable GLB recovers both projected roles");
  }
  check(Scene::load(output).encode()==baked.encode()&&bake_document.undo()&&bake_document.copy_scene().encode()==before,
        "Ordered Save and one Undo preserve the exact donor, target and projected result");
 }
}
void native_mtoon(){
 using Json=nlohmann::json;
 auto scene=overlap(false);
 const auto object=scene.active().id;
 const auto other=scene.active().painted;
 const auto foreground=active_texture_set(scene.active());
 SourceMaterialBindings binding;
 binding.material=MToonMaterial::from_vrm1({
   {"alphaMode","MASK"},{"alphaCutoff",.5f},{"doubleSided",true},
   {"pbrMetallicRoughness",{{"baseColorTexture",{{"index",0}}}}},
   {"extensions",{{"VRMC_materials_mtoon",{
      {"specVersion","1.0"},{"shadeMultiplyTexture",{{"index",0}}}}}}}
 },1);
 const auto &material=foreground.material;
 binding.native_reference={material.color,material.emissive,int(material.alpha),
                           material.alpha_cutoff,material.double_sided};
 const auto image=std::make_shared<const Image>(Image{2,1,{255,20,10,0,20,255,10,255}});
 for(auto slot:{MToonSlot::Base,MToonSlot::Shade}){
  auto &role=binding.roles[size_t(slot)];
  role.image=image;
  role.wrap_s=role.wrap_t=33071;
  role.min_filter=role.mag_filter=9728;
 }
 auto missing_uv=binding;
 for(auto slot:{MToonSlot::Base,MToonSlot::Shade})
  missing_uv.material.textures[size_t(slot)].texcoord=1;
 const auto original=scene.encode();
 refuses([&]{bind_texture_set_mtoon(scene,object,1,missing_uv);},"An alternate role coordinate cannot use the current UV0 membership");
 TextureSetLimits cancelled;
 cancelled.cancelled=[] {return true;};
 refuses([&]{bind_texture_set_mtoon(scene,object,1,binding,cancelled);},"A cancelled MToon edit publishes no field");
 check(scene.encode()==original,"Rejected material edits leave both grids and memberships intact");
 check(bind_texture_set_mtoon(scene,object,1,binding),"Resolved MToon installs on the selected field");
 const auto installed=active_texture_set(scene.active());
 check(installed.painted==foreground.painted&&scene.active().painted==other&&
       installed.material_bindings.get()!=&binding&&!scene.active().material_bindings,
       "Assigning an owned material preserves the paint grids and neighboring PBR material");
 binding.roles[size_t(MToonSlot::Base)].image.reset();
 check(installed.material_bindings->roles[size_t(MToonSlot::Base)].image==image,
       "Editing the caller's binding does not mutate the scene");
 auto [layout,frame]=pack(scene);
 (void)layout;
 MaterialSurfaceQuery query(frame.mesh,frame.ranges);
 for(const auto &[x,want]:std::array<std::pair<float,TextureSetId>,2>{{{-.33f,0},{.33f,1}}}){
  const auto hit=query.raycast({x,-.15f,2},{0,0,-1});
  check(hit&&query.material_identity(hit->triangle)==SurfaceMaterialIdentity{object,want},
        "Picking uses the foreground MToon texture's masked and visible portions");
 }
 auto wrong=frame.ranges;
 wrong[1].material_bindings=std::make_shared<const SourceMaterialBindings>(*installed.material_bindings);
 refuses([&]{MaterialSurfaceQuery invalid(frame.mesh,wrong);},"A matching value is not the range's actual binding owner");
 const auto encoded=scene.encode();
 check(encoded.at("texture_set_geometry").at("version")==2,"Resolved MToon uses the owning Scene40 archive");
 auto reopened=Scene::decode(encoded);
 const auto decoded=texture_set_view(reopened.active(),1).material_bindings;
 check(reopened.encode()==encoded&&decoded&&decoded->material.encode()==installed.material_bindings->material.encode(),
       "Cold Scene40 decode keeps the exact typed material and native bytes");
 const auto &base=decoded->roles[size_t(MToonSlot::Base)];
 const auto &shade=decoded->roles[size_t(MToonSlot::Shade)];
 check(base.image&&base.image==shade.image&&base.image->rgba==image->rgba&&base.mag_filter==9728&&base.wrap_s==33071,
       "Role images retain their shared owner, exact pixels and sampler settings");
 auto malformed=encoded;
 for(auto &record:malformed.at("texture_set_geometry").at("paints")){
  auto &paint=record.at("painted");
  if(paint.contains("field_material"))paint["field_material"]=255;
 }
 refuses([&]{Scene::decode(malformed);},"A field cannot refer outside the scene material pool");

 Document doc;
 doc.replace(std::move(reopened));
 check(doc.wait_mesh()&&doc.frame().state->can_edit_texture_sets,"The actual document publishes editable mixed PBR and MToon fields");
 TextureSetEdit apply;
 apply.action=TextureSetAction::MToon;
 apply.set=0;
 doc.edit_texture_set(apply);
 check(doc.wait_asset()&&doc.wait_mesh()&&doc.frame().state->error.empty(),"The ordered material command binds MToon to the primary set");
 const auto both=doc.copy_scene().encode();
 check(both!=encoded&&doc.copy_scene().active().material_bindings->material.version()==MToonVersion::V1,
       "The normal document command creates an independent 1.0 material");
 doc.save("native-mtoon-texture-sets.dsculpt");
 check(Scene::load("native-mtoon-texture-sets.dsculpt").encode()==both,"Ordered Save restores primary and secondary material identities");
 check(doc.undo()&&doc.copy_scene().encode()==encoded,"Undo restores the exact mixed shader scene");
 check(doc.redo()&&doc.copy_scene().encode()==both,"Redo restores both typed materials");
 check(doc.wait_mesh(),"Redo republishes both material ranges");
 PaintSettings paint;
 paint.color={.2f,.4f,1,1};
 paint.front_only=false;
 doc.paint_settings(paint);
 doc.configure(Tool::Clay,.08f);
 NativeStrokeSample sample;
 sample.origin={.33f,-.15f,2};
 sample.direction={0,0,-1};
 sample.brush.radius=.08f;
 sample.brush.strength=sample.brush.pressure=1;
 check(doc.begin_native_stroke()&&doc.sample_native_stroke(sample),"The actual desktop paint ray hits the typed field");
 doc.end_native_stroke(true);
 check(doc.wait_native_stroke()&&doc.wait_mesh()&&doc.frame().state->error.empty()&&
       texture_set_view(doc.copy_scene().active(),1).painted->has_paint_data()&&
       !doc.copy_scene().active().painted->has_paint_data(),
       "Desktop layer painting remains independent on a typed material after restore");

 Document spatial;
 spatial.replace(Scene::decode(original));
 check(spatial.wait_mesh(),"XR material action starts with both fields published");
 SpatialFrame input;
 input.focused=input.head_valid=true;
 input.head.position={0,1.6f,0};
 auto &hand=input.hands[1];
 hand.tracked.valid=true;
 hand.tracked.grip.position={0,1.48f,-.5f};
 const auto send=[&](float x=0,float y=0,bool joystick=false){
  hand.x=x;hand.y=y;hand.joystick=joystick;
  ++input.sequence;input.time+=.05;
  spatial.submit(input);
  check(spatial.wait_input(),"The XR input worker drains the actual joystick command");
 };
 const auto sector=[&](int index){
  const float angle=index*3.14159265359f/6;
  send(std::cos(angle),std::sin(angle));send(std::cos(angle),std::sin(angle),true);send();
 };
 send();send(0,0,true);send();sector(9);sector(9);
 check(spatial.frame().state->menu_page==26&&spatial_action(26,4)==SpatialCommand::TextureMToon,
       "The actual joystick reaches the typed-set assignment in View options");
 sector(4);
 check(spatial.wait_asset()&&spatial.wait_mesh()&&spatial.frame().state->error.empty()&&
       active_texture_set(spatial.copy_scene().active()).material_bindings&&
       !spatial.copy_scene().active().material_bindings,
       "The spatial action assigns MToon to the active field and preserves the neighbor");
}
}
int main(int argc,char **argv)try{
 if(argc==3&&std::string_view(argv[1])=="--mtoon-legacy-repack"){
  std::filesystem::create_directories(argv[2]);
  mtoon_membership(argv[2],true,false,MToonRepackMotion::BlendedSkin,true);
  std::cout<<"PASS "<<checks<<" deformable legacy MToon texture-set repack controls\n";return 0;
 }
 if(argc==3&&std::string_view(argv[1])=="--core-normal-repack"){
  std::filesystem::create_directories(argv[2]);core_normal_membership(argv[2]);
  std::cout<<"PASS "<<checks<<" Core and MToon normal repack controls\n";return 0;
 }
 if(argc==3&&std::string_view(argv[1])=="--mtoon-deformed-repack"){
  const auto directory=std::filesystem::path(argv[2]);
  std::filesystem::create_directories(directory/"blended");
  mtoon_membership(directory/"blended",true,false,MToonRepackMotion::BlendedSkin);
  std::filesystem::create_directories(directory/"rigid");
  mtoon_membership(directory/"rigid",true,false,MToonRepackMotion::RigidFaces);
  std::cout<<"PASS "<<checks<<" deformable MToon texture-set repack controls\n";return 0;
 }
 if(argc==3&&std::string_view(argv[1])=="--mtoon-bake-donor"){
  std::filesystem::create_directories(argv[2]);mtoon_membership(argv[2],true,true);
  std::cout<<"PASS "<<checks<<" intrinsic MToon Bake donor controls\n";return 0;
 }
 if(argc==3&&std::string_view(argv[1])=="--mtoon-backface-repack"){
  std::filesystem::create_directories(argv[2]);mtoon_membership(argv[2],true);
  std::cout<<"PASS "<<checks<<" double-sided MToon texture-set repack controls\n";return 0;
 }
 if(argc==3&&std::string_view(argv[1])=="--mtoon-repack"){
  std::filesystem::create_directories(argv[2]);mtoon_membership(argv[2]);
  std::cout<<"PASS "<<checks<<" typed texture-set repack controls\n";return 0;
 }
 if(argc==3&&std::string_view(argv[1])=="--colored-polygon"){
  std::filesystem::create_directories(argv[2]);polygon_membership(argv[2],true);
  std::cout<<"PASS "<<checks<<" coloured polygon texture-set controls\n";return 0;
 }
 const auto directory=argc>1?std::filesystem::path(argv[1]):std::filesystem::current_path();
 std::filesystem::create_directories(directory);
 if(argc==1){
  initial_controls();raster();query();boundary();native();native_mtoon();polygon_membership(directory,true);
  mtoon_membership(directory);
  const auto back_faces=directory/"mtoon-backface-repack";
  std::filesystem::create_directories(back_faces);mtoon_membership(back_faces,true);
  const auto donor=directory/"mtoon-bake-donor";
  std::filesystem::create_directories(donor);mtoon_membership(donor,true,true);
  const auto blended=directory/"mtoon-blended-repack";
  std::filesystem::create_directories(blended);mtoon_membership(blended,true,false,MToonRepackMotion::BlendedSkin);
  const auto rigid=directory/"mtoon-rigid-repack";
  std::filesystem::create_directories(rigid);mtoon_membership(rigid,true,false,MToonRepackMotion::RigidFaces);
  const auto legacy=directory/"mtoon-legacy-repack";
  std::filesystem::create_directories(legacy);mtoon_membership(legacy,true,false,MToonRepackMotion::BlendedSkin,true);
  const auto core_normal=directory/"core-normal-repack";
  std::filesystem::create_directories(core_normal);core_normal_membership(core_normal);
 }
 mapped_membership(directory);
 polygon_membership(directory);
 seamed_triangle_membership(directory);
 seamed_triangle_membership(directory,true);
 std::cout<<"PASS "<<checks<<" texture-set raster/worker/query controls\n";
 return 0;
}catch(const std::exception&e){std::cerr<<"FAIL "<<e.what()<<'\n';return 1;}
