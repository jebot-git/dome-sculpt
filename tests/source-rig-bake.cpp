// SPDX-License-Identifier: GPL-3.0-or-later
#include "dome/document.hpp"
#include "dome/bake-recipe.hpp"
#include "dome/material-bindings.hpp"
#include "dome/rig-edit.hpp"
#include "dome/skin-authoring.hpp"
#include "dome/texture-sets.hpp"
#include "import-authoring-fixtures.hpp"
#include "source-skin-world.hpp"
#include <iostream>

namespace {
using namespace dome;
size_t checks=0;
void check(bool good,const char *message) {
  if(!good)throw std::runtime_error(message);
  ++checks;
  std::cout<<"PASS "<<message<<std::endl;
}
void settled(Document &document) {
  if(!document.wait_asset()||!document.wait_mesh()||!document.frame().state->error.empty())
    throw std::runtime_error("Source rig Bake worker: "+document.frame().state->error);
}
Scene import_bake_scene(const std::filesystem::path &source,const std::filesystem::path &out) {
  std::ifstream file(source,std::ios::binary);
  const std::vector<uint8_t> bytes{std::istreambuf_iterator<char>(file),{}};
  const auto word=[&](size_t p){
    return uint32_t(bytes.at(p))|(uint32_t(bytes.at(p+1))<<8)|
        (uint32_t(bytes.at(p+2))<<16)|(uint32_t(bytes.at(p+3))<<24);
  };
  const size_t bin=20+word(12);
  if(word(0)!=0x46546c67||word(16)!=0x4e4f534a||word(bin+4)!=0x004e4942||bin+8+word(bin)!=bytes.size())
    throw std::runtime_error("Invalid original VRM fixture");
  import_fixture::Fixture fixture;
  fixture.j=nlohmann::json::parse(bytes.begin()+20,bytes.begin()+bin);
  fixture.bin.assign(bytes.begin()+bin+8,bytes.end());
  for(auto &mesh:fixture.j.at("meshes"))for(auto &part:mesh.at("primitives"))
    part.at("attributes").erase("COLOR_0");
  const auto input=out/"source.vrm";
  fixture.save(input);
  Scene empty;empty.active().visible=false;
  ImportAuthoringOptions options;options.prepare_texture_atlas=true;options.paint_resolution=64;
  auto imported=prepare_authoring_import(empty,input,options);
  for(const auto id:imported.objects)imported.scene.object(id).visible=id==imported.objects.front();
  auto &target=imported.scene.object(imported.objects.front());
  imported.scene.select(target.id);
  auto &paint=*target.painted;
  const auto &mesh=paint.mesh();
  const auto a=mesh.positions[mesh.indices[0]],b=mesh.positions[mesh.indices[1]],c=mesh.positions[mesh.indices[2]];
  Brush brush;brush.from=brush.to=(a+b+c)/3;brush.normal=normalized(cross(b-a,c-a));brush.radius=.025f;
  PaintSettings ink;ink.color={.2f,.82f,.55f,.6f};ink.front_only=false;
  paint.begin_stroke();paint.stamp(brush,ink);
  check(paint.end_stroke(),"Paint on the original writable atlas gives the posed Bake an independent editable layer to keep");
  return std::move(imported.scene);
}
Mesh visible_mesh(const Scene &scene) {
  Document document;
  document.replace(scene);
  settled(document);
  const auto snapshot=document.frame().surface;
  const auto &rest=scene.active().painted->mesh();
  Mesh visible=rest;
  size_t visited=0;
  for(const auto &range:snapshot->ranges)if(range.object==scene.active().id){
    if(range.paint_winding_reversed)
      throw std::runtime_error("Expected a forward visible range for this fixture");
    const auto faces=scene.active().texture_sets?texture_set_view(scene.active(),range.texture_set).domain->triangles():
        std::span<const uint32_t>{};
    for(size_t c=0;c<range.count;++c){
      const auto corner=faces.empty()?c:size_t(faces[c/3])*3+c%3;
      const auto v=rest.indices.at(corner),current=snapshot->mesh.indices.at(range.first+c);
      visible.positions[v]=snapshot->mesh.positions.at(current);
      visible.normals[v]=snapshot->mesh.normals.at(current);
    }
    visited+=range.count;
  }
  if(visited!=rest.indices.size())throw std::runtime_error("The viewport omitted the fixture's authored triangles");
  return visible;
}
uint64_t donor(Scene &scene,Mesh visible,bool paired) {
  const auto id=scene.add("Posed projection donor",Volume{});
  auto &object=scene.object(id);
  object.visible=false;object.mesh_active=true;
  for(auto &p:visible.positions)p.z+=.00125f;
  object.painted=std::make_shared<PaintedMesh>(visible,64);
  object.material.color={.24f,.63f,.33f,1};
  if(paired){
    auto binding=std::make_shared<SourceMaterialBindings>();
    binding->has_mtoon=true;
    object.material_bindings=binding;
    const auto image=[](const std::array<uint8_t,4> &bytes){
      Image result{64,64,std::vector<uint8_t>(64*64*4)};
      for(size_t i=0;i<result.rgba.size();i+=4)
        std::copy(bytes.begin(),bytes.end(),result.rgba.begin()+i);
      return result;
    };
    BakedTextures bake;
    bake.maps.color=image({96,182,130,255});
    bake.maps.emission=image({0,0,0,255});
    bake.maps.metal_rough=image({255,147,30,255});
    bake.maps.normal=image({168,113,247,255});
    bake.maps.mtoon_normal=image({83,163,241,255});
    bake.coverage.assign(64*64,255);
    bake.resolved_normal_override=true;
    object.painted->install_bake(std::move(bake));
  }
  return id;
}
void verify_bake(Scene scene,const std::filesystem::path &out,bool imported) {
  const auto target=scene.active().id;
  const auto before_pose=visible_mesh(scene);
  const auto joint=scene.active().deformation->humanoid->joints.at("head");
  RigEdit pose;
  pose.joint=JointAdjustment{joint,{0,12,0},{.032f,0,.07f}};
  if(imported)pose.morph=MorphWeightEdit{0,.55f};
  edit_rig(scene,target,pose);
  const auto visible=visible_mesh(scene);
  check(length(visible.positions[0]-before_pose.positions[0])>.035f,
        "The genuine imported rig moves the visible recipient well outside a 4 mm rest-pose projection");
  const auto source=donor(scene,visible,imported);
  scene.select(target);
  ObjectBakeSettings settings;
  settings.front_mm=settings.back_mm=4;
  settings.ao_samples=settings.padding=0;
  settings.supersample=true;
  settings.allow_partial=true;
  if(imported){
    const auto cage=scene.duplicate(target);
    auto &object=scene.object(cage);
    auto shift=AffineTransform{}.matrix();shift[14]=.004;
    const auto parent=scene.parent_matrix(cage);
    object.affine_edit=std::make_shared<NativeAffineEdit>(parent.inverse()*AffineTransform(shift)*parent*
        (object.affine_edit?object.affine_edit->matrix():AffineTransform{}));
    object.visible=false;object.name="Linked original rig cage";
    settings.cage_object=cage;
    scene.select(target);
  }
  const auto base=scene.encode();
  const auto &before=scene.active();
  const auto previous=before.painted->layers().front().tiles;
  auto interrupted=scene.snapshot();
  bool cancel=false;
  try {
    bake_object(interrupted,source,settings,[&]{return cancel;},[&](float n){cancel=n>=.9f;});
    throw std::logic_error("Cancelled Bake unexpectedly returned");
  } catch(const std::runtime_error &) {
    check(cancel&&interrupted.encode()==base,"Late Bake cancellation preserves the complete posed scene and original rig");
  }
  auto expected=scene.snapshot();
  const auto report=bake_object(expected,source,settings);
  const auto result=active_texture_set(expected.active()).painted->baked();
  std::cout<<"LINKED_RIG_BAKE imported="<<imported<<" projected="<<report.projected
           <<" missed="<<report.missed<<" rays="<<report.rays<<std::endl;
  check(report.projected>600&&report.rays>report.projected&&
        report.projected>report.missed*4&&result,
        "Projection rays Bake the actual displaced pose with substantial coverage");
  if(imported)
    check(!result->maps.mtoon_normal.rgba.empty()&&result->maps.normal.rgba!=result->maps.mtoon_normal.rgba&&
          expected.active().bake_recipe->cage->object==settings.cage_object,
          "The imported target keeps separate PBR and MToon normal images and restores its linked cage recipe");
  check(expected.active().deformation==before.deformation&&expected.active().appearance==before.appearance&&
        expected.active().painted->mesh_owner()==before.painted->mesh_owner()&&
        expected.active().painted->layers().front().tiles==previous,
        "Bake preserves the immutable rest mesh, skin, authoring paint and original model owner");
  if(imported)check(expected.active().painted->source_sampling_original()==before.painted->source_sampling_original(),
        "The imported target retains its original UV and image sampling owner");
  else check(texture_set_view(expected.active(),1).painted==texture_set_view(before,1).painted&&
        texture_set_view(expected.active(),1).domain==texture_set_view(before,1).domain,
        "Baking the active texture set preserves the other set's paint and face membership");
  auto interactive=scene.snapshot();
  if(imported){
    interactive.active().bake_recipe=capture_bake_recipe(interactive,source,settings);
    interactive.save(out/"linked-rig-interactive.dsculpt");
    auto interactive_result=interactive.snapshot();
    bake_object(interactive_result,source,settings);
    interactive_result.save(out/"linked-rig-interactive-result.dsculpt");
  }
  Document document;document.replace(scene);settled(document);
  document.bake_from_object(source,settings);
  const auto path=out/(imported?"linked-rig-imported.dsculpt":"linked-rig-accessory.dsculpt");
  document.save_async(path).get();settled(document);
  check(document.copy_scene().encode()==expected.encode()&&Scene::load(path).encode()==expected.encode(),
        "The ordinary Bake command and ordered Save reopen the exact posed result");
  check(document.undo()&&document.copy_scene().encode()==base&&
        document.redo()&&document.copy_scene().encode()==expected.encode(),
        "One Undo and Redo restores the complete Bake and rig endpoints");
}
}

