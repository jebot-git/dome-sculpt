// SPDX-License-Identifier: GPL-3.0-or-later
#include "dome/document.hpp"
#include "dome/texture-sets.hpp"
#include "document-retopo-input.hpp"
#include "document-transaction.hpp"
#include "texture-set-surface.hpp"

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
  if (state_.avatar_read_only() || state_.vrm_authoring() || state_.expressions ||
      state_.avatar_attachment || state_.rig_fit || (state_.projection && state_.projection->placing)) return false;
  if (!state_.polygon && !state_.retopology) return selection_ready_locked();
  if (state_.asset_busy || state_.recovery_busy || state_.object_grabbing || desktop_ ||
      action_active_locked() || state_.cut || uv_ || control_before_ || import_view_) return false;
  if (state_.polygon)
    return state_.polygon->surface && !polygon_accepting_ && !polygon_closing_ &&
        polygon_source_.revision == state_.revision && polygon_source_matches_locked();
  return state_.retopology->source && !retopo_accepting_ && retopo_source_.generation == state_.generation &&
      retopo_source_.revision == state_.revision && retopo_source_.object == scene_.active().id &&
      retopo_source_.edit_authority == state_.edit_authority && object_editable_locked(retopo_source_.object);
}

spatial_workspace::DraftContext Document::spatial_workspace_draft_locked() const {
  using namespace spatial_workspace;
  if (state_.polygon) return {Draft::Polygon, polygon_session_.load()};
  if (state_.retopology) return {Draft::Retopology, retopo_session_.load()};
  return {};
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
  auto add = [&](const char *label, Command command, bool active = false, bool resume = false, bool relevant = true) {
    view.tool_controls.at(view.tool_count++) = {label, command, editable && relevant && command_enabled_locked(command), active, resume};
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
  if (state_.polygon && state_.polygon->selection) {
    const auto &draft = *state_.polygon;
    const auto mode = draft.selection->mode;
    const auto count = draft.selection->ids.size();
    const bool faces = count && mode == PolygonSelectionMode::Face;
    const bool edges = count && mode == PolygonSelectionMode::Edge;
    const bool vertices = mode == PolygonSelectionMode::Vertex && count >= 2;
    view.tool_context = "Polygon draft / " + std::to_string(count) + " selected";
    if (!draft.error.empty()) view.tool_context = draft.error;
    else if (draft.busy) view.tool_context = "Updating polygon draft…";
    add("Vertices", Command::PolygonVertices, mode == PolygonSelectionMode::Vertex, true);
    add("Edges", Command::PolygonEdges, mode == PolygonSelectionMode::Edge, true);
    add("Faces", Command::PolygonFaces, mode == PolygonSelectionMode::Face, true);
    add("Move selection", Command::PolygonMoveMode, state_.polygon_controls.move_mode, true);
    add("Add to selection", Command::PolygonAdditive, state_.polygon_controls.additive);
    add("Select all / none", Command::PolygonSelectAll);
    add("Extrude faces", Command::PolygonExtrude, false, false, faces);
    add("Inset faces", Command::PolygonInset, false, false, faces);
    add("Bridge faces", Command::PolygonBridge, false, false, faces && count == 2);
    add("Weld vertices", Command::PolygonWeld, false, false, vertices);
    add("Dissolve edges", Command::PolygonDissolve, false, false, edges);
    add("Connect vertices", Command::PolygonConnect, false, false, vertices && count == 2);
  } else if (state_.retopology) {
    const auto &draft = *state_.retopology;
    const bool ready = !draft.busy;
    view.tool_context = "Retopology draft / " + std::to_string(draft.selected.size()) + " selected";
    if (!draft.error.empty()) view.tool_context = draft.error;
    else if (draft.busy) view.tool_context = "Updating retopology draft…";
    add("Place points", Command::RetopoPlace, !draft.moving && !draft.extruding, true, ready);
    add("Move points", Command::RetopoMove, draft.moving, true, ready);
    add("Extrude edge", Command::RetopoExtrude, draft.extruding, true, ready);
    const char *wire = draft.selected.size() == 4 ? "Bridge edges" : draft.selected_edge_id ? "Split edge" : "Make edge";
    add("Make face", Command::RetopoFace, false, false, ready);
    add(wire, Command::RetopoWire, false, false, ready);
    add("Relax points", Command::RetopoRelax, false, false, ready);
    add("Toggle pin", Command::RetopoPin, false, false, ready);
    add("Toggle seam", Command::RetopoSeam, false, false, ready);
    add("Delete points", Command::RetopoDelete, false, false, ready);
    add("Clear selection", Command::RetopoClearSelection, false, false, ready);
  } else if (state_.shape_sculpt) {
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
      if (object.texture_sets) view.tool_context += " / " + set.name;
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

void Document::update_spatial_functions_locked() {
  using Command = SpatialCommand;
  auto &view = *state_.workspace;
  view.function_count = 0;
  const bool ready = (!state_.polygon || !state_.polygon->busy) && (!state_.retopology || !state_.retopology->busy);
  auto add = [&](const char *label, Command command, bool resume = false, bool relevant = true) {
    view.function_controls.at(view.function_count++) = {label, command, relevant && command_enabled_locked(command), false, resume};
  };
  auto parameter = [&](const char *label, VrParameter control) {
    view.function_controls.at(view.function_count++) = {label, control, ready && parameter_enabled_locked(control), false, true};
  };
  add("Undo", Command::Undo, false, ready);
  add("Redo", Command::Redo, false, ready);
  view.draft_status.clear();
  if (state_.polygon) {
    const bool selected = state_.polygon->selection && !state_.polygon->selection->ids.empty();
    const bool faces = selected && state_.polygon->selection->mode == PolygonSelectionMode::Face;
    const bool edges = selected && state_.polygon->selection->mode == PolygonSelectionMode::Edge;
    add("Apply polygons", Command::PolygonApply, true);
    add("Discard draft", Command::PolygonCancel, true);
    add("Subdivide edges", Command::PolygonCutEdges, false, edges);
    add("Delete faces", Command::PolygonDelete, false, faces);
    add("Flip faces", Command::PolygonFlip, false, faces);
    add("Clear selection", Command::PolygonClear, false, selected);
    parameter("Operation distance", VrParameter::PolygonDistance);
    parameter("Subdivision cuts", VrParameter::PolygonCuts);
    add("Save project", Command::Save);
    view.draft_status = state_.polygon->error.empty()
        ? (ready ? "Polygon draft" : "Updating polygon draft…") : state_.polygon->error;
  } else if (state_.retopology) {
    add("Apply patch", Command::RetopoApply, true, ready);
    add("Discard draft", Command::RetopoCancel, true);
    parameter("Snap distance", VrParameter::RetopoDistance);
    view.draft_status = state_.retopology->error.empty()
        ? (ready ? "Retopology draft" : "Updating retopology draft…") : state_.retopology->error;
  } else {
    add("Save project", Command::Save);
    add("Smaller brush", Command::Smaller);
    add("Larger brush", Command::Larger);
    add("Edit polygons", Command::PolygonBegin, true);
    add("Retopology", Command::RetopoBegin, true);
    if (scene_.active().mesh_active) parameter("Edit UVs", VrParameter::UvEdit);
  }
}

void Document::update_spatial_history_locked() {
  using namespace spatial_workspace;
  auto &view = *state_.workspace;
  auto &timeline = view.history;
  if (view.draft.kind != Draft::None) return;
  timeline.branch_count = history_branches_.count;
  if (!timeline.branch_count) timeline.show_branches = false;
  if (timeline.show_branches) {
    for (size_t i = 0; i < timeline.branch_count; ++i) {
      const auto &branch = history_branches_.archived[i];
      timeline.branches[i] = {branch.tip, branch.fork, branch.edit, branch.scene->active().name,
                              branch.tip == saved_content_};
    }
  }
  const auto total = view.undo + view.redo + 1;
  timeline.pages = (total + history_page_size - 1) / history_page_size;
  if (timeline.page == history_follow_current)
    timeline.page = (view.undo ? view.undo - 1 : 0) / history_page_size;
  timeline.page = std::min(timeline.page, timeline.pages - 1);
  const auto start = timeline.page * history_page_size;
  timeline.count = std::min(history_page_size, total - start);
  for (size_t i = 0; i < timeline.count; ++i) {
    const auto index = start + i;
    const auto steps = int(index) - int(view.undo);
    auto &card = timeline.cards[i];
    if (steps < 0) {
      const auto &entry = transaction_ ? transaction_->history_at(false, index) : undo_[index];
      card = {entry.from, steps, entry.edit(), entry.from == saved_content_};
    } else if (steps > 0) {
      const auto &entry = redo_[view.redo - size_t(steps)];
      card = {entry.to, steps, entry.edit(), entry.to == saved_content_};
    } else card = {content_, 0, Edit::None, content_ == saved_content_};
  }
}

void Document::update_spatial_projection_locked() {
  using namespace spatial_workspace;
  using Command = SpatialCommand;
  auto &view = *state_.workspace;
  auto &tray = view.projection;
  const auto &active = scene_.active();
  tray.available = view.draft.kind == Draft::None && active.mesh_active && active.painted &&
                   !state_.weights.enabled && !state_.shape_sculpt && !state_.texture_face_select &&
                   object_editable_locked(active.id);
  if (!tray.available && view.page == Page::Projection) view.page = Page::Tools;
  if (view.page != Page::Projection) {
    tray.press.reset();
    return;
  }
  const auto *projection = state_.projection.get();
  if (projection && projection->request != tray.request) {
    tray.request = projection->request;
    tray.page = 0;
    tray.press.reset();
  }
  tray.control_count = tray.entry_count = 0;
  const bool busy = projection && (projection->loading || projection->browsing);
  tray.browser = projection && projection->panel == ProjectionPanel::Browser;
  auto add = [&](const char *label, Command command, bool active = false) {
    tray.controls.at(tray.control_count++) = {label, command, command_enabled_locked(command), active, false};
  };
  if (tray.browser) {
    const auto count = busy ? 0 : projection->entries.size();
    tray.pages = std::max(size_t(1), (count + projection_page_size - 1) / projection_page_size);
    tray.page = std::min(tray.page, tray.pages - 1);
    tray.entry_count = std::min(projection_page_size, count - tray.page * projection_page_size);
    if (busy) add("Cancel browsing", Command::ProjectionPlace);
    else {
      add("Up folder", Command::ProjectionParent);
      add("Back", Command::ProjectionBack);
    }
    return;
  }
  if (busy) {
    add("Cancel image load", Command::ProjectionPlace);
    return;
  }
  add("Browse images", Command::ProjectionBrowse);
  if (!projection || !projection->image) return;
  const auto &settings = projection->settings;
  add(settings.enabled ? "Image enabled" : "Image disabled", Command::ProjectionToggle, settings.enabled);
  add(settings.image.usage == ProjectionUsage::Stencil ? "Stencil" : "Color projection",
      Command::ProjectionUsage, settings.image.usage == ProjectionUsage::Stencil);
  add("Place projector", Command::ProjectionPlace);
  add("Show image guide", Command::ProjectionParent, settings.preview);
  const bool parameters = projection->panel == ProjectionPanel::Parameters;
  add("Parameters", Command::ProjectionOpen, parameters);
  if (parameters) {
    add("Previous setting", Command::ProjectionPrevious);
    add("Next setting", Command::ProjectionNext);
    add("Decrease", Command::ProjectionDecrease);
    add("Increase", Command::ProjectionIncrease);
  }
}

void Document::update_spatial_texture_sets_locked() {
  using namespace spatial_workspace;
  using Command = SpatialCommand;
  auto &view = *state_.workspace;
  auto &tray = view.texture_sets;
  const auto &active = scene_.active();
  const bool picking = state_.texture_face_select;
  tray.available = view.draft.kind == Draft::None && !state_.texture_sets.empty() &&
      (picking || (!state_.weights.enabled && !state_.shape_sculpt)) && object_editable_locked(active.id);
  if (!tray.available && view.page == Page::TextureSets) view.page = Page::Tools;
  if (tray.available && picking) view.page = Page::TextureSets;
  if (view.page != Page::TextureSets) {
    tray.press.reset();
    return;
  }
  if (tray.object != active.id || tray.active != state_.active_texture_set) {
    const auto selected = std::ranges::find(state_.texture_sets, state_.active_texture_set, &TextureSetInfo::id);
    tray.page = size_t(selected - state_.texture_sets.begin()) / texture_set_page_size;
    tray.press.reset();
    tray.object = active.id;
    tray.active = state_.active_texture_set;
  }
  tray.picking = picking;
  tray.busy = state_.asset_busy;
  tray.can_select = texture_set_command_enabled_locked(Command::TextureNext);
  tray.pages = (state_.texture_sets.size() + texture_set_page_size - 1) / texture_set_page_size;
  tray.page = std::min(tray.page, tray.pages - 1);
  tray.count = std::min(texture_set_page_size, state_.texture_sets.size() - tray.page * texture_set_page_size);
  tray.control_count = 0;
  auto add = [&](const char *label, Command command, bool active = false) {
    tray.controls.at(tray.control_count++) = {label, command, texture_set_command_enabled_locked(command), active, false};
  };
  add(picking ? "Done picking" : "Pick faces", Command::TexturePickFaces, picking);
  add("Clear faces", Command::TextureClearFaces);
  add("New set from faces", Command::TextureCreate);
  add("Assign to active set", Command::TextureAssign);
  add("Use MToon", Command::TextureMToon);
  tray.controls.at(tray.control_count++) = {"Texture resolution", VrParameter::TextureResolution,
      !picking && parameter_enabled_locked(VrParameter::TextureResolution), false, false};
}

void Document::update_spatial_layers_locked() {
  using namespace spatial_workspace;
  using Command = SpatialCommand;
  auto &view = *state_.workspace;
  auto &layers = view.layers;
  if (view.page != Page::Layers) {
    layers.press.reset();
    return;
  }
  const auto object = std::ranges::find(scene_.objects(), layers.object, &SculptObject::id);
  if (object == scene_.objects().end()) {
    layers = {};
    view.page = Page::Nodes;
    return;
  }
  const bool paint = object->mesh_active;
  const auto field = paint ? std::optional(active_texture_set(*object)) : std::nullopt;
  const uint32_t field_id = field ? field->id : 0;
  const auto active = field ? field->painted->active_layer() : object->volume->active_layer();
  const auto refresh = [&](const auto &entries) {
    if (layers.active != active || layers.paint != paint || layers.field != field_id) {
      const auto at = std::ranges::find(entries, active, [](const auto &entry) { return entry.id; });
      layers.page = size_t(at - entries.begin()) / layer_page_size;
      layers.press.reset();
    }
    layers.pages = (entries.size() + layer_page_size - 1) / layer_page_size;
    layers.page = std::min(layers.page, layers.pages - 1);
    const auto first = layers.page * layer_page_size;
    layers.count = std::min(layer_page_size, entries.size() - first);
    for (size_t i = 0; i < layers.count; ++i) {
      const auto &entry = entries[first + i];
      auto &card = layers.nodes[i];
      card = {entry.id, entry.name, entry.opacity, entry.visible};
      if constexpr (requires { entry.locked; }) card.locked = entry.locked;
    }
  };
  if (field) refresh(field->painted->layers());
  else refresh(object->volume->layers());
  layers.active = active;
  layers.paint = paint;
  layers.field = field_id;
  layers.name = object->name;
  layers.material = field && object->texture_sets ? field->name : std::string{};
  layers.busy = state_.asset_busy;
  const bool current = object->id == scene_.active().id;
  const bool ready = spatial_workspace_ready_locked();
  layers.can_activate = ready && !current && object->visible && !object->locked &&
      !(state_.isolate_held && state_.held_object && state_.held_object != object->id);
  layers.editable = ready && current && object_editable_locked(object->id) &&
      (!field || !object->texture_sets || detail::texture_set_layer_editable(*field));
  layers.control_count = 0;
  if (!current) return;
  const auto add = [&](const char *label, Command command, bool active = false) {
    layers.controls.at(layers.control_count++) = {label, command, layers.editable && command_enabled_locked(command), active, false};
  };
  const auto parameter = [&](const char *label, VrParameter control) {
    layers.controls.at(layers.control_count++) = {label, control, layers.editable && parameter_enabled_locked(control), false, false};
  };
  const bool visible = paint ? state_.layer_visible : state_.sculpt_layer_visible;
  add("Add layer", paint ? Command::AddLayer : Command::SculptAdd);
  add(visible ? "Hide layer" : "Show layer", paint ? Command::LayerVisible : Command::SculptVisible, visible);
  parameter("Opacity", paint ? VrParameter::LayerOpacity : VrParameter::SculptOpacity);
  if (paint) parameter("Layer order", VrParameter::LayerOrder);
  else add(state_.sculpt_layer_locked ? "Unlock layer" : "Lock layer", Command::SculptLock, state_.sculpt_layer_locked);
}

CanvasTransform Document::spatial_workspace_panel(const SpatialFrame &frame, size_t owner) {
  const float away = owner == 0 ? -.05f : .05f;
  return {frame.hands[owner].tracked.grip.position + ob::rotate(frame.head.orientation, {away, .16f, -.16f}),
          frame.head.orientation, .67f};
}

void Document::close_spatial_workspace_locked() {
  if (!state_.workspace) return;
  if (state_.workspace->texture_sets.owns_face_pick) state_.texture_face_select = false;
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
        if (state_.workspace) state_.workspace->ready[i] = tracked_controller(hand);
        state_.selection_pressed[i] = state_.selection_release[i] = false;
        texture_face_pressed_[i] = false;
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
  const bool mounted_asset_update = view && state_.asset_busy &&
      ((view->page == Page::TextureSets && view->texture_sets.available && view->texture_sets.object == scene_.active().id) ||
       (view->page == Page::Layers && view->layers.object == scene_.active().id));
  if (view && (view->draft != spatial_workspace_draft_locked() || (!mounted_asset_update && !spatial_workspace_ready_locked()) ||
      !tracked_controller(frame.hands[view->owner]))) {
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
    view->draft = spatial_workspace_draft_locked();
    if (state_.texture_face_select) view->page = Page::TextureSets;
    input_.cancel();
    navigation_.reset();
    object_navigation_.reset();
    state_.selection_hover = {};
    state_.hierarchy_hover = {-1, -1};
  }

  const auto driver = view->owner;
  const auto &hand = frame.hands[driver];
  const bool dismiss = !opening && hand.joystick && !state_.hands[driver].joystick;
  view->panel = spatial_workspace_panel(frame, driver);
  int action = -1;
  size_t pointer_owner = 0;
  std::optional<size_t> face_pointer;
  std::array<std::optional<PanelRayHit>, 2> targets;
  for (size_t i = 0; i < frame.hands.size(); ++i) {
    const auto &pointer = frame.hands[i];
    auto &target = targets[i];
    target = tracked_controller(pointer) && pointer.tracked.aimValid
        ? panel_ray(view->panel, pointer.tracked.aim) : std::nullopt;
    view->hover[i] = target ? hit(*view, target->u, target->v) : -1;
    if (view->graph.drag && view->hover[i] != close_hit) view->hover[i] = -1;
    if (!tracked_controller(pointer)) view->ready[i] = false;
    else if (pointer.tracked.trigger <= .25f) view->ready[i] = true;
    else if (pointer.tracked.trigger > .55f && view->ready[i]) {
      view->ready[i] = false;
      if (!target && view->page == Page::TextureSets && state_.texture_face_select && !pointer.joystick &&
          pointer.tracked.aimValid && !face_pointer) face_pointer = i;
      else if (action < 0) {
        action = view->hover[i];
        pointer_owner = i;
      }
    }
  }
  state_.hands = frame.hands;
  const auto before = published_.load();
  if (dismiss || action == close_hit) close_spatial_workspace_locked();
  else if (view->graph.move) spatial_node_move_locked(frame, targets[view->graph.move->pointer]);
  else if (view->graph.drag) spatial_node_drag_locked(frame);
  else if (view->layers.press) {
    auto &layers = view->layers;
    const auto press = *layers.press;
    const auto &pointer = frame.hands[press.pointer];
    if (!tracked_controller(pointer) || !pointer.tracked.aimValid || !layers.editable ||
        press.object != layers.object || press.field != layers.field || press.paint != layers.paint ||
        press.source != spatial_workspace_source_locked()) layers.press.reset();
    else if (pointer.tracked.trigger <= .25f) {
      layers.press.reset();
      const auto i = size_t(press.hit - layer_first_node);
      if (view->hover[press.pointer] == press.hit && i < layers.count && layers.nodes[i].id == press.layer)
        select_active_layer_locked(press.layer);
    }
  }
  else if (view->texture_sets.press) {
    auto &tray = view->texture_sets;
    const auto press = *tray.press;
    const auto &pointer = frame.hands[press.pointer];
    if (!tracked_controller(pointer) || !pointer.tracked.aimValid || !tray.can_select ||
        press.object != scene_.active().id || press.source != spatial_workspace_source_locked()) tray.press.reset();
    else if (pointer.tracked.trigger <= .25f) {
      tray.press.reset();
      const auto slot = size_t(press.hit - texture_set_first);
      const auto index = tray.page * texture_set_page_size + slot;
      if (view->hover[press.pointer] == press.hit && slot < tray.count && state_.texture_sets[index].id == press.set) {
        TextureSetEdit edit;
        edit.action = TextureSetAction::Select;
        edit.set = press.set;
        queue_texture_set_locked(std::move(edit), {state_.generation, state_.revision, press.object, state_.edit_authority});
      }
    }
  }
  else if (view->projection.press) {
    const auto press = *view->projection.press;
    const auto &pointer = frame.hands[press.pointer];
    if (!tracked_controller(pointer) || !pointer.tracked.aimValid ||
        press.source != spatial_workspace_source_locked() || !state_.projection ||
        state_.projection->request != press.request) view->projection.press.reset();
    else if (pointer.tracked.trigger <= .25f) {
      view->projection.press.reset();
      const auto target = view->hover[press.pointer] - projection_entry_first;
      if (target >= 0 && size_t(target) < view->projection.entry_count &&
          view->projection.page * projection_page_size + size_t(target) == press.index)
        open_projection_entry_locked(press.index);
    }
  }
  else if (view->history.press) {
    const auto pressed = *view->history.press;
    const auto &pointer = frame.hands[pressed.pointer];
    if (!tracked_controller(pointer) || !pointer.tracked.aimValid ||
        pressed.source != spatial_workspace_source_locked()) view->history.press.reset();
    else if (pointer.tracked.trigger <= .25f) {
      auto &timeline = view->history;
      timeline.press.reset();
      if (view->hover[pressed.pointer] == pressed.hit) {
        if (pressed.branch) {
          const auto index = size_t(pressed.hit - history_branch_first);
          if (timeline.show_branches && index < timeline.branch_count &&
              timeline.branches[index].tip == pressed.card.content) {
            timeline.show_branches = false;
            timeline.page = history_follow_current;
            restore_history_branch_locked(pressed.card.content);
          }
        } else {
          const auto index = size_t(pressed.hit - first_slot) - history_first_card;
          if (index < timeline.count && timeline.cards[index].content == pressed.card.content) {
            timeline.page = history_follow_current;
            undo_locked(pressed.card.steps > 0, size_t(std::abs(pressed.card.steps)));
          }
        }
      }
    }
  }
  else if (action == projection_tab_hit) {
    view->page = view->page == Page::Projection ? Page::Tools : Page::Projection;
  } else if (action == texture_sets_tab_hit) {
    view->page = Page::TextureSets;
  } else if (action == layers_tab_hit) {
    if (view->page == Page::Layers) {
      if (!view->layers.busy) view->page = Page::Nodes;
    } else {
      view->layers = {};
      view->layers.object = view->graph.selected->id;
      view->page = Page::Layers;
    }
  } else if (action >= 0 && action < int(tabs.size())) {
    view->page = Page(action);
    if (view->page != Page::Nodes) cancel_spatial_node_link_locked();
  }
  else if (action >= first_slot) {
    const auto slot = size_t(action - first_slot);
    std::optional<SpatialCommand> command;
    std::optional<VrParameter> parameter;
    bool resume_editing = false;
    switch (view->page) {
    case Page::Tools:
    case Page::Functions: {
      const auto control = view->page == Page::Tools ? view->tool_controls.at(slot) : view->function_controls.at(slot);
      if (!control.enabled) break;
      if (const auto brush = std::get_if<Tool>(&control.action)) {
        input_.select_tool(*brush);
        close_spatial_workspace_locked();
      } else if (const auto action = std::get_if<SpatialCommand>(&control.action)) {
        command = *action;
        resume_editing = control.resume_editing;
      } else parameter = std::get<VrParameter>(control.action);
      break;
    }
    case Page::Selection: command = selection[slot]; break;
    case Page::History: {
      auto &timeline = view->history;
      if (action == history_branches_hit) timeline.show_branches = !timeline.show_branches;
      else if (timeline.show_branches) {
        const auto index = size_t(action - history_branch_first);
        if (index < timeline.branch_count) {
          const HistoryCard card{timeline.branches[index].tip};
          timeline.press = HistoryPress{spatial_workspace_source_locked(), card, pointer_owner, action, true};
        }
      } else if (slot < history_first_card) {
        timeline.page = history_follow_current;
        if (slot != 1 && (!state_.retopology || !state_.retopology->busy))
          command = slot == 0 ? SpatialCommand::Undo : SpatialCommand::Redo;
      } else if (slot == history_older) {
        if (timeline.page) --timeline.page;
      } else if (slot == history_newer) {
        if (timeline.page + 1 < timeline.pages) ++timeline.page;
      } else if (slot - history_first_card < timeline.count) {
        const auto card = timeline.cards[slot - history_first_card];
        if (card.steps)
          timeline.press = HistoryPress{spatial_workspace_source_locked(), card, pointer_owner, action};
      }
      break;
    }
    case Page::Nodes:
      spatial_node_action_locked(int(slot), pointer_owner, *targets[pointer_owner]);
      break;
    case Page::Projection: {
      auto &tray = view->projection;
      if (slot < tray.control_count) {
        const auto &control = tray.controls[slot];
        if (control.enabled)
          projection_command_locked(std::get<SpatialCommand>(control.action), uint32_t(pointer_owner + 1),
                                    uint32_t(driver + 1));
      } else if (action == projection_previous) {
        if (tray.page) --tray.page;
      } else if (action == projection_next) {
        if (tray.page + 1 < tray.pages) ++tray.page;
      } else if (action >= projection_entry_first && size_t(action - projection_entry_first) < tray.entry_count) {
        const auto index = tray.page * projection_page_size + size_t(action - projection_entry_first);
        tray.press = ProjectionEntryPress{spatial_workspace_source_locked(), tray.request, pointer_owner, index};
      }
      break;
    }
    case Page::TextureSets: {
      auto &tray = view->texture_sets;
      if (slot < tray.control_count) {
        const auto control = tray.controls[slot];
        if (!control.enabled) break;
        if (const auto candidate = std::get_if<SpatialCommand>(&control.action)) {
          command = *candidate;
          if (*candidate == SpatialCommand::TexturePickFaces) tray.owns_face_pick = !state_.texture_face_select;
        } else parameter = std::get<VrParameter>(control.action);
      } else if (action == texture_set_previous) {
        if (!tray.busy && tray.page) --tray.page;
      } else if (action == texture_set_next) {
        if (!tray.busy && tray.page + 1 < tray.pages) ++tray.page;
      } else if (tray.can_select && action >= texture_set_first && size_t(action - texture_set_first) < tray.count) {
        const auto &entry = state_.texture_sets[tray.page * texture_set_page_size + size_t(action - texture_set_first)];
        if (entry.id != tray.active)
          tray.press = TextureSetPress{spatial_workspace_source_locked(), tray.object, entry.id, pointer_owner, action};
      }
      break;
    }
    case Page::Layers: {
      auto &layers = view->layers;
      if (slot < layers.control_count) {
        const auto control = layers.controls[slot];
        if (!control.enabled) break;
        if (const auto candidate = std::get_if<SpatialCommand>(&control.action)) command = *candidate;
        else parameter = std::get<VrParameter>(control.action);
      } else if (action == layer_previous) {
        if (layers.page) --layers.page;
      } else if (action == layer_next) {
        if (layers.page + 1 < layers.pages) ++layers.page;
      } else if (action == layer_activate && layers.can_activate) {
        const auto object = layers.object;
        if (state_.selection_focus) select_objects_locked(std::span<const uint64_t>(&object, 1), ObjectSelection::Extend);
        else select_object_locked(object);
      } else if (layers.editable && action >= layer_first_node && size_t(action - layer_first_node) < layers.count) {
        const auto &node = layers.nodes[size_t(action - layer_first_node)];
        if (node.id != layers.active)
          layers.press = LayerPress{spatial_workspace_source_locked(), layers.object, node.id, layers.field,
                                    layers.paint, pointer_owner, action};
      }
      break;
    }
    }
    if (parameter && parameter_enabled_locked(*parameter)) {
      state_.panel = view->panel;
      close_spatial_workspace_locked();
      control_event_locked({VrControlEventType::Begin, *parameter});
      input_.resume_control(*parameter, uint32_t(pointer_owner + 1));
    } else if (command && command_enabled_locked(*command)) {
      const auto panel = view->panel;
      RetopoInputScope admission(*this, *command == SpatialCommand::RetopoBegin && !state_.retopology);
      if (resume_editing || *command == SpatialCommand::SelectionMode || *command == SpatialCommand::ObjectHierarchy)
        close_spatial_workspace_locked();
      if (*command == SpatialCommand::PolygonBegin) {
        state_.panel = panel;
        polygon_command_locked(*command, uint32_t(pointer_owner + 1));
      } else command_locked(*command);
      admission.commit();
    }
  } else if (face_pointer && !opening) texture_face_aim_locked(frame.hands[*face_pointer].tracked.aim, frame.time);
  if (before == published_.load()) publish_locked(false, false);
  return true;
}
}
