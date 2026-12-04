// SPDX-License-Identifier: GPL-3.0-or-later
#include "dome/bake-recipe.hpp"
#include "dome/document.hpp"
#include "dome/import.hpp"
#include "dome/native-scene-append.hpp"
#include "dome/source-maps.hpp"
#include "dome/source-placement.hpp"
#include "dome/texture-sets.hpp"
#include "dome/polygon-scene.hpp"
#include "texture-set-paint-access.hpp"
#include "polygon-conversion.hpp"
#include <cmath>
#include <nlohmann/json.hpp>
#include <filesystem>
#include <fstream>
#include <iostream>
namespace {
using namespace dome;size_t checks=0;
void check(bool v,const char *why){if(!v)throw std::runtime_error(why);++checks;}
void refuses(auto action){try{action();}catch(const std::exception &e){std::cout<<"EXPECTED_RECIPE_REFUSAL "<<e.what()<<'\n';++checks;return;}throw std::runtime_error("Expected genuine recipe refusal");}
Mesh quad(){Mesh m;m.positions={{-.5f,-.5f,0},{.5f,-.5f,0},{.5f,.5f,0},{-.5f,.5f,0}};m.normals.assign(4,{0,0,1});m.uv={{{0,0}},{{1,0}},{{1,1}},{{0,1}}};m.indices={0,1,2,0,2,3};return m;}
Scene plain(){Scene s;s.active().mesh_active=true;s.active().painted=std::make_shared<PaintedMesh>(quad(),64);return s;}
std::vector<uint8_t> bytes(const std::filesystem::path&p){std::ifstream f(p,std::ios::binary);return {std::istreambuf_iterator<char>(f),{}};}

void mapped_bake(const std::filesystem::path &out) {
 const auto image=[](std::array<uint8_t,4> pixel){
  return std::make_shared<const Image>(Image{1,1,{pixel.begin(),pixel.end()}});
 };
 Mesh mesh=quad();
 for(auto &p:mesh.positions) p.x-=.55f;
 const auto left=mesh;
 for(auto p:left.positions){p.x+=1.1f;mesh.positions.push_back(p);}
 mesh.normals.insert(mesh.normals.end(),left.normals.begin(),left.normals.end());
 mesh.uv.insert(mesh.uv.end(),left.uv.begin(),left.uv.end());
 for(auto index:left.indices) mesh.indices.push_back(index+4);
 const std::array<TextureSetId,4> membership{0,0,1,1};
 std::array<TextureSetInitialField,2> slots;
 slots[0].material.name="Other slot";
 slots[0].material.color={.01f,1,.01f,1};
 slots[0].resolution=slots[1].resolution=64;
 slots[1].material.name="Mapped slot";
 slots[1].material.color={1,1,1,1};
 slots[1].material.metallic=1;
 slots[1].material.roughness=1;
 auto original=std::make_shared<PaintSourceMaps>();
 original->color.image=image({47,72,221,255});
 original->metal_rough.image=image({255,149,23,255});
 original->occlusion.image=image({172,255,255,255});
 slots[1].source_maps=original;
 Scene scene;
 const auto target=scene.active().id;
 initialize_texture_sets(scene,target,mesh,slots,membership);
 select_texture_set(scene,target,1);
 check(edit_texture_set(scene,target,1,[](PaintedMesh &paint,Material &){
  PaintSettings ink;
  ink.color={.55f,.15f,.2f,1};
  ink.front_only=false;
  Brush brush;
  brush.from=brush.to={.25f,.2f,0};
  brush.radius=.17f;
  brush.normal={0,0,1};
  brush.strength=1;
  paint.add_layer("Receiver tint");
  paint.begin_stroke();
  paint.stamp(brush,ink);
  return paint.end_stroke();
 }),"The receiver owns genuine editable paint above the intrinsic material");
 auto projected=std::make_shared<PaintSourceMaps>();
 projected->color.image=image({190,95,52,255});
 projected->metal_rough.image=image({255,74,182,255});
 projected->occlusion.image=image({122,255,255,255});
 projected->emission.image=image({91,135,49,255});
 slots[1].source_maps=projected;
 slots[1].material.emissive={1,1,1};
 const auto donor=scene.add("Mapped donor",Volume{});
 scene.object(donor).transform.position.z=.025f;
 initialize_texture_sets(scene,donor,mesh,slots,membership);
 scene.object(donor).visible=false;
 scene.select(target);
 const auto before=scene.encode();
 scene.save(out/"mapped-unbaked.dsculpt");
 const auto target_field=active_texture_set(scene.active());
 const auto neighbor=scene.active().painted;
 Document doc;
 const auto settle=[&]{
  check(doc.wait_asset()&&doc.wait_mesh(),"The Bake worker and surface publication finish");
  if(!doc.frame().state->error.empty())throw std::runtime_error(doc.frame().state->error);
 };
 doc.replace(scene);
 settle();
 check(doc.frame().state->can_bake,"The native Bake controls admit both mapped texture-set objects");
 ObjectBakeSettings settings;
 settings.front_mm=40;
 settings.back_mm=40;
 settings.ao_samples=4;
 settings.ao_distance_mm=20;
 settings.padding=0;
 doc.bake_from_object(donor,settings);
 auto saving=doc.save_async(out/"mapped-baked.dsculpt");
 settle();
 saving.get();
 const auto baked=doc.copy_scene();
 const auto endpoint=baked.encode();
 const auto field=active_texture_set(baked.active());
 const auto &paint=*field.painted;
 check(paint.baked()&&field.bake_recipe&&field.bake_recipe->source.object==donor&&
       field.domain==target_field.domain&&paint.source_maps()==target_field.painted->source_maps()&&
       detail::TextureSetPaintAccess::same_current(*baked.active().painted,*neighbor),
       "Bake preserves the mapped receiver's original roles, neighboring field and mesh membership");
 const auto &base=*paint.baked();
 const auto sample=[](const Image &map){
  const auto at=(size_t(32)*map.width+32)*4;
  return std::array{map.rgba.at(at),map.rgba.at(at+1),map.rgba.at(at+2),map.rgba.at(at+3)};
 };
 check(std::count(base.coverage.begin(),base.coverage.end(),255)==64*64&&
       sample(base.maps.color)==std::array<uint8_t,4>{190,95,52,255}&&
       sample(base.maps.metal_rough)==std::array<uint8_t,4>{122,74,182,255}&&
       sample(base.maps.emission)==std::array<uint8_t,4>{91,135,49,255}&&
       sample(base.maps.normal)==std::array<uint8_t,4>{128,128,255,255},
       "Ray projection samples the correct donor slot despite overlapping UVs and captures its PBR, AO and canonical normal");
 const auto old_layer=target_field.painted->layers().back().id;
 check(paint.layers().back().tiles==target_field.painted->layers().back().tiles&&
       paint.pixel(old_layer,12,44).data==target_field.painted->pixel(old_layer,12,44).data,
       "Bake leaves editable receiver ink above the projected base");
 check(Scene::load(out/"mapped-baked.dsculpt").encode()==endpoint&&
       doc.undo()&&doc.copy_scene().encode()==before&&
       doc.redo()&&doc.copy_scene().encode()==endpoint,
       "Ordered Save and one Undo/Redo preserve the full mapped Bake transaction");
 doc.export_asset(out/"mapped-baked.glb").get();
 doc.export_asset(out/"mapped-baked-editable.glb",AssetExportFormat::EditableGlb256).get();
 ImportLimits portable;
 portable.mode=ImportMode::PreserveGltf;
 const auto exported=import_mesh(out/"mapped-baked.glb",portable);
 check(exported.primitives.size()==2&&
       std::ranges::any_of(exported.materials,[](const auto &material){return material.normal_texture>=0;})&&
       Scene::load(out/"mapped-baked-editable.glb").encode()==endpoint,
       "Standard GLB exports the active normal map and Editable GLB restores both intrinsic and baked material");

 doc.clear_bake();
 settle();
 const auto cleared=doc.copy_scene();
 cleared.save(out/"mapped-cleared.dsculpt");
 const auto restored=active_texture_set(cleared.active());
 const auto restored_maps=restored.painted->composite(restored.material);
 const auto original_maps=target_field.painted->composite(target_field.material);
 check(!restored.painted->baked()&&restored.painted->source_maps()==paint.source_maps()&&
       restored.bake_recipe==field.bake_recipe&&restored_maps->color.rgba==original_maps->color.rgba&&
       restored_maps->metal_rough.rgba==original_maps->metal_rough.rgba&&
       doc.undo()&&doc.copy_scene().encode()==endpoint,
       "Clear Bake restores the intrinsic sampled material and paint while keeping the reusable recipe");

 auto luminous=cleared.snapshot();
 luminous.object(donor).visible=true;
 edit_texture_set(luminous,donor,1,[](PaintedMesh &,Material &material){
  material.emissive={32,1,1};
  return true;
 });
 luminous.object(donor).visible=false;
 const auto reflected=std::make_shared<const NativeAffineEdit>(AffineTransform(
     std::array<double,16>{-.91,.11,0,0,.17,1.03,0,0,0,0,1,0,.06,0,0,1}));
 luminous.object(target).affine_edit=reflected;
 luminous.object(donor).affine_edit=reflected;
 doc.replace(std::move(luminous));
 settle();
 doc.bake_from_object(donor,settings);
 settle();
 const auto bright=doc.copy_scene();
 const auto bright_bake=active_texture_set(bright.active()).painted->baked();
 const auto radiance=bright_bake?bright_bake->emission_field:nullptr;
 const auto expected=[](uint8_t v){
  return std::pow((double(v)/255+.055)/1.055,2.4);
 };
 check(radiance&&radiance->texel(32*64+32).coverage==1&&
       std::abs(radiance->texel(32*64+32).absolute[0]-expected(91)*32)<2e-6&&
       std::abs(radiance->texel(32*64+32).absolute[1]-expected(135))<2e-6&&
       std::abs(radiance->texel(32*64+32).absolute[2]-expected(49))<2e-6,
       "Rebaking a reflected and sheared mapped donor retains the original texture's HDR radiance");
 doc.export_asset(out/"mapped-float-bake.glb").get();
 doc.export_asset(out/"mapped-float-bake-editable.glb",AssetExportFormat::EditableGlb256).get();
 const auto hdr=import_mesh(out/"mapped-float-bake.glb",portable);
 check(std::ranges::any_of(hdr.materials,[](const auto &material){return material.emissive_strength>1;})&&
       Scene::load(out/"mapped-float-bake-editable.glb").encode()==bright.encode(),
       "Standard GLB exports HDR radiance and the Editable package restores both intrinsic and FLOAT Bake images");
}
}
int main(int argc,char **argv)try{
 if(argc<2||argc>3)return 2;const std::filesystem::path out=argv[1];std::filesystem::create_directories(out);
 if(argc==3&&std::string_view(argv[2])=="mapped"){
  mapped_bake(out);std::cout<<"PASS "<<checks<<" mapped texture-set Bake controls\n";return 0;
 }
 auto legacy=plain();create_texture_set(legacy,legacy.active().id,std::array<uint64_t,1>{2},"Legacy plain set",64);const auto old=legacy.encode();
 check(old.at("version")==40&&old.at("texture_set_geometry").at("version")==1,"Existing ordinary Scene40 keeps its exact legacy wire form");check(Scene::decode(old).encode()==old,"Existing plain Scene40 replay remains exact");
 auto scene=plain();const auto actor=scene.active().id;const auto a=scene.add("Actual source A",Volume{}),b=scene.add("Actual source B",Volume{}),c=scene.add("Actual cage/source C",Volume{});scene.select(actor);
 for(auto id:{a,b,c}){scene.object(id).mesh_active=true;scene.object(id).painted=std::make_shared<PaintedMesh>(quad(),64);}
 ObjectBakeSettings settings;scene.object(actor).bake_recipe=capture_bake_recipe(scene,a,settings);
 check(create_texture_set(scene,actor,std::array<uint64_t,1>{2},"Source-A material",64)==1,"Real creation captures the actual original source-A recipe");
 settings.cage_object=c;scene.object(actor).bake_recipe=capture_bake_recipe(scene,b,settings);
 const auto before=scene.encode();check(before.at("version")==40&&before.at("texture_set_geometry").at("version")==2,"Recipe-owning fields use the actual shared Scene40 codec");
 auto reopened=Scene::decode(before);check(reopened.encode()==before,"Primary and additional recipes roundtrip without wire changes");
 check(reopened.object(actor).bake_recipe->source.object==b&&reopened.object(actor).bake_recipe->settings.cage_object==c&&reopened.object(actor).texture_sets->additional().at(0).bake_recipe->source.object==a,"Distinct source and cage contexts survive in their actual fields");
 scene.object(actor).shape_source=capture_polygon_origin(scene,actor);settings.cage_object=0;scene.object(actor).bake_recipe=capture_bake_recipe(scene,c,settings);scene.validate();
 const auto nested=scene.encode();reopened=Scene::decode(nested);check(reopened.encode()==nested,"Different current and retained-history recipes share one collection without losing either context");
 const auto &current=reopened.object(actor);check(current.bake_recipe->source.object==c&&current.shape_source->bake_recipe->source.object==b&&current.texture_sets->additional().at(0).bake_recipe->source.object==a,"Current C, retained B and additional A remain independently editable contexts");
 const auto raster=detail::TextureSetPaintAccess::raster_owner(*current.painted),old_raster=detail::TextureSetPaintAccess::raster_owner(*current.shape_source->paint);
 check(raster==old_raster&&!raster.owner_before(old_raster)&&!old_raster.owner_before(raster),"Metadata variation preserves the actual shared raster control block");
 scene.save(out/"recipes.dsculpt");auto loaded=Scene::load(out/"recipes.dsculpt");loaded.save(out/"recipes-reopened.dsculpt");check(bytes(out/"recipes.dsculpt")==bytes(out/"recipes-reopened.dsculpt"),"Actual native Save/reopen is byte exact");
 auto &painted=nested.at("texture_set_geometry").at("paints");size_t index=0;while(index<painted.size()&&!painted[index].at("painted").contains("field_recipe"))++index;check(index<painted.size(),"Negative controls target a genuine emitted recipe record");
 auto corrupt=[&](auto change){auto bad=nested;change(bad["texture_set_geometry"]["paints"][index]["painted"]);refuses([&]{Scene::decode(bad);});};
 corrupt([](auto&j){j.erase("field_recipe");});corrupt([](auto&j){j["field_kind"]="foreign";});corrupt([](auto&j){j["field_recipe"]=nullptr;});corrupt([](auto&j){j["field_source"]=0;});corrupt([](auto&j){j["set"]=999;});corrupt([](auto&j){j["field_recipe"]["source"]["object"]=uint64_t(999999);});corrupt([](auto&j){j["field_recipe"]["settings"].erase("normal_error");});
 auto bad=nested;for(auto &o:bad["objects"])if(o["id"]==actor)o["bake_recipe"]=capture_bake_recipe(scene,a,settings)->encode();refuses([&]{Scene::decode(bad);});
 check(scene.encode()==nested,"All invalid wire controls leave the original native scene unchanged");
 auto erased = scene.snapshot();
 erased.erase(a);
 const auto &after_erase = erased.object(actor);
 const auto &erased_field = after_erase.texture_sets->at(1);
 check(erased_field.bake_recipe->source.object == unavailable_bake_object &&
       erased_field.bake_recipe->source.original_object == a,
       "Deleting the source marks the set context unavailable and retains its original identity");
 check(after_erase.texture_sets == after_erase.shape_source->texture_sets &&
       after_erase.texture_sets->at(1).painted == scene.object(actor).texture_sets->at(1).painted,
       "Deleting a source preserves shared collection history and exact field paint");
 const auto erased_wire = erased.encode();
 check(Scene::decode(erased_wire).encode() == erased_wire,
       "A project with a deleted additional-field source reopens exactly");
 erased.erase(c);
 check(erased.object(actor).bake_recipe->source.object == unavailable_bake_object &&
       erased.object(actor).shape_source->bake_recipe->settings.cage_object == unavailable_bake_object,
       "Deleting the cage preserves its explicit retained binding as unavailable");

 const auto appended = append_native_scene(scene, scene);
 const auto append_id = [&](uint64_t id) {
   for (size_t i = 0; i < scene.objects().size(); ++i)
     if (scene.objects()[i].id == id)
       return appended.objects.at(i);
   throw std::logic_error("Missing appended object witness");
 };
 const auto &appended_target = appended.scene.object(append_id(actor));
 check(appended_target.texture_sets->at(1).bake_recipe->source.object == append_id(a) &&
       appended_target.texture_sets->at(1).bake_recipe->source.original_object == a &&
       appended_target.bake_recipe->source.object == append_id(c) &&
       appended_target.shape_source->bake_recipe->source.object == append_id(b) &&
       appended_target.shape_source->bake_recipe->settings.cage_object == append_id(c),
       "Append rebases current and historical sources and the cage into the new object namespace");
 check(appended_target.texture_sets == appended_target.shape_source->texture_sets &&
       appended_target.texture_sets->topology() == scene.object(actor).texture_sets->topology() &&
       appended.scene.object(actor).texture_sets->at(1).bake_recipe->source.object == a,
       "Append preserves topology and sharing in both namespaces");
 const auto appended_wire = appended.scene.encode();
 check(Scene::decode(appended_wire).encode() == appended_wire && scene.encode() == nested,
       "Same-scene append and its untouched source both reopen exactly");

 mapped_bake(out);
 std::cout<<"PASS "<<checks<<" texture-set recipe and Bake controls\n";return 0;
}catch(const std::exception&e){std::cerr<<"FAIL "<<e.what()<<'\n';return 1;}
