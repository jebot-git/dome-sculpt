// SPDX-License-Identifier: GPL-3.0-or-later
#include "dome/document.hpp"
#include "document-transaction.hpp"
#include "vrm-meta-edit.hpp"
#include "vrm-meta-xr.hpp"
#include <cstdlib>

namespace dome {
bool Document::vrm_meta_source_matches_locked() const {
  const auto &view = state_.vrm_metadata;
  return view && view->generation == state_.generation && view->revision == state_.revision &&
      view->object == scene_.active().id && view->edit_authority == state_.edit_authority &&
      !desktop_ && object_editable_locked(view->object) && input_.menu_open() &&
      input_.menu_page() == view->page && input_.menu_device() == view->owner;
}

bool Document::vrm_meta_command_enabled_locked(SpatialCommand command) const {
  if (command == SpatialCommand::VrmMetaBegin)
    return state_.can_edit_vrm_meta && !state_.vrm_authoring() && !stopping_.load() &&
        !desktop_ && !state_.asset_busy && !state_.recovery_busy && !action_active_locked() &&
        !state_.object_grabbing && !navigation_.grabbing();
  return vrm_meta_source_matches_locked() && !state_.asset_busy && state_.vrm_metadata->enabled(command);
}

void Document::vrm_meta_command_locked(SpatialCommand command, const CanvasTransform *head) {
  if (!vrm_meta_command_enabled_locked(command)) return;
  if (command == SpatialCommand::VrmMetaBegin) {
    const auto &object = scene_.active();
    const auto instance = detail::vrm_meta_edit_instance(scene_, object);
    const auto model = instance ? detail::vrm_meta_source_model(scene_, instance) : nullptr;
    const auto owner = input_.command_device();
    if (!model || owner < 1 || owner > state_.hands.size()) return;
    const auto &group = scene_.group(instance);
    const auto &effective = detail::effective_vrm_meta(group, model);
    const auto metadata = group.vrm_meta
        ? std::shared_ptr<const nlohmann::json>(group.vrm_meta, &effective)
        : model->asset->vrm_meta;
    const auto thumbnail = group.vrm_meta ? group.vrm_meta->thumbnail : nullptr;
    auto view = std::make_shared<const detail::VrmMetaView>(detail::VrmMetaView{
        .generation = state_.generation, .revision = state_.revision, .object = object.id,
        .edit_authority = state_.edit_authority, .owner = owner, .asset = model->asset,
        .initial = metadata, .draft = metadata, .initial_thumbnail = thumbnail, .thumbnail = thumbnail,
        .thumbnail_file = {}, .buffer = {}, .scalar = {}, .error = {}});
    Transaction transaction(*this);
    state_.vrm_metadata = std::move(view);
    input_.retain_page(vrm_meta_page, owner, 8);
    if (head) state_.panel = {head->position + ob::rotate(head->orientation, {0, -.06f, -.89f}),
                              head->orientation, 1};
    state_.error.clear();
    publish_locked(false, false);
    transaction.commit(false);
    return;
  }
  if (command == SpatialCommand::VrmMetaSave) {
    publish_locked(false, false);
    file_locked(false);
    return;
  }
  if (command == SpatialCommand::VrmMetaApply) {
    const auto view = state_.vrm_metadata;
    if (view->legacy() && view->draft->value("licenseName", "") == "Other" &&
        view->draft->value("otherLicenseUrl", "").empty()) {
      auto next = std::make_shared<detail::VrmMetaView>(*view);
      next->error = "Other license requires its URL";
      Transaction transaction(*this);
      state_.vrm_metadata = std::move(next);
      publish_locked(false, false);
      transaction.commit(false);
      return;
    }
    auto file = view->thumbnail_file;
    if (!file.empty() && file.is_relative()) {
      const auto *home = std::getenv("HOME");
      file = (path_.empty() ? std::filesystem::path(home ? home : ".") : path_.parent_path()) / file;
    }
    apply_vrm_authoring_locked({view->generation, view->revision, view->object, view->edit_authority},
        "Edit VRM metadata", [view, file = std::move(file)](Scene &work, const auto &stop) {
          auto thumbnail = file.empty() ? view->thumbnail : detail::load_vrm_thumbnail(file, stop);
          detail::replace_vrm_meta(work, view->object, *view->draft, stop, std::move(thumbnail));
        });
    return;
  }

  Transaction transaction(*this);
  if (command == SpatialCommand::VrmMetaCancel) discard_vrm_authoring_locked();
  else {
    auto next = std::make_shared<detail::VrmMetaView>(*state_.vrm_metadata);
    next->act(command);
    if (next->page != state_.vrm_metadata->page)
      input_.retain_page(next->page, next->owner, next->page == vrm_meta_keyboard_page ? 0 : 2);
    state_.vrm_metadata = std::move(next);
  }
  publish_locked(false, false);
  transaction.commit(false);
}
}
