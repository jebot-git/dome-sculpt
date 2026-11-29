// SPDX-License-Identifier: GPL-3.0-or-later
#include "mirror-host-allocation-fault.hpp"
namespace allocation=mirror_failure;
#include "atlas-detail.hpp"
#include "key-mirror-refinement.hpp"
#include "bake-cage.hpp"
#include "cgltf.h"
#include "current-colors.hpp"
#include "dome/bake-recipe.hpp"
#include "dome/document.hpp"
#include "dome/material-bindings.hpp"
#include "dome/material-visibility.hpp"
#include "dome/native-scene-append.hpp"
#include "dome/retopo-authoring.hpp"
#include "dome/rig-edit.hpp"
#include "dome/rig-rest.hpp"
#include "dome/skin-authoring.hpp"
#include "dome/source-uv-bake.hpp"
#include "dome/tangents.hpp"
#include "import-authoring-fixtures.hpp"
#include "import-skin-fixtures.hpp"
#include "source-rigid-pose.hpp"
#include "affine-interaction.hpp"
#include "affine-surface.hpp"
#include "polygon-conversion.hpp"
#include "polygon-surface-transfer.hpp"
#include "source-bake-normal.hpp"
#include "source4-baked.hpp"
#include "texture-set-resample.hpp"
#include "normal-frame-runtime.hpp"
#include "emission-export.hpp"
#include "emission-paint-access.hpp"
#include "paint-emission-sample.hpp"
#include "paint-overlay-packet.hpp"
#include "source-rest-scene.hpp"
#include "source-skin-world.hpp"
#include "dome/weight-authoring.hpp"
#include <nlohmann/json.hpp>
#include <png.h>
#include <cmath>
#include <iostream>
#include <numeric>
#include <ranges>
#include <set>
using namespace dome;
using namespace dome::detail;
namespace {
size_t checks = 0;
void check(bool b, const char *m) {
  if (!b)
    throw std::runtime_error(m);
  ++checks;
  std::cout << "PASS " << m << std::endl;
}
bool same_positions(const std::vector<Vec3> &a, const std::vector<Vec3> &b) {
  if (a.size() != b.size())
    return false;
  for (size_t i = 0; i < a.size(); ++i)
    if (a[i].x != b[i].x || a[i].y != b[i].y || a[i].z != b[i].z)
      return false;
  return true;
}
bool refuses(auto f, std::string_view diagnostic) {
  try {
    f();
    return false;
  } catch (const std::exception &e) {
    std::cout << "REFUSAL " << e.what() << std::endl;
    return std::string_view(e.what()).find(diagnostic) != std::string_view::npos;
  }
}
std::shared_ptr<const Mesh> square() {
  Mesh m;
  m.positions = {{-.5f, -.5f, 0}, {.5f, -.5f, 0}, {.5f, .5f, 0}, {-.5f, .5f, 0}};
  m.normals.assign(4, {0, 0, 1});
  m.uv = {{{0, 0}}, {{1, 0}}, {{1, 1}}, {{0, 1}}};
  m.indices = {0, 1, 2, 0, 2, 3};
  return std::make_shared<const Mesh>(std::move(m));
}
Vec3 reflect(Vec3 p) { return {-p.x, p.y, p.z}; }
Vec3 at(const Mesh &m, const MirrorSurfacePoint &s) {
  Vec3 p;
  for (size_t k = 0; k < 3; ++k)
    p += m.positions[m.indices[s.triangle * 3 + k]] * float(s.barycentric[k]);
  return p;
}
bool same(const KeyMirrorRefinement &a, const KeyMirrorRefinement &b) {
  if (a.source != b.source || a.opposite != b.opposite || a.corners.size() != b.corners.size() ||
      a.maximum_rest_error != b.maximum_rest_error || a.work_units != b.work_units ||
      a.plane_offset != b.plane_offset)
    return false;
  for (size_t c = 0; c < a.corners.size(); ++c) {
    const auto &x = a.corners[c];
    const auto &y = b.corners[c];
    if (x.position.x != y.position.x || x.position.y != y.position.y ||
        x.position.z != y.position.z || x.current.triangle != y.current.triangle ||
        x.current.barycentric != y.current.barycentric ||
        x.reflected.triangle != y.reflected.triangle ||
        x.reflected.barycentric != y.reflected.barycentric)
      return false;
  }
  return true;
}
// Independent physical piecewise-linear field, not a runtime correspondence.
double field(double x, double y) {
  const double u = x + .5, v = y + .5;
  return v <= u ? .04 * (u - v) - .06 * v : -.06 * u + .09 * (v - u);
}
double slide(double x,double y){
  const double u=x+.5,v=y+.5;
  return v<=u?.125*(u-v):-.0625*(v-u);
}
double sampled(const MirrorSurfacePoint &p) {
  constexpr double z[] = {0, .04, -.06, 0, -.06, .09};
  double sum = 0;
  for (size_t k = 0; k < 3; ++k)
    sum += z[p.triangle * 3 + k] * p.barycentric[k];
  return sum;
}

Scene native_fixture(bool split_edge=false,bool planar_key=false){
  Scene scene;
  const auto id=scene.active().id;
  auto mesh=*square();
  if(split_edge){
    const auto original=mesh;
    mesh={};
    for(auto v:original.indices){
      mesh.indices.push_back(uint32_t(mesh.positions.size()));
      mesh.positions.push_back(original.positions[v]);
      mesh.normals.push_back(original.normals[v]);
      mesh.uv.push_back(original.uv[v]);
    }
  }
  mesh.uv_pins.resize(mesh.positions.size());
  mesh.uv_pins[0]=1;
  mesh.uv_seams={1,0,0,0,0,0};
  auto &object=scene.active();
  object.mesh_active=true;
  object.painted=std::make_shared<PaintedMesh>(mesh,64);
  Brush brush;brush.from=brush.to={-.12f,-.03f,0};brush.normal={0,0,1};brush.radius=.24f;
  PaintSettings ink;ink.color={.12f,.6f,.35f,.8f};
  object.painted->begin_stroke();object.painted->stamp(brush,ink);object.painted->end_stroke();
  object.painted->add_layer("Hidden original");
  brush.from=brush.to={.22f,.07f,0};ink.color={.8f,.15f,.1f,1};
  object.painted->begin_stroke();object.painted->stamp(brush,ink);object.painted->end_stroke();
  object.painted->layer_properties("Hidden original",false,.4f);
  ShapeKeyEdit edit;edit.name=planar_key?"Asymmetric slide":"Asymmetric fold";
  author_shapekey(scene,id,edit);
  edit.action=ShapeKeyAction::Replace;edit.positions=mesh.positions;
  for(auto &p:edit.positions){
    if(planar_key)p.x+=float(slide(p.x,p.y));
    else p.z=float(field(p.x,p.y));
  }
  author_shapekey(scene,id,edit);
  auto deformation=*scene.active().deformation;deformation.morph_weights={.25f};
  scene.set_deformation(id,std::move(deformation));
  return scene;
}

enum class BakeDependency { Projection, Cage, Matching };

Vec3 cage_point(Vec3 p){
  return {p.x+.025f*(p.y+.5f),p.y+.015f*p.x,.31f+.043f*p.x+.022f*p.y};
}

Scene baked_fixture(bool masked=false,BakeDependency dependency=BakeDependency::Projection){
  auto scene=native_fixture(false,true);
  const auto target=scene.active().id;
  ObjectBakeSettings settings;
  settings.front_mm=320;settings.back_mm=160;settings.ao_distance_mm=85;
  settings.ao_samples=4;settings.padding=2;
  if(dependency==BakeDependency::Cage){
    settings.cage_object=scene.add("Ordered Bake cage",Volume{});
    settings.front_mm=450;
    auto cages=*square();
    for(auto &p:cages.positions)p=cage_point(p);
    auto &cage=scene.object(settings.cage_object);
    cage.painted=std::make_shared<PaintedMesh>(std::move(cages),64);
    cage.mesh_active=true;cage.visible=false;
  }
  if(dependency==BakeDependency::Matching){
    settings.corresponding_topology=true;
    settings.ao_samples=0;
  }
  if(masked){
    const auto &paint=scene.object(target).painted;
    paint->add_layer("Bake protection");
    settings.mask_layer=paint->active_layer();
    PaintSettings protection;protection.channel=PaintChannel::Mask;protection.mask=0;
    Brush brush;brush.from=brush.to={.18f,-.17f,0};brush.normal={0,0,1};brush.radius=.28f;
    paint->begin_stroke();paint->stamp(brush,protection);paint->end_stroke();
  }
  const auto donor=scene.add("Sloped material donor",Volume{});
  auto surface=*square();
  for(auto &p:surface.positions){
    if(dependency!=BakeDependency::Matching){p.x*=1.3f;p.y*=1.3f;}
    p.z=.12f+.21f*p.x-.12f*p.y;
  }
  surface.normals.assign(surface.positions.size(),normalized(Vec3{-.21f,.12f,1}));
  auto &high=scene.object(donor);
  high.mesh_active=true;high.painted=std::make_shared<PaintedMesh>(std::move(surface),64);
  high.material.color={.27f,.43f,.66f,1};high.material.metallic=.31f;high.material.roughness=.52f;
  high.material.emissive=masked?std::array<float,3>{2.5f,.125f,.75f}:std::array<float,3>{.3f,.1f,.2f};
  scene.select(target);
  RigEdit preview;preview.morph=MorphWeightEdit{0,0};
  edit_rig(scene,target,preview);
  const auto report=bake_object(scene,donor,settings);
  preview.morph->weight=.25f;
  edit_rig(scene,target,preview);
  scene.object(donor).visible=false;
  const auto bake=scene.active().painted->baked();
  if(!report.canonical_captured)throw std::runtime_error("Fixture Bake could not capture the original tangent frame");
  if(!bake||bake->maps.normal.rgba.empty()||!report.projected||report.missed||
     (masked&&(!report.protected_texels||!bake->emission_field)))
    throw std::runtime_error("Fixture needs an actual canonical normal Bake and its material coverage");
  return scene;
}

const nlohmann::json &paint_fields(const nlohmann::json &encoded){
  return encoded.contains("payload")?encoded.at("payload"):encoded;
}

void check_bake(const Scene &before,const Scene &after){
  const auto &a=before.active(), &b=after.active();
  const auto prior=a.painted->encode(),current=b.painted->encode();
  const auto in=a.painted->baked(),out=b.painted->baked();
  check(in&&out&&paint_fields(prior).at("baked")==paint_fields(current).at("baked")&&
        out->coverage==in->coverage&&bool(out->emission_field)==bool(in->emission_field),
        "Canonical normals, material channels and native Bake coverage survive exactly");
  if(!a.bake_recipe||!b.bake_recipe)throw std::runtime_error("Missing fixture Bake recipe");
  auto recipe_before=a.bake_recipe->encode(),recipe_after=b.bake_recipe->encode();
  for(auto &recipe:{&recipe_before,&recipe_after}){
    recipe->erase("version");
    recipe->erase("refinement");
  }
  check(recipe_before==recipe_after,
        "The named donor, mask and saved Bake settings stay attached to the refined mesh");
  const auto original=a.painted->preview(a.material),refined=b.painted->preview(b.material);
  check(original->color.rgba==refined->color.rgba&&original->metal_rough.rgba==refined->metal_rough.rgba&&
        original->normal.rgba==refined->normal.rgba&&original->emission.rgba==refined->emission.rgba&&
        original->baked_normal.rgba==refined->baked_normal.rgba&&
        original->baked_coverage.rgba==refined->baked_coverage.rgba,
        "The composed Bake and editable paint keep identical visible pixels across material roles");
  if(out->emission_field){
    bool equal=true;
    for(size_t i=0;i<out->coverage.size();++i){
      const auto a=in->emission_field->texel(i),b=out->emission_field->texel(i);
      equal&=a.legacy==b.legacy&&a.absolute==b.absolute&&a.coverage==b.coverage;
    }
    check(equal,"Masked high-dynamic-range Bake retains independent FLOAT radiance and coverage");
  }
  const auto canonical=b.material_bindings->normal_frames->canonical;
  check(canonical&&canonical->transport==NormalFrameTransport::CanonicalMikk&&
        canonical->tangents.size()==b.painted->mesh().indices.size()&&
        std::ranges::all_of(canonical->tangents,[](const auto &t){return t==Tangent{1,0,0,1};}),
        "Refined corners retain the captured bake tangent directions and handedness");
}

Scene rigged_fixture(bool split_edge=false){
  auto scene=native_fixture(split_edge);
  const auto id=scene.active().id;
  auto rig=*scene.active().deformation;
  rig.skeleton=Skeleton{{{"hips",-1,{},.5f},{"spine",0,{},.4f},{"detail",1,{},.2f}}};
  rig.skeleton->bones[1].rest.translation={.16f,.28f,0};
  rig.skeleton->bones[2].rest.translation={.12f,.21f,0};
  rig.humanoid=HumanoidMapping{{{"hips",0},{"spine",1}}};
  const auto &roles=human_roles();
  for(const auto &role:roles){
    if(rig.humanoid->joints.contains(role.name))continue;
    const auto parent=rig.humanoid->joints.at(role.parent);
    rig.humanoid->joints.emplace(role.name,uint32_t(rig.skeleton->bones.size()));
    rig.skeleton->bones.push_back({role.name,int(parent),{},.08f,false});
    rig.skeleton->bones.back().rest.translation={0,.08f,0};
  }
  rig.skeleton->inverse_bind_override=rig.skeleton->inverse_bind();
  rig.landmarks=HumanLandmarks{{{"hips",{0,0,0}},{"spine",{.16f,.28f,0}}}};
  rig.expressions=AvatarExpressions{{{"aa",{{"Asymmetric fold",.8f}}}}};
  scene.set_deformation(id,std::move(rig));
  SkinAuthoringOptions bind;bind.reference=id;bind.seed_distance=2;
  if(!author_skin(scene,id,bind)||!scene.active().rig_source)
    throw std::runtime_error("Fixture needs a native binding transaction and its first source");
  rig=*scene.active().deformation;
  // One tiny authored influence and one unsorted row detect normalization or
  // reordering of exact old corners. The thirds vary across both diagonals.
  rig.skin->vertices={{{1,.125f},{0,.875f}},{{0,.25f},{1,.75f}},
                      {{0,.625f},{1,.375f}},{{0,.5f},{1,.49999976f},{2,0x1p-22f}}};
  if(split_edge)rig.skin->vertices={{{0,1}},{{0,1}},{{0,1}},{{1,1}},{{1,1}},{{1,1}}};
  for(const auto &bone:rig.skeleton->bones)rig.pose.push_back(bone.rest);
  rig.pose[0].translation={.02f,.018f,.038f};
  rig.pose[1].full_local_matrix=RigMatrix{1,.02f,.02f,0,.1f,.98f,0,0,.015f,0,1,0,.16f,.27f,.025f,1};
  scene.set_deformation(id,std::move(rig));
  return scene;
}

std::array<double,3> expected_weights(Vec3 p){
  const double u=p.x+.5, v=p.y+.5;
  if(v<=u)return {.875*(1-u)+.25*(u-v)+.625*v,.125*(1-u)+.75*(u-v)+.375*v,0.};
  return {.875*(1-v)+.625*u+.5*(v-u),.125*(1-v)+.375*u+.49999976*(v-u),0x1p-22*(v-u)};
}

void check_skin(const Scene &before,const Scene &after){
  const auto &a=before.active(),&b=after.active();
  const auto &original=a.painted->mesh(),&mesh=b.painted->mesh();
  auto prior=a.deformation->encode(original),now=b.deformation->encode(mesh);
  for(auto key:{"source","skin","morphs","morph_weights"}){prior.erase(key);now.erase(key);}
  check(prior==now&&bool(a.rig_source)&&bool(b.rig_source),
        "Rig hierarchy inverse binds affine pose humanoid landmarks and expressions are preserved");
  size_t at_original=0,new_tiny=0;
  for(size_t v=0;v<mesh.positions.size();++v){
    const auto p=mesh.positions[v];
    const auto &row=b.deformation->skin->vertices[v];
    const auto weights=expected_weights(p);
    std::array<float,3> actual{};
    for(const auto &entry:row)actual.at(entry.joint)=entry.weight;
    if(std::abs(actual[0]-weights[0])>8e-8||std::abs(actual[1]-weights[1])>8e-8||
       std::abs(actual[2]-weights[2])>1e-13)
      throw std::runtime_error("New skin row disagrees with the original triangle weight field");
    for(size_t old=0;old<original.positions.size();++old)if(length(p-original.positions[old])<1e-8f){
      if(a.deformation->skin->vertices[old]!=row)
        throw std::runtime_error("An original corner skin row changed during refinement");
      ++at_original;
    }
    if(std::abs(p.x)<.49f&&std::abs(p.y)<.49f&&actual[2]>0)++new_tiny;
  }
  check(at_original>=4&&new_tiny>0,"Original corner rows stay exact and new rows retain the unpruned joint field");
  auto restore_after=after,restore_before=before;
  restore_rig_source(restore_after,b.id,false);restore_rig_source(restore_before,a.id,false);
  check(restore_after.encode()==restore_before.encode(),"Original native rig Restore survives the topology transaction");
}

Vec3 gltf_point(const float *m,Vec3 p){
  return {m[0]*p.x+m[4]*p.y+m[8]*p.z+m[12],m[1]*p.x+m[5]*p.y+m[9]*p.z+m[13],
          m[2]*p.x+m[6]*p.y+m[10]*p.z+m[14]};
}

void check_skin_glb(const std::filesystem::path &file,const Scene &scene){
  cgltf_options options{};
  cgltf_data *raw=nullptr;
  check(cgltf_parse_file(&options,file.c_str(),&raw)==cgltf_result_success,"Independent cgltf reader opens the refined skinned GLB");
  const std::unique_ptr<cgltf_data,decltype(&cgltf_free)> model(raw,cgltf_free);
  check(cgltf_load_buffers(&options,raw,file.c_str())==cgltf_result_success&&cgltf_validate(raw)==cgltf_result_success,
        "Independent cgltf validation accepts the refined mesh skin and morph accessors");
  const auto &object=scene.active();
  const auto &rest=object.painted->mesh();
  const auto posed=object.deformation->preview(rest);
  size_t vertices=0;
  float maximum=0;
  const cgltf_skin *skin=nullptr;
  nlohmann::json humanoid;
  for(size_t n=0;n<raw->nodes_count;++n){
    const auto &node=raw->nodes[n];
    if(node.extras.data){
      const auto extras=nlohmann::json::parse(node.extras.data);
      if(extras.contains("domeSculptHumanoid"))humanoid=extras["domeSculptHumanoid"]["humanBones"];
    }
    if(!node.mesh)continue;
    if(!node.skin||node.skin->joints_count!=object.deformation->skeleton->bones.size()||
       !node.skin->inverse_bind_matrices||node.mesh->primitives_count!=1)
      throw std::runtime_error("Exported refined mesh lost its native rig");
    skin=node.skin;
    const auto &extras=node.mesh->extras;
    const auto text=std::string_view(raw->json,raw->json_size).substr(extras.start_offset,extras.end_offset-extras.start_offset);
    if(nlohmann::json::parse(text).at("domeSculptExpressions")!=object.deformation->expressions->encode())
      throw std::runtime_error("Exported refined mesh changed its expression binding");
    const auto &primitive=node.mesh->primitives[0];
    const auto *positions=cgltf_find_accessor(&primitive,cgltf_attribute_type_position,0);
    const auto *joints=cgltf_find_accessor(&primitive,cgltf_attribute_type_joints,0);
    const auto *weights=cgltf_find_accessor(&primitive,cgltf_attribute_type_weights,0);
    if(!positions||!joints||!weights||primitive.targets_count!=2||!primitive.indices||
       primitive.indices->count!=rest.indices.size())
      throw std::runtime_error("Exported refined mesh lost its topology skin or morph attributes");
    for(size_t v=0;v<positions->count;++v){
      float p[3],w[4];unsigned j[4];
      if(!cgltf_accessor_read_float(positions,v,p,3)||!cgltf_accessor_read_uint(joints,v,j,4)||
         !cgltf_accessor_read_float(weights,v,w,4))throw std::runtime_error("Cannot read refined vertex accessors");
      const Vec3 rest_point{p[0],p[1],p[2]};
      Vec3 local=rest_point,actual{};
      const auto expected_skin=expected_weights(rest_point);
      std::array<float,3> sampled_skin{};
      for(size_t t=0;t<primitive.targets_count;++t){
        const auto &target=primitive.targets[t];
        const auto end=target.attributes+target.attributes_count;
        const auto attribute=std::find_if(target.attributes,end,[](const cgltf_attribute &a){
          return a.type==cgltf_attribute_type_position;
        });
        if(attribute==end||!cgltf_accessor_read_float(attribute->data,v,p,3))
          throw std::runtime_error("Cannot read refined morph accessor");
        const auto expected_delta=field(t==0?rest_point.x:-rest_point.x,rest_point.y);
        if(std::abs(p[2]-expected_delta)>1e-7||p[0]!=0||p[1]!=0)
          throw std::runtime_error("Exported refined morph differs from its analytic field");
        const float value=node.weights_count>t?node.weights[t]:node.mesh->weights_count>t?node.mesh->weights[t]:0;
        local+=Vec3{p[0],p[1],p[2]}*value;
      }
      for(size_t i=0;i<4;++i)if(w[i]>0){
        float inverse[16],world[16];
        if(j[i]>=node.skin->joints_count||!cgltf_accessor_read_float(node.skin->inverse_bind_matrices,j[i],inverse,16))
          throw std::runtime_error("Cannot read refined inverse bind");
        sampled_skin.at(j[i])=w[i];
        cgltf_node_transform_world(node.skin->joints[j[i]],world);
        actual+=gltf_point(world,gltf_point(inverse,local))*w[i];
      }
      if(std::abs(sampled_skin[0]-expected_skin[0])>8e-8||std::abs(sampled_skin[1]-expected_skin[1])>8e-8||
         std::abs(sampled_skin[2]-expected_skin[2])>1e-13)
        throw std::runtime_error("Exported refined skin differs from the analytic weight field");
      auto matching=std::ranges::find_if(rest.positions,[&](Vec3 q){return length(q-rest_point)<1e-6f;});
      if(matching==rest.positions.end())throw std::runtime_error("Exported vertex has no matching refined rest point");
      const auto &posed_point=posed.positions[matching-rest.positions.begin()];
      const auto expected=scene.world_matrix(object.id).point({posed_point.x,posed_point.y,posed_point.z});
      maximum=std::max(maximum,length(actual-Vec3{float(expected[0]),float(expected[1]),float(expected[2])}));
      ++vertices;
    }
  }
  bool same_roles=skin&&humanoid.size()==object.deformation->humanoid->joints.size();
  for(const auto &[role,joint]:object.deformation->humanoid->joints)
    same_roles=same_roles&&humanoid.at(role).at("node")==skin->joints[joint]-raw->nodes;
  check(same_roles,"Independent GLB verifies humanoid joint identities and expression bindings");
  std::cout<<"GLB_SKINNED_REFINEMENT vertices="<<vertices<<" max_pose_error="<<maximum<<std::endl;
  check(vertices>4&&maximum<2e-6f,"Independent GLB skin and morph evaluation matches the refined native joint pose");
}

void check_smoothing(const Scene &scene){
  const auto &object=scene.active();
  const auto &rig=*object.deformation;
  const auto &mesh=object.painted->mesh();
  const auto posed=rig.preview(mesh);
  const auto at=std::ranges::find_if(mesh.positions,[](Vec3 p){return length(p)<1e-8f;});
  if(at==mesh.positions.end())throw std::runtime_error("Missing shared refined center");
  const auto center=uint32_t(at-mesh.positions.begin());
  std::set<uint32_t> ring;
  for(size_t c=0;c<mesh.indices.size();c+=3){
    const auto triangle=std::span(mesh.indices).subspan(c,3);
    if(std::ranges::find(triangle,center)!=triangle.end())ring.insert(triangle.begin(),triangle.end());
  }
  ring.erase(center);
  double average=0;
  for(const auto v:ring)average+=expected_weights(mesh.positions[v])[1];
  const WeightPaintSurface surface{object.id,&mesh,&*rig.skin,posed.positions};
  WeightBrush brush;brush.from=brush.to=posed.positions[center];brush.radius=.001f;
  brush.mode=WeightBrushMode::Smooth;brush.strength=1;brush.joint=1;
  const auto result=edit_weights(std::span(&surface,1),rig.skeleton->bones.size(),brush);
  const auto &row=result.surfaces.at(0).weights.vertices[center];
  const auto weight=std::ranges::find(row,1u,&Influence::joint);
  check(ring.size()>=4&&result.changed==1&&weight!=row.end()&&std::abs(weight->weight-average/ring.size())<1e-7,
        "A posed Smooth weight stroke uses neighbors across the refined triangle boundaries");
}

void check_authored(const Scene &before,const Scene &after){
  const auto &a=before.active(),&b=after.active();
  const auto &m=b.painted->mesh();
  const auto &keys=b.deformation->morphs->targets;
  check(m.indices.size()>a.painted->mesh().indices.size()&&keys.size()==2&&
        b.deformation->morph_weights==std::vector<float>({.25f,0}),
        "Native Mirror explicitly refines the topology and carries both key weights");
  const bool planar=keys[0].name=="Asymmetric slide";
  bool interpolated=false;
  for(size_t v=0;v<m.positions.size();++v){
    const auto p=m.positions[v];
    const auto evaluate=planar?slide:field;
    const auto original=float(evaluate(p.x,p.y)),mirrored=float(evaluate(-p.x,p.y));
    const auto expected=planar?Vec3{original,0,0}:Vec3{0,0,original};
    const auto reflection=planar?Vec3{-mirrored,0,0}:Vec3{0,0,mirrored};
    if(length(keys[0].delta[v]-expected)>1e-7||length(keys[1].delta[v]-reflection)>1e-7)
      throw std::runtime_error("Authored native key disagrees with the independent continuous-field oracle");
    interpolated|=std::abs(p.x)<.49f&&std::abs(p.y)<.49f;
  }
  check(interpolated,"Prior and mirrored keys preserve their physical fields at new interior vertices");
  const auto middle=[](Vec3 p){return std::abs(p.x)<1e-8f&&std::abs(p.y)<1e-8f;};
  const auto vertex=std::ranges::find_if(m.positions,middle);
  check(vertex!=m.positions.end()&&std::ranges::count_if(m.positions,middle)==1&&
        std::ranges::count(m.indices,uint32_t(vertex-m.positions.begin()))>=4,
        "A continuous original and reflected field shares the crossing vertex between triangles");
  check(paint_fields(a.painted->encode()).at("layers")==paint_fields(b.painted->encode()).at("layers")&&
        a.painted->preview(a.material)->color.rgba==b.painted->preview(b.material)->color.rgba,
        "Every hidden and visible paint layer and the composited UV pixels survive refinement");
  check(std::any_of(m.uv_pins.begin(),m.uv_pins.end(),[](auto pin){return pin;})&&
        std::any_of(m.uv_seams.begin(),m.uv_seams.end(),[](auto seam){return seam;}),
        "Explicit original UV pins and seams carry into the refined surface");
  auto restored=after;
  ShapeKeyEdit restore;restore.action=ShapeKeyAction::Restore;
  author_shapekey(restored,b.id,restore);
  check(restored.encode()==before.encode(),"Restore recovers the exact pre-refinement mesh, frame data and layers");
  if(a.deformation->skin)check_skin(before,after);
  if(a.painted->baked())check_bake(before,after);
}

void check_baked_glb(const std::filesystem::path &file,const SculptObject &object){
  cgltf_options options{};
  cgltf_data *raw=nullptr;
  check(cgltf_parse_file(&options,file.c_str(),&raw)==cgltf_result_success,"Independent reader opens the GLB of the baked refined mesh");
  const std::unique_ptr<cgltf_data,decltype(&cgltf_free)> model(raw,cgltf_free);
  if(cgltf_load_buffers(&options,raw,file.c_str())!=cgltf_result_success||cgltf_validate(raw)!=cgltf_result_success||
     raw->meshes_count!=1||raw->meshes[0].primitives_count!=1)
    throw std::runtime_error("Invalid refined baked GLB mesh or accessors");
  const auto &primitive=raw->meshes[0].primitives[0];
  const auto *material=primitive.material;
  const auto *tangent=cgltf_find_accessor(&primitive,cgltf_attribute_type_tangent,0);
  check(primitive.targets_count==2&&tangent&&material&&material->normal_texture.texture&&
        material->normal_texture.texture->image&&
        material->occlusion_texture.texture==material->pbr_metallic_roughness.metallic_roughness_texture.texture,
        "GLB retains both key targets, explicit baked tangents and the shared AO and material map");
  const auto *view=material->normal_texture.texture->image->buffer_view;
  if(!view||!view->buffer||!view->buffer->data)throw std::runtime_error("Baked GLB is missing its embedded normal map");
  png_image image{};image.version=PNG_IMAGE_VERSION;
  if(!png_image_begin_read_from_memory(&image,static_cast<const uint8_t*>(view->buffer->data)+view->offset,view->size))
    throw std::runtime_error("Independent PNG reader cannot read refined normal texture");
  image.format=PNG_FORMAT_RGBA;
  std::vector<uint8_t> bytes(PNG_IMAGE_SIZE(image));
  const bool read=png_image_finish_read(&image,nullptr,bytes.data(),0,nullptr);
  png_image_free(&image);
  check(read&&bytes==object.painted->composite(object.material)->baked_normal.rgba,
        "Independent PNG reader recovers the exact retained GLB normal texture");
}

void baked_workflow(const std::filesystem::path &out){
  std::filesystem::create_directories(out);
  ShapeKeyEdit edit;edit.action=ShapeKeyAction::Mirror;edit.mirror_frames=ShapeKeyMirrorFrames::RefinedSurface;
  edit.name="Reflected slide";
  for(const bool masked:{false,true}){
    const auto source=baked_fixture(masked);
    const auto id=source.active().id;
    auto direct=source;
    author_shapekey(direct,id,edit);
    check(source.active().painted->baked()==direct.active().painted->baked()&&
          source.active().bake_recipe==direct.active().bake_recipe,
          "Mirror shares the immutable native Bake map and recipe owners");
    check_authored(source,direct);
    Document document;document.replace(source);
    document.author_shape(edit);
    const auto file=out/(masked?"refined-masked.dsculpt":"refined-baked.dsculpt");
    document.save_async(file).get();
    check(document.wait_asset()&&document.wait_mesh()&&document.frame().state->error.empty()&&
          Scene::load(file).encode()==direct.encode()&&document.undo()&&document.copy_scene().encode()==source.encode()&&
          document.redo()&&document.copy_scene().encode()==direct.encode(),
          "Ordered Save and one Undo or Redo preserve the complete Bake and its refined topology");
    auto reopened=Scene::load(file);
    document.replace(reopened);
    const auto recipe=reopened.active().bake_recipe;
    check(document.wait_mesh()&&document.frame().state->bake_recipe&&
          document.frame().state->bake_recipe->encode()==recipe->encode()&&
          document.frame().state->bake_settings.mask_layer==recipe->settings.mask_layer&&
          document.frame().surface->ranges.front().canonical_frame,
          "Cold Open restores the saved Bake settings and publishes the canonical preview frame");
    if(!masked){
      const auto glb=out/"refined-baked.glb";
      document.export_asset(glb).get();
      check_baked_glb(glb,reopened.active());
    }
    RigEdit rest;rest.morph=MorphWeightEdit{0,0};
    edit_rig(reopened,id,rest);
    reopened.object(recipe->source.object).material.color={.6f,.15f,.26f,1};
    document.replace(reopened);
    document.bake_from_object(recipe->source.object,recipe->settings);
    const bool completed=document.wait_asset()&&document.wait_mesh()&&document.frame().state->error.empty();
    const auto rebaked=document.copy_scene();
    const auto previous=reopened.active().painted->baked(),updated=rebaked.active().painted->baked();
    check(completed&&previous&&updated&&rebaked.active().bake_recipe&&
          rebaked.active().painted->mesh().indices==reopened.active().painted->mesh().indices&&
          rebaked.active().bake_recipe->encode()==recipe->encode()&&
          previous->maps.color.rgba!=updated->maps.color.rgba&&previous->coverage==updated->coverage,
          "The saved projection recipe can bake again on the refined topology");
    source.save(out/(masked?"source-masked.dsculpt":"source-baked.dsculpt"));
  }
  auto legacy=baked_fixture();
  auto binding=std::make_shared<SourceMaterialBindings>(*legacy.active().material_bindings);
  auto frames=std::make_shared<NormalFrameSet>(*binding->normal_frames);
  frames->canonical.reset();binding->normal_frames=std::move(frames);
  legacy.active().material_bindings=std::move(binding);
  const auto before=legacy.encode();
  check(refuses([&]{author_shapekey(legacy,legacy.active().id,edit);},"retained constant tangent frame")&&
        legacy.encode()==before,"Legacy baked normals without captured frames remain intact on refusal");
}

void topology_bake_workflow(const std::filesystem::path &out){
  std::filesystem::create_directories(out);
  ShapeKeyEdit edit;edit.action=ShapeKeyAction::Mirror;edit.mirror_frames=ShapeKeyMirrorFrames::RefinedSurface;
  edit.name="Reflected slide";
  for(const auto dependency:{BakeDependency::Cage,BakeDependency::Matching}){
    const bool cage=dependency==BakeDependency::Cage;
    const auto tag=cage?"cage":"matching";
    const auto source=baked_fixture(cage,dependency);
    const auto id=source.active().id;
    auto direct=source;
    author_shapekey(direct,id,edit);
    check_authored(source,direct);
    Document document;document.replace(source);
    document.author_shape(edit);
    const auto path=out/(std::string(tag)+"-refined.dsculpt");
    document.save_async(path).get();
    auto refined=Scene::load(path);
    check(refined.encode()==direct.encode()&&document.undo()&&document.copy_scene().encode()==source.encode()&&
          document.redo()&&document.copy_scene().encode()==refined.encode(),
          "Cold Open and one global Undo or Redo preserve the Bake refinement lineage");
    const auto recipe=refined.active().bake_recipe;
    check(recipe->refinement&&recipe->refinement->before==source.active().deformation->source&&
          recipe->refinement->after==refined.active().deformation->source,
          "The recipe retains the actual old and refined topology identities");
    const auto donor=recipe->source.object;
    const auto reference=cage?recipe->settings.cage_object:donor;
    if(cage){
      const auto &mesh=refined.active().painted->mesh();
      bool replayed=false;
      const auto sampled=object_bake_cage(refined,id,reference,mesh,mesh,{},nullptr,nullptr,&replayed);
      float maximum=0;
      for(size_t v=0;v<sampled.size();++v)
        maximum=std::max(maximum,length(sampled[v]-cage_point(mesh.positions[v])));
      std::cout<<"REFINED_CAGE vertices="<<sampled.size()<<" max_position_error="<<maximum<<std::endl;
      check(replayed&&sampled.size()>source.active().painted->mesh().positions.size()&&maximum<1e-7f,
            "Refined cage samples agree with the independent skewed-cage position field");
    }
    RigEdit rest;rest.morph=MorphWeightEdit{0,0};
    edit_rig(refined,id,rest);
    auto &high=refined.object(donor);
    high.material.color={.7f,.21f,.3f,1};
    auto invalid=refined;
    auto reversed=invalid.object(reference).painted->mesh();
    std::rotate(reversed.indices.begin(),reversed.indices.begin()+3,reversed.indices.end());
    invalid.object(reference).painted=std::make_shared<PaintedMesh>(std::move(reversed),64);
    const auto bad=invalid.encode();
    check(refuses([&]{bake_object(invalid,donor,recipe->settings);},"Saved Bake refinement")&&invalid.encode()==bad,
          "Changing the referenced mesh's ordered triangles leaves the current Bake untouched");
    if(!cage){
      auto distant=refined;
      distant.object(donor).transform.position.z+=2;
      const auto unchanged=distant.encode();
      check(refuses([&]{bake_object(distant,donor,recipe->settings);},"Projection missed")&&distant.encode()==unchanged,
            "Refined matching Bake still enforces the ordinary front and back projection bounds");
    }
    auto rebaked=refined;
    const auto bake_report=bake_object(rebaked,donor,recipe->settings);
    check(bake_report.projected&&bool(bake_report.rays)==cage&&
          rebaked.active().bake_recipe->encode()==recipe->encode()&&
          rebaked.active().painted->baked()->maps.color.rgba!=refined.active().painted->baked()->maps.color.rgba,
          "Saved cage or matching-donor settings rebake changed source color and keep the verified lineage");
    document.replace(refined);
    document.bake_from_object(donor,recipe->settings);
    const auto after=out/(std::string(tag)+"-rebaked.dsculpt");
    document.save_async(after).get();
    check(document.wait_asset()&&document.wait_mesh()&&document.frame().state->error.empty()&&
          Scene::load(after).encode()==rebaked.encode(),
          "The document worker publishes the rebake before the immediately queued Save");
    auto repeat=Scene::load(after);
    edit.name="Reflected again";
    author_shapekey(repeat,id,edit);
    const auto repeated_recipe=repeat.active().bake_recipe;
    check(bake_object(repeat,donor,repeated_recipe->settings).projected&&
          repeat.active().bake_recipe->encode()==repeated_recipe->encode(),
          "Rebaking follows the retained mesh through a second Refined Surface edit");
    edit.name="Reflected slide";
    source.save(out/(std::string(tag)+"-source.dsculpt"));
  }
}

void workflow(const std::filesystem::path &out,bool rigged){
  std::filesystem::create_directories(out);
  const auto source=rigged?rigged_fixture():native_fixture();
  auto direct=source;
  ShapeKeyEdit edit;edit.action=ShapeKeyAction::Mirror;edit.mirror_frames=ShapeKeyMirrorFrames::RefinedSurface;
  edit.name="Reflected fold";
  const auto id=source.active().id;
  if(rigged){
    auto overfull=source;
    auto rig=*overfull.active().deformation;
    rig.skeleton=Skeleton{};rig.skeleton->bones.push_back({"root",-1,{},1});
    for(size_t joint=1;joint<64;++joint)rig.skeleton->bones.push_back({"detail "+std::to_string(joint),0,{},1});
    rig.pose.clear();rig.humanoid.reset();
    for(size_t v=0;v<4;++v){
      auto &row=rig.skin->vertices[v];row.clear();
      for(uint32_t j=0;j<32;++j)row.push_back({j+uint32_t(v%2)*32,1.f/32});
    }
    overfull.set_deformation(id,std::move(rig));
    const auto old=overfull.encode();
    check(refuses([&]{author_shapekey(overfull,id,edit);},"more than 32 influences")&&overfull.encode()==old,
          "Influence overflow refuses without dropping weights or publishing partial topology");
    auto split=rigged_fixture(true);
    author_shapekey(split,id,edit);
    const auto &mesh=split.active().painted->mesh();
    const auto &weights=split.active().deformation->skin->vertices;
    std::array<bool,2> seam{};
    for(size_t v=0;v<mesh.positions.size();++v){
      const auto p=mesh.positions[v];
      if(std::abs(p.x)>1e-8f||std::abs(p.y)>1e-8f)continue;
      if(weights[v].size()!=1||weights[v][0].weight!=1)
        throw std::runtime_error("An independently weighted seam blended its opposite side");
      seam.at(weights[v][0].joint)=true;
    }
    check(seam[0]&&seam[1],"Coincident but independently weighted original seam sides remain distinct");
  }
  size_t polls=0;
  check(refuses([&]{author_shapekey(direct,id,edit,[&]{return ++polls>15;});},"cancelled")&&
        direct.encode()==source.encode(),"Cancelled refinement publishes no part of the detached topology");
  author_shapekey(direct,id,edit);
  check_authored(source,direct);
  Document document;document.replace(source);
  document.author_shape(edit);
  const auto file=out/"refined-mirror.dsculpt";
  document.save_async(file).get();
  check(document.wait_asset()&&document.wait_mesh()&&document.frame().state->error.empty(),
        "The ordered native worker publishes its refined mesh and Save");
  check(Scene::load(file).encode()==direct.encode()&&document.undo()&&document.copy_scene().encode()==source.encode()&&
        document.redo()&&document.copy_scene().encode()==direct.encode(),
        "Refined Mirror saves and reopens exactly and is one complete Undo/Redo step");
  auto reopened=Scene::load(file);
  ShapeKeyEdit replace;replace.action=ShapeKeyAction::Replace;replace.target=1;
  replace.positions=reopened.active().painted->mesh().positions;
  const auto &mirrored=reopened.active().deformation->morphs->targets[1].delta;
  for(size_t v=0;v<replace.positions.size();++v)replace.positions[v]+=mirrored[v];
  replace.positions[0].z+=.005f;
  check(author_shapekey(reopened,id,replace).changed&&Scene::decode(reopened.encode()).encode()==reopened.encode(),
        "The saved refined key remains editable and its later endpoint reopens exactly");
  if(rigged){
    const auto glb=out/"refined-skin.glb";
    auto export_scene=Scene::load(file);
    check_smoothing(export_scene);
    RigEdit activate;activate.morph=MorphWeightEdit{1,.45f};
    edit_rig(export_scene,id,activate);
    document.replace(export_scene);
    document.export_asset(glb).get();
    check_skin_glb(glb,export_scene);
  }
  source.save(out/"source.dsculpt");
}

Scene imported_fixture(const std::filesystem::path &file,bool atlas,bool paint,bool colors=false,bool skin=false,
                       bool split_skin=false,int toon=0,bool portable_normals=false){
  auto fixture=skin?import_fixture::skinned(true):import_fixture::Fixture{};
  while(fixture.bin.size()%4)fixture.bin.push_back(0);
  auto &primitive=fixture.j["meshes"][0]["primitives"][0];
  auto &attributes=primitive["attributes"];
  if(!colors)attributes.erase("COLOR_0");
  attributes["TANGENT"]=fixture.values({1,0,0,1, 1,0,0,1, 1,0,0,1, 1,0,0,1},4,"VEC4");
  attributes["TEXCOORD_0"]=fixture.values({-.25f,0, 1.25f,0, 1.25f,1, -.25f,1},2,"VEC2");
  attributes["TEXCOORD_2"]=fixture.values({.125f,.25f, .875f,.25f, .875f,.75f, .125f,.75f},2,"VEC2");
  const auto delta=fixture.values({0,0,0, 0,0,.02f, 0,0,-.03f, 0,0,.04f},3,"VEC3");
  fixture.j["accessors"][delta]["min"]={0,0,-.03f};
  fixture.j["accessors"][delta]["max"]={0,0,.04f};
  primitive["targets"][0]["POSITION"]=delta;
  if(colors){
    // Each face has its own RGBA values on the shared physical diagonal.
    const auto position=fixture.values({-.1f,-.1f,0, .1f,-.1f,0, .1f,.1f,0,
                                        -.1f,-.1f,0, .1f,.1f,0, -.1f,.1f,0},3,"VEC3");
    fixture.j["accessors"][position]["min"]={-.1f,-.1f,0};
    fixture.j["accessors"][position]["max"]={.1f,.1f,0};
    attributes["POSITION"]=position;
    attributes["NORMAL"]=fixture.values({0,0,1, 0,0,1, 0,0,1, 0,0,1, 0,0,1, 0,0,1},3,"VEC3");
    attributes["TANGENT"]=fixture.values({1,0,0,1, 1,0,0,1, 1,0,0,1, 1,0,0,1, 1,0,0,1, 1,0,0,1},4,"VEC4");
    attributes["TEXCOORD_0"]=fixture.values({-.25f,0, 1.25f,0, 1.25f,1, -.25f,0, 1.25f,1, -.25f,1},2,"VEC2");
    attributes["TEXCOORD_1"]=fixture.values({.2f,.3f, .7f,.3f, .7f,.8f, .2f,.3f, .7f,.8f, .2f,.8f},2,"VEC2");
    attributes["TEXCOORD_2"]=fixture.values({.125f,.25f, .875f,.25f, .875f,.75f, .125f,.25f, .875f,.75f, .125f,.75f},2,"VEC2");
    attributes["COLOR_0"]=fixture.values({.2f,.25f,.5f,.8f, .4f,.35f,.4f,1, .5f,.55f,.3f,.8f,
                                        .7f,.1f,.2f,.2f, .8f,.4f,.5f,.4f, .6f,.3f,.4f,.3f},4,"VEC4");
    auto &indices=fixture.j["bufferViews"][fixture.j["accessors"][primitive["indices"].get<int>()]["bufferView"].get<int>()];
    const auto offset=indices["byteOffset"].get<size_t>();
    for(uint8_t i=0;i<6;++i)fixture.bin[offset+size_t(i)*4]=i;
    const auto dp=fixture.values({0,0,0, 0,0,.02f, 0,0,-.03f, 0,0,0, 0,0,-.03f, 0,0,.04f},3,"VEC3");
    fixture.j["accessors"][dp]["min"]={0,0,-.03f};
    fixture.j["accessors"][dp]["max"]={0,0,.04f};
    primitive["targets"][0]={{"POSITION",dp},
        {"NORMAL",fixture.values({.1f,0,0, .2f,0,0, .3f,0,0, .1f,0,0, .3f,0,0, .4f,0,0},3,"VEC3")},
        {"TANGENT",fixture.values({0,.1f,0, 0,.2f,0, 0,.3f,0, 0,.1f,0, 0,.3f,0, 0,.4f,0},3,"VEC3")}};
  }
  auto &material=fixture.j["materials"][0];
  material.erase("extensions");
  auto &pbr=material["pbrMetallicRoughness"];
  pbr["baseColorTexture"]["extensions"]["KHR_texture_transform"]={{"offset",{.125f,.25f}},{"scale",{.5f,2.f}}};
  pbr["metallicRoughnessTexture"]={{"index",0},{"texCoord",1}};
  material["normalTexture"]={{"index",0},{"texCoord",2},{"scale",.8f}};
  material["occlusionTexture"]={{"index",0},{"texCoord",1},{"strength",.75f}};
  fixture.j["extensionsUsed"]={"KHR_texture_transform"};
  if(toon){
    material["normalTexture"]["texCoord"]=0;
    if(toon>=2){
      pbr.erase("metallicRoughnessTexture");
      material.erase("occlusionTexture");
    }
    material["extensions"]["VRMC_materials_mtoon"]={
        {"specVersion","1.0"},{"shadeColorFactor",{.47f,.31f,.72f}},
        {"shadeMultiplyTexture",{{"index",0},{"texCoord",1},
          {"extensions",{{"KHR_texture_transform",{{"rotation",.41f},{"offset",{.13f,-.19f}}}}}}}},
        {"outlineWidthMode","worldCoordinates"},{"outlineWidthFactor",.008f},
        {"uvAnimationScrollXSpeedFactor",toon==2?.19f:0.f}};
    if(toon==3){
      material["doubleSided"]=false;
      auto &typed=material["extensions"]["VRMC_materials_mtoon"];
      typed.erase("outlineWidthMode");
      typed.erase("outlineWidthFactor");
    }
    fixture.j["extensionsUsed"].push_back("VRMC_materials_mtoon");
  }
  if(portable_normals){
    const auto png=Image{2,2,{176,154,244,255,180,149,243,255,
                              171,152,246,255,175,151,245,255}}.png();
    const auto view=fixture.j["bufferViews"].size();
    fixture.j["bufferViews"].push_back({{"buffer",0},{"byteOffset",fixture.bin.size()},{"byteLength",png.size()}});
    fixture.bin.insert(fixture.bin.end(),png.begin(),png.end());
    fixture.j["images"].push_back({{"bufferView",view},{"mimeType","image/png"}});
    fixture.j["textures"].push_back({{"source",1},{"sampler",0}});
    fixture.j["samplers"][0]["minFilter"]=9729;
    fixture.j["samplers"][0]["magFilter"]=9729;
    material["normalTexture"]["index"]=1;
    material["alphaMode"]="OPAQUE";
    material.erase("alphaCutoff");
  }
  fixture.j["nodes"][0]["children"]=skin?import_fixture::Json{1,3}:import_fixture::Json{1};
  fixture.j["nodes"][1]["scale"]={1.3f,.85f,1.f};
  if(skin){
    attributes["WEIGHTS_0"]=fixture.values({.85f,.15f,0,0, .65f,.35f,0,0, .55f,.45f,0,0, .75f,.25f,0,0},4,"VEC4");
    if(split_skin){
      fixture.j["nodes"][0]["children"]={1,2,3};
      fixture.j["nodes"][3]["children"].push_back(5);
      fixture.j["nodes"].push_back({{"name","Alternate branch"},{"translation",{-.08f,.025f,0}}});
      fixture.j["nodes"][4]["extras"]={{"retainedFixtureJoint",17}};
      const auto alternate=fixture.j["skins"][0];
      fixture.j["skins"].push_back(alternate);
      fixture.j["skins"][1]["joints"]={3,5};
      fixture.j["nodes"][2]["skin"]=1;
    }else{
      const auto sibling=primitive;
      fixture.j["meshes"][0]["primitives"].push_back(sibling);
    }
  }
  fixture.save(file);
  ImportAuthoringOptions options;options.paint_resolution=64;options.prepare_texture_atlas=atlas;
  auto imported=prepare_authoring_import(Scene{},file,options);
  auto &scene=imported.scene;
  scene.select(imported.objects.at(0));
  if(paint){
    auto &surface=*scene.active().painted;
    Brush brush;brush.from=brush.to={-.04f,-.03f,0};brush.radius=.055f;brush.normal={0,0,1};
    PaintSettings ink;ink.color={.1f,.65f,.4f,.9f};
    surface.begin_stroke();surface.stamp(brush,ink);surface.end_stroke();
    surface.add_layer("Hidden PBR paint");
    brush.from=brush.to={.04f,.03f,0};ink.color={.6f,.2f,.95f,1.f};
    surface.begin_stroke();surface.stamp(brush,ink);surface.end_stroke();
    surface.layer_properties("Hidden PBR paint",false,.37f);
  }
  return std::move(imported.scene);
}

void check_imported(const Scene &before,const Scene &after){
  const auto &a=before.active(),&b=after.active();
  const auto &mesh=b.painted->mesh();
  const auto original=b.painted->source_sampling_original();
  check(!b.appearance&&b.shape_source&&b.shape_source->appearance&&
        *b.shape_source->appearance->original_bytes==*a.appearance->original_bytes&&
        b.painted->valid_source_sampling_attachment()&&original&&
        mesh.indices.size()>a.painted->mesh().indices.size()&&before.world_matrix(a.id).matrix()==after.world_matrix(b.id).matrix(),
        "Imported Mirror retains the original GLB and affine placement while publishing new native indices");
  const auto &samples=*original->source_maps();
  const auto &old_maps=*(a.painted->source_sampling_prepared()?a.painted->source_sampling_original():a.painted)->source_maps();
  check(samples.color.image->rgba==old_maps.color.image->rgba&&samples.normal.image->rgba==old_maps.normal.image->rgba&&
        samples.color.uv_transform==old_maps.color.uv_transform&&samples.color.wrap_s==33648&&samples.color.wrap_t==33071&&
        samples.color.min_filter==9986&&samples.color.mag_filter==9728&&samples.normal.texcoord==2&&samples.normal_scale==.8f&&
        samples.metal_rough.texcoord==1&&samples.occlusion_strength==.75f,
        "Original PBR pixels, sampler modes, transforms and factors survive on their logical coordinates");
  const auto &keys=*b.deformation->morphs;
  check(keys.targets.size()==2&&b.deformation->morph_weights==std::vector<float>({.7f,0}),
        "Original and mirrored morph weights keep their native slots");
  auto oracle=[](double u,double v){return v<=u?.02*(u-v)-.03*v:-.03*u+.04*(v-u);};
  bool interior=false;
  for(size_t v=0;v<mesh.positions.size();++v){
    const auto p=mesh.positions[v];const double u=5.*p.x+.5,w=5.*p.y+.5;
    const auto uv0=original->mesh().uv[v],uv1=samples.uv1->at(v),uv2=samples.extra_uv_sets.at(2)->at(v);
    interior|=std::abs(p.x)<.09f&&std::abs(p.y)<.09f;
    if(std::abs(uv0[0]-(1.5*u-.25))>1e-6||std::abs(uv0[1]-w)>1e-6||
       std::abs(uv1[0]-(.5*u+.2))>1e-6||std::abs(uv1[1]-(.5*w+.3))>1e-6||
       std::abs(uv2[0]-(.75*u+.125))>1e-6||std::abs(uv2[1]-(.5*w+.25))>1e-6||
       std::abs(keys.targets[0].delta[v].z-oracle(u,w))>1e-7||
       std::abs(keys.targets[1].delta[v].z-oracle(1-u,w))>1e-7)
      throw std::runtime_error("Refined imported triangle disagrees with its independent source UV or morph oracle");
  }
  check(interior,"Wrapped UV0 and separate UV1 and UV2 match the independent field oracle at new vertices");
  const auto &frames=*b.material_bindings->normal_frames;
  const auto &old_frames=*a.material_bindings->normal_frames->pbr;
  const auto &refined_frames=*frames.pbr;
  check(refined_frames.source_corners.empty()&&!frames.targets[0].source_target&&
        refined_frames.targets[0].normals.size()==mesh.indices.size()&&
        refined_frames.targets[0].tangents.size()==mesh.indices.size()&&old_frames.targets[0].id==refined_frames.targets[0].id,
        "Native frame targets preserve original attribute fields without borrowing old accessor IDs");
  for(size_t c=0;c<mesh.indices.size();++c){
    const auto p=mesh.positions[mesh.indices[c]];
    const double u=5.*p.x+.5,v=5.*p.y+.5;
    const float expected=float(v<=u?.1+.1*(u+v):.1-.1*u+.3*v);
    if(length(refined_frames.normals[c]-Vec3{0,0,1})>1e-7||
       refined_frames.tangents[c]!=std::array<float,4>{1,0,0,1}||
       length(refined_frames.targets[0].normals[c]-Vec3{expected,0,0})>1e-7||
       length(refined_frames.targets[0].tangents[c]-Vec3{0,expected,0})>1e-7)
      throw std::runtime_error("Refined artist frame disagrees with the independent corner-field oracle");
  }
  check(true,"Imported authored rest and keyed normal and tangent fields survive at new corners");
  if(a.painted->source_sampling_prepared()){
    PaintImageArchive images;
    const auto initial=a.painted->encode(&images),current=b.painted->encode(&images);
    check(paint_fields(initial).at("layers")==paint_fields(current).at("layers"),
          "All editable paint layers keep exact tiles, settings and visibility");
  }
  auto restored=after;
  ShapeKeyEdit restore;restore.action=ShapeKeyAction::Restore;
  author_shapekey(restored,b.id,restore);
  check(restored.encode()==before.encode(),"Restore reopens the original imported object, materials and paint exactly");
}

using Rgba=std::array<float,4>;
Rgba expected_refined_color(Vec3 p,bool upper){
  const float u=5*p.x+.5f,v=5*p.y+.5f;
  if(upper)return {.7f+.2f*u-.1f*v,.1f+.1f*u+.2f*v,.2f+.1f*u+.2f*v,.2f+.1f*u+.1f*v};
  return {.2f+.2f*u+.1f*v,.25f+.1f*u+.2f*v,.5f-.1f*u-.1f*v,.8f+.2f*u-.2f*v};
}
bool equal_rgba(Rgba a,Rgba b) {
  for(size_t i=0;i<a.size();++i)if(std::abs(a[i]-b[i])>1e-6f)return false;
  return true;
}
void check_refined_color_triangles(const Mesh &mesh,std::span<const Rgba> colors){
  check(mesh.positions.size()==colors.size()&&mesh.indices.size()>6,
        "Refinement publishes one RGBA per actual new indexed vertex");
  std::array<std::optional<uint32_t>,2> centers;
  for(size_t face=0;face<mesh.indices.size();face+=3){
    const auto tri=std::span(mesh.indices).subspan(face,3);
    Vec3 sum{};
    for(auto v:tri)sum+=mesh.positions[v];
    const bool upper=sum.y>sum.x;
    for(auto v:tri){
      const auto point=mesh.positions[v];
      if(!equal_rgba(colors[v],expected_refined_color(point,upper)))
        throw std::runtime_error("Refined RGBA disagrees with the independent affine color of its current face");
      if(length(point)<1e-7f)centers[upper]=v;
    }
  }
  check(centers[0]&&centers[1]&&centers[0]!=centers[1]&&
        !equal_rgba(colors[*centers[0]],colors[*centers[1]]),
        "New coincident vertices retain independent RGB and opacity across the original seam");
}
void check_refined_colors(const Scene &before,const Scene &after){
  check_imported(before,after);
  const auto &object=after.active();
  check(object.material_bindings->normal_frames->vertex_colors&&
        object.material.alpha==Material::AlphaMode::Mask&&object.material.alpha_cutoff==.3f,
        "Refined color has a native rest owner and retains the glTF alpha mask");
  const auto &mesh=object.painted->mesh();
  const auto colors=current_vertex_colors(mesh,nullptr,nullptr,object.material_bindings.get(),nullptr);
  check_refined_color_triangles(mesh,colors);
}
void refined_color_workflow(const std::filesystem::path &out){
  std::filesystem::create_directories(out);
  const auto original=imported_fixture(out/"raw-color.glb",false,false,true);
  const auto painted=imported_fixture(out/"painted-color.glb",true,true,true);
  ShapeKeyEdit edit;
  edit.action=ShapeKeyAction::Mirror;
  edit.mirror_frames=ShapeKeyMirrorFrames::RefinedSurface;
  edit.name="Reflected lift";
  auto refined=original;
  author_shapekey(refined,refined.active().id,edit);
  check_refined_colors(original,refined);

  Document document;
  document.replace(painted);
  document.author_shape(edit);
  const auto file=out/"refined-color.dsculpt";
  document.save_async(file).get();
  check(document.wait_asset()&&document.wait_mesh()&&document.frame().state->error.empty(),
        "The painted color refinement publishes an immutable viewport snapshot");
  auto saved=Scene::load(file);
  check_refined_colors(painted,saved);
  const auto viewport=document.frame().surface;
  const auto &packed=viewport->source_colors;
  const auto has=[&](Rgba expected){return std::ranges::any_of(packed,[&](Rgba rgba){return equal_rgba(expected,rgba);});};
  check(has(expected_refined_color({},false))&&has(expected_refined_color({},true)),
        "The viewport receives both seam-center RGBA values through normal-frame packing");
  check(document.undo()&&document.copy_scene().encode()==painted.encode()&&
        document.redo()&&document.copy_scene().encode()==saved.encode(),
        "Refined vertex colors and paint are included in the exact single Undo and Redo step");
  const auto encoded=saved.encode();
  const auto edit_glb=out/"refined-color-editable.glb";
  document.export_asset(edit_glb,AssetExportFormat::EditableGlb256).get();
  check(Scene::load(edit_glb).encode()==encoded,
        "Editable GLB cold open recovers both the source RGBA and the independent paint layers");
  auto invalid=encoded;
  for(auto &set:invalid.at("source_materials").at("normal_frames").at("sets"))
    if(set.contains("refined_vertex_colors"))set["refined_vertex_colors"]=nlohmann::json::binary({1,2,3});
  check(refuses([&]{(void)Scene::decode(invalid);},"refined vertex color buffer"),
        "Native decoding rejects an invalid RGBA buffer before allocation");

  const auto &surface=saved.active();
  ShapeKeyEdit replace;
  replace.action=ShapeKeyAction::Replace;
  replace.target=1;
  replace.positions=surface.painted->mesh().positions;
  const auto &deltas=surface.deformation->morphs->targets[1].delta;
  for(size_t v=0;v<replace.positions.size();++v)replace.positions[v]+=deltas[v];
  replace.positions[0].z+=.001f;
  const auto colors=surface.material_bindings->normal_frames->vertex_colors;
  check(author_shapekey(saved,surface.id,replace).changed,"Refined color remains editable while reauthoring a mesh endpoint");
  const auto reauthored=Scene::decode(saved.encode());
  check(*reauthored.active().material_bindings->normal_frames->vertex_colors==*colors,
        "Cold open after later shapekey editing keeps the same linear RGBA samples");

  document.replace(refined);
  check(document.wait_mesh()&&document.frame().state->error.empty(),"Unpainted viewport is ready for alpha-aware picking");
  const auto snapshot=document.frame().surface;
  const auto id=refined.active().id;
  const auto range=std::ranges::find(snapshot->ranges,id,&SurfaceRange::object);
  if(range==snapshot->ranges.end()||!snapshot->picking)
    throw std::runtime_error("Refined viewport has no packed picking range");
  bool masked=false,visible=false;
  for(size_t c=range->first;c<range->first+range->count;c+=3){
    const auto &mesh=snapshot->mesh;
    const auto a=mesh.indices[c],b=mesh.indices[c+1],d=mesh.indices[c+2];
    const float alpha=(snapshot->source_colors[a][3]+snapshot->source_colors[b][3]+snapshot->source_colors[d][3])/3;
    const auto p=(mesh.positions[a]+mesh.positions[b]+mesh.positions[d])/3;
    const auto hit=snapshot->picking->raycast(p+Vec3{0,0,.5f},{0,0,-1},1,0,id);
    if(alpha<.5f){
      if(hit)throw std::runtime_error("Refined picking ignores vertex alpha at a masked face");
      masked=true;
    }else if(hit)visible=true;
  }
  check(masked&&visible,"Alpha-aware picking sees the opaque side and passes through the low-alpha side");
  const auto glb=out/"refined-color.glb";
  document.export_asset(glb).get();
  cgltf_options options{};
  cgltf_data *data=nullptr;
  check(cgltf_parse_file(&options,glb.c_str(),&data)==cgltf_result_success,"Independent glTF opens refined RGBA output");
  std::unique_ptr<cgltf_data,decltype(&cgltf_free)> owner(data,&cgltf_free);
  check(cgltf_load_buffers(&options,data,glb.c_str())==cgltf_result_success&&
        cgltf_validate(data)==cgltf_result_success,"Independent glTF validates refined RGBA export");
  const cgltf_primitive *primitive=nullptr;
  for(size_t m=0;m<data->meshes_count;++m)for(size_t p=0;p<data->meshes[m].primitives_count;++p)
    if(data->meshes[m].primitives[p].targets_count==2)primitive=&data->meshes[m].primitives[p];
  check(primitive&&primitive->indices&&primitive->material->alpha_mode==cgltf_alpha_mode_mask&&
        primitive->material->alpha_cutoff==.3f,"Standard GLB preserves the material mask and threshold");
  const auto *rgba=cgltf_find_accessor(primitive,cgltf_attribute_type_color,0);
  const auto *positions=cgltf_find_accessor(primitive,cgltf_attribute_type_position,0);
  check(rgba&&positions&&rgba->type==cgltf_type_vec4&&rgba->count==positions->count,
        "Standard GLB emits an independently readable linear COLOR_0 VEC4 stream");
  Mesh emitted;
  std::vector<Rgba> samples(rgba->count);
  for(size_t v=0;v<rgba->count;++v){
    float p[3];
    if(!cgltf_accessor_read_float(positions,v,p,3)||!cgltf_accessor_read_float(rgba,v,samples[v].data(),4))
      throw std::runtime_error("Cannot read the exported COLOR_0 or POSITION accessor");
    emitted.positions.push_back({p[0],p[1],p[2]});
  }
  for(size_t c=0;c<primitive->indices->count;++c)
    emitted.indices.push_back(uint32_t(cgltf_accessor_read_index(primitive->indices,c)));
  check_refined_color_triangles(emitted,samples);
}

Scene refined_color_bake_fixture(const std::filesystem::path &glb,bool spatial=false){
  auto scene=imported_fixture(glb,true,true,true);
  const auto id=scene.active().id;
  ShapeKeyEdit mirror;
  mirror.action=ShapeKeyAction::Mirror;
  mirror.mirror_frames=ShapeKeyMirrorFrames::RefinedSurface;
  mirror.name="Opposite lift";
  author_shapekey(scene,id,mirror);
  auto &target=scene.active();
  if(spatial)target.transform.position={-.38f,1.2f,-1.1f};
  RigEdit rest;rest.morph=MorphWeightEdit{0,0};
  edit_rig(scene,id,rest);
  const auto world=scene.world_matrix(id);
  auto donor_mesh=scene.active().painted->mesh();
  for(auto &p:donor_mesh.positions){
    const auto placed=world.point({p.x,p.y,p.z});
    p={float(placed[0]),float(placed[1]),float(placed[2])+.012f};
  }
  const auto donor=scene.add("Bake color donor",Volume{});
  auto &high=scene.object(donor);
  high.mesh_active=true;
  high.painted=PaintedMesh::from_mesh(std::move(donor_mesh),64,{});
  high.material.color={.28f,.6f,.74f,1};
  high.visible=false;
  for(const auto &part:scene.objects())
    if(part.id!=id)scene.object(part.id).visible=false;
  scene.select(id);
  ObjectBakeSettings settings;
  settings.prepare_colors=true;
  settings.front_mm=32;
  settings.back_mm=24;
  settings.ao_samples=0;
  settings.corresponding_topology=true;
  scene.active().bake_recipe=capture_bake_recipe(scene,donor,settings);
  scene.validate();
  return scene;
}

void check_prepared_refined_color(const SculptObject &before,const SculptObject &after){
  const auto &recipe=*after.material_bindings->color_preparation;
  check(recipe.receipt.source_field==SourceColorField::RefinedRest&&recipe.receipt.version==3&&
        !recipe.original_appearance&&!recipe.polygon_colors&&
        recipe.original_material->uv_origin->paint->source_maps()->normal.texcoord==2,
        "The receipt owns the original indexed RGBA and its archived original sampler coordinates");
  check(!after.painted->source_sampling_prepared()&&after.painted->source_maps()->normal.texcoord==0&&
        after.painted->source_maps()->metal_rough.texcoord==0&&
        after.painted->source_maps()->color.uv_transform==std::array<float,6>{1,0,0,1,0,0},
        "The selected backend resolves transformed UV0, UV1 and UV2 into the existing writable atlas");
  const auto &a=before.painted->layers(),&b=after.painted->layers();
  bool layers_equal=a.size()==b.size();
  for(size_t i=0;i<a.size()&&layers_equal;++i){
    layers_equal=a[i].id==b[i].id&&a[i].name==b[i].name&&a[i].visible==b[i].visible&&
                 a[i].opacity==b[i].opacity&&a[i].tiles.size()==b[i].tiles.size()&&
                 a[i].pbr_tiles.empty()&&b[i].pbr_tiles.size()==b[i].tiles.size();
    for(size_t tile=0;tile<a[i].tiles.size()&&layers_equal;++tile){
      const auto &old=a[i].tiles[tile],&current=b[i].tiles[tile];
      layers_equal=bool(old)==bool(current)&&bool(current)==bool(b[i].pbr_tiles[tile])&&
          (!old||old->pixels==current->pixels);
    }
  }
  check(layers_equal,"Color preparation preserves all original layer pixels, ordering and visibility");
  check_refined_color_triangles(after.painted->mesh(),recipe.vertex_field(after.painted->mesh(),nullptr));
  check(recipe.projection->maximum_error[3]<=recipe.receipt.accepted_projection_error&&
        after.material.alpha==before.material.alpha&&after.material.alpha_cutoff==before.material.alpha_cutoff,
        "The derived atlas enforces its measured RGBA bound and keeps material alpha settings");
  const auto textures=after.painted->preview(after.material);
  check(!textures->pbr_color.rgba.empty()&&current_vertex_colors(after.painted->mesh(),nullptr,nullptr,
        after.material_bindings.get(),textures.get()).empty(),
        "The resolved PBR atlas suppresses a second vertex tint in the viewport and export");
}

void refined_color_bake_workflow(const std::filesystem::path &out){
  std::filesystem::create_directories(out);
  Mesh fan;
  fan.positions={{0,0,0},{1,0,0},{0,1,0},{-1,0,0},{0,-1,0},{1,0,0}};
  fan.normals.assign(fan.positions.size(),{0,0,1});
  fan.indices={0,1,2, 0,2,3, 0,3,4, 0,4,5};
  std::vector<Rgba> fan_colors(fan.positions.size(),{.5f,.6f,.7f,1});
  fan_colors.back()[3]=.25f;
  unwrap_source_color_atlas(fan,fan_colors,128,4,8*1024*1024,{});
  check(fan.uv[fan.indices[0]]!=fan.uv[fan.indices[9]]&&
        fan.uv[fan.indices[1]]!=fan.uv[fan.indices[11]]&&
        fan.uv[fan.indices[3]]==fan.uv[fan.indices[6]],
        "The atlas separates a color seam that ends inside a connected region");
  const auto source=refined_color_bake_fixture(out/"source.glb");
  const auto &object=source.active();
  const auto encoded=source.encode();
  const auto donor=object.bake_recipe->source.object;
  const auto settings=object.bake_recipe->settings;
  ColorPreparationOptions options;options.max_projection_error=settings.color_error;
  const ColorPreparationInput input{object.painted,object.appearance,object.material_bindings,
                                    object.deformation,object.material,{}};
  auto strict=options;strict.max_projection_error=0;
  check(refuses([&]{(void)prepare_source_colors(input,strict);},"declared error bound")&&source.encode()==encoded,
        "An unrepresentable projection tolerance leaves the refined source exact");
  const auto prepared=prepare_source_colors(input,options);
  check(prepared.converted,"Native preparation accepts refined source vertex colors");
  auto staged=source;
  staged.active().painted=prepared.paint;
  staged.active().material_bindings=prepared.material_bindings;
  check_prepared_refined_color(object,staged.active());
  const auto staged_json=staged.encode();
  const auto cold=Scene::decode(staged_json);
  check_prepared_refined_color(object,cold.active());
  check(*prepared.material_bindings->color_preparation->original_material->uv_origin->paint->source_maps()->uv1==
        *object.material_bindings->uv_origin->paint->source_maps()->uv1,
        "The pre-conversion native state retains the exact independent authored UV1 table");
  auto mislabeled=staged_json;
  for(auto &recipe:mislabeled.at("source_materials").at("color_preparations")){
    recipe["receipt"]["source_field"]=1;
    recipe["receipt"]["version"]=1;
  }
  check(refuses([&]{(void)Scene::decode(mislabeled);},"original rest field"),
        "A refined receipt cannot relabel its native field as identity");

  Document document;document.replace(staged);
  const auto standard=out/"prepared.glb";
  document.export_asset(standard).get();
  cgltf_options gltf_options{};
  cgltf_data *gltf=nullptr;
  const auto parsed=cgltf_parse_file(&gltf_options,standard.c_str(),&gltf);
  std::unique_ptr<cgltf_data,decltype(&cgltf_free)> owner(gltf,&cgltf_free);
  check(parsed==cgltf_result_success&&cgltf_load_buffers(&gltf_options,gltf,standard.c_str())==cgltf_result_success&&
        cgltf_validate(gltf)==cgltf_result_success,"Independent glTF validates the prepared material export");
  const cgltf_primitive *primitive=nullptr;
  for(size_t m=0;m<gltf->meshes_count;++m)for(size_t p=0;p<gltf->meshes[m].primitives_count;++p)
    if(gltf->meshes[m].primitives[p].targets_count==2)primitive=&gltf->meshes[m].primitives[p];
  check(primitive&&primitive->material->alpha_mode==cgltf_alpha_mode_mask&&
        primitive->material->pbr_metallic_roughness.base_color_texture.texture&&
        !cgltf_find_accessor(primitive,cgltf_attribute_type_color,0),
        "Prepared Standard GLB emits the masked PBR atlas without a duplicate COLOR_0");

  SourceUvBakeInput uv;
  uv.paint=staged.active().painted;
  uv.current_material=staged.active().material_bindings;
  uv.current_deformation=staged.active().deformation;
  uv.target=uv.paint->mesh();
  uv.source_vertices.resize(uv.target.positions.size());
  std::iota(uv.source_vertices.begin(),uv.source_vertices.end(),0u);
  const auto duplicated=std::ranges::find_if(uv.target.indices,[&](uint32_t v){return std::ranges::count(uv.target.indices,v)>1;});
  if(duplicated==uv.target.indices.end())throw std::runtime_error("The UV fixture needs a shared indexed corner");
  const auto copied=*duplicated;
  *duplicated=uint32_t(uv.target.positions.size());
  uv.target.positions.push_back(uv.target.positions[copied]);
  uv.target.normals.push_back(uv.target.normals[copied]);
  uv.target.uv.push_back(uv.target.uv[copied]);
  if(!uv.target.uv_pins.empty())uv.target.uv_pins.push_back(uv.target.uv_pins[copied]);
  uv.source_vertices.push_back(copied);
  for(auto &q:uv.target.uv)for(auto &t:q)t=.9f*t+.05f;
  auto moved=adopt_source_uv_bake(bake_source_uv(uv));
  auto changed=staged;
  changed.active().painted=moved.paint;
  changed.active().material_bindings=moved.material_bindings;
  changed.active().deformation=moved.deformation;
  const auto uv_open=Scene::decode(changed.encode());
  const auto field=uv_open.active().material_bindings->color_preparation;
  const auto values=field->vertex_field(uv_open.active().painted->mesh(),nullptr);
  check(values.back()==values[copied]&&field->projection!=field->initial_projection,
        "UV adoption rebuilds the projection from exact rest colors after an indexed split");
  check_refined_color_triangles(uv_open.active().painted->mesh(),values);

  document.replace(source);
  document.bake_from_object(donor,settings);
  const auto file=out/"refined-bake.dsculpt";
  document.save_async(file).get();
  if(!document.wait_asset()||!document.wait_mesh()||!document.frame().state->error.empty())
    throw std::runtime_error("Refined color Bake failed: "+document.frame().state->error);
  const auto baked=Scene::load(file);
  check_prepared_refined_color(object,baked.active());
  const auto output=baked.active().painted->baked();
  check(output&&output->color_interpretation==BakedColorInterpretation::ResolvedPbr&&
        !output->maps.pbr_color.rgba.empty()&&std::ranges::any_of(output->coverage,[](uint8_t c){return c==255;}),
        "Bake places a separate resolved PBR contribution below the editable paint");
  check(document.undo()&&document.copy_scene().encode()==encoded&&document.redo()&&
        document.copy_scene().encode()==baked.encode(),
        "The normal Bake worker commits preparation and projection in one undoable transaction");
  auto portable_settings=settings;
  portable_settings.prepare_normals=true;
  document.replace(source);
  document.bake_from_object(donor,portable_settings);
  if(!document.wait_asset()||!document.wait_mesh()||!document.frame().state->error.empty())
    throw std::runtime_error("Refined portable color and normal Bake failed: "+document.frame().state->error);
  const auto portable=document.copy_scene();
  check(portable.active().painted->normal_projection()&&portable.active().painted->color_projection(),
        "Color preparation composes with the explicit portable normal target");
  const auto package=out/"baked-editable.glb";
  document.export_asset(package,AssetExportFormat::EditableGlb256).get();
  check(Scene::load(package).encode()==portable.encode(),
        "Editable GLB retains the baked prepared target and the original glTF Restore state");
}

Scene refined_polygon_fixture(const std::filesystem::path &path,bool immersive=false){
  auto scene=imported_fixture(path,true,true,true);
  const auto id=scene.active().id;
  ShapeKeyEdit edit;
  edit.action=ShapeKeyAction::Mirror;
  edit.mirror_frames=ShapeKeyMirrorFrames::RefinedSurface;
  edit.name="Refined polygon source";
  author_shapekey(scene,id,edit);
  if(immersive){
    scene.active().transform.position={-.35f,-.10f,0};
    scene.active().transform.scale=2.5f;
  }
  for(const auto &part:scene.objects())if(part.id!=id)scene.object(part.id).visible=false;
  return scene;
}

void add_polygon_hdr_paint(SculptObject &object){
  auto binding=std::make_shared<SourceMaterialBindings>(*object.material_bindings);
  binding->physical_emission=std::array{.65f,.000009f,.2f};
  object.material_bindings=std::move(binding);
  object.material.emissive={.025f,.22f,.01f};
  auto &paint=*object.painted;
  PaintSettings ink;
  ink.channel=PaintChannel::Emission;
  ink.emission_units=PaintEmissionUnits::Physical;
  ink.emission={31.f,.000035f,2.f};
  ink.front_only=false;
  Brush brush;
  brush.normal={0,0,1};
  brush.radius=.061f;
  brush.strength=.41f;
  for(bool visible:{true,false}){
    const auto name=visible?"Visible FLOAT paint":"Hidden FLOAT paint";
    paint.add_layer(name);
    const float x=visible?-.045f:.046f;
    brush.from=brush.to={x,x*.65f,0};
    paint.begin_stroke();paint.stamp(brush,ink);
    check(paint.end_stroke(),"Refined writable atlas accepts actual FLOAT paint");
    paint.layer_properties(name,visible,.71f);
  }
}

void check_polygon_hdr(const SculptObject &before,const SculptObject &after){
  const auto &a=*before.painted,&b=*after.painted;
  const auto &binding=after.material_bindings;
  check(binding&&binding->physical_emission==before.material_bindings->physical_emission&&
        binding->physical_emission&& !binding->normal_frames&&!binding->uv_origin,
        "Native polygon keeps the explicit absolute background and its own material owner");
  check(a.has_physical_emission()&&b.has_physical_emission()&&a.layers().size()==b.layers().size(),
        "Native polygon retains its FLOAT emission authority");
  for(size_t l=0;l<a.layers().size();++l){
    const auto &old=a.layers()[l],&current=b.layers()[l];
    check(old.emission_tiles.size()==current.emission_tiles.size(),"FLOAT layer grid remains intact");
    for(size_t k=0;k<old.emission_tiles.size();++k){
      const auto &expected=old.emission_tiles[k],&actual=current.emission_tiles[k];
      if(bool(expected)!=bool(actual))
        throw std::runtime_error("Polygon conversion changed an editable FLOAT tile");
      if(expected)for(size_t p=0;p<PaintTile::size*PaintTile::size;++p)
        if(expected->texel(p)!=actual->texel(p))
          throw std::runtime_error("Polygon conversion changed editable FLOAT coefficients");
    }
  }
  const auto old=a.baked()?a.baked()->emission_field:nullptr;
  const auto next=b.baked()?b.baked()->emission_field:nullptr;
  if(old){
    check(next&&old->encode()==next->encode()&&b.baked()->maps.emission.rgba.empty(),
          "Independent FLOAT Bake coverage and coefficients retain their exact field without an RGB8 plane");
  }else check(!next,"Intrinsic and painted emission remain independently owned");

  auto before_grid=export_emission_raster(before,{},false,a.source_sampling_prepared());
  auto after_grid=export_emission_raster(after,{},false);
  const auto r=before_grid.resolution;
  check(r==after_grid.resolution&&before_grid.version==after_grid.version,"FLOAT export uses the same grid and interpretation");
  std::vector<EmissionExrPixel> before_samples(size_t(r)*r),after_samples(size_t(r)*r);
  before_grid.read(0,before_samples);
  after_grid.read(0,after_samples);
  const auto pa=EmissionExportAccess::writable_padding(a),pb=EmissionExportAccess::writable_padding(b);
  size_t samples=0;
  double maximum_error=0;
  float brightest=0,smallest=1;
  for(size_t i=0;i<pa.size();++i){
    if(pa[i]!=int32_t(i)||pb[i]!=int32_t(i))continue;
    for(size_t k=0;k<10;++k)maximum_error=std::max(maximum_error,std::abs(double(before_samples[i][k])-after_samples[i][k]));
    brightest=std::max(brightest,after_samples[i][0]);
    if(after_samples[i][1]>0)smallest=std::min(smallest,after_samples[i][1]);
    ++samples;
  }
  std::cout<<"POLYGON_HDR samples="<<samples<<" maximum_error="<<maximum_error
           <<" peak="<<brightest<<" minimum_positive="<<smallest<<std::endl;
  check(samples>100&&maximum_error==0&&brightest>1&&smallest<1e-4f,
        "Resolved radiance and all native FLOAT coefficients agree exactly at shared writable texel centers");
}

void check_polygon_normal_samples(const Scene &before,const Scene &after){
  auto source=before.active();
  if(source.painted->baked()){
    source.painted=source.painted->snapshot();
    source.painted->clear_bake();
  }
  const auto &mesh=source.painted->mesh();
  const auto pose=source.deformation->preview(mesh);
  const auto world=before.world_matrix(source.id);
  const auto frame=AffineInteractionFrame(world);
  SourceBakeNormalOptions work;work.placement=&frame;
  work.purpose=SourceBakeNormalPurpose::PolygonConversion;
  const auto original=source_bake_normals(source,{},work);
  const auto &image=*after.active().painted->source_maps()->normal.image;
  unsigned checked=0;
  double worst=0;
  for(size_t c=0;c<mesh.indices.size();c+=3){
    std::array<Vec3,3> positions;
    std::array<std::array<float,2>,3> uv;
    for(size_t k=0;k<3;++k){positions[k]=pose.positions[mesh.indices[c+k]];uv[k]=mesh.uv[mesh.indices[c+k]];}
    const auto basis=polygon_geometry_frame(positions,uv,world).basis;
    const float ux=uv[1][0]-uv[0][0],uy=uv[1][1]-uv[0][1],vx=uv[2][0]-uv[0][0],vy=uv[2][1]-uv[0][1];
    const float det=ux*vy-uy*vx;
    for(uint32_t y=0;y<image.height;++y)for(uint32_t x=0;x<image.width;++x){
      const float s=(x+.5f)/image.width-uv[0][0],t=(y+.5f)/image.height-uv[0][1];
      const float b=(s*vy-t*vx)/det,d=(t*ux-s*uy)/det,a=1-b-d;
      if(std::min({a,b,d})<.08f)continue;
      const auto at=(size_t(y)*image.width+x)*4;
      const Vec3 actual=normal_bake_evaluate(basis,{image.rgba[at],image.rgba[at+1],image.rgba[at+2],image.rgba[at+3]});
      const Vec3 expected=original(uint32_t(c/3),{a,b,d})[0];
      worst=std::max(worst,std::atan2(double(length(cross(actual,expected))),double(dot(actual,expected))));
      ++checked;
    }
  }
  std::cout<<"POLYGON_NORMAL samples="<<checked<<" maximum_radians="<<worst<<std::endl;
  check(checked>100&&worst<.02,"Resampled polygon normals match the posed artist normals at covered texel centers under affine placement");
}

void check_refined_polygon(const Scene &before,const Scene &after){
  const auto &source=before.active(),&target=after.active();
  check(target.polygon&&target.polygon->colors&&target.polygon->origin&&
        !target.appearance&&!target.deformation&&
        (!target.material_bindings||target.material_bindings->physical_emission)&&
        target.painted->mesh().indices.size()>source.painted->mesh().indices.size(),
        "Converted polygon owns editable corner colors and new topology");
  check(target.painted->source_maps()->color.image&&target.painted->source_maps()->normal.image&&
        target.painted->source_maps()->metal_rough.image&&target.painted->source_maps()->occlusion.image&&
        !target.painted->source_maps()->uses_alternate_uv()&&target.painted->source_maps()->normal_scale==1&&
        !target.painted->source_sampling_prepared()&&target.material.alpha==source.material.alpha&&
        target.material.alpha_cutoff==source.material.alpha_cutoff,
        "Converted PBR roles use writable UV0 and retain the alpha mask");
  check(paint_fields(source.painted->encode()).at("layers")==paint_fields(target.painted->encode()).at("layers"),
        "Visible and hidden paint tiles are byte-identical after conversion");
  const auto seeded=prepare_polygon_workspace_source(source,true);
  check(std::ranges::equal(seeded.colors->sources(),target.polygon->colors->sources(),
        [](const auto &a,const auto &b){return a.corner==b.corner&&a.value==b.value;}),
        "Edited polygon retains the full original per-corner RGBA as its interpolation authority");
  const auto published=target.polygon->colors->packed(target.polygon->topology);
  check(std::ranges::any_of(published,[&](Rgba value){return equal_rgba(value,expected_refined_color({},false));})&&
        std::ranges::any_of(published,[&](Rgba value){return equal_rgba(value,expected_refined_color({},true));}),
        "Both RGBA sides of the refined seam survive as separate logical polygon corners");
  check_polygon_normal_samples(before,after);
  if(source.painted->has_physical_emission())check_polygon_hdr(source,target);
  auto restored=after;
  restore_polygon_origin(restored,target.id);
  check(restored.encode()==before.encode(),
        "Polygon Restore recovers the exact refined source including artist frames, pose, morphs and paint");
}

void refined_polygon_workflow(const std::filesystem::path &out,bool hdr=false){
  std::filesystem::create_directories(out);
  auto source=refined_polygon_fixture(out/"source.glb");
  if(hdr)add_polygon_hdr_paint(source.active());
  const auto encoded=source.encode();
  if(hdr){
    SourceUvBakeInput atlas;
    atlas.paint=source.active().painted;
    atlas.current_material=source.active().material_bindings;
    atlas.current_deformation=source.active().deformation;
    atlas.target=atlas.paint->mesh();
    atlas.source_vertices.resize(atlas.target.positions.size());
    std::iota(atlas.source_vertices.begin(),atlas.source_vertices.end(),0u);
    auto moved=atlas;
    moved.target.uv[0][0]+=.001f;
    check(refuses([&]{(void)bake_source_uv(moved);},"exact UV transfer adapter")&&source.encode()==encoded,
          "A changed layout cannot borrow the exact same-grid FLOAT transport");
    auto sample=bake_source_uv(atlas);
    sample.layers.back().emission_tiles.clear();
    check(refuses([&]{(void)adopt_source_uv_bake(sample);},"FLOAT paint owners")&&source.encode()==encoded,
          "A detached result cannot discard hidden FLOAT layer owners");
  }
  Document document;
  document.replace(source);
  const auto ready=[&]{
    if(!document.wait_polygon()||!document.frame().state->error.empty())
      throw std::runtime_error("Refined polygon edit: "+document.frame().state->error);
  };
  check(refuses([&]{document.begin_polygon(false);},"Convert with retained source"),
        "Refined polygon conversion requires the ordinary explicit user consent");
  const auto begin=[&]{document.begin_polygon(true);ready();};
  const auto cut=[&]{
    document.edit_polygon(PolygonAction::Edges);ready();
    document.edit_polygon(PolygonAction::SelectAll);ready();
    document.edit_polygon(PolygonAction::CutEdges);ready();
  };
  begin();
  const auto view=document.frame().state->polygon;
  const auto pose=source.active().deformation->preview(source.active().painted->mesh());
  const auto geometry=view->topology->triangulate();
  check(geometry.mesh.indices.size()==pose.indices.size()&&
        std::equal(geometry.mesh.indices.begin(),geometry.mesh.indices.end(),pose.indices.begin(),
        [&](uint32_t a,uint32_t b){return length(geometry.mesh.positions[a]-pose.positions[b])<1e-8f;}),
        "Conversion drafts the actual visible morph pose with the original ordered triangles");
  cut();
  check(document.frame().state->polygon->changed&&
        document.frame().state->polygon->colors->source_owner()==view->colors->source_owner(),
        "Polygon edge cuts author interpolated colors from the retained seam sides");
  document.end_polygon(false);
  ready();
  check(document.copy_scene().encode()==encoded&&!document.frame().state->can_undo,
        "Cancel leaves the original refined project exact");
  begin();cut();
  document.end_polygon(true);
  const auto file=out/"refined-polygons.dsculpt";
  document.save_async(file).get();
  ready();
  if(!document.wait_mesh()||!document.frame().state->error.empty())
    throw std::runtime_error("Refined polygon viewport: "+document.frame().state->error);
  const auto accepted=Scene::load(file);
  check_refined_polygon(source,accepted);
  check(document.undo()&&document.copy_scene().encode()==encoded&&
        document.redo()&&document.copy_scene().encode()==accepted.encode(),
        "Apply and ordered Save create one exact global Undo and Redo step");
  document.open_async(file).get();
  const auto glb=out/"refined-polygons.glb";
  document.export_asset(glb).get();
  cgltf_options options{};
  cgltf_data *data=nullptr;
  const auto parsed=cgltf_parse_file(&options,glb.c_str(),&data);
  std::unique_ptr<cgltf_data,decltype(&cgltf_free)> owner(data,&cgltf_free);
  check(parsed==cgltf_result_success&&cgltf_load_buffers(&options,data,glb.c_str())==cgltf_result_success&&
        cgltf_validate(data)==cgltf_result_success,"Independent glTF opens the converted polygon material");
  const auto &primitive=data->meshes[0].primitives[0];
  check(cgltf_find_accessor(&primitive,cgltf_attribute_type_color,0)&&
        primitive.material->normal_texture.texture&&primitive.material->alpha_mode==cgltf_alpha_mode_mask,
        "Standard GLB retains polygon COLOR_0, the rebased normal map and alpha mask");
  if(hdr)check(Scene::load(glb).encode()==accepted.encode(),
              "The FLOAT emission package recovers the native polygon and its Restore source");
}

Scene prepared_polygon_fixture(const std::filesystem::path &path,bool normal,bool immersive=false){
  auto scene=refined_polygon_fixture(path,immersive);
  auto &actor=scene.active();
  auto prepared=prepare_source_colors({actor.painted,actor.appearance,
      actor.material_bindings,actor.deformation,actor.material,{}});
  check(prepared.converted&&prepared.paint->color_projection(),
        "Fixture owns a real refined PBR preparation on the writable atlas");
  actor.painted=std::move(prepared.paint);
  actor.material_bindings=std::move(prepared.material_bindings);
  if(normal){
    auto framed=prepare_source_normals({actor.painted,actor.appearance,
        actor.material_bindings,actor.deformation,actor.material,{}});
    check(framed.converted&&framed.paint->normal_projection()&&framed.paint->normal_projection()->version==1,
          "Fixture owns its unbaked portable normal preparation");
    actor.painted=std::move(framed.paint);
    actor.material_bindings=std::move(framed.material_bindings);
  }
  scene.validate();
  return scene;
}

Scene baked_polygon_fixture(const std::filesystem::path &path,bool immersive=false,bool fractional=false,bool portable=true,bool hdr=false){
  auto scene=refined_color_bake_fixture(path);
  const auto donor=scene.active().bake_recipe->source.object;
  auto &high=scene.object(donor);
  auto mesh=high.painted->mesh();
  mesh.normals.assign(mesh.positions.size(),normalized(Vec3{-.32f,.27f,1}));
  high.painted=PaintedMesh::from_mesh(std::move(mesh),64,{});
  if(hdr){
    high.material.emissive={14.f,.00006f,1.7f};
    add_polygon_hdr_paint(scene.active());
  }
  auto settings=scene.active().bake_recipe->settings;
  settings.prepare_normals=portable;
  bake_object(scene,donor,settings);
  auto &target=scene.active();
  check(target.painted->color_projection()&&bool(target.painted->normal_projection())==portable&&target.painted->baked()&&
        !target.painted->baked()->maps.normal.rgba.empty(),
        "Ordinary Bake owns distinct prepared PBR material and detail");
  if(hdr)check(bool(target.painted->baked()->emission_field),"The actual Bake produces independent FLOAT emission");
  if(fractional){
    auto layer=*target.painted->baked();
    for(size_t at=0;at<layer.coverage.size();++at)
      if(layer.coverage[at]&&at%3!=0)layer.coverage[at]=at%3==1?64:153;
    if(hdr){
      const auto radiance=layer.emission_field;
      layer.emission_field=BakedEmissionField::generate_compact(target.painted->resolution(),[&](size_t at){
        auto value=radiance->texel(at);
        const float weight=at%3==1?.0025f:at%3==2?.59f:1.f;
        value.coverage*=weight;
        for(auto &k:value.legacy)k*=weight;
        for(auto &k:value.absolute)k*=weight;
        return value;
      });
    }
    target.painted=target.painted->snapshot();
    target.painted->clear_bake();
    target.painted->install_bake(std::move(layer));
  }
  if(immersive){
    target.transform.position={-.35f,-.10f,0};
    target.transform.scale=2.5f;
  }
  scene.validate();
  return scene;
}

void check_baked_polygon_normals(const Scene &before,const Scene &after){
  auto source=before.active();
  const auto &target=after.active();
  const auto bake=source.painted->baked(),output=target.painted->baked();
  check(output&&output->normal_interpretation==BakedNormalInterpretation::CanonicalMikk&&
        output->coverage==bake->coverage&&output->maps.color.rgba==bake->maps.pbr_color.rgba&&
        output->maps.metal_rough.rgba==bake->maps.metal_rough.rgba&&
        output->maps.emission.rgba==bake->maps.emission.rgba&&output->maps.pbr_color.rgba.empty(),
        "Converted Bake retains exact coverage, resolved color, ORM and emission under the editable layers");
  const auto baked_image=source.painted->preview(source.material);
  const auto converted_image=target.painted->preview(target.material);
  source.painted=source.painted->snapshot();
  source.painted->clear_bake();
  const auto source_world=AffineInteractionFrame(before.world_matrix(source.id));
  const auto target_world=AffineInteractionFrame(after.world_matrix(target.id));
  SourceBakeNormalOptions work;
  work.placement=&source_world;
  work.purpose=SourceBakeNormalPurpose::PolygonConversion;
  const auto model=source_bake_normals(source,{},work);
  const auto &a=source.painted->mesh(),&b=target.painted->mesh();
  const auto tangents=tangent_corners(b);
  const bool portable=bool(source.painted->normal_projection());
  const auto pose=source.deformation->preview(a);
  PosedNormalFrames original_columns;
  const auto frames=source.material_bindings->normal_frames;
  std::vector<Tangent> original_tangents;
  if(!portable){
    if(frames->canonical){
      NormalFrameLayout layout;
      layout.vertices=a.indices;
      layout.corners.resize(a.indices.size());
      std::iota(layout.corners.begin(),layout.corners.end(),0u);
      original_columns=normal_frame_preview(*frames,layout,source.deformation.get(),{},4);
      original_tangents=original_columns.tangents[2];
    }else original_tangents=tangent_corners(pose);
  }
  const auto r=target.painted->resolution();
  const auto bary=[](const Mesh &m,size_t face,float x,float y){
    const auto u=m.uv[m.indices[face*3]],v=m.uv[m.indices[face*3+1]],w=m.uv[m.indices[face*3+2]];
    const float ux=v[0]-u[0],uy=v[1]-u[1],vx=w[0]-u[0],vy=w[1]-u[1],det=ux*vy-uy*vx;
    if(std::abs(det)<1e-9f)return std::array{-1.f,-1.f,-1.f};
    const float s=x-u[0],t=y-u[1],q=(s*vy-t*vx)/det,d=(ux*t-uy*s)/det;
    return std::array{1-q-d,q,d};
  };
  const auto filtered=[](const Image &image,size_t offset){
    const auto at=offset*4;
    return std::array{image.rgba.at(at)/255.f,image.rgba.at(at+1)/255.f,image.rgba.at(at+2)/255.f,1.f};
  };
  double worst=0,largest_effect=0;
  size_t samples=0,fractional_samples=0;
  for(size_t y=0;y<r;++y)for(size_t x=0;x<r;++x){
    const auto at=y*r+x;
    if(!bake->coverage[at])continue;
    const float u=(x+.5f)/r,v=(y+.5f)/r;
    for(size_t f=0;f<a.indices.size()/3;++f){
      const auto bs=bary(a,f,u,v);
      if(std::ranges::min(bs)<.06f)continue;
      for(size_t g=0;g<b.indices.size()/3;++g){
        const auto bt=bary(b,g,u,v);
        if(std::ranges::min(bt)<.06f)continue;
        std::array<NormalBakeVertex,3> columns;
        for(size_t k=0;k<3;++k){
          const auto c=g*3+k;
          const auto n=placed_normal(target_world,b.normals[b.indices[c]]);
          const auto t=placed_tangent(target_world,tangents[c]);
          columns[k]=normal_bake_vertex(n,{t[0],t[1],t[2]},t[3],NormalVertexBitangent::RawCross);
        }
        const auto basis=normal_bake_basis(columns,{bt[0],bt[1],bt[2]},NormalFragmentBasis::RawColumns);
        const auto rgb=filtered(converted_image->normal,at);
        const auto actual=normalized(basis.t*(rgb[0]*2-1)+basis.b*(rgb[1]*2-1)+basis.n*(rgb[2]*2-1));
        const auto intrinsic=model(uint32_t(f),bs)[0];
        Vec3 expected;
        if(portable){
          expected=model.with_filtered_textures(uint32_t(f),bs,{filtered(baked_image->normal,at),{}})[0];
        }else{
          for(size_t k=0;k<3;++k){
            const auto c=f*3+k;
            const auto n=frames->canonical?original_columns.normals[2][c]:pose.normals[a.indices[c]];
            const auto t=placed_tangent(source_world,original_tangents[c]);
            columns[k]=normal_bake_vertex(placed_normal(source_world,n),{t[0],t[1],t[2]},t[3],
                                          NormalVertexBitangent::RawCross);
          }
          const auto old=normal_bake_basis(columns,{bs[0],bs[1],bs[2]},NormalFragmentBasis::RawColumns);
          const auto detail=filtered(bake->maps.normal,at);
          const auto baked_normal=normalized(old.t*(detail[0]*2-1)+old.b*(detail[1]*2-1)+old.n*(detail[2]*2-1));
          const auto weight=bake->coverage[at]/255.f;
          expected=normalized(intrinsic*(1-weight)+baked_normal*weight);
        }
        worst=std::max(worst,std::atan2(double(length(cross(actual,expected))),double(dot(actual,expected))));
        largest_effect=std::max(largest_effect,double(length(expected-intrinsic)));
        fractional_samples+=bake->coverage[at]<255;
        ++samples;
        break;
      }
      break;
    }
  }
  std::cout<<"BAKED_POLYGON_NORMAL samples="<<samples<<" fractional="<<fractional_samples
           <<" maximum_radians="<<worst<<" largest_effect="<<largest_effect<<std::endl;
  check(samples>100&&worst<.03&&largest_effect>.12,
        "The converted Bake retains visibly distinct normal detail at covered texel centers");
}

void check_prepared_polygon_color(const SculptObject &a,const SculptObject &b){
  const auto original=a.painted->preview(a.material);
  const auto current=b.painted->preview(b.material);
  const auto &rest=a.painted->mesh();
  const auto &expected=original->pbr_color;
  const auto &actual=current->color;
  check(actual.width==expected.width&&actual.height==expected.height,"Prepared color uses the same writable grid");
  unsigned samples=0,mask_disagreements=0;
  int maximum_byte_error=0;
  for(size_t c=0;c<rest.indices.size();c+=3){
    const auto u=rest.uv[rest.indices[c]],v=rest.uv[rest.indices[c+1]],w=rest.uv[rest.indices[c+2]];
    const float ux=v[0]-u[0],uy=v[1]-u[1],vx=w[0]-u[0],vy=w[1]-u[1];
    const float determinant=ux*vy-uy*vx;
    for(uint32_t y=0;y<actual.height;++y)for(uint32_t x=0;x<actual.width;++x){
      const float s=(x+.5f)/actual.width-u[0],t=(y+.5f)/actual.height-u[1];
      const float q=(s*vy-t*vx)/determinant,r=(ux*t-uy*s)/determinant;
      if(std::min({q,r,1-q-r})<.08f)continue;
      const auto off=(size_t(y)*actual.width+x)*4;
      for(size_t k=0;k<4;++k)
        maximum_byte_error=std::max(maximum_byte_error,std::abs(int(actual.rgba[off+k])-expected.rgba[off+k]));
      mask_disagreements+=(actual.rgba[off+3]/255.f>=a.material.alpha_cutoff)!=
                          (expected.rgba[off+3]/255.f>=a.material.alpha_cutoff);
      ++samples;
    }
  }
  std::cout<<"PREPARED_POLYGON_COLOR samples="<<samples<<" max_byte_error="<<maximum_byte_error
           <<" mask_disagreements="<<mask_disagreements<<std::endl;
  check(samples>100&&maximum_byte_error<=2&&!mask_disagreements,
        "Converted PBR RGBA and mask agree with the prepared viewport at covered texel centers");
}

void check_prepared_polygon(const Scene &before,const Scene &after){
  const auto &a=before.active(),&b=after.active();
  check(b.polygon&&b.polygon->origin&&!b.polygon->colors&&!b.deformation&&
        (!b.material_bindings||b.material_bindings->physical_emission)&&
        !b.painted->color_projection()&&!b.painted->normal_projection()&&
        b.painted->mesh().indices.size()>a.painted->mesh().indices.size(),
        "Accepted prepared material owns edited polygons and a single active PBR color path");
  check(b.material.color==a.material.color&&b.material.alpha==a.material.alpha&&
        b.material.alpha_cutoff==a.material.alpha_cutoff&&
        b.painted->active_layer()==a.painted->active_layer()&&
        b.painted->layers().size()==a.painted->layers().size(),
        "Material factors, mask policy and layer selection survive");
  size_t painted=0;
  for(size_t l=0;l<a.painted->layers().size();++l){
    const auto &old=a.painted->layers()[l],&current=b.painted->layers()[l];
    check(old.id==current.id&&old.name==current.name&&old.visible==current.visible&&old.opacity==current.opacity&&
          current.pbr_tiles.empty()&&current.tiles.size()==old.tiles.size(),
          "Prepared layer keeps its ID, order, opacity and visibility");
    for(size_t t=0;t<old.tiles.size();++t){
      if(bool(old.tiles[t])!=bool(current.tiles[t]))
        throw std::runtime_error("Prepared polygon conversion changed sparse tile allocation");
      if(!old.tiles[t])continue;
      for(size_t p=0;p<old.tiles[t]->pixels.size();++p){
        auto expected=old.tiles[t]->pixels[p];
        if(old.pbr_tiles[t])
          std::copy(old.pbr_tiles[t]->pixels[p].begin(),old.pbr_tiles[t]->pixels[p].end(),expected.data.begin());
        if(expected!=current.tiles[t]->pixels[p])
          throw std::runtime_error("Prepared polygon conversion changed a layer channel");
        if(expected.data[9])++painted;
      }
    }
  }
  check(painted>20,"Visible and hidden layers retain their exact prepared RGBA, channels, masks and coverage");

  check_prepared_polygon_color(a,b);
  check_polygon_normal_samples(before,after);
  if(a.painted->baked()) check_baked_polygon_normals(before,after);
  if(a.painted->has_physical_emission())check_polygon_hdr(a,b);
  auto restored=after;
  restore_polygon_origin(restored,b.id);
  check(restored.encode()==before.encode(),"Restore recovers the original color projection, both layer planes and live pose");
}

void check_cleared_polygon(const Scene &source,const Scene &accepted,const Scene &cleared){
  auto expected=accepted.snapshot();
  expected.active().painted->clear_bake();
  check(cleared.encode()==expected.encode(),"Clear Bake changes only the independently owned contribution");
  auto intrinsic=source.snapshot();
  intrinsic.active().painted->clear_bake();
  check_prepared_polygon_color(intrinsic.active(),cleared.active());
  check_polygon_normal_samples(source,cleared);
  if(intrinsic.active().painted->has_physical_emission())check_polygon_hdr(intrinsic.active(),cleared.active());
}

void prepared_polygon_workflow(const std::filesystem::path &out,bool normal,bool baked=false,bool extrude=false,bool hdr=false){
  std::filesystem::create_directories(out);
  const auto source=baked?baked_polygon_fixture(out/"source.glb",extrude,!extrude,normal,hdr):
                          prepared_polygon_fixture(out/"source.glb",normal);
  const auto original=source.encode();
  Document document;
  document.replace(source);
  check(refuses([&]{document.begin_polygon(false);},"Convert with retained source"),
        "Prepared polygon conversion requires the retained-source consent");
  const auto ready=[&]{
    if(!document.wait_polygon()||!document.frame().state->error.empty())
      throw std::runtime_error("Prepared polygon edit: "+document.frame().state->error);
  };
  const auto cut=[&]{
    document.begin_polygon(true);ready();
    if(extrude){
      document.polygon_pointer({0,0,.75f},{0,0,-1},PolygonAction::Pick);ready();
      document.edit_polygon(PolygonAction::Extrude);ready();
    }else{
      document.edit_polygon(PolygonAction::Edges);ready();
      document.edit_polygon(PolygonAction::SelectAll);ready();
      document.edit_polygon(PolygonAction::CutEdges);ready();
    }
    check(document.frame().state->polygon->changed,"Prepared material supports native polygon topology edits");
  };
  cut();document.end_polygon(false);ready();
  check(document.copy_scene().encode()==original&&!document.frame().state->can_undo,
        "Cancelling a changed prepared draft preserves the project exactly");
  cut();document.end_polygon(true);
  const auto project=out/"prepared-polygons.dsculpt";
  document.save_async(project).get();ready();
  if(!document.wait_mesh()||!document.frame().state->error.empty())
    throw std::runtime_error("Prepared polygon viewport: "+document.frame().state->error);
  const auto endpoint=Scene::load(project);
  check_prepared_polygon(source,endpoint);
  check(document.undo()&&document.copy_scene().encode()==original&&document.redo()&&
        document.copy_scene().encode()==endpoint.encode(),
        "Apply and ordered Save commit a single exact global history step");
  const auto glb=out/"prepared-polygons.glb";
  document.export_asset(glb).get();
  cgltf_options options{};
  cgltf_data *data=nullptr;
  auto parsed=cgltf_parse_file(&options,glb.c_str(),&data);
  std::unique_ptr<cgltf_data,decltype(&cgltf_free)> owner(data,&cgltf_free);
  check(parsed==cgltf_result_success&&cgltf_load_buffers(&options,data,glb.c_str())==cgltf_result_success&&
        cgltf_validate(data)==cgltf_result_success,"Independent glTF validates the converted prepared material");
  const auto &p=data->meshes[0].primitives[0];
  check(p.material->alpha_mode==cgltf_alpha_mode_mask&&p.material->normal_texture.texture&&
        p.material->pbr_metallic_roughness.base_color_texture.texture&&
        !cgltf_find_accessor(&p,cgltf_attribute_type_color,0),
        "Standard GLB uses the resolved PBR atlas, normal and alpha mask without a second vertex modulation");
  if(baked){
    const auto endpoint_bytes=endpoint.encode();
    if(hdr)check(Scene::load(glb).encode()==endpoint_bytes,
                 "The standard GLB FLOAT package reopens the edited polygon and its active Bake exactly");
    const auto package=out/"baked-editable.glb";
    document.export_asset(package,AssetExportFormat::EditableGlb256).get();
    check(Scene::load(package).encode()==endpoint_bytes,
          "Editable GLB retains the active bake and the original baked source on cold Open");
    check(document.frame().state->can_clear_bake,"Converted topology enables the ordinary Clear Bake command");
    document.clear_bake();
    const auto cleared_path=out/"cleared.dsculpt";
    document.save_async(cleared_path).get();
    if(!document.wait_asset()||!document.wait_mesh()||!document.frame().state->error.empty())
      throw std::runtime_error("Clear Bake: "+document.frame().state->error);
    const auto cleared=Scene::load(cleared_path);
    check_cleared_polygon(source,endpoint,cleared);
    check(document.undo()&&document.copy_scene().encode()==endpoint_bytes&&
          document.redo()&&document.copy_scene().encode()==cleared.encode(),
          "Clear Bake has exact Undo and Redo");
    if(hdr){
      Document repeated;
      repeated.replace(endpoint.snapshot());
      repeated.begin_polygon(false);
      const auto wait=[&]{
        if(!repeated.wait_polygon()||!repeated.frame().state->error.empty())
          throw std::runtime_error("Second FLOAT polygon edit: "+repeated.frame().state->error);
      };
      wait();
      repeated.edit_polygon(PolygonAction::Edges);wait();
      repeated.edit_polygon(PolygonAction::SelectAll);wait();
      repeated.edit_polygon(PolygonAction::CutEdges);wait();
      repeated.end_polygon(true);wait();
      const auto second=repeated.copy_scene();
      check(second.active().painted->mesh().indices.size()>endpoint.active().painted->mesh().indices.size(),
            "The converted FLOAT material can be edited again on its ordinary polygon workspace");
      check_polygon_hdr(endpoint.active(),second.active());
      repeated.restore_polygon_source();
      check(repeated.wait_asset()&&repeated.wait_mesh()&&repeated.frame().state->error.empty()&&
            repeated.copy_scene().encode()==original,
            "A second HDR topology edit retains the same complete first Restore source");
    }
    document.restore_polygon_source();
    check(document.wait_asset()&&document.wait_mesh()&&document.frame().state->error.empty()&&
          document.copy_scene().encode()==original,
          "Restore after Clear Bake recovers the exact original baked project");
  }
}

RetopoMesh refined_guide_patch(const Scene &source){
  const auto &rest=source.active().painted->mesh();
  const auto pose=source.active().deformation->preview(rest);
  const auto world=source.world_matrix(source.active().id);
  RetopoMesh patch;
  // Span both sides of the discontinuous source RGBA along separate charts.
  std::array<uint32_t,2> faces{};
  std::array<float,2> area{};
  for(size_t c=0;c<rest.indices.size();c+=3){
    const auto a=rest.positions[rest.indices[c]],b=rest.positions[rest.indices[c+1]],d=rest.positions[rest.indices[c+2]];
    const auto center=(a+b+d)/3;
    const auto side=size_t(center.y>center.x);
    const auto weight=length(cross(b-a,d-a));
    if(weight>area[side]){faces[side]=uint32_t(c/3);area[side]=weight;}
  }
  for(auto face:faces){
    std::array<Vec3,3> positions;
    for(size_t k=0;k<3;++k)positions[k]=pose.positions[pose.indices[face*3+k]];
    const auto center=(positions[0]+positions[1]+positions[2])/3;
    std::array<TopologyID,3> vertices;
    for(size_t k=0;k<3;++k){
      const auto p=positions[k]*.84f+center*.16f;
      const auto q=world.point({p.x,p.y,p.z});
      vertices[k]=patch.add_vertex({{float(q[0]),float(q[1]),float(q[2])}});
    }
    patch.add_face(vertices);
  }
  return patch;
}

void refined_retopology_workflow(const std::filesystem::path &out,bool baked){
  std::filesystem::create_directories(out);
  auto source=baked?baked_polygon_fixture(out/"original.glb",false,true,true,true):
                    refined_polygon_fixture(out/"original.glb");
  const auto id=source.active().id;
  const auto original=source.encode();
  const auto &rest=source.active().painted->mesh();
  const auto pose=source.active().deformation->preview(rest);
  const auto world=source.world_matrix(id);
  const auto patch=refined_guide_patch(source);
  auto cancelled=source.snapshot();
  size_t polls=0;
  check(refuses([&]{publish_retopology(cancelled,patch,id,{},[&]{return ++polls>30;});},"cancelled")&&
        cancelled.encode()==original,"Cancelled refined retopology leaves every guide owner and edit exact");
  auto scene=source.snapshot();
  const auto target=publish_retopology(scene,patch,id,{});
  check(scene.active().retopology->source==id&&!scene.object(id).visible&&
        scene.object(id).painted->mesh_owner()==source.active().painted->mesh_owner()&&
        scene.object(id).material_bindings==source.active().material_bindings&&
        scene.object(id).deformation==source.active().deformation,
        "Retopology retains the exact guide pose, layers and refined material beneath a separate editable patch");
  const auto &object=scene.active();
  const auto &paint=*object.painted;
  check(paint.source_maps()&&paint.source_maps()->color.image&&paint.source_maps()->normal.image&&
        paint.source_maps()->metal_rough.image&&paint.source_maps()->occlusion.image&&
        !paint.color_projection()&&!paint.normal_projection()&&!paint.source_maps()->uses_alternate_uv()&&
        object.material.alpha==source.active().material.alpha&&object.material.alpha_cutoff==source.active().material.alpha_cutoff,
        "The patch owns intrinsic UV0 maps, its original mask policy and no duplicate vertex tint");
  check(paint.layers().size()==source.active().painted->layers().size()&&
        std::ranges::equal(paint.layers(),source.active().painted->layers(),[](const auto &a,const auto &b){
          return a.id==b.id&&a.name==b.name&&a.visible==b.visible&&a.opacity==b.opacity;
        }),"Retopology preserves layer order, names, opacity and visibility");
  const auto &grid=paint.mesh();
  const auto &image=*paint.source_maps()->color.image;
  SurfaceQuery query(pose);
  const auto colors=refined_vertex_colors(rest,*source.active().material_bindings);
  PaintSourceTexture prepared_color;
  if(const auto projection=source.active().painted->color_projection()){
    prepared_color.image=projection->vertex_rgba;
    prepared_color.wrap_s=prepared_color.wrap_t=33071;
    prepared_color.min_filter=prepared_color.mag_filter=9729;
  }
  const auto inverse=world.inverse();
  const auto frame=AffineInteractionFrame(world);
  auto intrinsic=source.active();intrinsic.painted=intrinsic.painted->snapshot();intrinsic.painted->clear_bake();
  SourceBakeNormalOptions options;options.placement=&frame;options.purpose=SourceBakeNormalPurpose::PolygonConversion;
  const auto normals=source_bake_normals(intrinsic,{},options);
  size_t compared=0,mask_disagreements=0;
  double max_alpha=0,max_angle=0;
  for(size_t face=0;face<grid.indices.size()/3;++face){
    std::array<Vec3,3> positions;
    std::array<std::array<float,2>,3> uv;
    for(size_t k=0;k<3;++k){const auto v=grid.indices[3*face+k];positions[k]=grid.positions[v];uv[k]=grid.uv[v];}
    const auto basis=polygon_geometry_frame(positions,uv,AffineTransform{}).basis;
    const float ux=uv[1][0]-uv[0][0],uy=uv[1][1]-uv[0][1],vx=uv[2][0]-uv[0][0],vy=uv[2][1]-uv[0][1];
    const float det=ux*vy-uy*vx;
    for(uint32_t y=0;y<image.height;++y)for(uint32_t x=0;x<image.width;++x){
      const float s=(x+.5f)/image.width-uv[0][0],t=(y+.5f)/image.height-uv[0][1];
      const float b=(s*vy-t*vx)/det,d=(t*ux-s*uy)/det,a=1-b-d;
      if(std::min({a,b,d})<.12f)continue;
      const auto p=positions[0]*a+positions[1]*b+positions[2]*d;
      const auto local=inverse.point({p.x,p.y,p.z});
      const auto hit=query.closest({float(local[0]),float(local[1]),float(local[2])});
      const auto weights=hit.barycentric;
      float alpha=0;
      const auto &maps=*source.active().painted->source_maps();
      if(prepared_color.image)alpha=sample_surface_texture(rest,maps,prepared_color,hit.triangle,weights,false)[3];
      else for(size_t k=0;k<3;++k)alpha+=colors[rest.indices[3*hit.triangle+k]][3]*weights[k];
      alpha*=sample_surface_texture(rest,maps,maps.color,hit.triangle,weights,true)[3];
      const auto at=(size_t(y)*image.width+x)*4;
      const float actual_alpha=image.rgba[at+3]/255.f;
      max_alpha=std::max(max_alpha,std::abs(double(actual_alpha)-alpha));
      const auto material_alpha=object.material.color[3];
      const auto cutoff=object.material.alpha_cutoff;
      mask_disagreements+=(alpha*material_alpha>=cutoff)!=(actual_alpha*material_alpha>=cutoff);
      const auto &normal=*paint.source_maps()->normal.image;
      const auto actual=normal_bake_evaluate(basis,{normal.rgba[at],normal.rgba[at+1],normal.rgba[at+2],normal.rgba[at+3]});
      const auto expected=normals(hit.triangle,weights)[0];
      max_angle=std::max(max_angle,std::atan2(double(length(cross(actual,expected))),double(dot(actual,expected))));
      ++compared;
    }
  }
  std::cout<<"REFINED_RETOPO samples="<<compared<<" alpha_error="<<max_alpha<<" normal_error_radians="<<max_angle
           <<" mask_disagreements="<<mask_disagreements<<std::endl;
  check(compared>100&&max_alpha<.04&&max_angle<.035&&!mask_disagreements,
        "Both chart interiors preserve source alpha and the posed artist normals within the sampled bounds");
  if(baked){
    check(object.material_bindings&&object.material_bindings->physical_emission==source.active().material_bindings->physical_emission&&
          paint.baked()&&paint.baked()->emission_field&&paint.baked()->maps.emission.rgba.empty(),
          "The new patch keeps absolute material emission and independent FLOAT Bake");
    check(std::ranges::count_if(paint.layers(),[](const auto &layer){return !layer.emission_tiles.empty();})==2,
          "Visible and hidden FLOAT paint remain editable after UV projection");
    const auto field=paint.baked()->emission_field;
    float peak=0,lowest_positive_coverage=1;
    for(size_t at=0;at<size_t(paint.resolution())*paint.resolution();++at){
      const auto sample=field->texel(at);
      if(sample.coverage>0){
        peak=std::max(peak,sample.absolute[0]/sample.coverage);
        lowest_positive_coverage=std::min(lowest_positive_coverage,sample.coverage);
      }
    }
    std::cout<<"RETOPO_FLOAT peak="<<peak<<" minimum_positive_coverage="<<lowest_positive_coverage<<std::endl;
    check(peak>1&&lowest_positive_coverage<.1f,"Projected Bake keeps unclipped radiance and sub-byte coverage");
    auto cleared=scene.snapshot();auto &p=*cleared.active().painted;
    const auto tiles=p.layers();const auto maps=p.source_maps();
    p.clear_bake();
    check(!p.baked()&&p.source_maps()==maps&&std::ranges::equal(p.layers(),tiles,[](const auto &a,const auto &b){
          return a.emission_tiles==b.emission_tiles&&a.tiles==b.tiles;
        }),"Clear Bake removes its separate contribution and leaves FLOAT layers and intrinsic maps exact");
  }else check(!paint.baked(),"Unbaked refined source does not invent a clearable Bake");
  const auto file=out/"first.dsculpt";scene.save(file);
  auto reopened=Scene::load(file);
  check(reopened.encode()==scene.encode(),"Native cold Open recovers both the refined guide and editable retopology");
  auto next=patch;next.subdivide_edge(next.edges().begin()->first);
  const auto second=publish_retopology(reopened,next,id,{});
  check(reopened.active().id==second&&reopened.active().retopology->topology.vertices().size()>patch.vertices().size()&&
        reopened.active().painted->source_maps()&&bool(reopened.active().painted->baked())==baked,
        "A second edit transports the native mapped patch and independently retains Bake ownership");
  Document document;document.replace(scene.snapshot());
  const auto glb=out/"patch.glb";document.export_asset(glb).get();
  cgltf_options gltf_options{};
  cgltf_data *data=nullptr;
  const auto parsed=cgltf_parse_file(&gltf_options,glb.c_str(),&data);
  std::unique_ptr<cgltf_data,decltype(&cgltf_free)> exported(data,&cgltf_free);
  check(parsed==cgltf_result_success&&cgltf_load_buffers(&gltf_options,data,glb.c_str())==cgltf_result_success&&
        cgltf_validate(data)==cgltf_result_success&&data->meshes_count==1&&data->meshes[0].primitives_count==1&&
        data->meshes[0].primitives[0].indices->count==6,
        "Independent glTF validates the visible Standard patch");
  if(baked){
    check(Scene::load(glb).encode()==scene.encode(),"The Standard GLB FLOAT package recovers the patch and guide exactly");
    const auto editable=out/"patch-editable.glb";
    document.export_asset(editable,AssetExportFormat::EditableGlb256).get();
    check(Scene::load(editable).encode()==scene.encode(),"Editable GLB retains both authoring endpoints on cold Open");
  }
}

enum class RetopoToonCase { ColorPaint, Tint, TintedEmission, Animated, TintedColorPaint, TwoSided };

Scene refined_mtoon_retopology_guide(const std::filesystem::path &file,RetopoToonCase mode,bool portable_normals=false){
  const bool tint=mode!=RetopoToonCase::ColorPaint && mode!=RetopoToonCase::TwoSided;
  const bool color=mode==RetopoToonCase::ColorPaint || mode==RetopoToonCase::TintedColorPaint;
  const int material=mode==RetopoToonCase::Animated?2:mode==RetopoToonCase::TwoSided?4:3;
  auto source=imported_fixture(file,color,color,tint,false,false,material,portable_normals);
  const auto id=source.active().id;
  for(const auto &object:source.objects())if(object.id!=id)source.object(object.id).visible=false;
  ShapeKeyEdit edit;
  edit.action=ShapeKeyAction::Mirror;
  edit.mirror_frames=ShapeKeyMirrorFrames::RefinedSurface;
  edit.name="Retopology guide";
  author_shapekey(source,id,edit);
  if(mode==RetopoToonCase::TintedEmission)add_polygon_hdr_paint(source.active());
  return source;
}

Scene refined_mtoon_baked_guide(const std::filesystem::path &file,bool portable_normals=false){
  auto scene=refined_mtoon_retopology_guide(file,RetopoToonCase::ColorPaint,portable_normals);
  const auto id=scene.active().id;
  const auto posed=scene.active().deformation;
  auto rest=std::make_shared<DeformationState>(*posed);
  std::ranges::fill(rest->morph_weights,0.f);
  scene.active().deformation=rest;
  const auto donor=scene.duplicate(id);
  auto &source=scene.object(donor);
  auto material=std::make_shared<SourceMaterialBindings>(*source.material_bindings);
  material->material.parameters.normal_scale=.22f;
  source.material_bindings=std::move(material);
  source.material.emissive={7.f,.0025f,2.f};
  source.visible=false;
  scene.select(id);
  ObjectBakeSettings settings;
  settings.corresponding_topology=true;
  settings.ao_samples=0;
  settings.padding=2;
  bake_object(scene,donor,settings);
  auto &guide=scene.active();
  check(guide.painted->baked()&&guide.painted->baked()->emission_field&&
        !guide.painted->baked()->maps.mtoon_normal.rgba.empty()&&
        guide.painted->baked()->maps.normal.rgba!=guide.painted->baked()->maps.mtoon_normal.rgba,
        "Actual Bake creates distinct normal roles and FLOAT radiance on a refined MToon target");
  // Protected coverage exercises weighted filtering instead of a full hit.
  auto bake=*guide.painted->baked();
  for(size_t i=0;i<bake.coverage.size();++i)
    if(bake.coverage[i])bake.coverage[i]=i%3==0?71:211;
  guide.painted=guide.painted->snapshot();
  guide.painted->clear_bake();
  guide.painted=install_source_bake(*guide.painted,std::move(bake),{});
  guide.deformation=posed;
  scene.validate();
  return scene;
}

void refined_mtoon_baked_retopology(const std::filesystem::path &out){
  std::filesystem::create_directories(out);
  auto source=refined_mtoon_baked_guide(out/"original.glb");
  const auto &guide=source.active();
  const auto id=guide.id;
  const auto original=source.encode();
  auto cleared=source.snapshot();
  cleared.active().painted=cleared.active().painted->snapshot();
  cleared.active().painted->clear_bake();
  const auto patch=refined_guide_patch(source);
  auto scene=source.snapshot();
  const auto target=publish_retopology(scene,patch,id,{});
  publish_retopology(cleared,patch,id,{});
  const auto &after=scene.active();
  check(after.painted->baked()&&after.painted->baked()->emission_field&&after.bake_recipe==guide.bake_recipe&&
        after.painted->baked()->maps.normal.rgba!=after.painted->baked()->maps.mtoon_normal.rgba&&
        scene.object(id).painted->baked()==guide.painted->baked()&&source.encode()==original,
        "Retopology preserves both normal planes and FLOAT Bake without touching the refined guide");
  const auto &bake=*after.painted->baked();
  const auto &old=*guide.painted->baked();
  const auto &paint=*after.painted;
  const auto &source_paint=*guide.painted;
  const auto &mesh=paint.mesh();
  const auto pose=guide.deformation->preview(source_paint.mesh());
  const auto old_frame=AffineInteractionFrame(source.world_matrix(id));
  const auto new_frame=AffineInteractionFrame(scene.world_matrix(target));
  const SurfaceQuery query(pose);
  const auto old_tangent=tangent_corners(pose),new_tangent=tangent_corners(mesh);
  const auto basis=[](const Mesh &m,std::span<const Tangent> tangents,const AffineInteractionFrame &frame,
                      size_t face,std::array<float,3> w){
    std::array<NormalBakeVertex,3> corners;
    for(size_t k=0;k<3;++k){
      const auto c=face*3+k;
      const auto t=placed_tangent(frame,tangents[c]);
      corners[k]=normal_bake_vertex(placed_normal(frame,m.normals[m.indices[c]]),{t[0],t[1],t[2]},t[3],
          NormalVertexBitangent::RawCross);
    }
    return normal_bake_basis(corners,{w[0],w[1],w[2]},NormalFragmentBasis::RawColumns);
  };
  const auto inside=EmissionExportAccess::writable_padding(paint);
  const auto source_padding=EmissionExportAccess::writable_padding(source_paint);
  double max_normal_error=0,max_coverage_error=0;
  size_t samples=0,distinct=0;
  for(size_t at=0;at<inside.size();++at){
    if(inside[at]!=int32_t(at)||!bake.coverage[at])continue;
    const auto [f,w]=EmissionExportAccess::writable_sample(paint,at);
    if(std::ranges::min(w)<.12f)continue;
    Vec3 p{};
    for(size_t k=0;k<3;++k)p+=mesh.positions[mesh.indices[3*f+k]]*w[k];
    const auto point=new_frame.world().point({p.x,p.y,p.z});
    const auto nearest=query.nearest_result({float(point[0]),float(point[1]),float(point[2])},old_frame.world(),
                                            SurfaceQueryOptions{.closest_maximum=.005f});
    if(!nearest)throw std::runtime_error("Projected Bake sample is outside its authored guide");
    const auto &hit=nearest->surface;
    std::array<float,2> uv{};
    for(size_t k=0;k<3;++k){
      const auto q=pose.uv[pose.indices[3*hit.triangle+k]];
      for(size_t axis=0;axis<2;++axis)uv[axis]+=q[axis]*hit.barycentric[k];
    }
    const auto taps=paint_bilinear_taps(source_paint.resolution(),uv,source_padding,false);
    const auto before_basis=basis(pose,old_tangent,old_frame,hit.triangle,hit.barycentric);
    const auto after_basis=basis(mesh,new_tangent,new_frame,f,w);
    std::array<Vec3,2> directions;
    for(size_t role=0;role<2;++role){
      const auto &input=role?old.maps.mtoon_normal:old.maps.normal;
      const auto &output=role?bake.maps.mtoon_normal:bake.maps.normal;
      Vec3 normal{};
      float coverage=0;
      for(const auto &tap:taps){
        const auto *rgba=input.rgba.data()+tap.texel*4;
        const float amount=float(tap.weight)*old.coverage[tap.texel]/255.f;
        coverage+=amount;
        normal+=Vec3{rgba[0]/127.5f-1,rgba[1]/127.5f-1,rgba[2]/127.5f-1}*amount;
      }
      const auto expected=normalized(before_basis.t*normal.x+before_basis.b*normal.y+before_basis.n*normal.z);
      const auto *p=output.rgba.data()+at*4;
      auto actual=normal_bake_evaluate(after_basis,{p[0],p[1],p[2],p[3]});
      directions[role]=actual;
      max_normal_error=std::max(max_normal_error,std::atan2(double(length(cross(expected,actual))),double(dot(expected,actual))));
      max_coverage_error=std::max(max_coverage_error,std::abs(bake.coverage[at]/255.-coverage));
    }
    distinct+=length(directions[0]-directions[1])>.05f;
    ++samples;
  }
  std::cout<<"PAIRED_RETOPO samples="<<samples<<" distinct="<<distinct<<" coverage_error="<<max_coverage_error
           <<" normal_error_radians="<<max_normal_error<<std::endl;
  check(samples>100&&distinct>100&&max_coverage_error<.0021&&max_normal_error<.02,
        "Both roles reproduce the weighted posed normal within their encoding bounds");
  const auto native=out/"patch.dsculpt";
  scene.save(native);
  auto reopened=Scene::load(native);
  check(reopened.encode()==scene.encode(),"Cold Open preserves the baked guide and editable patch exactly");
  auto next=patch;next.subdivide_edge(next.edges().begin()->first);
  publish_retopology(reopened,next,id,{});
  check(reopened.active().painted->baked()&&reopened.active().painted->baked()->emission_field&&
        !reopened.active().painted->baked()->maps.mtoon_normal.rgba.empty(),
        "A subsequent topology change carries both normal roles and FLOAT Bake");
  Document document;document.replace(scene.snapshot());
  const auto editable=out/"patch-editable.glb";
  document.export_asset(editable,AssetExportFormat::EditableGlb256).get();
  check(Scene::load(editable).encode()==scene.encode(),"Editable GLB reopens both raw normal planes and the guide");
  document.clear_bake();
  check(document.wait_asset()&&document.wait_mesh()&&document.frame().state->error.empty(),
        "Clear Bake completes through the normal asset worker");
  const auto current=document.copy_scene();
  const auto &paint_after=*current.active().painted;
  const auto &plain=*cleared.active().painted;
  check(!paint_after.baked()&&paint_after.source_maps()->normal.image->rgba==plain.source_maps()->normal.image->rgba&&
        current.active().material_bindings->roles[size_t(MToonSlot::Normal)].image->rgba==
        cleared.active().material_bindings->roles[size_t(MToonSlot::Normal)].image->rgba&&
        std::ranges::equal(paint_after.layers(),paint.layers(),[](const auto &a,const auto &b){return a.tiles==b.tiles;})&&
        document.undo()&&document.copy_scene().encode()==scene.encode(),
        "Clear Bake reveals the same intrinsic textures and layer bytes, and Undo restores both planes");
}

void check_paired_bake_cells(const BakedTextures &original,const BakedTextures &current){
  const auto from=original.maps.color.width,to=current.maps.color.width;
  check(to>=from&&to%from==0&&current.maps.mtoon_normal.width==to&&
        current.maps.normal.width==to&&current.maps.mtoon_normal.rgba!=current.maps.normal.rgba,
        "Both distinct normal planes own the resized Bake grid");
  const auto scale=to/from;
  const std::array planes{std::pair{&original.maps.color,&current.maps.color},
      std::pair{&original.maps.metal_rough,&current.maps.metal_rough},
      std::pair{&original.maps.normal,&current.maps.normal},
      std::pair{&original.maps.mtoon_normal,&current.maps.mtoon_normal},
      std::pair{&original.maps.emission,&current.maps.emission}};
  bool equal=bool(original.emission_field)==bool(current.emission_field);
  for(uint32_t y=0;y<to&&equal;++y)for(uint32_t x=0;x<to&&equal;++x){
    const size_t src=size_t(y/scale)*from+x/scale,dst=size_t(y)*to+x;
    equal=current.coverage[dst]==original.coverage[src];
    for(auto [old,now]:planes)if(!old->rgba.empty())
      equal&=std::equal(old->rgba.data()+4*src,old->rgba.data()+4*src+4,now->rgba.data()+4*dst);
    if(original.emission_field){
      const auto a=original.emission_field->texel(src),b=current.emission_field->texel(dst);
      equal&=a.coverage==b.coverage&&a.legacy==b.legacy&&a.absolute==b.absolute;
    }
  }
  check(equal,"Independent normal, material, coverage and emission cells match their exact parent footprints");
}

void refined_mtoon_bake_resize(const std::filesystem::path &out){
  std::filesystem::create_directories(out);
  auto source=refined_mtoon_baked_guide(out/"guide.glb");
  const auto id=source.active().id;
  const auto patch=refined_guide_patch(source);
  const auto target=publish_retopology(source,patch,id,{});
  const auto original=source.encode();
  const auto &before=source.active();
  const auto &base_bake=*before.painted->baked();
  source.save(out/"patch-64.dsculpt");
  Document doc;
  doc.replace(source.snapshot());
  const auto resize=[&](uint32_t resolution,const std::filesystem::path &save){
    check(doc.wait_mesh()&&doc.can_resize_native_paint(),"The native paint resolution control admits the paired Bake");
    TextureSetEdit edit;
    edit.action=TextureSetAction::Resolution;
    edit.resolution=resolution;
    doc.edit_texture_set(edit);
    doc.save_async(save).get();
    check(doc.wait_asset()&&doc.wait_mesh()&&doc.frame().state->error.empty(),
          "Resize completes through the normal asset worker with an ordered Save");
    return doc.copy_scene();
  };
  const auto grown=resize(128,out/"patch-128.dsculpt");
  const auto &after=grown.active();
  const auto up=grown.encode();
  check(after.id==target&&after.painted->resolution()==128&&after.retopology==before.retopology&&
        after.painted->mesh_owner()==before.painted->mesh_owner()&&
        after.painted->source_maps()==before.painted->source_maps()&&after.material_bindings==before.material_bindings&&
        after.bake_recipe==before.bake_recipe&&
        grown.object(id).painted->baked()==source.object(id).painted->baked(),
        "Resize keeps topology, material, source guide, and Bake recipe owners");
  const auto &large=*after.painted->baked();
  check_paired_bake_cells(base_bake,large);
  check(Scene::load(out/"patch-128.dsculpt").encode()==up&&doc.undo()&&doc.copy_scene().encode()==original&&
        doc.redo()&&doc.copy_scene().encode()==up,"Native Open and one Undo/Redo restore both resized endpoints exactly");
  const auto asset=out/"patch-resized-editable.glb";
  doc.export_asset(asset,AssetExportFormat::EditableGlb256).get();
  check(Scene::load(asset).encode()==up,"Editable GLB restores both resized normals and the independent paint stack");
  const auto down=resize(64,out/"patch-reduced.dsculpt");
  check_paired_bake_cells(base_bake,*down.active().painted->baked());
  check(doc.undo()&&doc.copy_scene().encode()==up,"Undo after GPU reduction restores the full enlarged patch");
  doc.clear_bake();
  check(doc.wait_asset()&&doc.wait_mesh()&&doc.frame().state->error.empty()&&
        !doc.copy_scene().active().painted->baked()&&doc.undo()&&doc.copy_scene().encode()==up,
        "Clear Bake and Undo work on the resized Bake without modifying the guide");

  // Exercise an actual reduction of a varying second normal plane. Its RMS
  // loss alone exceeds the limit even when all other source planes match.
  auto contrasted=grown.snapshot();
  auto paint=contrasted.active().painted->snapshot();
  auto sharp=*paint->baked();
  std::ranges::fill(sharp.coverage,uint8_t(255));
  for(size_t i=0;i<sharp.coverage.size();++i)
    sharp.maps.mtoon_normal.rgba[4*i]=i%2==0?88:168;
  paint->clear_bake();
  paint->install_bake(std::move(sharp));
  contrasted.active().painted=std::move(paint);
  const auto sharp_state=contrasted.encode();
  check(refuses([&]{resample_native_texture_grid(contrasted,target,{64,1,.1});},"baked material, normals and emission")&&
        contrasted.encode()==sharp_state,"A downsize cannot hide MToon normal loss behind the unaffected planes");
  check(resample_native_texture_grid(contrasted,target,{64,1,1}).changed&&
        std::ranges::all_of(std::views::iota(size_t(0),size_t(64*64)),[&](size_t at){
          return contrasted.active().painted->baked()->maps.mtoon_normal.rgba[4*at]==128;
        }),"Relaxed quality independently returns the MToon direction's expected linear average");
  auto legacy=large;
  legacy.emission_field.reset();
  legacy.maps.emission={128,128,std::vector<uint8_t>(128*128*4,87)};
  const std::array<size_t,4> footprint{0,1,128,129};
  const uint8_t coverage[]{32,96,160,224},core[]{11,43,127,245},toon[]{205,188,84,17};
  for(size_t i=0;i<footprint.size();++i){
    const auto at=footprint[i];
    legacy.coverage[at]=coverage[i];
    legacy.maps.normal.rgba[4*at]=core[i];
    legacy.maps.mtoon_normal.rgba[4*at]=toon[i];
  }
  TextureSetResolutionReport legacy_report;
  const auto coarse=resample_native_bake_grid(legacy,128,{64,1,1},{},legacy_report,false,false);
  check(coarse->coverage[0]==128&&coarse->maps.normal.rgba[0]==156&&coarse->maps.mtoon_normal.rgba[0]==82&&
        coarse->maps.emission.rgba[0]==87&&!coarse->emission_field,
        "Unequal coverage weights both normal directions independently alongside legacy RGB8 emission");
  auto cancelled=grown.snapshot();
  TextureSetLimits limits;
  limits.cancelled=[]{return true;};
  check(refuses([&]{resample_native_texture_grid(cancelled,target,{64},limits);},"cancelled")&&
        cancelled.encode()==up,"Cancellation preserves both Bake planes and the complete original scene");
}

void native_paired_bake_donor(const std::filesystem::path &out){
  std::filesystem::create_directories(out);
  auto scene=refined_mtoon_baked_guide(out/"guide.glb");
  const auto guide=scene.active().id;
  const auto donor=publish_retopology(scene,refined_guide_patch(scene),guide,{});
  auto &source=scene.active();
  source.name="Paired native donor";
  auto material=std::make_shared<SourceMaterialBindings>(*source.material_bindings);
  auto &normal=material->material.textures[size_t(MToonSlot::Normal)];
  normal.rotation=.31f;
  normal.offset={.05f,.1f};
  normal.scale={.77f,1.2f};
  source.material_bindings=std::move(material);
  auto event=*source.painted->baked();
  // Keep the authored normals, but make unbaked, partially baked and fully
  // baked regions equally observable. Arbitrary bytes in the protected area
  // must never bleed into a filtered normal on either material.
  for(size_t i=0;i<event.coverage.size();++i)if(event.coverage[i]){
    const auto stripe=i%event.maps.normal.width%16;
    if(stripe<4){
      event.coverage[i]=0;
      event.maps.normal.rgba[4*i]=255;
      event.maps.mtoon_normal.rgba[4*i]=0;
    }else if(stripe<8)event.coverage[i]=255;
  }
  source.painted->clear_bake();
  source.painted->install_bake(std::move(event));
  const auto target=scene.duplicate(donor);
  scene.active().name="Paired Bake recipient";
  scene.object(donor).visible=false;
  scene.active().painted->clear_bake();
  scene.active().bake_recipe.reset();
  check(resample_native_texture_grid(scene,target,{128}).changed,"A separate recipient owns the larger writable atlas");
  const auto original=scene.encode();
  scene.save(out/"input.dsculpt");
  Document doc;
  doc.replace(scene.snapshot());
  ObjectBakeSettings options;
  options.ao_samples=0;
  options.padding=2;
  check(doc.wait_mesh(),"The Bake recipient's viewport is ready");
  const auto frame=doc.frame();
  const auto &sources=frame.state->bake_sources;
  check(std::ranges::find(sources,donor)!=sources.end(),
        "Document lists the paired native patch as a real Bake donor");
  doc.bake_from_object(donor,options);
  const auto file=out/"baked.dsculpt";
  doc.save_async(file).get();
  check(doc.wait_asset()&&doc.wait_mesh()&&doc.frame().state->error.empty(),
        "The ordinary asset worker projects from the native paired donor and saves");
  const auto result=doc.copy_scene();
  const auto &before=*scene.object(donor).painted;
  const auto &after=result.active();
  const auto &bake=*after.painted->baked();
  check(after.id==target&&after.bake_recipe&&after.bake_recipe->source.object==donor&&
        after.painted->mesh_owner()==scene.active().painted->mesh_owner()&&
        result.object(donor).painted->baked()==before.baked()&&
        result.object(donor).painted->source_maps()==before.source_maps()&&
        result.object(donor).material_bindings==scene.object(donor).material_bindings&&
        bake.emission_field&&bake.maps.mtoon_normal.rgba!=bake.maps.normal.rgba,
        "Both projected normal maps and FLOAT radiance own the recipient and retain the exact donor fields");

  const auto &mesh=before.mesh();
  const auto tangents=tangent_corners(mesh);
  const auto &maps=*before.source_maps();
  const auto &typed=*scene.object(donor).material_bindings;
  const auto &event_in=*before.baked();
  const auto &paint=*after.painted;
  const auto owners=EmissionExportAccess::writable_padding(paint);
  const auto donor_owners=EmissionExportAccess::writable_padding(before);
  std::array<size_t,3> coverage_bins{};
  double maximum_angle=0,maximum_separation=0;
  for(size_t at=0;at<owners.size();++at){
    if(owners[at]!=int32_t(at)||!bake.coverage[at])continue;
    const auto [face,w]=EmissionExportAccess::writable_sample(paint,at);
    if(std::ranges::min(w)<.12f)continue;
    std::array<Vec3,3> positions;
    std::array<std::array<float,2>,3> uvs;
    std::array<float,2> uv{};
    for(size_t k=0;k<3;++k){
      const auto v=mesh.indices[3*face+k];
      positions[k]=mesh.positions[v];uvs[k]=mesh.uv[v];
      for(size_t c=0;c<2;++c)uv[c]+=uvs[k][c]*w[k];
    }
    const auto frame=tangent_frame(mesh,tangents,face,w);
    const auto N=normalized(frame.normal);
    const auto taps=paint_bilinear_taps(before.resolution(),uv,donor_owners,true);
    float coverage=0;
    for(const auto &tap:taps)coverage+=float(tap.weight)*event_in.coverage[tap.texel]/255.f;
    ++coverage_bins[coverage<1e-6f?0:coverage>.999999f?2:1];
    std::array<Vec3,2> actual;
    for(size_t role=0;role<2;++role){
      constexpr auto slot=MToonSlot::Normal;
      auto view=role?typed.roles[size_t(slot)]:maps.normal;
      const auto map_uv=[&](std::array<float,2> q){
        if(role)return mtoon_uv(typed.material,slot,q,0);
        const auto &a=view.uv_transform;
        return std::array{a[0]*q[0]+a[1]*q[1]+a[4],a[2]*q[0]+a[3]*q[1]+a[5]};
      };
      const auto a=map_uv(uvs[0]),b=map_uv(uvs[1]),c=map_uv(uvs[2]);
      const float u=b[0]-a[0],v=b[1]-a[1],s=c[0]-a[0],t=c[1]-a[1],det=u*t-v*s;
      const auto e1=positions[1]-positions[0],e2=positions[2]-positions[0];
      const auto x=(e1*t-e2*v)/det,y=(e2*u-e1*s)/det;
      const auto T=normalized(x-N*dot(N,x));
      const auto B=cross(N,T)*(dot(cross(N,T),y)<0?-1.f:1.f);
      const auto q=map_uv(uv);
      view.uv_transform={1,0,0,1,0,0};
      const auto sample=sample_source_texture(view,q[0],q[1],false);
      const auto gain=role?typed.material.parameters.normal_scale:maps.normal_scale;
      auto expected=normalized(T*((sample[0]*2-1)*gain)+B*((sample[1]*2-1)*gain)+N*(sample[2]*2-1));
      if(coverage>1e-6f){
        const auto &image=role?event_in.maps.mtoon_normal:event_in.maps.normal;
        Vec3 weighted{};
        for(const auto &tap:taps){
          const auto *p=image.rgba.data()+4*tap.texel;
          const float weight=float(tap.weight)*event_in.coverage[tap.texel]/255.f;
          weighted+=Vec3{p[0]/127.5f-1,p[1]/127.5f-1,p[2]/127.5f-1}*weight;
        }
        expected=normalized(expected*(1-coverage)+frame.to_world(weighted)*coverage);
      }
      const auto &image=role?bake.maps.mtoon_normal:bake.maps.normal;
      const auto *p=image.rgba.data()+4*at;
      actual[role]=frame.to_world({p[0]/127.5f-1,p[1]/127.5f-1,p[2]/127.5f-1});
      maximum_angle=std::max(maximum_angle,std::atan2(double(length(cross(expected,actual[role]))),
                                                   double(dot(expected,actual[role]))));
    }
    maximum_separation=std::max(maximum_separation,double(length(actual[0]-actual[1])));
  }
  std::cout<<"NATIVE_PAIRED_DONOR coverage="<<coverage_bins[0]<<','<<coverage_bins[1]<<','<<coverage_bins[2]
      <<" maximum_angle="<<maximum_angle<<" maximum_separation="<<maximum_separation<<std::endl;
  check(std::ranges::min(coverage_bins)>100&&maximum_angle<.012&&maximum_separation>.1,
        "An independent oracle verifies distinct normals at zero, partial and full coverage");
  const auto encoded=result.encode();
  check(Scene::load(file).encode()==encoded&&doc.undo()&&doc.copy_scene().encode()==original&&
        doc.redo()&&doc.copy_scene().encode()==encoded,"Cold Open and one Undo and Redo preserve both endpoints");
  const auto editable=out/"baked-editable.glb";
  doc.export_asset(editable,AssetExportFormat::EditableGlb256).get();
  check(Scene::load(editable).encode()==encoded,"Editable GLB keeps the complete paired donor and recipient");
  auto interactive=scene.snapshot();
  interactive.active().bake_recipe=capture_bake_recipe(interactive,donor,options);
  interactive.save(out/"interactive.dsculpt");
  auto shared=scene.snapshot();
  const auto distant=shared.duplicate(donor);
  shared.object(distant).transform.position.x+=3;
  shared.select(target);
  const std::array sources_in_order{distant,donor};
  bake_objects(shared,sources_in_order,options);
  check(shared.active().painted->baked()->maps.normal.rgba==bake.maps.normal.rgba&&
        shared.active().painted->baked()->maps.mtoon_normal.rgba==bake.maps.mtoon_normal.rgba&&
        shared.active().bake_recipe->source.object==distant&&
        shared.active().bake_recipe->additional_sources.front().object==donor,
        "An ordered multi-donor Bake resolves both normals in the hit donor's local triangle domain");
  auto incompatible=scene.snapshot();
  incompatible.active().material_bindings={};
  const auto incompatible_base=incompatible.encode();
  check(refuses([&]{bake_object(incompatible,donor,options);},"Source PBR/MToon normals differ")&&
        incompatible.encode()==incompatible_base,"A single-role recipient cannot silently drop either normal field");
  auto cancelled=scene.snapshot();
  bool stop=false;
  check(refuses([&]{bake_object(cancelled,donor,options,[&]{return stop;},[&](float progress){stop=progress>.3f;});},"cancelled")&&
        cancelled.encode()==original,"Mid-Bake cancellation preserves both endpoints exactly");
}

PaintSourceTexture embedded_texture(const cgltf_texture_view &source){
  const auto *view=source.texture&&source.texture->image?source.texture->image->buffer_view:nullptr;
  const auto *png=view?cgltf_buffer_view_data(view):nullptr;
  if(!png)throw std::runtime_error("Portable material lost its embedded image");
  png_image image{};image.version=PNG_IMAGE_VERSION;
  if(!png_image_begin_read_from_memory(&image,png,view->size))throw std::runtime_error("Invalid portable PNG");
  image.format=PNG_FORMAT_RGBA;
  auto pixels=std::make_shared<Image>(Image{image.width,image.height,std::vector<uint8_t>(PNG_IMAGE_SIZE(image))});
  const bool read=png_image_finish_read(&image,nullptr,pixels->rgba.data(),0,nullptr);
  png_image_free(&image);
  if(!read)throw std::runtime_error("Cannot decode portable normal or emission texture");
  PaintSourceTexture result;
  result.image=std::move(pixels);
  result.wrap_s=result.wrap_t=33071;
  result.min_filter=result.mag_filter=9729;
  if(source.has_transform){
    const auto &t=source.transform;
    if(t.rotation!=0||t.scale[0]!=1||t.scale[1]!=1)
      throw std::runtime_error("Unexpected portable texture basis change");
    result.uv_transform[4]=t.offset[0];result.uv_transform[5]=t.offset[1];
  }
  return result;
}

void compare_portable_normal_pair(const cgltf_primitive &primitive,const TextureSetView &field){
  const auto *tangents=cgltf_find_accessor(&primitive,cgltf_attribute_type_tangent,0);
  check(primitive.mappings_count==1&&primitive.mappings[0].variant==0&&
        primitive.material&&primitive.mappings[0].material&&primitive.material!=primitive.mappings[0].material&&
        tangents,"One tangent stream serves independent Core PBR and MToon materials");
  const std::array materials{primitive.material,primitive.mappings[0].material};
  check(std::ranges::any_of(std::span(materials[1]->extensions,materials[1]->extensions_count),[](const auto &entry){
    return std::string_view(entry.name)=="VRMC_materials_mtoon";
  })&&materials[0]->normal_texture.texture!=materials[1]->normal_texture.texture&&
     materials[0]->normal_texture.scale==1&&materials[1]->normal_texture.scale==1,
     "Both materials carry independent unit-scale normal maps and the typed extension survives");
  const std::array normals{embedded_texture(materials[0]->normal_texture),embedded_texture(materials[1]->normal_texture)};
  const std::array emission{embedded_texture(materials[0]->emissive_texture),embedded_texture(materials[1]->emissive_texture)};
  const auto &paint=*field.painted;
  const auto &mesh=paint.mesh();
  const auto corners=tangent_corners(mesh);
  const auto &bake=*paint.baked();
  const auto &binding=*field.material_bindings;
  const auto &sources=paint.source_maps();
  const auto &typed=binding.material.parameters;
  const auto owners=EmissionExportAccess::writable_padding(paint);
  PaintEmissionSampler coefficients(paint);
  constexpr unsigned grid=40;
  size_t samples=0,distinct=0;
  std::array<double,2> angular{},radiance_error{},peak{};
  const auto count=field.domain?field.domain->triangles().size():mesh.indices.size()/3;
  check(primitive.indices->count==count*3,"Primitive indices cover exactly the owning material's triangles");
  for(size_t i=0;i<count;++i){
    const auto f=field.domain?field.domain->triangles()[i]:i;
    for(size_t k=0;k<3;++k){
      const auto corner=f*3+k,vertex=cgltf_accessor_read_index(primitive.indices,i*3+k);
      std::array<float,4> t;
      check(cgltf_accessor_read_float(tangents,vertex,t.data(),4)&&t==corners[corner],
            "The primitive retains the qualified corner tangent and handedness");
    }
    for(unsigned y=1;y<grid;++y)for(unsigned x=1;x+y<grid;++x){
      const std::array w{1.f-float(x+y)/grid,float(x)/grid,float(y)/grid};
      std::array<float,2> uv{};
      for(size_t k=0;k<3;++k)for(size_t c=0;c<2;++c)uv[c]+=mesh.uv[mesh.indices[f*3+k]][c]*w[k];
      const auto taps=paint_bilinear_taps(paint.resolution(),uv,owners,true);
      std::array<Vec3,2> actual;
      for(size_t role=0;role<2;++role){
        const auto *source=role?&binding.roles[size_t(MToonSlot::Normal)]:sources?&sources->normal:nullptr;
        Vec3 expected{0,0,1};
        if(source&&source->image){
          const auto old=sample_source_texture(*source,uv[0],uv[1],false);
          expected=mtoon_normal_map({old[0],old[1],old[2]},role?typed.normal_scale:sources->normal_scale);
        }
        Vec3 direction{};
        float covered=0;
        for(const auto &tap:taps){
          const auto *rgba=(role?bake.maps.mtoon_normal:bake.maps.normal).rgba.data()+4*tap.texel;
          const float weight=float(tap.weight)*bake.coverage[tap.texel]/255.f;
          direction+=Vec3{rgba[0]/127.5f-1,rgba[1]/127.5f-1,rgba[2]/127.5f-1}*weight;
          covered+=weight;
        }
        if(covered>1e-6f)expected=normalized(expected*(1-covered)+normalized(direction)*covered);
        const auto sample=sample_source_texture(normals[role],uv[0],uv[1],false);
        actual[role]=mtoon_normal_map({sample[0],sample[1],sample[2]},1);
        angular[role]=std::max(angular[role],std::atan2(double(length(cross(expected,actual[role]))),
                                                     double(dot(expected,actual[role]))));
        const auto light=sample_source_texture(emission[role],uv[0],uv[1],true);
        const auto strength=materials[role]->has_emissive_strength?
            materials[role]->emissive_strength.emissive_strength:1.f;
        const std::array background=role?std::array{typed.emission.x*typed.emission_strength,
            typed.emission.y*typed.emission_strength,typed.emission.z*typed.emission_strength}:field.material.emissive;
        const auto wanted=coefficients.sample(uv[0],uv[1]).resolve(background,role?typed.emission_strength:1);
        for(size_t c=0;c<3;++c){
          const auto value=light[c]*materials[role]->emissive_factor[c]*strength;
          radiance_error[role]=std::max(radiance_error[role],std::abs(double(value)-wanted[c]));
          peak[role]=std::max(peak[role],double(wanted[c]));
        }
      }
      distinct+=length(actual[0]-actual[1])>.04f;
      ++samples;
    }
  }
  std::cout<<"PAIRED_GLTF samples="<<samples<<" distinct="<<distinct<<" angular="<<angular[0]<<','<<angular[1]
    <<" radiance="<<radiance_error[0]<<','<<radiance_error[1]<<" peak="<<peak[0]<<','<<peak[1]<<std::endl;
  const auto core_bound=nlohmann::json::parse(materials[0]->extras.data).at("domeSculptPortableNormal")
      .at("maximumNormalErrorRadians").get<double>();
  const auto typed_bound=nlohmann::json::parse(materials[1]->extras.data).at("domeSculptMToonPaint")
      .at("maximumNormalErrorRadians").get<double>();
  check(samples>1000&&distinct>100&&std::ranges::max(angular)<.02&&
        angular[0]<=core_bound+.0001&&angular[1]<=typed_bound+.0001&&
        peak[0]>1&&peak[1]>1&&radiance_error[0]<.015*peak[0]&&radiance_error[1]<.015*peak[1],
        "Independent normal and radiance probing agrees with both native materials across the visible UVs");
}

std::unique_ptr<cgltf_data,decltype(&cgltf_free)> load_paired_glb(const std::filesystem::path &path){
  cgltf_options options{};
  cgltf_data *data=nullptr;
  const auto parsed=cgltf_parse_file(&options,path.c_str(),&data);
  std::unique_ptr<cgltf_data,decltype(&cgltf_free)> model(data,&cgltf_free);
  check(parsed==cgltf_result_success&&cgltf_load_buffers(&options,data,path.c_str())==cgltf_result_success&&
        cgltf_validate(data)==cgltf_result_success&&data->meshes_count==1&&data->variants_count==1&&
        std::string_view(data->variants[0].name)=="MToon","Independent reader validates the GLB and its MToon variant");
  return model;
}

void check_portable_normal_pair(const std::filesystem::path &path,const SculptObject &object){
  const auto model=load_paired_glb(path);
  check(model->meshes[0].primitives_count==1,"Standalone paired Bake emits one shared primitive");
  compare_portable_normal_pair(model->meshes[0].primitives[0],texture_set_view(object,0));
}

void paired_member_standard_glb(const std::filesystem::path &out,const std::filesystem::path &fixture){
  std::filesystem::create_directories(out);
  const auto file_bytes=[](const std::filesystem::path &path){
    std::ifstream file(path,std::ios::binary);
    if(!file)throw std::runtime_error("Missing paired material export file");
    return std::vector<uint8_t>{std::istreambuf_iterator<char>(file),std::istreambuf_iterator<char>()};
  };
  auto scene=Scene::load(fixture);
  const auto id=scene.active().id;
  for(TextureSetId member:{0u,1u}){
    const auto field=texture_set_view(scene.active(),member);
    const std::array<float,3> core_light{.24f,.07f,.41f};
    check(edit_texture_set(scene,id,member,[&](PaintedMesh &paint,Material &material){
      material.emissive=core_light;
      auto event=*paint.baked();
      event.emission_field=BakedEmissionField::generate_compact(paint.resolution(),[&](size_t at){
        return event.coverage[at]?BakedEmissionSample{{.02f,.13f,.04f},{member?4.f:2.f,.3f,.6f},.6f}:
                                  BakedEmissionSample{};
      });
      for(size_t at=0;at<event.coverage.size();++at)if(event.coverage[at])
        event.coverage[at]=uint8_t(155+60*(at%paint.resolution())/paint.resolution());
      paint.clear_bake();
      paint.install_bake(std::move(event));
      PaintSettings ink;
      ink.color={.67f,.53f,.22f,1};
      Brush brush;
      brush.from=brush.to={member?0.f:-.7f,0,0};
      brush.normal={0,0,1};
      brush.radius=.14f;
      brush.strength=.6f;
      paint.begin_stroke();
      paint.stamp(brush,ink);
      if(!paint.end_stroke())throw std::runtime_error("Paired fixture paint did not touch the owning member");
      return true;
    }),"Each projected member keeps fractional FLOAT Bake and an independent Core background");
    auto binding=*field.material_bindings;
    binding.native_reference.emission=core_light;
    binding.material.parameters.emission={.61f,.48f,.3f};
    binding.material.parameters.emission_strength=2;
    if(member){
      auto image=std::make_shared<Image>(Image{32,16,std::vector<uint8_t>(32*16*4,255)});
      for(size_t i=0;i<32*16;++i){
        image->rgba[4*i]=uint8_t(92+i%32);
        image->rgba[4*i+1]=uint8_t(119+2*(i/32));
        image->rgba[4*i+2]=249;
      }
      binding.roles[size_t(MToonSlot::Normal)].image=std::move(image);
    }
    check(bind_texture_set_mtoon(scene,id,member,binding),"The paired material has independently authored HDR output");
  }
  const auto before=scene.encode();
  scene.save(out/"members.dsculpt");
  Document doc;
  doc.replace(scene);
  check(doc.wait_mesh(),"The real multi-member Bake publishes an exportable viewport");
  const auto standard=out/"members-standard.glb",editable=out/"members-editable.glb";
  doc.export_asset(standard,AssetExportFormat::Glb).get();
  doc.export_asset(editable,AssetExportFormat::EditableGlb256).get();
  const auto model=load_paired_glb(standard);
  const auto &mesh=model->meshes[0];
  check(mesh.primitives_count==3&&model->materials_count==5,"Two paired members share one mesh alongside an ordinary PBR member");
  for(size_t member:{0u,1u}){
    const auto &primitive=mesh.primitives[member];
    compare_portable_normal_pair(primitive,texture_set_view(scene.active(),member));
    check(primitive.material->emissive_texture.texture!=primitive.mappings[0].material->emissive_texture.texture,
          "Core and MToon preserve their independent physical radiance textures");
  }
  check(mesh.primitives[2].mappings_count==0&&mesh.primitives[2].material!=mesh.primitives[1].material,
        "An ordinary PBR sibling preserves its own material and has no MToon mapping");
  const auto &mixed=mesh.primitives[1].mappings[0].material->normal_texture;
  check(mixed.has_transform&&mixed.transform.offset[0]==.5f/256&&mixed.transform.offset[1]==.5f/256,
        "The independently sized intrinsic and Bake grids use the certified shared filter phase");
  auto restored=extract_native_emission(file_bytes(standard));
  check(restored&&restored->encode()==before&&Scene::load(editable).encode()==before&&doc.copy_scene().encode()==before,
        "Native FLOAT and Editable reopen retain the exact owners, paired normals and untouched layers");

  check(edit_texture_set(scene,id,1,[](PaintedMesh &paint,Material &){
    auto event=*paint.baked();
    for(size_t at=0;at<event.coverage.size();++at)if(event.coverage[at])event.maps.normal.rgba[4*at+2]=2;
    paint.clear_bake();
    paint.install_bake(std::move(event));
    return true;
  }),"An additional material carries a direction outside the portable normal envelope");
  const auto previous=file_bytes(standard);
  doc.replace(scene);
  check(doc.wait_mesh()&&refuses([&]{doc.export_asset(standard,AssetExportFormat::Glb).get();},"Core normal within the portable error bound")&&
        file_bytes(standard)==previous,"An unrepresentable additional member refuses the complete Standard transaction");
  const auto fallback=out/"members-nonportable-editable.glb";
  doc.export_asset(fallback,AssetExportFormat::EditableGlb256).get();
  check(Scene::load(fallback).encode()==scene.encode(),"Editable export retains the authored nonportable member exactly");
}

void compare_cleared_mtoon_sides(const Scene &guide,const Scene &remeshed,TextureSetId slot){
  const auto original=texture_set_view(guide.active(),slot);
  const auto frame=[](const TextureSetView &field,const AffineTransform &world,uint32_t face,
                      const std::array<float,3> &weights){
    const auto &mesh=field.painted->mesh();
    const auto &binding=*field.material_bindings;
    const auto &role=binding.roles[size_t(MToonSlot::Normal)];
    std::array<Vec3,3> positions;
    std::array<std::array<float,2>,3> coordinates;
    std::array<float,2> sample_uv{};
    Vec3 normal{};
    for(size_t c=0;c<3;++c){
      const auto v=mesh.indices[3*face+c];
      positions[c]=affine_position(world.point(affine_vector(mesh.positions[v])));
      normal+=affine_unit(world.normal(affine_vector(mesh.normals[v])))*weights[c];
      coordinates[c]=mtoon_uv(binding.material,MToonSlot::Normal,mesh.uv[v],0,1);
      for(size_t axis=0;axis<2;++axis)sample_uv[axis]+=coordinates[c][axis]*weights[c];
    }
    normal=normalized(normal);
    const auto e=positions[1]-positions[0],f=positions[2]-positions[0];
    const auto du=coordinates[1][0]-coordinates[0][0],dv=coordinates[1][1]-coordinates[0][1];
    const auto su=coordinates[2][0]-coordinates[0][0],sv=coordinates[2][1]-coordinates[0][1];
    const auto sign=std::copysign(1.f,du*sv-dv*su);
    const auto derivative=(e*sv-f*dv)*sign;
    const auto tangent=normalized(derivative-normal*dot(normal,derivative));
    auto bitangent=normalized(cross(normal,tangent));
    bitangent=bitangent*std::copysign(1.f,dot(bitangent,(f*du-e*su)*sign));
    const auto rgba=sample_source_texture(role,sample_uv[0],sample_uv[1],false);
    const auto detail=mtoon_normal_map({rgba[0],rgba[1],rgba[2]},binding.material.parameters.normal_scale);
    const auto t=tangent*detail.x,b=bitangent*detail.y,n=normal*detail.z;
    return std::array{normalized(t+b+n),normalized(t-b-n)};
  };
  auto cleared=remeshed.snapshot();
  const auto target=cleared.active().id;
  check(edit_texture_set(cleared,target,slot,[](PaintedMesh &paint,Material &){paint.clear_bake();return true;}),
        "Clear only this slot's resolved Bake to reveal the intrinsic normal map");
  const auto transferred=texture_set_view(cleared.active(),slot);
  const auto &mesh=transferred.painted->mesh();
  const auto &original_mesh=original.painted->mesh();
  const SurfaceQuery source(original_mesh);
  SurfaceQueryOptions query;
  query.triangle_filter=[&](uint32_t face){return std::ranges::binary_search(original.domain->triangles(),face);};
  std::array<double,2> maximum{};
  const auto original_world=guide.world_matrix(guide.active().id),target_world=cleared.world_matrix(target);
  constexpr std::array weights{1.f/3,1.f/3,1.f/3};
  for(const auto face:transferred.domain->triangles()){
    Vec3 point{};
    for(size_t c=0;c<3;++c)point+=mesh.positions[mesh.indices[3*face+c]]*weights[c];
    const auto hit=source.closest(point,query);
    const auto before=frame(original,original_world,hit.triangle,hit.barycentric);
    const auto after=frame(transferred,target_world,face,weights);
    for(size_t side=0;side<2;++side)
      maximum[side]=std::max(maximum[side],std::atan2(double(length(cross(before[side],after[side]))),
                                                      double(dot(before[side],after[side]))));
  }
  std::cout<<"ORIENTED_INTRINSIC slot="<<slot<<" faces="<<transferred.domain->triangles().size()
           <<" front="<<maximum[0]<<" back="<<maximum[1]<<'\n';
  check(!transferred.painted->baked()&&std::ranges::max(maximum)<.02,
        "Both world-space intrinsic normal directions survive remesh and Clear Bake");
}

void two_sided_member_glb(const std::filesystem::path &out,const std::filesystem::path &fixture,
                          bool affine,bool default_edge){
  std::filesystem::create_directories(out);
  auto scene=Scene::load(fixture);
  const auto guide=scene.active().id;
  for(TextureSetId member:{0u,1u}){
    auto binding=*texture_set_view(scene.active(),member).material_bindings;
    binding.material.parameters.cull=MToonCull::Off;
    binding.native_reference.double_sided=true;
    if(affine&&default_edge&&member){
      auto &normal=binding.material.textures[size_t(MToonSlot::Normal)];
      normal.rotation=.29f;
      normal.scale={-.77f,1.15f};
    }
    check(bind_texture_set_mtoon(scene,guide,member,binding),"Bind double-sided MToon in its own material slot");
    check(edit_texture_set(scene,guide,member,[&](PaintedMesh &paint,Material &material){
      material.double_sided=true;
      auto bake=*paint.baked();
      bake.resolved_normal_override=true;
      auto back=std::make_shared<Image>(bake.maps.mtoon_normal);
      const std::array<uint8_t,4> pbr{133,111,253,255},toon{104,149,251,255};
      for(size_t at=0;at<bake.coverage.size();++at){
        std::ranges::copy(pbr,bake.maps.normal.rgba.begin()+4*at);
        std::ranges::copy(toon,bake.maps.mtoon_normal.rgba.begin()+4*at);
        const std::array<uint8_t,4> normal{uint8_t((member?82:161)+at%paint.resolution()/16),
                                         uint8_t(member?94:151),240,255};
        std::ranges::copy(normal,back->rgba.begin()+4*at);
      }
      bake.maps.mtoon_back_normal=std::move(back);
      if(member){
        bake.emission_field.reset();
        bake.maps.emission=bake.maps.color;
      }
      paint.clear_bake();
      paint.install_bake(std::move(bake));
      return true;
    }),"Install independently authored back directions on the FLOAT and RGB8 Bake grids");
  }
  if(affine)scene.active().affine_edit=std::make_shared<const NativeAffineEdit>(AffineTransform(
      std::array<double,16>{-1.12,.18,0,0,.24,.87,0,0,.05,0,1.17,0,.16,-.2,0,1}));
  const auto before=scene.encode();
  scene.save(out/"members-guide.dsculpt");
  Document document;
  document.replace(scene);
  check(document.wait_mesh(),"Publish the multi-material guide");
  document.begin_triangle_remesh();
  if(!default_edge)document.edit_triangle_edge(160);
  document.end_triangle_remesh(true);
  const auto native=out/"members-remesh.dsculpt";
  document.save_async(native).get();
  if(!document.wait_asset()||!document.wait_mesh()||!document.frame().state->error.empty())
    throw std::runtime_error("Multi-material remesh failed: "+document.frame().state->error);
  auto result=document.copy_scene();
  const auto id=result.active().id;
  const auto exact=result.encode();
  check(id!=guide&&result.active().polygon&&!result.object(guide).visible&&Scene::load(native).encode()==exact&&
        document.undo()&&document.copy_scene().encode()==before&&document.redo()&&document.copy_scene().encode()==exact,
        "Fenced remesh and ordered Save publish all material slots with exact Undo and Redo");
  check(!texture_set_view(result.active(),2).painted->baked()->maps.mtoon_back_normal,
        "The ordinary PBR sibling keeps its own Bake");
  if(default_edge)for(TextureSetId slot:{0u,1u})compare_cleared_mtoon_sides(scene,result,slot);
  const auto compare=[&](const std::filesystem::path &path,size_t sides=2){
    const auto model=load_paired_glb(path);
    const auto &mesh=model->meshes[0];
    check(mesh.primitives_count==3+sides&&mesh.primitives[2].mappings_count==0,
          "Each visible back Bake adds one companion and leaves the PBR slot alone");
    const cgltf_accessor *shared_reverse=nullptr;
    double max_error=0;
    size_t probes=0;
    for(TextureSetId member=0;member<sides;++member){
      const auto &front=mesh.primitives[member],&back=mesh.primitives[3+member];
      const auto *tangents=cgltf_find_accessor(&front,cgltf_attribute_type_tangent,0);
      const auto *front_normal=cgltf_find_accessor(&front,cgltf_attribute_type_normal,0);
      const auto *back_normal=cgltf_find_accessor(&back,cgltf_attribute_type_normal,0);
      if(!shared_reverse)shared_reverse=back_normal;
      check(tangents&&front_normal&&back_normal==shared_reverse&&
          tangents==cgltf_find_accessor(&back,cgltf_attribute_type_tangent,0)&&
          front.mappings_count==1&&back.mappings_count==1&&back.mappings[0].variant==0&&
          back.material->alpha_mode==cgltf_alpha_mode_mask&&back.material->pbr_metallic_roughness.base_color_factor[3]==0&&
          !front.mappings[0].material->double_sided&&!back.mappings[0].material->double_sided,
          "Both MToon sides share tangents and the default Core view clips only the companion");
      const auto &front_image=front.mappings[0].material->normal_texture;
      const auto &back_image=back.mappings[0].material->normal_texture;
      check(back_image.texture&&back_image.texture!=front_image.texture&&
            back_image.texture!=front.material->normal_texture.texture&&
            front.indices->count==back.indices->count,
            "The opposite-winding primitive uses its own normal image and exact material range");
      const auto member_field=texture_set_view(result.active(),member);
      const auto event=member_field.painted->baked();
      PaintSourceTexture native_back;
      native_back.image=event->maps.mtoon_back_normal;
      native_back.wrap_s=native_back.wrap_t=33071;
      native_back.min_filter=native_back.mag_filter=9729;
      const auto portable_back=embedded_texture(back_image);
      const auto *coordinates=cgltf_find_accessor(&front,cgltf_attribute_type_texcoord,0);
      bool exact_geometry=true;
      for(size_t at=0;at<front.indices->count;at+=3){
        std::array<float,2> uv{};
        for(size_t k=0;k<3;++k){
          const auto vertex=cgltf_accessor_read_index(front.indices,at+k);
          exact_geometry&=vertex==cgltf_accessor_read_index(back.indices,at+(k?3-k:0));
          std::array<float,3> a{},b{};
          exact_geometry&=cgltf_accessor_read_float(front_normal,vertex,a.data(),3)&&
              cgltf_accessor_read_float(back_normal,vertex,b.data(),3);
          for(size_t c=0;c<3;++c)exact_geometry&=a[c]==-b[c];
          std::array<float,2> point{};
          if(!cgltf_accessor_read_float(coordinates,vertex,point.data(),2))
            throw std::runtime_error("Back-face test lost its exported UV0");
          for(size_t axis=0;axis<2;++axis)uv[axis]+=point[axis]/3;
        }
        const auto decode=[&](const PaintSourceTexture &image){
          const auto v=sample_source_texture(image,uv[0],uv[1],false);
          return normalized(Vec3{v[0]*2-1,v[1]*2-1,v[2]*2-1});
        };
        const auto want=decode(native_back),got=decode(portable_back);
        max_error=std::max(max_error,std::atan2(double(length(cross(want,got))),double(dot(want,got))));
        ++probes;
      }
      check(exact_geometry,"Every companion triangle reverses its own indices and normals");
    }
    std::cout<<"TWO_SIDED_SLOTS probes="<<probes<<" maximum_radians="<<max_error<<'\n';
    check(probes>10&&max_error<.02,"The exported back-face images agree with the native directions");
  };
  const auto standard=out/"members-standard.glb",editable=out/"members-editable.glb";
  document.export_asset(standard,AssetExportFormat::Glb).get();
  document.export_asset(editable,AssetExportFormat::EditableGlb256).get();
  compare(standard);
  compare(editable);
  check(Scene::load(editable).encode()==exact,"Editable GLB restores the complete two-sided remesh");
  const auto bytes=[](const std::filesystem::path &path){
    std::ifstream stream(path,std::ios::binary);
    return std::vector<uint8_t>{std::istreambuf_iterator<char>(stream),std::istreambuf_iterator<char>()};
  };
  const auto portable=extract_native_emission(bytes(standard));
  check(portable&&portable->encode()==exact,"The Standard FLOAT package also restores native member identities and back planes");

  for(TextureSetId member:{0u,1u}){
    auto resized=result.snapshot();
    const auto source=texture_set_view(resized.active(),member).painted;
    const auto r=source->resolution();
    check(resample_texture_set(resized,id,member,{r*2}).changed&&resample_texture_set(resized,id,member,{r}).changed,
          "Increase and reduce the writable size for a two-sided slot");
    const auto filtered=texture_set_view(resized.active(),member).painted->baked();
    check(filtered->maps.mtoon_back_normal&&filtered->maps.mtoon_back_normal->rgba==source->baked()->maps.mtoon_back_normal->rgba&&
          filtered->maps.mtoon_normal.rgba==source->baked()->maps.mtoon_normal.rgba,
          "Resolution changes preserve both MToon sides on FLOAT and RGB8 Bake grids");
  }
  check(edit_texture_set(result,id,1,[](PaintedMesh &,Material &material){material.double_sided=false;return true;}),
        "Cull the back of just one material slot");
  document.replace(result);
  const auto culled=out/"members-one-side-culled.glb";
  document.export_asset(culled,AssetExportFormat::Glb).get();
  compare(culled,1);
  check(texture_set_view(document.copy_scene().active(),1).painted->baked()->maps.mtoon_back_normal!=nullptr,
        "Back-face culling hides the companion and preserves the authored Bake");
  if(!affine){
    check(edit_texture_set(result,id,0,[](PaintedMesh &paint,Material &){
      auto event=*paint.baked();
      auto back=std::make_shared<Image>(*event.maps.mtoon_back_normal);
      for(size_t at=0;at<back->rgba.size();at+=4)back->rgba[at+2]=2;
      event.maps.mtoon_back_normal=std::move(back);
      paint.clear_bake();
      paint.install_bake(std::move(event));
      return true;
    }),"Install a back-face direction outside the portable normal envelope");
    const auto original_bytes=bytes(standard);
    document.replace(result);
    check(refuses([&]{document.export_asset(standard,AssetExportFormat::Glb).get();},"back-face normal")&&
          bytes(standard)==original_bytes&&document.copy_scene().encode()==result.encode(),
          "Refused back-face export leaves the prior Standard file and project exact");
    const auto fallback=out/"members-unrepresentable-editable.glb";
    document.export_asset(fallback,AssetExportFormat::EditableGlb256).get();
    check(Scene::load(fallback).encode()==result.encode(),"Editable fallback retains the entire unrepresentable Bake");
  }
}

void refined_mtoon_paired_glb(const std::filesystem::path &out){
  std::filesystem::create_directories(out);
  auto scene=refined_mtoon_baked_guide(out/"portable-guide.glb",true);
  const auto guide=scene.active().id;
  publish_retopology(scene,refined_guide_patch(scene),guide,{});
  auto &object=scene.active();
  auto typed=std::make_shared<SourceMaterialBindings>(*object.material_bindings);
  typed->material.parameters.emission={.1f,.3f,.15f};
  typed->material.parameters.emission_strength=2.f;
  object.material_bindings=std::move(typed);
  scene.save(out/"portable.dsculpt");
  const auto original=scene.encode();
  Document document; document.replace(scene.snapshot());
  const auto standard=out/"paired-standard.glb";
  document.export_asset(standard,AssetExportFormat::Glb).get();
  check_portable_normal_pair(standard,object);
  check(Scene::load(standard).encode()==original&&document.copy_scene().encode()==original,
        "The native FLOAT package reopens the exact guide, paint layers and both Bake planes");
  const auto editable=out/"paired-editable.glb";
  document.export_asset(editable,AssetExportFormat::EditableGlb256).get();
  check_portable_normal_pair(editable,object);
  check(Scene::load(editable).encode()==original,"Editable GLB retains the same paired native material and paint");

  auto resized=scene.snapshot();
  check(resample_native_texture_grid(resized,object.id,{128}).changed,"The native paired Bake can use a separate resolution from its intrinsic maps");
  document.replace(resized.snapshot());
  const auto mixed=out/"paired-resized-standard.glb";
  document.export_asset(mixed).get();
  check_portable_normal_pair(mixed,resized.active());
  check(Scene::load(mixed).encode()==resized.encode(),"The mixed-resolution portable package keeps both native grid owners");

  auto outside=refined_mtoon_baked_guide(out/"opposed-guide.glb");
  const auto outside_guide=outside.active().id;
  publish_retopology(outside,refined_guide_patch(outside),outside_guide,{});
  const auto outside_state=outside.encode();
  document.replace(outside);
  const auto refused=out/"previous.glb";
  {std::ofstream previous(refused);previous<<"previous artifact";}
  check(refuses([&]{document.export_asset(refused,AssetExportFormat::Glb).get();},"portable error bound")&&
        document.copy_scene().encode()==outside_state,"Nonportable directions fail before replacing the asset or updating native state");
  std::ifstream previous(refused);
  check(std::string(std::istreambuf_iterator<char>(previous),{})=="previous artifact"&&
        Scene::load(standard).encode()==original,"A refused export preserves the destination and the prior Standard GLB");
  const auto exact=out/"opposed-editable.glb";
  document.export_asset(exact,AssetExportFormat::EditableGlb256).get();
  check(Scene::load(exact).encode()==outside_state,"Editable GLB retains the directions outside the Standard GLB envelope");
}

void refined_mtoon_retopology_workflow(const std::filesystem::path &out,RetopoToonCase mode){
  std::filesystem::create_directories(out);
  auto source=refined_mtoon_retopology_guide(out/"original.glb",mode);
  const auto &guide=source.active();
  const auto &input=*guide.material_bindings;
  const auto id=guide.id;
  const auto before=source.encode();
  const auto patch=refined_guide_patch(source);
  std::string_view refusal;
  if(mode==RetopoToonCase::Animated)refusal="requires original static sampling";
  if(mode==RetopoToonCase::TintedColorPaint)refusal="needs independent PBR tint coordinates";
  if(mode==RetopoToonCase::TwoSided)refusal="cannot preserve the typed normal frame within its angular bound";
  if(!refusal.empty()){
    auto scene=source.snapshot();
    check(refuses([&]{publish_retopology(scene,patch,id,{});},refusal)&&scene.encode()==before,
          "An unrepresentable material transfer leaves the complete guide unchanged");
    return;
  }
  auto scene=source.snapshot();
  size_t polls=0;
  check(refuses([&]{publish_retopology(scene,patch,id,{},[&]{return ++polls>30;});},"cancelled")&&
        scene.encode()==before,"Cancelling refined MToon retopology leaves the complete guide unchanged");
  const auto target=publish_retopology(scene,patch,id,{});
  const auto &object=scene.active();
  check(object.retopology&&object.material_bindings&&object.painted&&object.painted->source_maps(),
        "Apply publishes a typed material, Core role maps and editable patch");
  const auto &output=*object.material_bindings;
  const auto &paint=*object.painted;
  const auto &hidden=scene.object(id);
  check(object.id==target&&object.retopology->source==id&&!hidden.visible&&
        hidden.material_bindings==guide.material_bindings&&hidden.shape_source==guide.shape_source&&
        hidden.painted->mesh_owner()==guide.painted->mesh_owner()&&hidden.deformation==guide.deformation,
        "Apply keeps the complete refined guide and Shape Restore beneath a separate patch");
  const auto shade=size_t(MToonSlot::Shade),base=size_t(MToonSlot::Base),normal=size_t(MToonSlot::Normal);
  check(output.has_mtoon&&!output.normal_frames&&!output.uv_origin&&
        output.material.gpu_parameters()==input.material.gpu_parameters()&&
        output.physical_emission==input.physical_emission&&paint.source_maps()->normal.image&&
        output.roles[normal].image&&output.roles[base].image&&output.roles[shade].image&&
        mtoon_coordinate(output.material.textures[shade])==0&&
        output.material.textures[shade].rotation==0&&!paint.source_maps()->uses_alternate_uv(),
        "The native patch has independent MToon and Core PBR textures on its new UV0");
  const auto populated=[&](const PaintLayer &layer){
    if(mode==RetopoToonCase::TintedEmission)
      return std::ranges::any_of(layer.emission_tiles,[](const auto &tile){return bool(tile);});
    return std::ranges::any_of(layer.tiles,[](const auto &tile){
      return tile&&std::ranges::any_of(tile->pixels,[](const auto &pixel){return pixel.data[9]&&pixel.data[13];});
    });
  };
  const bool visible_paint=std::ranges::any_of(paint.layers(),[&](const auto &layer){return layer.visible&&populated(layer);});
  const bool hidden_paint=std::ranges::any_of(paint.layers(),[&](const auto &layer){return !layer.visible&&populated(layer);});
  check(std::ranges::equal(paint.layers(),guide.painted->layers(),[](const auto &a,const auto &b){
          return a.id==b.id&&a.name==b.name&&a.visible==b.visible&&a.opacity==b.opacity;
        })&&visible_paint==(mode!=RetopoToonCase::Tint)&&hidden_paint==visible_paint,
        "Layer identities, visibility and authored content survive projection");
  const auto &rest=guide.painted->mesh();
  const auto logical=PaintOverlayFactory::source_coordinates(*guide.painted);
  check(logical[0]&&logical[1]&&guide.painted->source_sampling_authored_uv1()&&
        !guide.painted->source_sampling_original()->source_maps()->uv1,
        "The guide's original UV1 stream is owned only by the authored MToon role");
  const auto guide_world=source.world_matrix(id);
  const auto patch_world=scene.world_matrix(target);
  const AffineInteractionFrame frame(guide_world);
  const auto source_normals=source_bake_normals(guide,{},
      {256*1024*1024,{},&frame,logical[1]});
  const auto pose=guide.deformation->preview(rest);
  const SurfaceQuery query(pose);
  const auto colors=input.normal_frames->vertex_colors?refined_vertex_colors(rest,input):std::vector<PolygonRgba>{};
  const auto &mesh=paint.mesh();
  const auto &image=*output.roles[shade].image;
  const auto uv_at=[&](std::span<const std::array<float,2>> uv,const SurfaceHit &hit){
    std::array<float,2> result{};
    for(size_t c=0;c<3;++c)
      for(size_t axis=0;axis<2;++axis)result[axis]+=uv[rest.indices[3*hit.triangle+c]][axis]*hit.barycentric[c];
    return result;
  };
  double shade_error=0,alpha_error=0;
  float normal_dot=1;
  size_t samples=0,distinct_alpha=0;
  for(size_t c=0;c<mesh.indices.size();c+=3){
    std::array<std::array<float,2>,3> uv;
    std::array<Vec3,3> corners;
    for(size_t k=0;k<3;++k){uv[k]=mesh.uv[mesh.indices[c+k]];corners[k]=mesh.positions[mesh.indices[c+k]];}
    const float ux=uv[1][0]-uv[0][0],uy=uv[1][1]-uv[0][1],vx=uv[2][0]-uv[0][0],vy=uv[2][1]-uv[0][1];
    const float determinant=ux*vy-uy*vx;
    const auto basis=polygon_geometry_frame(corners,uv,patch_world).basis;
    for(uint32_t y=0;y<image.height;++y)for(uint32_t x=0;x<image.width;++x){
      const auto u=(x+.5f)/image.width,v=(y+.5f)/image.height;
      const float s=u-uv[0][0],t=v-uv[0][1];
      const float b=(s*vy-t*vx)/determinant,d=(t*ux-s*uy)/determinant,a=1-b-d;
      if(std::min({a,b,d})<.12f)continue;
      const auto local=corners[0]*a+corners[1]*b+corners[2]*d;
      const auto p=patch_world.point({local.x,local.y,local.z});
      const auto nearest=query.nearest_result({float(p[0]),float(p[1]),float(p[2])},guide_world,
                                              SurfaceQueryOptions{.closest_maximum=.005f});
      if(!nearest)throw std::runtime_error("Patch sample is outside the posed guide");
      const auto &hit=nearest->surface;
      const auto at=mtoon_uv(input.material,MToonSlot::Shade,uv_at(*logical[1],hit),0);
      const auto expected=sample_source_texture(input.roles[shade],at[0],at[1],true);
      const auto actual=sample_source_texture(output.roles[shade],u,v,true);
      for(size_t k=0;k<4;++k)shade_error=std::max(shade_error,std::abs(double(actual[k])-expected[k]));
      const auto &maps=*guide.painted->source_maps();
      const auto original_alpha=sample_surface_texture(rest,maps,maps.color,hit.triangle,hit.barycentric,true)[3];
      float tint=1;
      if(!colors.empty()){
        tint=0;
        for(size_t k=0;k<3;++k)tint+=colors[rest.indices[3*hit.triangle+k]][3]*hit.barycentric[k];
      }
      const auto actual_alpha=sample_source_texture(paint.source_maps()->color,u,v,true)[3];
      alpha_error=std::max(alpha_error,std::abs(double(actual_alpha)-original_alpha*tint));
      const auto typed_alpha=sample_source_texture(output.roles[base],u,v,true)[3];
      distinct_alpha+=std::abs(actual_alpha-typed_alpha)>.1f;
      const auto pixel=sample_source_texture(output.roles[normal],u,v,false);
      const auto tangent=mtoon_normal_map({pixel[0],pixel[1],pixel[2]},output.material.parameters.normal_scale);
      const auto projected=normalized(basis.t*tangent.x+basis.b*tangent.y+basis.n*tangent.z);
      normal_dot=std::min(normal_dot,dot(projected,source_normals(hit.triangle,hit.barycentric)[1]));
      ++samples;
    }
  }
  std::cout<<"REFINED_MTOON_RETOPO samples="<<samples<<" shade_error="<<shade_error<<" alpha_error="<<alpha_error
           <<" distinct_alpha="<<distinct_alpha<<" min_normal_dot="<<normal_dot<<std::endl;
  check(samples>100&&shade_error<.012&&alpha_error<.012&&normal_dot>.999f&&
        (colors.empty()||distinct_alpha>100),
        "Patch texels agree with authored UV1, posed MToon normals and Core vertex alpha");
  const auto native=out/"patch.dsculpt";scene.save(native);
  auto reopened=Scene::load(native);
  check(reopened.encode()==scene.encode(),"Native Open restores both authoring endpoints exactly");
  auto next=patch;next.subdivide_edge(next.edges().begin()->first);
  publish_retopology(reopened,next,id,{});
  check(reopened.active().retopology->topology.vertices().size()>patch.vertices().size()&&
        reopened.active().material_bindings->has_mtoon&&
        reopened.active().painted->source_maps()->color.image,
        "A subsequent topology edit reprojects the native typed patch again");
  Document document;document.replace(scene.snapshot());
  const auto editable=out/"patch-editable.glb";
  document.export_asset(editable,AssetExportFormat::EditableGlb256).get();
  check(Scene::load(editable).encode()==scene.encode(),"Editable GLB restores the refined guide, typed patch and editable paint");
  if(mode==RetopoToonCase::Tint){
    const auto standard=out/"patch-standard.glb";
    document.export_asset(standard).get();
    cgltf_options options{};
    cgltf_data *data=nullptr;
    const auto parsed=cgltf_parse_file(&options,standard.c_str(),&data);
    std::unique_ptr<cgltf_data,decltype(&cgltf_free)> exported(data,&cgltf_free);
    check(parsed==cgltf_result_success&&cgltf_load_buffers(&options,data,standard.c_str())==cgltf_result_success&&
          cgltf_validate(data)==cgltf_result_success&&data->meshes_count==1&&data->meshes[0].primitives_count==1,
          "Independent glTF validates the visible Standard patch");
    const auto &primitive=data->meshes[0].primitives[0];
    check(primitive.mappings_count==1&&primitive.material&&primitive.mappings[0].material&&
          primitive.mappings[0].material!=primitive.material&&
          cgltf_find_accessor(&primitive,cgltf_attribute_type_tangent,0)&&
          std::ranges::any_of(std::span(primitive.mappings[0].material->extensions,
                                       primitive.mappings[0].material->extensions_count),[](const auto &extension){
            return std::string_view(extension.name)=="VRMC_materials_mtoon";
          }),"Standard GLB emits a typed MToon variant alongside the independent tinted Core material");
  }
}

void refined_mtoon_workflow(const std::filesystem::path &out,int material_mode){
  std::filesystem::create_directories(out);
  const bool painted=material_mode==1;
  auto source=imported_fixture(out/"original.glb",painted,painted,true,false,false,material_mode);
  const auto id=source.active().id;
  const auto exact=source.encode();
  const auto &original=source.active();
  check(original.material_bindings->has_mtoon&&
        original.painted->source_sampling_prepared()==painted,
        "Refinement starts from both paint-ready and direct imported MToon primitives");
  ShapeKeyEdit mirror;
  mirror.action=ShapeKeyAction::Mirror;
  mirror.mirror_frames=ShapeKeyMirrorFrames::RefinedSurface;
  mirror.name="Refined MToon mirror";
  auto cancelled=source.snapshot();
  size_t polls=0;
  check(refuses([&]{author_shapekey(cancelled,id,mirror,[&]{return ++polls>32;});},"cancelled")&&cancelled.encode()==exact,
        "Cancelling refined MToon Mirror preserves the full source");
  Document document;
  document.replace(source.snapshot());
  document.author_shape(mirror);
  const auto path=out/"refined.dsculpt";
  document.save_async(path).get();
  if(!document.wait_asset()||!document.wait_mesh()||!document.frame().state->error.empty())
    throw std::runtime_error("Refined MToon worker: "+document.frame().state->error);
  auto reopened=Scene::load(path);
  const auto &refined=reopened.active();
  const auto &binding=*refined.material_bindings;
  const auto &skin=*refined.deformation;
  const auto &mesh=refined.painted->mesh();
  check(binding.has_mtoon&&binding.material.encode()==original.material_bindings->material.encode()&&
        binding.uv_origin->material->encode()==binding.material.encode()&&
        !refined.appearance&&refined.shape_source&&refined.shape_source->appearance&&
        *refined.shape_source->appearance->original_bytes==*original.appearance->original_bytes,
        "Refinement retains the complete typed material and the exact original asset for Shape Restore");
  check(document.copy_scene().encode()==reopened.encode()&&document.undo()&&
        document.copy_scene().encode()==exact&&document.redo()&&document.copy_scene().encode()==reopened.encode(),
        "Refined MToon Apply and ordered Save form one exact Undo and Redo step");
  check(mesh.indices.size()>original.painted->mesh().indices.size()&&skin.morphs->targets.size()==2&&
        binding.normal_frames->pbr&&binding.normal_frames->mtoon,
        "The native mesh owns both frame roles and the refined editable key");
  const auto colors=refined_vertex_colors(mesh,binding);
  check_refined_color_triangles(mesh,colors);
  const auto logical=PaintOverlayFactory::source_coordinates(*refined.painted);
  const auto slot=size_t(MToonSlot::Shade);
  const auto &old_role=original.material_bindings->roles[slot];
  const auto &role=binding.roles[slot];
  check(role.image&&role.image->rgba==old_role.image->rgba&&role.wrap_s==old_role.wrap_s&&
        role.mag_filter==old_role.mag_filter&&logical[0]&&logical[1]&&
        bool(refined.painted->source_sampling_authored_uv1())==(material_mode==2),
        "Typed shade retains its original image, sampler, transform and independent UV1");
  bool introduced_corner=false;
  for(size_t v=0;v<mesh.positions.size();++v){
    const auto p=mesh.positions[v];
    const float u=5*p.x+.5f,w=5*p.y+.5f;
    const auto uv=logical[1]->at(v);
    introduced_corner|=u>.01f&&u<.99f&&w>.01f&&w<.99f;
    if(std::abs(uv[0]-(.5f*u+.2f))>1e-6f||std::abs(uv[1]-(.5f*w+.3f))>1e-6f)
      throw std::runtime_error("Refined MToon shade differs from the original UV1 oracle");
  }
  check(introduced_corner,"Inserted vertices interpolate authored logical UV1 rather than the writable atlas");
  PaintImageArchive old_images,new_images;
  check(paint_fields(original.painted->encode(&old_images)).at("layers")==
        paint_fields(refined.painted->encode(&new_images)).at("layers"),
        "Visible and hidden editable layers keep their exact tile bytes");
  if(!painted){
    document.configure_selection(true);
    check(document.wait_mesh()&&document.frame().state->error.empty(),"Authored MToon publishes a material-aware pointer query");
    auto authored=document.frame().surface;
    document.shading(false);
    check(document.wait_mesh()&&document.frame().state->error.empty(),"Core PBR publishes a separate material-aware pointer query");
    auto core=document.frame().surface;
    check(authored->picking&&core->picking&&!authored->pbr_view&&core->pbr_view,"Both material views own their immutable picking policies");
    size_t authored_only=0;
    for(size_t c=0;c<authored->mesh.indices.size();c+=3){
      Vec3 p{};
      for(size_t k=0;k<3;++k)p+=authored->mesh.positions[authored->mesh.indices[c+k]]/3;
      const auto ray=p+Vec3{0,0,1};
      authored_only+=bool(authored->picking->raycast(ray,{0,0,-1},2,0,id))&&
                      !core->picking->raycast(ray,{0,0,-1},2,0,id);
    }
    std::cout<<"REFINED_MTOON_AUTHORED_ONLY "<<authored_only<<std::endl;
    check(authored_only>0,"MToon picking ignores vertex alpha where the core PBR fallback uses it");
    document.authored_shading();
    check(document.wait_mesh()&&!document.frame().surface->pbr_view&&document.copy_scene().encode()==reopened.encode(),
          "Switching back to MToon preserves the complete authoring scene");
  }
  ShapeKeyEdit duplicate;
  duplicate.action=ShapeKeyAction::Duplicate;
  duplicate.target=1;
  duplicate.name="Native MToon continuation";
  author_shapekey(reopened,id,duplicate);
  check(reopened.active().deformation->morphs->targets.size()==3&&reopened.active().material_bindings->has_mtoon,
        "The saved refined key remains editable on the original typed material");
  ShapeKeyEdit restore;
  restore.action=ShapeKeyAction::Restore;
  auto checkpoint=Scene::load(path);
  author_shapekey(checkpoint,id,restore);
  check(checkpoint.encode()==exact,"Shape Restore recovers the exact material, animation, original asset and native paint");
  if(painted){
    const auto glb=out/"refined-editable.glb";
    document.export_asset(glb,AssetExportFormat::EditableGlb256).get();
    check(Scene::load(glb).encode()==document.copy_scene().encode(),"Editable GLB cold Open recovers MToon, UV1 and editable paint exactly");
  }else{
    const auto glb=out/"refined-standard.glb";
    document.export_asset(glb).get();
    cgltf_options options{};
    cgltf_data *data=nullptr;
    const auto parsed=cgltf_parse_file(&options,glb.c_str(),&data);
    std::unique_ptr<cgltf_data,decltype(&cgltf_free)> decoded(data,&cgltf_free);
    check(parsed==cgltf_result_success&&cgltf_load_buffers(&options,data,glb.c_str())==cgltf_result_success&&
          cgltf_validate(data)==cgltf_result_success,"Independent glTF validates the refined Standard mesh");
    const auto &primitive=data->meshes[0].primitives[0];
    const auto *uv1=cgltf_find_accessor(&primitive,cgltf_attribute_type_texcoord,1);
    const auto *positions=cgltf_find_accessor(&primitive,cgltf_attribute_type_position,0);
    check(uv1&&positions&&cgltf_find_accessor(&primitive,cgltf_attribute_type_color,0)&&
          cgltf_find_accessor(&primitive,cgltf_attribute_type_tangent,0)&&primitive.targets_count==2,
          "Standard GLB emits typed-only UV1, PBR COLOR_0, tangent space and both morph targets");
    for(size_t i=0;i<uv1->count;++i){
      std::array<float,3> position{};std::array<float,2> uv{};
      if(!cgltf_accessor_read_float(uv1,i,uv.data(),2)||!cgltf_accessor_read_float(positions,i,position.data(),3)||
         std::abs(uv[0]-(.5f*(5*position[0]+.5f)+.2f))>1e-6f||
         std::abs(uv[1]-(.5f*(5*position[1]+.5f)+.3f))>1e-6f)
        throw std::runtime_error("Standard MToon exported a different authored texture coordinate");
    }
    const auto extensions=std::span(primitive.material->extensions,primitive.material->extensions_count);
    const auto typed=std::ranges::find_if(extensions,[](const cgltf_extension &extension){
      return std::string_view(extension.name)=="VRMC_materials_mtoon";
    });
    check(typed!=extensions.end(),"Standard material retains the typed MToon extension");
    auto emitted=nlohmann::json::parse(typed->data);
    auto before=original.material_bindings->material.source_json().at("extensions").at("VRMC_materials_mtoon");
    const auto image=emitted.at("shadeMultiplyTexture").at("index").get<size_t>();
    emitted["shadeMultiplyTexture"]["index"]=before["shadeMultiplyTexture"]["index"];
    check(emitted==before&&image<data->textures_count,
          "Standard MToon preserves the original shade transform, animation, outline and image association");
    auto split=document.copy_scene();
    auto separate=std::make_shared<SourceMaterialBindings>(*split.active().material_bindings);
    separate->roles[size_t(MToonSlot::Base)].image=std::make_shared<const Image>(Image{1,1,{60,90,120,255}});
    split.active().material_bindings=std::move(separate);
    Document altered;altered.replace(std::move(split));
    check(refuses([&]{altered.export_asset(out/"different-base.glb").get();},"need shared base")&&
          !std::filesystem::exists(out/"different-base.glb"),
          "Incompatible typed and core base owners fail atomically before Standard export");
  }
}

void imported_workflow(const std::filesystem::path &out){
  std::filesystem::create_directories(out);
  auto source=imported_fixture(out/"original.glb",true,true);
  const auto id=source.active().id;
  ShapeKeyEdit edit;edit.action=ShapeKeyAction::Mirror;edit.mirror_frames=ShapeKeyMirrorFrames::RefinedSurface;
  edit.name="Reflected Lift";
  auto direct=source;
  size_t polls=0;
  check(refuses([&]{author_shapekey(direct,id,edit,[&]{return ++polls>32;});},"cancelled")&&
        direct.encode()==source.encode(),"A cancelled imported refinement preserves all source and paint owners");
  author_shapekey(direct,id,edit);
  check_imported(source,direct);
  Document document;document.replace(source);
  document.author_shape(edit);
  const auto file=out/"refined-import.dsculpt";
  document.save_async(file).get();
  check(document.wait_asset()&&document.wait_mesh()&&document.frame().state->error.empty()&&
        Scene::load(file).encode()==direct.encode()&&document.undo()&&document.copy_scene().encode()==source.encode()&&
        document.redo()&&document.copy_scene().encode()==direct.encode(),
        "Imported Mirror has an ordered native Save and exactly one Undo/Redo step");
  auto reopened=Scene::load(file);
  ShapeKeyEdit replace;replace.action=ShapeKeyAction::Replace;replace.target=1;
  replace.positions=reopened.active().painted->mesh().positions;
  const auto &mirrored=reopened.active().deformation->morphs->targets[1].delta;
  for(size_t v=0;v<mirrored.size();++v)replace.positions[v]+=mirrored[v];
  replace.positions[0].z+=.001f;
  check(author_shapekey(reopened,id,replace).changed&&Scene::decode(reopened.encode()).encode()==reopened.encode(),
        "Cold-opened imported refinement supports reauthoring its mirrored endpoint");
  document.replace(direct);
  const auto standard_paint=out/"refined-import-standard-painted.glb";
  std::filesystem::remove(standard_paint);
  check(refuses([&]{document.export_asset(standard_paint).get();},"portable material bake")&&
        !std::filesystem::exists(standard_paint)&&document.copy_scene().encode()==direct.encode(),
        "Standard export rejects an unrepresentable independent paint/source mixture without altering the project");
  const auto painted_glb=out/"refined-import-editable.glb";
  document.export_asset(painted_glb,AssetExportFormat::EditableGlb256).get();
  cgltf_options painted_options{};cgltf_data *painted_data=nullptr;
  const auto parsed=cgltf_parse_file(&painted_options,painted_glb.c_str(),&painted_data);
  std::unique_ptr<cgltf_data,decltype(&cgltf_free)> painted_owner(painted_data,&cgltf_free);
  check(parsed==cgltf_result_success&&cgltf_load_buffers(&painted_options,painted_data,painted_glb.c_str())==cgltf_result_success&&
        cgltf_validate(painted_data)==cgltf_result_success,
        "Editable GLB compiles visible paint and has an independently readable portable mesh");
  const auto reopened_package=Scene::load(painted_glb);
  check(reopened_package.encode()==direct.encode(),"Editable GLB retains the full native project and original import authority");
  const auto raw=imported_fixture(out/"wrapped.glb",false,false);
  auto unpainted=raw;
  author_shapekey(unpainted,raw.active().id,edit);
  check_imported(raw,unpainted);
  document.replace(unpainted);
  const auto glb=out/"refined-import.glb";
  document.export_asset(glb).get();
  cgltf_options options{};cgltf_data *data=nullptr;
  check(cgltf_parse_file(&options,glb.c_str(),&data)==cgltf_result_success,"Independent glTF reader opens the refined textured mesh");
  std::unique_ptr<cgltf_data,decltype(&cgltf_free)> owner(data,&cgltf_free);
  check(cgltf_load_buffers(&options,data,glb.c_str())==cgltf_result_success&&cgltf_validate(data)==cgltf_result_success,
        "Independent glTF validation accepts the exported buffers and attributes");
  const cgltf_primitive *primitive=nullptr;
  for(size_t i=0;i<data->meshes_count;++i)for(size_t p=0;p<data->meshes[i].primitives_count;++p)
    if(data->meshes[i].primitives[p].targets_count==2)primitive=&data->meshes[i].primitives[p];
  check(primitive&&cgltf_find_accessor(primitive,cgltf_attribute_type_texcoord,0)&&
        cgltf_find_accessor(primitive,cgltf_attribute_type_texcoord,1)&&cgltf_find_accessor(primitive,cgltf_attribute_type_texcoord,2)&&
        primitive->material->normal_texture.texcoord==2&&primitive->material->pbr_metallic_roughness.base_color_texture.has_transform,
        "Standard GLB exports both keys and the independent sampler coordinates and transform");
}

void check_imported_binding(const Scene &before,const Scene &after){
  check_imported(before,after);
  const auto &a=before.active(),&b=after.active();
  const auto &d=*b.deformation;
  const auto original=source_rig_instance(before,a),current=source_rig_instance(after,b);
  check(d.refined_skin_source&&original&&current&&original->source_instance==current->source_instance&&
        original->source_node==current->source_node&&
        source_rig_appearance(b)->source_joint_nodes==a.appearance->source_joint_nodes&&
        d.skeleton->encode()==a.deformation->skeleton->encode(),
        "Derived skin retains the original joint IDs, node placement, rest rig and inverse binds");
  const auto &vertices=b.painted->mesh().positions;
  const auto &nodes=a.appearance->source_joint_nodes;
  const auto bone=uint32_t(std::ranges::find(nodes,4u)-nodes.begin());
  for(size_t v=0;v<vertices.size();++v){
    const auto p=vertices[v];const double u=5.*p.x+.5,w=5.*p.y+.5;
    const auto &row=d.skin->vertices[v];
    const auto entry=std::ranges::find(row,bone,&Influence::joint);
    if(row.size()!=2||entry==row.end()||std::abs(entry->weight-(.15+.2*u+.1*w))>1e-7)
      throw std::runtime_error("Refined imported skin weights differ from the original piecewise-linear oracle");
  }
  check(true,"New triangles carry the original continuous joint weight field at authored and interior points");
}

void imported_skin_workflow(const std::filesystem::path &out){
  std::filesystem::create_directories(out);
  const auto source=imported_fixture(out/"source.glb",true,false,false,true);
  const auto id=source.active().id;
  uint64_t sibling=0;
  for(const auto &part:source.objects())if(part.id!=id&&part.appearance)sibling=part.id;
  if(!sibling)throw std::runtime_error("Fixture requires a second primitive on the same imported skin node");
  ShapeKeyEdit mirror;mirror.action=ShapeKeyAction::Mirror;mirror.mirror_frames=ShapeKeyMirrorFrames::RefinedSurface;
  mirror.name="Imported skin counterpart";
  auto result=source;
  author_shapekey(result,id,mirror);
  check_imported_binding(source,result);
  check(result.object(sibling).deformation==source.object(sibling).deformation&&
        weight_objects(result,id,true)==std::vector<uint64_t>({id,sibling}),
        "Refinement retains the unchanged other primitive and the linked weight-paint boundary");
  const auto saved=out/"imported-skin.dsculpt";
  Document document;document.replace(source);document.author_shape(mirror);document.save_async(saved).get();
  check(document.wait_mesh()&&document.copy_scene().encode()==result.encode()&&Scene::load(saved).encode()==result.encode()&&
        document.undo()&&document.copy_scene().encode()==source.encode()&&document.redo()&&document.copy_scene().encode()==result.encode(),
        "The linked topology transaction is one native Undo step with exact ordered Save and cold Open");
  auto posed=Scene::load(saved);
  auto locked=posed;
  locked.object(sibling).locked=true;
  const auto before_locked=locked.encode();
  RigEdit pose;pose.linked_pose=true;pose.joint=JointAdjustment{2,{3,13,6},{.003f,-.007f,.01f}};
  check(refuses([&]{edit_rig(locked,id,pose);},"linked rig part is locked")&&locked.encode()==before_locked,
        "A locked original sibling refuses the linked pose atomically");
  edit_rig(posed,id,pose);
  pose.joint=JointAdjustment{1,{-4,0,17},{0,.008f,.003f}};
  edit_rig(posed,sibling,pose);
  const auto &edited=*posed.active().deformation;
  const auto &peer=*posed.object(sibling).deformation;
  check(!edited.pose.empty()&&edited.skeleton->local_matrices(edited.pose)==peer.skeleton->local_matrices(peer.pose),
        "Pose edits from either primitive update both parts through original source joints");
  auto both=posed;
  author_shapekey(both,sibling,mirror);
  edit_rig(both,sibling,pose);
  const auto &first=*both.active().deformation;
  const auto &second=*both.object(sibling).deformation;
  check(!both.active().appearance&&!both.object(sibling).appearance&&second.refined_skin_source&&
        first.skeleton->local_matrices(first.pose)==second.skeleton->local_matrices(second.pose)&&
        Scene::decode(both.encode()).encode()==both.encode(),
        "Shared pose and native archive survive after every original skin primitive has been refined");
  auto restored=posed;
  ShapeKeyEdit restore;restore.action=ShapeKeyAction::Restore;author_shapekey(restored,id,restore);
  check(restored.active().appearance&&restored.active().painted->mesh().indices==source.active().painted->mesh().indices&&
        restored.active().deformation->skeleton->local_matrices(restored.active().deformation->pose)==peer.skeleton->local_matrices(peer.pose),
        "Shape Restore recovers original accessors while keeping the live shared pose");
  auto foreign=posed;
  auto bad=*foreign.active().deformation;
  ++bad.refined_skin_source->instance;foreign.active().deformation=std::make_shared<const DeformationState>(std::move(bad));
  check(refuses([&]{foreign.validate();},"exact original rig checkpoint"),"A wrong imported instance is refused by the native validator");
  Scene host;host.add_group("Existing boundary");host.add_group("Existing source namespace");
  auto appended=append_native_scene(host,posed);
  check(appended.scene.active().deformation->refined_skin_source->instance!=edited.refined_skin_source->instance&&
        source_rig_instance(appended.scene,appended.scene.active())&&
        Scene::decode(appended.scene.encode()).encode()==appended.scene.encode(),
        "Appending a native project remaps the live original rig and Shape Restore ancestry together");
  document.replace(posed);
  const auto file=out/"imported-skin.glb";document.export_asset(file).get();
  cgltf_options options{};cgltf_data *data=nullptr;
  const auto status=cgltf_parse_file(&options,file.c_str(),&data);
  std::unique_ptr<cgltf_data,decltype(&cgltf_free)> owner(data,&cgltf_free);
  check(status==cgltf_result_success&&cgltf_load_buffers(&options,data,file.c_str())==cgltf_result_success&&
        cgltf_validate(data)==cgltf_result_success&&data->skins_count==1,
        "Standard GLB exposes a single shared skin across the original and refined parts");
  const auto surface=posed.preview_surfaces();
  const auto snapshot=std::ranges::find(surface,id,&ObjectSurface::id);
  if(snapshot==surface.end())throw std::runtime_error("Refined preview lost its mesh snapshot");
  const auto world=source_skin_world_positions(*snapshot);
  check(world&&world->size()==snapshot->mesh.positions.size(),"Posed picking can evaluate the refined surface through the original affine bind");
  const auto start=std::ranges::find_if(snapshot->mesh.positions,[](Vec3 p){return p.x==-.1f&&p.y==-.1f;});
  if(start==snapshot->mesh.positions.end())throw std::runtime_error("Missing common authored corner for linked brushing");
  auto painted=posed;
  WeightBrush brush;brush.from=brush.to=world->at(size_t(start-snapshot->mesh.positions.begin()));
  brush.radius=.007f;brush.joint=2;brush.strength=1;
  WeightToolSettings brush_settings;brush_settings.linked=true;
  const auto stroke=paint_scene_weights(painted,id,std::span(&brush,1),brush_settings);
  check(stroke.surfaces.size()==2&&std::ranges::all_of(stroke.surfaces,[](const auto &part){return part.changed>0;})&&
        painted.active().deformation->refined_skin_source&&source_rig_instance(painted,painted.active()),
        "One linked brush uses the same posed authored corner in both parts and keeps the source rig");
  const cgltf_node *node=nullptr;
  for(size_t n=0;n<data->nodes_count;++n)if(data->nodes[n].skin&&data->nodes[n].mesh&&
      data->nodes[n].mesh->primitives[0].targets_count==2)node=&data->nodes[n];
  if(!node)throw std::runtime_error("GLB lost the refined mesh node or morph channels");
  const auto &primitive=node->mesh->primitives[0];
  const auto *positions=cgltf_find_accessor(&primitive,cgltf_attribute_type_position,0);
  const auto *joints=cgltf_find_accessor(&primitive,cgltf_attribute_type_joints,0);
  const auto *weights=cgltf_find_accessor(&primitive,cgltf_attribute_type_weights,0);
  const cgltf_accessor *morph=nullptr;
  for(size_t at=0;at<primitive.targets[0].attributes_count;++at)
    if(primitive.targets[0].attributes[at].type==cgltf_attribute_type_position)morph=primitive.targets[0].attributes[at].data;
  if(!positions||!morph||!joints||!weights)throw std::runtime_error("GLB lost a refined position, morph or skin accessor");
  for(size_t v=0;v<positions->count;++v){
    float p[3],delta[3],slots[4],values[4];
    if(!cgltf_accessor_read_float(positions,v,p,3)||!cgltf_accessor_read_float(morph,v,delta,3)||
       !cgltf_accessor_read_float(joints,v,slots,4)||!cgltf_accessor_read_float(weights,v,values,4))
      throw std::runtime_error("Independent glTF skin or morph accessor read failed");
    const Vec3 morphed{p[0]+.7f*delta[0],p[1]+.7f*delta[1],p[2]+.7f*delta[2]};
    Vec3 actual{};
    for(size_t k=0;k<4;++k)if(values[k]!=0){
      const auto joint=size_t(slots[k]);ImportedMatrix bind{},transform{};
      if(!cgltf_accessor_read_float(node->skin->inverse_bind_matrices,joint,bind.data(),16))
        throw std::runtime_error("GLB discarded an original inverse bind");
      cgltf_node_transform_world(node->skin->joints[joint],transform.data());
      actual+=import_fixture::transformed(transform,import_fixture::transformed(bind,morphed))*values[k];
    }
    const Vec3 original{p[0],p[1],p[2]};
    const auto vertex=std::ranges::find_if(snapshot->mesh.positions,[&](Vec3 candidate){return length(original-candidate)<1e-7f;});
    if(vertex==snapshot->mesh.positions.end()||length(actual-world->at(size_t(vertex-snapshot->mesh.positions.begin())))>2e-6f)
      throw std::runtime_error("Independent GLB evaluator and refined native skin disagree in world space");
  }
  check(true,"Independent glTF evaluation matches every exported posed and morphed refined vertex");
}

void check_rest_preserves_surface(const Scene &before,const Scene &after,bool same_owner=true){
  const auto a=before.preview_surfaces(),b=after.preview_surfaces();
  bool skinned=false;
  for(const auto &surface:a){
    if(!surface.deformation||!surface.deformation->skin)continue;
    const auto other=std::ranges::find(b,surface.id,&ObjectSurface::id);
    if(other==b.end())throw std::runtime_error("A source rig edit dropped a skinned part");
    const auto original=source_skin_world_positions(surface),current=source_skin_world_positions(*other);
    if(!original||!current||original->size()!=current->size())throw std::runtime_error("A source rig edit lost its exact world skin");
    for(size_t v=0;v<original->size();++v)
      if(length(original->at(v)-current->at(v))>2e-5f)throw std::runtime_error("Rest fitting moved the currently posed refined surface");
    const auto &old=before.object(surface.id),&now=after.object(surface.id);
    if(same_owner&&(old.painted->mesh_owner()!=now.painted->mesh_owner()||old.material_bindings!=now.material_bindings))
      throw std::runtime_error("A rest edit replaced the live mesh, paint or material owner");
    if(!same_owner){
      PaintImageArchive a,b;
      if(old.painted->encode(&a)!=now.painted->encode(&b)||a.encode()!=b.encode())
        throw std::runtime_error("A rest edit changed the saved painted surface");
    }
    if(old.deformation->morphs->topology!=now.deformation->morphs->topology||
       old.deformation->morph_weights!=now.deformation->morph_weights)
      throw std::runtime_error("A rest edit changed the live morph field");
    skinned=true;
  }
  check(skinned,"Refined rest fitting preserves the actual posed surface and its paint and key authority");
}

void imported_rest_workflow(const std::filesystem::path &out){
  std::filesystem::create_directories(out);
  const auto original=imported_fixture(out/"source.glb",true,true,false,true,true);
  const auto id=original.active().id;
  const auto base=capture_source_rest_graph(original,id);
  if(base.parts.size()!=2||base.parents.at(4)!=3||base.parts[0].joint_nodes.size()!=3)
    throw std::runtime_error("Expected two distinct imported skin palettes sharing one source rig");
  ShapeKeyEdit mirror;mirror.action=ShapeKeyAction::Mirror;mirror.mirror_frames=ShapeKeyMirrorFrames::RefinedSurface;
  mirror.name="Fitted counterpart";
  const SourceRestParentEdit reparent{4,5};
  auto refined=original;
  author_shapekey(refined,id,mirror);
  auto fitted=refined;
  check(author_source_rig_rest(fitted,id,{}, {}, {},std::span(&reparent,1)),
        "Linked original-node rest fitting works on a refined primitive");
  check_rest_preserves_surface(refined,fitted);
  const auto &deformation=*fitted.active().deformation;
  const auto &promoted=deformation.refined_skin_source->joint_nodes;
  const auto graph=capture_source_rest_graph(fitted,id);
  check(promoted.size()==4&&promoted.back()==5&&graph.parents.at(4)==5&&
        deformation.skin->encode()==refined.active().deformation->skin->encode(),
        "A cross-skin reparent promotes the exact source joint and retains all old influence slots");
  const auto file=out/"fitted-refined.dsculpt";fitted.save(file);
  check(Scene::load(file).encode()==fitted.encode(),"Promoted source nodes and both original histories survive a cold Open");
  auto portable=imported_fixture(out/"portable-source.glb",true,false,false,true,true);
  author_shapekey(portable,portable.active().id,mirror);
  author_source_rig_rest(portable,portable.active().id,{}, {}, {},std::span(&reparent,1));
  Document document;
  document.replace(portable);
  const auto glb=out/"fitted-refined.glb";document.export_asset(glb).get();
  cgltf_options options{};cgltf_data *data=nullptr;
  const auto status=cgltf_parse_file(&options,glb.c_str(),&data);
  std::unique_ptr<cgltf_data,decltype(&cgltf_free)> owner(data,&cgltf_free);
  if(status!=cgltf_result_success||cgltf_load_buffers(&options,data,glb.c_str())!=cgltf_result_success||cgltf_validate(data)!=cgltf_result_success)
    throw std::runtime_error("An independent reader could not validate the fitted refined GLB");
  const cgltf_skin *exported=nullptr;
  for(size_t n=0;n<data->nodes_count;++n){
    const auto &node=data->nodes[n];
    if(node.skin&&node.mesh&&node.mesh->primitives[0].targets_count==2)exported=node.skin;
  }
  const cgltf_node *child=nullptr,*parent=nullptr;
  if(!exported||exported->joints_count!=4)throw std::runtime_error("GLB dropped the promoted refined joint table");
  for(size_t n=0;n<exported->joints_count;++n){
    const auto *joint=exported->joints[n];
    if(joint->name&&std::string_view(joint->name).starts_with("joint child ["))child=joint;
    if(joint->name&&std::string_view(joint->name).starts_with("Alternate branch ["))parent=joint;
  }
  const auto *ancestor=child?child->parent:nullptr;
  while(ancestor&&ancestor!=parent)ancestor=ancestor->parent;
  check(ancestor&&child->extras.data&&nlohmann::json::parse(child->extras.data).at("retainedFixtureJoint")==17,
        "Independent GLB validation finds the promoted parent and the original joint's opaque metadata");
  auto pose=Scene::load(file);
  RigEdit joint;joint.joint=JointAdjustment{3,{1,8,15},{.003f,.005f,0}};
  edit_rig(pose,id,joint);
  check(capture_source_rest_graph(pose,id).pose_agreement(5).agreement==SourcePoseAgreement::Shared,
        "Pose editing from the promoted helper follows its original identity into the other skin");
  const auto fitted_table=capture_source_rest_graph(pose,id);
  ShapeKeyEdit restore;restore.action=ShapeKeyAction::Restore;
  author_shapekey(pose,id,restore);
  const auto after_shape=capture_source_rest_graph(pose,id);
  check(pose.active().appearance&&pose.active().rig_source&&
        pose.active().painted->mesh().indices==original.active().painted->mesh().indices&&
        after_shape.parents==fitted_table.parents&&source_rest_pose(after_shape).local==source_rest_pose(fitted_table).local,
        "Shape Restore returns original vertices and retains the fitted hierarchy, live pose and rig history");
  restore_rig_source(pose,id);
  check(pose.encode()==original.encode(),"Restoring the rig after restoring the shape recovers the complete original scene");
  auto before_refining=original;
  author_source_rig_rest(before_refining,id,{}, {}, {},std::span(&reparent,1));
  author_shapekey(before_refining,id,mirror);
  check(source_rig_nodes(before_refining.active().deformation.get(),*source_rig_appearance(before_refining.active())).size()==4,
        "Refinement also accepts existing fitted rest rigs with enlarged source palettes");
  auto weighted=before_refining;
  auto changed=std::make_shared<DeformationState>(*weighted.active().deformation);
  auto &row=changed->skin->vertices[0];row[0].weight-=.1f;row.push_back({3,.1f});
  weighted.active().deformation=std::move(changed);
  const auto marked=weighted.encode();
  check(refuses([&]{restore_rig_source(weighted,id);},"still carrying live skin weights")&&weighted.encode()==marked,
        "Rig Restore refuses atomically when a promoted joint carries live weights");
  restore_rig_source(before_refining,id);
  check(before_refining.active().deformation->morphs->topology==refined.active().deformation->morphs->topology&&
        before_refining.active().deformation->morphs->targets.size()==2&&
        before_refining.active().painted->mesh_owner()!=original.active().painted->mesh_owner()&&
        source_rig_nodes(before_refining.active().deformation.get(),*source_rig_appearance(before_refining.active())).size()==3,
        "Rig Restore keeps refined topology, morphs and paint when the rig was fitted before refining");
  author_shapekey(before_refining,id,restore);
  check(before_refining.encode()==original.encode(),"Later Shape Restore keeps the earlier restored original rig");
  document.replace(refined);
  document.begin_rig_fit();auto view=*document.frame().state->rig_fit;
  view.bone_heads.at(2).x+=.018f;
  document.configure_rig_fit(view);document.accept_rig_fit();
  const auto pivot=out/"pivot-refined.dsculpt";document.save_async(pivot).get();
  check(document.wait_asset()&&document.wait_mesh()&&document.frame().state->error.empty(),"The document publishes fitted refined skin before the ordered Save");
  const auto edited=document.copy_scene();
  check_rest_preserves_surface(refined,edited);
  check(Scene::load(pivot).encode()==edited.encode()&&edited.active().rig_source&&
        document.undo()&&document.copy_scene().encode()==refined.encode()&&
        document.redo()&&document.copy_scene().encode()==edited.encode(),
        "Refined pivot fitting is exactly one native Undo step after Save and Open");
}
} // namespace
int main(int argc,char **argv) try {
  const auto source = square();
  if(argc==4&&std::string_view(argv[1])=="--xr-cage-recipe-fixture"){
    auto scene=baked_fixture(false,BakeDependency::Cage);
    ShapeKeyEdit change;change.action=ShapeKeyAction::Mirror;change.name="Reflected slide";
    change.mirror_frames=ShapeKeyMirrorFrames::RefinedSurface;
    const auto id=scene.active().id;
    author_shapekey(scene,id,change);
    RigEdit rest;rest.morph=MorphWeightEdit{0,0};
    edit_rig(scene,id,rest);
    const auto recipe=scene.active().bake_recipe;
    scene.object(recipe->source.object).material.color={.7f,.21f,.3f,1};
    for(const auto &object:scene.objects())scene.object(object.id).transform.position={0,1.3f,-1.1f};
    scene.save(argv[2]);
    bake_object(scene,recipe->source.object,recipe->settings);
    scene.save(argv[3]);
    return 0;
  }
  if(argc==3&&std::string_view(argv[1])=="--ui-fixture"){native_fixture().save(argv[2]);return 0;}
  if(argc==3&&std::string_view(argv[1])=="--ui-rig-fixture"){rigged_fixture().save(argv[2]);return 0;}
  if(argc==3&&std::string_view(argv[1])=="--ui-baked-fixture"){baked_fixture().save(argv[2]);return 0;}
  if(argc==3&&std::string_view(argv[1])=="--baked-authoring"){baked_workflow(argv[2]);return 0;}
  if(argc==3&&std::string_view(argv[1])=="--imported-authoring"){imported_workflow(argv[2]);return 0;}
  if(argc==3&&std::string_view(argv[1])=="--refined-color-authoring"){refined_color_workflow(argv[2]);return 0;}
  if(argc==3&&std::string_view(argv[1])=="--refined-color-bake"){refined_color_bake_workflow(argv[2]);return 0;}
  if(argc==3&&std::string_view(argv[1])=="--refined-polygon-authoring"){refined_polygon_workflow(argv[2]);return 0;}
  if(argc==3&&std::string_view(argv[1])=="--prepared-polygon-authoring"){
    const auto out=std::filesystem::path(argv[2]);
    prepared_polygon_workflow(out/"color",false);
    prepared_polygon_workflow(out/"color-normal",true);
    return 0;
  }
  if(argc==3&&std::string_view(argv[1])=="--baked-polygon-authoring"){
    const auto out=std::filesystem::path(argv[2]);
    prepared_polygon_workflow(out/"canonical",false,true);
    prepared_polygon_workflow(out/"portable",true,true);
    prepared_polygon_workflow(out/"extruded",true,true,true);
    return 0;
  }
  if(argc==3&&std::string_view(argv[1])=="--hdr-polygon-authoring"){
    const auto out=std::filesystem::path(argv[2]);
    refined_polygon_workflow(out/"unbaked",true);
    prepared_polygon_workflow(out/"canonical",false,true,false,true);
    prepared_polygon_workflow(out/"portable",true,true,false,true);
    return 0;
  }
  if(argc==3&&std::string_view(argv[1])=="--refined-retopology"){
    const auto out=std::filesystem::path(argv[2]);
    refined_retopology_workflow(out/"unbaked",false);
    refined_retopology_workflow(out/"hdr-bake",true);
    return 0;
  }
  if(argc==3&&std::string_view(argv[1])=="--refined-mtoon"){
    const auto out=std::filesystem::path(argv[2]);
    refined_mtoon_workflow(out/"painted",1);
    refined_mtoon_workflow(out/"typed-only-uv1",2);
    return 0;
  }
  if(argc==3&&std::string_view(argv[1])=="--refined-mtoon-retopology"){
    const auto out=std::filesystem::path(argv[2]);
    refined_mtoon_retopology_workflow(out/"painted",RetopoToonCase::ColorPaint);
    refined_mtoon_retopology_workflow(out/"tinted",RetopoToonCase::Tint);
    refined_mtoon_retopology_workflow(out/"tinted-hdr",RetopoToonCase::TintedEmission);
    refined_mtoon_retopology_workflow(out/"animated",RetopoToonCase::Animated);
    refined_mtoon_retopology_workflow(out/"tinted-color-paint",RetopoToonCase::TintedColorPaint);
    refined_mtoon_retopology_workflow(out/"two-sided",RetopoToonCase::TwoSided);
    return 0;
  }
  if(argc==3&&std::string_view(argv[1])=="--refined-mtoon-baked-retopology"){
    refined_mtoon_baked_retopology(argv[2]);
    return 0;
  }
  if(argc==3&&std::string_view(argv[1])=="--refined-mtoon-bake-resize"){
    refined_mtoon_bake_resize(argv[2]);
    return 0;
  }
  if(argc==3&&std::string_view(argv[1])=="--native-paired-bake-donor"){
    native_paired_bake_donor(argv[2]);
    return 0;
  }
  if(argc==3&&std::string_view(argv[1])=="--refined-mtoon-paired-glb"){
    refined_mtoon_paired_glb(argv[2]);
    return 0;
  }
  if(argc==4&&std::string_view(argv[1])=="--paired-member-standard-glb"){
    paired_member_standard_glb(argv[2],argv[3]);
    return 0;
  }
  if(argc==5&&std::string_view(argv[1])=="--two-sided-member-glb"){
    const std::string_view mode=argv[4];
    two_sided_member_glb(argv[2],argv[3],mode.starts_with("affine"),mode.ends_with("default"));
    return 0;
  }
  if(argc==3&&(std::string_view(argv[1])=="--refined-mtoon-retopology-xr-fixture"||
               std::string_view(argv[1])=="--refined-mtoon-baked-retopology-xr-fixture")){
    auto file=std::filesystem::path(argv[2]);file.replace_extension(".glb");
    auto fixture=std::string_view(argv[1])=="--refined-mtoon-baked-retopology-xr-fixture"?
        refined_mtoon_baked_guide(file):refined_mtoon_retopology_guide(file,RetopoToonCase::ColorPaint);
    auto &guide=fixture.active();
    guide.group=0;
    guide.affine_edit.reset();
    guide.transform.position={0,0,0};
    guide.transform.scale=4;
    fixture.save(argv[2]);
    return 0;
  }
  if(argc==4&&std::string_view(argv[1])=="--verify-refined-mtoon-retopology-ui"){
    const auto before=Scene::load(argv[2]),after=Scene::load(argv[3]);
    const auto &guide=before.active(),&patch=after.active(),&retained=after.object(guide.id);
    check(patch.retopology&&patch.retopology->source==guide.id&&patch.retopology->topology.faces().size()==1&&
          patch.material_bindings&&patch.painted&&patch.painted->source_maps()&&retained.material_bindings&&retained.deformation&&
          after.objects().size()==before.objects().size()+1&&!retained.visible&&retained.shape_source&&
          retained.material_bindings->material.encode()==guide.material_bindings->material.encode()&&
          retained.deformation->morph_weights==guide.deformation->morph_weights,
          "The saved native patch retains the original MToon guide, pose and Shape Restore");
    const auto &paint=*patch.painted;
    const auto &binding=*patch.material_bindings;
    check(binding.has_mtoon&&binding.roles[size_t(MToonSlot::Shade)].image&&
          binding.roles[size_t(MToonSlot::Normal)].image&&paint.source_maps()->normal.image&&
          std::ranges::equal(paint.layers(),guide.painted->layers(),[](const auto &a,const auto &b){
            return a.id==b.id&&a.name==b.name&&a.visible==b.visible&&a.opacity==b.opacity;
          }),"Native Apply saves the independent projected material roles and editable layers");
    if(guide.painted->baked()){
      const auto &bake=paint.baked();
      check(bake&&bake->emission_field&&!bake->maps.mtoon_normal.rgba.empty()&&
            bake->maps.mtoon_normal.rgba!=bake->maps.normal.rgba&&retained.painted->baked()&&
            retained.painted->baked()->maps.mtoon_normal.rgba==guide.painted->baked()->maps.mtoon_normal.rgba,
            "Native Apply retains both baked normal roles, FLOAT emission and the guide's original Bake");
    }
    return 0;
  }
  if(argc==3&&std::string_view(argv[1])=="--xr-refined-mtoon-fixture"){
    auto file=std::filesystem::path(argv[2]);file.replace_extension(".glb");
    auto fixture=imported_fixture(file,true,true,true,false,false,1);
    const auto id=fixture.active().id;
    for(const auto &o:fixture.objects())if(o.id!=id)fixture.object(o.id).visible=false;
    fixture.active().transform.position={-.35f,-.10f,0};
    fixture.active().transform.scale=2.5;
    fixture.save(argv[2]);
    return 0;
  }
  if(argc==4&&std::string_view(argv[1])=="--verify-refined-mtoon-ui"){
    const auto before=Scene::load(argv[2]);
    auto after=Scene::load(argv[3]);
    const auto &guide=before.active(),&changed=after.active();
    check(changed.material_bindings&&changed.material_bindings->has_mtoon&&
          changed.material_bindings->material.encode()==guide.material_bindings->material.encode()&&
          changed.painted->mesh().indices.size()>guide.painted->mesh().indices.size()&&
          changed.deformation->morphs->targets.size()==2&&
          PaintOverlayFactory::source_coordinates(*changed.painted)[1]&&
          changed.painted->layers().size()==guide.painted->layers().size(),
          "UI refinement owns its typed material, authored UV1, new key and editable layers");
    const auto rgba=refined_vertex_colors(changed.painted->mesh(),*changed.material_bindings);
    check_refined_color_triangles(changed.painted->mesh(),rgba);
    ShapeKeyEdit restore;restore.action=ShapeKeyAction::Restore;
    author_shapekey(after,changed.id,restore);
    check(after.encode()==before.encode(),"The accepted UI refinement restores the exact imported scene");
    return 0;
  }
  if(argc==3&&std::string_view(argv[1])=="--refined-retopology-xr-fixture"){
    auto file=std::filesystem::path(argv[2]);file.replace_extension(".glb");
    auto fixture=baked_polygon_fixture(file,false,false,true,true);
    auto &guide=fixture.active();
    guide.group=0;
    guide.affine_edit.reset();
    guide.transform.position={0,0,0};
    guide.transform.scale=4;
    fixture.save(argv[2]);
    return 0;
  }
  if(argc==4&&std::string_view(argv[1])=="--verify-refined-retopology-ui"){
    const auto before=Scene::load(argv[2]),after=Scene::load(argv[3]);
    const auto &guide=before.active(),&patch=after.active();
    check(patch.retopology&&patch.retopology->source==guide.id&&patch.retopology->topology.faces().size()==1&&
          after.objects().size()==before.objects().size()+1&&!after.object(guide.id).visible,
          "Native Apply saves and activates one separate editable patch above the retained guide");
    auto retained=after;
    retained.erase(patch.id);retained.select(guide.id);retained.object(guide.id).visible=true;
    const auto &kept=retained.active();
    check(kept.painted&&kept.painted->baked()&&kept.painted->baked()->emission_field&&kept.deformation&&
          kept.painted->layers().size()==guide.painted->layers().size()&&kept.painted->baked()->emission_field->encode()==
          guide.painted->baked()->emission_field->encode()&&kept.deformation->morph_weights==guide.deformation->morph_weights,
          "The accepted patch retains the guide's baked radiance, layers and morphs");
    const auto &paint=*patch.painted;
    check(paint.source_maps()&&paint.source_maps()->color.image&&paint.source_maps()->normal.image&&
          paint.baked()&&paint.baked()->emission_field&&patch.material_bindings&&
          patch.material_bindings->physical_emission==guide.material_bindings->physical_emission&&
          std::ranges::count_if(paint.layers(),[](const auto &layer){return !layer.emission_tiles.empty();})==2,
          "Native Apply keeps authored normal and color, FLOAT layers and a separate baked radiance field");
    return 0;
  }
  if(argc==3&&std::string_view(argv[1])=="--hdr-polygon-xr-fixture"){
    auto source=std::filesystem::path(argv[2]);source.replace_extension(".glb");
    baked_polygon_fixture(source,true,false,true,true).save(argv[2]);
    return 0;
  }
  if(argc==3&&std::string_view(argv[1])=="--baked-polygon-xr-fixture"){
    auto source=std::filesystem::path(argv[2]);source.replace_extension(".glb");
    baked_polygon_fixture(source,true).save(argv[2]);
    return 0;
  }
  if(argc==5&&std::string_view(argv[1])=="--verify-cleared-polygon-ui"){
    check_cleared_polygon(Scene::load(argv[2]),Scene::load(argv[3]),Scene::load(argv[4]));
    return 0;
  }
  if(argc==3&&std::string_view(argv[1])=="--prepared-polygon-xr-fixture"){
    auto source=std::filesystem::path(argv[2]);source.replace_extension(".glb");
    prepared_polygon_fixture(source,true,true).save(argv[2]);
    return 0;
  }
  if(argc==4&&std::string_view(argv[1])=="--verify-prepared-polygon-ui"){
    check_prepared_polygon(Scene::load(argv[2]),Scene::load(argv[3]));
    return 0;
  }
  if(argc==3&&std::string_view(argv[1])=="--refined-polygon-xr-fixture"){
    auto source=std::filesystem::path(argv[2]);source.replace_extension(".glb");
    refined_polygon_fixture(source,true).save(argv[2]);
    return 0;
  }
  if(argc==4&&std::string_view(argv[1])=="--verify-refined-polygon-ui"){
    check_refined_polygon(Scene::load(argv[2]),Scene::load(argv[3]));
    return 0;
  }
  if(argc==4&&std::string_view(argv[1])=="--refined-color-bake-ui"){
    auto source=std::filesystem::path(argv[2]);source.replace_extension(".glb");
    auto scene=refined_color_bake_fixture(source,true);
    scene.save(argv[2]);
    const auto recipe=scene.active().bake_recipe;
    bake_object(scene,recipe->source.object,recipe->settings);
    scene.save(argv[3]);return 0;
  }
  if(argc==3&&std::string_view(argv[1])=="--imported-skin-authoring"){imported_skin_workflow(argv[2]);return 0;}
  if(argc==3&&std::string_view(argv[1])=="--imported-rest-authoring"){imported_rest_workflow(argv[2]);return 0;}
  if(argc==3&&(std::string_view(argv[1])=="--ui-refined-rest-fixture"||std::string_view(argv[1])=="--xr-refined-rest-fixture")){
    auto source=std::filesystem::path(argv[2]);source.replace_extension(".glb");
    auto scene=imported_fixture(source,true,true,false,true,true);
    ShapeKeyEdit edit;edit.action=ShapeKeyAction::Mirror;edit.mirror_frames=ShapeKeyMirrorFrames::RefinedSurface;
    edit.name="Fitted counterpart";
    author_shapekey(scene,scene.active().id,edit);
    if(std::string_view(argv[1])=="--xr-refined-rest-fixture"){
      for(const auto &part:scene.objects()){
        if(part.deformation)scene.object(part.id).transform.position={-.38f,1.2f,-1.1f};
        else scene.object(part.id).visible=false;
      }
    }
    scene.save(argv[2]);return 0;
  }
  if(argc==3&&std::string_view(argv[1])=="--inspect-refined-rest"){
    const auto scene=Scene::load(argv[2]);
    std::cout<<nlohmann::json{{"scene",scene.encode()},{"rig_source",bool(scene.active().rig_source)}}.dump()<<'\n';
    return 0;
  }
  if(argc==4&&std::string_view(argv[1])=="--verify-refined-rest-ui"){
    const auto initial=Scene::load(argv[2]),fitted=Scene::load(argv[3]);
    check_rest_preserves_surface(initial,fitted,false);
    const auto a=capture_source_rest_graph(initial,initial.active().id),b=capture_source_rest_graph(fitted,fitted.active().id);
    check(fitted.active().rig_source&&fitted.active().shape_source&&b.rest_local!=a.rest_local,
          "The public fit actually updates original rest joints and retains both histories");
    return 0;
  }
  if(argc==3&&(std::string_view(argv[1])=="--ui-imported-skin-fixture"||std::string_view(argv[1])=="--xr-imported-skin-fixture")){
    auto source=std::filesystem::path(argv[2]);source.replace_extension(".glb");
    auto scene=imported_fixture(source,true,true,false,true);
    if(std::string_view(argv[1])=="--xr-imported-skin-fixture"){
      for(const auto &part:scene.objects()){
        if(part.appearance)scene.object(part.id).transform.position={-.38f,1.2f,-1.1f};
        if(part.id!=scene.active().id)scene.object(part.id).visible=false;
      }
    }
    scene.save(argv[2]);return 0;
  }
  if(argc==3&&(std::string_view(argv[1])=="--ui-imported-fixture"||std::string_view(argv[1])=="--xr-imported-fixture")){
    auto source=std::filesystem::path(argv[2]);source.replace_extension(".glb");
    auto scene=imported_fixture(source,true,true);
    if(std::string_view(argv[1])=="--xr-imported-fixture"){
      scene.active().transform.position={-.38f,1.2f,-1.1f};
      if(scene.objects().front().id!=scene.active().id)scene.object(scene.objects().front().id).visible=false;
    }
    scene.save(argv[2]);return 0;
  }
  if(argc==3&&(std::string_view(argv[1])=="--ui-refined-color-fixture"||std::string_view(argv[1])=="--xr-refined-color-fixture")){
    auto source=std::filesystem::path(argv[2]);source.replace_extension(".glb");
    auto scene=imported_fixture(source,true,true,true);
    if(std::string_view(argv[1])=="--xr-refined-color-fixture"){
      scene.active().transform.position={-.38f,1.2f,-1.1f};
      for(const auto &object:scene.objects())if(object.id!=scene.active().id)scene.object(object.id).visible=false;
    }
    scene.save(argv[2]);return 0;
  }
  if(argc==3&&std::string_view(argv[1])=="--topology-bake"){topology_bake_workflow(argv[2]);return 0;}
  if(argc==3&&std::string_view(argv[1])=="--ui-cage-fixture"){baked_fixture(true,BakeDependency::Cage).save(argv[2]);return 0;}
  if(argc==3&&std::string_view(argv[1])=="--xr-baked-fixture"){
    auto scene=baked_fixture(true);scene.active().transform.position={0,1.3f,-1.1f};scene.save(argv[2]);return 0;
  }
  if(argc==3&&(std::string_view(argv[1])=="--xr-fixture"||std::string_view(argv[1])=="--xr-rig-fixture")){
    auto scene=std::string_view(argv[1])=="--xr-rig-fixture"?rigged_fixture():native_fixture();
    scene.active().transform.position={0,1.3f,-1.1f};scene.save(argv[2]);return 0;
  }
  if(argc==3&&(std::string_view(argv[1])=="--authoring"||std::string_view(argv[1])=="--rigged-authoring")){
    workflow(argv[2],std::string_view(argv[1])=="--rigged-authoring");return 0;
  }
  if(argc==4&&std::string_view(argv[1])=="--verify-ui"){
    check_authored(Scene::load(argv[2]),Scene::load(argv[3]));return 0;
  }
  if(argc==4&&std::string_view(argv[1])=="--verify-imported-ui"){
    check_imported(Scene::load(argv[2]),Scene::load(argv[3]));return 0;
  }
  if(argc==4&&std::string_view(argv[1])=="--verify-refined-color-ui"){
    check_refined_colors(Scene::load(argv[2]),Scene::load(argv[3]));return 0;
  }
  if(argc==4&&std::string_view(argv[1])=="--verify-imported-skin-ui"){
    check_imported_binding(Scene::load(argv[2]),Scene::load(argv[3]));return 0;
  }
  if(argc==2&&std::string_view(argv[1])=="--require-device"){
    try{refine_reflected_key(source,1e-6f);}
    catch(const std::exception &error){std::cout<<error.what()<<'\n';return 0;}
    throw std::runtime_error("Mirror refinement accepted an unavailable GPU");
  }
  if(argc!=1)return 2;
  const auto positions = source->positions;
  const auto indices = source->indices;
  check(refuses([&] { reflected_key_correspondence(*source, 1e-6f); }, "triangle refinement"),
        "Genuine opposite diagonals cannot use the historical corner bijection");
  const auto result = refine_reflected_key(source, 1e-6f);
  check(same(result, refine_reflected_key(source, KeyMirrorPlane{0}, 1e-6f)),
        "Historical zero-plane overload retains exact default geometry/provenance/work semantics");
  auto shifted = std::make_shared<Mesh>(*source);
  for (auto &p : shifted->positions)
    p.x += .125f;
  const auto shifted_positions = shifted->positions;
  const auto shifted_result = refine_reflected_key(shifted, KeyMirrorPlane{.125}, 1e-6f);
  bool plane_exact = shifted_result.plane_offset == .125 && shifted_result.source == shifted &&
                     !shifted_result.source.owner_before(shifted) &&
                     !shifted.owner_before(shifted_result.source) &&
                     shifted_result.corners.size() == result.corners.size() &&
                     shifted_result.opposite == result.opposite;
  for (size_t c = 0; c < result.corners.size() && plane_exact; ++c) {
    const auto &a = result.corners[c], &b = shifted_result.corners[c];
    plane_exact &= length(b.position - (a.position + Vec3{.125f, 0, 0})) < 1e-7f &&
                   a.current.triangle == b.current.triangle &&
                   a.current.barycentric == b.current.barycentric &&
                   a.reflected.triangle == b.reflected.triangle &&
                   a.reflected.barycentric == b.reflected.barycentric;
  }
  check(plane_exact && same_positions(shifted->positions, shifted_positions),
        "Explicit captured plane retains real source coordinates and exact source owners without "
        "recentering");
  check(refuses([&] { refine_reflected_key(shifted, 1e-6f); }, "hole") &&
            same_positions(shifted->positions, shifted_positions),
        "Default user zero plane is never silently shifted to the source center");
  check(refuses([&] { refine_reflected_key(source, KeyMirrorPlane{NAN}, 1e-6f); }, "plane"),
        "Nonfinite explicit plane refuses before derived output");
  check(result.source == source && source->positions.size() == 4 &&
            result.corners.size() > source->indices.size() && result.corners.size() % 3 == 0,
        "Detached refinement keeps the genuine raw4 source and owns newly derived corners");
  double area = 0, field_error = 0, normal_error = 0, tangent_error = 0;
  bool interior = false;
  for (size_t c = 0; c < result.corners.size(); ++c) {
    const auto &v = result.corners[c];
    const auto &o = result.corners[result.opposite[c]];
    check(length(at(*source, v.current) - v.position) < 1e-6f &&
              length(reflect(at(*source, v.reflected)) - v.position) < 1e-6f,
          "Every derived corner has actual source-triangle barycentrics on both sides");
    check(result.opposite[result.opposite[c]] == c &&
              length(v.position - reflect(o.position)) < 1e-6f,
          "Explicit opposite corners form a genuine reflection involution");
    field_error =
        std::max(field_error, std::abs(sampled(v.reflected) - field(-v.position.x, v.position.y)));
    for (auto w : v.current.barycentric)
      interior |= w > 1e-6 && w < 1 - 1e-6;
  }
  for (size_t c = 0; c < result.corners.size(); c += 3) {
    Vec3 p[3];
    std::array<float, 2> uv[3];
    double x = 0, y = 0;
    for (size_t k = 0; k < 3; ++k) {
      const auto &v = result.corners[c + k];
      p[k] = v.position;
      p[k].z += float(sampled(v.reflected));
      uv[k] = {v.position.x + .5f, v.position.y + .5f};
      x += v.position.x / 3.;
      y += v.position.y / 3.;
    }
    area += length(cross(result.corners[c + 1].position - result.corners[c].position,
                         result.corners[c + 2].position - result.corners[c].position)) *
            .5;
    const bool lower = y + .5 <= -x + .5;
    const double fx = lower ? -.04 : .15, fy = lower ? -.10 : .09;
    const auto expected_n = normalized(Vec3{float(-fx), float(-fy), 1});
    const auto actual_n = normalized(cross(p[1] - p[0], p[2] - p[0]));
    normal_error = std::max(normal_error, double(length(expected_n - actual_n)));
    const auto e1 = p[1] - p[0], e2 = p[2] - p[0];
    const float du1 = uv[1][0] - uv[0][0], dv1 = uv[1][1] - uv[0][1], du2 = uv[2][0] - uv[0][0],
                dv2 = uv[2][1] - uv[0][1];
    const auto actual_t = normalized((e1 * dv2 - e2 * dv1) / (du1 * dv2 - du2 * dv1));
    const auto expected_t = normalized(Vec3{1, 0, float(fx)});
    tangent_error = std::max(tangent_error, double(length(actual_t - expected_t)));
  }
  std::cout << "REFINEMENT triangles=" << result.corners.size() / 3 << " area=" << area
            << " field=" << field_error << " N=" << normal_error << " T=" << tangent_error
            << std::endl;
  check(interior && std::abs(area - 1) < 1e-6 && field_error < 1e-7,
        "Nonmatching diagonals retain full area and exact mirrored piecewise field, including real "
        "interior points");
  check(normal_error < 1e-6 && tangent_error < 1e-6,
        "Independent analytic slope and UV derivative verify geometry-provenance N/T construction");
  bool independent_seam = false;
  for (size_t i = 0; i < result.corners.size(); ++i)
    for (size_t j = i + 1; j < result.corners.size(); ++j) {
      const auto &a = result.corners[i];
      const auto &b = result.corners[j];
      if (length(a.position - b.position) < 1e-7f && a.reflected.triangle != b.reflected.triangle) {
        const double x = sampled(a.reflected) + (a.reflected.triangle ? .03 : -.02),
                     y = sampled(b.reflected) + (b.reflected.triangle ? .03 : -.02);
        independent_seam |= std::abs(x - y) > .049;
      }
    }
  check(independent_seam, "Coincident derived corners keep distinct original face fields without "
                          "choosing or averaging their seam");
  auto reversed_source = std::make_shared<Mesh>(*source);
  for (size_t c = 0; c < reversed_source->indices.size(); c += 3)
    std::swap(reversed_source->indices[c + 1], reversed_source->indices[c + 2]);
  reversed_source->normals.assign(4, {0, 0, -1});
  const auto reverse_result = refine_reflected_key(reversed_source, 1e-6f);
  bool reverse_winding = true;
  for (size_t c = 0; c < reverse_result.corners.size(); c += 3)
    reverse_winding &=
        cross(reverse_result.corners[c + 1].position - reverse_result.corners[c].position,
              reverse_result.corners[c + 2].position - reverse_result.corners[c].position)
            .z < 0;
  check(reverse_winding, "Refinement preserves actual original clockwise source winding rather "
                         "than imposing projection order");
  auto vertical = std::make_shared<Mesh>(*source);
  for (auto &p : vertical->positions)
    p = {0, p.x, p.y};
  vertical->normals.assign(4, {1, 0, 0});
  const auto vertical_result = refine_reflected_key(vertical, 1e-6f);
  bool vertical_winding = true;
  for (size_t c = 0; c < vertical_result.corners.size(); c += 3)
    vertical_winding &=
        cross(vertical_result.corners[c + 1].position - vertical_result.corners[c].position,
              vertical_result.corners[c + 2].position - vertical_result.corners[c].position)
            .x > 0;
  check(vertical_winding, "Geometry-only reflection on its fixed plane retains actual corner "
                          "winding; it mints no role-normal parity certificate");
  size_t low = 1, high = 1024 * 1024;
  while (low < high) {
    const size_t mid = low + (high - low) / 2;
    KeyMirrorLimits bound;
    bound.max_bytes = mid;
    bool accepted = false;
    try {
      accepted = same(result, refine_reflected_key(source, 1e-6f, bound));
    } catch (const std::length_error &) {
    }
    if (accepted)
      high = mid;
    else
      low = mid + 1;
  }
  KeyMirrorLimits exact_cap;
  exact_cap.max_bytes = low;
  check(same(result, refine_reflected_key(source, 1e-6f, exact_cap)),
        "Exact conservative prospective byte cap accepts deterministic output");
  exact_cap.max_bytes = low - 1;
  check(refuses([&] { refine_reflected_key(source, 1e-6f, exact_cap); }, "quota"),
        "One byte below the conservative prospective cap refuses before the prohibited allocation");
  std::cout << "EXACT_FORECAST_CAP " << low << std::endl;
  auto quantized = std::make_shared<Mesh>(*source);
  for (auto &p : quantized->positions)
    p.y += 8388600.f;
  check(
      refuses([&] { refine_reflected_key(quantized, 1e-6f); }, "represent"),
      "Derived float positions cannot hide barycentric quantization outside the actual tolerance");
  auto duplicate = std::make_shared<Mesh>(*source);
  duplicate->indices.insert(duplicate->indices.end(), source->indices.begin(),
                            source->indices.end());
  check(refuses([&] { refine_reflected_key(duplicate, 1e-6f); }, "ambiguous"),
        "Coincident distinct source faces cannot silently borrow a nearest seam owner");
  auto asymmetric = std::make_shared<Mesh>(*source);
  asymmetric->positions[1].x += .1f;
  check(refuses([&] { refine_reflected_key(asymmetric, 1e-6f); }, "hole"),
        "Unrepresented reflected geometry refuses without widening the declared tolerance");
  auto oversized = std::make_shared<Mesh>();
  oversized->positions.resize(2'000'001);
  check(refuses([&] { refine_reflected_key(oversized, 1e-6f); }, "source streams"),
        "Input stream cardinality is bounded before uninterruptible mesh validation");
  oversized.reset();
  KeyMirrorLimits limits;
  limits.max_bytes = 1;
  check(refuses([&] { refine_reflected_key(source, 1e-6f, limits); }, "quota"),
        "Actual scratch/output allocation is preflighted against its unchanged explicit cap");
  limits = {};
  limits.max_work = 1;
  check(refuses([&] { refine_reflected_key(source, 1e-6f, limits); }, "work"),
        "Actual pair work is bounded before broad-phase arrays");
  limits = {};
  size_t polls = 0;
  limits.cancelled = [&] {
    ++polls;
    return false;
  };
  refine_reflected_key(source, 1e-6f, limits);
  for (size_t cut : {size_t(1), polls / 2, polls}) {
    size_t at = 0;
    limits.cancelled = [&] { return ++at >= cut; };
    check(refuses([&] { refine_reflected_key(source, 1e-6f, limits); }, "cancelled") &&
              same_positions(source->positions, positions) && source->indices == indices,
          "Early middle and late cancellation return no partial derived domain or changed source");
  }
  limits = {};
  limits.max_work = result.work_units;
  check(same(result, refine_reflected_key(source, 1e-6f, limits)),
        "Exact measured work boundary accepts");
  limits.max_work = result.work_units - 1;
  check(refuses([&] { refine_reflected_key(source, 1e-6f, limits); }, "work"),
        "One work unit below refuses without a partial returned domain");
  allocation::calls = 0;
  allocation::count = true;
  auto measured = refine_reflected_key(source, 1e-6f);
  allocation::count = false;
  const auto calls = allocation::calls;
  check(calls > 0 && calls < 1000,
        "Detached common refinement has a finite measured allocation frontier");
  for (size_t cut = 0; cut < calls; ++cut) {
    allocation::remaining = long(cut);
    bool failed = false;
    try {
      refine_reflected_key(source, 1e-6f);
    } catch (const std::bad_alloc &) {
      failed = true;
    } catch (...) {
      allocation::remaining = -1;
      throw;
    }
    allocation::remaining = -1;
    if (!failed || !same_positions(source->positions, positions) || source->indices != indices)
      throw std::runtime_error("Persistent common-refinement allocation rollback failed at " +
                               std::to_string(cut));
  }
  check(same(result, refine_reflected_key(source, 1e-6f)),
        "All persistent allocation denials leave an exact deterministic retry and original source");
  std::cout << "ALLOCATION_PREFIXES " << calls << " POLLS " << polls << " WORK_UNITS "
            << result.work_units << '\n';

  auto broad=std::make_shared<Mesh>();
  constexpr size_t squares=5000;
  broad->positions.reserve(squares*4);
  broad->indices.reserve(squares*6);
  for(size_t i=0;i<squares;++i){
    const auto start=uint32_t(broad->positions.size());
    for(auto p:positions)broad->positions.push_back({p.x,p.y+float(i)*2,p.z});
    for(auto v:indices)broad->indices.push_back(start+v);
  }
  broad->normals.assign(broad->positions.size(),{0,0,1});
  const auto scaled=refine_reflected_key(broad,.002f);
  bool exact=scaled.corners.size()==squares*result.corners.size();
  for(size_t i=0;i<scaled.corners.size()&&exact;++i){
    const auto &c=scaled.corners[i];
    const auto &expected=result.corners[i%result.corners.size()];
    const auto square_index=i/result.corners.size();
    exact=c.current.triangle==square_index*2+expected.current.triangle&&
      c.reflected.triangle==square_index*2+expected.reflected.triangle&&
      c.current.barycentric==expected.current.barycentric&&c.reflected.barycentric==expected.reflected.barycentric&&
      scaled.opposite[i]==square_index*result.corners.size()+result.opposite[i%result.corners.size()];
  }
  check(exact&&scaled.work_units<3'000'000,"10,000 triangles pass the old pair-count limit and match every ordered corner and barycentric oracle");
  std::cout<<"INDEXED_REFINEMENT "<<broad->indices.size()/3<<" input triangles "<<scaled.corners.size()/3
           <<" output triangles "<<scaled.work_units<<" work units\nPASS "<<checks<<" detached common-refinement checks\n";
  return 0;
} catch (const std::exception &e) {
  allocation::remaining = -1;
  allocation::count = false;
  std::cerr << "FAIL " << e.what() << std::endl;
  return 1;
}
