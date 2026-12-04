// SPDX-License-Identifier: GPL-3.0-or-later
#include "dome/import-native.hpp"
#include "dome/import-authoring.hpp"
#include "dome/import-image.hpp"
#include "dome/humanoid-creator.hpp"
#include "dome/document.hpp"
#include "dome/source-placement.hpp"
#include "dome/texture-sets.hpp"
#include <cstdio>
#include <jpeglib.h>
#include "import-authoring-fixtures.hpp"
#include <fstream>
#include <iostream>
#include <nlohmann/json.hpp>
#include <unistd.h>
#include <set>
using namespace dome;
namespace fs=std::filesystem;
namespace {
size_t checks=0;
void check(bool ok,const char *what){if(!ok)throw std::runtime_error(what);++checks;std::cout<<"PASS "<<what<<'\n';}
template<class F>void refuses(F f,const char *what){bool failed=false;try{f();}catch(const std::exception &){failed=true;}check(failed,what);}
void write(const fs::path &p,std::span<const uint8_t> b){std::ofstream out(p,std::ios::binary);out.write(reinterpret_cast<const char*>(b.data()),std::streamsize(b.size()));if(!out)throw std::runtime_error("fixture write");}
void write(const fs::path &p,std::string s){write(p,std::span(reinterpret_cast<const uint8_t*>(s.data()),s.size()));}
uint32_t word(const std::vector<uint8_t>&v,size_t at){return uint32_t(v.at(at))|uint32_t(v.at(at+1))<<8|uint32_t(v.at(at+2))<<16|uint32_t(v.at(at+3))<<24;}

void check_native_material_slots(const fs::path &path, ImportSourceFormat format, const Image *source_image,
                                 const Image *normal_image=nullptr) {
  ImportAuthoringOptions options{64,{},{}};
  auto raw=prepare_authoring_import(Scene{},path,options);
  check(raw.objects.size()==2 && raw.scene.object(raw.objects.front()).appearance,
        "Default native import retains two separate authored primitives");
  options.prepare_texture_atlas=true;
  auto imported=prepare_authoring_import(Scene{},path,options);
  check(imported.objects.size()==1,"Preparing a static native mesh groups its two material assignments");
  const auto id=imported.objects.front();
  const auto &object=imported.scene.object(id);
  check(bool(object.texture_sets) && object.texture_sets->additional().size()==1,
        "Native material assignments have their own editable fields");
  const auto primary=texture_set_view(object,0), secondary=texture_set_view(object,1);
  check(primary.painted->mesh_owner()==secondary.painted->mesh_owner() &&
        primary.domain->triangles().size()==2 && secondary.domain->triangles().size()==2 &&
        primary.material.name=="Painted" && secondary.material.name=="Second",
        "Both named material slots share geometry and own their original faces");
  if(source_image)
    check(primary.painted->source_maps()->color.image->rgba==source_image->rgba && !secondary.painted->source_maps(),
          "The textured slot owns its original UV0 image independently");
  if(normal_image){
    const auto &maps=*primary.painted->source_maps();
    check(maps.normal.image&&maps.normal.image->rgba==normal_image->rgba&&maps.normal.texcoord==0,
          "Preparing editable native material slots retains the UV0 normal map");
  }

  const auto &placement=imported.scene.group(object.group).source_placement;
  const auto expected=capture_native_source(path).original;
  check(placement && placement->model->source_receipt->format==format &&
        placement->model->source_receipt->encode()==expected->encode(),
        "The exact native source and local resources remain attached to its group");
  check(edit_texture_set(imported.scene,id,1,[](PaintedMesh &paint,Material &){
    Brush brush;
    brush.from=brush.to={.15f,0,0};
    brush.normal={0,0,1};
    brush.radius=.5f;
    brush.strength=1;
    PaintSettings ink;
    ink.color={0,0,1,1};
    ink.front_only=false;
    paint.add_layer("Independent ink");
    paint.begin_stroke();
    paint.stamp(brush,ink);
    return paint.end_stroke();
  }),"A native brush stroke paints the secondary slot");
  imported.scene.select(id);
  const auto before=imported.scene.encode();
  auto reopened=Scene::decode(before);
  auto has_ink=[](const TextureSetView &field){
    return std::ranges::any_of(field.painted->layers(),[](const auto &layer){
      return std::ranges::any_of(layer.tiles,[](const auto &tile){return bool(tile);});
    });
  };
  check(reopened.encode()==before && !has_ink(texture_set_view(reopened.object(id),0)) &&
        has_ink(texture_set_view(reopened.object(id),1)),
        "Native save and reopen retain the independent paint and source");
  if(source_image){
    auto forked=reopened.snapshot();
    const auto &current=forked.object(id);
    const auto native_group=forked.group(current.group).source_placement;
    const auto field=texture_set_view(current,0);
    const auto face=field.domain->topology()->triangle_faces()[field.domain->triangles().front()];
    const auto fork=create_texture_set(forked,id,std::span(&face,1),"Independent imported face");
    const auto &result=forked.object(id);
    const auto encoded=forked.encode();
    check(texture_set_view(result,fork).painted->source_maps()==field.painted->source_maps() &&
          forked.group(result.group).source_placement==native_group &&
          Scene::decode(encoded).encode()==encoded,
          "Forking an imported OBJ face keeps its intrinsic image and exact captured source group");
  }

  if(compute_backend()=="CPU") return; // Opt-in headless reference.
  Document document;
  document.replace(std::move(reopened));
  if(!document.wait_mesh()||!document.frame().state->error.empty())
    throw std::runtime_error("Native material slot preview failed: "+document.frame().state->error);
  const auto preview=document.frame().surface;
  check(preview->ranges.size()==2 && preview->ranges[0].texture_set==0 && preview->ranges[1].texture_set==1,
        "The immutable viewport snapshot draws both assigned material regions");
  auto remesh=[&](float edge){
    document.remesh_to_triangles(edge);
    if(!document.wait_asset()||!document.frame().state->error.empty())
      throw std::runtime_error("Native material slot remesh failed: "+document.frame().state->error);
    auto scene=document.copy_scene();
    const auto &target=scene.active();
    const auto left=texture_set_view(target,0),right=texture_set_view(target,1);
    check(target.texture_sets && !has_ink(left) && has_ink(right) &&
          (!source_image || (left.painted->source_maps() && left.painted->source_maps()->color.image))&&
          (!normal_image || (left.painted->source_maps() && left.painted->source_maps()->normal.image)),
          "GPU remesh retains layered paint and the intrinsic source image in their respective slots");
    const auto &mesh=left.painted->mesh();
    for (const auto &field:{left,right}) {
      check(field.domain->triangles().size()>2,"Remesh subdivides both material regions");
      for (const auto triangle:field.domain->triangles()) {
        float x=0;
        for (size_t corner=0;corner<3;++corner) x+=mesh.positions[mesh.indices[triangle*3+corner]].x;
        if ((x>0)!=(field.id==1)) throw std::runtime_error("Remesh changed a triangle's native material region");
      }
    }
  };
  remesh(48);
  remesh(40);
  const auto after=document.copy_scene().encode();
  auto editable=path;editable+=".editable.glb";
  auto standard=path;standard+=".standard.glb";
  document.export_asset(editable,AssetExportFormat::EditableGlb256).get();
  document.export_asset(standard).get();
  ImportLimits limits;limits.mode=ImportMode::PreserveGltf;
  const auto portable=import_mesh(standard,limits);
  check(Scene::load(editable).encode()==after && portable.primitives.size()==2 &&
        portable.primitives[0].material!=portable.primitives[1].material,
        "Editable GLB reopens exactly and Standard GLB preserves distinct materials");
  if(normal_image)
    check(portable.materials.at(portable.primitives[0].material).normal_texture>=0,
          "Standard GLB retains the imported normal role after two native remesh operations");
}
}
int main(int argc,char **argv){try{
  fs::path root=argc>1?argv[1]:"import-source";fs::create_directories(root);
  ImportOptions options;check(ImportOptions::decode(options.encode())==options,"shared import options exact codec");
  options.custom_metres_per_unit=0;refuses([&]{options.validate();},"zero unit scale refused");options={};
  auto bad=options.encode();bad["normals"]=UINT64_MAX;refuses([&]{ImportOptions::decode(bad);},"malformed option enum refused");
  write(root/"asset.obj","o triangle\nv 0 0 0\nv 1 0 0\nv 0 1 0\nf 1 2 3\n");
  write(root/"raw.dat","old");
  ImportSourceCapture capture(root/"asset.obj");auto old=capture.resource("raw.dat");
  write(root/"new.dat","new");fs::rename(root/"new.dat",root/"raw.dat");
  check(capture.resource("./raw.dat")==old && std::string(old->begin(),old->end())=="old","renamed resource never reread; immutable snapshot retained");
  refuses([&]{capture.resource("../outside");},"parent resource escape refused");
  fs::remove(root/"escape");fs::create_symlink("/etc/passwd",root/"escape");
  refuses([&]{capture.resource("escape");},"symlink outside captured directory refused");
  write(root/"internal.dat","ok");fs::remove(root/"internal-link");fs::create_symlink("internal.dat",root/"internal-link");
  check(capture.resource("internal-link")->size()==2,"confined symlink capture allowed on openat2 kernel");
  import_fixture::Fixture receipt_fixture;
  auto done=capture.finish(std::make_shared<const std::vector<uint8_t>>(receipt_fixture.bytes()),"test adapter");
  check(done.original->format==ImportSourceFormat::Obj && done.original->root.bytes->size()>0,"raw format tag distinct from canonical adapter");
  auto receipt=ImportSourceReceipt::decode(done.original->encode());
  check(receipt->encode()==done.original->encode(),"root/resources/options exact binary receipt roundtrip");
  bad=done.original->encode();bad["resources"].push_back(bad["root"]);refuses([&]{ImportSourceReceipt::decode(bad);},"duplicate archived resource identity refused");
  ImportLimits small;small.max_file_bytes=4;refuses([&]{ImportSourceCapture c(root/"asset.obj",{},small);},"captured root byte quota enforced");
  small={};small.cancelled=[]{return true;};refuses([&]{ImportSourceCapture c(root/"asset.obj",{},small);},"capture cancellation before publication");
  ImportSourceCapture canceled(root/"asset.obj",{},ImportLimits{});refuses([&]{canceled.resource("missing");},"missing dependency explicit error");
  // Separate source buffers are rebased without changing primitive/accessor IDs.
  import_fixture::Fixture fixture;auto glb=fixture.bytes();
  auto json=nlohmann::json::parse(glb.begin()+20,glb.begin()+20+word(glb,12));
  auto bin_at=20+word(glb,12);std::vector<uint8_t> binary(glb.begin()+bin_at+8,glb.end());
  json["buffers"][0]["uri"]="geometry%20data.bin";
  write(root/"geometry data.bin",binary);auto original_json=json.dump(2);write(root/"scene.gltf",original_json);
  auto converted=capture_gltf_source(root/"scene.gltf");
  auto asset=import_glb(*converted.canonical_glb);
  check(asset.primitives.size()==1 && asset.nodes.size()==3,"external glTF captured and parsed with source identities");
  check(std::string(converted.original->root.bytes->begin(),converted.original->root.bytes->end())==original_json && converted.original->resources[0].bytes->size()==binary.size(),"external glTF exact root and binary resources retained");
  check(converted.original->format==ImportSourceFormat::Gltf && converted.canonical_glb!=converted.original->root.bytes,"canonical GLB never labelled original JSON");
  write(root/"passthrough.glb",glb);auto passthrough=capture_gltf_source(root/"passthrough.glb");
  check(passthrough.canonical_glb==passthrough.original->root.bytes,"self contained GLB aliases single captured original");
  json["buffers"][0]["uri"]="../bad.bin";write(root/"escape.gltf",json.dump());refuses([&]{capture_gltf_source(root/"escape.gltf");},"escaped glTF URI refused before parser adoption");
  auto native=capture_native_source(root/"asset.obj");auto obj=import_glb(*native.canonical_glb);
  check(obj.primitives.size()==1 && obj.primitives[0].mesh.positions.size()==3,"native OBJ polygon converted in C++ worker module");
  check(obj.primitives[0].normals_authored && obj.primitives[0].mesh.normals[0].z==1,"native OBJ missing normal flat policy explicit in canonical adapter");
  check(native.original->format==ImportSourceFormat::Obj && native.original->root.bytes!=native.canonical_glb && !native.diagnostics.empty(),"unitless OBJ assumed metre choice diagnosed and raw exact");
  options.units=ImportUnits::Millimetres;auto metric=capture_native_source(root/"asset.obj",options);auto metric_asset=import_glb(*metric.canonical_glb);
  bool scaled=false;for(const auto &n:metric_asset.nodes)if(n.mesh>=0){const auto &p=metric_asset.primitives[metric_asset.meshes[n.mesh].primitives[0]].mesh.positions[1];scaled|=std::abs(n.world[0]*p.x+n.world[4]*p.y+n.world[8]*p.z+n.world[12]-.001f)<1e-9;}
  check(scaled,"explicit OBJ millimetres produce exact physical coordinates once");
  write(root/"material.mtl","newmtl Red\nKd 1 0 0\n");write(root/"material.obj","mtllib material.mtl\no material\nv 0 0 0\nv 1 0 0\nv 0 1 0\nusemtl Red\nf 1 2 3\n");
  auto material=capture_native_source(root/"material.obj");auto ma=import_glb(*material.canonical_glb);
  check(material.original->resources.size()==1 && material.original->resources[0].name=="material.mtl","OBJ MTL captured through confined native callback");
  check(ma.materials.at(ma.primitives[0].material).color[0]==1&&ma.materials.at(ma.primitives[0].material).color[1]==0,"native OBJ material factor conversion");
  fs::create_directories(root/"materials");fs::create_directories(root/"maps");
  Image native_color{2,2,{255,0,0,255,255,0,0,255,255,0,0,255,255,0,0,255}};
  write(root/"maps"/"red.png",native_color.png());
  write(root/"materials"/"nested.mtl","newmtl Painted\nKd 1 1 1\nmap_Kd ../maps/red.png\n");
  write(root/"textured.obj","mtllib materials/nested.mtl\no textured\nv 0 0 0\nv 1 0 0\nv 0 1 0\nvt 0 0\nvt 1 0\nvt 0 1\nusemtl Painted\nf 1/1 2/2 3/3\n");
  auto textured=capture_native_source(root/"textured.obj");auto ta=import_glb(*textured.canonical_glb);
  check(textured.original->resources.size()==2 && ta.images.size()==1 && ta.materials.at(ta.primitives[0].material).color_texture>=0,
      "nested OBJ MTL texture relative paths captured and embedded without filesystem reread");
  auto textured_scene=prepare_authoring_import(Scene{},root/"textured.obj",{64,{},{}});
  auto textured_restart=Scene::decode(textured_scene.scene.encode());
  check(textured_restart.object(textured_scene.objects[0]).appearance->decoded_images->at(0)->rgba==native_color.rgba,
      "textured OBJ native painting source and raw bundle survive restart");
  write(root/"second.mtl","newmtl Second\nKd 0 1 0\n");
  write(root/"multi.obj","mtllib materials/nested.mtl second.mtl\no multi\nv 0 0 0\nv 1 0 0\nv 0 1 0\nvt 0 0\nvt 1 0\nvt 0 1\nusemtl Painted\nf 1/1 2/2 3/3\nusemtl Second\nf 1/1 2/2 3/3\n");
  auto multi=capture_native_source(root/"multi.obj");auto multiple=import_glb(*multi.canonical_glb);
  check(multi.original->resources.size()==3 && multiple.primitives.size()==2,"all OBJ mtllib files captured with their distinct material directories");
  const std::string slot_mesh=R"OBJ(mtllib materials/nested.mtl second.mtl
o Panel
v -.15 -.08 0
v 0 -.08 0
v .15 -.08 0
v -.15 .08 0
v 0 .08 0
v .15 .08 0
vt 0 0
vt 1 0
vt 1 1
vt 0 1
usemtl Painted
f 1/1 2/2 5/3 4/4
usemtl Second
f 2/1 3/2 6/3 5/4
)OBJ";
  write(root/"material-slots.obj",slot_mesh);
  check_native_material_slots(root/"material-slots.obj",ImportSourceFormat::Obj,&native_color);
  const Image native_normal{2,2,{143,124,250,255,162,110,249,255,139,145,250,255,160,168,239,255}};
  write(root/"maps"/"normal.png",native_normal.png());
  write(root/"materials"/"normal.mtl","newmtl Painted\nKd 1 1 1\nmap_Kd ../maps/red.png\nnorm ../maps/normal.png\n");
  auto normal_slots=slot_mesh;
  normal_slots.replace(normal_slots.find("nested.mtl"),std::string("nested.mtl").size(),"normal.mtl");
  write(root/"normal-slots.obj",normal_slots);
  check_native_material_slots(root/"normal-slots.obj",ImportSourceFormat::Obj,&native_color,&native_normal);
  auto millimetre_options=ImportAuthoringOptions{64,{},{}};millimetre_options.choices.units=ImportUnits::Millimetres;
  std::string metres_obj="o metre\nv 0 0 0\nv 1000 0 0\nv 0 1000 0\nf 1 2 3\n";write(root/"metres.obj",metres_obj);
  auto metre_scene=prepare_authoring_import(Scene{},root/"metres.obj",millimetre_options);
  const auto &metre_object=metre_scene.scene.object(metre_scene.objects[0]);auto local=metre_object.painted->mesh().positions[1];
  auto world=metre_scene.scene.world_matrix(metre_object.id);auto coordinate=world.point({local.x,local.y,local.z});Vec3 physical{float(coordinate[0]),float(coordinate[1]),float(coordinate[2])};
  check(std::abs(physical.x-1)<1e-6 && local.x==1 && metre_object.appearance->source_receipt->options.units==ImportUnits::Millimetres,
      "1000mm OBJ adopts metre-local geometry without false 100m raw-coordinate refusal");
  write(root/"quad.obj","o quad\nv 0 0 0\nv 1 0 0\nv 1 1 0\nv 0 1 0\nf 1 2 3 4\n");
  auto quad=import_glb(*capture_native_source(root/"quad.obj").canonical_glb);
  auto metadata=nlohmann::json::parse(quad.primitives[0].extras_json);const auto &polygons=metadata.at("dome_source_polygons");
  check(metadata.at("dome_source_polygons_version")==1 && polygons.size()==1 && polygons[0].at("vertices").size()==4 && polygons[0].at("triangle_count")==2,
      "original OBJ N-gon identity and ordered corner loop retained across triangulation");
  std::set<uint32_t> original_control_points;for(auto vertex:polygons[0].at("vertices"))original_control_points.insert(metadata.at("dome_source_vertices").at(vertex.get<size_t>()).get<uint32_t>());
  check(original_control_points==std::set<uint32_t>{0,1,2,3} && metadata.at("dome_source_corners").size()==6,
      "N-gon canonical corner witnesses retain original control-point identities");
  ImportLimits work;work.max_metadata_visits=15;bool bounded_face=false;
  try{capture_native_source(root/"quad.obj",{},work);}catch(const std::length_error &error){bounded_face=std::string_view(error.what()).find("triangulation exceeds bounded work")!=std::string_view::npos;}
  check(bounded_face,"native concave-polygon triangulation reserves quadratic work before entering uncancellable C helper");
  ImportOptions without_materials;without_materials.materials=false;
  auto retained_textures=capture_native_source(root/"textured.obj",without_materials);auto no_material=import_glb(*retained_textures.canonical_glb);
  check(no_material.images.empty()&&retained_textures.original->resources.size()==2&&retained_textures.original->resources[1].bytes->size()==native_color.png().size(),
      "explicit material omission still retains exact original MTL and texture resources");
  auto authored=prepare_authoring_import(Scene{},root/"scene.gltf",{64,{},{}});
  auto scene_json=authored.scene.encode();check(scene_json.at("version")==11,"converted original-source receipt selects Scene11");
  auto restored=Scene::decode(scene_json);const auto &appearance=*restored.object(authored.objects.front()).appearance;
  check(appearance.source_receipt && appearance.source_receipt->root.bytes &&
      std::string(appearance.source_receipt->root.bytes->begin(),appearance.source_receipt->root.bytes->end())==original_json,
      "Scene11 restart preserves exact glTF JSON separately from canonical authority");
  check(appearance.source_receipt->resources[0].bytes->size()==binary.size() && *appearance.original_bytes==*converted.canonical_glb,
      "Scene11 restart retains canonical and binary resource identities");
  auto down=scene_json;down["version"]=10;refuses([&]{Scene::decode(down);},"older Scene versions reject raw-source receipts");
  auto native_authored=prepare_authoring_import(Scene{},root/"asset.obj",{64,{},{}});
  auto native_restored=Scene::decode(native_authored.scene.encode());
  check(native_restored.object(native_authored.objects[0]).appearance->source_receipt->format==ImportSourceFormat::Obj,
      "actual native OBJ authoring and save restart retain original format");
  // Authored fixture, no external FBX SDK or fixture runtime dependency.
  write(root/"triangle.fbx",R"FBX(; FBX 7.4.0 project file
FBXHeaderExtension: { FBXHeaderVersion: 1003
 FBXVersion: 7400
}
GlobalSettings: {
 Version: 1000
 Properties70: {
  P: "UpAxis", "int", "Integer", "",1
  P: "UpAxisSign", "int", "Integer", "",1
  P: "FrontAxis", "int", "Integer", "",2
  P: "FrontAxisSign", "int", "Integer", "",1
  P: "CoordAxis", "int", "Integer", "",0
  P: "CoordAxisSign", "int", "Integer", "",1
  P: "UnitScaleFactor", "double", "Number", "",100
 }
}
Objects: {
 Geometry: 10, "Geometry::Triangle", "Mesh" {
  Vertices: *9 { a: 0,0,0,1,0,0,0,1,0 }
  PolygonVertexIndex: *3 { a: 0,1,-3 }
 }
 Model: 20, "Model::Parent", "Null" { Version: 232 }
 Model: 21, "Model::One", "Mesh" { Version: 232 }
 Model: 22, "Model::Two", "Mesh" {
  Version: 232
  Properties70: { P: "Lcl Translation", "Lcl Translation", "", "A",2,0,0 }
 }
}
Connections: {
 C: "OO",20,0
 C: "OO",21,20
 C: "OO",22,20
 C: "OO",10,21
 C: "OO",10,22
}
)FBX");
  auto fbx=capture_native_source(root/"triangle.fbx");auto fa=import_glb(*fbx.canonical_glb);
  check(fbx.original->format==ImportSourceFormat::Fbx && fa.meshes.size()==1 && fa.nodes.size()==4,
      "native ASCII FBX retains parent hierarchy and mesh instances");
  size_t attached=0;bool translated=false;for(const auto &n:fa.nodes){attached+=n.mesh>=0;translated|=std::abs(n.world[12]-2)<1e-6;}
  check(attached==2 && translated && fa.primitives[0].mesh.positions[1].x==1,"FBX authored metre units and translated instance retained");
  auto fbx_authoring=prepare_authoring_import(Scene{},root/"triangle.fbx",{64,{},{}});
  check(fbx_authoring.objects.size()==2 && Scene::decode(fbx_authoring.scene.encode()).objects().size()==3,
      "actual native FBX detached authoring/save restart");
  if(argc>2){auto binary_source=capture_native_source(argv[2]);auto ba=import_glb(*binary_source.canonical_glb);
    check(!ba.primitives.empty() && binary_source.original->format==ImportSourceFormat::Fbx,"pinned upstream binary FBX smoke conversion");}
  options={};options.units=ImportUnits::Centimetres;
  auto centimetres=import_glb(*capture_native_source(root/"triangle.fbx",options).canonical_glb);
  bool translated_cm=false;for(const auto &n:centimetres.nodes)translated_cm|=std::abs(n.world[12]-.02f)<1e-7;
  check(translated_cm,"explicit FBX centimetre unit override applies to hierarchy once");
  options={};options.axes=ImportAxes::ZUp;
  auto zup=import_glb(*capture_native_source(root/"triangle.fbx",options).canonical_glb);
  bool rotated=false;for(const auto &n:zup.nodes)if(n.mesh>=0)rotated|=std::abs(n.world[6]+1)<1e-6&&std::abs(n.world[9]-1)<1e-6;
  check(rotated,"explicit FBX Z-up override rotates source axes without changing raw geometry");
  write(root/"fold.obj","o fold\nv 0 0 0\nv 1 0 0\nv 0 1 0\nv 0 0 1\nf 1 2 3\nf 1 4 2\n");
  options={};options.normals=ImportNormals::GenerateSmooth;
  auto smooth=import_glb(*capture_native_source(root/"fold.obj",options).canonical_glb);
  auto normal=smooth.primitives[0].mesh.normals[0];
  check(std::abs(normal.y-std::sqrt(.5f))<1e-6&&std::abs(normal.z-std::sqrt(.5f))<1e-6,"explicit smooth normal option area-weights shared original control points");
  std::string authored_cm(fbx.original->root.bytes->begin(),fbx.original->root.bytes->end());
  auto replace_once=[](std::string &value,std::string_view from,std::string_view to){auto at=value.find(from);if(at==value.npos)throw std::runtime_error("Native unit/axes fixture source not found");value.replace(at,from.size(),to);};
  auto slots_fbx=authored_cm.substr(0,authored_cm.find("Objects:"));
  slots_fbx+=R"FBX(Objects: {
 Geometry: 10, "Geometry::Panel", "Mesh" {
  Vertices: *18 { a: -.15,-.08,0,0,-.08,0,.15,-.08,0,-.15,.08,0,0,.08,0,.15,.08,0 }
  PolygonVertexIndex: *8 { a: 0,1,4,-4,1,2,5,-5 }
  LayerElementMaterial: 0 {
   Version: 101
   Name: ""
   MappingInformationType: "ByPolygon"
   ReferenceInformationType: "IndexToDirect"
   Materials: *2 { a: 0,1 }
  }
  Layer: 0 {
   Version: 100
   LayerElement: {
    Type: "LayerElementMaterial"
    TypedIndex: 0
   }
  }
 }
 Model: 21, "Model::Panel", "Mesh" { Version: 232 }
 Material: 41, "Material::Painted", "" {
  Version: 102
  ShadingModel: "lambert"
  Properties70: { P: "DiffuseColor", "Color", "", "A",1,0,0 }
 }
 Material: 42, "Material::Second", "" {
  Version: 102
  ShadingModel: "lambert"
  Properties70: { P: "DiffuseColor", "Color", "", "A",0,1,0 }
 }
}
Connections: {
 C: "OO",21,0
 C: "OO",10,21
 C: "OO",41,21
 C: "OO",42,21
}
)FBX";
  write(root/"material-slots.fbx",slots_fbx);
  check_native_material_slots(root/"material-slots.fbx",ImportSourceFormat::Fbx,nullptr);
  replace_once(authored_cm,"UnitScaleFactor\", \"double\", \"Number\", \"\",100","UnitScaleFactor\", \"double\", \"Number\", \"\",1");
  replace_once(authored_cm,"a: 0,0,0,1,0,0,0,1,0","a: 0,0,0,200,0,0,0,200,0");
  replace_once(authored_cm,"UpAxis\", \"int\", \"Integer\", \"\",1","UpAxis\", \"int\", \"Integer\", \"\",2");
  replace_once(authored_cm,"FrontAxis\", \"int\", \"Integer\", \"\",2","FrontAxis\", \"int\", \"Integer\", \"\",1");
  replace_once(authored_cm,"FrontAxisSign\", \"int\", \"Integer\", \"\",1","FrontAxisSign\", \"int\", \"Integer\", \"\",-1");
  write(root/"authored-cm-zup.fbx",authored_cm);auto physical_scene=prepare_authoring_import(Scene{},root/"authored-cm-zup.fbx",{64,{},{}});
  const auto &physical_object=physical_scene.scene.object(physical_scene.objects[0]);const auto &physical_mesh=physical_object.painted->mesh();
  auto point0=physical_mesh.positions[physical_mesh.indices[2]];auto coordinate_world=physical_scene.scene.world_matrix(physical_object.id).point({point0.x,point0.y,point0.z});Vec3 physical_world{float(coordinate_world[0]),float(coordinate_world[1]),float(coordinate_world[2])};
  check(std::abs(physical_world.z+2)<1e-5&&std::abs(physical_world.y)<1e-5&&physical_object.appearance->source_receipt->options.units==ImportUnits::FromFile,
      "authored FBX centimetres and Z-up convert to metre-local native coordinates without overrides");
  // Standard native JPEG decode, bounded output and strict truncated-input error.
  jpeg_compress_struct encoder{};jpeg_error_mgr errors{};encoder.err=jpeg_std_error(&errors);jpeg_create_compress(&encoder);
  unsigned char *jpeg_bytes=nullptr;unsigned long jpeg_size=0;jpeg_mem_dest(&encoder,&jpeg_bytes,&jpeg_size);
  encoder.image_width=2;encoder.image_height=1;encoder.input_components=3;encoder.in_color_space=JCS_RGB;
  jpeg_set_defaults(&encoder);jpeg_set_quality(&encoder,100,TRUE);jpeg_start_compress(&encoder,TRUE);
  unsigned char row_bytes[]={220,40,10,220,40,10};JSAMPROW row=row_bytes;jpeg_write_scanlines(&encoder,&row,1);jpeg_finish_compress(&encoder);jpeg_destroy_compress(&encoder);
  ImportedImage ji;ji.mime_type="image/jpeg";ji.bytes.assign(jpeg_bytes,jpeg_bytes+jpeg_size);std::free(jpeg_bytes);
  auto image=decode_import_image(ji);
  check(image.width==2 && image.height==1 && image.rgba[3]==255 && std::abs(int(image.rgba[0])-220)<=2 && std::abs(int(image.rgba[1])-40)<=2,
      "native standard JPEG RGB/opaque decode within codec quantization");
  refuses([&]{decode_import_image(ji,1);},"JPEG pixel quota checked before image allocation");
  auto jpeg_fixture=fixture;auto image_at=jpeg_fixture.bin.size();
  while(image_at%4){jpeg_fixture.bin.push_back(0);++image_at;}
  jpeg_fixture.bin.insert(jpeg_fixture.bin.end(),ji.bytes.begin(),ji.bytes.end());
  auto jpeg_view=jpeg_fixture.j["bufferViews"].size();jpeg_fixture.j["bufferViews"].push_back({{"buffer",0},{"byteOffset",image_at},{"byteLength",ji.bytes.size()}});
  jpeg_fixture.j["images"][0]["bufferView"]=jpeg_view;jpeg_fixture.j["images"][0]["mimeType"]="image/jpeg";
  jpeg_fixture.save(root/"jpeg.glb");auto jpeg_scene=prepare_authoring_import(Scene{},root/"jpeg.glb",{64,{},{}});
  auto jpeg_saved=Scene::decode(jpeg_scene.scene.encode());const auto &jpeg_appearance=*jpeg_saved.object(jpeg_scene.objects[0]).appearance;
  check(jpeg_appearance.asset->images[0].bytes==ji.bytes && jpeg_appearance.decoded_images->at(0)->rgba==image.rgba,
      "actual JPEG glTF authoring/save restart retains encoded and decoded texture");
  refuses([&]{decode_import_image(ji,64*1024*1024,[]{return true;});},"JPEG cancellation refuses before output publication");
  ji.bytes.resize(ji.bytes.size()/2);refuses([&]{decode_import_image(ji);},"truncated JPEG refuses without publishing partial image");
  // A concurrent in-place write is distinguished from an atomic name replace:
  // the stable descriptor may retain an old inode, but mixed bytes are rejected.
  write(root/"changing.obj",std::string(200000,'a'));size_t callbacks=0;ImportLimits changing;
  changing.cancelled=[&]{if(++callbacks==4)write(root/"changing.obj",std::string(200000,'b'));return false;};
  refuses([&]{ImportSourceCapture capture_changed(root/"changing.obj",{},changing);},"in-place source mutation during capture refuses atomic import");
  std::cout<<checks<<" source capture checks passed\n";return 0;
}catch(const std::exception&e){std::cerr<<"FAIL "<<e.what()<<'\n';return 1;}}
