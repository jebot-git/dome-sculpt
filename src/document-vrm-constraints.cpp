// SPDX-License-Identifier: GPL-3.0-or-later
#include "dome/document.hpp"
#include "document-transaction.hpp"
#include "source-rest-graph.hpp"
#include "vrm1-constraint-edit.hpp"
#include "vrm1-constraint-xr.hpp"
#include "vrm1-spring-edit.hpp"
#include <algorithm>

namespace dome {
bool Document::vrm_constraint_source_matches_locked() const {
  const auto &view = state_.vrm_constraints;
  return view && view->generation == state_.generation && view->revision == state_.revision &&
      view->object == scene_.active().id && view->edit_authority == state_.edit_authority &&
      !desktop_ && object_editable_locked(view->object) && input_.menu_open() &&
      input_.menu_page() == view->page && input_.menu_device() == view->owner;
}

bool Document::vrm_constraint_command_enabled_locked(SpatialCommand command) const {
  if (command == SpatialCommand::ConstraintBegin)
    return state_.can_edit_vrm_constraints && !state_.vrm_authoring() && !stopping_.load() &&
        !desktop_ && !state_.asset_busy && !state_.recovery_busy && !action_active_locked() &&
        !state_.object_grabbing && !navigation_.grabbing();
  return vrm_constraint_source_matches_locked() && !state_.asset_busy && state_.vrm_constraints->enabled(command);
}

void Document::vrm_constraint_command_locked(SpatialCommand command, const CanvasTransform *head, uint32_t controller) {
  if (!vrm_constraint_command_enabled_locked(command)) return;
  if (command == SpatialCommand::ConstraintBegin) {
    const auto &object = scene_.active();
    const auto instance = detail::vrm1_spring_edit_instance(scene_, object);
    const auto source = detail::source_rest_identity(scene_, object);
    const auto owner = controller ? controller : input_.command_device();
    if (!instance || !source || owner < 1 || owner > state_.hands.size()) return;
    const auto &group = scene_.group(instance);
    const auto asset = source->model->asset;
    const auto effective = detail::effective_vrm1_constraints(group, source->model);
    const auto original = group.vrm1_constraints
        ? std::shared_ptr<const std::vector<ImportedVrmConstraint>>(group.vrm1_constraints, &group.vrm1_constraints->constraints)
        : std::shared_ptr<const std::vector<ImportedVrmConstraint>>(asset, &asset->vrm_constraints);
    auto view = std::make_shared<const detail::VrmConstraintView>(detail::VrmConstraintView{
        .generation = state_.generation, .revision = state_.revision, .object = object.id,
        .edit_authority = state_.edit_authority, .owner = owner, .asset = asset, .original = original,
        .draft = original, .matches_import = std::ranges::equal(effective, asset->vrm_constraints,
            detail::same_vrm1_constraint), .candidates = {}});
    Transaction transaction(*this);
    state_.vrm_constraints = std::move(view);
    input_.retain_page(vrm_constraint_page, owner, 8);
    if (head) state_.panel = {head->position + ob::rotate(head->orientation, {0, -.06f, -.89f}),
                              head->orientation, 1};
    state_.error.clear();
    publish_locked(false, false);
    transaction.commit(false);
    return;
  }
  if (command == SpatialCommand::ConstraintApply) {
    const auto view = state_.vrm_constraints;
    apply_vrm_authoring_locked({view->generation, view->revision, view->object, view->edit_authority},
        "Edit VRM node constraints", [object = view->object, draft = view->draft](Scene &work, const auto &stop) {
          detail::replace_vrm1_constraints(work, object, *draft, stop);
        });
    return;
  }
  Transaction transaction(*this);
  if (command == SpatialCommand::ConstraintCancel) discard_vrm_authoring_locked();
  else {
    auto next = std::make_shared<detail::VrmConstraintView>(*state_.vrm_constraints);
    next->act(command);
    if (next->page != state_.vrm_constraints->page) input_.retain_page(next->page, next->owner, 8);
    state_.vrm_constraints = std::move(next);
  }
  publish_locked(false, false);
  transaction.commit(false);
}
}
