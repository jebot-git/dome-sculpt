// SPDX-License-Identifier: GPL-3.0-or-later
#include "dome/document.hpp"
#include "document-transaction.hpp"
#include "source-rest-graph.hpp"
#include "vrm1-spring-edit.hpp"
#include "vrm1-view-edit.hpp"
#include "vrm1-view-xr.hpp"

namespace dome {
bool Document::vrm_view_source_matches_locked() const {
  const auto &view = state_.vrm_view_settings;
  return view && view->generation == state_.generation && view->revision == state_.revision &&
      view->object == scene_.active().id && view->edit_authority == state_.edit_authority &&
      !desktop_ && object_editable_locked(view->object) && input_.menu_open() &&
      input_.menu_page() == view->page && input_.menu_device() == view->owner;
}

bool Document::vrm_view_command_enabled_locked(SpatialCommand command) const {
  if (command == SpatialCommand::VrmViewBegin)
    return state_.can_edit_vrm_view && !state_.vrm_authoring() && !stopping_.load() &&
        !desktop_ && !state_.asset_busy && !state_.recovery_busy && !action_active_locked() &&
        !state_.object_grabbing && !navigation_.grabbing();
  return vrm_view_source_matches_locked() && !state_.asset_busy && state_.vrm_view_settings->enabled(command);
}

void Document::vrm_view_command_locked(SpatialCommand command, const CanvasTransform *head, uint32_t controller) {
  if (!vrm_view_command_enabled_locked(command)) return;
  if (command == SpatialCommand::VrmViewBegin) {
    const auto &object = scene_.active();
    const auto instance = detail::vrm_view_edit_instance(scene_, object);
    const auto model = detail::vrm_view_source_model(scene_, instance);
    const auto original = detail::source_rest_identity(scene_, object);
    const auto node = original ? int(original->source_node) : object.appearance ? object.appearance->source_node : -1;
    const auto owner = controller ? controller : input_.command_device();
    if (!model || node < 0 || owner < 1 || owner > state_.hands.size()) return;
    const auto &asset = model->asset;
    const auto &group = scene_.group(instance);
    const auto &effective = detail::effective_vrm_view(group, model);
    const auto accepted = group.vrm_view
        ? std::shared_ptr<const nlohmann::json>(group.vrm_view, &effective)
        : asset->vrm_view;
    auto nodes = std::make_shared<std::vector<uint32_t>>(detail::vrm_view_mesh_nodes(*asset));
    auto cameras = detail::vrm_view_creator_camera_nodes(scene_, instance);
    const auto key = detail::vrm_view_mesh_key(*asset, uint32_t(node));
    const auto selected = std::ranges::find(*nodes, key, [&](uint32_t node) { return detail::vrm_view_mesh_key(*asset, node); });
    const auto mesh = selected == nodes->end() ? size_t(0) : size_t(selected - nodes->begin());
    const auto look = detail::read_vrm_look_at(*accepted, asset->avatar_version == ImportedAvatarVersion::Vrm0);
    auto view = std::make_shared<detail::VrmViewSettingsView>(detail::VrmViewSettingsView{
        .generation = state_.generation, .revision = state_.revision, .object = object.id,
        .edit_authority = state_.edit_authority, .owner = owner, .asset = asset, .initial = accepted,
        .meshes = std::move(nodes),
        .camera_nodes = cameras.empty() ? nullptr : std::make_shared<const std::vector<uint32_t>>(std::move(cameras)),
        .mesh = mesh, .original_look = look, .look = look, .visibility_edits = {}});
    view->update_base_visibility();
    Transaction transaction(*this);
    state_.vrm_view_settings = std::move(view);
    input_.retain_page(vrm_view_settings_page, owner, 8);
    if (head) state_.panel = {head->position + ob::rotate(head->orientation, {0, -.06f, -.89f}),
                              head->orientation, 1};
    state_.error.clear();
    publish_locked(false, false);
    transaction.commit(false);
    return;
  }
  if (command == SpatialCommand::VrmViewSave) {
    publish_locked(false, false);
    file_locked(false);
    return;
  }
  if (command == SpatialCommand::VrmViewApply) {
    const auto view = state_.vrm_view_settings;
    apply_vrm_authoring_locked({view->generation, view->revision, view->object, view->edit_authority},
        "Edit VRM first-person and look-at", [view](Scene &work, const auto &stop) {
          detail::replace_vrm_view(work, view->object, view->applied(stop), stop);
        });
    return;
  }

  Transaction transaction(*this);
  if (command == SpatialCommand::VrmViewCancel) discard_vrm_authoring_locked();
  else {
    auto next = std::make_shared<detail::VrmViewSettingsView>(*state_.vrm_view_settings);
    next->act(command);
    if (next->page != state_.vrm_view_settings->page) input_.retain_page(next->page, next->owner, 8);
    state_.vrm_view_settings = std::move(next);
  }
  publish_locked(false, false);
  transaction.commit(false);
}
}
