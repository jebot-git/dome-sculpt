// SPDX-License-Identifier: GPL-3.0-or-later
#include "dome/document.hpp"
#include "dome/texture-sets.hpp"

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

void Document::update_spatial_tools_locked() {
  using namespace spatial_workspace;
  using Command = SpatialCommand;
  auto &view = *state_.workspace;
  const auto &object = scene_.active();
  const auto &mask = state_.sculpt_settings;
  const auto &weights = state_.weights;
  const bool editable = spatial_workspace_ready_locked() && object_editable_locked(object.id);
  view.tool_count = 0;
  auto add = [&](const char *label, Command command, bool active = false, bool resume = false) {
    view.tool_controls.at(view.tool_count++) = {label, command, editable && command_enabled_locked(command), active, resume};
  };
  const auto brushes = [&](bool enabled) {
    for (size_t i = 0; i < tools.size(); ++i)
      view.tool_controls.at(view.tool_count++) = {tools[i], Tool(i), enabled, state_.tool == Tool(i), true};
  };
  const auto mirror = [&] {
    add("Mirror X", Command::SculptMirrorX, mask.symmetry_axes & 1);
    add("Mirror Y", Command::SculptMirrorY, mask.symmetry_axes & 2);
    add("Mirror Z", Command::SculptMirrorZ, mask.symmetry_axes & 4);
  };
  if (state_.shape_sculpt) {
    view.tool_context = "Shape sculpt";
    brushes(editable);
    add("Texture paint", Command::ShapeSculpt);
  } else if (weights.enabled) {
    const auto joint = state_.rig_joint;
    const auto &bones = object.deformation->skeleton->bones;
    view.tool_context = "Weight paint";
    if (joint < bones.size()) view.tool_context += " / " + bones[joint].name;
    add("Add", Command::WeightAddBrush, weights.mode == WeightBrushMode::Add, true);
    add("Remove", Command::WeightSubtractBrush, weights.mode == WeightBrushMode::Subtract, true);
    add("Replace", Command::WeightReplaceBrush, weights.mode == WeightBrushMode::Replace, true);
    add("Smooth", Command::WeightSmoothBrush, weights.mode == WeightBrushMode::Smooth, true);
    add("Previous joint", Command::RigPreviousJoint);
    add("Next joint", Command::RigNextJoint);
    add("Lock joint", Command::WeightLock, joint < weights.locks.size() && weights.locks[joint]);
    add("Mirror weights", Command::WeightSymmetry, weights.symmetry);
    add("Linked parts", Command::WeightLinked, weights.linked);
    add("Texture paint", Command::WeightToggle);
  } else if (object.mesh_active) {
    view.tool_context = "Texture paint";
    if (object.painted) {
      const auto set = active_texture_set(object);
      const auto &layers = set.painted->layers();
      const auto layer = std::ranges::find(layers, state_.active_layer, &PaintLayer::id);
      if (layer != layers.end()) view.tool_context += " / " + layer->name;
    }
    view.tool_context += " / Flow " + std::to_string(int(std::lround(100 * state_.paint.flow))) + "%";
    const auto channel = state_.paint.channel;
    add("Color", Command::PaintColor, channel == PaintChannel::Color, true);
    add("Metallic", Command::PaintMetal, channel == PaintChannel::Metallic, true);
    add("Roughness", Command::PaintRough, channel == PaintChannel::Roughness, true);
    add("Emission", Command::PaintGlow, channel == PaintChannel::Emission, true);
    add("Paint mask", Command::PaintMask, channel == PaintChannel::Mask, true);
    add("Eraser", Command::ErasePaint, state_.paint.erase);
    add("Add paint layer", Command::AddLayer);
    add("Next paint layer", Command::NextLayer);
    add("Layer visible", Command::LayerVisible, state_.layer_visible);
    add("Flow -", Command::FlowDown);
    add("Flow +", Command::FlowUp);
    if (state_.can_paint_weights) add("Weight paint", Command::WeightToggle);
  } else if (mask.mask_edit) {
    view.tool_context = "Sculpt mask";
    add("Add protection", Command::SculptMaskAddBrush, mask.mask_tool == Volume::MaskTool::Add, true);
    add("Remove protection", Command::SculptMaskSubtractBrush, mask.mask_tool == Volume::MaskTool::Subtract, true);
    add("Smooth protection", Command::SculptMaskSmoothBrush, mask.mask_tool == Volume::MaskTool::Smooth, true);
    add("Sculpt", Command::SculptMaskToggle);
    add("Mask overlay", Command::SculptMaskVisible, mask.mask_visible);
    add("Invert mask", Command::SculptMaskInvert);
    mirror();
    add("Fill mask", Command::SculptMaskFill);
    add("Clear mask", Command::SculptMaskClear);
  } else {
    view.tool_context = "Sculpt / " + state_.sculpt_layer_name;
    brushes(editable && state_.sculpt_editable);
    add("Edit mask", Command::SculptMaskToggle);
    add("Next sculpt layer", Command::SculptNext);
    mirror();
  }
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
    bool resume_editing = false;
    switch (view->page) {
    case Page::Tools: {
      const auto control = view->tool_controls.at(slot);
      if (!control.enabled) break;
      if (const auto brush = std::get_if<Tool>(&control.action)) {
        input_.select_tool(*brush);
        close_spatial_workspace_locked();
      } else {
        command = std::get<SpatialCommand>(control.action);
        resume_editing = control.resume_editing;
      }
      break;
    }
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
      if (resume_editing || *command == SpatialCommand::SelectionMode || *command == SpatialCommand::ObjectHierarchy)
        close_spatial_workspace_locked();
      command_locked(*command);
    }
  }
  if (before == published_.load()) publish_locked(false, false);
  return true;
}
}
