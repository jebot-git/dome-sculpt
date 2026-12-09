// SPDX-License-Identifier: GPL-3.0-or-later
#include "dome/document.hpp"
#include "document-transaction.hpp"
#include "source-rest-graph.hpp"
#include "vrm-spring-data.hpp"
#include "vrm1-spring-edit.hpp"
#include "vrm1-spring-structure-xr.hpp"
#include <nlohmann/json.hpp>

namespace dome {
bool Document::vrm_spring_structure_source_matches_locked() const {
  const auto &view = state_.vrm_spring_structure;
  return view && view->generation == state_.generation && view->revision == state_.revision &&
      view->object == scene_.active().id && view->edit_authority == state_.edit_authority &&
      !desktop_ && object_editable_locked(view->object) && input_.menu_open() &&
      input_.menu_page() == view->page && input_.menu_device() == view->owner;
}

bool Document::vrm_spring_structure_command_enabled_locked(SpatialCommand command) const {
  if (command == SpatialCommand::SpringStructureBegin)
    return state_.can_edit_vrm_spring_structure && !state_.vrm_authoring() &&
        !stopping_.load() && !desktop_ && !state_.asset_busy && !state_.recovery_busy && !action_active_locked() &&
        !state_.object_grabbing && !navigation_.grabbing();
  return vrm_spring_structure_source_matches_locked() && !state_.asset_busy && state_.vrm_spring_structure->enabled(command);
}

void Document::vrm_spring_structure_command_locked(SpatialCommand command, const CanvasTransform *head, uint32_t controller) {
  if (!vrm_spring_structure_command_enabled_locked(command)) return;
  if (command == SpatialCommand::SpringStructureBegin) {
    const auto &object = scene_.active();
    const auto instance = detail::vrm_spring_edit_instance(scene_, object);
    const auto source = detail::source_rest_identity(scene_, object);
    const auto owner = controller ? controller : input_.command_device();
    if (!instance || !source || owner < 1 || owner > state_.hands.size()) return;
    const auto springs = detail::effective_vrm_springs(scene_.group(instance), source->model);
    const auto original = springs && springs->source ? springs->source
        : std::make_shared<const nlohmann::json>(detail::empty_vrm_spring_structure(*source->model->asset));
    const auto &edit = scene_.group(instance).vrm_springs;
    const auto endpoints = edit ? edit->endpoints : VrmSpringEndpoints{};
    const auto view = std::make_shared<const detail::VrmSpringStructureView>(detail::VrmSpringStructureView{
        .generation = state_.generation, .revision = state_.revision, .object = object.id,
        .edit_authority = state_.edit_authority, .owner = owner, .asset = source->model->asset,
        .original = original, .draft = original, .candidates = {}, .notice = {},
        .original_endpoints = endpoints, .endpoints = endpoints});
    Transaction transaction(*this);
    state_.vrm_spring_structure = view;
    input_.retain_page(view->page, owner, 8);
    if (head) state_.panel = {head->position + ob::rotate(head->orientation, {0, -.06f, -.89f}),
                              head->orientation, 1};
    state_.error.clear();
    publish_locked(false, false);
    transaction.commit(false);
    return;
  }
  if (command == SpatialCommand::SpringStructureApply) {
    const auto view = state_.vrm_spring_structure;
    apply_vrm_authoring_locked({view->generation, view->revision, view->object, view->edit_authority},
        "Edit VRM spring structure", [view](Scene &work, const auto &stop) {
          detail::replace_vrm_spring_structure(work, view->object, *view->draft, view->endpoints, stop);
        });
    return;
  }

  Transaction transaction(*this);
  if (command == SpatialCommand::SpringStructureCancel) discard_vrm_authoring_locked();
  else {
    auto next = std::make_shared<detail::VrmSpringStructureView>(*state_.vrm_spring_structure);
    next->act(command);
    if (next->page != state_.vrm_spring_structure->page) input_.retain_page(next->page, next->owner, 8);
    state_.vrm_spring_structure = std::move(next);
  }
  publish_locked(false, false);
  transaction.commit(false);
}
}
