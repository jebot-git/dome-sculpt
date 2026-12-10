// SPDX-License-Identifier: GPL-3.0-or-later
#include "dome/document.hpp"
#include "dome/source-maps.hpp"
#include "dome/source-placement.hpp"
#include "dome/import.hpp"
#include "dome/emission-native.hpp"
#include "sculpt-chunk-masks.hpp"
#include <nlohmann/json.hpp>
#include <iostream>
#include <fstream>
#include <unistd.h>
using namespace dome;
namespace {
unsigned checks=0;
void check(bool value,const char *message){++checks;if(!value)throw std::runtime_error(message);std::cout<<"PASS "<<message<<'\n';}
template<class F>bool rejects(F f){try{f();return false;}catch(const std::exception &){return true;}}
Mesh cube(){
  Mesh m;m.positions={{-.2f,-.2f,-.2f},{.2f,-.2f,-.2f},{.2f,.2f,-.2f},{-.2f,.2f,-.2f},
                      {-.2f,-.2f,.2f},{.2f,-.2f,.2f},{.2f,.2f,.2f},{-.2f,.2f,.2f}};
  for(auto p:m.positions)m.normals.push_back(normalized(p));
  m.indices={0,2,1,0,3,2,4,5,6,4,6,7,0,1,5,0,5,4,1,2,6,1,6,5,2,3,7,2,7,6,3,0,4,3,4,7};
  unwrap(m,128);return m;
}
Scene fixture(){
  Scene scene;scene.active().name="Painted source";
  auto maps=std::make_shared<PaintSourceMaps>();auto image=std::make_shared<Image>();
  image->width=image->height=8;image->rgba.resize(8*8*4);
  for(int y=0;y<8;++y)for(int x=0;x<8;++x){auto at=(y*8+x)*4;image->rgba[at]=uint8_t(24+x*26);image->rgba[at+1]=uint8_t(20+y*28);image->rgba[at+2]=70;image->rgba[at+3]=255;}
  maps->color.image=image;maps->color.wrap_s=maps->color.wrap_t=33071;
  scene.active().painted=PaintedMesh::from_maps(cube(),maps,128);scene.active().mesh_active=true;
  scene.active().material.color={1,1,1,1};scene.active().material.roughness=.4f;
  scene.active().material.metallic=.25f;scene.active().material.emissive={.02f,.04f,.08f};return scene;
}
BakeSource high(const Scene &scene){BakeSource source;auto o=scene.active();source.mesh=o.painted->mesh();
  source.materials[0].material=o.material;source.materials[0].maps=o.painted->preview(o.material);return source;}
Mesh combined(const Scene &scene,bool preview=false){Mesh mesh;for(auto &s:preview?scene.preview_surfaces():scene.surfaces()){
  auto transform=s.world_transform();auto offset=uint32_t(mesh.positions.size());
  for(auto p:s.mesh.positions){auto v=ob::transform(transform,{p.x,p.y,p.z});mesh.positions.push_back({v.x,v.y,v.z});}
  for(auto n:s.mesh.normals){auto v=ob::rotate(transform.orientation,{n.x,n.y,n.z});mesh.normals.push_back({v.x,v.y,v.z});}
  for(auto v:s.mesh.indices)mesh.indices.push_back(offset+v);
}return mesh;}
struct Controller {
  Document &doc;SpatialFrame frame;int side=1;
  explicit Controller(Document &d,int index=1):doc(d),side(index){frame.focused=frame.head_valid=true;frame.head.position={0,1.6f,0};frame.hands[side].tracked.valid=true;send();}
  void send(float x=0,float y=0,bool click=false){++frame.sequence;frame.time+=.02;
    frame.hands[side].x=x;frame.hands[side].y=y;frame.hands[side].joystick=click;
    doc.submit(frame);if(!doc.wait_input())throw std::runtime_error("Controller input timed out");}
  void sector(int index){float a=index*6.283185307f/12;send(std::cos(a),std::sin(a));send(std::cos(a),std::sin(a),true);send();}
};
}
int main(int argc,char **argv)try{
  if(argc==3&&std::string(argv[1])=="--ui-fixture"){fixture().save(argv[2]);return 0;}
  if(argc==3&&std::string(argv[1])=="--inspect"){
    auto scene=Scene::load(argv[2]);auto mesh=combined(scene);auto minimum=mesh.positions.front().x,maximum=minimum;
    for(auto point:mesh.positions){minimum=std::min(minimum,point.x);maximum=std::max(maximum,point.x);}
    std::cout<<nlohmann::json{{"scene",scene.encode()},{"x_min",minimum},{"x_max",maximum},
      {"closed",inspect_mesh(mesh).closed_manifold()}}.dump()<<'\n';return 0;
  }
  check(spatial_parameter(14,0)==VrParameter::SkinSource&&spatial_parameter(16,9)==VrParameter::RetopoDistance&&
        spatial_parameter(17,1)==VrParameter::CutOffset&&spatial_action(15,0)==SpatialCommand::SculptMaskResume&&!spatial_action(18,0),
        "Skin, sculpt masks, retopology and plane-cut pages retain independent native command routing");
  // Two nearby surfaces distinguish exact provenance from a nearest ray.
  Mesh low;low.positions={{0,0,0},{1,0,0},{0,1,0}};low.normals.assign(3,{0,0,1});low.uv={{0,0},{1,0},{0,1}};low.indices={0,1,2};
  BakeSource layers;layers.mesh=low;for(auto p:low.positions){p.z+=.001f;layers.mesh.positions.push_back(p);}
  layers.mesh.normals.insert(layers.mesh.normals.end(),3,{0,0,1});layers.mesh.uv.insert(layers.mesh.uv.end(),low.uv.begin(),low.uv.end());
  layers.mesh.indices.insert(layers.mesh.indices.end(),{3,4,5});layers.materials.resize(2);
  layers.materials[0].material.color={1,0,0,1};layers.materials[1].material.color={0,0,1,1};layers.triangle_materials={0,1};
  BakeOptions options;options.resolution=16;options.padding=options.ao_samples=0;
  auto rays=bake_mesh(low,layers,options);options.source_triangles={0};options.source_corner_barycentrics={{1,0,0},{0,1,0},{0,0,1}};
  auto exact=bake_mesh(low,layers,options);bool colors=true;
  for(size_t n=0;n<exact.coverage.size();++n)if(exact.coverage[n]==1)
    colors&=exact.maps.color.rgba[n*4]==255&&exact.maps.color.rgba[n*4+2]==0&&rays.maps.color.rgba[n*4+2]==255;
  check(colors&&exact.rays==0&&exact.projected==rays.projected,"Exact source provenance preserves the intended red surface instead of a nearby blue projection hit");
  auto invalid=options;invalid.source_corner_barycentrics[0]={.5f,.5f,.5f};
  check(rejects([&]{bake_mesh(low,layers,invalid);}),"Mapped baking rejects unnormalized source barycentrics");
  invalid=options;invalid.source_triangles[0]=1;
  check(rejects([&]{bake_mesh(low,layers,invalid);}),"Mapped baking rejects a geometrically mismatched source triangle");
  auto source=fixture();auto before=source.encode();auto baking=high(source);CutSettings settings;settings.offset_mm=30;
  auto preview=preview_cut(baking.mesh,settings);
  check(preview.changed&&preview.result->cap_triangles==6&&inspect_mesh(preview.result->mesh).closed_manifold(),"Manual plane preview produces the expected closed cut with six cap triangles");
  check(std::abs(preview.plane.offset-.03f)<1e-7f&&preview.cap_mesh.indices.size()==18,"Plane offset uses document millimetres and separates actual cap geometry");
  auto output=source.snapshot();auto report=publish_cut(output,preview,baking,128);
  check(report.changed&&report.shell&&report.cap&&report.projected&&output.objects().size()==3&&output.groups().size()==1,
        "Cut publication creates editable grouped shell/cap objects with mapped surface paint");
  check(!output.object(1).visible&&output.object(1).painted->encode()==source.object(1).painted->encode()&&source.encode()==before,
        "Original paint, geometry and source image bindings remain retained exactly");
  check(inspect_mesh(combined(output)).closed_manifold(),"Separately editable shell and cap export as a geometrically closed combined surface");
  check(output.object(report.cap).material.color==settings.cap_material.color&&output.object(report.shell).painted->baked(),
        "Cap material is independent while the shell retains a persistent PBR bake");
  auto maps=output.object(report.shell).painted->preview(output.object(report.shell).material);
  bool varied=false;std::array<uint8_t,3> first{};bool have=false;
  for(size_t n=0;n<output.object(report.shell).painted->baked()->coverage.size();++n)
    if(output.object(report.shell).painted->baked()->coverage[n]){auto at=n*4;std::array<uint8_t,3> color{maps->color.rgba[at],maps->color.rgba[at+1],maps->color.rgba[at+2]};if(have&&color!=first)varied=true;first=color;have=true;}
  check(varied,"The clipped shell carries varied source texels rather than an intrinsic flat material");
  bool channels=true;
  for(size_t n=0;n<output.object(report.shell).painted->baked()->coverage.size();++n)
    if(output.object(report.shell).painted->baked()->coverage[n])channels&=std::abs(int(maps->metal_rough.rgba[n*4+1])-102)<=1&&
      std::abs(int(maps->metal_rough.rgba[n*4+2])-64)<=1&&maps->emission.rgba[n*4+2]>60;
  check(channels&&maps->normal.width==128,"Mapped transfer retains independent roughness, metallic, emission and canonical normal channels");
  auto named=source.snapshot();named.active().name=std::string(239,'a')+"€"+std::string(10,'b');
  auto full_name=named.active().name;publish_cut(named,preview,baking,64);
  check(named.groups()[0].name==full_name+" cut"&&!named.encode().dump().empty(),
        "Cut group naming preserves complete UTF-8 characters at the native name limit");
  auto layered=source.snapshot();auto paint=layered.active().painted;paint->add_layer("Red detail");
  PaintSettings red;red.color={1,0,0,1};Brush dab;dab.from=dab.to={.1f,0,.2f};dab.radius=.16f;dab.normal={0,0,1};
  paint->begin_stroke();paint->stamp(dab,red);paint->end_stroke();auto layered_before=layered.encode();
  auto layered_high=high(layered);auto layered_preview=preview_cut(layered_high.mesh,settings);
  auto layered_result=publish_cut(layered,layered_preview,layered_high,128);
  auto layered_maps=layered.object(layered_result.shell).painted->preview(layered.object(layered_result.shell).material);
  size_t painted_red=0;for(size_t n=0;n<layered_maps->color.rgba.size();n+=4)
    painted_red+=layered_maps->color.rgba[n]>240&&layered_maps->color.rgba[n+1]<20&&layered_maps->color.rgba[n+2]<20;
  check(layered.encode()["objects"][0]["painted"]==layered_before["objects"][0]["painted"],
        "Original editable paint tiles remain exact after cut publication");
  check(painted_red>4,"Actual editable red paint transfers onto the cut shell");
  auto aborted=source.snapshot();bool cancel=false;
  check(rejects([&]{publish_cut(aborted,preview,baking,128,[&]{return cancel;},[&](float p){if(p>.3f)cancel=true;});})&&aborted.encode()==before,
        "Cancellation during mapped paint transfer preserves the complete detached scene");
  Document doc;doc.replace(source.snapshot());doc.begin_cut();
  check(doc.wait_cut()&&doc.wait_mesh()&&doc.frame().state->error.empty(),"Document cut source and cap preview complete on the dedicated worker");
  auto baseline=doc.frame().surface;
  check(baseline->clipped_object==1&&baseline->cut_session&&baseline->ranges.size()==2&&doc.copy_scene().encode()==before,
        "Live preview retains material bindings and appends only an ephemeral cap without editing the scene");
  check(!doc.begin_desktop()&&rejects([&]{doc.select_object(1);}),"Unconfirmed cut isolates sculpt strokes and source-changing operations");
  for(int n=0;n<20;++n){auto s=doc.frame().state->cut->settings;s.offset_mm=10+n;doc.edit_cut(s);}
  check(doc.wait_cut()&&doc.wait_mesh()&&std::abs(doc.frame().surface->clip_plane.offset-.029f)<1e-7f&&baseline->clip_plane.offset!=doc.frame().surface->clip_plane.offset,
        "Coalesced slider requests reach the latest plane while retaining earlier immutable previews");
  auto s=doc.frame().state->cut->settings;s.flipped=true;doc.edit_cut(s);check(doc.wait_cut()&&doc.wait_mesh()&&doc.frame().surface->clip_plane.normal.x<-.99f,
        "Flip side reverses the retained half-space and preview plane normal");
  check(doc.undo()&&doc.wait_cut()&&!doc.frame().state->cut->settings.flipped,"Universal Undo restores the local cutting-plane draft");
  check(doc.redo()&&doc.wait_cut()&&doc.frame().state->cut->settings.flipped,"Universal Redo restores the local flip setting");
  s=doc.frame().state->cut->settings;s.flipped=false;s.offset_mm=30;doc.edit_cut(s);check(doc.wait_cut(),"A valid cutting plane is restored");
  auto original_offset=doc.frame().state->cut->settings.offset_mm;
  const auto original_history = doc.frame().state->cut->history;
  doc.begin_cut_parameter(VrParameter::CutOffset);doc.edit_cut_parameter(0,.55f);doc.end_cut_parameter(false);
  check(doc.wait_cut()&&doc.frame().state->cut->settings.offset_mm==original_offset&&doc.copy_scene().encode()==before&&
        doc.frame().state->cut->history==original_history,
        "Cancel from a live native plane slider restores settings and the exact draft history");
  doc.begin_cut_parameter(VrParameter::CutOffset);doc.edit_cut_parameter(0,.55f);doc.end_cut_parameter(true);
  check(doc.wait_cut()&&doc.frame().state->cut->history->states.back()=="Set cut offset"&&
        doc.frame().state->cut->history->current==original_history->current+1&&doc.undo()&&doc.wait_cut()&&
        doc.frame().state->cut->settings.offset_mm==original_offset,
        "Confirming the native slider records one named offset checkpoint and Undo restores the original plane");
  s=doc.frame().state->cut->settings;s.offset_mm=2000;doc.edit_cut(s);
  check(doc.wait_cut()&&!doc.frame().state->cut->error.empty()&&rejects([&]{doc.end_cut(true);})&&doc.copy_scene().encode()==before,
        "An empty/invalid preview reports feedback and cannot apply the previous valid plane accidentally");
  s.offset_mm=30;doc.edit_cut(s);check(doc.wait_cut()&&doc.wait_mesh()&&doc.frame().state->error.empty(),"Correcting the plane recovers the same workspace");
  doc.end_cut(true);check(doc.wait_asset()&&doc.wait_cut()&&!doc.frame().state->cut&&doc.wait_mesh()&&doc.frame().state->error.empty(),
        "Apply publishes mapped shell/cap objects through the ordered guarded asset worker");
  auto accepted=doc.copy_scene().encode();check(doc.undo()&&doc.copy_scene().encode()==before,"Exactly one global Undo restores the entire pre-cut scene");
  check(doc.redo()&&doc.copy_scene().encode()==accepted,"Global Redo restores output geometry, cap material, bake and source visibility exactly");
  auto directory=std::filesystem::temp_directory_path()/("dome-cut-authoring-"+std::to_string(getpid()));std::filesystem::create_directories(directory);
  doc.save(directory/"cut.dsculpt");check(Scene::load(directory/"cut.dsculpt").encode()==accepted,"Native save/open retains grouped cut outputs and hidden editable source");
  auto exported=doc.export_asset(directory/"cut.glb");exported.get();auto imported=import_mesh(directory/"cut.glb");
  check(imported.primitives.size()==2&&imported.materials.size()>=2,"glTF reimport retains separate shell/cap material primitives without exporting the hidden source");
  std::filesystem::remove_all(directory);
  Document cancel_doc;cancel_doc.replace(source.snapshot());cancel_doc.begin_cut();check(cancel_doc.wait_cut(),"Workspace cancellation fixture initializes");
  auto reference=cancel_doc.frame().surface;cancel_doc.end_cut(false);
  check(!cancel_doc.frame().state->cut&&!cancel_doc.frame().surface->clipped_object&&cancel_doc.copy_scene().encode()==before&&reference->clipped_object,
        "Cancel immediately restores the unclipped immutable baseline while old preview readers remain valid");
  cancel_doc.begin_cut();cancel_doc.replace(source.snapshot());
  check(cancel_doc.wait_cut()&&!cancel_doc.frame().state->cut&&cancel_doc.copy_scene().encode()==before,"Document replacement rejects late cut source/preview publications");
  cancel_doc.begin_cut();check(cancel_doc.wait_cut(),"No-op cut fixture initializes");
  s=cancel_doc.frame().state->cut->settings;s.offset_mm=-1000;cancel_doc.edit_cut(s);
  check(cancel_doc.wait_cut()&&!cancel_doc.frame().state->cut->preview->changed,"A fully retained half-space reports an unchanged preview");
  cancel_doc.end_cut(true);
  check(!cancel_doc.frame().state->cut&&!cancel_doc.undo()&&cancel_doc.copy_scene().encode()==before,"No-op Apply closes the workspace without allocating outputs or global history");
  auto transformed=source.snapshot();auto parent=transformed.add_group("Posed group",{{1,0,.2f},{0,.38268343f,0,.92387953f},2});
  transformed.active().group=parent;const auto &rest=transformed.active().painted->mesh();DeformationState deformation(rest);
  deformation.skeleton=Skeleton{{{"root",-1,{{},{},{1,1,1}},.5f}}};deformation.skin=SkinWeights{};
  deformation.skin->vertices.assign(rest.positions.size(),{{0,1}});deformation.pose.resize(1);deformation.pose[0].translation.y=.05f;
  deformation.morphs=MorphSet(rest);auto edited=rest.positions;for(auto &p:edited)p.x+=.02f;
  deformation.morphs->set_target(rest,"offset",edited);deformation.morph_weights={.5f};transformed.set_deformation(1,std::move(deformation));
  auto placed_before=transformed.encode();Document placed;placed.replace(transformed.snapshot());placed.begin_cut();check(placed.wait_cut(),"Grouped posed-source fixture initializes");
  auto expected_center=ob::transform(transformed.world_transform(1),{.01f,.05f,0});
  check(length(placed.frame().state->cut->center-Vec3{expected_center.x,expected_center.y,expected_center.z})<1e-5f,
        "Cut bounds follow the independently expected world-space skin/morph pose and grouped scale");
  s=placed.frame().state->cut->settings;s.yaw=90;s.offset_mm=20;placed.edit_cut(s);
  check(placed.wait_cut()&&std::abs(placed.frame().state->cut->preview->plane.offset-(expected_center.z+.02f))<1e-5f,
        "Plane orientation and millimetres stay in document space under rotated/scaled source groups");
  placed.end_cut(true);check(placed.wait_asset()&&placed.frame().state->error.empty(),"Posed cut publication completes with mapped source paint");
  auto posed_result=placed.copy_scene();auto joined=combined(posed_result);bool kept=true;
  for(auto p:joined.positions)kept&=p.z>=expected_center.z+.02f-1e-5f;
  check(kept&&inspect_mesh(joined).closed_manifold()&&posed_result.encode()["objects"][0]["deformation"]==placed_before["objects"][0]["deformation"],
        "Grouped cut parts retain the world-space half-space and closed boundary while the original rig/morph data stays exact");
  Document xr;xr.replace(source.snapshot());Controller hand(xr);
  hand.send(0,0,true);hand.send();hand.sector(8);hand.sector(9);hand.sector(4);
  check(xr.frame().state->menu_page==17,"Joystick navigation reaches the native plane-cut page");
  hand.sector(0);check(xr.wait_cut()&&xr.frame().state->cut,"Controller Start cut initializes the same native worker workspace");
  hand.send(0,0,true);hand.send();hand.sector(2);
  check(xr.frame().state->controls.parameter==VrParameter::CutDirection&&xr.frame().state->controls.components==2,
        "Plane direction uses two real adjustable controller slider rows");
  hand.send(1,0);hand.send(0,0,true);hand.send();check(xr.wait_cut(),"Controller direction adjustment completes its live preview");
  hand.sector(3);check(xr.frame().state->controls.parameter==VrParameter::CutCapColor&&xr.frame().state->controls.components==4,
        "Cap material uses four real RGBA controller slider rows");
  hand.send(0,-1);hand.send();
  check(xr.frame().state->controls.selected==1,"Down selects the cap Green row according to the common controller convention");
  hand.send(1,0);hand.send(0,0,true);hand.send();
  check(xr.wait_cut()&&xr.frame().state->cut->settings.cap_material.color[1]>.12f,"Controller row selection and fine adjustment change the actual cap material");
  hand.frame.hands[1].kind=DeviceKind::SpatialStylus;
  hand.frame.hands[1].tracked.grip.position=ob::transform(xr.frame().state->canvas,{.03f,0,0});
  hand.frame.hands[1].tracked.grip.orientation={0,.70710678f,0,.70710678f};hand.send();hand.sector(4);
  check(xr.wait_cut()&&std::abs(xr.frame().state->cut->settings.offset_mm-30)<1e-3f&&xr.frame().state->cut->preview->plane.normal.x>.99f,
        "From hand captures the spatial stylus pose in document space with the expected 30 mm plane");
  // Return to the workspace page, then cap toggle and exact local Undo.
  hand.send(0,0,true);hand.send();
  hand.sector(6);check(xr.wait_cut()&&!xr.frame().state->cut->settings.cap,"Joystick Cap command produces an open trim preview");
  hand.send(0,0,true);hand.send();hand.sector(9);check(xr.wait_cut()&&xr.frame().state->cut->settings.cap,"Controller Undo restores the capped draft");
  hand.send(0,0,true);hand.send();hand.sector(7);xr.finish_spatial();
  check(xr.wait_asset()&&!xr.frame().state->cut&&xr.copy_scene().objects().size()==3&&xr.frame().state->error.empty(),
        "Controller-only Apply survives XR shutdown and publishes editable cut parts");
  Document left_doc;left_doc.replace(source.snapshot());Controller left(left_doc,0);
  left.frame.hands[1].tracked.valid=true;left.send();
  left.send(0,0,true);left.send();left.sector(8);left.sector(9);left.sector(4);left.sector(0);
  check(left_doc.wait_cut()&&left_doc.frame().state->cut,"Left-hand cut workspace initializes with both controllers tracked");
  left.frame.hands[0].tracked.grip.position=ob::transform(left_doc.frame().state->canvas,{0,0,.025f});
  left.frame.hands[1].tracked.grip.position=ob::transform(left_doc.frame().state->canvas,{.15f,0,0});
  left.frame.hands[1].tracked.grip.orientation={0,.70710678f,0,.70710678f};
  left.send(0,0,true);left.send();left.sector(4);
  check(left_doc.wait_cut()&&left_doc.frame().state->cut->preview->plane.normal.z>.99f&&std::abs(left_doc.frame().state->cut->settings.offset_mm-25)<1e-3f,
        "From hand uses the left menu owner rather than the idle tracked right controller");
  {
    Volume field(.05f);field.begin_stroke();Brush sphere;sphere.radius=.23f;sphere.blend=0;field.stamp(sphere);field.end_stroke();
    auto mask_settings=field.sculpt_settings();mask_settings.mask_edit=true;mask_settings.symmetry_axes=5;
    mask_settings.symmetry_origin={.013f,-.021f,.031f};field.sculpt_settings(mask_settings);field.fill_mask(.75f);
    Scene protected_source;protected_source.active().volume=std::make_shared<Volume>(field.geometry_snapshot());
    protected_source.active().material.color={1,1,1,1};auto protected_before=protected_source.encode();
    Document protected_cut;protected_cut.replace(protected_source.snapshot());protected_cut.begin_cut();
    check(protected_cut.wait_cut()&&protected_cut.wait_mesh()&&protected_cut.frame().state->error.empty(),
          "A Volume3 protected symmetric source prepares a clipped preview with a cap");
    const auto surface=protected_cut.frame().surface;
    check(bool(surface->sculpt_chunks),"Protected cut keeps the actual source chunk owner");
    const auto *view=surface->sculpt_chunks->find(1);
    check(view&&view->mask&&view->masks,"Protected source has the real scalar render packets");
    size_t tested_vertices=0;
    view->geometry->for_each_chunk([&](const auto &chunk){
      const auto masks=view->masks->find(chunk);
      if(!masks||masks->geometry!=chunk||
         masks->values.size()!=chunk->mesh.positions.size()||
         !std::all_of(masks->values.begin(),masks->values.end(),[](float v){return v==.75f;}))
        throw std::runtime_error("Protected cut lost current per-chunk mask values");
      tested_vertices+=masks->values.size();
    });
    const auto cap=std::find_if(surface->ranges.begin(),surface->ranges.end(),
                                [](const auto &range){return range.object==UINT64_MAX;});
    check(tested_vertices&&cap!=surface->ranges.end()&&cap->count&&surface->sculpt_masks.empty(),
          "Protected source renders exact scalar packets and the packed cap is unmasked");
    check(!protected_cut.frame().state->can_configure_sculpt&&!protected_cut.begin_desktop()&&
          rejects([&]{protected_cut.sculpt_settings(mask_settings);})&&rejects([&]{protected_cut.sculpt_mask_fill(0);})&&
          rejects([&]{protected_cut.sculpt_mask_invert();}),
          "Mask controls, bulk work and pressure cannot mutate a live cut source or bypass its draft isolation");
    protected_cut.end_cut(false);
    check(protected_cut.copy_scene().encode()==protected_before&&!protected_cut.frame().surface->clipped_object,
          "Cut cancellation restores the complete protected source with exact Volume3 mask, controls and geometry");
    protected_cut.begin_cut();check(protected_cut.wait_cut(),"Protected source can start another cut after cancellation");
    protected_cut.end_cut(true);check(protected_cut.wait_asset()&&protected_cut.wait_mesh()&&protected_cut.frame().state->error.empty(),
          "Protected source publishes grouped static cut geometry through the ordered worker");
    auto cut_scene=protected_cut.copy_scene();
    check(cut_scene.encode()["objects"][0]["volume"]==protected_before["objects"][0]["volume"]&&
          !cut_scene.object(1).visible&&protected_cut.frame().surface->sculpt_masks.empty(),
          "Accepted cuts retain all original mask/symmetry data and leave no stale protection overlay on new mesh outputs");
    auto baked=cut_scene.active().painted->baked();bool white=baked!=nullptr;
    if(baked)for(size_t k=0;k<baked->coverage.size();++k)if(baked->coverage[k])
      white&=baked->maps.color.rgba[k*4]==255&&baked->maps.color.rgba[k*4+1]==255&&baked->maps.color.rgba[k*4+2]==255;
    check(white,"Display-only sculpt protection is not baked into the retained white source material");
    check(protected_cut.undo()&&protected_cut.copy_scene().encode()==protected_before,
          "One global cut Undo restores exact protected geometry and controls without losing mask history");
    Volume empty(.05f);auto empty_settings=empty.sculpt_settings();empty_settings.mask_edit=true;empty.sculpt_settings(empty_settings);
    empty.begin_stroke();Brush protection;protection.radius=.1f;empty.stamp(protection);empty.end_stroke();
    check(empty.voxels().empty()&&empty.stored_samples()>0,"Mask-only fixture stores protection without sculpt geometry");
    Document empty_cut;empty_cut.replace(std::move(empty));
    check(!empty_cut.frame().state->can_cut&&!empty_cut.frame().state->can_retopologize&&
          !empty_cut.frame().state->can_voxel_remesh&&rejects([&]{empty_cut.begin_cut();}),
          "Mask storage alone does not advertise nonexistent geometry for cutting, retopology or voxel conversion");
    auto bake_scene=fixture();bake_scene.add("Protection only",empty_cut.copy_volume());bake_scene.select(1);
    Document no_bake_source;no_bake_source.replace(std::move(bake_scene));
    check(no_bake_source.frame().state->bake_sources.empty()&&!no_bake_source.frame().state->can_bake,
          "A protected empty volume is not advertised as a usable geometry/paint bake source");
  }
  for(bool affine:{false,true}){
    Scene partition;
    auto &object=partition.active();
    object.painted=std::make_shared<PaintedMesh>(cube(),128);
    object.mesh_active=true;
    object.material.alpha=Material::AlphaMode::Opaque;
    object.material.color={1,0,0,1};
    object.material.roughness=.2f;
    if(affine)object.affine_edit=std::make_shared<const NativeAffineEdit>(
        AffineTransform(std::array<double,16>{-1.1,0,0,0,.2,1,0,0,.14,.04,.8,0,.11,-.06,.01,1}));
    const auto id=object.id;
    const std::array<uint64_t,2> faces{3,4};
    const auto slot=create_texture_set(partition,id,faces,"Front panel",128);
    const float x=affine?-.1f:.1f,y=.075f;
    check(edit_texture_set(partition,id,slot,[&](PaintedMesh &paint,Material &m){
      m.color={0,0,1,1};m.roughness=.8f;m.emissive={2.f,.15f,.1f};
      PaintSettings settings;
      settings.channel=PaintChannel::Emission;settings.emission_units=PaintEmissionUnits::Physical;
      settings.emission={5.f,.3f,.2f};
      Brush brush;
      brush.from=brush.to={x,y,.2f};brush.normal={0,0,1};
      brush.radius=.065f;brush.strength=1.f;brush.blend=0;
      paint.begin_stroke();paint.stamp(brush,settings);return paint.end_stroke();
    }),"Fixture commits FLOAT brush detail on an independent current texture field");
    const auto input=partition.encode();
    auto incompatible=partition.snapshot();
    edit_texture_set(incompatible,id,slot,[](PaintedMesh &,Material &m){m.unlit=true;return true;});
    Document refused;
    refused.replace(incompatible);
    const auto exact=refused.copy_scene().encode();
    check(!refused.frame().state->can_cut&&rejects([&]{refused.begin_cut();})&&
          refused.copy_scene().encode()==exact,
          "Mixed lighting policies refuse before opening a shared-shell cut");

    Document multiple;
    multiple.replace(partition);
    multiple.begin_cut();
    check(multiple.wait_cut()&&multiple.frame().state->error.empty()&&
          multiple.frame().state->cut->preview->result->cap_triangles>=6,
          "Native cut preview uses all faces across both material ranges");
    multiple.end_cut(true);
    check(multiple.wait_asset()&&multiple.wait_mesh()&&!multiple.frame().state->cut&&
          multiple.frame().state->error.empty(),"Native worker transfers both cut fields");
    const auto result=multiple.copy_scene();
    const auto &baked=result.active().painted->baked();
    check(baked&&baked->emission_field,"Accepted shell has an actual FLOAT emission field");
    check(inspect_mesh(combined(result,true)).closed_manifold()&&result.objects().size()==3&&
          !result.object(id).visible&&result.object(id).texture_sets->additional().size()==1&&
          result.world_matrix(id).matrix()==partition.world_matrix(id).matrix(),
          "Published shell and cap close the full mesh and retain the hidden source and its placement");
    size_t red_count=0,blue_count=0,detail_count=0;
    for(size_t i=0;i<baked->coverage.size();++i){
      if(!baked->coverage[i])continue;
      const auto &rgba=baked->maps.color.rgba;
      const float radiant=baked->emission_field->values()[i].absolute[0];
      const uint8_t roughness=baked->maps.metal_rough.rgba[i*4+1];
      if(rgba[i*4]>250&&rgba[i*4+2]<4){
        if(radiant>1e-5f||std::abs(int(roughness)-51)>1)
          throw std::runtime_error("The red cut field borrowed blue roughness or emission");
        ++red_count;
      }else if(rgba[i*4]<4&&rgba[i*4+2]>250){
        if(radiant<2.f-1e-5f||radiant>5.f+1e-5f||std::abs(int(roughness)-204)>1)
          throw std::runtime_error("The blue cut field lost its own roughness or physical emission");
        ++blue_count;
        detail_count+=radiant>4.f;
      }
    }
    check(red_count>100&&blue_count>100&&detail_count>10,
          "Covered texels preserve distinct field color, roughness and FLOAT radiance");
    const auto source_placement=partition.world_matrix(id);
    const auto shell_placement=result.world_matrix(result.active().id);
    auto shell=result.active().painted->mesh();
    const auto vector=[](const auto &p){return Vec3{float(p[0]),float(p[1]),float(p[2])};};
    for(auto &p:shell.positions)p=vector(shell_placement.point({p.x,p.y,p.z}));
    const auto normal=normalized(vector(source_placement.normal({0,0,1})));
    const SurfaceQuery query(shell);
    const auto sample=[&](float local_y){
      const auto point=vector(source_placement.point({x,local_y,.2}));
      const auto hit=query.raycast(point+normal*.03f,normal*-1.f,.06f);
      if(!hit)throw std::runtime_error("Expected kept physical brush fragment is absent");
      std::array<float,2> uv{};
      for(size_t i=0;i<3;++i){
        const auto coordinate=shell.uv.at(shell.indices.at(size_t(hit->triangle)*3+i));
        for(size_t axis=0;axis<2;++axis)uv[axis]+=coordinate[axis]*hit->barycentric[i];
      }
      return baked->emission_field->sample(uv[0],uv[1]).absolute[0];
    };
    check(sample(y)>4.5f&&std::abs(sample(-.09f)-2.f)<.03f,
          "Spatial samples keep the FLOAT brush at its actual location and retain off-brush emission");
    const auto accepted=result.encode();
    const auto file=std::filesystem::temp_directory_path()/
        ("dome-cut-multifield-"+std::to_string(getpid())+".glb");
    multiple.export_asset(file).get();
    ImportLimits limits;limits.mode=ImportMode::PreserveGltf;
    const auto portable=import_mesh(file,limits);
    check(portable.primitives.size()==2,"Cut exports the visible shell and cap with the source hidden");
    std::ifstream input_glb(file,std::ios::binary);
    const std::vector<uint8_t> bytes((std::istreambuf_iterator<char>(input_glb)),{});
    const auto native=extract_native_emission(bytes);
    check(native&&native->encode()==accepted,
          "GLB retains the exact FLOAT cut and its hidden editable source in the native payload");
    std::filesystem::remove(file);
    check(Scene::decode(accepted).encode()==accepted&&multiple.undo()&&multiple.copy_scene().encode()==input&&
          multiple.redo()&&multiple.copy_scene().encode()==accepted,
          "Multi-field cut and FLOAT output survive exact Scene reopen and Undo/Redo");
  }
  std::cout<<checks<<" checks passed\n";
}catch(const std::exception &e){std::cerr<<"FAIL "<<e.what()<<'\n';return 1;}
