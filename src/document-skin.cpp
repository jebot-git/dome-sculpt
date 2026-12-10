// SPDX-License-Identifier: GPL-3.0-or-later
#include "dome/document.hpp"
#include "dome/humanoid-creator.hpp"
#include "anatomical-eligibility.hpp"
#include "skin-methods.hpp"
namespace dome {
bool Document::skin_target_ready_locked() const {
  const auto &o=scene_.active();
  return !state_.polygon && !state_.cut && !state_.retopology && !uv_ &&
    !state_.asset_busy && !state_.recovery_busy && !state_.object_grabbing && !action_active_locked() &&
    object_editable_locked(o.id) && o.mesh_active && o.painted;
}
bool Document::skin_cleanup_ready_locked() const {
  const auto &target = scene_.active();
  return skin_target_ready_locked() && !state_.shape_sculpt && !control_before_ &&
      target.deformation && target.deformation->skeleton && target.deformation->skin;
}
void Document::queue_skin_cleanup_locked(WeightLimits limits, AssetSource expected, std::shared_ptr<AssetWork> work) {
  if (!skin_cleanup_ready_locked()) throw std::logic_error("Select a visible, unlocked skinned mesh");
  if (!limits.max_influences || limits.max_influences > 32 || !std::isfinite(limits.prune) ||
      limits.prune < 0 || limits.prune >= 1)
    throw std::invalid_argument("Choose 1 to 32 influences and a prune threshold below 1");
  if (!work) work = std::make_shared<AssetWork>();
  work->scene_edit = spatial_workspace::Edit::CleanSkinWeights;
  const auto object = scene_.active().id;
  auto report = std::make_shared<std::string>();
  auto changed = std::make_shared<bool>(false);
  queue_scene_operation_locked("Clean skin weights", [object, limits, locks = state_.weights.locks, report, changed]
      (Scene &scene, const auto &cancelled) {
        const auto count = dome::clean_skin_weights(scene, object, limits, locks, cancelled);
        *changed = count != 0;
        *report = count ? std::to_string(count) + " vertices updated" : "Weights already meet these limits";
      }, expected, report, std::move(work), changed);
}
void Document::clean_skin_weights(WeightLimits limits, AssetSource expected) {
  std::lock_guard lock(model_mutex_);
  queue_skin_cleanup_locked(limits, expected);
}
std::vector<uint64_t> Document::skin_sources_locked(SkinAuthoringMode mode) const {
  std::vector<uint64_t> ids;
  if(mode==SkinAuthoringMode::Anatomical&&!detail::anatomical_source_target(scene_.active()))return ids;
  for(const auto &o:scene_.objects())
    if((mode!=SkinAuthoringMode::Transfer || o.id!=scene_.active().id) &&
       o.mesh_active && o.painted && !o.painted->mesh().indices.empty() &&
       o.deformation && o.deformation->skeleton && (mode!=SkinAuthoringMode::Transfer || o.deformation->skin) &&
       (mode!=SkinAuthoringMode::Anatomical || (o.deformation->humanoid &&
        o.deformation->humanoid->joints.contains("head") &&
        o.deformation->humanoid->joints.contains("leftEye") &&
        o.deformation->humanoid->joints.contains("rightEye")))) ids.push_back(o.id);
  return ids;
}
bool Document::selected_skin_ready_locked(SkinAuthoringMode mode)const{
 if((mode!=SkinAuthoringMode::Anatomical&&!detail::skin_binds_selection(mode))||!skin_target_ready_locked()||state_.shape_sculpt||state_.selected_objects.empty()||state_.selected_objects.size()>64)return false;
 for(auto id:state_.selected_objects){const auto it=std::find_if(scene_.objects().begin(),scene_.objects().end(),[&](const auto&o){return o.id==id;});if(it==scene_.objects().end()||!object_editable_locked(id)||!it->mesh_active||!it->painted||(mode==SkinAuthoringMode::Anatomical&&!detail::anatomical_source_target(*it)))return false;}
 return true;
}
void Document::queue_bind_skin_locked(SkinAuthoringOptions options, AssetSource expected, bool selected,
                                      std::vector<uint64_t> expected_selection, std::shared_ptr<AssetWork> work) {
  options.validate();
  if(selected&&!expected_selection.empty()&&expected_selection!=state_.selected_objects)
    throw std::logic_error("Selected bind targets changed while choosing options");
  if((options.mode==SkinAuthoringMode::Anatomical||detail::skin_binds_selection(options.mode))&&state_.shape_sculpt)
    throw std::logic_error("Finish shape-key editing before binding rest weights");
  auto ids=skin_sources_locked(options.mode);
  if(!skin_target_ready_locked() || std::find(ids.begin(),ids.end(),options.reference)==ids.end())
    throw std::logic_error("Select an editable mesh and an eligible skeleton/skin reference");
  if(selected&&!selected_skin_ready_locked(options.mode))throw std::logic_error("Select explicit editable skin targets");
  const std::vector<uint64_t>targets=selected?state_.selected_objects:std::vector<uint64_t>{scene_.active().id};
  for(auto id:targets)require_object_editable_locked(id);
  SkinAdmission admission;admission.options=options;admission.options.locks.clear();admission.use_locks=!options.locks.empty();if(admission.use_locks)admission.locks=options.locks;
  auto changed=std::make_shared<bool>(false);auto report=std::make_shared<std::string>();
  if (!work) work = std::make_shared<AssetWork>();
  work->scene_edit = options.mode == SkinAuthoringMode::Transfer ? spatial_workspace::Edit::TransferSkin
                                                               : spatial_workspace::Edit::BindSkin;
  const std::string label=options.mode==SkinAuthoringMode::VolumeGeodesic?(selected?"Volume geodesic selected bind":"Volume geodesic bind"):options.mode==SkinAuthoringMode::SurfaceHeat?(selected?"Automatic surface heat selected bind":"Automatic surface heat bind"):options.mode==SkinAuthoringMode::Anatomical?(selected?"Anatomical selected source bind":"Anatomical source bind"):options.mode==SkinAuthoringMode::Transfer?"Transfer skin weights":"Automatic skin bind";
  queue_scene_operation_locked(label,
    [targets,options,changed,report](Scene &scene,const auto &cancelled) {
      if(options.mode==SkinAuthoringMode::VolumeGeodesic)*changed=author_volume_skin(scene,targets,options,cancelled);
      else if(options.mode==SkinAuthoringMode::SurfaceHeat)*changed=author_surface_heat_skin(scene,targets,options,cancelled);
      else if(options.mode==SkinAuthoringMode::Anatomical)*changed=author_anatomical_skin(scene,targets,options,cancelled);
      else *changed=author_skin(scene,targets.front(),options,cancelled);
      *report=*changed?"Skin updated; rest geometry, paint, source and morphs retained":"No skin changes; original weights retained";
    },expected,report,std::move(work),changed,{},0,0,{},{},0,std::move(admission));
}
void Document::bind_skin(SkinAuthoringOptions options,AssetSource expected) {
  std::lock_guard lock(model_mutex_);queue_bind_skin_locked(std::move(options),expected);
}
SkinAuthoringOptions Document::current_skin_options_locked(bool cleanup) const {
  auto options = state_.skin_options;
  if (cleanup || (state_.skin_use_locks && state_.can_paint_weights)) options.locks = state_.weights.locks;
  else options.locks.clear();
  return options;
}
void Document::queue_current_skin_locked(bool selected, AssetSource expected) {
  queue_bind_skin_locked(current_skin_options_locked(), expected, selected,
      selected ? state_.selected_objects : std::vector<uint64_t>{});
}
void Document::bind_skin_selected(SkinAuthoringOptions options,AssetSource expected,std::vector<uint64_t>expected_selection){
 std::lock_guard lock(model_mutex_);queue_bind_skin_locked(std::move(options),expected,true,std::move(expected_selection));
}
} // namespace dome
