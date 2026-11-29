// SPDX-License-Identifier: GPL-3.0-or-later
#include "dome/document.hpp"
#include "dome/scene-file.hpp"
#include "dome/bake-recipe.hpp"
#include "morph-normal-basis.hpp"
#include <nlohmann/json.hpp>
#include <cctype>
#include <cstring>
#include <iostream>
#include <numbers>
using namespace dome;
namespace {
size_t checks=0;
void check(bool value,const char *why){if(!value)throw std::runtime_error(why);++checks;std::cout<<"PASS "<<why<<std::endl;}
bool exact_mesh(const Mesh &a,const Mesh &b){return a.positions.size()==b.positions.size()&&a.normals.size()==b.normals.size()&&a.indices==b.indices&&a.uv==b.uv&&a.uv_pins==b.uv_pins&&a.uv_seams==b.uv_seams&&std::memcmp(a.positions.data(),b.positions.data(),a.positions.size()*sizeof(Vec3))==0&&std::memcmp(a.normals.data(),b.normals.data(),a.normals.size()*sizeof(Vec3))==0;}
Mesh mesh(float radius,float z){Mesh m;m.positions={{-radius,-radius,z},{radius,-radius,z},{radius,radius,z},{-radius,radius,z}};m.normals.assign(4,{0,0,1});m.indices={0,1,2,0,2,3};m.uv={{{0,0}},{{1,0}},{{1,1}},{{0,1}}};m.uv_pins={1,0,0,1};m.uv_seams={1,0,1,0,1,0};return m;}
Scene fixture(){Scene scene;auto low=mesh(.1f,0);low.normals={normalized(Vec3{.1f,.1f,1}),normalized(Vec3{-.6f,.2f,1}),normalized(Vec3{.3f,.7f,1}),normalized(Vec3{.6f,-.4f,1})};scene.active().mesh_active=true;scene.active().painted=std::make_shared<PaintedMesh>(low,64);DeformationState d(low);d.morphs=MorphSet(low);auto edited=low.positions;edited[0].z=.02f;d.morphs->set_target(low,"Lift",edited);edited=low.positions;edited[2].z=-.02f;d.morphs->set_target(low,"Lower",edited);d.morph_weights={0.f,-0.f};scene.set_deformation(1,d);scene.add("Read-only high source",Volume{});scene.active().mesh_active=true;scene.active().visible=false;scene.active().locked=true;scene.active().painted=std::make_shared<PaintedMesh>(mesh(.3f,.02f),64);scene.select(1);return scene;}
void ready(Document &d){if(!d.wait_asset()||!d.wait_mesh()||!d.frame().state->error.empty())throw std::runtime_error("Native worker failed: "+d.frame().state->error);}
void verify_weighted_morphs(){
 constexpr uint32_t faces=8213;
 Mesh rest;
 rest.positions.push_back({});
 for(uint32_t v=0;v<faces;++v){
  const auto angle=2*std::numbers::pi_v<double>*v/faces;
  rest.positions.push_back({float(.14*std::cos(angle)),float(.14*std::sin(angle)),float(.02*std::sin(3*angle))});
 }
 const auto second_center=uint32_t(rest.positions.size());
 rest.positions.push_back(rest.positions.front());
 for(uint32_t f=0;f<faces;++f)rest.indices.insert(rest.indices.end(),{f<faces-7?0:second_center,f+1,(f+1)%faces+1});
 rest.normals.assign(rest.positions.size(),{0,0,1});
 const auto source=rest;
 std::vector<uint32_t> origins(rest.positions.size(),UINT32_MAX);
 origins.front()=origins.back()=0;
 MorphSet morphs(rest);
 std::vector<float> weights;
 for(uint32_t t=0;t<70;++t){
  auto &target=morphs.targets.emplace_back(MorphTarget{"Target "+std::to_string(t),{}});
  for(const auto p:rest.positions)target.delta.push_back({p.y*(.001f*t),p.x*(-.0004f*t),
      (p.x+p.y)*(.0007f*(t%13))+.0001f*(t%7)});
  weights.push_back(t%9==0?-.125f:.125f);
 }
 const auto check_pose=[&](const SkinWeights *skin,bool shared){
  auto reference=rest;
  reference.normals.assign(rest.normals.size(),{});
  for(size_t t=0;t<weights.size();++t)
   for(size_t v=0;v<reference.positions.size();++v)reference.positions[v]+=morphs.targets[t].delta[v]*weights[t];
  const auto group=[&](uint32_t v){return shared&&v==second_center?0u:v;};
  for(size_t c=0;c<rest.indices.size();c+=3){
   auto a=rest.indices[c],b=rest.indices[c+1],d=rest.indices[c+2];
   auto n=cross(reference.positions[b]-reference.positions[a],reference.positions[d]-reference.positions[a]);
   reference.normals[group(a)]+=n;
   reference.normals[group(b)]+=n;
   reference.normals[group(d)]+=n;
  }
  for(auto &n:reference.normals)n=normalized(n);
  if(shared)reference.normals.back()=reference.normals.front();
  const auto result=detail::evaluate_morph(morphs,rest,weights,origins,skin,{});
  float normal_error=0;
  for(size_t v=0;v<reference.normals.size();++v)
   normal_error=std::max(normal_error,length(result.normals[v]-reference.normals[v]));
  const bool exact_positions=std::memcmp(result.positions.data(),reference.positions.data(),result.positions.size()*sizeof(Vec3))==0;
  std::cout<<"MORPH_BATCH faces="<<faces<<" terms="<<weights.size()<<" shared="<<shared
           <<" exact_positions="<<exact_positions<<" maximum_normal_error="<<normal_error<<'\n';
  check(exact_positions&&normal_error<2e-6f&&result.indices==reference.indices,
        shared?"Ordered GPU morph batches match the scatter oracle across a high-valence UV seam":
               "Different skin rows on coincident corners preserve distinct normal groups");
 };
 check_pose(nullptr,true);
 SkinWeights skin;
 skin.vertices.assign(rest.positions.size(),{{0,1}});
 skin.vertices.back()={{1,1}};
 check_pose(&skin,false);
 int checkpoints=0;
 bool interrupted=false;
 try{(void)detail::evaluate_morph(morphs,rest,weights,origins,nullptr,[&]{return ++checkpoints>=9;});}
 catch(const std::runtime_error &e){interrupted=std::string_view(e.what()).find("cancelled")!=std::string_view::npos;}
 check(interrupted&&exact_mesh(rest,source),"Morph cancellation preserves the exact input mesh");
}
}
int main(int argc,char **argv)try{
 if(argc==2&&std::string_view(argv[1])=="--missing-morph-gpu"){
  const auto scene=fixture();
  const auto &object=scene.active();
  try{(void)object.deformation->morphs->evaluate(object.painted->mesh(),std::array<float,2>{1.f,0.f});}
  catch(const std::exception &error){
   auto message=std::string(error.what());
   std::ranges::transform(message,message.begin(),[](unsigned char c){return char(std::tolower(c));});
   check(message.find("device")!=std::string::npos||message.find("gpu")!=std::string::npos,
         "Active morph evaluation reports the unavailable GPU");
   return 0;
  }
  throw std::runtime_error("Active morph evaluation succeeded without a compute GPU");
 }
 if(argc!=2)return 2;const std::filesystem::path out=argv[1];std::filesystem::create_directories(out);auto initial=fixture();const auto original=initial.encode();const auto &rest=initial.active().painted->mesh();
 check(exact_mesh(initial.active().deformation->preview(rest),rest),"Explicit zero and signed-zero morph weights retain the complete artist-authored rest mesh");
 auto empty=*initial.active().deformation;empty.morph_weights.clear();check(exact_mesh(empty.preview(rest),initial.active().deformation->preview(rest)),"Implicit and explicit zero morph state have identical native shading");
 Document doc;doc.replace(initial.snapshot());ready(doc);check(doc.copy_scene().encode()==original,"Native publication preserves exact morph weights, authored normals and source data");
 ObjectBakeSettings settings;settings.ao_samples=0;settings.padding=0;
 doc.bake_from_object(2,settings);ready(doc);auto baked=doc.copy_scene();const auto accepted=baked.encode();
 check(bool(baked.active().painted->baked()),"Actual native Bake accepts an unchanged authored rest surface with zero morph weights");
 // Scene30 adds a recipe field to every object record, including a null field
 // on the untouched source. Compare complete sources in the actual capability
 // context rather than treating that archive-shape change as a source edit.
 auto reference=initial;reference.active().bake_recipe=capture_bake_recipe(initial,2,settings);
 check(accepted.at("version")==30&&baked.active().bake_recipe&&
   baked.active().bake_recipe->encode()==reference.active().bake_recipe->encode()&&initial.encode()==original,
   "Zero-weight Bake records the actual source/settings recipe without changing its input Scene");
 check(exact_mesh(baked.active().painted->mesh(),rest)&&accepted.at("objects").at(1)==reference.encode().at("objects").at(1)&&accepted.at("objects").at(0).at("deformation")==original.at("objects").at(0).at("deformation"),"Actual Bake retains the complete rest mesh, morphs and read-only source");
 check(doc.undo()&&doc.copy_scene().encode()==original&&doc.redo()&&doc.copy_scene().encode()==accepted,"Native Bake remains one exact Undo and Redo transaction");ready(doc);
 doc.save(out/"zero-morph-rest.dsculpt");auto loaded=Scene::load(out/"zero-morph-rest.dsculpt");check(loaded.encode()==accepted&&std::signbit(loaded.active().deformation->morph_weights.at(1))&&exact_mesh(loaded.active().deformation->preview(loaded.active().painted->mesh()),rest),"Native Save and restart retain authored rest normals and signed-zero morph state");
 doc.export_asset(out/"zero-morph-rest.glb",AssetExportFormat::EditableGlb256).get();auto recovered=load_scene_file(out/"zero-morph-rest.glb").scene;check(recovered.encode()==accepted&&std::signbit(recovered.active().deformation->morph_weights.at(1))&&exact_mesh(recovered.active().deformation->preview(recovered.active().painted->mesh()),rest),"Actual editable GLB worker and native recovery retain exact authored rest shading");
 auto posed=initial;auto changed=*posed.active().deformation;changed.morph_weights={1,0};posed.set_deformation(1,changed);const auto before=posed.encode();bool refused=false;try{bake_object(posed,2,settings);}catch(const std::logic_error &){refused=true;}check(refused&&posed.encode()==before,"A genuinely active morph still refuses rest-only Bake without changing any scene data");
 auto cancelling=*initial.active().deformation->morphs;
 cancelling.targets[1].delta=cancelling.targets[0].delta;
 check(exact_mesh(cancelling.evaluate(rest,std::array<float,2>{1.f,-1.f}),rest),
       "Cancelling active terms preserve the exact rest positions and authored normals");
 verify_weighted_morphs();
 std::cout<<"PASS "<<checks<<" native zero-morph rest checks\n";return 0;
}catch(const std::exception &e){std::cerr<<"FAIL "<<e.what()<<'\n';return 1;}