int main(int argc,char **argv) try {
  if(argc!=3)return 2;
  const std::filesystem::path out=argv[2];
  std::filesystem::create_directories(out);
  const auto scene=import_bake_scene(argv[1],out);
  check(scene.active().painted->source_sampling_prepared()&&scene.active().appearance&&
        detail::source_rest_identity(scene,scene.active()),
        "The fixture is a genuinely imported source skin on its own writable atlas");
  verify_bake(scene.snapshot(),out,true);
  auto accessory=scene.snapshot();
  const auto rig=accessory.active().id;
  const auto id=accessory.add("Native linked texture set",Volume{});
  auto rest=visible_mesh(scene);
  const std::array fields{TextureSetInitialField{Material{},64},TextureSetInitialField{Material{},64}};
  std::vector<TextureSetId> memberships(rest.indices.size()/3,0);
  memberships.back()=1;
  initialize_texture_sets(accessory,id,rest,fields,memberships);
  SkinAuthoringOptions bind;bind.mode=SkinAuthoringMode::Transfer;bind.reference=rig;bind.seed_distance=1;
  check(author_skin(accessory,id,bind)&&!accessory.active().deformation->source_skin_joints.empty(),
        "The ordinary binding worker links the native texture set to the same original avatar rig");
  verify_bake(std::move(accessory),out,false);
  std::cout<<"PASS "<<checks<<" linked rig Bake checks\n";
} catch(const std::exception &error) {
  std::cerr<<"FAIL "<<error.what()<<'\n';
  return 1;
}
