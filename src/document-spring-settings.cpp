// SPDX-License-Identifier: GPL-3.0-or-later
#include "dome/document.hpp"
#include "document-transaction.hpp"
#include "source-rest-graph.hpp"
#include "spatial-history-levels.hpp"
#include "vrm-spring-data.hpp"
#include "vrm1-spring-edit.hpp"
#include "vrm1-spring-settings.hpp"
#include "vrm1-spring-structure-xr.hpp"
#include "vrm1-constraint-xr.hpp"
#include "vrm1-view-xr.hpp"
#include "vrm-meta-xr.hpp"
#include <nlohmann/json.hpp>

namespace dome {
bool Document::vrm_spring_settings_source_matches_locked() const {
  const auto &view = state_.vrm_spring_settings;
  return view && view->generation == state_.generation && view->revision == state_.revision &&
      view->object == scene_.active().id && view->edit_authority == state_.edit_authority &&
      !desktop_ && object_editable_locked(view->object) && input_.menu_open() &&
      input_.menu_page() == vrm_spring_settings_page && input_.menu_device() == view->owner;
}

bool Document::vrm_spring_settings_command_enabled_locked(SpatialCommand command) const {
  if (command == SpatialCommand::SpringSettingsBegin)
    return state_.can_edit_vrm_spring_settings && !state_.vrm_authoring() && !stopping_.load() &&
        !desktop_ && !state_.asset_busy && !state_.recovery_busy && !action_active_locked() &&
        !state_.object_grabbing && !navigation_.grabbing();
  if (!vrm_spring_settings_source_matches_locked() || state_.asset_busy) return false;
  const auto &view = *state_.vrm_spring_settings;
  switch (command) {
  case SpatialCommand::SpringPreviousTarget:
  case SpatialCommand::SpringNextTarget: return view.catalog->size() > 1;
  case SpatialCommand::SpringPreviousField:
  case SpatialCommand::SpringNextField: return view.fields().size() > 1;
  case SpatialCommand::SpringDecrease: return view.value(view.field) > view.fields()[view.field].minimum;
  case SpatialCommand::SpringIncrease: return view.value(view.field) < view.fields()[view.field].maximum;
  case SpatialCommand::SpringFine: return true;
  case SpatialCommand::SpringShape: return view.selection().shape_editable();
  case SpatialCommand::SpringRevertTarget: return view.changes.contains(view.target);
  case SpatialCommand::SpringSettingsCancel: return true;
  case SpatialCommand::SpringSettingsApply: return !view.changes.empty();
  default: return false;
  }
}

void Document::discard_vrm_authoring_locked() {
  state_.vrm_spring_settings.reset();
  state_.vrm_spring_structure.reset();
  state_.vrm_constraints.reset();
  state_.vrm_view_settings.reset();
  state_.vrm_metadata.reset();
  if (vrm_authoring_page(input_.menu_page())) input_.cancel();
  state_.selection_release.fill(true);
  state_.selection_pressed.fill(true);
}

void Document::apply_vrm_authoring_locked(AssetSource source, const char *label, SceneOperation operation) {
  const auto settings = state_.vrm_spring_settings;
  const auto structure = state_.vrm_spring_structure;
  const auto constraints = state_.vrm_constraints;
  const auto view = state_.vrm_view_settings;
  const auto metadata = state_.vrm_metadata;
  auto input = input_;
  const auto pressed = state_.selection_pressed, release = state_.selection_release;
  discard_vrm_authoring_locked();
  try {
    queue_scene_operation_locked(label, std::move(operation), source, {});
    if (auto &resume = state_.workspace_resume; resume && resume->avatar_editor) {
      resume->work = asset_work_.load();
      resume->avatar_apply = true;
    }
  }
  catch (...) {
    input_ = std::move(input);
    state_.vrm_spring_settings = settings;
    state_.vrm_spring_structure = structure;
    state_.vrm_constraints = constraints;
    state_.vrm_view_settings = view;
    state_.vrm_metadata = metadata;
    state_.selection_pressed = pressed;
    state_.selection_release = release;
    throw;
  }
}

void Document::vrm_spring_settings_command_locked(SpatialCommand command, const CanvasTransform *head, uint32_t controller) {
  if (!vrm_spring_settings_command_enabled_locked(command)) return;
  if (command == SpatialCommand::SpringSettingsBegin) {
    const auto &object = scene_.active();
    const auto id = detail::vrm_spring_edit_instance(scene_, object);
    const auto source = detail::source_rest_identity(scene_, object);
    if (!id || !source) return;
    const auto settings = detail::effective_vrm_springs(scene_.group(id), source->model);
    const auto &edit = scene_.group(id).vrm_springs;
    if (!settings || !settings->source) return;
    const auto catalog = std::make_shared<const std::vector<detail::SpringTarget>>(
        detail::vrm_spring_targets(*settings->source, *source->model->asset,
            edit ? edit->endpoints : VrmSpringEndpoints{}));
    const auto owner = controller ? controller : input_.command_device();
    if (catalog->empty() || owner < 1 || owner > state_.hands.size()) return;
    auto view = std::make_shared<const detail::VrmSpringSettingsView>(detail::VrmSpringSettingsView{
        state_.generation, state_.revision, object.id, state_.edit_authority, owner,
        settings->source, catalog, 0, 0, false, {}});
    Transaction transaction(*this);
    state_.vrm_spring_settings = std::move(view);
    input_.retain_page(vrm_spring_settings_page, owner, 8);
    if (head) state_.panel = {head->position + ob::rotate(head->orientation, {0, -.06f, -.89f}),
                              head->orientation, 1};
    state_.error.clear();
    publish_locked(false, false);
    transaction.commit(false);
    return;
  }

  if (command == SpatialCommand::SpringSettingsApply) {
    const auto view = state_.vrm_spring_settings;
    apply_vrm_authoring_locked({view->generation, view->revision, view->object, view->edit_authority},
        "Edit VRM springs", [view](Scene &work, const auto &stop) {
          detail::replace_vrm_springs(work, view->object, view->applied(stop), stop);
        });
    return;
  }

  Transaction transaction(*this);
  if (command == SpatialCommand::SpringSettingsCancel) {
    discard_vrm_authoring_locked();
  } else {
    auto view = std::make_shared<detail::VrmSpringSettingsView>(*state_.vrm_spring_settings);
    const auto cycle = [](size_t selected, size_t count, bool forward) {
      return (selected + (forward ? 1 : count - 1)) % count;
    };
    switch (command) {
    case SpatialCommand::SpringPreviousTarget:
    case SpatialCommand::SpringNextTarget:
      view->target = cycle(view->target, view->catalog->size(), command == SpatialCommand::SpringNextTarget);
      view->field = 0;
      break;
    case SpatialCommand::SpringPreviousField:
    case SpatialCommand::SpringNextField:
      view->field = cycle(view->field, view->fields().size(), command == SpatialCommand::SpringNextField);
      break;
    case SpatialCommand::SpringDecrease:
    case SpatialCommand::SpringIncrease: view->adjust(command == SpatialCommand::SpringIncrease); break;
    case SpatialCommand::SpringFine: view->fine = !view->fine; break;
    case SpatialCommand::SpringShape: view->toggle_shape(); break;
    case SpatialCommand::SpringRevertTarget:
      view->changes.erase(view->target);
      view->field = std::min(view->field, view->fields().size() - 1);
      break;
    default: break;
    }
    state_.vrm_spring_settings = std::move(view);
  }
  publish_locked(false, false);
  transaction.commit(false);
}

bool Document::process_vrm_authoring_spatial_locked(const SpatialFrame &frame) {
  if (!state_.vrm_authoring()) return false;
  const auto owner = state_.vrm_metadata ? state_.vrm_metadata->owner
      : state_.vrm_view_settings ? state_.vrm_view_settings->owner
      : state_.vrm_constraints ? state_.vrm_constraints->owner
      : state_.vrm_spring_settings ? state_.vrm_spring_settings->owner : state_.vrm_spring_structure->owner;
  const bool matches = state_.vrm_metadata ? vrm_meta_source_matches_locked()
      : state_.vrm_view_settings ? vrm_view_source_matches_locked()
      : state_.vrm_constraints ? vrm_constraint_source_matches_locked()
      : state_.vrm_spring_settings ? vrm_spring_settings_source_matches_locked()
                                  : vrm_spring_structure_source_matches_locked();
  const auto &hand = frame.hands.at(owner - 1);
  if (!matches || !frame.focused || !frame.head_valid ||
      !ob::finite(frame.head) || !std::isfinite(frame.time) || frame.time < 0 ||
      !hand.tracked.valid || !ob::finite(hand.tracked.grip)) {
    Transaction transaction(*this);
    discard_vrm_authoring_locked();
    state_.hands = detail::history_only_hands(state_.hands);
    publish_locked(false, false);
    transaction.commit(false);
    return true;
  }
  SpatialSample sample;
  sample.id = owner;
  sample.sequence = frame.sequence;
  sample.time = frame.time;
  sample.focused = sample.tracked = true;
  sample.stick_x = hand.x;
  sample.stick_y = hand.y;
  sample.trigger = hand.tracked.trigger > .02f;
  sample.joystick_press = hand.joystick;
  sample.kind = hand.kind;
  if (input_.menu_page() == vrm_meta_keyboard_page && hand.tracked.aimValid)
    if (const auto hit = panel_ray(state_.panel, hand.tracked.aim)) {
      sample.panel_hit = true;
      sample.panel_u = hit->u;
      sample.panel_v = hit->v;
    }
  input_.update(sample);
  state_.hands = frame.hands;
  if (const auto command = input_.take_command()) {
    if (vrm_meta_command(*command)) vrm_meta_command_locked(*command);
    else if (vrm_view_command(*command)) vrm_view_command_locked(*command);
    else if (vrm_constraint_command(*command)) vrm_constraint_command_locked(*command);
    else if (vrm_spring_structure_command(*command)) vrm_spring_structure_command_locked(*command);
    else vrm_spring_settings_command_locked(*command);
  } else publish_locked(false, false);
  return true;
}
}
