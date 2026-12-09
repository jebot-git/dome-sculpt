// SPDX-License-Identifier: GPL-3.0-or-later
#include "dome/vrm-expression.hpp"
#include "dome/source-placement.hpp"
#include "dome/material-bindings.hpp"
#include "source-paint-parameters.hpp"
#include "import-texture-transform.hpp"
#include "vrm-painted.hpp"
#include "vrm1-normal-authority.hpp"
#include "vrm1-metadata.hpp"
#include <algorithm>
#include <set>
#include <limits>
namespace dome {
namespace {
using J=nlohmann::json;
std::shared_ptr<const SourceNodePlacement> placement(const Scene &s,const SculptObject &o){
 std::shared_ptr<const SourceNodePlacement> result;
 for(const auto &g:s.group_path(o.group))if(g.source_placement)result=g.source_placement;
 if(!result||!result->model||!o.appearance||result->model->asset!=o.appearance->asset||
    result->model->original_bytes!=o.appearance->original_bytes||o.appearance->source_node<0||
    result->source_node!=uint32_t(o.appearance->source_node))
  throw std::invalid_argument("VRM expression needs authenticated source-node placement");
 result->validate();const auto path=s.group_path(o.group);
 if(std::none_of(path.begin(),path.end(),[&](const auto &g){return g.id==result->source_instance;}))
  throw std::invalid_argument("VRM expression source-instance root is not live in its owning path");
 return result;
}
bool belongs_to_expression_avatar(const Scene &scene, const SculptObject &object,
                                  const SourceNodePlacement &owner) {
 if (!object.appearance) return false;
 std::shared_ptr<const SourceNodePlacement> candidate;
 for (const auto &group : scene.group_path(object.group))
  if (group.source_placement) candidate = group.source_placement;
 if (!candidate || candidate->model != owner.model || candidate->source_instance != owner.source_instance) return false;
 (void)placement(scene, object);
 return true;
}
std::vector<std::optional<uint32_t>> expression_source_targets(const SculptObject &object) {
 if (!object.deformation || !object.deformation->morphs) return {};
 const auto count = object.deformation->morphs->targets.size();
 std::vector<std::optional<uint32_t>> result;
 result.reserve(count);
 if (object.material_bindings && object.material_bindings->normal_frames) {
  const auto &frames = *object.material_bindings->normal_frames;
  if (frames.current_targets.size() != count) throw std::invalid_argument("VRM1 expression morph frame identity is stale");
  for (const auto id : frames.current_targets) {
   const auto at = std::ranges::find(frames.targets, id, &FrameTargetIdentity::id);
   if (at == frames.targets.end()) throw std::invalid_argument("VRM1 expression morph has no actual frame target");
   result.push_back(at->source_target);
  }
 } else {
  const auto &source = object.appearance->source_morph_targets;
  if (source.size() != count) throw std::invalid_argument("VRM1 expression requires explicit original morph identities");
  result.assign(source.begin(), source.end());
 }
 return result;
}
J original(const CreatorSourceModel &model,const std::function<bool()> &cancelled){
 if(!model.asset||model.asset->avatar_version!=ImportedAvatarVersion::Vrm1||!model.original_bytes)
  throw std::invalid_argument("Static VRM1 expressions require actual retained VRM1.0 source");
 return detail::read_vrm_source_json(*model.original_bytes,cancelled);
}

struct LegacyTextureBind {
  enum class Axis { Both, S, T };
  uint32_t material;
  Axis axis;
  std::array<float, 4> target;
  float weight;
};

Vrm1ExpressionEvaluation legacy_gaze(const J &source, const Vrm1ExpressionWeights &weights,
                                    std::vector<LegacyTextureBind> &textures,
                                    const std::function<bool()> &cancelled) {
  constexpr std::pair<std::string_view, const char *> presets[] = {
      {"lookleft", "lookLeft"}, {"lookright", "lookRight"}, {"lookup", "lookUp"}, {"lookdown", "lookDown"}};
  constexpr std::pair<std::string_view, const char *> properties[] = {
      {"_Color", "color"}, {"_ShadeColor", "shadeColor"}, {"_EmissionColor", "emissionColor"},
      {"_RimColor", "rimColor"}, {"_OutlineColor", "outlineColor"}};
  const auto stop = [&] {
    if (cancelled && cancelled()) throw std::runtime_error("VRM 0.0 gaze expression cancelled");
  };
  const auto &avatar = source.at("extensions").at("VRM");
  const auto groups = avatar.at("blendShapeMaster").find("blendShapeGroups");
  std::multimap<std::string, uint32_t> materials;
  if (const auto raw = source.find("materials"); raw != source.end()) {
    for (uint32_t id = 0; id < raw->size(); ++id) {
      stop();
      const auto name = raw->at(id).value("name", "");
      if (!name.empty()) materials.emplace(name, id);
    }
  }
  Vrm1ExpressionEvaluation result;
  if (groups != avatar.at("blendShapeMaster").end()) for (const auto &group : *groups) {
    stop();
    const auto name = group.value("presetName", "unknown");
    const auto preset = std::ranges::find_if(presets, [&](const auto &entry) { return entry.first == name; });
    if (preset == std::end(presets)) continue;
    const auto at = weights.preset.find(preset->second);
    float weight = at == weights.preset.end() ? 0.f : at->second;
    if (group.value("isBinary", false)) weight = weight > .5f ? 1.f : 0.f;
    if (!result.effective.preset.emplace(preset->second, weight).second) continue;
    if (const auto binds = group.find("binds"); binds != group.end()) for (const auto &bind : *binds) {
      stop();
      auto &target = result.morphs[{bind.at("mesh").get<uint32_t>(), bind.at("index").get<uint32_t>()}];
      target += bind.at("weight").get<float>() * .01f * weight;
      if (!std::isfinite(target)) throw std::invalid_argument("VRM 0.0 accumulated morph is nonfinite");
    }
    const auto binds = group.find("materialValues");
    if (!weight || binds == group.end()) continue;
    for (const auto &bind : *binds) {
      stop();
      const auto name = bind.at("materialName").get<std::string>();
      const auto property = bind.at("propertyName").get<std::string>();
      const auto [begin,end] = materials.equal_range(name);
      const auto color = std::ranges::find_if(properties, [&](const auto &entry) { return entry.first == property; });
      for (auto material = begin; material != end; ++material) {
        stop();
        const auto target = bind.at("targetValue").get<std::array<float,4>>();
        if (color != std::end(properties)) result.colors.push_back({material->second, color->second, target, weight});
        else if (property == "_MainTex_ST" || property == "_MainTex_ST_S" || property == "_MainTex_ST_T") {
          const auto axis = property == "_MainTex_ST_S" ? LegacyTextureBind::Axis::S :
              property == "_MainTex_ST_T" ? LegacyTextureBind::Axis::T : LegacyTextureBind::Axis::Both;
          textures.push_back({material->second, axis, target, weight});
        } else
          throw std::invalid_argument("VRM 0.0 gaze material property is unsupported: " + property);
      }
    }
  }
  if (result.effective.preset.empty()) throw std::invalid_argument("This VRM avatar has no gaze expression presets");
  return result;
}

void apply_legacy_texture(MToonTexture &texture, uint32_t material, const std::vector<LegacyTextureBind> &binds) {
  const auto scale = texture.scale, offset = texture.offset;
  std::array<double,2> delta_scale{}, delta_offset{};
  for (const auto &bind : binds) {
    if (bind.material != material) continue;
    // Unity stores (scaleX, scaleY, offsetX, offsetY) with V increasing upwards.
    if (bind.axis != LegacyTextureBind::Axis::T) {
      delta_scale[0] += (double(bind.target[0])-scale[0])*bind.weight;
      delta_offset[0] += (double(bind.target[2])-offset[0])*bind.weight;
    }
    if (bind.axis != LegacyTextureBind::Axis::S) {
      delta_scale[1] += (double(bind.target[1])-scale[1])*bind.weight;
      delta_offset[1] += (1.0-bind.target[3]-bind.target[1]-offset[1])*bind.weight;
    }
  }
  for (size_t axis = 0; axis < 2; ++axis) {
    texture.scale[axis] = float(scale[axis] + delta_scale[axis]);
    texture.offset[axis] = float(offset[axis] + delta_offset[axis]);
  }
}
std::array<float,3> array(Vec3 v){return {v.x,v.y,v.z};}
Vec3 vector(std::array<float,3> v){return {v[0],v[1],v[2]};}
template<size_t N>std::array<float,N> color(std::array<float,N> initial,const std::vector<Vrm1ExpressionColor> &binds,uint32_t material,std::string_view type){
 auto result=initial;for(size_t k=0;k<N;++k){double value=initial[k];for(const auto &bind:binds)if(bind.material==material&&bind.type==type)value+=(double(bind.target[k])-initial[k])*bind.weight;
  if(!std::isfinite(value)||std::abs(value)>std::numeric_limits<float>::max())throw std::invalid_argument("VRM1 expression color is outside finite native representation");result[k]=float(value);}
 return result;
}
std::array<float,6> uv(std::array<float,6> initial,float rotation,const std::vector<Vrm1ExpressionUv> &binds,uint32_t material){
 double weight=0;std::array<double,2> scale{},offset{};
 for(const auto &b:binds)if(b.material==material){weight+=b.weight;for(size_t k=0;k<2;++k){scale[k]+=double(b.scale[k])*b.weight;offset[k]+=double(b.offset[k])*b.weight;}}
 const double c=std::cos(double(rotation)),s=std::sin(double(rotation));
 return {float(initial[0]*(1-weight)+c*scale[0]),float(initial[1]*(1-weight)-s*scale[1]),
         float(initial[2]*(1-weight)+s*scale[0]),float(initial[3]*(1-weight)+c*scale[1]),
         float(initial[4]*(1-weight)+offset[0]),float(initial[5]*(1-weight)+offset[1])};
}
}
std::vector<Vrm1ExpressionDescription> describe_vrm1_expressions(const Scene &scene,uint64_t object,
 const std::function<bool()> &cancelled){
 auto stop=[&]{if(cancelled&&cancelled())throw std::runtime_error("VRM1 expression catalog cancelled");};stop();
 const auto owner=placement(scene,scene.object(object));const auto json=original(*owner->model,cancelled);
 const auto evaluated=evaluate_vrm1_expressions(json,{},cancelled);(void)evaluated;
 using ShapeTargets = std::vector<Vrm1ExpressionShapeTarget>;
 std::map<std::pair<uint32_t, uint32_t>, std::shared_ptr<ShapeTargets>> shape_targets;
 for (const auto &part : scene.objects()) {
  stop();
  if (!belongs_to_expression_avatar(scene, part, *owner) || !part.mesh_active || !part.painted || source_is_dormant(part)) continue;
  const auto targets = expression_source_targets(part);
  std::set<uint32_t> seen;
  for (size_t key = 0; key < targets.size(); ++key) {
   if (!targets[key]) continue;
   if (!seen.insert(*targets[key]).second)
    throw std::invalid_argument("VRM1 expression has conflicting original morph identities");
   auto &matches = shape_targets[{uint32_t(part.appearance->source_node), *targets[key]}];
   if (!matches) matches = std::make_shared<ShapeTargets>();
   matches->push_back({part.id, key});
  }
 }
 std::vector<Vrm1ExpressionDescription> result;
 const auto definitions=json.at("extensions").at("VRMC_vrm").value("expressions",J::object());
 for(bool custom:{false,true}){
  const auto table=definitions.value(custom?"custom":"preset",J::object());
  for (const auto &entry : table.items()) {
   stop();
   Vrm1ExpressionDescription description{entry.key(), custom, entry.value().value("isBinary", false), {}, 0};
   if (const auto binds = entry.value().find("morphTargetBinds"); binds != entry.value().end() && !binds->empty()) {
    auto bindings = std::make_shared<std::vector<Vrm1ExpressionMorphBinding>>();
    bindings->reserve(binds->size());
    for (const auto &bind : *binds) {
     stop();
     const auto node = bind.at("node").get<uint32_t>(), target = bind.at("index").get<uint32_t>();
     const auto found = shape_targets.find({node, target});
     const auto matched = found == shape_targets.end() ? nullptr : found->second;
     bindings->push_back({node, target, bind.at("weight").get<float>(), description.morph_rows, matched});
     description.morph_rows += matched ? matched->size() : 1;
    }
    description.morph_bindings = std::move(bindings);
   }
   result.push_back(std::move(description));
  }
 }
 stop();return result;
}
static Scene expression_pose(const Scene &baseline,uint64_t object,
 const Vrm1ExpressionWeights &weights,const std::function<bool()> &cancelled,bool gaze_only){
 auto stop=[&]{if(cancelled&&cancelled())throw std::runtime_error("Static VRM1 expression authoring cancelled");};stop();
 baseline.validate();const auto owner=placement(baseline,baseline.object(object));
 const bool legacy=gaze_only&&owner->model->asset->avatar_version==ImportedAvatarVersion::Vrm0;
 auto json=legacy?detail::read_vrm_source_json(*owner->model->original_bytes,cancelled):original(*owner->model,cancelled);
 if(gaze_only&&!legacy){
  auto &avatar=json.at("extensions").at("VRMC_vrm");
  const auto presets=avatar.value("expressions",J::object()).value("preset",J::object());
  J gaze=J::object();
  for(const char *name:{"lookLeft","lookRight","lookUp","lookDown"})
   if(presets.contains(name))gaze[name]=presets.at(name);
  if(gaze.empty())throw std::invalid_argument("This VRM avatar has no gaze expression presets");
  avatar["expressions"]={{"preset",std::move(gaze)}};
 }
 std::vector<LegacyTextureBind> legacy_textures;
 const auto evaluated=legacy?legacy_gaze(json,weights,legacy_textures,cancelled):evaluate_vrm1_expressions(json,weights,cancelled);
 Scene result=baseline.snapshot();
 std::set<uint32_t> driven_nodes;
 for(const auto &entry:baseline.objects()){
  stop();if(!belongs_to_expression_avatar(baseline, entry, *owner))continue;
  auto &current=result.object(entry.id);const auto &a=*entry.appearance;
  if(!entry.mesh_active||!entry.painted||source_is_dormant(entry))throw std::invalid_argument("Static VRM1 expression needs live source geometry");
  if(entry.locked&&!gaze_only)throw std::invalid_argument("Static VRM1 expression cannot edit a locked linked source part");
  const auto source_key=legacy?uint32_t(owner->model->asset->nodes.at(a.source_node).mesh):uint32_t(a.source_node);
  driven_nodes.insert(source_key);std::set<uint32_t> seen;
  if(entry.deformation&&entry.deformation->morphs){
   auto deformation=std::make_shared<DeformationState>(*entry.deformation);const size_t n=deformation->morphs->targets.size();
   auto &values=deformation->morph_weights;if(values.empty())values.resize(n);
   const auto targets = expression_source_targets(entry);
   for(size_t t=0;t<n;++t){stop();const auto source = targets[t];
    if(!source)continue; // Native-only authored targets retain their current weight.
    if(!seen.insert(*source).second)throw std::invalid_argument("VRM1 expression has conflicting original morph identities");
    const auto at=evaluated.morphs.find({source_key,*source});
    // The expression system owns only its actual bound source targets.
    // The evaluator includes every binding even at zero effective weight;
    // unrelated authored glTF defaults/native edits remain the baseline.
    if(at!=evaluated.morphs.end())values[t]=at->second;
   }
   deformation->validate(entry.painted->mesh());current.deformation=std::move(deformation);
  }
  for(const auto &[target,weight]:evaluated.morphs)
   if(weight!=0&&target.first==source_key&&!seen.contains(target.second))
    throw std::invalid_argument("VRM expression original morph target is absent from a live source primitive");
  if(a.source_material<0)continue;const auto material=uint32_t(a.source_material);
  const bool colors=std::any_of(evaluated.colors.begin(),evaluated.colors.end(),[&](const auto &b){return b.material==material&&b.weight!=0;});
  const bool textures=std::any_of(evaluated.textures.begin(),evaluated.textures.end(),[&](const auto &b){return b.material==material&&b.weight!=0;});
  const bool legacy_uv=std::any_of(legacy_textures.begin(),legacy_textures.end(),[&](const auto &b){return b.material==material;});
  if(!colors&&!textures&&!legacy_uv)continue;
  const auto binding=entry.material_bindings;
  if(!binding||!binding->has_mtoon||binding->material.version()!=(legacy?MToonVersion::V0:MToonVersion::V1))
   throw std::invalid_argument("VRM plain-PBR material expressions need their separate native factor adapter");
  if(binding->canonical_attributes||binding->canonical_uv||binding->native_paint_sampling||binding->color_preparation||binding->normal_preparation||binding->key_derivation)
   throw std::invalid_argument("Static VRM1 prepared material expressions need an authenticated before-state parameter adapter");
  auto edited=std::make_shared<SourceMaterialBindings>(*binding);auto &parameters=edited->material.parameters;
  // Fold the current inspector correction into the initial source term only.
  // Paint remains independent and Material stays exact, including unit intent.
  for(size_t k=0;k<4;++k)parameters.base_color[k]=detail::vrm_native_factor(parameters.base_color[k],binding->native_reference.color[k],entry.material.color[k]);
  auto emission=array(parameters.emission);for(size_t k=0;k<3;++k)emission[k]=detail::vrm_native_factor(emission[k],binding->native_reference.emission[k],entry.material.emissive[k]);
  if(binding->physical_emission&&std::any_of(evaluated.colors.begin(),evaluated.colors.end(),[&](const auto &b){return b.material==material&&b.type=="emissionColor"&&b.weight!=0;}))
   throw std::invalid_argument("Static VRM1 emission expression needs its explicit absolute-background adapter");
  parameters.base_color=color(parameters.base_color,evaluated.colors,material,"color");
  parameters.emission=vector(color(emission,evaluated.colors,material,"emissionColor"));
  parameters.shade_color=vector(color(array(parameters.shade_color),evaluated.colors,material,"shadeColor"));
  parameters.matcap_color=vector(color(array(parameters.matcap_color),evaluated.colors,material,"matcapColor"));
  parameters.rim_color=vector(color(array(parameters.rim_color),evaluated.colors,material,"rimColor"));
  parameters.outline_color=vector(color(array(parameters.outline_color),evaluated.colors,material,"outlineColor"));
  edited->native_reference.color=entry.material.color;edited->native_reference.emission=entry.material.emissive;
  if(legacy_uv)apply_legacy_texture(edited->material.textures[size_t(MToonSlot::Base)],material,legacy_textures);
  if(textures){
   if(binding->roles[size_t(MToonSlot::Normal)].image)detail::require_vrm1_authored_normal_frame(entry,cancelled);
   if(!entry.painted->source_sampling_prepared())throw std::invalid_argument("Static VRM1 UV authoring requires a genuine independent source paint owner");
   for(size_t slot=0;slot<edited->material.textures.size();++slot){if(slot==size_t(MToonSlot::Matcap))continue;auto &texture=edited->material.textures[slot];
    const auto initial=texture;double w=0;std::array<double,2> scale{},offset{};
    for(const auto &b:evaluated.textures)if(b.material==material){w+=b.weight;for(size_t k=0;k<2;++k){scale[k]+=double(b.scale[k])*b.weight;offset[k]+=double(b.offset[k])*b.weight;}}
    for(size_t k=0;k<2;++k){texture.scale[k]=float(initial.scale[k]*(1-w)+scale[k]);texture.offset[k]=float(initial.offset[k]*(1-w)+offset[k]);}
   }
   const auto before=entry.painted->source_sampling_original();const auto maps=before->source_maps();if(!maps)throw std::invalid_argument("VRM1 expression lost original source role bundle");
   const auto &raw=owner->model->asset->materials.at(size_t(a.source_material)+1);
   const std::array<float,5> rotation{raw.color_transform.rotation,raw.metal_rough_transform.rotation,raw.emissive_transform.rotation,raw.normal_transform.rotation,raw.occlusion_transform.rotation};
   const std::array<const PaintSourceTexture*,5> views{&maps->color,&maps->metal_rough,&maps->emission,&maps->normal,&maps->occlusion};
   if(maps->normal.image&&!binding->roles[size_t(MToonSlot::Normal)].image)throw std::invalid_argument("Static VRM1 PBR normal-texture expressions require their actual typed frame owner");
   std::array<std::array<float,6>,5> transforms;for(size_t k=0;k<5;++k)transforms[k]=views[k]->image?uv(views[k]->uv_transform,rotation[k],evaluated.textures,material):views[k]->uv_transform;
   SourcePaintOptions options;options.cancelled=cancelled;current.painted=detail::rebind_source_paint_transforms(*entry.painted,transforms,options);
  }
  edited->validate();current.material_bindings=std::move(edited);
 }
 if(!legacy) for(const auto &[id,weight]:evaluated.morphs)if(weight!=0&&!driven_nodes.contains(id.first))
  throw std::invalid_argument("Static VRM1 expression target node is absent from its authenticated live instance");
 stop();result.validate();stop();return result;
}
Scene bake_vrm1_expression_pose(const Scene &baseline,uint64_t object,
 const Vrm1ExpressionWeights &weights,const std::function<bool()> &cancelled){
 return expression_pose(baseline,object,weights,cancelled,false);
}
Scene preview_vrm_gaze_expressions(const Scene &baseline,uint64_t object,
 const Vrm1ExpressionWeights &weights,const std::function<bool()> &cancelled){
 return expression_pose(baseline,object,weights,cancelled,true);
}
}
