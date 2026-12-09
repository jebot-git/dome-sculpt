// SPDX-License-Identifier: GPL-3.0-or-later
#include "dome/document.hpp"

namespace dome {
namespace {
bool tracked_controller(const SpatialHand &hand) {
  return hand.kind == DeviceKind::Controller && hand.tracked.valid && ob::finite(hand.tracked.grip);
}

bool neutral(const SpatialHand &hand) {
  return !hand.joystick && !hand.undo && !hand.redo &&
         hand.tracked.trigger <= .02f && hand.tracked.squeeze <= .25f;
}
}

bool Document::spatial_workspace_ready_locked() const {
  return selection_ready_locked() && !state_.avatar_read_only() && !state_.vrm_authoring() &&
         !state_.expressions && !state_.avatar_attachment && !state_.rig_fit &&
         (!state_.projection || !state_.projection->placing) &&
         !state_.texture_face_select;
}

void Document::close_spatial_workspace_locked() {
  if (!state_.workspace) return;
  state_.workspace.reset();
  state_.workspace_release = true;
  state_.selection_pressed.fill(true);
  state_.selection_release.fill(true);
}

bool Document::process_spatial_workspace_locked(const SpatialFrame &frame) {
  using namespace spatial_workspace;
  const bool valid = frame.focused && frame.head_valid && ob::finite(frame.head) &&
      std::isfinite(frame.time) && frame.time >= 0;
  if (!valid) {
    close_spatial_workspace_locked();
    return false;
  }
  if (state_.workspace_release) {
    // Both hands must release, including a hand that temporarily lost tracking.
    // A held input on reacquisition cannot fall through as a scene gesture.
    if (std::all_of(frame.hands.begin(), frame.hands.end(), neutral)) {
      state_.workspace_release = false;
      for (size_t i = 0; i < frame.hands.size(); ++i) {
        const auto &hand = frame.hands[i];
        if (!hand.tracked.valid) continue;
        state_.selection_pressed[i] = state_.selection_release[i] = false;
        SpatialSample released;
        released.id = uint32_t(i + 1);
        released.sequence = frame.sequence;
        released.time = frame.time;
        released.tracked = released.focused = true;
        released.kind = hand.kind;
        input_.update(released);
      }
    }
    state_.hands = frame.hands;
    publish_locked(false, false);
    return true;
  }
  auto &view = state_.workspace;
  if (view && (!spatial_workspace_ready_locked() || !tracked_controller(frame.hands[view->owner]))) {
    close_spatial_workspace_locked();
    state_.hands = frame.hands;
    publish_locked(false, false);
    return true;
  }
  const bool opening = !view;
  if (opening) {
    if (!spatial_workspace_ready_locked()) return false;
    const bool root = input_.menu_open() && input_.menu_page() == 0 && !control_before_;
    std::optional<size_t> owner;
    for (size_t i = 0; i < frame.hands.size(); ++i) {
      const auto &hand = frame.hands[i], &old = state_.hands[i];
      if (!tracked_controller(hand) || !tracked_controller(old)) continue;
      if (!input_.menu_open() && hand.joystick && !old.joystick &&
          hand.tracked.squeeze > .65f && hand.tracked.trigger <= .02f) owner = i;
      if (root && hand.tracked.aimValid && hand.tracked.trigger > .55f && old.tracked.trigger <= .25f) {
        const auto point = panel_ray(state_.panel, hand.tracked.aim);
        const auto menu_owner = input_.menu_device();
        if (point && root_tab.contains(point->u, point->v) && menu_owner >= 1 && menu_owner <= frame.hands.size() &&
            tracked_controller(frame.hands[menu_owner - 1])) owner = menu_owner - 1;
      }
      if (owner) break;
    }
    if (!owner) return false;
    view.emplace().owner = *owner;
    input_.cancel();
    navigation_.reset();
    object_navigation_.reset();
    state_.selection_hover = {};
    state_.hierarchy_hover = {-1, -1};
  }

  const auto driver = view->owner;
  const auto &hand = frame.hands[driver];
  const bool dismiss = !opening && hand.joystick && !state_.hands[driver].joystick;
  const float away = driver == 0 ? -.05f : .05f;
  view->panel = {hand.tracked.grip.position + ob::rotate(frame.head.orientation, {away, .16f, -.16f}),
                 frame.head.orientation, .67f};
  int action = -1;
  size_t pointer_owner = 0;
  std::array<std::optional<PanelRayHit>, 2> targets;
  for (size_t i = 0; i < frame.hands.size(); ++i) {
    const auto &pointer = frame.hands[i];
    auto &target = targets[i];
    target = tracked_controller(pointer) && pointer.tracked.aimValid
        ? panel_ray(view->panel, pointer.tracked.aim) : std::nullopt;
    view->hover[i] = target ? hit(*view, target->u, target->v) : -1;
    if (!tracked_controller(pointer)) view->ready[i] = false;
    else if (pointer.tracked.trigger <= .25f) view->ready[i] = true;
    else if (pointer.tracked.trigger > .55f && view->ready[i]) {
      view->ready[i] = false;
      if (action < 0) {
        action = view->hover[i];
        pointer_owner = i;
      }
    }
  }
  state_.hands = frame.hands;
  const auto before = published_.load();
  if (dismiss || action == close_hit) close_spatial_workspace_locked();
  else if (view->graph.move) spatial_node_move_locked(frame, targets[view->graph.move->pointer]);
  else if (action >= 0 && action < int(tabs.size())) {
    view->page = Page(action);
    if (view->page != Page::Nodes) view->graph.link.reset();
  }
  else if (action >= first_slot) {
    const auto slot = size_t(action - first_slot);
    std::optional<SpatialCommand> command;
    switch (view->page) {
    case Page::Tools:
      input_.select_tool(Tool(slot));
      close_spatial_workspace_locked();
      break;
    case Page::Functions: command = functions[slot]; break;
    case Page::Selection: command = selection[slot]; break;
    case Page::History:
      if (slot != 1) command = slot == 0 ? SpatialCommand::Undo : SpatialCommand::Redo;
      break;
    case Page::Nodes:
      spatial_node_action_locked(int(slot), pointer_owner, *targets[pointer_owner]);
      break;
    }
    if (command && command_enabled_locked(*command)) {
      if (*command == SpatialCommand::SelectionMode || *command == SpatialCommand::ObjectHierarchy)
        close_spatial_workspace_locked();
      command_locked(*command);
    }
  }
  if (before == published_.load()) publish_locked(false, false);
  return true;
}
}
