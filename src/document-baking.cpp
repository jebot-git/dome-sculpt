// SPDX-License-Identifier: GPL-3.0-or-later
#include "cut-color.hpp"
#include "dome/document.hpp"
#include "dome/bake-recipe.hpp"
#include "bake-mask.hpp"
#include "bake-source-choice.hpp"
#include "dome/polygon-scene.hpp"
#include "texture-set-bake.hpp"
#include "texture-set-stroke.hpp"
#include "dome/normal-preparation.hpp"
#include "native-bake-conversion.hpp"
namespace dome {
AssetStatus Document::asset_status() const {
  auto work=asset_work_.load();
  if(!work)return {};
  bool cancelling=work->cancelled.load();
  return {work->cancellable && !cancelling,cancelling,work->progress.load()};
}
void Document::cancel_asset_work_locked(){
  if(projection_load_&&!projection_load_->done.load()){
    projection_load_->cancelled=true;state_.message="Cancelling image load...";
  }
  if(auto work=asset_work_.load();work && work->cancellable && state_.asset_busy){
    work->cancelled.store(true);state_.message="Cancelling background work...";
    // Accepted retopology may await its independent input-worker result.
    // Handshake with its predicate mutex instead of introducing timed polling.
    {std::lock_guard lock(retopo_mutex_);retopo_changed_.notify_all();}
  }
}
void Document::cancel_background_work_locked(){
  if(state_.expressions)end_expression_preview_locked(false);
  if(state_.vrm_authoring())discard_vrm_authoring_locked();
  if(state_.vrm_gaze)clear_vrm_gaze_locked();
  cancel_asset_work_locked();
  for(const auto &work:exports_)if(work && work->cancel())
    state_.message="Cancelling background work...";
}
void Document::cancel_asset_work(){
  std::lock_guard lock(model_mutex_);cancel_asset_work_locked();publish_locked();
}
void Document::cancel_background_work(){
  std::lock_guard lock(model_mutex_);cancel_background_work_locked();publish_locked();
}
bool Document::bake_source_eligible_locked(uint64_t id) const {
  const auto at=std::find_if(scene_.objects().begin(),scene_.objects().end(),[id](const auto &o){return o.id==id;});
  return at!=scene_.objects().end()&&id!=scene_.active().id&&
    detail::bake_source_supported(*at,scene_.has_affine_placement(id))&&
    (at->mesh_active?at->painted&&!at->painted->mesh().indices.empty():!at->volume->voxels().empty());
}
std::vector<uint64_t> Document::bake_sources_locked() const {
  std::vector<uint64_t> ids;
  const auto &target=scene_.active();
  if(!detail::bake_target_supported(target))return ids;
  const auto recipe=target.texture_sets?active_texture_set(target).bake_recipe:target.bake_recipe;
  for(const auto &o:scene_.objects())if(o.id!=target.id &&
      detail::bake_source_supported(o,scene_.has_affine_placement(o.id)) &&
      (o.mesh_active ? o.painted && !o.painted->mesh().indices.empty() : !o.volume->voxels().empty()))ids.push_back(o.id);
  if(state_.bake_source==unavailable_bake_object||
      (recipe&&recipe->source.object==unavailable_bake_object))
    ids.push_back(unavailable_bake_object);
  if(recipe&&std::find(ids.begin(),ids.end(),recipe->source.object)==ids.end())
    ids.push_back(recipe->source.object);
  return ids;
}
std::vector<uint64_t> Document::bake_cages_locked() const {
  // Eligibility is deliberately cheap on the input thread. Actual ordered
  // topology, evaluated geometry and outward bounds are checked on the worker.
  std::vector<uint64_t> ids{0};
  for(const auto &o:scene_.objects())
    if(o.id!=scene_.active().id && o.mesh_active && o.painted &&
       !o.painted->mesh().indices.empty())ids.push_back(o.id);
  // Preserve a missing/ineligible explicit choice until the user reselects it.
  // Deletion must never silently change a custom cage into automatic projection.
  if(state_.bake_settings.cage_object &&
      std::find(ids.begin(),ids.end(),state_.bake_settings.cage_object)==ids.end())
    ids.push_back(state_.bake_settings.cage_object);
  const auto &target=scene_.active();
  const auto recipe=target.texture_sets?active_texture_set(target).bake_recipe:target.bake_recipe;
  if(recipe&&recipe->cage&&recipe->cage->object==unavailable_bake_object&&
      std::find(ids.begin(),ids.end(),unavailable_bake_object)==ids.end())
    ids.push_back(unavailable_bake_object);
  return ids;
}
bool Document::bake_target_ready_locked() const {
  const auto &o=scene_.active();
  return detail::bake_target_supported(o) && !state_.shape_sculpt && !state_.polygon && !state_.cut && !state_.retopology && !uv_ &&
    !state_.asset_busy && !state_.recovery_busy && !action_active_locked() &&
    object_editable_locked(o.id) && o.mesh_active && o.painted;
}
bool Document::bake_donors_ready_locked(std::span<const uint64_t> donors)const{
  return !donors.empty()&&donors.size()<=256&&
      std::ranges::all_of(donors,[&](auto id){return bake_source_eligible_locked(id);});
}
void Document::queue_bake_locked(std::span<const uint64_t> donors, ObjectBakeSettings settings, AssetSource expected,
                                 std::shared_ptr<AssetWork> work) {
  if(detail::missing_bake_donor(donors)||settings.cage_object==unavailable_bake_object)
    throw std::logic_error("The saved bake source or cage is unavailable; select its replacement explicitly");
  if(!bake_target_ready_locked() || !bake_donors_ready_locked(donors))
    throw std::logic_error("Choose a prepared, visible, unlocked target and a different nonempty source");
  if(settings.corresponding_topology&&donors.size()!=1)
    throw std::invalid_argument("Matching source triangles requires exactly one Bake source");
  const auto source=donors.front();
  std::vector<uint64_t> group;
  if(donors.size()>1){
    group.assign(donors.begin(),donors.end());
    auto sorted=group;
    std::ranges::sort(sorted);
    if(std::ranges::adjacent_find(sorted)!=sorted.end())
      throw std::invalid_argument("Choose distinct Bake sources");
  }
  const auto &target=scene_.active();
  if(!detail::has_bake_mask_layer(*active_texture_set(target).painted,settings.mask_layer))
    throw std::invalid_argument("The saved Bake mask layer is unavailable; select another layer or Whole field");
  if(settings.mask_layer&&(settings.prepare_colors||settings.prepare_normals))
    throw std::invalid_argument("Choose Whole field for color or normal preparation, or turn off preparation for masked Bake");
  if((target.texture_sets||(target.material_bindings&&target.material_bindings->native_paint_sampling))&&
      (settings.prepare_colors||settings.prepare_normals))
    throw std::invalid_argument("Bake uses the existing material and normal basis for this target");
  auto lease=target.texture_sets?detail::capture_texture_set_stroke(scene_,target.id):nullptr;
  auto report = std::make_shared<std::string>();
  if (!work) work = std::make_shared<AssetWork>();
  work->scene_edit = spatial_workspace::Edit::BakeSurface;
  if (target.texture_sets) work->edited_field = target.texture_sets->active();
  auto bake=[source,group,settings,report,work](Scene &scene,const auto &cancelled){
    const auto progress=[work](float p){work->progress.store(p);};
    auto result=group.empty()?bake_object(scene,source,settings,cancelled,progress):
        bake_objects(scene,group,settings,cancelled,progress);
    *report=std::to_string(result.projected)+" projected, "+std::to_string(result.missed)+" missed ("+std::to_string(result.preserved_misses)+" kept from prior bake)";
    if(result.protected_texels)*report+=", "+std::to_string(result.protected_texels)+" protected by mask";
    if(result.color_prepared){char quality[96];snprintf(quality,sizeof(quality),"; color error bound %.4f",double(*std::max_element(result.color_error_bound.begin(),result.color_error_bound.end())));*report+=quality;}
    if(result.canonical_captured)*report+="; verified normal frame captured";
    if(result.normal_prepared){char quality[128];snprintf(quality,sizeof(quality),". Portable normals with %.3f deg of error at sampled points",result.normal_initial_error*57.29577951308232);*report+=quality;}
  };
  queue_scene_operation_locked("Bake surface",std::move(bake),expected,report,work,{}, {},0,0,{},
      BakeAdmission{source,settings,std::move(group)},0,{},std::move(lease));
}
void Document::bake_from_object(uint64_t source,ObjectBakeSettings settings,AssetSource expected){
  bake_from_objects(std::span(&source,1),settings,expected);
}
void Document::bake_from_objects(std::span<const uint64_t> donors,ObjectBakeSettings settings,AssetSource expected){
  std::lock_guard lock(model_mutex_);queue_bake_locked(donors,settings,expected);
}
void Document::queue_clear_bake_locked(AssetSource expected, std::shared_ptr<AssetWork> work) {
  const auto &target=scene_.active();
  if(!bake_target_ready_locked() || !detail::texture_set_bake_present(active_texture_set(target)))
    throw std::logic_error("Select an editable baked target");
  auto lease=target.texture_sets?detail::capture_texture_set_stroke(scene_,target.id):nullptr;
  if (!work) work = std::make_shared<AssetWork>();
  work->scene_edit = spatial_workspace::Edit::ClearBake;
  if (target.texture_sets) work->edited_field = target.texture_sets->active();
  queue_scene_operation_locked("Clear baked surface",[](Scene &scene,const auto &cancelled){
    if(cancelled())throw std::runtime_error("Clear bake cancelled");
    auto &o=scene.active();
    if(o.texture_sets) {
      TextureSetLimits limits;limits.cancelled=cancelled;
      detail::clear_texture_set_bake(scene,limits);
      return;
    }
    if(o.material_bindings&&o.material_bindings->normal_preparation&&o.material_bindings->normal_preparation->canonical_conversion){
      NormalPreparationOptions options;options.cancelled=cancelled;
      auto result=convert_canonical_normals({o.painted,o.appearance,o.material_bindings,o.deformation,o.material,{}},options);
      o.painted=std::move(result.paint);o.material_bindings=std::move(result.material_bindings);
    }
    scene.active().painted->clear_bake();
  },expected,{}, std::move(work), {}, {}, 0, 0, {}, {}, 0, {}, std::move(lease));
}
void Document::clear_bake(AssetSource expected){
  std::lock_guard lock(model_mutex_);queue_clear_bake_locked(expected);
}
bool Document::canonical_conversion_ready_locked() const {
  const auto &o=scene_.active();
  if(o.texture_sets||scene_.has_affine_placement(o.id))return false;
  if(state_.object_grabbing||!bake_target_ready_locked())return false;
  if(detail::native_bake_conversion_supported(o))return true;
  if(!o.appearance && !o.polygon && o.painted &&
     detail::prepared_color_bake_conversion_supported(*o.painted,o.material_bindings.get()))return true;
  if(o.material_bindings&&o.material_bindings->normal_preparation){
    const auto &p=*o.material_bindings->normal_preparation;
    return p.canonical_conversion&&!p.uv_reprojection&&!p.sampling_domain&&!p.key_derivation;
  }
  return !o.appearance&&!o.material_bindings&&
    o.painted&&!o.painted->normal_projection()&&!o.painted->paint_sampling_domain()&&!o.painted->source_sampling_prepared()&&
    o.painted->baked()&&!o.painted->baked()->maps.normal.rgba.empty()&&
    o.painted->baked()->normal_interpretation==BakedNormalInterpretation::CanonicalMikk;
}
void Document::queue_convert_bake_locked(AssetSource expected){
  if(control_before_||!canonical_conversion_ready_locked())throw std::logic_error("Select an editable native mesh with historical normal detail for explicit conversion");
  const float error=state_.bake_settings.normal_error;
  auto report=std::make_shared<std::string>();auto work=std::make_shared<AssetWork>();
  queue_scene_operation_locked("Convert to portable normals",[error,report,work](Scene &scene,const auto &cancelled){
    auto &o=scene.active();NormalPreparationOptions options;options.max_angular_error=error;options.cancelled=cancelled;
    work->progress.store(.05f);
    if(detail::native_bake_conversion_supported(o)) {
      auto result=detail::convert_native_baked_normals(o,options);
      o.painted=std::move(result.paint);
      char quality[105];
      snprintf(quality,sizeof(quality),"Portable bake (sampled rest error %.3f deg). Pose and morph shading use the authored frame.",
          result.maximum_sample_error*57.29577951308232);
      *report=quality;
    } else {
      auto result=convert_canonical_normals({o.painted,o.appearance,o.material_bindings,o.deformation,o.material,{}},options);
      o.painted=std::move(result.paint);o.material_bindings=std::move(result.material_bindings);
      *report="Portable normal/tangent targets authored; original source retained. Pose and morph shading follow the new model.";
    }
    scene.validate();if(cancelled())throw std::runtime_error("Canonical normal conversion cancelled");
    work->progress.store(.95f);
  },expected,report,work);
}
void Document::convert_baked_normals(AssetSource expected){
  std::lock_guard lock(model_mutex_);queue_convert_bake_locked(expected);
}
} // namespace dome
