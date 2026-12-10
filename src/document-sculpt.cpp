// SPDX-License-Identifier: GPL-3.0-or-later
#include "dome/document.hpp"
#include "dome/polygon-scene.hpp"
#include "native-read-scope.hpp"
namespace dome {
bool Document::sculpt_volume_editable_locked(const SculptObject &object) const {
  return !scene_.has_affine_placement(object.id) && !(object.polygon && object.polygon->active) &&
      !object.mesh_active && object_editable_locked(object.id);
}
bool Document::sculpt_target_ready_locked() const {
  return !state_.cut && !state_.retopology && !uv_ && !state_.asset_busy && !state_.recovery_busy &&
      !control_before_ && !action_active_locked() && sculpt_volume_editable_locked(scene_.active());
}
bool Document::resolution_target_ready_locked() const {
  return sculpt_target_ready_locked() && remesh_source_supported_locked(VrParameter::SculptResolution, scene_.active());
}
bool Document::remesh_source_supported_locked(VrParameter parameter, const SculptObject &object) const {
  if (parameter == VrParameter::SculptResolution) {
    if (object.mesh_active || (object.polygon && object.polygon->active) || scene_.has_affine_placement(object.id))
      return false;
    const auto scale = scene_.world_transform(object.id).scale;
    return std::isfinite(scale) && scale > 0 && std::isfinite(scale * 1000) && scale * .01f > 0;
  }
  return (parameter == VrParameter::TriangleEdge ||
          (parameter == VrParameter::VoxelSize && !scene_.has_affine_placement(object.id))) &&
      scene_.objects().size() < 256 && (object.mesh_active ? bool(object.painted) : !object.volume->voxels().empty());
}
void Document::apply_procedural_sculpt(ProceduralSculptOptions options,AssetSource expected) {
  std::lock_guard lock(model_mutex_);queue_procedural_locked(std::move(options),expected);
}
void Document::queue_procedural_locked(ProceduralSculptOptions options, AssetSource expected, std::shared_ptr<AssetWork> work) {
  options.validate();
  if(!resolution_target_ready_locked())throw std::logic_error("Select an unlocked visible sculpt source for procedural detail");
  options.cancelled={};options.progress={};
  if (!work) work = std::make_shared<AssetWork>();
  work->scene_edit = spatial_workspace::Edit::ProceduralDetail;
  auto changed=std::make_shared<bool>(false);
  auto report=std::make_shared<std::string>();const auto object=scene_.active().id;
  queue_scene_operation_locked("Procedural sculpt detail",
    [options=std::move(options),object,work,changed,report](Scene &scene,const auto &cancelled) mutable {
      options.cancelled=cancelled;options.progress=[work](float value){work->progress.store(value);};
      ProceduralSculptReport result;*changed=procedural_sculpt_object(scene,object,options,&result);
      *report=std::to_string(result.primitives)+" details, "+std::to_string(result.changed_samples)+" changed samples";
    },expected,report,work,changed);
}
void Document::queue_resolution_locked(SculptResolutionOptions options,AssetSource expected,std::shared_ptr<AssetWork> work) {
  options.validate();
  if(!resolution_target_ready_locked())throw std::logic_error("Select an unlocked visible sculpt source to change resolution");
  if((expected.generation && expected.generation!=state_.generation) ||
     (expected.revision && expected.revision!=state_.revision) ||
     (expected.object && expected.object!=scene_.active().id))
    throw std::logic_error("Sculpt target changed; reopen resolution controls");
  if(options.voxel_size==volume().voxel_size())return;
  options.cancelled={};options.progress={};
  if (!work) work = std::make_shared<AssetWork>();
  auto changed=std::make_shared<bool>(false);
  auto report=std::make_shared<std::string>();const auto object=scene_.active().id;
  queue_scene_operation_locked("Change sculpt resolution",
      [options=std::move(options),work,changed,report,object](Scene &scene,const auto &cancelled) mutable {
        options.cancelled=cancelled;options.progress=[work](float value){work->progress.store(value);};
        SculptResolutionReport result;*changed=resample_sculpt_object(scene,object,options,&result);
        *report=std::to_string(result.layer_samples)+" layer samples, "+std::to_string(result.mask_samples)+" mask samples";
      },expected,report,work,changed);
}
void Document::change_sculpt_resolution(SculptResolutionOptions options,AssetSource expected) {
  std::lock_guard lock(model_mutex_);queue_resolution_locked(std::move(options),expected);
}
void Document::sculpt_settings_locked(Volume::SculptSettings settings, AssetSource expected, bool from_spatial_tools) {
  require_authority_locked(expected);
  if (!sculpt_target_ready_locked()) throw std::logic_error("Sculpt mask and symmetry controls are unavailable");
  if ((expected.generation && expected.generation!=state_.generation) ||
      (expected.revision && expected.revision!=state_.revision) ||
      (expected.object && expected.object!=scene_.active().id))
    throw std::logic_error("Sculpt target changed; reopen the controls");
  if (volume().sculpt_settings(settings)) {
    record_stroke_locked();
    if (from_spatial_tools) retarget_spatial_brush_locked();
    publish_locked();
  }
}
void Document::sculpt_settings(Volume::SculptSettings settings, AssetSource expected) {
  std::lock_guard lock(model_mutex_); sculpt_settings_locked(settings,expected);
}
void Document::queue_sculpt_mask_locked(std::optional<float> fill, AssetSource expected, bool mount_in_tools) {
  if (!sculpt_target_ready_locked()) throw std::logic_error("Sculpt mask operations are unavailable");
  if(fill && (!std::isfinite(*fill) || *fill<0 || *fill>1)) throw std::invalid_argument("Invalid mask fill");
  const auto object=scene_.active().id;
  auto changed=std::make_shared<bool>(false);
  auto work=std::make_shared<AssetWork>();
  using spatial_workspace::Edit;
  work->scene_edit = !fill ? Edit::InvertSculptMask : *fill == 0 ? Edit::ClearSculptMask : Edit::FillSculptMask;
  if (mount_in_tools) state_.workspace->sculpt_mask_work = spatial_workspace::SculptMaskWork{
      spatial_workspace_source_locked(), work};
  queue_scene_operation_locked(spatial_workspace::edit_label(work->scene_edit),
      [object,fill,changed](Scene &scene,const auto &cancelled) {
        auto &volume=*scene.object(object).volume;
        *changed=fill?volume.fill_mask(*fill,cancelled):volume.invert_mask(cancelled);
      },expected,{},work,changed);
}
void Document::sculpt_mask_fill(float value, AssetSource expected) {
  std::lock_guard lock(model_mutex_); queue_sculpt_mask_locked(value,expected);
}
void Document::sculpt_mask_invert(AssetSource expected) {
  std::lock_guard lock(model_mutex_); queue_sculpt_mask_locked({},expected);
}

void Document::queue_sculpt_layer_change_locked(SpatialCommand command, uint64_t id, AssetSource expected,
                                                std::optional<float> strength) {
  using spatial_workspace::Edit;
  using spatial_workspace::Page;
  const auto object = scene_.active().id;
  const auto &layers = volume().layers();
  const auto layer = std::ranges::find(layers, id, &Volume::Layer::id);
  if (!command_enabled_locked(command) || layer == layers.end() || volume().active_layer() != id)
    throw std::logic_error("The selected sculpt layer changed");
  auto work = std::make_shared<AssetWork>();
  const bool deleting = command == SpatialCommand::SculptDelete;
  const bool toggling = command == SpatialCommand::SculptVisible;
  work->scene_edit = deleting ? Edit::DeleteLayer : toggling ? Edit::SculptLayerVisibility : Edit::SculptLayerStrength;
  const bool visible = toggling ? !layer->visible : layer->visible;
  const float opacity = command == SpatialCommand::SculptOpacity
      ? strength.value_or(layer->opacity >= 1 ? .25f : std::min(1.f, layer->opacity + .25f)) : layer->opacity;
  if (state_.workspace && state_.workspace->page == Page::Layers &&
      state_.workspace->object_nodes.object == object) {
    auto &nodes = state_.workspace->object_nodes;
    nodes.edit = {spatial_workspace_source_locked(), work};
    nodes.edit_error.clear();
  }
  const auto label = deleting ? "Delete sculpt layer" : toggling
      ? (visible ? "Show sculpt layer" : "Hide sculpt layer") : "Change sculpt layer strength";
  queue_scene_operation_locked(label, [object, id, deleting, visible, opacity](Scene &scene, const auto &cancelled) {
    detail::NativeReadScope scope(cancelled);
    detail::NativeReadScope::check();
    auto &volume = *scene.object(object).volume;
    const auto &layers = volume.layers();
    const auto layer = std::ranges::find(layers, id, &Volume::Layer::id);
    if (layer == layers.end() || volume.active_layer() != id || (deleting && layer->locked))
      throw std::logic_error("The selected sculpt layer changed");
    if (deleting) volume.erase_layer(id);
    else volume.layer_properties(id, layer->name, visible, layer->locked, opacity);
  }, expected, {}, work);
}
} // namespace dome
