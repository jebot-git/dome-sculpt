// SPDX-License-Identifier: GPL-3.0-or-later
#include "dome/document.hpp"
#include "dome/texture-sets.hpp"
#include "bake-source-choice.hpp"
#include "document-retopo-input.hpp"
#include "document-transaction.hpp"
#include "skin-methods.hpp"
#include "source-rest-graph.hpp"
#include "spatial-text-grid.hpp"
#include "text-utf8.hpp"
#include "texture-set-surface.hpp"
#include "vrm1-visibility-preview.hpp"
#include <cctype>
#include <cstdio>
#include <utility>

namespace dome {
namespace {
bool tracked_hand(const SpatialHand &hand) {
  return hand.tracked.valid && ob::finite(hand.tracked.grip);
}

bool tracked_controller(const SpatialHand &hand) {
  return hand.kind == DeviceKind::Controller && tracked_hand(hand);
}

bool cut_source_matches(AssetSource source, const EditorState &state, uint64_t active) {
  return source.generation == state.generation && source.revision == state.revision &&
      source.object == active && source.edit_authority == state.edit_authority;
}

bool tray_buttons_released(const SpatialHand &hand) {
  return !hand.joystick && !hand.undo && !hand.redo && hand.tracked.trigger <= .02f;
}

bool neutral(const SpatialHand &hand) {
  return tray_buttons_released(hand) && hand.tracked.squeeze <= .25f;
}

bool tray_chord(const SpatialHand &hand, const SpatialHand &previous) {
  return tracked_controller(hand) && tracked_controller(previous) && hand.joystick && !previous.joystick &&
      hand.tracked.squeeze > .65f && hand.tracked.trigger <= .02f;
}

std::optional<SpatialCommand> history_button(const SpatialFrame &frame, const std::array<SpatialHand, 2> &previous) {
  bool undo = false, redo = false;
  for (size_t i = 0; i < frame.hands.size(); ++i) {
    const auto &hand = frame.hands[i], &old = previous[i];
    if (!tracked_controller(hand) || !tracked_controller(old)) continue;
    undo |= hand.undo && !old.undo;
    redo |= hand.redo && !old.redo;
  }
  if (undo == redo) return {};
  return undo ? SpatialCommand::Undo : SpatialCommand::Redo;
}

bool workspace_history_available(const spatial_workspace::View &view) {
  using namespace spatial_workspace;
  if (view.page == Page::History)
    return !view.history.show_branches && !view.history.open_branch && !view.history.press && !view.document_press;
  const bool authoring = workspace_document_controls(view) || view.page == Page::Tools ||
      view.page == Page::Functions || view.page == Page::Selection ||
      (view.page == Page::Skin && view.skin.cleanup && !view.skin.busy && !view.skin.command_press);
  return authoring && !view.graph.link && !view.graph.card_press && !view.graph.editor_press &&
      !view.graph.values && !view.document_press &&
      !view.object_nodes.press && !view.object_nodes.rename && !view.object_nodes.delete_review &&
      !view.object_nodes.weight_drag && !view.selection_tray.press && !view.brush_slider_press &&
      !view.cut_placing && !view.cut_press;
}

bool has_object_graph(const SculptObject &object, spatial_workspace::Page page) {
  using spatial_workspace::Page;
  return page == Page::Layers || (object.mesh_active && object.painted &&
      (page != Page::Joints || (object.deformation && object.deformation->skeleton)));
}

float expression_weight_at(float u) {
  const auto box = spatial_workspace::expression_weight_tile;
  return std::clamp((u - box.x) / box.width, 0.f, 1.f);
}

spatial_workspace::Page browsing_page(const spatial_workspace::View &view) {
  using spatial_workspace::Page;
  switch (view.page) {
  case Page::NodeActions: case Page::AddSculpt: case Page::Avatar: return Page::Nodes;
  case Page::Expressions: return view.expressions.back == Page::Shapes ? Page::Shapes : Page::Nodes;
  case Page::Files: case Page::Recovery: return view.files.back == Page::Avatar ? Page::Nodes : view.files.back;
  case Page::Creator: return view.creator.back == Page::Avatar ? Page::Nodes : Page::Functions;
  case Page::Remesh: return view.remesh.back;
  case Page::Bake: return view.bake.back;
  case Page::Skin: return view.skin.back;
  case Page::RigFit: return view.fit.back;
  case Page::Procedural: return view.procedural.back;
  case Page::Projection: return Page::Tools;
  case Page::TextureSets: return view.texture_sets.return_to_materials ? Page::Materials : Page::Tools;
  default: return view.page;
  }
}

struct FileExportChoice {
  const char *label;
  AssetExportFormat format;
  SpatialCommand command;
};
constexpr std::array file_exports{
    FileExportChoice{"Standard GLB", AssetExportFormat::Glb, SpatialCommand::Export},
    FileExportChoice{"Editable GLB · 256", AssetExportFormat::EditableGlb256, SpatialCommand::ExportEditable256},
    FileExportChoice{"Editable GLB · 512", AssetExportFormat::EditableGlb512, SpatialCommand::ExportEditable512},
    FileExportChoice{"Editable GLB · 1024", AssetExportFormat::EditableGlb1024, SpatialCommand::ExportEditable1024},
    FileExportChoice{"Standard VRM", AssetExportFormat::Avatar, SpatialCommand::ExportAvatar},
    FileExportChoice{"Editable VRM · 256", AssetExportFormat::EditableAvatar256, SpatialCommand::ExportEditableAvatar256},
    FileExportChoice{"Editable VRM · 512", AssetExportFormat::EditableAvatar512, SpatialCommand::ExportEditableAvatar512},
    FileExportChoice{"Editable VRM · 1024", AssetExportFormat::EditableAvatar1024, SpatialCommand::ExportEditableAvatar1024},
    FileExportChoice{"Creator VRM 1.0", AssetExportFormat::CreatorVrm1, SpatialCommand::ExportCreatorVrm1},
    FileExportChoice{"Editable VRM 1.0", AssetExportFormat::EditableCreatorVrm1, SpatialCommand::ExportEditableCreatorVrm1},
};
constexpr std::array import_options{
    SpatialCommand::ImportFormat, SpatialCommand::ImportUnits, SpatialCommand::ImportAxes,
    SpatialCommand::ImportNormals, SpatialCommand::ImportMaterials, SpatialCommand::ImportTextureAtlas,
    SpatialCommand::ImportResolution, SpatialCommand::ImportDefaults,
};

void adjust_creator_field(spatial_workspace::CreatorTray &tray, float value) {
  const auto &field = humanoid_fields[tray.field];
  const auto steps = std::round((value - field.minimum) / field.step);
  field.value(tray.controls) = std::clamp(field.minimum + steps * field.step, field.minimum, field.maximum);
}
}

bool Document::spatial_workspace_ready_locked(bool allow_import) const {
  if (state_.avatar_read_only() || state_.vrm_authoring() || state_.expressions ||
      state_.avatar_attachment || state_.rig_fit || (state_.projection && state_.projection->placing)) return false;
  if (state_.cut) return !state_.asset_busy && !state_.recovery_busy && !state_.object_grabbing &&
      !desktop_ && !action_active_locked() && !uv_ && !control_before_ && !import_view_ &&
      cut_source_matches(cut_source_, state_, scene_.active().id) &&
      object_editable_locked(cut_source_.object);
  if (!state_.polygon && !state_.retopology) return selection_ready_locked(allow_import);
  if (state_.asset_busy || state_.recovery_busy || state_.object_grabbing || desktop_ ||
      (action_active_locked() && !mounted_polygon_drag_locked() && !mounted_retopology_pointer_locked()) ||
      state_.cut || uv_ || control_before_ || import_view_) return false;
  if (state_.polygon)
    return state_.polygon->surface && !polygon_accepting_ && !polygon_closing_ &&
        polygon_source_.revision == state_.revision && polygon_source_matches_locked();
  return state_.retopology->source && !retopo_accepting_ && retopology_source_matches_locked();
}

bool Document::mounted_polygon_drag_locked() const {
  using namespace spatial_workspace;
  const auto &view = state_.workspace;
  return polygon_stroking_ && polygon_owner_ && view && view->page == Page::Tools &&
      view->draft.kind == Draft::Polygon && view->draft == spatial_workspace_draft_locked() &&
      polygon_source_.revision == state_.revision && polygon_source_matches_locked();
}

std::optional<size_t> Document::mounted_retopology_pointer_locked() const {
  using namespace spatial_workspace;
  const auto &view = state_.workspace;
  if (retopo_stroking_ && view && view->retopology_pointer && view->page == Page::Tools &&
      view->draft.kind == Draft::Retopology && view->draft == spatial_workspace_draft_locked() &&
      retopology_source_matches_locked()) return view->retopology_pointer;
  return {};
}

std::optional<size_t> Document::mounted_contact_paint_pointer_locked() const {
  const auto &view = state_.workspace;
  if (native_stroke_ && native_stroke_->space == NativeStrokeSpace::EvaluatedWorldBrush && view &&
      view->contact_paint_pointer && native_stroke_->spatial_owner == *view->contact_paint_pointer + 1)
    return view->contact_paint_pointer;
  return {};
}

std::optional<size_t> Document::mounted_shape_pointer_locked() const {
  if (state_.workspace && native_stroke_ && native_stroke_->mounted_shape)
    return native_stroke_->spatial_owner - 1;
  return {};
}

void Document::cancel_mounted_topology_gesture_locked() {
  if (mounted_polygon_drag_locked() || mounted_retopology_pointer_locked()) cancel_action_locked();
}

bool Document::owns_spatial_import_locked(const spatial_workspace::View &view) const {
  using spatial_workspace::Page;
  return (view.page == Page::Files || view.page == Page::Recovery) &&
      import_view_ && view.files.request == import_view_->request;
}

bool Document::spatial_import_current_locked(const spatial_workspace::View &view) const {
  return owns_spatial_import_locked(view) && import_source_.generation == state_.generation &&
      import_source_.revision == state_.revision && import_source_.object == scene_.active().id &&
      import_source_.edit_authority == state_.edit_authority;
}

bool Document::spatial_weight_work_locked() const {
  const auto work = asset_work_.load();
  return state_.asset_busy && state_.weights.enabled && work && work->accepted_scene &&
      work->scene_edit == spatial_workspace::Edit::PaintWeights && !desktop_ && !state_.object_grabbing;
}

bool Document::spatial_shape_work_locked() const {
  const auto &stroke = native_stroke_;
  return stroke && stroke->mounted_shape && stroke->accepted.load() && !stroke->cancelled.load() &&
      state_.shape_sculpt && state_.shape_sculpt_object == scene_.active().id &&
      stroke->shape_target == state_.morph_target && stroke->source.generation == state_.generation &&
      stroke->source.revision == state_.revision && stroke->source.object == scene_.active().id &&
      stroke->source.edit_authority == state_.edit_authority;
}

bool Document::spatial_uv_work_locked() const {
  const auto &resume = state_.workspace_resume;
  return uv_accept_pending_ && state_.asset_busy && resume && resume->parameter == VrParameter::UvEdit &&
      spatial_workspace_owns_work_locked(asset_work_.load());
}

bool Document::park_spatial_uv_work_locked() {
  const auto work = asset_work_.load();
  if (!work || !work->mounted_uv || work->cancelled.load() || !spatial_uv_work_locked()) return false;
  auto resume = std::exchange(state_.workspace_resume, std::nullopt);
  close_spatial_workspace_locked();
  input_.cancel();
  state_.workspace_release = true;
  resume->uv_parked = true;
  state_.workspace_resume = std::move(resume);
  return true;
}

bool Document::spatial_contact_paint_work_locked() const {
  return native_stroke_ && native_stroke_->space == NativeStrokeSpace::EvaluatedWorldBrush && native_stroke_->spatial_owner &&
      native_stroke_->accepted.load();
}

bool Document::spatial_contact_paint_location_locked(const spatial_workspace::TrayLocation &location) const {
  using namespace spatial_workspace;
  if (!spatial_contact_paint_work_locked() || location.contact_paint_epoch != native_stroke_->epoch ||
      location.generation != state_.generation || location.active_object != scene_.active().id ||
      location.content != content_) return false;
  const auto &source = native_stroke_->source;
  if (source.generation != state_.generation || source.revision != state_.revision ||
      source.object != location.active_object || source.edit_authority != state_.edit_authority) return false;
  if (location.page == Page::Tools && location.tools && location.tools->authority == state_.edit_authority)
    return location.tools->paint == PaintBrushTarget{source.object, state_.active_texture_set, state_.active_layer};
  if (location.page == Page::Projection && location.projection && location.projection->paint) {
    const auto &paint = *location.projection->paint;
    return paint.projection == native_stroke_->projection && paint.projection == state_.projection &&
        paint.field == state_.active_texture_set && paint.layer == state_.active_layer;
  }
  return false;
}

std::optional<size_t> Document::mounted_shape_selection_locked() const {
  using spatial_workspace::Page;
  if (state_.workspace && state_.workspace->page == Page::Shapes &&
      state_.workspace->object_nodes.object == scene_.active().id) return state_.morph_target;
  const auto &resume = state_.workspace_resume;
  if (resume && resume->view->page == Page::Shapes && spatial_workspace_resume_target_locked() &&
      resume->source == spatial_workspace_source_locked()) return state_.morph_target;
  return {};
}

spatial_workspace::DraftContext Document::spatial_workspace_draft_locked() const {
  using namespace spatial_workspace;
  if (state_.polygon) return {Draft::Polygon, polygon_session_.load()};
  if (state_.retopology) return {Draft::Retopology, state_.retopology->session};
  if (state_.cut) return {Draft::Cut, state_.cut->session};
  return {};
}

bool Document::mounted_paint_field_editable_locked(const SculptObject &object) const {
  if (!object.mesh_active || !object.painted || state_.selection_mode || state_.weights.enabled ||
      state_.shape_sculpt || state_.texture_face_select || !object_editable_locked(object.id)) return false;
  const auto field = active_texture_set(object);
  const auto &layers = field.painted->layers();
  const auto layer = std::ranges::find(layers, field.painted->active_layer(), &PaintLayer::id);
  return layer != layers.end() && layer->visible &&
      (!object.texture_sets || detail::texture_set_layer_editable(field));
}

void Document::retarget_spatial_paint_locked(std::optional<spatial_workspace::PaintBrushTarget> &target) const {
  if (!target) return;
  const auto &active = scene_.active();
  if (target->object != active.id || !mounted_paint_field_editable_locked(active)) {
    target.reset();
    return;
  }
  const auto field = active_texture_set(active);
  if (target->field == field.id) target->layer = field.painted->active_layer();
  else target.reset();
}

void Document::retarget_spatial_brush_locked() {
  using namespace spatial_workspace;
  auto &view = state_.workspace;
  if (!view || view->page != Page::Tools) return;
  const auto &active = scene_.active();
  const bool held = !std::ranges::all_of(state_.hands, neutral);
  const auto previous_paint = view->paint_target;
  retarget_spatial_paint_locked(view->paint_target);
  if (previous_paint != view->paint_target) state_.workspace_release |= held;
  if (!active.mesh_active && view->sculpt_target && view->sculpt_target->object == active.id) {
    const auto layer = volume().sculpt_settings().mask_edit ? std::nullopt : std::optional{volume().active_layer()};
    if (view->sculpt_target->layer != layer) {
      view->sculpt_target->layer = layer;
      state_.workspace_release |= held;
    }
  }
}

void Document::update_spatial_tools_locked() {
  using namespace spatial_workspace;
  using Command = SpatialCommand;
  auto &view = *state_.workspace;
  const auto &object = scene_.active();
  const auto &mask = state_.sculpt_settings;
  const auto &weights = state_.weights;
  const bool editable = spatial_workspace_ready_locked() && object_editable_locked(object.id);
  const auto work = view.tools_work ? view.tools_work->work.lock() : nullptr;
  const bool busy = state_.asset_busy && work && work == asset_work_.load() &&
      view.tools_work->source == spatial_workspace_source_locked();
  const bool weight_work = busy && work->scene_edit == Edit::PaintWeights;
  if (!busy) view.tools_work.reset();
  if ((view.tools_busy || view.weight_paint.finishing) && !busy) {
    view.hover.fill(-1);
    state_.workspace_release = true;
  }
  view.tools_busy = busy && !weight_work;
  view.sculpt_available = view.draft.kind == Draft::None && !state_.selection_mode && !weights.enabled &&
      !object.texture_sets && (mask.mask_edit || state_.sculpt_editable) &&
      (sculpt_target_ready_locked() || (view.sculpt_stroke && volume().in_stroke()));
  if (!view.sculpt_available && !busy) view.sculpt_target.reset();
  view.sculpt_save_available = view.sculpt_target && !busy && !view.sculpt_stroke && command_enabled_locked(Command::Save);
  view.tools_layers = view.draft.kind == Draft::None && !state_.asset_busy && !state_.selection_mode &&
      !weights.enabled && !state_.shape_sculpt && !state_.texture_face_select;
  view.tools_materials = view.tools_layers && object.mesh_active && object.painted;
  const bool texture_tools = view.projection.available && mounted_paint_field_editable_locked(object);
  if (!texture_tools) view.paint_target.reset();
  view.paint_available = texture_tools && !state_.asset_busy;
  view.paint_save_available = view.paint_target && command_enabled_locked(Command::Save);
  auto &shape = view.shape_brush;
  shape.available = view.draft.kind == Draft::None && state_.shape_sculpt &&
      state_.shape_sculpt_object == object.id && !state_.selection_mode &&
      !state_.texture_face_select && object_editable_locked(object.id);
  if (!shape.available || shape.object != object.id) shape.object.reset();
  shape.pointer = mounted_shape_pointer_locked();
  const bool shape_finishing = shape.object && shape.pointer && spatial_shape_work_locked();
  if (shape.finishing && !shape_finishing) {
    view.hover.fill(-1);
    state_.workspace_release = true;
  }
  shape.finishing = shape_finishing;
  shape.can_save = shape.finishing || (shape.object && !shape.pointer && command_enabled_locked(Command::Save));
  auto &weight_paint = view.weight_paint;
  weight_paint.available = view.draft.kind == Draft::None && weights.enabled && state_.can_paint_weights &&
      !state_.selection_mode && !state_.shape_sculpt;
  if (!weight_paint.available || weight_paint.object != object.id) weight_paint.object.reset();
  weight_paint.finishing = weight_paint.object && weight_work && work->edited_joint == state_.rig_joint;
  const auto displayed = mesh_.load();
  weight_paint.can_start = weight_paint.available && editable && displayed->generation == state_.generation &&
      displayed->revision == state_.revision && displayed->pbr_view == state_.pbr_view &&
      displayed->view_epoch == state_.view_epoch;
  weight_paint.can_save = weight_paint.object && !weight_paint.pointer && command_enabled_locked(Command::Save);
  weight_paint.can_cancel = weight_paint.finishing && asset_status().cancellable;
  view.tool_count = 0;
  view.brush_slider_count = 0;
  if (view.draft.kind == Draft::Cut) {
    view.tool_context = "Plane cut controls are in Functions";
    return;
  }
  auto slider = [&](VrParameter parameter) {
    view.brush_sliders.at(view.brush_slider_count++) = {
        brush_control_locked(parameter), editable && parameter_enabled_locked(parameter)};
  };
  if (view.draft.kind == Draft::None) slider(VrParameter::BrushRadius);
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
  if (state_.polygon && !state_.polygon->selection) {
    view.tool_context = "Preparing polygon workspace…";
  } else if (state_.polygon) {
    const auto &draft = *state_.polygon;
    const auto mode = draft.selection->mode;
    const auto count = draft.selection->ids.size();
    const bool faces = count && mode == PolygonSelectionMode::Face;
    const bool edges = count && mode == PolygonSelectionMode::Edge;
    const bool vertices = mode == PolygonSelectionMode::Vertex && count >= 2;
    view.tool_context = (view.topology_return_to_nodes ? object.name : "Polygon draft") +
        " / " + std::to_string(count) + " selected";
    if (!draft.error.empty()) view.tool_context = draft.error;
    else if (draft.busy) view.tool_context = "Updating polygon draft…";
    add("Vertices", Command::PolygonVertices, mode == PolygonSelectionMode::Vertex);
    add("Edges", Command::PolygonEdges, mode == PolygonSelectionMode::Edge);
    add("Faces", Command::PolygonFaces, mode == PolygonSelectionMode::Face);
    add("Move selection", Command::PolygonMoveMode, state_.polygon_controls.move_mode);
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
    const bool ready = draft.source && !draft.busy && !retopo_stroking_;
    view.tool_context = (view.topology_return_to_nodes ? object.name : "Retopology draft") +
        " / " + std::to_string(draft.selected.size()) + " selected";
    if (!draft.error.empty()) view.tool_context = draft.error;
    else if (!draft.source) view.tool_context = "Preparing retopology guide…";
    else if (draft.busy) view.tool_context = "Updating retopology draft…";
    add("Place points", Command::RetopoPlace, !draft.moving && !draft.extruding, false, ready);
    add("Move points", Command::RetopoMove, draft.moving, false, ready);
    add("Extrude edge", Command::RetopoExtrude, draft.extruding, false, ready);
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
    if (object.deformation && object.deformation->morphs && state_.morph_target < object.deformation->morphs->targets.size())
      view.tool_context += " / " + object.deformation->morphs->targets[state_.morph_target].name;
    brushes(editable);
    add("Texture paint", Command::ShapeSculpt);
  } else if (weights.enabled) {
    const auto joint = state_.rig_joint;
    const auto &bones = object.deformation->skeleton->bones;
    view.tool_context = "Weight paint";
    if (joint < bones.size()) view.tool_context += " / " + bones[joint].name;
    slider(VrParameter::WeightStrength);
    slider(VrParameter::WeightValue);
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
      if (view.paint_target) view.tool_context += " / " + object.name;
      if (object.texture_sets) view.tool_context += " / " + set.name;
      const auto &layers = set.painted->layers();
      const auto layer = std::ranges::find(layers, state_.active_layer, &PaintLayer::id);
      if (layer != layers.end()) view.tool_context += " / " + layer->name;
    }
    slider(VrParameter::Flow);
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
    view.tool_context = "Mask / " + object.name;
    slider(VrParameter::SculptMaskStrength);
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
    view.tool_context = object.name + " / " + state_.sculpt_layer_name;
    brushes(editable && state_.sculpt_editable);
    add("Edit mask", Command::SculptMaskToggle);
    add("Next sculpt layer", Command::SculptNext);
    mirror();
  }
}

void Document::update_spatial_functions_locked() {
  using namespace spatial_workspace;
  using Command = SpatialCommand;
  auto &view = *state_.workspace;
  view.cut_available = view.draft.kind == Draft::None && command_enabled_locked(Command::CutBegin);
  view.cut_committing = state_.cut && state_.cut->committing;
  view.functions_work = spatial_contact_paint_work_locked() ||
      (state_.asset_busy && ((state_.retopology && state_.retopology->committing) ||
      (state_.polygon && state_.polygon->committing) ||
      spatial_weight_work_locked() || spatial_uv_work_locked()));
  view.function_count = 0;
  if (view.functions_work) return;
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
    add("Apply polygons", Command::PolygonApply);
    add("Discard draft", Command::PolygonCancel);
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
    add("Apply patch", Command::RetopoApply, false, ready);
    add("Discard draft", Command::RetopoCancel);
    parameter("Snap distance", VrParameter::RetopoDistance);
    view.draft_status = state_.retopology->error.empty()
        ? (ready ? "Retopology draft" : "Updating retopology draft…") : state_.retopology->error;
  } else if (const auto &cut = state_.cut) {
    add(view.cut_placing ? "Cancel placement" : "Place with hand", Command::CutHand);
    add("Flip side", Command::CutFlip);
    add(cut->settings.cap ? "Cap on" : "Cap off", Command::CutCap);
    parameter("Offset", VrParameter::CutOffset);
    parameter("Direction", VrParameter::CutDirection);
    parameter("Cap color", VrParameter::CutCapColor);
    add("Apply cut", Command::CutApply);
    add("Discard draft", Command::CutCancel);
    view.draft_status = view.cut_placing
        ? (*view.cut_placing == 0 ? "Aim off the tray and squeeze the left trigger" : "Aim off the tray and squeeze the right trigger")
        : !cut->error.empty() ? cut->error
        : cut->busy ? "Updating cut preview…"
        : cut->preview && cut->preview->changed ? "Cut preview ready" : "Move the plane across the source";
  } else {
    add("Save project", Command::Save);
    add("Smaller brush", Command::Smaller);
    add("Larger brush", Command::Larger);
    add("Edit polygons", Command::PolygonBegin, true);
    add("Retopology", Command::RetopoBegin);
    if (scene_.active().mesh_active) parameter("Edit UVs", VrParameter::UvEdit);
  }
}

void Document::update_spatial_remesh_locked() {
  using namespace spatial_workspace;
  auto &view = *state_.workspace;
  if (view.page != Page::Functions && view.page != Page::Remesh) return;
  auto &tray = view.remesh;
  const auto work = tray.work.lock();
  tray.busy = state_.asset_busy && work && work == asset_work_.load();
  if (tray.busy) return;
  const bool ready = view.draft.kind == Draft::None && spatial_workspace_ready_locked();
  const bool isolated = state_.isolate_held && state_.held_object;
  for (size_t i = 0; i < remesh_modes.size(); ++i) {
    const auto parameter = remesh_modes[i].parameter;
    tray.enabled[i] = ready && (!isolated || parameter == VrParameter::SculptResolution) &&
        parameter_enabled_locked(parameter);
  }
  const auto first = std::ranges::find(tray.enabled, true);
  tray.available = first != tray.enabled.end();
  if (view.page != Page::Remesh) return;
  const auto source = spatial_workspace_source_locked();
  if (tray.result && !tray.source[0]) tray.source = source;
  if (tray.source != source) {
    tray.source = source;
    tray.result = 0;
    tray.error.clear();
    tray.dimension = {};
    tray.press.reset();
    tray.work.reset();
  }
  tray.object = scene_.active().name;
  tray.can_apply = false;
  if (!tray.available || tray.result) return;
  if (!tray.enabled[tray.mode]) tray.mode = size_t(first - tray.enabled.begin());
  const auto parameter = remesh_modes[tray.mode].parameter;
  if (tray.dimension.parameter != parameter) tray.dimension = remesh_control_locked(parameter);
  tray.can_apply = parameter != VrParameter::SculptResolution ||
      resolution_voxel_locked(scene_.active().id, tray.dimension.value[0], volume().voxel_size()) != volume().voxel_size();
}

void Document::apply_spatial_remesh_locked() {
  auto &tray = state_.workspace->remesh;
  if (!tray.can_apply || tray.source != spatial_workspace_source_locked()) return;
  const auto &mode = spatial_workspace::remesh_modes[tray.mode];
  const auto mm = tray.dimension.value[0];
  const auto work = std::make_shared<AssetWork>();
  work->scene_edit = mode.edit;
  tray.work = work;
  tray.error.clear();
  const AssetSource source{tray.source[0], tray.source[1], scene_.active().id, tray.source[3]};
  try {
    if (mode.parameter == VrParameter::SculptResolution) {
      SculptResolutionOptions options;
      options.voxel_size = resolution_voxel_locked(source.object, mm, volume().voxel_size());
      queue_resolution_locked(options, source, work);
    } else if (mode.parameter == VrParameter::VoxelSize) queue_voxel_sculpt_locked(mm, source, work);
    else queue_triangle_remesh_locked(mm, source, work);
  } catch (const std::exception &error) {
    if (state_.workspace) state_.workspace->remesh.error = error.what();
  }
}

void Document::update_spatial_procedural_locked() {
  using namespace spatial_workspace;
  auto &view = *state_.workspace;
  auto &tray = view.procedural;
  if (view.page != Page::Functions && view.page != Page::Layers && view.page != Page::Procedural) {
    tray.available = false;
    tray.applying.reset();
    return;
  }
  const auto &object = scene_.active();
  const auto source = spatial_workspace_source_locked();
  if (tray.rebase && tray.object == object.id && tray.source[0] == source[0] && tray.source[3] == source[3])
    tray.source = source;
  tray.rebase = false;
  tray.available = view.draft.kind == Draft::None && spatial_workspace_ready_locked() &&
      command_enabled_locked(SpatialCommand::ProceduralApply) && !volume().voxels().empty() &&
      (view.page != Page::Layers || (view.object_nodes.editable && view.object_nodes.object == object.id));
  if (view.page != Page::Procedural) return;
  const auto work = tray.work.lock();
  tray.busy = state_.asset_busy && work && work == asset_work_.load() && tray.object == object.id &&
      tray.source == source;
  if (tray.busy) return;
  if (tray.source != source || tray.object != object.id) {
    view.page = tray.back;
    tray = {};
    if (view.page == Page::Layers) update_spatial_object_nodes_locked();
    return;
  }
  if (tray.available) tray.depth_mm = double(scene_.world_transform(object.id).scale) * tray.options.depth * 1000;
  tray.can_apply = tray.available && tray.options.density > 0;
}

void Document::apply_spatial_procedural_locked(ProceduralSculptOptions options) {
  auto &tray = state_.workspace->procedural;
  if (!tray.can_apply || tray.source != spatial_workspace_source_locked() || tray.object != scene_.active().id)
    return;
  auto work = std::make_shared<AssetWork>();
  tray.work = work;
  queue_procedural_locked(std::move(options), {tray.source[0], tray.source[1], tray.object, tray.source[3]}, work);
}

void Document::finish_spatial_procedural_locked(const std::shared_ptr<AssetWork> &work, bool changed) {
  using namespace spatial_workspace;
  auto &view = state_.workspace;
  if (view && view->page == Page::Procedural && view->procedural.work.lock() == work) {
    auto &tray = view->procedural;
    tray.rebase = true;
    if (changed && tray.back == Page::Layers) {
      tray.busy = false;
      view->page = Page::Layers;
      view->hover.fill(-1);
      state_.workspace_release = true;
    }
  }
  auto &location = state_.workspace_location;
  if (!location || !location->procedural || location->generation != state_.generation ||
      location->active_object != scene_.active().id || location->procedural->source[3] != state_.edit_authority ||
      location->procedural->work.lock() != work) return;
  auto &tray = *location->procedural;
  location->content = content_;
  tray.work.reset();
  tray.result = changed && tray.back == Page::Layers ? Page::Layers : Page::Procedural;
}

void Document::update_spatial_selection_locked() {
  using namespace spatial_workspace;
  auto &view = *state_.workspace;
  auto &tray = view.selection_tray;
  if (view.page != Page::Selection) {
    if (tray.press && (tray.press->page != view.page || !node_scene_selection(view))) tray.press.reset();
    return;
  }
  std::vector<ObjectHierarchyRow> local_rows;
  if (!state_.hierarchy_open)
    local_rows = object_hierarchy(scene_, state_.selected_objects, state_.collapsed_groups);
  const auto &rows = state_.hierarchy_open ? state_.hierarchy : local_rows;
  tray.pages = std::max(size_t(1), (rows.size() + selection_page_size - 1) / selection_page_size);
  const auto source = spatial_workspace_source_locked();
  if (tray.revealed_node && tray.revealed_node->source != source)
    tray.revealed_node.reset();
  if (const auto key = std::exchange(tray.reveal_pending, std::nullopt)) {
    tray.revealed_node.reset();
    const auto row = std::ranges::find_if(rows, [&](const auto &row) {
      return NodeKey{row.id, row.group} == *key;
    });
    if (row != rows.end()) {
      tray.page = size_t(row - rows.begin()) / selection_page_size;
      // History changes the revision during publication. Stamp the reveal with
      // the same authority as the hierarchy rows shown in the new frame.
      tray.revealed_node = SelectionTray::NodeTarget{source, *key};
    }
  }
  tray.page = std::min(tray.page, tray.pages - 1);
  const auto first = tray.page * selection_page_size;
  tray.count = std::min(selection_page_size, rows.size() - first);
  std::copy_n(rows.begin() + first, tray.count, tray.rows.begin());
  const NodeKey active{scene_.active().id, false};
  tray.can_show_active = (tray.revealed_node && tray.revealed_node->key != active) ||
      (tray.node_target && tray.node_target->source == source && tray.node_target->key != active) ||
      std::ranges::none_of(std::span(tray.rows).first(tray.count), [&](const auto &row) {
        return NodeKey{row.id, row.group} == active;
      });
  tray.can_select_visible = std::ranges::any_of(scene_.objects(), &SculptObject::visible);
  tray.can_clear = !state_.selected_objects.empty();
  tray.isolated = state_.isolate_held ? state_.held_object : 0;
  tray.can_toggle_isolation = tray.isolated || object_editable_locked(scene_.active().id);
}

spatial_workspace::HistoryTarget Document::history_target(const SculptObject &object, std::optional<size_t> shape,
                                                          std::optional<uint32_t> edited_joint,
                                                          std::optional<TextureSetId> edited_field) {
  spatial_workspace::HistoryTarget target{.object = object.name};
  const auto &deformation = object.deformation;
  if (shape) {
    target.shape_key.emplace();
    if (deformation && deformation->morphs && *shape < deformation->morphs->targets.size())
      target.shape_key = deformation->morphs->targets[*shape].name;
  }
  if (edited_joint && deformation && deformation->skeleton && *edited_joint < deformation->skeleton->bones.size())
    target.joint = deformation->skeleton->bones[*edited_joint].name;
  if (object.mesh_active && object.painted) {
    const bool field_exists = edited_field && (!*edited_field || (object.texture_sets &&
        std::ranges::find(object.texture_sets->additional(), *edited_field, &TextureSetRecord::id) !=
            object.texture_sets->additional().end()));
    const auto set = field_exists ? texture_set_view(object, *edited_field) : active_texture_set(object);
    if (object.texture_sets || field_exists) target.field = set.name;
    const auto &layers = set.painted->layers();
    const auto layer = std::ranges::find(layers, set.painted->active_layer(), &PaintLayer::id);
    if (layer != layers.end()) target.layer = layer->name;
  } else {
    const auto &layers = object.volume->layers();
    const auto layer = std::ranges::find(layers, object.volume->active_layer(), &Volume::Layer::id);
    if (layer != layers.end()) target.layer = layer->name;
  }
  return target;
}

void Document::update_spatial_history_locked() {
  using namespace spatial_workspace;
  auto &view = *state_.workspace;
  auto &timeline = view.history;
  if (timeline.draft != view.draft) {
    timeline = {};
    timeline.draft = view.draft;
  }
  if (view.draft.kind != Draft::None) {
    const auto &polygon = state_.polygon;
    const auto &retopology = state_.retopology;
    const auto &cut = state_.cut;
    timeline.draft_history = polygon ? polygon->history : retopology ? retopology->history : cut ? cut->history : nullptr;
    timeline.draft_ready = timeline.draft_history && !state_.asset_busy && !action_active_locked() &&
        (polygon ? !polygon->busy : retopology ? !retopology->busy : cut && !cut->busy && !cut->committing);
    const auto &draft = timeline.draft_history;
    if (!draft) return;
    const auto total = draft->states.size();
    timeline.pages = (total + history_page_size - 1) / history_page_size;
    if (timeline.draft_follow_current) timeline.page = draft->current / history_page_size;
    timeline.page = std::min(timeline.page, timeline.pages - 1);
    const auto start = timeline.page * history_page_size;
    timeline.count = std::min(history_page_size, total - start);
    for (size_t i = 0; i < timeline.count; ++i) {
      const auto index = start + i;
      timeline.cards[i] = {.content = index, .steps = int(index) - int(draft->current),
                           .target = {}, .draft_edit = draft->states[index]};
    }
    return;
  }
  if (const auto &target = timeline.return_graph; target && object_nodes_page(target->page)) {
    const auto object = std::ranges::find(scene_.objects(), view.object_nodes.object, &SculptObject::id);
    if (target->active_object != scene_.active().id || object == scene_.objects().end() ||
        !has_object_graph(*object, target->page)) timeline.return_graph.reset();
  }
  timeline.branch_count = history_branches_.count;
  if (!timeline.branch_count) timeline.show_branches = false;
  const HistoryBranch *opened = nullptr;
  if (timeline.show_branches) {
    for (size_t i = 0; i < timeline.branch_count; ++i) {
      const auto &branch = history_branches_.archived[i];
      const auto &tip = branch.tip;
      timeline.branches[i] = {tip.content, branch.fork.content, tip.edit, tip.target,
                              tip.content == saved_content_, 1 + (branch.earlier ? branch.earlier->size() : 0),
                              tip.selected_count()};
      if (timeline.open_branch == tip.content) opened = &branch;
    }
  }
  if (opened) {
    const auto &fork = opened->fork;
    timeline.fork = HistoryCard{fork.content, 0, fork.edit, fork.content == saved_content_, fork.selected_count(), fork.target};
    const auto total = 1 + (opened->earlier ? opened->earlier->size() : 0);
    timeline.pages = (total + history_page_size - 1) / history_page_size;
    timeline.branch_page = std::min(timeline.branch_page, timeline.pages - 1);
    const auto start = timeline.branch_page * history_page_size;
    timeline.count = std::min(history_page_size, total - start);
    for (size_t i = 0; i < timeline.count; ++i) {
      const auto offset = total - 1 - (start + i);
      const auto &state = offset ? (*opened->earlier)[offset - 1] : opened->tip;
      timeline.cards[i] = {state.content, 0, state.edit, state.content == saved_content_, state.selected_count(), state.target};
    }
    return;
  }
  timeline.open_branch = 0;
  timeline.fork.reset();
  const auto total = view.undo + view.redo + 1;
  timeline.pages = (total + history_page_size - 1) / history_page_size;
  if (timeline.page == history_follow_current)
    timeline.page = view.undo / history_page_size;
  timeline.page = std::min(timeline.page, timeline.pages - 1);
  const auto start = timeline.page * history_page_size;
  timeline.count = std::min(history_page_size, total - start);
  const auto entry_at = [&](bool redo, size_t index) -> const History & {
    if (transaction_) return transaction_->history_at(redo, index);
    return (redo ? redo_ : undo_)[index];
  };
  for (size_t i = 0; i < timeline.count; ++i) {
    const auto index = start + i;
    const auto steps = int(index) - int(view.undo);
    auto &card = timeline.cards[i];
    if (steps < 0) {
      const auto &entry = entry_at(false, index);
      card = {entry.from, steps, entry.edit(), entry.from == saved_content_, 1, entry.before_target};
    } else if (steps > 0) {
      const auto &entry = entry_at(true, view.redo - size_t(steps));
      card = {entry.to, steps, entry.edit(), entry.to == saved_content_, 1, entry.after_target};
    } else {
      const auto &object = scene_.active();
      const History *last = view.undo ? &entry_at(false, view.undo - 1) : nullptr;
      if (last && last->active_after != object.id) last = nullptr;
      auto target = history_target(object, state_.shape_sculpt || (last && last->after_target.shape_key)
          ? std::optional{state_.morph_target} : std::nullopt, {}, last ? last->edited_field : std::nullopt);
      if (last) target.joint = last->after_target.joint;
      card = {content_, 0, Edit::None, content_ == saved_content_, state_.selected_objects.size(), std::move(target)};
    }
  }
  const auto end = start + timeline.count;
  const auto preview_selection = [&](bool redo, size_t steps) {
    const auto active = scene_.active().id;
    const bool focus = state_.selection_focus;
    HistorySelectionCursor cursor{state_.selected_objects, active, state_.held_object};
    const Scene *endpoint = &scene_;
    for (size_t step = 1; step <= steps; ++step) {
      const auto &entry = entry_at(redo, (redo ? view.redo : view.undo) - step);
      // Only structural edits change which IDs exist. Paint and sculpt restore
      // their recorded object without rewinding geometry to build the preview.
      if (!entry.stroke_active) endpoint = redo ? &*entry.after : &*entry.before;
      cursor.step(entry, redo, entry.stroke_active ? entry.stroke_active : endpoint->active().id, focus);
      const auto index = redo ? view.undo + step : view.undo - step;
      if (index >= start && index < end) {
        timeline.cards[index - start].selected_count = cursor.selects_active(active, focus) ? 1 :
            size_t(std::ranges::count_if(cursor.objects, [&](uint64_t id) {
              return std::ranges::find(endpoint->objects(), id, &SculptObject::id) != endpoint->objects().end();
            }));
      }
    }
  };
  if (start < view.undo) preview_selection(false, view.undo - start);
  if (end > view.undo + 1) preview_selection(true, end - view.undo - 1);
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
  const auto stroke = mounted_contact_paint_pointer_locked();
  if (!stroke) view.contact_paint_pointer.reset();
  const bool finishing = stroke && native_stroke_->accepted.load();
  if (view.contact_paint_finishing && !finishing) {
    view.hover.fill(-1);
    state_.workspace_release = true;
  }
  view.contact_paint_finishing = finishing;
  if (!tray.available && view.page == Page::Projection && !stroke) view.page = Page::Tools;
  if (view.page != Page::Projection) {
    tray.press.reset();
    tray.paint.reset();
    return;
  }
  const auto *projection = state_.projection.get();
  const bool loaded = projection && projection->image && projection->settings.enabled &&
      !projection->loading && !projection->browsing && !projection->placing && projection->panel == ProjectionPanel::Tools;
  tray.can_paint = tray.available && loaded && !state_.selection_mode && spatial_workspace_ready_locked();
  if (tray.paint) {
    const auto &paint = *tray.paint;
    if (!tray.available || !loaded || state_.selection_mode || paint.projection != state_.projection ||
        paint.generation != state_.generation || paint.object != active.id || paint.authority != state_.edit_authority ||
        paint.field != state_.active_texture_set || paint.layer != state_.active_layer) tray.paint.reset();
    else {
      const auto target = active_texture_set(active);
      const auto &layers = target.painted->layers();
      const auto layer = std::ranges::find(layers, paint.layer, &PaintLayer::id);
      tray.paint_label = active.name + " / " + target.name;
      if (layer != layers.end()) tray.paint_label += " / " + layer->name;
    }
  }
  if (projection && projection->request != tray.request) {
    tray.request = projection->request;
    tray.press.reset();
  }
  if (projection && projection->directory_request != tray.directory_request) {
    tray.directory_request = projection->directory_request;
    tray.page = 0;
  }
  tray.control_count = tray.entry_count = 0;
  const bool busy = projection && (projection->loading || projection->browsing);
  tray.browser = projection && projection->panel == ProjectionPanel::Browser;
  auto add = [&](const char *label, Command command, bool active = false) {
    tray.controls.at(tray.control_count++) = {label, command, command_enabled_locked(command), active, false};
  };
  if (tray.browser) {
    if (busy) {
      tray.pages = 1;
      add(projection->browsing ? "Cancel browsing" : "Cancel image load", Command::ProjectionPlace);
      return;
    }
    const auto count = projection->entries.size();
    tray.pages = std::max(size_t(1), (count + projection_page_size - 1) / projection_page_size);
    tray.page = std::min(tray.page, tray.pages - 1);
    tray.entry_count = std::min(projection_page_size, count - tray.page * projection_page_size);
    add("Up folder", Command::ProjectionParent);
    add("Back", Command::ProjectionBack);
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
  if (tray.return_to_materials && (!picking || view.object_nodes.object != active.id)) {
    tray.owns_face_pick = tray.return_to_materials = false;
    if (view.page == Page::TextureSets && view.object_nodes.object == active.id)
      view.page = Page::Materials;
  }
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
  const auto work = tray.work.lock();
  tray.membership_busy = tray.busy && work && work == asset_work_.load() &&
      tray.work_source == spatial_workspace_source_locked();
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

void Document::update_spatial_object_nodes_locked() {
  using namespace spatial_workspace;
  using Command = SpatialCommand;
  auto &view = *state_.workspace;
  auto &nodes = view.object_nodes;
  if (nodes.inspection && nodes.inspection->content != content_) nodes.inspection.reset();
  if (!object_nodes_page(view.page)) {
    nodes.press.reset();
    nodes.weight_drag.reset();
    nodes.rename.reset();
    nodes.delete_review.reset();
    return;
  }
  const bool shapes = view.page == Page::Shapes;
  const bool joints = view.page == Page::Joints;
  const bool materials = view.page == Page::Materials;
  if (!shapes) nodes.weight_drag.reset();
  if (view.page != Page::Layers) nodes.delete_review.reset();
  const auto object = std::ranges::find(scene_.objects(), nodes.object, &SculptObject::id);
  if (object == scene_.objects().end() || !has_object_graph(*object, view.page)) {
    if (object != scene_.objects().end() && view.graph.selected != NodeKey{object->id, false})
      focus_spatial_graph_node_locked({object->id, false});
    nodes = {};
    view.page = Page::Nodes;
    return;
  }
  nodes.name = object->name;
  nodes.busy = state_.asset_busy;
  const auto edit_work = nodes.edit.work.lock();
  nodes.edit_busy = nodes.busy && object->id == scene_.active().id && edit_work &&
      edit_work == asset_work_.load() && nodes.edit.source == spatial_workspace_source_locked();
  nodes.rename_name.clear();
  nodes.inspected_name.clear();
  const bool current = object->id == scene_.active().id;
  const bool ready = spatial_workspace_ready_locked();
  nodes.can_activate = ready && can_activate_spatial_object_locked(*object);
  nodes.editable = ready && current && object_editable_locked(object->id);
  nodes.can_edit_faces = false;
  nodes.can_open_expressions = false;
  nodes.can_brush_layer = false;
  nodes.can_delete = false;
  nodes.control_count = 0;
  const auto inspected_node = [&](uint32_t field, bool paint) -> std::optional<uint64_t> {
    const auto &focus = nodes.inspection;
    if (!focus || focus->page != view.page) return {};
    if (nodes.editable) {
      nodes.inspection.reset();
      return {};
    }
    if (focus->field != field || focus->paint != paint) return {};
    return focus->node;
  };
  const auto page_cards = [&](size_t count, size_t active, bool follow_active, const auto &card) {
    if (follow_active) {
      nodes.page = active < count ? active / object_node_page_size : 0;
      nodes.press.reset();
    }
    nodes.pages = std::max(size_t(1), (count + object_node_page_size - 1) / object_node_page_size);
    nodes.page = std::min(nodes.page, nodes.pages - 1);
    const auto first = nodes.page * object_node_page_size;
    nodes.count = std::min(object_node_page_size, count - first);
    for (size_t i = 0; i < nodes.count; ++i) nodes.nodes[i] = card(first + i);
  };
  const auto add = [&](const char *label, Command command, bool active = false, bool resume = false, bool relevant = true) {
    nodes.controls.at(nodes.control_count++) = {label, command,
        nodes.editable && relevant && command_enabled_locked(command), active, resume};
  };
  const auto parameter = [&](const char *label, VrParameter control, bool relevant = true) {
    nodes.controls.at(nodes.control_count++) = {label, control,
        nodes.editable && relevant && parameter_enabled_locked(control), false, false};
  };
  if (materials) {
    const auto &sets = object->texture_sets;
    const auto actual = sets ? sets->active() : 0;
    nodes.editable = nodes.editable && !state_.weights.enabled && !state_.shape_sculpt;
    if (nodes.editable) nodes.inspected_material.reset();
    auto active = nodes.inspected_material.value_or(actual);
    const auto index_of = [&](uint32_t id) {
      if (!id || !sets) return size_t(0);
      const auto &fields = sets->additional();
      const auto found = std::ranges::find(fields, id, &TextureSetRecord::id);
      return found == fields.end() ? size_t(0) : size_t(found - fields.begin()) + 1;
    };
    const auto index = index_of(active);
    if (!index) active = 0;
    const auto chosen = texture_set_view(*object, active);
    const auto triangles = chosen.domain ? chosen.domain->triangles().size() : chosen.painted->mesh().indices.size() / 3;
    nodes.material = chosen.name + " / " + std::to_string(triangles) + (triangles == 1 ? " triangle" : " triangles");
    page_cards(1 + (sets ? sets->additional().size() : 0), index, nodes.active != active || !nodes.paint, [&](size_t i) {
      const auto field = texture_set_view(*object, i ? sets->additional()[i - 1].id : 0);
      const char *shader = field.material_bindings ? "MToon" : field.material.unlit ? "Unlit" :
          field.material.toon ? "Toon" : "PBR";
      ObjectNode card{.id = field.id, .name = field.name};
      card.detail = std::string(shader) + " / " + std::to_string(field.painted->resolution()) + " px";
      return card;
    });
    nodes.active = active;
    nodes.field = actual;
    nodes.paint = true;
    if (!current) return;
    nodes.can_brush_layer = nodes.editable && active == actual && mounted_paint_field_editable_locked(*object);
    if (nodes.editable) nodes.rename_name = chosen.name;
    nodes.can_edit_faces = nodes.editable && command_enabled_locked(Command::TexturePickFaces);
    parameter("Base color", VrParameter::BaseColor);
    parameter("Metalness", VrParameter::Metallic);
    parameter("Roughness", VrParameter::Roughness);
    parameter("Emission", VrParameter::MaterialEmission);
    parameter("Resolution", VrParameter::TextureResolution);
    add("Use MToon", Command::TextureMToon, bool(chosen.material_bindings));
    return;
  }
  if (joints) {
    const auto &bones = object->deformation->skeleton->bones;
    auto &navigation = nodes.joints;
    const auto active = std::min(nodes.editable ? state_.rig_joint : size_t(navigation.inspected), bones.size() - 1);
    navigation.inspected = uint32_t(active);
    const auto &selected = bones[active];
    navigation.parent = selected.parent;
    navigation.has_children = std::ranges::find(bones, int(active), &Bone::parent) != bones.end();
    const bool clear_scope = navigation.scope && (*navigation.scope >= bones.size() ||
        (active != *navigation.scope && selected.parent != int(*navigation.scope)));
    if (clear_scope) navigation.scope.reset();
    nodes.material = navigation.scope ? "Children of " + bones[*navigation.scope].name : std::string{};
    std::array<uint32_t, 256> visible;
    size_t count = 0, selected_card = 0;
    for (size_t i = 0; i < bones.size(); ++i) {
      if (navigation.scope && bones[i].parent != int(*navigation.scope)) continue;
      if (i == active) selected_card = count;
      visible[count++] = uint32_t(i);
    }
    page_cards(count, selected_card, nodes.active != active || clear_scope, [&](size_t row) {
      const auto i = visible[row];
      const auto &bone = bones[i];
      ObjectNode card{i, bone.name, 0.f, true, current && i < state_.weights.locks.size() && state_.weights.locks[i]};
      card.parent = bone.parent;
      if (bone.parent >= 0) card.parent_name = bones[size_t(bone.parent)].name;
      return card;
    });
    nodes.active = active;
    if (!current) return;
    const bool locked = active < state_.weights.locks.size() && state_.weights.locks[active];
    parameter("Pose rotation", VrParameter::RigRotation);
    add(state_.weights.enabled ? "Finish painting" : "Paint weights", Command::WeightToggle,
        state_.weights.enabled);
    add(locked ? "Unlock joint" : "Lock joint", Command::WeightLock, locked);
    parameter("Brush strength", VrParameter::WeightStrength);
    parameter("Target weight", VrParameter::WeightValue);
    add("Linked parts", Command::WeightLinked, state_.weights.linked);
    return;
  }
  if (shapes) {
    const auto &deformation = object->deformation;
    const auto *keys = deformation && deformation->morphs ? &*deformation->morphs : nullptr;
    const auto count = keys ? keys->targets.size() : 0;
    nodes.editable = nodes.editable && shape_target_ready_locked();
    auto inspection = inspected_node(0, false);
    if (inspection && *inspection >= count) {
      nodes.inspection.reset();
      inspection.reset();
    }
    const auto active = inspection.value_or(current && count ? state_.morph_target : std::numeric_limits<size_t>::max());
    if (inspection) nodes.inspected_name = keys->targets[*inspection].name;
    page_cards(count, active, nodes.active != active, [&](size_t i) {
      const float weight = deformation->morph_weights.empty() ? 0.f : deformation->morph_weights.at(i);
      return ObjectNode{uint64_t(i), keys->targets[i].name, weight};
    });
    nodes.active = active;
    const bool selected = active < count;
    nodes.material = selected && !inspection && active / object_node_page_size != nodes.page ? keys->targets[active].name : std::string{};
    nodes.shape_weight = selected && !deformation->morph_weights.empty() ? deformation->morph_weights.at(active) : 0;
    if (!current) {
      nodes.weight_drag.reset();
      return;
    }
    nodes.can_open_expressions = nodes.editable && command_enabled_locked(Command::ExpressionBegin);
    if (nodes.editable && selected && state_.can_author_shapes) nodes.rename_name = keys->targets[active].name;
    parameter("Weight", VrParameter::MorphWeight, selected);
    if (const auto &drag = nodes.weight_drag;
        drag && (!nodes.controls[0].enabled || drag->target != active || drag->source != spatial_workspace_source_locked()))
      nodes.weight_drag.reset();
    add(state_.shape_sculpt ? "Finish sculpting" : "Sculpt key", Command::ShapeSculpt,
        state_.shape_sculpt, false, selected);
    parameter("Mirror key", VrParameter::ShapeMirror, selected && state_.can_author_shapes);
    add("New key", Command::ShapeNew);
    add("Duplicate key", Command::ShapeDuplicate, false, false, selected);
    add("Capture mix", Command::ShapeCapture);
    return;
  }
  const bool paint = object->mesh_active;
  std::optional<TextureSetView> field;
  if (paint) {
    field = active_texture_set(*object);
    if (nodes.editable) nodes.inspected_material.reset();
    if (nodes.inspected_material && object->texture_sets) {
      const auto id = *nodes.inspected_material;
      const auto &sets = object->texture_sets->additional();
      if (!id || std::ranges::find(sets, id, &TextureSetRecord::id) != sets.end())
        field = texture_set_view(*object, id);
    }
  }
  const uint32_t field_id = field ? field->id : 0;
  nodes.editable = nodes.editable && (!field || !object->texture_sets || detail::texture_set_layer_editable(*field));
  const auto inspection = inspected_node(field_id, paint);
  auto active = field ? field->painted->active_layer() : object->volume->active_layer();
  const auto refresh = [&](const auto &entries) {
    const auto id = [](const auto &entry) { return entry.id; };
    auto at = entries.end();
    if (inspection) {
      at = std::ranges::find(entries, *inspection, id);
      if (at != entries.end()) {
        active = at->id;
        nodes.inspected_name = at->name;
      } else nodes.inspection.reset();
    }
    if (at == entries.end()) at = std::ranges::find(entries, active, id);
    page_cards(entries.size(), size_t(at - entries.begin()),
        nodes.active != active || nodes.paint != paint || nodes.field != field_id, [&](size_t i) {
      const auto &entry = entries[i];
      ObjectNode card{entry.id, entry.name, entry.opacity, entry.visible};
      if constexpr (requires { entry.locked; }) card.locked = entry.locked;
      return card;
    });
  };
  if (field) refresh(field->painted->layers());
  else refresh(object->volume->layers());
  nodes.active = active;
  nodes.paint = paint;
  nodes.field = field_id;
  nodes.material = field && object->texture_sets ? field->name : std::string{};
  nodes.can_delete = nodes.editable && (paint || !state_.sculpt_layer_locked) &&
      command_enabled_locked(paint ? Command::DeleteLayer : Command::SculptDelete);
  if (nodes.delete_review) {
    const auto &target = nodes.delete_review->target;
    if (!nodes.can_delete || target.source != spatial_workspace_source_locked() || target.object != nodes.object ||
        target.node != nodes.active || target.field != nodes.field || target.paint != nodes.paint) {
      nodes.delete_review.reset();
      nodes.press.reset();
    }
  }
  if (!current) return;
  if (nodes.editable) {
    if (field) {
      const auto &layers = field->painted->layers();
      const auto selected = std::ranges::find(layers, active, &PaintLayer::id);
      if (selected != layers.end()) nodes.rename_name = selected->name;
    } else {
      const auto &layers = object->volume->layers();
      const auto selected = std::ranges::find(layers, active, &Volume::Layer::id);
      if (selected != layers.end()) nodes.rename_name = selected->name;
    }
  }
  const bool visible = paint ? state_.layer_visible : state_.sculpt_layer_visible;
  nodes.can_brush_layer = nodes.editable && (paint ? mounted_paint_field_editable_locked(*object) :
      !state_.selection_mode && !state_.weights.enabled && !state_.shape_sculpt && !state_.texture_face_select &&
      sculpt_target_ready_locked() && (state_.sculpt_editable || state_.sculpt_settings.mask_edit));
  add("Add layer", paint ? Command::AddLayer : Command::SculptAdd);
  add(visible ? "Hide layer" : "Show layer", paint ? Command::LayerVisible : Command::SculptVisible, visible);
  parameter("Opacity", paint ? VrParameter::LayerOpacity : VrParameter::SculptOpacity);
  if (paint) parameter("Layer order", VrParameter::LayerOrder);
  else add(state_.sculpt_layer_locked ? "Unlock layer" : "Lock layer", Command::SculptLock, state_.sculpt_layer_locked);
}

void Document::delete_spatial_layer_locked(const spatial_workspace::ObjectNodePress &target) {
  auto &nodes = state_.workspace->object_nodes;
  if (!nodes.can_delete || state_.workspace->page != spatial_workspace::Page::Layers ||
      target.source != spatial_workspace_source_locked() || target.object != scene_.active().id ||
      target.node != nodes.active || target.field != nodes.field || target.paint != nodes.paint) return;
  const AssetSource expected{target.source[0], target.source[1], target.object, target.source[3]};
  try {
    if (target.paint) {
      auto work = std::make_shared<AssetWork>();
      nodes.edit = {target.source, work};
      nodes.edit_error.clear();
      TextureSetEdit edit;
      edit.action = TextureSetAction::DeleteLayer;
      edit.set = target.field;
      edit.layer = target.node;
      queue_texture_set_locked(std::move(edit), expected, work);
    } else {
      queue_sculpt_layer_change_locked(SpatialCommand::SculptDelete, target.node, expected);
    }
  } catch (const std::exception &error) {
    if (state_.workspace) state_.workspace->object_nodes.edit_error = error.what();
  }
}

void Document::spatial_object_node_name_locked(int action) {
  using namespace spatial_workspace;
  auto &view = *state_.workspace;
  auto &nodes = view.object_nodes;
  if (nodes.rename_name.empty() || !nodes.editable) return;
  const auto source = spatial_workspace_source_locked();
  if (action == object_node_rename) {
    nodes.edit_error.clear();
    nodes.rename.emplace(ObjectNodeRename{source, view.page, nodes.object, nodes.active,
                                           nodes.field, nodes.paint, {}});
    nodes.rename->text.open(nodes.rename_name);
    return;
  }
  if (!nodes.rename || nodes.rename->source != source) return;
  auto &draft = *nodes.rename;
  const auto pressed = draft.text.press(action - workspace_key_first, false, 256, nodes.edit_error);
  if (pressed == detail::TextAction::Edit) return;
  if (pressed == detail::TextAction::Back || draft.text.buffer == nodes.rename_name) {
    nodes.rename.reset();
    return;
  }
  const auto &name = draft.text.buffer;
  if (name.empty() || !text::valid_utf8(name)) {
    nodes.edit_error = "Enter a nonempty UTF-8 name";
    return;
  }
  if (draft.page == Page::Shapes) {
    const auto &keys = scene_.active().deformation->morphs->targets;
    if (std::ranges::find(keys, name, &MorphTarget::name) != keys.end()) {
      nodes.edit_error = "Choose a unique shape key name";
      return;
    }
  }
  const AssetSource expected{source[0], source[1], draft.object, source[3]};
  const auto work = std::make_shared<AssetWork>();
  const auto page = draft.page;
  const auto field = draft.field;
  const auto node = draft.node;
  const bool paint = draft.paint;
  auto accepted_name = std::move(draft.text.buffer);
  nodes.rename.reset();
  nodes.edit = {source, work};
  try {
    if (page == Page::Shapes) {
      ShapeKeyEdit edit;
      edit.action = ShapeKeyAction::Rename;
      edit.target = uint32_t(node);
      edit.name = std::move(accepted_name);
      queue_shape_locked(std::move(edit), expected, work);
    } else if (page == Page::Materials || paint) {
      TextureSetEdit edit;
      edit.action = page == Page::Materials ? TextureSetAction::Rename : TextureSetAction::RenameLayer;
      edit.set = page == Page::Materials ? uint32_t(node) : field;
      edit.layer = node;
      edit.name = std::move(accepted_name);
      queue_texture_set_locked(std::move(edit), expected, work);
    } else {
      work->scene_edit = Edit::RenameLayer;
      queue_scene_operation_locked("Rename sculpt layer",
          [object = expected.object, node, name = std::move(accepted_name)](Scene &scene, const auto &cancelled) {
            if (cancelled()) return;
            auto &volume = *scene.object(object).volume;
            const auto &layers = volume.layers();
            const auto layer = std::ranges::find(layers, node, &Volume::Layer::id);
            if (volume.active_layer() != node || layer == layers.end())
              throw std::invalid_argument("The selected sculpt layer changed");
            volume.layer_properties(node, name, layer->visible, layer->locked, layer->opacity);
          }, expected, {}, work);
    }
  } catch (const std::exception &error) {
    if (state_.workspace) state_.workspace->object_nodes.edit_error = error.what();
  }
}

void Document::update_spatial_bake_locked() {
  using namespace spatial_workspace;
  using Command = SpatialCommand;
  auto &view = *state_.workspace;
  auto &tray = view.bake;
  const auto &target = scene_.active();
  tray.available = view.draft.kind == Draft::None && !state_.weights.enabled &&
      (state_.can_bake || state_.can_clear_bake || state_.can_convert_bake);
  if (view.page != Page::Bake) {
    tray.press.reset();
    tray.command_press.reset();
    return;
  }
  if (tray.target != target.id || tray.field != state_.active_texture_set) {
    tray.target = target.id;
    tray.field = state_.active_texture_set;
    tray.page = 0;
    tray.press.reset();
    tray.command_press.reset();
  }
  const auto work = tray.work.lock();
  tray.busy = state_.asset_busy && work && work == asset_work_.load() &&
      tray.work_source == spatial_workspace_source_locked();
  tray.recipient = target.name;
  if (target.mesh_active && target.texture_sets) tray.recipient += " / " + active_texture_set(target).name;
  const auto name = [&](uint64_t id) {
    const auto at = std::ranges::find(state_.objects, id, &ObjectInfo::id);
    return at == state_.objects.end() ? std::string("Unavailable") : at->name + (at->visible ? "" : " [hidden]");
  };
  const auto donors = detail::current_bake_donors(state_);
  tray.sources = donors.size() > 1 ? std::to_string(donors.size()) + " sources" :
      donors.front() ? name(donors.front()) : "No available source";
  const auto cage = state_.bake_settings.cage_object;
  tray.cage = state_.bake_settings.corresponding_topology ? "Matching triangles" :
      cage ? name(cage) : "Normal offset";
  const auto &ids = tray.cages ? state_.bake_cages : state_.bake_sources;
  tray.pages = std::max(size_t(1), (ids.size() + asset_source_page_size - 1) / asset_source_page_size);
  tray.page = std::min(tray.page, tray.pages - 1);
  const auto start = tray.page * asset_source_page_size;
  tray.count = std::min(asset_source_page_size, ids.size() - start);
  for (size_t i = 0; i < tray.count; ++i) {
    const auto id = ids[start + i];
    const bool selected = tray.cages ? id == cage && !state_.bake_settings.corresponding_topology :
        std::ranges::find(donors, id) != donors.end();
    const auto candidate = std::ranges::find(scene_.objects(), id, &SculptObject::id);
    const bool available = tray.cages ? !id || (candidate != scene_.objects().end() && candidate->id != target.id &&
        candidate->mesh_active && candidate->painted && !candidate->painted->mesh().indices.empty())
        : bake_source_eligible_locked(id);
    tray.rows[i] = {id, id ? name(id) : "Normal offset", selected, tray.available && available};
  }
  const auto parameter = [&](const char *label, VrParameter control) {
    return ToolControl{label, control, tray.available && parameter_enabled_locked(control)};
  };
  const auto command = [&](const char *label, Command control) {
    return ToolControl{label, control, tray.available && command_enabled_locked(control)};
  };
  tray.controls = {
      parameter("Bounds", VrParameter::BakeDistances), parameter("Quality", VrParameter::BakeQuality),
      parameter("Projection", VrParameter::BakeProjection), parameter("Preparation", VrParameter::BakeColors),
      parameter("Recipe / source", VrParameter::BakeSource), command("Clear baked", Command::ClearBake),
      command("Bake", Command::BakeSurface), command("Save", Command::Save),
  };
}

void Document::finish_spatial_bake_locked(const std::shared_ptr<AssetWork> &work) {
  auto &location = state_.workspace_location;
  const auto &active = scene_.active();
  if (!location || !location->bake || location->generation != state_.generation ||
      location->active_object != active.id || location->bake->source[3] != state_.edit_authority ||
      location->bake->work.lock() != work ||
      location->bake->field != (active.texture_sets ? active.texture_sets->active() : 0)) return;
  // This worker published to the captured recipient and field. Keep their browsing context.
  location->content = content_;
  location->bake->work.reset();
}

void Document::update_spatial_skin_locked() {
  using namespace spatial_workspace;
  using Command = SpatialCommand;
  auto &view = *state_.workspace;
  auto &tray = view.skin;
  const auto &target = scene_.active();
  const auto mode = state_.skin_options.mode;
  tray.available = view.draft.kind == Draft::None && !state_.shape_sculpt && state_.can_configure_skin;
  if (view.page != Page::Skin) {
    tray.press.reset();
    tray.command_press.reset();
    return;
  }
  const auto work = tray.work.lock();
  tray.busy = state_.asset_busy && work && work == asset_work_.load() &&
      tray.work_source == spatial_workspace_source_locked();
  tray.can_clean = view.draft.kind == Draft::None && skin_cleanup_ready_locked();
  const auto method = detail::skin_method_choice(mode);
  const auto reference = state_.skin_options.reference;
  const auto &sources = state_.skin_sources;
  const auto chosen = std::ranges::find(sources, reference);
  if (tray.target != target.id || tray.method != method || tray.reference != reference) {
    if (tray.target != target.id) {
      tray.batch = false;
      tray.cleanup = false;
      tray.command_press.reset();
    }
    tray.target = target.id;
    tray.method = method;
    tray.reference = reference;
    tray.page = chosen == sources.end() ? 0 : size_t(chosen - sources.begin()) / asset_source_page_size;
    tray.press.reset();
  }
  tray.selected_count = state_.selected_objects.size();
  tray.allow_batch = tray.selected_count > 1 &&
      (mode == SkinAuthoringMode::Anatomical || detail::skin_binds_selection(mode));
  tray.batch = tray.batch && tray.allow_batch;
  tray.recipient = tray.batch ? std::to_string(tray.selected_count) + " selected meshes" : target.name;
  tray.can_open_joints = target.mesh_active && target.deformation && target.deformation->skeleton;
  const auto name = [&](uint64_t id) {
    const auto at = std::ranges::find(state_.objects, id, &ObjectInfo::id);
    if (at == state_.objects.end()) return std::string("Unavailable");
    return at->name + (id == target.id ? " [own rig]" : at->visible ? "" : " [hidden]");
  };
  tray.reference_name = chosen == sources.end() ? "No eligible source" : name(reference);
  tray.pages = std::max(size_t(1), (sources.size() + asset_source_page_size - 1) / asset_source_page_size);
  tray.page = std::min(tray.page, tray.pages - 1);
  const auto start = tray.page * asset_source_page_size;
  tray.count = std::min(asset_source_page_size, sources.size() - start);
  for (size_t i = 0; i < tray.count; ++i) {
    const auto id = sources[start + i];
    tray.rows[i] = {id, name(id), id == reference, tray.available};
  }
  const auto parameter = [&](const char *label, VrParameter control) {
    return ToolControl{label, control, tray.available && parameter_enabled_locked(control)};
  };
  const auto bind = tray.available && chosen != sources.end() && (!tray.batch || selected_skin_ready_locked(mode));
  if (tray.cleanup) {
    tray.recipient = target.name;
    tray.controls = {};
    tray.controls[2] = parameter("Influences", VrParameter::SkinInfluences);
    tray.controls[3] = parameter("Prune", VrParameter::SkinPrune);
    tray.controls[skin_run_slot] = {"Apply cleanup", Command::BindSkin, tray.can_clean};
    tray.controls[7] = {"Save", Command::Save, command_enabled_locked(Command::Save)};
    return;
  }
  tray.controls = {
      parameter("Distances", VrParameter::SkinDistances), parameter("Falloff", VrParameter::SkinFalloff),
      parameter("Influences", VrParameter::SkinInfluences), parameter("Prune", VrParameter::SkinPrune),
      ToolControl{state_.skin_use_locks ? "Keep locks" : "Ignore locks", Command::SkinUseLocks,
                  tray.available && command_enabled_locked(Command::SkinUseLocks), state_.skin_use_locks},
      ToolControl{tray.batch ? "Selected meshes" : "Active mesh", Command::BindSkin, tray.allow_batch, tray.batch},
      ToolControl{mode == SkinAuthoringMode::Transfer ? "Transfer" : "Bind", Command::BindSkin, bind},
      ToolControl{"Save", Command::Save, command_enabled_locked(Command::Save)},
  };
  if (mode == SkinAuthoringMode::Anatomical) tray.controls[2].enabled = tray.controls[3].enabled = false;
}

void Document::finish_spatial_skin_locked(const std::shared_ptr<AssetWork> &work, const SculptObject &previous) {
  using namespace spatial_workspace;
  const auto &active = scene_.active();
  auto &location = state_.workspace_location;
  auto &view = state_.workspace;
  const bool parked = location && location->skin && location->generation == state_.generation &&
      location->active_object == active.id && location->skin->source[3] == state_.edit_authority &&
      location->skin->work.lock() == work;
  const bool mounted = view && view->page == Page::Skin && view->skin.work.lock() == work;
  if (!parked && !mounted) return;
  const auto old_rig = previous.deformation && previous.deformation->skeleton ? &*previous.deformation->skeleton : nullptr;
  const auto rig = active.deformation && active.deformation->skeleton ? &*active.deformation->skeleton : nullptr;
  const bool same_joints = old_rig && rig && std::ranges::equal(old_rig->bones, rig->bones, [](const Bone &a, const Bone &b) {
    return a.name == b.name && a.parent == b.parent;
  });
  if (mounted && !same_joints) view->object_nodes = {};
  if (parked) {
    if (!same_joints) location->object_graph = {};
    location->content = content_;
    location->skin->work.reset();
  }
}

void Document::update_spatial_rig_fit_locked() {
  using namespace spatial_workspace;
  using Command = SpatialCommand;
  auto &view = *state_.workspace;
  auto &tray = view.fit;
  const auto &target = scene_.active();
  tray.available = view.draft.kind == Draft::None && !state_.rig_fit &&
      command_enabled_locked(Command::RigFitBegin);
  if (view.page != Page::RigFit) return;
  const auto source = spatial_workspace_source_locked();
  const auto work = tray.work.lock();
  tray.busy = state_.asset_busy && work && work == asset_work_.load() && tray.work_source == source;
  tray.can_save = command_enabled_locked(Command::Save);
  if (tray.target != target.id || tray.generation != state_.generation ||
      (tray.result_source && *tray.result_source != source) ||
      (!state_.rig_fit && !tray.finished && !tray.busy)) {
    close_spatial_workspace_locked();
    return;
  }
  tray.name = target.name;
  if (tray.finished) {
    tray.result_source = source;
    return;
  }
  if (tray.busy) return;
  const auto &fit = *state_.rig_fit;
  tray.placing = fit.placing;
  tray.settings = fit.settings;
  const bool rest = bool(fit.rest_source);
  const auto required = std::ranges::count_if(human_roles(), [](const auto &role) { return role.required; });
  const auto placed = std::ranges::count_if(human_roles(), [&](const auto &role) {
    return role.required && fit.landmarks.points.contains(role.name);
  });
  const bool present = rig_fit_selection_point(fit).has_value();
  const bool linked_editable = !rest || rig_fit_linked_targets_editable_locked(fit);
  tray.can_apply = !fit.placing && linked_editable &&
      (rest ? !fit.restore_source || bool(target.rig_source) : placed == required);
  tray.apply = rig_fit_tool_label(&fit, 10);
  tray.progress = !linked_editable ? "A linked rig part is read-only" :
      rest ? std::to_string(fit.bone_heads.size()) + " original bones" :
      std::to_string(placed) + " / " + std::to_string(required) + " required landmarks";
  tray.summary = fit.settings ? rig_fit_parameter_text(fit) : rig_fit_selection_label(fit);
  if (!fit.settings) {
    char step[32];
    std::snprintf(step, sizeof(step), "%.4g mm step", double(fit.step) * 1000);
    tray.summary += std::string(" / ") + step;
  }
  static constexpr std::array rest_options{"World step", "Parent", "Bone length", "Linked parts", "Original source"};
  static constexpr std::array<const char *, rig_fit_parameter_count> new_options{
      "World step", "Bind weights", "Surface distance", "Minimum segment", "Terminal length",
      "Skin seed distance", "Skin seed margin", "Skin falloff", "Skin influences",
      "Remove landmark", "Rotate frame X", "Rotate frame Y", "Rotate frame Z", "Reset body frame"};
  const auto count = fit.settings ? rig_fit_options_count(fit) : rig_fit_selection_count(fit);
  tray.pages = std::max(size_t(1), (count + asset_source_page_size - 1) / asset_source_page_size);
  tray.page = std::min(tray.page, tray.pages - 1);
  const auto start = tray.page * asset_source_page_size;
  tray.count = std::min(asset_source_page_size, count - start);
  for (size_t i = 0; i < tray.count; ++i) {
    const auto index = start + i;
    if (fit.settings) tray.rows[i] = {index, rest ? rest_options[index] : new_options[index],
                                    index == fit.parameter, true};
    else if (rest) tray.rows[i] = {index, fit.rest_source->skeleton->bones[index].name, index == fit.role, true};
    else {
      const auto &role = human_roles()[index];
      tray.rows[i] = {index, role.name + (fit.landmarks.points.contains(role.name) ? " [set]" :
          role.required ? " [required]" : ""), index == fit.role, true};
    }
  }
  if (fit.settings) {
    tray.controls = {};
    const bool adjustable = rest ? fit.parameter != 4 || bool(target.rig_source) : fit.parameter != 9 || present;
    tray.controls[0] = {"Decrease", Command::RigFitXDown, adjustable};
    tray.controls[1] = {"Increase", Command::RigFitXUp, adjustable};
  } else {
    tray.controls = {{{"X −", Command::RigFitXDown, present}, {"X +", Command::RigFitXUp, present},
                      {"Y −", Command::RigFitYDown, present}, {"Y +", Command::RigFitYUp, present},
                      {"Z −", Command::RigFitZDown, present}, {"Z +", Command::RigFitZUp, present},
                      {rest ? "Place bone head" : "Place landmark", Command::RigFitPlace, true},
                      {"Remove landmark", Command::RigFitRemove, !rest && present}}};
  }
}

void Document::finish_spatial_rig_fit_locked(const std::shared_ptr<AssetWork> &work) {
  using namespace spatial_workspace;
  auto &view = state_.workspace;
  if (view && view->page == Page::RigFit && view->fit.work.lock() == work) view->fit.finished = true;
  auto &location = state_.workspace_location;
  if (!location || !location->fit || location->generation != state_.generation ||
      location->active_object != scene_.active().id || location->fit->source[3] != state_.edit_authority ||
      location->fit->work.lock() != work) return;
  location->content = content_;
  location->fit->finished = true;
  location->fit->draft.reset();
  location->fit->work.reset();
}

void Document::update_spatial_files_locked() {
  using namespace spatial_workspace;
  using Command = SpatialCommand;
  auto &view = *state_.workspace;
  auto &tray = view.files;
  tray.available = view.draft.kind == Draft::None && !import_view_ && command_enabled_locked(Command::ImportBrowse);
  if (view.page != Page::Files) return;
  const bool owned = owns_spatial_import_locked(view);
  if (tray.rebase) {
    if (owned) import_source_ = {state_.generation, state_.revision, scene_.active().id, state_.edit_authority};
    tray.rebase = false;
  }
  tray.importing = state_.asset_busy;
  tray.can_recover = bool(recovery_);
  const auto pending_export = tray.export_work.lock();
  const auto export_phase = pending_export ? pending_export->phase.load() : ExportWork::Phase::Finished;
  tray.exporting = export_phase != ExportWork::Phase::Finished;
  tray.can_cancel_export = export_phase == ExportWork::Phase::Working;
  tray.controls = {};
  tray.count = 0;
  tray.pages = 1;
  tray.can_apply = false;
  tray.can_review_open = tray.can_save_before_open = false;
  tray.error = state_.error;
  tray.status = state_.message;
  tray.scanning = owned && import_view_->busy;
  if (tray.importing) {
    if (owned && (tray.mode == FileMode::Import || tray.mode == FileMode::Projects) &&
        import_view_->selected < import_view_->entries.size())
      tray.selection = import_view_->entries[import_view_->selected].name;
    return;
  }
  tray.creating_project = false;
  tray.saving_project = false;
  const bool current = spatial_import_current_locked(view);
  if (!current || tray.imported_object != scene_.active().id) tray.imported_object = 0;
  const bool named_folder = current && !import_view_->busy && import_view_->directory_identity &&
      spatial_workspace_ready_locked(true);
  const auto name_control = [&](const char *label, bool enabled) {
    tray.controls[FilesTray::save_as_slot] = {label, enabled};
    if (tray.save_as && (!enabled || tray.save_as->request != tray.request ||
        tray.save_as->source != spatial_workspace_source_locked())) {
      tray.save_as.reset();
      tray.press.reset();
    }
  };
  const auto page_entries = [&](size_t count) {
    tray.pages = std::max(size_t(1), (count + asset_source_page_size - 1) / asset_source_page_size);
    tray.page = std::min(tray.page, tray.pages - 1);
    const auto start = tray.page * asset_source_page_size;
    tray.count = std::min(asset_source_page_size, count - start);
    return start;
  };
  if (tray.mode == FileMode::Export) {
    const auto &format = file_exports[tray.format];
    tray.selection = format.label;
    tray.destination = tray.exporting ? pending_export->destination.string()
                                     : file_destination_locked(true, format.format).string();
    if (tray.exporting)
      tray.status = export_phase == ExportWork::Phase::Cancelled ? "Cancelling export" :
          export_phase == ExportWork::Phase::Committing ? "Writing export" : "Preparing export";
    tray.apply = "Export";
    tray.can_apply = !tray.exporting && command_enabled_locked(format.command);
    tray.folder = owned ? import_view_->directory.string() : std::string{};
    if (owned && tray.error.empty()) {
      if (!current) tray.error = "Refresh for the current scene";
      else if (!import_view_->error.empty()) tray.error = import_view_->error;
    }
    const auto start = page_entries(file_exports.size());
    for (size_t i = 0; i < tray.count; ++i) {
      const auto index = start + i;
      tray.rows[i] = {index, file_exports[index].label, index == tray.format,
                      !tray.exporting && command_enabled_locked(file_exports[index].command)};
    }
    tray.controls[0] = {"Save project", command_enabled_locked(Command::Save)};
    tray.controls[1] = {"Refresh folder", owned && !tray.scanning && !tray.exporting};
    name_control("Export as new", named_folder && tray.can_apply);
    tray.controls[7] = {"Cancel export", tray.can_cancel_export};
    return;
  }
  tray.apply = "Import";
  if (!owned) {
    tray.open_review.reset();
    tray.new_review.reset();
    tray.save_as.reset();
    return;
  }
  const auto &browser = *import_view_;
  const bool projects = tray.mode == FileMode::Projects;
  tray.folder = browser.directory.string();
  if (!browser.error.empty()) tray.error = browser.error;
  const auto entry = browser.selected < browser.entries.size() ? &browser.entries[browser.selected] : nullptr;
  tray.selection = entry ? entry->name : !projects ? "No importable entries" :
      browser.entries.empty() ? "No native projects" : "Select a project";
  if (!current) tray.error = "Refresh for the current scene";
  if (tray.mode == FileMode::Options) {
    const auto &settings = browser.settings;
    const auto &choices = settings.choices;
    const bool ready = !browser.busy;
    tray.controls = {{{std::string("Format · ") + import_format_label(choices.format), ready},
                      {std::string("Units · ") + import_units_label(choices.units), ready},
                      {std::string("Axes · ") + import_axes_label(choices.axes), ready},
                      {std::string("Normals · ") + import_normals_label(choices.normals), ready},
                      {choices.materials ? "Materials on" : "Materials off", ready},
                      {settings.prepare_texture_atlas ? "Prepare atlas" : "Keep source UVs", ready},
                      {std::to_string(settings.paint_resolution) + " px paint", ready}, {"Reset options", ready}}};
    tray.apply = "Custom unit scale";
    tray.can_apply = parameter_enabled_locked(VrParameter::ImportUnitScale);
    return;
  }
  tray.controls[0] = {"Parent folder", !browser.busy && browser.directory.has_parent_path() &&
                     browser.directory.parent_path() != browser.directory};
  tray.controls[1] = {"Refresh", !browser.busy};
  if (projects) {
    tray.can_save_before_open = !browser.busy && state_.dirty && command_enabled_locked(Command::Save);
    tray.controls[2] = {"Save current", tray.can_save_before_open};
    tray.save_path = tray.can_save_before_open ? file_destination_locked(false).string() : std::string{};
    tray.destination = entry && entry->project ? (browser.directory / entry->name).string() : std::string{};
    tray.apply = "Review open";
    tray.can_review_open = !browser.busy && entry && entry->project && current &&
        !state_.dirty && spatial_workspace_ready_locked(true);
    const bool can_create = !state_.dirty && spatial_workspace_ready_locked(true);
    tray.controls[FilesTray::new_project_slot] = {"New project", can_create};
    name_control("Save as new", named_folder && command_enabled_locked(Command::Save));
    if (tray.new_review && (!can_create || tray.new_review->request != browser.request ||
        tray.new_review->source != spatial_workspace_source_locked())) {
      tray.new_review.reset();
      tray.press.reset();
    }
    if (tray.open_review && (!tray.can_review_open || tray.open_review->request != browser.request ||
        tray.open_review->entry != browser.selected || tray.open_review->source != spatial_workspace_source_locked())) {
      tray.open_review.reset();
      tray.press.reset();
    }
  } else {
    tray.controls[2] = {"Import options", !browser.busy};
    if (tray.imported_object)
      tray.controls[FilesTray::show_import_slot] = {"Show imported", !browser.busy && spatial_workspace_ready_locked(true)};
  }
  if (browser.busy) return;
  const auto start = page_entries(browser.entries.size());
  for (size_t i = 0; i < tray.count; ++i) {
    const auto index = start + i;
    const auto &candidate = browser.entries[index];
    tray.rows[i] = {index, candidate.directory ? candidate.name + "/" : candidate.name, browser.selected == index, true};
  }
  if (entry && entry->directory) {
    tray.apply = "Open folder";
    tray.can_apply = true;
  } else tray.can_apply = projects ? tray.can_review_open : current && command_enabled_locked(Command::ImportApply);
}

void Document::edit_spatial_output_name_locked(int key) {
  auto &tray = state_.workspace->files;
  auto &draft = *tray.save_as;
  const auto pressed = draft.name.press(key, false, 240, draft.error);
  if (pressed == detail::TextAction::Back) {
    tray.save_as.reset();
    return;
  }
  if (pressed != detail::TextAction::Use) return;
  const auto &name = draft.name.buffer;
  if (!text::valid_utf8(name) || name.find_first_not_of(' ') == std::string::npos ||
      name == "." || name == ".." ||
      std::any_of(name.begin(), name.end(), [](unsigned char ch) {
        return ch < 32 || ch == 127 || ch == '/' || ch == '\\';
      })) {
    draft.error = "Enter a filename without path separators";
    return;
  }
  const auto suffix = tray.mode == spatial_workspace::FileMode::Export
      ? file_destination_locked(true, file_exports[tray.format].format).extension().string() : ".dsculpt";
  auto lower = name;
  for (auto &ch : lower) ch = char(std::tolower(static_cast<unsigned char>(ch)));
  if (lower == suffix) {
    draft.error = "Enter a name before " + suffix;
    return;
  }
  if (const auto &view = *state_.workspace; owns_spatial_import_locked(view) &&
      tray.controls[spatial_workspace::FilesTray::save_as_slot].enabled)
    draft.destination = (import_view_->directory / (lower.ends_with(suffix) ? name : name + suffix)).string();
}

void Document::write_spatial_named_file_locked(const spatial_workspace::FilePress &confirmation) {
  using namespace spatial_workspace;
  auto &view = *state_.workspace;
  auto &tray = view.files;
  if (view.page != Page::Files || (tray.mode != FileMode::Projects && tray.mode != FileMode::Export) || !tray.save_as ||
      !tray.controls[FilesTray::save_as_slot].enabled ||
      !owns_spatial_import_locked(view) || import_view_->busy || !import_view_->directory_identity ||
      import_view_->request != confirmation.request || confirmation.request != tray.save_as->request ||
      confirmation.source != tray.save_as->source || confirmation.source != spatial_workspace_source_locked() ||
      !spatial_workspace_ready_locked(true)) return;
  const std::filesystem::path path = tray.save_as->destination;
  if (path.empty() || path.parent_path() != import_view_->directory) return;
  if (tray.mode == FileMode::Export) {
    const auto &format = file_exports[tray.format];
    if (!command_enabled_locked(format.command)) return;
    FileJob job{};
    job.scene = scene_.snapshot();
    job.path = path;
    job.revision = state_.revision;
    job.generation = state_.generation;
    job.content = content_;
    job.export_mesh = true;
    job.object = scene_.active().id;
    job.export_format = format.format;
    job.named_export_directory = import_view_->directory_identity;
    queue_export_locked(std::move(job), &tray);
    return;
  }
  if (import_view_->filter != BrowserFilter::Projects || !command_enabled_locked(SpatialCommand::Save)) return;
  FileJob job{};
  job.scene = scene_.snapshot();
  job.path = path;
  job.adopt_path = true;
  job.operation_label = "Save new project";
  job.recovery_source = recovery_source_;
  job.new_project_directory = import_view_->directory_identity;
  job.work = std::make_shared<AssetWork>();
  job.work->cancellable = false;
  queue_project_locked(std::move(job), "Saving " + path.filename().string());
}

void Document::open_spatial_project_locked(const spatial_workspace::FilePress &confirmation) {
  auto &view = *state_.workspace;
  auto &tray = view.files;
  if (!tray.can_review_open || state_.dirty || !spatial_workspace_ready_locked(true) ||
      !owns_spatial_import_locked(view) || import_view_->filter != BrowserFilter::Projects ||
      import_view_->busy || import_view_->request != confirmation.request ||
      import_view_->selected != confirmation.entry || confirmation.entry >= import_view_->entries.size() ||
      confirmation.source != spatial_workspace_source_locked()) return;
  const auto &entry = import_view_->entries[confirmation.entry];
  if (!entry.project) return;
  auto work = std::make_shared<AssetWork>();
  tray.work = work;
  queue_open_locked(import_view_->directory / entry.name, std::move(work), {}, entry.project);
}

void Document::update_spatial_recovery_locked() {
  using namespace spatial_workspace;
  using Command = SpatialCommand;
  auto &view = *state_.workspace;
  if (view.page != Page::Recovery) return;
  auto &tray = view.recovery;
  const auto source = spatial_workspace_source_locked();
  if (tray.catalog != state_.recovery_catalog_revision) {
    tray.catalog = state_.recovery_catalog_revision;
    tray.page = 0;
    tray.selected.reset();
    tray.press.reset();
    tray.confirmation.reset();
  }
  tray.busy = state_.recovery_busy;
  const auto work = tray.work.lock();
  tray.restoring = tray.busy && work && work == asset_work_.load();
  tray.can_refresh = command_enabled_locked(Command::RecoveryRefresh);
  tray.can_save = !tray.busy && state_.dirty && command_enabled_locked(Command::Save);
  tray.can_restore = tray.selected && *tray.selected < recovery_catalog_.size() &&
      command_enabled_locked(Command::RecoveryRestore);
  if (tray.confirmation && (!tray.can_restore || *tray.confirmation != source)) {
    tray.confirmation.reset();
    tray.press.reset();
  }
  if (tray.busy) {
    tray.press.reset();
    return;
  }
  tray.error = state_.error.empty() ? recovery_discovery_error_ : state_.error;
  tray.save_path = tray.can_save ? file_destination_locked(false).string() : std::string{};
  tray.selection.clear();
  tray.source_path.clear();
  const auto label = [](const RecoveryCandidate &entry) {
    const auto &path = entry.source.source_path;
    auto name = path.filename().string();
    if (name.empty()) name = path.empty() ? "Untitled" : path.string();
    return text::utf8_prefix(name, 108) + " · " + entry.source.id.substr(0, 8);
  };
  if (tray.selected && *tray.selected < recovery_catalog_.size()) {
    const auto &candidate = recovery_catalog_[*tray.selected];
    tray.selection = label(candidate);
    tray.source_path = candidate.source.source_path.string();
  }
  const auto count = recovery_catalog_.size();
  tray.pages = std::max(size_t(1), (count + asset_source_page_size - 1) / asset_source_page_size);
  tray.page = std::min(tray.page, tray.pages - 1);
  const auto first = tray.page * asset_source_page_size;
  tray.count = std::min(count - first, asset_source_page_size);
  for (size_t i = 0; i < tray.count; ++i) {
    const auto index = first + i;
    tray.rows[i] = {index, label(recovery_catalog_[index]), tray.selected == index, true};
  }
}

uint64_t Document::spatial_avatar_instance_locked(const SculptObject &object) const {
  if (!object.mesh_active || !object.painted || !object.group) return 0;
  const auto path = scene_.group_path(object.group);
  for (auto group = path.rbegin(); group != path.rend(); ++group)
    if (group->humanoid) return group->id;
  if (const auto source = detail::source_rest_identity(scene_, object);
      source && source->model->asset->avatar_version != ImportedAvatarVersion::None)
    return source->source_instance;
  return detail::vrm_visibility_instance(scene_, object);
}

void Document::update_spatial_avatar_locked() {
  using namespace spatial_workspace;
  using Command = SpatialCommand;
  auto &view = *state_.workspace;
  auto &tray = view.avatar;
  tray.available = false;
  if (view.page == Page::Nodes && !view.graph.selecting && !view.graph.editable &&
      !view.graph.link && !view.graph.drag && view.graph.selected) {
    const auto pick = *view.graph.selected;
    if (pick.group) {
      if (pick.id && std::ranges::any_of(scene_.objects(), [&](const auto &part) {
            return spatial_avatar_instance_locked(part) == pick.id;
          })) tray.instance = pick.id;
      else tray.instance = 0;
    } else tray.instance = spatial_avatar_instance_locked(scene_.object(pick.id));
    tray.available = tray.instance != 0;
    return;
  }
  if (view.page != Page::Avatar) return;
  if (tray.apply) {
    const auto work = tray.apply->work.lock();
    tray.busy = state_.asset_busy && work && work == asset_work_.load() &&
        tray.apply->source == spatial_workspace_source_locked();
    if (tray.busy) {
      tray.part = scene_.active().name;
      return;
    }
    tray.apply.reset();
    view.hover.fill(-1);
    state_.workspace_release = true;
  }
  std::vector<const SculptObject *> parts;
  for (const auto &object : scene_.objects())
    if (spatial_avatar_instance_locked(object) == tray.instance && tray.instance) parts.push_back(&object);
  if (parts.empty()) {
    tray = {};
    view.page = Page::Nodes;
    return;
  }
  const auto &group = scene_.group(tray.instance);
  tray.name = group.name;
  tray.can_copy_style = group.humanoid &&
      std::ranges::find(vroid_baselines, group.humanoid->baseline) != vroid_baselines.end() &&
      command_enabled_locked(Command::CreateFemale);
  const auto &active = scene_.active();
  const auto found = std::ranges::find(parts, active.id, [](const auto *part) { return part->id; });
  const auto active_part = found == parts.end() ? 0 : active.id;
  if (active_part != tray.target) {
    if (active_part) tray.page = size_t(found - parts.begin()) / asset_source_page_size;
    tray.target = active_part;
    tray.press.reset();
  }
  tray.part = active_part ? active.name : "Select an avatar part";
  tray.pages = (parts.size() + asset_source_page_size - 1) / asset_source_page_size;
  tray.page = std::min(tray.page, tray.pages - 1);
  const auto start = tray.page * asset_source_page_size;
  tray.count = std::min(asset_source_page_size, parts.size() - start);
  for (size_t i = 0; i < tray.count; ++i) {
    const auto &part = *parts[start + i];
    const bool selectable = part.visible && !part.locked &&
        (!state_.isolate_held || !state_.held_object || state_.held_object == part.id);
    tray.rows[i] = {part.id, part.name + (!part.visible ? " [hidden]" : part.locked ? " [locked]" : ""),
                    part.id == active_part, selectable};
  }
  const auto control = [&](const char *name, Command command) {
    return ToolControl{name, command, active_part && command_enabled_locked(command)};
  };
  tray.controls = {
      control("Metadata", Command::VrmMetaBegin), control("VRM 1.0 creator info", Command::CreatorVrmMetaBegin),
      control("First-person / look-at", Command::VrmViewBegin), control("Expressions", Command::ExpressionBegin),
      control("Spring settings", Command::SpringSettingsBegin), control("Springs / colliders", Command::SpringStructureBegin),
      control("Constraints", Command::ConstraintBegin), control("Export avatar", Command::ExportAvatar),
  };
}

void Document::update_spatial_creator_locked() {
  using namespace spatial_workspace;
  auto &view = *state_.workspace;
  auto &tray = view.creator;
  tray.available = view.draft.kind == Draft::None && !import_view_ &&
      command_enabled_locked(SpatialCommand::CreateFemale);
  if (view.page != Page::Creator) return;
  const auto source = spatial_workspace_source_locked();
  const auto work = tray.work.lock();
  tray.busy = state_.asset_busy && work && work == asset_work_.load() && tray.source == source;
  tray.can_save = command_enabled_locked(SpatialCommand::Save);
  if (tray.instance && !tray.result_source) tray.result_source = source;
  if (source != tray.result_source.value_or(tray.source)) close_spatial_workspace_locked();
}

void Document::finish_spatial_creator_locked(const std::shared_ptr<AssetWork> &work, uint64_t previous) {
  using namespace spatial_workspace;
  if (work->scene_edit != Edit::CreateHumanoid) return;
  auto &view = state_.workspace;
  auto &location = state_.workspace_location;
  const bool mounted = view && view->page == Page::Creator && view->creator.work.lock() == work;
  const bool parked = location && location->creator && location->generation == state_.generation &&
      location->active_object == previous && location->creator->source[3] == state_.edit_authority &&
      location->creator->work.lock() == work;
  if (!mounted && !parked) return;
  const auto &active = scene_.active();
  const auto instance = spatial_avatar_instance_locked(active);
  if (mounted) view->creator.instance = instance;
  if (parked && instance) {
    location->content = content_;
    location->active_object = active.id;
    location->creator->instance = instance;
    location->creator->work.reset();
  }
}

void Document::update_spatial_expressions_locked() {
  using namespace spatial_workspace;
  auto &view = *state_.workspace;
  if (view.page != Page::Expressions) return;
  auto &tray = view.expressions;
  const bool applying = tray.busy;
  const auto work = tray.work.lock();
  tray.busy = state_.asset_busy && work && work == asset_work_.load() &&
      tray.work_source == spatial_workspace_source_locked();
  if (tray.busy) return;
  const auto &preview = state_.expressions;
  if (!preview || (tray.session && tray.session != preview->session)) {
    view.page = tray.back;
    tray = {};
    if (applying) {
      view.hover.fill(-1);
      state_.workspace_release = true;
    }
    return;
  }
  tray.session = preview->session;
  tray.ready = preview->ready && preview->error.empty();
  tray.error = preview->error;
  const auto &entries = preview->entries;
  const auto *selected = entries.empty() ? nullptr : &entries.at(preview->selected);
  if (tray.selected != preview->selected) {
    tray.press.reset();
    if (tray.inspecting_bindings) tray.page = 0;
  }
  tray.selected = preview->selected;
  tray.can_show_bindings = selected && selected->morph_bindings;
  if (tray.inspecting_bindings && !tray.can_show_bindings) {
    tray.inspecting_bindings = false;
    tray.page = tray.catalog_page;
  }
  const auto count = tray.inspecting_bindings ? selected->morph_rows : entries.size();
  tray.pages = std::max(size_t(1), (count + asset_source_page_size - 1) / asset_source_page_size);
  tray.page = std::min(tray.page, tray.pages - 1);
  const auto first = tray.page * asset_source_page_size;
  tray.count = std::min(asset_source_page_size, count - first);
  for (size_t i = 0; i < tray.count; ++i) {
    const auto index = first + i;
    if (!tray.inspecting_bindings) {
      const auto &entry = entries[index];
      tray.rows[i] = {index, entry.name + (entry.weight > 0 ? " · " + std::to_string(int(std::lround(100 * entry.weight))) + "%" : ""),
                     index == preview->selected, true};
      continue;
    }
    const auto &bindings = *selected->morph_bindings;
    const auto &binding = *std::prev(std::ranges::upper_bound(bindings, index, {}, &Vrm1ExpressionMorphBinding::first_row));
    auto &target = tray.binding_targets[i];
    target = binding.targets ? binding.targets->at(index - binding.first_row) : Vrm1ExpressionShapeTarget{};
    const auto percent = std::to_string(int(std::lround(100 * binding.weight))) + "%";
    if (!target.object) {
      tray.rows[i] = {index, "Source node " + std::to_string(binding.source_node) + " / key " +
                     std::to_string(binding.source_target), false, false};
      tray.binding_details[i] = percent + " · Unavailable";
      continue;
    }
    const auto &part = scene_.object(target.object);
    const auto &name = part.deformation->morphs->targets.at(target.key).name;
    const bool editable = part.visible && !part.locked;
    tray.rows[i] = {index, name, false, editable};
    const auto &group = scene_.group(part.group).name;
    tray.binding_details[i] = percent + (editable ? " · " : " · Read only · ") + group + " / " + part.name;
  }
  if (selected) {
    tray.name = selected->name;
    tray.binary = selected->binary;
    tray.weight = selected->weight;
  }
  tray.has_weights = std::ranges::any_of(entries, [](const auto &entry) { return entry.weight > 0; });
}

void Document::open_spatial_expressions_locked() {
  using namespace spatial_workspace;
  auto &view = state_.workspace;
  const auto back = view->page;
  view->expressions = {};
  view->expressions.back = back;
  view->page = Page::Expressions;
  try { begin_expression_preview_locked(); }
  catch (...) { view->page = back; throw; }
}

void Document::follow_spatial_expression_binding_locked(Vrm1ExpressionShapeTarget target) {
  using namespace spatial_workspace;
  if (!target.object || !expression_source_matches_locked()) return;
  const auto &part = scene_.object(target.object);
  if (!part.visible || part.locked || !part.mesh_active || !part.painted || !part.deformation || !part.deformation->morphs ||
      target.key >= part.deformation->morphs->targets.size()) return;
  Transaction transaction(*this);
  discard_expression_preview_locked();
  require_object_editable_locked(target.object);
  auto &view = *state_.workspace;
  view.expressions = {};
  view.page = Page::Shapes;
  view.object_nodes = {};
  view.object_nodes.object = target.object;
  view.object_nodes.active = UINT64_MAX;
  view.graph.selected = NodeKey{target.object, false};
  if (target.object != scene_.active().id) {
    scene_.select(target.object);
    bind_locked();
  }
  state_.message.clear();
  publish_locked(true, false, false, target.key);
  transaction.commit(false);
}

void Document::open_spatial_avatar_editor_locked(SpatialCommand command, size_t pointer, const CanvasTransform &head) {
  using namespace spatial_workspace;
  const auto &view = *state_.workspace;
  Resume resume{std::make_shared<const View>(view), spatial_workspace_source_locked(),
                scene_.active().id, state_.active_texture_set, view.owner, pointer, VrParameter::None, {}, true};
  state_.panel = view.panel;
  close_spatial_workspace_locked();
  state_.workspace_resume = std::move(resume);
  const auto owner = uint32_t(pointer + 1);
  if (vrm_meta_command(command)) vrm_meta_command_locked(command, &head, owner);
  else if (vrm_view_command(command)) vrm_view_command_locked(command, &head, owner);
  else if (vrm_constraint_command(command)) vrm_constraint_command_locked(command, &head, owner);
  else if (vrm_spring_settings_command(command)) vrm_spring_settings_command_locked(command, &head, owner);
  else if (vrm_spring_structure_command(command)) vrm_spring_structure_command_locked(command, &head, owner);
}

CanvasTransform Document::spatial_workspace_panel(const SpatialFrame &frame, size_t owner) {
  const float away = owner == 0 ? -.05f : .05f;
  return {frame.hands[owner].tracked.grip.position + ob::rotate(frame.head.orientation, {away, .16f, -.16f}),
          frame.head.orientation, .67f};
}

void Document::close_spatial_workspace_locked(bool keep_import) {
  const auto &resume = state_.workspace_resume;
  if (uv_accept_pending_ && resume && resume->parameter == VrParameter::UvEdit) {
    input_.cancel();
    state_.workspace_release = true;
  }
  if (!keep_import && ((state_.workspace && owns_spatial_import_locked(*state_.workspace)) ||
      (resume && owns_spatial_import_locked(*resume->view)))) {
    // Release the live browser here. Dismiss can carry a matching request
    // into the parked tray location.
    import_view_.reset();
    state_.importing.reset();
    import_source_ = {};
  }
  state_.workspace_location.reset();
  state_.workspace_resume.reset();
  if (!state_.workspace) return;
  if (state_.workspace->sculpt_stroke && volume().in_stroke()) input_.cancel();
  if (state_.workspace->weight_paint.pointer && weight_stroking_) input_.cancel();
  if ((mounted_contact_paint_pointer_locked() || mounted_shape_pointer_locked()) &&
      !native_stroke_->accepted.load()) cancel_native_locked();
  if (state_.workspace->texture_sets.owns_face_pick) state_.texture_face_select = false;
  if (state_.workspace->page == spatial_workspace::Page::RigFit && state_.rig_fit &&
      state_.rig_fit->object == state_.workspace->fit.target &&
      state_.rig_fit->generation == state_.workspace->fit.generation) {
    state_.rig_fit.reset();
    contact_rearmed_ = {};
  }
  if (state_.workspace->page == spatial_workspace::Page::Expressions && state_.expressions &&
      state_.workspace->expressions.session == state_.expressions->session) discard_expression_preview_locked();
  state_.selection_hover = {};
  state_.workspace.reset();
  state_.workspace_release = true;
  state_.selection_pressed.fill(true);
  state_.selection_release.fill(true);
}

spatial_workspace::TrayLocation Document::capture_spatial_tray_location_locked(const spatial_workspace::View &view) const {
  using namespace spatial_workspace;
  const auto &graph = view.graph;
  const auto &history = view.history;
  const auto &nodes = view.object_nodes;
  const auto page = browsing_page(view);
  TrayLocation location{
    .page = page, .draft = view.draft, .generation = state_.generation,
    .active_object = scene_.active().id, .content = content_, .node = graph.selected,
    .node_values = std::nullopt, .node_link = std::nullopt,
    .children_of = graph.link ? graph.link->children_of : graph.children_of,
    .object_graph = {nodes.object, nodes.active, nodes.page, nodes.field, nodes.joints.inspected,
                     nodes.inspected_material, nodes.joints.scope, nodes.paint, nodes.inspection, {}, {}},
    .object_work = std::nullopt, .texture_sets = std::nullopt, .projection = std::nullopt, .tools = std::nullopt,
    .contact_paint_epoch = std::nullopt,
    .graph_page = graph.link ? graph.link->page : graph.page,
    .selection = {view.selection_tray.page, view.selection_tray.multi,
                  view.selection_tray.node_target, view.selection_tray.revealed_node},
    .history_page = history.page, .branch_page = history.branch_page, .branch = history.open_branch,
    .history_return_graph = page == Page::History ? history.return_graph : std::nullopt,
    .transform_mode = graph.transform_mode, .graph_selecting = graph.selecting,
    .show_branches = history.show_branches,
    .topology_return_to_nodes = view.topology_return_to_nodes,
    .history_follow_draft = history.draft_follow_current, .remesh = std::nullopt, .bake = std::nullopt,
    .skin = std::nullopt, .fit = std::nullopt, .procedural = std::nullopt, .creator = std::nullopt,
    .avatar = std::nullopt, .expression_apply = std::nullopt, .sculpt_creation = std::nullopt,
    .node_actions = std::nullopt, .files = std::nullopt, .recovery = std::nullopt
  };
  if (page == Page::Nodes && graph.values && spatial_node_values_current_locked(graph)) {
    location.node_values = graph.values;
    location.node_values->apply_pointer.reset();
    location.node_values->preview.reset();
  }
  if (page == Page::Nodes && graph.link && spatial_node_link_current_locked(graph))
    location.node_link = NodeLinkLocation{*graph.link, graph.page};
  if (object_nodes_page(page) && nodes.object == location.active_object && nodes.edit_busy)
    location.object_work = nodes.edit;
  if (object_nodes_page(page) && nodes.rename && nodes.rename->source == spatial_workspace_source_locked()) {
    location.object_graph.rename = nodes.rename;
    location.object_graph.rename_error = nodes.edit_error;
  }
  const bool released_paint = view.contact_paint_pointer && spatial_contact_paint_work_locked();
  if (released_paint) location.contact_paint_epoch = native_stroke_->epoch;
  if (view.page == Page::Tools) {
    const auto sculpt = view.sculpt_stroke ? std::nullopt : view.sculpt_target;
    const auto paint = !view.contact_paint_pointer || released_paint ? view.paint_target : std::nullopt;
    const auto weight_joint = view.weight_paint.object == location.active_object &&
        (!view.weight_paint.pointer || view.weight_paint.finishing) ? std::optional{state_.rig_joint} : std::nullopt;
    std::optional<ShapeBrushLocation> shape;
    const bool shape_work = spatial_shape_work_locked();
    if (view.shape_brush.object == location.active_object && (!view.shape_brush.pointer || shape_work))
      shape = ShapeBrushLocation{state_.morph_target, shape_work ? std::optional{native_stroke_->epoch} : std::nullopt};
    if (sculpt || paint || weight_joint || shape || view.tools_work)
      location.tools = ToolsLocation{state_.edit_authority, sculpt, paint, weight_joint, shape, view.tools_work};
  }
  if (view.page == Page::Projection) {
    const auto &tray = view.projection;
    const auto paint = !view.contact_paint_pointer || released_paint ? tray.paint : std::nullopt;
    if (paint) location.page = Page::Projection;
    location.projection = ProjectionLocation{spatial_workspace_source_locked(), tray.request,
                                             tray.directory_request, tray.page, paint};
  }
  if (view.page == Page::TextureSets && view.texture_sets.object == location.active_object) {
    const auto &tray = view.texture_sets;
    auto faces = tray.owns_face_pick && tray.picking && texture_face_source_matches_locked(scene_.active())
        ? std::make_shared<const std::vector<uint64_t>>(state_.texture_faces) : nullptr;
    location.texture_sets = TextureSetLocation{spatial_workspace_source_locked(), tray.active, tray.page,
        tray.return_to_materials, std::move(faces),
        tray.membership_busy ? tray.work : std::weak_ptr<const AssetWork>{}};
  }
  if (view.page == Page::Remesh && view.remesh.busy) {
    location.remesh = view.remesh;
    location.remesh->press.reset();
  }
  if (view.page == Page::Bake && view.bake.target == location.active_object && view.bake.field == state_.active_texture_set) {
    const auto &bake = view.bake;
    location.bake = BakeLocation{bake.busy ? bake.work_source : spatial_workspace_source_locked(),
        bake.field, bake.back, bake.page, bake.cages, bake.additive, bake.busy ? bake.work : std::weak_ptr<const AssetWork>{}};
  }
  if (view.page == Page::Skin && view.skin.target == location.active_object) {
    const auto &skin = view.skin;
    location.skin = SkinLocation{skin.busy ? skin.work_source : spatial_workspace_source_locked(), skin.reference,
        skin.method, skin.back, skin.page, skin.batch, skin.cleanup, skin.busy ? skin.work : std::weak_ptr<const AssetWork>{}};
  }
  if (view.page == Page::RigFit && view.fit.target == location.active_object &&
      (view.fit.finished || rig_fit_source_matches_locked())) {
    const auto &fit = view.fit;
    auto draft = fit.finished ? nullptr : state_.rig_fit;
    if (draft && draft->placing) {
      auto ready = std::make_shared<RigFitView>(*draft);
      rig_fit_selection_point(*ready, ready->before_placement);
      ready->placing = ready->pressed = ready->armed = false;
      ready->owner = 0;
      ready->before_placement.reset();
      draft = std::move(ready);
    }
    location.fit = RigFitLocation{fit.busy ? fit.work_source : spatial_workspace_source_locked(),
        fit.back, fit.page, fit.finished, std::move(draft), fit.busy ? fit.work : std::weak_ptr<const AssetWork>{}};
  }
  if (view.page == Page::Procedural && view.procedural.object == location.active_object &&
      view.procedural.source == spatial_workspace_source_locked()) {
    const auto &tray = view.procedural;
    location.procedural = ProceduralLocation{tray.source, tray.back, tray.options,
        tray.busy ? tray.work : std::weak_ptr<const AssetWork>{}, std::nullopt};
  }
  if (view.page == Page::Creator && view.creator.result_source.value_or(view.creator.source) == spatial_workspace_source_locked()) {
    auto &tray = location.creator.emplace(view.creator);
    if (tray.press && tray.press->hit == creator_slider_hit)
      humanoid_fields[tray.press->field].value(tray.controls) = tray.press->before;
    tray.press.reset();
    tray.applying.reset();
  }
  if (view.page == Page::Expressions && view.expressions.busy) {
    const auto &tray = view.expressions;
    location.expression_apply = ExpressionApplyLocation{tray.work_source, tray.back, tray.work};
  }
  const bool file_tray = view.page == Page::Files || view.page == Page::Recovery;
  if ((view.page == Page::Avatar || (file_tray && view.files.back == Page::Avatar) ||
       (location.creator && view.creator.back == Page::Avatar) ||
       (location.expression_apply && view.expressions.back == Page::Avatar)) && view.avatar.instance)
    location.avatar = AvatarLocation{view.avatar.instance, view.avatar.target, view.avatar.page, view.avatar.apply};
  if (view.page == Page::AddSculpt && view.sculpt_creation.source == spatial_workspace_source_locked()) {
    auto &creation = location.sculpt_creation.emplace(view.sculpt_creation);
    creation.press.reset();
  }
  if (view.page == Page::NodeActions && view.node_actions.source == spatial_workspace_source_locked()) {
    const auto &actions = view.node_actions;
    location.node_actions = NodeActionsLocation{actions.target, actions.selection, actions.source, actions.work,
        actions.rename, actions.rename ? actions.error : std::string{}};
  }
  if (file_tray) {
    const auto &files = view.files;
    const bool current = spatial_import_current_locked(view);
    if (current || files.mode == FileMode::Export || view.page == Page::Recovery)
      location.files = FilesLocation{spatial_workspace_source_locked(), current ? import_view_ : nullptr,
          files.work, files.export_work, files.imported_object, files.page, files.format, files.back, files.mode,
          files.creating_project, files.saving_project};
  }
  if (view.page == Page::Recovery) {
    const auto &recovery = view.recovery;
    location.recovery = RecoveryLocation{spatial_workspace_source_locked(), recovery.catalog, recovery.page,
                                         recovery.selected, recovery.work};
  }
  return location;
}

void Document::dismiss_spatial_workspace_locked() {
  auto location = capture_spatial_tray_location_locked(*state_.workspace);
  close_spatial_workspace_locked();
  if (location.texture_sets && location.texture_sets->owned_faces) state_.texture_faces.clear();
  state_.workspace_location = std::move(location);
}

void Document::finish_spatial_object_edit_locked(const std::shared_ptr<AssetWork> &work, uint64_t object,
                                                 uint64_t authority) {
  auto &location = state_.workspace_location;
  if (location && location->object_work && location->generation == state_.generation &&
      location->active_object == object && location->object_graph.object == object &&
      object == scene_.active().id && location->object_work->source[3] == authority &&
      location->object_work->work.lock() == work) {
    location->content = content_;
    location->object_work.reset();
  }
}

void Document::finish_spatial_expression_apply_locked(const std::shared_ptr<AssetWork> &work, uint64_t object,
                                                      uint64_t authority) {
  auto &location = state_.workspace_location;
  if (location && location->expression_apply && location->generation == state_.generation &&
      location->active_object == object && scene_.active().id == object &&
      location->expression_apply->source[3] == authority && location->expression_apply->work.lock() == work) {
    location->content = content_;
    location->expression_apply->work.reset();
  }
}

void Document::finish_spatial_avatar_apply_locked(const std::shared_ptr<AssetWork> &work, uint64_t object,
                                                  uint64_t authority) {
  auto &location = state_.workspace_location;
  if (location && location->avatar && location->avatar->apply && location->generation == state_.generation &&
      location->active_object == object && scene_.active().id == object &&
      location->avatar->apply->source[3] == authority && location->avatar->apply->work.lock() == work) {
    location->content = content_;
    location->avatar->apply->work.reset();
  }
}

void Document::finish_spatial_tools_work_locked(const std::shared_ptr<AssetWork> &work, uint64_t object,
                                                uint64_t authority) {
  if (scene_.active().id != object || state_.edit_authority != authority) return;
  if (auto &view = state_.workspace; view && view->tools_work && view->tools_work->work.lock() == work)
    retarget_spatial_paint_locked(view->paint_target);
  auto &location = state_.workspace_location;
  if (location && location->tools && location->generation == state_.generation && location->active_object == object &&
      location->tools->authority == authority && location->tools->work && location->tools->work->work.lock() == work) {
    location->content = content_;
    retarget_spatial_paint_locked(location->tools->paint);
    location->tools->work.reset();
  }
}

void Document::finish_spatial_texture_sets_locked(const std::shared_ptr<AssetWork> &work, uint64_t object,
                                                  uint64_t authority) {
  using spatial_workspace::Page;
  auto &view = state_.workspace;
  if (view && view->page == Page::TextureSets && view->texture_sets.return_to_materials &&
      view->texture_sets.work.lock() == work) {
    state_.texture_face_select = false;
    view->page = Page::Materials;
    view->object_nodes.active = UINT64_MAX;
    view->hover.fill(-1);
    state_.workspace_release = true;
  }
  auto &location = state_.workspace_location;
  if (location && location->texture_sets && location->active_object == object && scene_.active().id == object &&
      location->generation == state_.generation && location->texture_sets->source[3] == authority &&
      location->texture_sets->work.lock() == work) {
    location->page = location->texture_sets->return_to_materials ? Page::Materials : Page::TextureSets;
    location->object_graph.active = UINT64_MAX;
    location->content = content_;
    if (location->page == Page::Materials || !texture_face_source_matches_locked(scene_.active()))
      location->texture_sets.reset();
    else location->texture_sets->work.reset();
  }
}

void Document::restore_spatial_tray_location_locked(spatial_workspace::View &view) {
  using namespace spatial_workspace;
  auto location = std::exchange(state_.workspace_location, std::nullopt);
  if (!location || location->generation != state_.generation || location->draft != view.draft) return;
  view.page = location->page;
  if (spatial_contact_paint_location_locked(*location))
    view.contact_paint_pointer = native_stroke_->spatial_owner - 1;
  if (view.page == Page::TextureSets &&
      (location->active_object != scene_.active().id || location->content != content_)) view.page = Page::Tools;
  view.topology_return_to_nodes = location->topology_return_to_nodes;
  auto &selection = view.selection_tray;
  selection.page = location->selection.page;
  selection.multi = location->selection.multi;
  selection.node_target = std::move(location->selection.node_target);
  selection.revealed_node = std::move(location->selection.revealed_node);
  if (const auto &tools = location->tools; tools && location->active_object == scene_.active().id &&
      location->content == content_ && tools->authority == state_.edit_authority) {
    view.sculpt_target = tools->sculpt;
    view.paint_target = tools->paint;
    if (state_.weights.enabled && tools->weight_joint == state_.rig_joint)
      view.weight_paint.object = location->active_object;
    if (const auto &shape = tools->shape; shape && state_.shape_sculpt && shape->key == state_.morph_target &&
        (!native_stroke_ || (spatial_shape_work_locked() && shape->stroke_epoch == native_stroke_->epoch)))
      view.shape_brush.object = location->active_object;
    if (const auto &work = tools->work; work && state_.asset_busy &&
        work->source == spatial_workspace_source_locked() && work->work.lock() == asset_work_.load())
      view.tools_work = work;
  }
  if (location->content == content_) {
    view.history.page = location->history_page;
    view.history.draft = view.draft;
    view.history.draft_follow_current = location->history_follow_draft;
    view.history.branch_page = location->branch_page;
    view.history.show_branches = location->show_branches;
    view.history.open_branch = location->branch;
  }
  restore_spatial_graph_location_locked(view.graph, *location);
  if (view.page == Page::Nodes && location->node_values && view.graph.selected == location->node_values->node &&
      location->node_values->source == spatial_workspace_source_locked())
    view.graph.values = std::move(location->node_values);
  if (view.page == Page::Nodes && location->node_link) {
    view.graph.link = std::move(location->node_link->link);
    if (spatial_node_link_current_locked(view.graph)) {
      view.graph.page = location->node_link->destination_page;
      view.graph.children_of.reset();
    } else view.graph.link.reset();
  }
  if (auto &tray = location->remesh; tray && location->active_object == scene_.active().id) {
    const auto source = spatial_workspace_source_locked();
    // Completing a Functions job advances the revision captured at Apply.
    const bool accepted = tray->result == location->active_object && location->content == content_ &&
        tray->source[3] == source[3];
    if (accepted || tray->source == source) {
      view.page = Page::Remesh;
      view.remesh = std::move(*tray);
      if (accepted) view.remesh.source = source;
    }
  }
  if (const auto &bake = location->bake; bake && location->active_object == scene_.active().id &&
      location->content == content_ && bake->field == state_.active_texture_set && bake->source[3] == state_.edit_authority) {
    view.page = Page::Bake;
    view.bake.target = location->active_object;
    view.bake.field = bake->field;
    view.bake.back = bake->back;
    view.bake.page = bake->page;
    view.bake.cages = bake->cages;
    view.bake.additive = bake->additive;
    view.bake.work = bake->work;
    view.bake.work_source = bake->source;
  }
  if (const auto &skin = location->skin; skin && location->active_object == scene_.active().id &&
      location->content == content_ && skin->source[3] == state_.edit_authority) {
    view.page = Page::Skin;
    view.skin.target = location->active_object;
    view.skin.reference = skin->reference;
    view.skin.method = skin->method;
    view.skin.back = skin->back;
    view.skin.page = skin->page;
    view.skin.batch = skin->batch;
    view.skin.cleanup = skin->cleanup;
    view.skin.work = skin->work;
    view.skin.work_source = skin->source;
  }
  if (const auto &fit = location->fit; fit && !state_.rig_fit && location->active_object == scene_.active().id &&
      location->content == content_ && fit->source[3] == state_.edit_authority && object_editable_locked(location->active_object) &&
      (fit->finished || (fit->draft && fit->source == spatial_workspace_source_locked()))) {
    view.page = Page::RigFit;
    view.fit.target = location->active_object;
    view.fit.generation = location->generation;
    view.fit.back = fit->back;
    view.fit.page = fit->page;
    view.fit.finished = fit->finished;
    view.fit.work = fit->work;
    view.fit.work_source = fit->source;
    state_.rig_fit = fit->draft;
  }
  if (const auto &procedural = location->procedural; procedural && location->active_object == scene_.active().id &&
      location->content == content_ && procedural->source[3] == state_.edit_authority &&
      object_editable_locked(location->active_object)) {
    const auto source = spatial_workspace_source_locked();
    if (procedural->result || procedural->source == source) {
      view.page = procedural->result.value_or(Page::Procedural);
      view.procedural.source = source;
      view.procedural.object = location->active_object;
      view.procedural.back = procedural->back;
      view.procedural.options = procedural->options;
      view.procedural.work = procedural->work;
    }
  }
  if (auto &creator = location->creator; creator && location->active_object == scene_.active().id &&
      location->content == content_ && creator->source[3] == state_.edit_authority) {
    const auto source = spatial_workspace_source_locked();
    if ((!creator->instance && creator->source == source) ||
        (creator->instance && creator->instance == spatial_avatar_instance_locked(scene_.active()))) {
      view.page = Page::Creator;
      view.creator = std::move(*creator);
      if (view.creator.instance) view.creator.result_source = source;
    }
  }
  if (location->avatar && location->content == content_ && (view.page == Page::Creator || !location->creator) &&
      ((!location->expression_apply && !location->avatar->apply) || location->active_object == scene_.active().id)) {
    const auto &avatar = *location->avatar;
    view.avatar.instance = avatar.instance;
    view.avatar.target = avatar.target;
    view.avatar.page = avatar.page;
    if (avatar.apply && state_.asset_busy && !avatar.apply->work.expired() &&
        avatar.apply->source == spatial_workspace_source_locked() && avatar.apply->work.lock() == asset_work_.load())
      view.avatar.apply = avatar.apply;
    if (view.page != Page::Creator) view.page = Page::Avatar;
  }
  if (auto &creation = location->sculpt_creation; creation && creation->source == spatial_workspace_source_locked()) {
    view.page = Page::AddSculpt;
    view.sculpt_creation = std::move(*creation);
  }
  if (auto &actions = location->node_actions; actions && actions->source == spatial_workspace_source_locked()) {
    view.page = Page::NodeActions;
    view.node_actions.target = actions->target;
    view.node_actions.selection = std::move(actions->selection);
    view.node_actions.source = actions->source;
    view.node_actions.work = std::move(actions->work);
    view.node_actions.rename = std::move(actions->rename);
    view.node_actions.error = std::move(actions->rename_error);
  }
  if (auto &files = location->files; files && !import_view_ && files->source == spatial_workspace_source_locked() &&
      (files->browser ? files->browser->request == import_request_.load()
                      : files->mode == FileMode::Export || location->recovery)) {
    view.page = Page::Files;
    view.files.page = files->page;
    view.files.back = files->back;
    view.files.mode = files->mode;
    view.files.imported_object = files->imported_object;
    view.files.format = files->format;
    view.files.export_work = std::move(files->export_work);
    if (state_.asset_busy && files->work.lock() == asset_work_.load()) {
      view.files.creating_project = files->creating_project;
      view.files.saving_project = files->saving_project;
    }
    view.files.work = std::move(files->work);
    if (files->browser) {
      view.files.request = files->browser->request;
      import_view_ = std::move(files->browser);
      import_source_ = {state_.generation, state_.revision, scene_.active().id, state_.edit_authority};
    }
  }
  if (const auto &recovery = location->recovery; recovery && recovery->source == spatial_workspace_source_locked()) {
    view.page = Page::Recovery;
    view.recovery.catalog = recovery->catalog;
    view.recovery.page = recovery->page;
    view.recovery.selected = recovery->selected;
    view.recovery.work = recovery->work;
  }
  if (const auto &saved = location->projection; saved && location->active_object == scene_.active().id) {
    if (saved->source == spatial_workspace_source_locked() &&
        saved->request == (state_.projection ? state_.projection->request : 0)) {
      view.page = Page::Projection;
      view.projection.request = saved->request;
      view.projection.directory_request = saved->directory_request;
      view.projection.page = saved->page;
    }
    if (view.page == Page::Projection && location->content == content_ && saved->source[3] == state_.edit_authority &&
        (!native_stroke_ || view.contact_paint_pointer))
      view.projection.paint = saved->paint;
  }
  if (location->page == Page::History) view.history.return_graph = location->history_return_graph;
  if (object_nodes_page(view.page) ||
      (view.history.return_graph && object_nodes_page(view.history.return_graph->page)) ||
      (view.page == Page::Bake && view.bake.back == Page::Materials) ||
      (view.page == Page::Skin && view.skin.back == Page::Joints) ||
      (view.page == Page::RigFit && view.fit.back == Page::Joints) ||
      (view.page == Page::Procedural && view.procedural.back == Page::Layers)) {
    if (location->active_object != scene_.active().id) {
      if (view.page == Page::History) view.history.return_graph.reset();
      else view.page = Page::Nodes;
      return;
    }
    auto &saved = location->object_graph;
    auto &nodes = view.object_nodes;
    nodes.object = saved.object;
    // A different scene can reuse layer, field, or joint indices. Rebuild
    // browsing from the live target when the accepted content changed.
    if (location->content == content_) {
      nodes.active = saved.active;
      nodes.page = saved.page;
      nodes.field = saved.field;
      nodes.paint = saved.paint;
      nodes.inspected_material = saved.inspected_material;
      nodes.inspection = saved.inspection;
      nodes.joints.inspected = saved.inspected_joint;
      nodes.joints.scope = saved.joint_scope;
      if (saved.rename && saved.rename->page == view.page && saved.rename->source == spatial_workspace_source_locked()) {
        nodes.rename = std::move(saved.rename);
        nodes.edit_error = std::move(saved.rename_error);
      }
      if (location->object_work && location->object_work->source == spatial_workspace_source_locked())
        nodes.edit = *location->object_work;
    }
  }
  const bool texture_result = view.page == Page::TextureSets;
  const auto source = spatial_workspace_source_locked();
  if (const auto &apply = location->expression_apply; apply && state_.asset_busy &&
      location->active_object == scene_.active().id && apply->source == source &&
      !apply->work.expired() && apply->work.lock() == asset_work_.load()) {
    view.page = Page::Expressions;
    view.expressions.back = apply->back;
    view.expressions.work_source = apply->source;
    view.expressions.work = apply->work;
  }
  if (const auto &saved = location->texture_sets; saved && location->active_object == scene_.active().id &&
      ((texture_result && saved->source[3] == source[3]) ||
       (saved->source == source && saved->field == state_.active_texture_set)) &&
      (!saved->owned_faces || (!state_.texture_face_select && texture_face_source_matches_locked(scene_.active())))) {
    auto &tray = view.texture_sets;
    view.page = Page::TextureSets;
    if (!texture_result) {
      tray.object = location->active_object;
      tray.active = saved->field;
      tray.page = saved->page;
      tray.return_to_materials = saved->return_to_materials;
      tray.work_source = saved->source;
      tray.work = saved->work;
    }
    if (saved->owned_faces) {
      state_.texture_faces = *saved->owned_faces;
      state_.texture_face_select = true;
      state_.selection_mode = state_.object_grab_mode = false;
      texture_face_pressed_.fill(true);
      tray.owns_face_pick = true;
    }
  }
}

bool Document::spatial_workspace_resume_target_locked() const {
  const auto &resume = state_.workspace_resume;
  const auto &object = scene_.active();
  return resume && resume->object == object.id &&
      resume->field == (object.texture_sets ? object.texture_sets->active() : 0) &&
      resume->view->draft == spatial_workspace_draft_locked() &&
      (resume->view->page != spatial_workspace::Page::Files || owns_spatial_import_locked(*resume->view));
}

bool Document::spatial_workspace_owns_work_locked(const std::shared_ptr<AssetWork> &work) const {
  const auto &resume = state_.workspace_resume;
  return work && spatial_workspace_resume_target_locked() && resume->work.lock() == work &&
      resume->source == spatial_workspace_source_locked();
}

bool Document::park_spatial_avatar_apply_locked() {
  const auto &resume = state_.workspace_resume;
  if (!resume || !resume->avatar_apply || !spatial_workspace_resume_target_locked() ||
      resume->source != spatial_workspace_source_locked()) return false;
  auto location = capture_spatial_tray_location_locked(*resume->view);
  if (!location.avatar) return false;
  location.avatar->apply = spatial_workspace::AvatarApplyWork{resume->source, resume->work};
  close_spatial_workspace_locked();
  state_.workspace_location = std::move(location);
  state_.workspace_release = true;
  input_.cancel();
  return true;
}

void Document::advance_spatial_workspace_resume_locked() {
  auto &resume = state_.workspace_resume;
  const auto current = spatial_workspace_source_locked();
  if (spatial_workspace_resume_target_locked() && resume->source[0] == current[0] &&
      resume->source[3] == current[3]) resume->source = current;
  else close_spatial_workspace_locked();
}

void Document::spatial_workspace_control_locked(VrControlEvent event) {
  auto &resume = state_.workspace_resume;
  const bool from_tray = spatial_workspace_resume_target_locked() && resume->parameter == event.parameter &&
      resume->source == spatial_workspace_source_locked();
  const auto previous_work = from_tray ? asset_work_.load() : nullptr;
  control_event_locked(event);
  if (!from_tray || !resume) return;
  // Only a control event from the captured modal can move the return point
  // to a new preview revision or attach the worker queued by its Apply.
  advance_spatial_workspace_resume_locked();
  if (const auto work = asset_work_.load(); resume && work != previous_work) resume->work = work;
}

bool Document::resume_spatial_workspace_locked(const SpatialFrame &frame) {
  auto &resume = state_.workspace_resume;
  if (!resume) return false;
  const bool uv_progress = spatial_uv_work_locked() && !state_.workspace;
  const bool parked = resume->uv_parked;
  bool object_node_work = false, avatar_work = false;
  if (!uv_progress) {
    if (control_before_) return false;
    if (state_.workspace) {
      // The completed transfer has already updated the live tray.
      resume.reset();
      return false;
    }
    const auto work = asset_work_.load();
    object_node_work = object_nodes_page(resume->view->page) && state_.asset_busy &&
        work && work->accepted_scene && spatial_workspace_owns_work_locked(work);
    avatar_work = resume->avatar_apply && state_.asset_busy && spatial_workspace_owns_work_locked(work);
    if (!object_node_work && !avatar_work && !spatial_workspace_ready_locked(owns_spatial_import_locked(*resume->view)))
      return false;
  }
  std::optional<size_t> owner;
  if (parked) {
    for (size_t i = 0; i < frame.hands.size(); ++i)
      if (tray_chord(frame.hands[i], state_.hands[i]) && !frame.hands[i].undo && !frame.hands[i].redo) {
        owner = i;
        break;
      }
  } else if (std::ranges::all_of(frame.hands, [&](const auto &hand) {
    return (uv_progress && !tracked_hand(hand)) || neutral(hand);
  })) owner = resume->owner;
  if (owner) {
    auto &view = state_.workspace.emplace(*resume->view);
    view.owner = *owner;
    view.panel = spatial_workspace_panel(frame, view.owner);
    view.hover.fill(-1);
    for (size_t i = 0; i < frame.hands.size(); ++i)
      view.ready[i] = !parked && tracked_controller(frame.hands[i]);
    if (parked) {
      resume->owner = resume->pointer = *owner;
      resume->uv_parked = false;
      state_.workspace_release = true;
    }
    if (object_node_work) view.object_nodes.edit = {resume->source, resume->work};
    if (avatar_work) view.avatar.apply = spatial_workspace::AvatarApplyWork{resume->source, resume->work};
    // Keep the UV resume record so a failed transfer can restore its draft.
    if (!uv_progress) resume.reset();
    input_.cancel();
  }
  // The modal owns this frame, including the release that restores the tray.
  state_.hands = frame.hands;
  publish_locked(false, false);
  return true;
}

bool Document::process_spatial_workspace_locked(const SpatialFrame &frame) {
  using namespace spatial_workspace;
  const bool valid = frame.focused && frame.head_valid && ob::finite(frame.head) &&
      std::isfinite(frame.time) && frame.time >= 0;
  if (!valid) {
    cancel_mounted_topology_gesture_locked();
    close_spatial_workspace_locked();
    return false;
  }
  auto &resume = state_.workspace_resume;
  const bool accepted_uv = uv_accept_pending_ && resume && resume->parameter == VrParameter::UvEdit;
  if (accepted_uv && !resume->uv_parked && !tracked_controller(frame.hands[resume->owner]) &&
      park_spatial_uv_work_locked()) {
    state_.hands = frame.hands;
    publish_locked(false, false);
    return true;
  }
  if (accepted_uv && !resume->uv_parked && !tracked_controller(frame.hands[resume->pointer]))
    resume->pointer = resume->owner;
  if (resume && resume->avatar_apply &&
      (!tracked_controller(frame.hands[resume->owner]) || !tracked_controller(frame.hands[resume->pointer])) &&
      park_spatial_avatar_apply_locked()) {
    state_.hands = frame.hands;
    publish_locked(false, false);
    return true;
  }
  if (resume && ((!resume->uv_parked && (!tracked_controller(frame.hands[resume->owner]) ||
      (!accepted_uv && !tracked_controller(frame.hands[resume->pointer])))) ||
      !spatial_workspace_resume_target_locked() || resume->source != spatial_workspace_source_locked())) {
    const bool avatar_editor = resume->avatar_editor;
    // The UV editor keeps its draft during an accepted transfer. Other
    // accepted controls release their draft when they queue the worker.
    const bool cancel_control = !desktop_ && !uv_accept_pending_ && control_before_ &&
        state_.controls.parameter == resume->parameter && control_source_.generation == resume->source[0] &&
        control_source_.object == resume->object && control_source_.edit_authority == resume->source[3];
    std::optional<TrayLocation> location;
    if (cancel_control && resume->view->page == Page::Procedural && spatial_workspace_resume_target_locked() &&
        resume->source == spatial_workspace_source_locked()) {
      location = capture_spatial_tray_location_locked(*resume->view);
      if (!location->procedural) location.reset();
    } else if (object_nodes_page(resume->view->page) && !control_before_ && state_.asset_busy) {
      const auto work = asset_work_.load();
      if (work && work->accepted_scene && spatial_workspace_owns_work_locked(work)) {
        location = capture_spatial_tray_location_locked(*resume->view);
        location->object_work = ObjectNodeWork{resume->source, resume->work};
      }
    }
    close_spatial_workspace_locked();
    if (cancel_control || location) {
      if (cancel_control) finish_control_locked(false);
      if (location) state_.workspace_location = std::move(location);
      input_.cancel();
      state_.workspace_release = true;
      state_.hands = frame.hands;
      publish_locked(false, false);
      return true;
    }
    if (avatar_editor && (state_.vrm_authoring() || state_.expressions)) {
      state_.workspace_release = true;
      state_.hands = frame.hands;
      if (state_.expressions) end_expression_preview_locked(false);
      else { discard_vrm_authoring_locked(); publish_locked(false, false); }
      return true;
    }
  }
  const auto release_neutral_input = [&] {
    // Stale buttons from a lost hand cannot block the tracked controller.
    // Keep that hand's input disarmed until its own release is seen.
    if (!std::ranges::all_of(frame.hands, [](const auto &hand) { return !tracked_hand(hand) || neutral(hand); }))
      return false;
    state_.workspace_release = false;
    for (size_t i = 0; i < frame.hands.size(); ++i) {
      const auto &hand = frame.hands[i];
      const bool tracked = tracked_hand(hand);
      if (state_.workspace) state_.workspace->ready[i] = tracked_controller(hand);
      state_.selection_pressed[i] = state_.selection_release[i] = !tracked;
      texture_face_pressed_[i] = !tracked;
      SpatialSample released;
      released.id = uint32_t(i + 1);
      released.sequence = frame.sequence;
      released.time = frame.time;
      released.focused = true;
      released.tracked = tracked;
      released.kind = hand.kind;
      input_.update(released);
    }
    return true;
  };
  auto &view = state_.workspace;
  const auto asset = state_.asset_busy ? asset_work_.load() : nullptr;
  const auto draft = spatial_workspace_draft_locked();
  const bool pending_cut = asset && asset->scene_edit == Edit::PlaneCut && state_.cut && state_.cut->committing &&
      cut_source_matches(cut_source_, state_, scene_.active().id) && object_editable_locked(cut_source_.object);
  const bool pending_topology = state_.asset_busy &&
      (pending_cut || (state_.polygon && state_.polygon->committing && polygon_source_.revision == state_.revision &&
        polygon_source_matches_locked()) ||
       (state_.retopology && state_.retopology->committing && retopology_source_matches_locked()));
  const auto owns_source_work = [&](const auto &tray) {
    return asset && tray.work.lock() == asset && tray.source == spatial_workspace_source_locked();
  };
  const auto owns_bake = [&](const BakeTray &tray) {
    return asset && tray.work.lock() == asset && tray.work_source == spatial_workspace_source_locked() &&
        tray.target == scene_.active().id && tray.field == state_.active_texture_set;
  };
  const auto owns_skin = [&](const SkinTray &tray) {
    return asset && tray.work.lock() == asset && tray.work_source == spatial_workspace_source_locked() &&
        tray.target == scene_.active().id;
  };
  const auto owns_fit = [&](const RigFitTray &tray) {
    return asset && tray.work.lock() == asset && tray.work_source == spatial_workspace_source_locked() &&
        tray.target == scene_.active().id;
  };
  const auto owns_procedural = [&](const ProceduralTray &tray) {
    return asset && tray.work.lock() == asset && tray.source == spatial_workspace_source_locked() &&
        tray.object == scene_.active().id;
  };
  const bool mounted_recovery = view && view->page == Page::Recovery && state_.recovery_busy &&
      (!state_.asset_busy || (asset && view->recovery.work.lock() == asset));
  if (view && !tracked_controller(frame.hands[view->owner])) {
    const bool resumable = view->draft == draft && !resume &&
        ((view->page == Page::Functions && pending_topology) ||
         (view->page == Page::Tools &&
          ((view->tools_work && owns_source_work(*view->tools_work)) || spatial_shape_work_locked())) ||
         (view->page == Page::Remesh && owns_source_work(view->remesh)) ||
         (view->page == Page::Bake && owns_bake(view->bake)) ||
         (view->page == Page::Skin && owns_skin(view->skin)) ||
         (view->page == Page::RigFit && (owns_fit(view->fit) || rig_fit_source_matches_locked())) ||
         (view->page == Page::Procedural && owns_procedural(view->procedural)) ||
         mounted_contact_paint_pointer_locked() ||
         (view->page == Page::Creator && owns_source_work(view->creator)) ||
         (view->page == Page::AddSculpt && owns_source_work(view->sculpt_creation)) ||
         (view->page == Page::NodeActions && owns_source_work(view->node_actions)) ||
         (view->page == Page::Expressions && view->expressions.busy) ||
         (view->page == Page::Avatar && view->avatar.busy) ||
         (view->page == Page::TextureSets && view->texture_sets.object == scene_.active().id &&
          view->texture_sets.membership_busy) ||
         (object_nodes_page(view->page) && view->object_nodes.object == scene_.active().id &&
          owns_source_work(view->object_nodes.edit)) ||
         (view->page == Page::Recovery &&
          (mounted_recovery || spatial_workspace_ready_locked(owns_spatial_import_locked(*view)))) ||
         (view->page == Page::Files &&
          ((spatial_import_current_locked(*view) &&
            ((asset && view->files.work.lock() == asset) || spatial_workspace_ready_locked(true))) ||
           (view->files.mode == FileMode::Export && owns_spatial_import_locked(*view) &&
            spatial_workspace_ready_locked(true)))) ||
         spatial_workspace_ready_locked());
    cancel_mounted_topology_gesture_locked();
    if (resumable) dismiss_spatial_workspace_locked();
    else close_spatial_workspace_locked();
    state_.hands = frame.hands;
    publish_locked(false, false);
    return true;
  }
  if (state_.workspace_release) {
    if (view) view->panel = spatial_workspace_panel(frame, view->owner);
    release_neutral_input();
    state_.hands = frame.hands;
    publish_locked(false, false);
    return true;
  }
  if (uv_accept_pending_ && !resume) {
    const auto work = asset_work_.load();
    if (work && work->mounted_uv) {
      state_.hands = frame.hands;
      publish_locked(false, false);
      return true;
    }
  }
  if (resume && resume->avatar_editor && !resume->avatar_apply && state_.asset_busy &&
      spatial_workspace_owns_work_locked(asset_work_.load())) {
    state_.hands = frame.hands;
    publish_locked(false, false);
    return true;
  }
  if (resume_spatial_workspace_locked(frame)) return true;
  const bool uv_work = spatial_uv_work_locked();
  const bool pending_weights = spatial_weight_work_locked();
  const bool pending_paint = spatial_contact_paint_work_locked();
  const bool mounted_paint_save = view && view->page == Page::Functions && pending_paint;
  const bool preparing_mounted_polygon = view && view->topology_return_to_nodes && state_.polygon &&
      !state_.polygon->surface && state_.polygon->busy;
  const bool mounted_retopology_setup = view && view->draft.kind == Draft::Retopology && state_.retopology &&
      !state_.retopology->source && retopology_source_matches_locked();
  const auto mounted_paint = mounted_contact_paint_pointer_locked();
  const auto mounted_shape = mounted_shape_pointer_locked();
  const auto mounted_native = mounted_shape ? mounted_shape : mounted_paint;
  const bool mounted_asset_update = view && state_.asset_busy &&
      ((view->page == Page::Tools && view->tools_work && owns_source_work(*view->tools_work)) ||
       (view->page == Page::TextureSets && view->texture_sets.available && view->texture_sets.object == scene_.active().id) ||
       (object_nodes_page(view->page) && view->object_nodes.object == scene_.active().id) ||
       (view->page == Page::Bake && owns_bake(view->bake)) ||
       (view->page == Page::Skin && owns_skin(view->skin)) ||
       (view->page == Page::RigFit && owns_fit(view->fit)) ||
       (view->page == Page::Expressions && view->expressions.busy) ||
       (view->page == Page::Avatar && view->avatar.busy) ||
       (view->page == Page::Remesh && owns_source_work(view->remesh)) ||
       (view->page == Page::Procedural && owns_procedural(view->procedural)) ||
       (view->page == Page::Functions && view->cut_committing && pending_cut) ||
       (view->functions_work && (uv_work || pending_weights || pending_topology)) ||
       (view->page == Page::Creator && owns_source_work(view->creator)) ||
       (view->page == Page::NodeActions && owns_source_work(view->node_actions)) ||
       (view->page == Page::AddSculpt && owns_source_work(view->sculpt_creation)) ||
       (owns_spatial_import_locked(*view) && !view->files.work.expired() && view->files.work.lock() == asset_work_.load()));
  const bool mounted_fit = view && view->page == Page::RigFit && !state_.asset_busy && rig_fit_source_matches_locked();
  const bool mounted_expression = view && view->page == Page::Expressions && expression_source_matches_locked();
  const bool mounted_sculpt = view && view->sculpt_stroke && volume().in_stroke();
  const bool mounted_weight = view && view->weight_paint.pointer && weight_stroking_;
  if (view && !mounted_sculpt) view->sculpt_stroke.reset();
  if (view && !mounted_weight) view->weight_paint.pointer.reset();
  if (view && (view->draft != draft ||
      (!mounted_fit && !mounted_expression && !mounted_asset_update && !mounted_recovery && !mounted_native &&
       !mounted_paint_save && !mounted_weight && !preparing_mounted_polygon && !mounted_sculpt &&
       !mounted_retopology_setup && !spatial_workspace_ready_locked(owns_spatial_import_locked(*view))))) {
    cancel_mounted_topology_gesture_locked();
    close_spatial_workspace_locked();
    state_.hands = frame.hands;
    publish_locked(false, false);
    return true;
  }
  const bool opening = !view;
  if (opening) {
    const auto &location = state_.workspace_location;
    // Recover a parked Apply only while the same draft is publishing.
    const bool reopen_topology = pending_topology && location && location->page == Page::Functions &&
        location->draft == draft && location->generation == state_.generation &&
        location->active_object == scene_.active().id && location->content == content_;
    const bool reopen_remesh = location && location->remesh &&
        location->draft == draft && location->active_object == scene_.active().id &&
        owns_source_work(*location->remesh);
    const bool reopen_bake = asset && location && location->bake && location->draft == draft &&
        location->active_object == scene_.active().id && location->bake->field == state_.active_texture_set &&
        location->bake->source == spatial_workspace_source_locked() && location->bake->work.lock() == asset;
    const bool reopen_skin = asset && location && location->skin && location->draft == draft &&
        location->active_object == scene_.active().id && location->skin->source == spatial_workspace_source_locked() &&
        location->skin->work.lock() == asset;
    const bool reopen_fit = asset && location && location->fit && location->draft == draft &&
        location->active_object == scene_.active().id && location->fit->source == spatial_workspace_source_locked() &&
        location->fit->work.lock() == asset;
    const bool reopen_procedural = asset && location && location->procedural && location->draft == draft &&
        location->active_object == scene_.active().id && location->procedural->source == spatial_workspace_source_locked() &&
        location->procedural->work.lock() == asset;
    const bool reopen_creator = location && location->creator && location->draft == draft &&
        location->active_object == scene_.active().id && owns_source_work(*location->creator);
    const bool reopen_sculpt_creation = location && location->sculpt_creation && location->draft == draft &&
        owns_source_work(*location->sculpt_creation);
    const bool reopen_node_actions = location && location->node_actions && location->draft == draft &&
        owns_source_work(*location->node_actions);
    const bool reopen_object_edit = location && location->object_work && location->draft == draft &&
        location->active_object == scene_.active().id && owns_source_work(*location->object_work);
    const bool reopen_tools_work = location && location->tools && location->tools->work &&
        location->draft == draft && location->active_object == scene_.active().id &&
        owns_source_work(*location->tools->work);
    const bool reopen_shape_work = location && location->draft == draft && location->page == Page::Tools &&
        location->generation == state_.generation && location->active_object == scene_.active().id &&
        location->content == content_ && location->tools && location->tools->authority == state_.edit_authority &&
        location->tools->shape && location->tools->shape->key == state_.morph_target &&
        spatial_shape_work_locked() && location->tools->shape->stroke_epoch == native_stroke_->epoch;
    const bool reopen_paint_work = location && location->draft == draft &&
        spatial_contact_paint_location_locked(*location);
    const bool reopen_expression_apply = location && location->expression_apply && location->draft == draft &&
        location->active_object == scene_.active().id && owns_source_work(*location->expression_apply);
    const bool reopen_avatar_apply = location && location->avatar && location->avatar->apply && location->draft == draft &&
        location->active_object == scene_.active().id && owns_source_work(*location->avatar->apply);
    const bool reopen_texture_sets = location && location->texture_sets && location->draft == draft &&
        location->active_object == scene_.active().id && location->texture_sets->field == state_.active_texture_set &&
        owns_source_work(*location->texture_sets);
    const bool reopen_import = location && location->files && location->files->browser &&
        location->draft == draft && !import_view_ &&
        location->files->browser->request == import_request_.load() && owns_source_work(*location->files);
    const bool reopen_recovery = location && location->recovery && location->draft == draft && !import_view_ &&
        state_.recovery_busy && location->recovery->source == spatial_workspace_source_locked() &&
        (!state_.asset_busy || owns_source_work(*location->recovery));
    if (!pending_weights && !pending_paint && !reopen_topology && !reopen_remesh && !reopen_bake && !reopen_skin &&
        !reopen_fit && !reopen_procedural && !reopen_creator && !reopen_sculpt_creation && !reopen_node_actions &&
        !reopen_object_edit && !reopen_tools_work && !reopen_shape_work && !reopen_expression_apply &&
        !reopen_avatar_apply && !reopen_texture_sets &&
        !reopen_import && !reopen_recovery && !spatial_workspace_ready_locked())
      return false;
    const bool root = input_.menu_open() && input_.menu_page() == 0 && !control_before_;
    std::optional<size_t> owner;
    for (size_t i = 0; i < frame.hands.size(); ++i) {
      const auto &hand = frame.hands[i], &old = state_.hands[i];
      if (!tracked_controller(hand) || !tracked_controller(old)) continue;
      if (!input_.menu_open() && tray_chord(hand, old)) owner = i;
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
    view->draft = draft;
    restore_spatial_tray_location_locked(*view);
    if ((view->draft.kind == Draft::Cut && view->page != Page::History) ||
        (pending_weights && !reopen_tools_work) || (pending_paint && !reopen_paint_work))
      view->page = Page::Functions;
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
  const auto other = size_t(1) - driver;
  const auto &recipient = frame.hands[other];
  if (!opening && tray_chord(recipient, state_.hands[other]) && !recipient.undo && !recipient.redo &&
      tray_buttons_released(hand) && std::ranges::all_of(state_.hands, tray_buttons_released) &&
      !input_.menu_open() && !view->graph.move && !view->graph.drag && !view->cut_placing &&
      !(mounted_fit && state_.rig_fit->placing) &&
      (!action_active_locked() || (mounted_native && native_stroke_->accepted.load()))) {
    // Keep the live tray and its source leases. Both hands have to release
    // the mount chord before either can select something at its new position.
    if (uv_work) resume->owner = resume->pointer = other;
    view->owner = other;
    view->panel = spatial_workspace_panel(frame, other);
    view->hover.fill(-1);
    view->ready.fill(false);
    state_.selection_hover = {};
    state_.workspace_release = true;
    state_.hands = frame.hands;
    publish_locked(false, false);
    return true;
  }
  const auto history_shortcut = opening ? std::nullopt : history_button(frame, state_.hands);
  view->panel = spatial_workspace_panel(frame, driver);
  if (mounted_fit && state_.rig_fit->placing && (!dismiss || state_.rig_fit->owner == driver + 1))
    return process_rig_fit_spatial_locked(frame);
  int action = -1;
  size_t pointer_owner = 0;
  std::optional<size_t> selection_pointer;
  std::optional<size_t> sculpt_pointer;
  std::optional<size_t> weight_pointer;
  std::optional<size_t> face_pointer;
  std::optional<size_t> topology_pointer;
  std::optional<size_t> paint_pointer;
  std::optional<size_t> shape_pointer;
  const bool polygon_tools = view->page == Page::Tools && view->draft.kind == Draft::Polygon &&
      state_.polygon && state_.polygon->surface && !state_.polygon->busy;
  // Retopology has an ordered gesture queue. A new press can follow a
  // release even while the worker is still projecting the previous sample.
  const bool retopology_tools = view->page == Page::Tools && view->draft.kind == Draft::Retopology &&
      state_.retopology && state_.retopology->source;
  bool place_cut = false;
  const bool sculpt_tools = view->page == Page::Tools && view->sculpt_target && view->sculpt_available;
  const bool weight_tools = view->page == Page::Tools && view->weight_paint.object && view->weight_paint.available;
  const bool shape_tools = view->page == Page::Tools && view->shape_brush.object && view->shape_brush.available;
  const bool texture_tools = view->page == Page::Tools && view->paint_target;
  const auto arm_paint = [&] {
    const auto &active = scene_.active();
    const auto field = active_texture_set(active);
    view->paint_target = PaintBrushTarget{active.id, field.id, field.painted->active_layer()};
  };
  const auto arm_sculpt = [&] {
    view->sculpt_target = SculptBrushTarget{scene_.active().id,
        volume().sculpt_settings().mask_edit ? std::nullopt : std::optional{volume().active_layer()}};
  };
  const bool paint_tools = (texture_tools && view->paint_available) ||
      (view->page == Page::Projection && view->projection.paint);
  const auto tracked_aim = [&](size_t i) {
    const auto &hand = frame.hands[i];
    return tracked_controller(hand) && hand.tracked.aimValid && ob::finite(hand.tracked.aim);
  };
  std::array<std::optional<PanelRayHit>, 2> targets;
  std::array<bool, 2> selection_query{};
  state_.selection_hover = {};
  const bool graph_selection = node_scene_selection(*view);
  const bool mounted_selection = !opening &&
      ((view->page == Page::Selection && state_.selection_mode) || graph_selection) && spatial_workspace_ready_locked();
  for (size_t i = 0; i < frame.hands.size(); ++i) {
    const auto &pointer = frame.hands[i];
    auto &target = targets[i];
    target = tracked_controller(pointer) && pointer.tracked.aimValid
        ? panel_ray(view->panel, pointer.tracked.aim) : std::nullopt;
    view->hover[i] = target ? hit(*view, target->u, target->v) : -1;
    if (target && view->hover[i] < 0) {
      if (const auto *keyboard = workspace_keyboard(*view)) {
        const auto key = detail::spatial_text_hit(target->u, target->v);
        if (key && keyboard->enabled(*key, false)) view->hover[i] = workspace_key_first + *key;
      }
    }
    if (view->graph.drag && view->hover[i] != close_hit) view->hover[i] = -1;
    if (mounted_selection && !target && tracked_aim(i) && !pointer.joystick)
      selection_query[i] = update_object_selection_hover_locked(frame, i);
    if (!tracked_controller(pointer)) view->ready[i] = false;
    else if (!target && (sculpt_tools || paint_tools || shape_tools || (weight_tools && view->weight_paint.can_start)) &&
        !view->brush_slider_press && view->ready[i] && tracked_aim(i) &&
        state_.hands[i].tracked.aimValid && state_.hands[i].tracked.trigger <= .02f &&
        pointer.tracked.trigger > .02f && !pointer.joystick && pointer.tracked.squeeze <= .55f) {
      view->ready[i] = false;
      auto &brush = sculpt_tools ? sculpt_pointer : weight_tools ? weight_pointer : shape_tools ? shape_pointer : paint_pointer;
      if (!brush) brush = i;
    }
    else if (pointer.tracked.trigger <= .25f) view->ready[i] = true;
    else if (pointer.tracked.trigger > .55f && view->ready[i]) {
      view->ready[i] = false;
      if (!target && view->cut_placing == i && tracked_aim(i) && !pointer.joystick)
        place_cut = true;
      else if (!target && view->page == Page::TextureSets && state_.texture_face_select && !pointer.joystick &&
          pointer.tracked.aimValid && !face_pointer) face_pointer = i;
      else if (!target && (polygon_tools || retopology_tools) && !topology_pointer && tracked_aim(i) &&
          !pointer.joystick && pointer.tracked.squeeze <= .55f) topology_pointer = i;
      else if (selection_query[i] && (!graph_selection || state_.selection_hover[i]) && !selection_pointer)
        selection_pointer = i;
      else if (action < 0) {
        action = view->hover[i];
        pointer_owner = i;
      }
    }
  }
  state_.hands = frame.hands;
  auto before = published_.load();
  const auto polygon_ray = [&](size_t owner, PolygonAction edit) {
    const auto &aim = frame.hands[owner].tracked.aim;
    const auto direction = ob::rotate(aim.orientation, {0, 0, -1});
    polygon_pointer_locked({aim.position.x, aim.position.y, aim.position.z},
        {direction.x, direction.y, direction.z}, edit, true, false, uint32_t(owner + 1));
  };
  const auto retopology_tip = [&](size_t owner) {
    const auto &tracked = frame.hands[owner].tracked;
    const auto canvas = ob::compose(state_.canvas, state_.retopology->transform);
    const auto &p = tracked.grip.position;
    Brush sample;
    sample.from = sample.to = world_to_model(canvas, {p.x, p.y, p.z});
    sample.pressure = tracked.trigger;
    stamp_action_locked(sample);
  };
  const auto scene_gesture_cancelled = [&](size_t owner) {
    const auto &pointer = frame.hands[owner];
    return !tracked_aim(owner) || targets[owner] || !std::isfinite(pointer.tracked.trigger) ||
        pointer.tracked.squeeze > .55f || pointer.joystick;
  };
  const auto brush_sample = [&](size_t owner, bool weights) {
    const auto object = scene_.active().id;
    const auto placement = weights && scene_.has_affine_placement(object)
        ? weight_held_delta_locked() : object_world_transform_locked(object);
    const auto canvas = ob::compose(state_.canvas, placement);
    const auto &hand = frame.hands[owner];
    const auto &grip = hand.tracked.grip;
    const auto normal = ob::rotate(ob::conjugate(canvas.orientation), ob::rotate(grip.orientation, {0, 0, 1}));
    const float pressure = std::clamp(hand.tracked.trigger, 0.f, 1.f);
    input_.radius = state_.radius / canvas.scale;
    input_.edit_allowed = true;
    input_.retopology = input_.cutting = input_.polygon_editing = false;
    input_.painting = weights;
    input_.sculpt_mask_edit = !weights && volume().sculpt_settings().mask_edit;
    input_.update({.id = uint32_t(owner + 1), .sequence = frame.sequence, .time = frame.time,
                   .tip = world_to_model(canvas, {grip.position.x, grip.position.y, grip.position.z}),
                   .normal = {normal.x, normal.y, normal.z}, .pressure = pressure,
                   .trigger = pressure > .02f, .tracked = true, .focused = true, .kind = hand.kind});
  };
  const auto select_joint = [&](uint32_t joint) {
    if (view->object_nodes.editable) select_rig_joint_locked(joint);
    else view->object_nodes.joints.inspected = joint;
  };
  const auto toggle_selection = [&] {
    return view->selection_tray.multi || std::ranges::any_of(frame.hands, [](const auto &pointer) {
      return tracked_controller(pointer) && pointer.tracked.squeeze > .55f;
    });
  };
  const auto select_material = [&](uint64_t object, uint32_t set) {
    TextureSetEdit edit;
    edit.action = TextureSetAction::Select;
    edit.set = set;
    queue_texture_set_locked(std::move(edit), {state_.generation, state_.revision, object, state_.edit_authority});
  };
  if (dismiss || action == close_hit) {
    cancel_mounted_topology_gesture_locked();
    if (!park_spatial_uv_work_locked()) dismiss_spatial_workspace_locked();
    publish_locked(false, false);
    return true;
  }
  bool confirmed_editor = false;
  if (view->graph.editor_press) {
    const auto press = *view->graph.editor_press;
    const auto &pointer = frame.hands[press.pointer];
    const bool current = view->page == Page::Nodes && !press.key.group && view->graph.selected == press.key &&
        press.source == spatial_workspace_source_locked() && tracked_aim(press.pointer) &&
        std::isfinite(pointer.tracked.trigger) && !pointer.joystick && spatial_workspace_ready_locked();
    const bool released = pointer.tracked.trigger <= .25f;
    if (!current || released) view->graph.editor_press.reset();
    if (!current || !released || view->hover[press.pointer] != press.hit) {
      publish_locked(false, false);
      return true;
    }
    // The confirmed shortcut grants editing authority to the captured card.
    activate_spatial_object_locked(press.key.id);
    if (scene_.active().id != press.key.id || !object_editable_locked(press.key.id)) {
      publish_locked(false, false);
      return true;
    }
    before = published_.load();
    action = press.hit;
    pointer_owner = press.pointer;
    confirmed_editor = true;
  } else if (view->page == Page::Nodes && node_editor_tile(view->graph, action)) {
    if (view->graph.selected && spatial_workspace_ready_locked())
      view->graph.editor_press = NodeGraph::EditorPress{spatial_workspace_source_locked(),
          *view->graph.selected, pointer_owner, action};
    publish_locked(false, false);
    return true;
  }
  if (history_shortcut && action < 0 && workspace_history_available(*view)) {
    const auto &graph = view->graph;
    const bool native_held = mounted_native && !native_stroke_->accepted.load();
    const bool topology_held = mounted_polygon_drag_locked() || mounted_retopology_pointer_locked();
    const bool held = native_held || topology_held || mounted_sculpt || mounted_weight || graph.move || graph.drag;
    if (held && *history_shortcut == SpatialCommand::Undo) {
      if (native_held) cancel_native_locked();
      else if (topology_held) cancel_mounted_topology_gesture_locked();
      else if (mounted_sculpt || mounted_weight) input_.cancel();
      view->sculpt_stroke.reset();
      view->weight_paint.pointer.reset();
      view->graph.move.reset();
      view->graph.drag.reset();
      for (size_t i = 0; i < frame.hands.size(); ++i)
        view->ready[i] = tracked_controller(frame.hands[i]) && frame.hands[i].tracked.trigger <= .02f;
      publish_locked();
      return true;
    }
    // Let a pointer release finish its panel action before accepting a
    // document shortcut. A set of held buttons cannot repeat after a busy
    // worker completes, since every frame above updates the hand latches.
    const bool triggers_released = std::ranges::all_of(frame.hands, [](const auto &hand) {
      return hand.tracked.trigger <= .02f && !hand.joystick;
    });
    if (!held && triggers_released && spatial_workspace_ready_locked() && command_enabled_locked(*history_shortcut)) {
      command_locked(*history_shortcut);
      if (before == published_.load()) publish_locked(false, false);
      return true;
    }
  }
  if (mounted_sculpt) {
    const auto stroke = *view->sculpt_stroke;
    if (!sculpt_tools || scene_gesture_cancelled(stroke.pointer) ||
        stroke.generation != state_.generation || stroke.object != scene_.active().id ||
        stroke.edit_authority != state_.edit_authority) {
      input_.cancel();
      view->ready[stroke.pointer] = false;
    } else brush_sample(stroke.pointer, false);
    if (!volume().in_stroke()) view->sculpt_stroke.reset();
    publish_locked();
    return true;
  }
  if (mounted_weight) {
    auto &weight_paint = view->weight_paint;
    const auto owner = *weight_paint.pointer;
    if (!weight_tools || scene_gesture_cancelled(owner) ||
        weight_source_.generation != state_.generation || weight_source_.revision != state_.revision ||
        weight_source_.object != scene_.active().id || weight_source_.edit_authority != state_.edit_authority) {
      input_.cancel();
      view->ready[owner] = false;
    } else brush_sample(owner, true);
    if (!weight_stroking_) weight_paint.pointer.reset();
    publish_locked();
    return true;
  }
  if (sculpt_tools || (weight_tools && view->weight_paint.can_start)) {
    // Arm released hands through the ordinary brush input pipeline. A panel
    // press is never passed through while it is still held.
    for (size_t i = 0; i < frame.hands.size(); ++i)
      if (tracked_aim(i) && neutral(frame.hands[i])) brush_sample(i, weight_tools);
    if (action < 0 && sculpt_pointer) {
      brush_sample(*sculpt_pointer, false);
      if (volume().in_stroke())
        view->sculpt_stroke = View::SculptStroke{*sculpt_pointer, state_.generation, scene_.active().id, state_.edit_authority};
      publish_locked();
      return true;
    }
    if (action < 0 && weight_pointer) {
      auto &pointer = view->weight_paint.pointer;
      pointer = weight_pointer;
      brush_sample(*pointer, true);
      if (!weight_stroking_) pointer.reset();
      publish_locked();
      return true;
    }
  }
  if (mounted_native) {
    const auto pointer = *mounted_native;
    const auto &controller = frame.hands[pointer];
    if (native_stroke_->accepted.load()) {
      if (action == (mounted_shape ? shape_brush_cancel_hit : contact_paint_cancel_hit)) cancel_native_locked();
      else if (action == (mounted_shape ? shape_brush_save_hit : contact_paint_save_hit)) file_locked(false);
    } else if ((mounted_shape ? !shape_tools || native_stroke_->shape_target != state_.morph_target : !paint_tools) ||
               scene_gesture_cancelled(pointer)) {
      cancel_native_locked();
      view->ready[pointer] = false;
    } else if (controller.tracked.trigger <= .02f) end_native_locked(true);
    else {
      try {
        if (mounted_shape) sample_shape_ray_locked(frame, pointer);
        else sample_contact_paint_locked(frame, pointer);
      }
      catch (...) { cancel_native_locked(); throw; }
    }
  }
  else if (mounted_polygon_drag_locked()) {
    const auto owner = size_t(polygon_owner_ - 1);
    if (scene_gesture_cancelled(owner)) cancel_action_locked();
    else polygon_ray(owner, frame.hands[owner].tracked.trigger <= .25f ? PolygonAction::EndDrag : PolygonAction::Drag);
  }
  else if (const auto owner = mounted_retopology_pointer_locked()) {
    if (scene_gesture_cancelled(*owner)) cancel_action_locked();
    else if (frame.hands[*owner].tracked.trigger <= .25f) end_action_locked();
    else retopology_tip(*owner);
  }
  else if (action < 0 && topology_pointer && !opening) {
    if (polygon_tools) {
      polygon_ray(*topology_pointer, state_.polygon_controls.move_mode ? PolygonAction::BeginDrag : PolygonAction::Pick);
    } else {
      begin_action_locked();
      view->retopology_pointer = topology_pointer;
      retopology_tip(*topology_pointer);
    }
  }
  else if (view->page == Page::Shapes && view->object_nodes.weight_drag) {
    auto &nodes = view->object_nodes;
    const auto drag = *nodes.weight_drag;
    const auto &pointer = frame.hands[drag.pointer];
    const auto &target = targets[drag.pointer];
    if (!tracked_aim(drag.pointer) || drag.source != spatial_workspace_source_locked() ||
        drag.target != nodes.active || nodes.object != scene_.active().id || !nodes.controls[0].enabled) {
      nodes.weight_drag.reset();
    } else {
      const bool over = target && view->hover[drag.pointer] == first_slot;
      const auto value = over ? shape_weight_at(target->u) : drag.before;
      if (pointer.tracked.trigger <= .25f) {
        nodes.weight_drag.reset();
        if (value != drag.before)
          queue_shape_weight_locked(drag.target, value, {drag.source[0], drag.source[1], nodes.object, drag.source[3]});
      } else {
        if (value != nodes.weight_drag->value) state_.error.clear();
        nodes.weight_drag->value = value;
      }
    }
  }
  else if (view->page == Page::Expressions && view->expressions.press) {
    auto &tray = view->expressions;
    const auto press = *tray.press;
    const auto &pointer = frame.hands[press.pointer];
    const auto &target = targets[press.pointer];
    const bool over = view->hover[press.pointer] == press.hit;
    if (!tracked_aim(press.pointer) || !state_.expressions || state_.expressions->session != tray.session ||
        press.selected != tray.selected)
      tray.press.reset();
    else {
      if (press.hit == expression_weight_hit && !tray.binary && over)
        tray.press->weight = expression_weight_at(target->u);
      if (pointer.tracked.trigger <= .25f) {
        const auto weight = tray.press->weight;
        tray.press.reset();
        if (over) {
          const auto &preview = *state_.expressions;
          if (press.hit == expression_apply_hit && tray.ready && tray.has_weights)
            end_expression_preview_locked(true, tray.session);
          else if (press.hit == expression_reset_hit) expression_command_locked(SpatialCommand::ExpressionReset);
          else if (press.hit == expression_weight_hit)
            configure_expression_preview_locked(tray.selected, weight, tray.session, {});
          else if (press.row < tray.count && tray.inspecting_bindings) {
            if (tray.binding_targets[press.row] == press.binding) follow_spatial_expression_binding_locked(press.binding);
          } else if (press.row < tray.count) {
            const auto index = size_t(tray.rows[press.row].object);
            configure_expression_preview_locked(index, preview.entries[index].weight, tray.session, {});
          }
        }
      }
    }
  }
  else if (view->cut_placing) {
    const auto hand = *view->cut_placing;
    if (!tracked_aim(hand) || action >= 0 || place_cut)
      view->cut_placing.reset();
    if (place_cut && action < 0 && command_enabled_locked(SpatialCommand::CutHand))
      cut_from_hand_locked(uint32_t(hand + 1));
  }
  else if (view->cut_press) {
    const auto press = *view->cut_press;
    const auto &pointer = frame.hands[press.pointer];
    if (!tracked_aim(press.pointer) || !state_.cut || press.request != state_.cut->request)
      view->cut_press.reset();
    else if (pointer.tracked.trigger <= .25f) {
      view->cut_press.reset();
      if (view->hover[press.pointer] == press.hit && command_enabled_locked(SpatialCommand::CutApply))
        end_cut_locked(true);
    }
  }
  else if (const auto *name = workspace_name_keyboard(*view)) {
    constexpr int use_hit = workspace_key_first + detail::spatial_text_use_key;
    const auto key = [&](int hit, size_t pointer) {
      if (view->page == Page::NodeActions) spatial_node_manage_locked(hit, pointer);
      else spatial_object_node_name_locked(hit);
    };
    if (view->name_use_pointer) {
      const auto pointer = *view->name_use_pointer;
      const auto &hand = frame.hands[pointer];
      if (!tracked_aim(pointer) || hand.joystick || !std::isfinite(hand.tracked.trigger))
        view->name_use_pointer.reset();
      else if (hand.tracked.trigger <= .25f) {
        view->name_use_pointer.reset();
        if (view->hover[pointer] == use_hit) key(use_hit, pointer);
      }
    } else if (action >= workspace_key_first) {
      if (action == use_hit && !name->entering_scalar) view->name_use_pointer = pointer_owner;
      else key(action, pointer_owner);
    }
  }
  else if (view->page == Page::NodeActions && view->node_actions.review &&
      !tracked_controller(frame.hands[view->node_actions.pointer])) {
    view->node_actions.review.reset();
    view->node_actions.confirm_pointer.reset();
    view->node_actions.error.clear();
  }
  else if (view->page == Page::NodeActions && view->node_actions.confirm_pointer) {
    auto &actions = view->node_actions;
    const auto pointer = *actions.confirm_pointer;
    const auto &hand = frame.hands[pointer];
    if (!tracked_aim(pointer) || hand.joystick || !std::isfinite(hand.tracked.trigger)) actions.confirm_pointer.reset();
    else if (hand.tracked.trigger <= .25f) {
      actions.confirm_pointer.reset();
      if (view->hover[pointer] == node_actions_confirm_hit)
        spatial_node_manage_locked(node_actions_confirm_hit, pointer, true);
    }
  }
  else if (view->page == Page::Files && view->files.save_as && !view->files.saving_project &&
           (view->files.save_as->destination.empty() ||
            !tracked_controller(frame.hands[view->files.save_as->pointer]))) {
    auto &files = view->files;
    if (!tracked_controller(frame.hands[files.save_as->pointer])) {
      files.save_as.reset();
      files.press.reset();
    } else if (action >= workspace_key_first) edit_spatial_output_name_locked(action - workspace_key_first);
  }
  else if (view->object_nodes.delete_review &&
      !tracked_controller(frame.hands[view->object_nodes.delete_review->target.pointer])) {
    view->object_nodes.delete_review.reset();
    view->object_nodes.press.reset();
  }
  else if (view->graph.values) {
    if (!opening) edit_spatial_node_values_locked(frame, action, pointer_owner);
  }
  else if (view->graph.move) spatial_node_move_locked(frame, targets[view->graph.move->pointer]);
  else if (view->graph.drag) spatial_node_drag_locked(frame);
  else if (view->graph.card_press) spatial_node_card_locked(frame);
  else if (view->document_press) {
    const auto press = *view->document_press;
    if (view->page != press.page || !tracked_aim(press.pointer) || press.source != spatial_workspace_source_locked() ||
        !view->document_enabled[press.control]) view->document_press.reset();
    else if (frame.hands[press.pointer].tracked.trigger <= .25f) {
      view->document_press.reset();
      const auto command = node_document_commands[press.control];
      if (view->hover[press.pointer] == node_document_first + int(press.control) && command_enabled_locked(command))
        command_locked(command);
    }
  }
  else if (view->page == Page::AddSculpt && view->sculpt_creation.press) {
    auto &creation = view->sculpt_creation;
    const auto press = *creation.press;
    const auto &pointer = frame.hands[press.pointer];
    if (!tracked_aim(press.pointer) || pointer.joystick || !std::isfinite(pointer.tracked.trigger) ||
        creation.source != spatial_workspace_source_locked()) creation.press.reset();
    else if (pointer.tracked.trigger <= .25f) {
      creation.press.reset();
      if (view->hover[press.pointer] == press.hit) add_spatial_sculpt_locked(press.hit == sculpt_sphere_hit);
    }
  }
  else if (view->procedural.applying) {
    auto &tray = view->procedural;
    const auto &staged = *tray.applying;
    const auto pointer = staged.pointer;
    if (!tracked_aim(pointer) || !std::isfinite(frame.hands[pointer].tracked.trigger) || frame.hands[pointer].joystick ||
        view->page != Page::Procedural || !tray.can_apply || staged.source != spatial_workspace_source_locked() ||
        staged.object != scene_.active().id) tray.applying.reset();
    else if (frame.hands[pointer].tracked.trigger <= .25f) {
      auto options = std::move(tray.applying->options);
      tray.applying.reset();
      if (view->hover[pointer] == procedural_apply_hit) apply_spatial_procedural_locked(std::move(options));
    }
  }
  else if (view->remesh.press) {
    auto &tray = view->remesh;
    const auto press = *tray.press;
    const auto &pointer = frame.hands[press.pointer];
    const auto &target = targets[press.pointer];
    const bool released = pointer.tracked.trigger <= .25f;
    if (!tracked_controller(pointer) || !pointer.tracked.aimValid || view->page != Page::Remesh ||
        !tray.available || tray.busy || press.source != spatial_workspace_source_locked()) tray.press.reset();
    else if (target && view->hover[press.pointer] == press.hit) {
      if (press.hit == remesh_slider_hit) {
        const auto value = tray.dimension.scalar_at(remesh_slider_fraction(target->u));
        if (released) tray.dimension.value[0] = value;
        else tray.press->value = value;
      }
      if (released) {
        tray.press.reset();
        if (press.hit == remesh_apply_hit) apply_spatial_remesh_locked();
      }
    } else if (released) tray.press.reset();
  }
  else if (view->brush_slider_press) {
    const auto press = *view->brush_slider_press;
    const auto &pointer = frame.hands[press.pointer];
    const auto &target = targets[press.pointer];
    const auto &slider = view->brush_sliders[press.index];
    const bool released = pointer.tracked.trigger <= .25f;
    if (!tracked_controller(pointer) || !pointer.tracked.aimValid || view->page != Page::Tools ||
        press.source != spatial_workspace_source_locked() || press.index >= view->brush_slider_count ||
        !slider.enabled || slider.control.parameter != press.parameter || slider.control.value[0] != press.before) {
      view->brush_slider_press.reset();
    } else if (target && view->hover[press.pointer] == brush_slider_first + int(press.index)) {
      const auto fraction = brush_slider_fraction(press.index, target->u);
      if (!released) view->brush_slider_press->fraction = fraction;
      else {
        const auto value = slider.control.scalar_at(fraction);
        view->brush_slider_press.reset();
        if (value != press.before) {
          if (press.parameter == VrParameter::SculptMaskStrength) {
            auto settings = volume().sculpt_settings();
            settings.mask_strength = value;
            sculpt_settings_locked(settings, {press.source[0], press.source[1], scene_.active().id, press.source[3]});
          } else {
            Transaction transaction(*this);
            set_brush_scalar_locked(press.parameter, value);
            publish_locked(false, false);
            transaction.commit(false);
          }
        }
      }
    } else if (released) view->brush_slider_press.reset();
  }
  else if (view->selection_tray.press) {
    auto &tray = view->selection_tray;
    const auto press = *tray.press;
    const auto &pointer = frame.hands[press.pointer];
    if (!tracked_aim(press.pointer) || view->page != press.page ||
        press.source != spatial_workspace_source_locked() || (!press.hit && !selection_query[press.pointer]))
      tray.press.reset();
    else if (pointer.tracked.trigger <= .25f) {
      tray.press.reset();
      const auto on_target = view->hover[press.pointer] == press.hit;
      if (!press.hit) {
        const auto id = state_.selection_hover[press.pointer];
        if (id == press.target.id && (id || !press.toggle)) {
          const auto mode = press.toggle ? ObjectSelection::Toggle : ObjectSelection::Replace;
          select_objects_locked(id ? std::span{&id, 1} : std::span<const uint64_t>{}, mode, {}, graph_selection);
          tray.revealed_node.reset();
          tray.node_target.reset();
          if (!graph_selection && !state_.selected_objects.empty())
            tray.node_target = SelectionTray::NodeTarget{spatial_workspace_source_locked(), {scene_.active().id, false}};
        }
      } else if (press.hit == first_slot + SelectIsolate) {
        const auto isolated = state_.isolate_held ? state_.held_object : 0;
        const auto target = isolated ? isolated : scene_.active().id;
        if (on_target && press.target.id == target && (isolated || object_editable_locked(target))) {
          Transaction transaction(*this);
          invalidate_object_authority_locked();
          if (isolated) state_.held_object = 0;
          else {
            state_.held_object = target;
            state_.isolate_held = true;
            state_.selection_mode = false;
            state_.selection_hover = {};
          }
          publish_locked(false, false);
          transaction.commit(false);
        }
      } else if (on_target) {
        const auto at = selection_hit_row(*press.hit);
        if (at < tray.count && press.target == NodeKey{tray.rows[at].id, tray.rows[at].group}) {
          if (*press.hit >= selection_first_inspect) {
            focus_spatial_graph_node_locked(press.target);
            tray.node_target.reset();
            state_.selection_hover = {};
            view->page = Page::Nodes;
          } else if (*press.hit >= selection_first_disclosure) toggle_hierarchy_group_locked(press.target.id);
          else {
            const auto mode = press.toggle ? ObjectSelection::Toggle : ObjectSelection::Replace;
            const bool removing = press.toggle && tray.rows[at].selected;
            if (press.target.group) select_group_locked(press.target.id, mode);
            else select_objects_locked(std::span{&press.target.id, 1}, mode);
            tray.revealed_node.reset();
            tray.node_target.reset();
            if (!removing || !state_.selected_objects.empty())
              tray.node_target = SelectionTray::NodeTarget{spatial_workspace_source_locked(),
                  removing ? NodeKey{scene_.active().id, false} : press.target};
          }
        }
      }
    }
  }
  else if (action < 0 && selection_pointer) {
    const auto pointer = *selection_pointer;
    view->selection_tray.press = SelectionPress{spatial_workspace_source_locked(),
        {state_.selection_hover[pointer], false}, pointer, std::nullopt, graph_selection || toggle_selection(), view->page};
  }
  else if (view->creator.applying) {
    auto &tray = view->creator;
    const auto &staged = *tray.applying;
    const auto &hand = frame.hands[staged.pointer];
    if (!tracked_aim(staged.pointer) || !std::isfinite(hand.tracked.trigger) || hand.joystick ||
        view->page != Page::Creator || !tray.available || tray.instance ||
        staged.source != spatial_workspace_source_locked() || staged.object != scene_.active().id ||
        staged.controls != tray.controls || staged.name != tray.name) tray.applying.reset();
    else if (hand.tracked.trigger <= .25f) {
      auto press = std::move(*tray.applying);
      tray.applying.reset();
      if (view->hover[press.pointer] == creator_apply_hit) {
        const auto work = std::make_shared<AssetWork>();
        tray.work = work;
        tray.error.clear();
        try {
          queue_create_avatar_locked(std::move(press.controls), std::move(press.name), true,
              {press.source[0], press.source[1], press.object, press.source[3]}, work);
        } catch (const std::exception &error) {
          auto &failed = state_.workspace->creator;
          failed.work.reset();
          failed.error = error.what();
        }
      }
    }
  }
  else if (view->creator.press) {
    auto &tray = view->creator;
    const auto press = *tray.press;
    const auto &pointer = frame.hands[press.pointer];
    const auto &target = targets[press.pointer];
    const bool tracked = tracked_aim(press.pointer) && std::isfinite(pointer.tracked.trigger);
    const bool released = pointer.tracked.trigger <= .25f;
    if (press.hit == creator_slider_hit) {
      if (tracked && target && creator_slider_tile.contains(target->u, target->v)) {
        const auto &field = humanoid_fields[press.field];
        adjust_creator_field(tray, std::lerp(field.minimum, field.maximum,
            (target->u - creator_slider_tile.x) / creator_slider_tile.width));
        if (released && field.value(tray.controls) != press.before) tray.preset.reset();
      } else if (!tracked || released) {
        humanoid_fields[press.field].value(tray.controls) = press.before;
      }
    } else if (tracked && released && view->hover[press.pointer] == press.hit) {
      tray.field = press.field;
    }
    if (!tracked || released) tray.press.reset();
  }
  else if (view->bake.command_press) {
    auto &tray = view->bake;
    const auto &staged = *tray.command_press;
    const bool baking = staged.slot == bake_apply_slot;
    const bool current = tracked_aim(staged.pointer) && view->page == Page::Bake && !tray.busy &&
        staged.source == spatial_workspace_source_locked() && staged.target == scene_.active().id &&
        staged.field == state_.active_texture_set && tray.controls[staged.slot].enabled &&
        (!baking || (staged.settings == state_.bake_settings &&
            std::ranges::equal(staged.donors, detail::current_bake_donors(state_))));
    if (!current) tray.command_press.reset();
    else if (frame.hands[staged.pointer].tracked.trigger <= .25f) {
      auto press = std::move(*tray.command_press);
      tray.command_press.reset();
      if (view->hover[press.pointer] == first_slot + int(press.slot)) {
        auto work = std::make_shared<AssetWork>();
        tray.work = work;
        tray.work_source = press.source;
        const AssetSource recipient{press.source[0], press.source[1], press.target, press.source[3]};
        if (baking) queue_bake_locked(press.donors, press.settings, recipient, std::move(work));
        else queue_clear_bake_locked(recipient, std::move(work));
      }
    }
  }
  else if (view->bake.press) {
    auto &tray = view->bake;
    const auto press = *tray.press;
    const auto &pointer = frame.hands[press.pointer];
    if (!tracked_controller(pointer) || !pointer.tracked.aimValid || tray.busy || view->page != Page::Bake ||
        press.target != tray.target || press.field != tray.field || press.cages != tray.cages ||
        press.source != spatial_workspace_source_locked()) tray.press.reset();
    else if (pointer.tracked.trigger <= .25f) {
      tray.press.reset();
      if (view->hover[press.pointer] == bake_first_row + int(press.row) && press.row < tray.count &&
          tray.rows[press.row].object == press.object && tray.rows[press.row].enabled) {
        Transaction transaction(*this);
        if (press.cages) {
          state_.bake_settings.cage_object = press.object;
          state_.bake_settings.corresponding_topology = false;
        } else {
          std::vector<uint64_t> donors;
          if (tray.additive) {
            std::ranges::copy_if(detail::current_bake_donors(state_), std::back_inserter(donors),
                                 [&](uint64_t id) { return bake_source_eligible_locked(id); });
            const auto found = std::ranges::find(donors, press.object);
            if (found == donors.end()) donors.push_back(press.object);
            else if (donors.size() > 1) donors.erase(found);
          } else donors.push_back(press.object);
          state_.bake_source = donors.front();
          if (donors.size() > 1) {
            state_.bake_donors = std::move(donors);
            state_.bake_settings.corresponding_topology = false;
          } else state_.bake_donors.clear();
        }
        publish_locked(false, false);
        transaction.commit(false);
      }
    }
  }
  else if (view->skin.command_press) {
    auto &tray = view->skin;
    const auto &staged = *tray.command_press;
    const auto &hand = frame.hands[staged.pointer];
    if (!tracked_aim(staged.pointer) || !std::isfinite(hand.tracked.trigger) || hand.joystick ||
        view->page != Page::Skin || !tray.controls[skin_run_slot].enabled || tray.cleanup != staged.cleanup ||
        staged.target != scene_.active().id || staged.source != spatial_workspace_source_locked() ||
        (!staged.cleanup && (tray.batch != staged.batch || (staged.batch && staged.targets != state_.selected_objects))) ||
        staged.options != current_skin_options_locked(staged.cleanup)) tray.command_press.reset();
    else if (hand.tracked.trigger <= .25f) {
      auto press = std::move(*tray.command_press);
      tray.command_press.reset();
      if (view->hover[press.pointer] == first_slot + int(skin_run_slot)) {
        auto work = std::make_shared<AssetWork>();
        tray.work = work;
        tray.work_source = press.source;
        const AssetSource recipient{press.source[0], press.source[1], press.target, press.source[3]};
        if (press.cleanup) queue_skin_cleanup_locked(press.options.limits, recipient, std::move(work));
        else queue_bind_skin_locked(std::move(press.options), recipient, press.batch, std::move(press.targets), std::move(work));
      }
    }
  }
  else if (view->skin.press) {
    auto &tray = view->skin;
    const auto press = *tray.press;
    const auto &pointer = frame.hands[press.pointer];
    if (!tracked_controller(pointer) || !pointer.tracked.aimValid || tray.busy || view->page != Page::Skin ||
        press.target != tray.target || press.method != tray.method ||
        press.source != spatial_workspace_source_locked()) tray.press.reset();
    else if (pointer.tracked.trigger <= .25f) {
      tray.press.reset();
      if (view->hover[press.pointer] == skin_first_row + int(press.row) && press.row < tray.count &&
          tray.rows[press.row].object == press.reference && tray.rows[press.row].enabled) {
        Transaction transaction(*this);
        state_.skin_options.reference = press.reference;
        publish_locked(false, false);
        transaction.commit(false);
      }
    }
  }
  else if (view->fit.apply_press) {
    auto &fit = view->fit;
    const auto &press = *fit.apply_press;
    const auto &hand = frame.hands[press.pointer];
    if (!tracked_aim(press.pointer) || !std::isfinite(hand.tracked.trigger) || hand.joystick ||
        !mounted_fit || !fit.can_apply || press.source != spatial_workspace_source_locked() ||
        press.draft != state_.rig_fit) fit.apply_press.reset();
    else if (hand.tracked.trigger <= .25f) {
      const auto confirm = view->hover[press.pointer] == fit_apply_hit;
      fit.apply_press.reset();
      if (confirm) {
        auto work = std::make_shared<AssetWork>();
        fit.work = work;
        fit.work_source = spatial_workspace_source_locked();
        accept_rig_fit_locked(std::move(work));
      }
    }
  }
  else if (view->fit.press) {
    auto &tray = view->fit;
    const auto press = *tray.press;
    const auto &pointer = frame.hands[press.pointer];
    if (!tracked_controller(pointer) || !pointer.tracked.aimValid || !mounted_fit ||
        press.settings != tray.settings || press.source != spatial_workspace_source_locked()) tray.press.reset();
    else if (pointer.tracked.trigger <= .25f) {
      tray.press.reset();
      if (view->hover[press.pointer] == fit_first_row + int(press.row) && press.row < tray.count &&
          tray.rows[press.row].object == press.entry) {
        auto next = std::make_shared<RigFitView>(*state_.rig_fit);
        if (next->settings) next->parameter = press.entry;
        else next->role = press.entry;
        Transaction transaction(*this);
        state_.rig_fit = std::move(next);
        publish_locked(false, false);
        transaction.commit(false);
      }
    }
  }
  else if (view->files.press) {
    auto &tray = view->files;
    const auto press = *tray.press;
    const auto &pointer = frame.hands[press.pointer];
    if (!tracked_aim(press.pointer) || pointer.joystick || !std::isfinite(pointer.tracked.trigger) ||
        view->page != Page::Files || tray.importing || tray.mode != press.mode || press.request != tray.request ||
        press.source != spatial_workspace_source_locked() || (press.import && import_view_ != press.import))
      tray.press.reset();
    else if (pointer.tracked.trigger <= .25f) {
      tray.press.reset();
      if (view->hover[press.pointer] == press.hit) {
        if (press.import && tray.can_apply) {
          auto work = std::make_shared<AssetWork>();
          tray.work = work;
          import_asset_locked(press.import->directory / press.import->entries[press.entry].name,
                              press.import->settings, import_source_, std::move(work));
        } else if (press.hit == files_confirm_save_hit && tray.save_as) {
          write_spatial_named_file_locked(press);
        } else if (press.hit == first_slot + FilesTray::save_as_slot &&
                   (tray.mode == FileMode::Export || tray.mode == FileMode::Projects) &&
                   tray.controls[FilesTray::save_as_slot].enabled) {
          tray.save_as = FileNameDraft{press.source, press.request, press.pointer, {}, {}, {}};
          state_.error.clear();
        } else if (press.hit == files_confirm_open_hit && tray.open_review) {
          const auto confirmation = *tray.open_review;
          tray.open_review.reset();
          open_spatial_project_locked(confirmation);
        } else if (press.hit == files_apply_hit && tray.mode == FileMode::Export &&
                   tray.can_apply && press.entry == tray.format) {
          file_locked(true, file_exports[tray.format].format, &tray);
        } else if (press.hit == files_apply_hit && tray.can_review_open) {
          tray.open_review = press;
        } else if (press.hit == first_slot + FilesTray::new_project_slot && tray.mode == FileMode::Projects &&
                   tray.controls[FilesTray::new_project_slot].enabled) {
          tray.new_review = press;
        } else if ((press.hit == files_new_sphere_hit || press.hit == files_new_empty_hit) &&
            tray.new_review && !state_.dirty && spatial_workspace_ready_locked(true)) {
          FileJob job{};
          job.project = press.hit == files_new_sphere_hit ? ProjectAction::Sphere : ProjectAction::Empty;
          job.work = std::make_shared<AssetWork>();
          job.operation_label = "New project";
          tray.work = job.work;
          tray.creating_project = true;
          tray.new_review.reset();
          queue_project_locked(std::move(job), "Creating untitled project");
        } else if (press.row < tray.count &&
            tray.rows[press.row].object == press.entry && tray.rows[press.row].enabled) {
          if (tray.mode == FileMode::Export) tray.format = press.entry;
          else if (owns_spatial_import_locked(*view) && press.entry < import_view_->entries.size()) {
            auto next = std::make_shared<ImportView>(*import_view_);
            next->selected = press.entry;
            Transaction transaction(*this);
            import_view_ = std::move(next);
            publish_locked(false, false);
            transaction.commit(false);
          }
        }
      }
    }
  }
  else if (view->recovery.press) {
    auto &tray = view->recovery;
    const auto press = *tray.press;
    if (view->page != Page::Recovery || tray.busy || !tracked_aim(press.pointer) ||
        tray.catalog != state_.recovery_catalog_revision || press.source != spatial_workspace_source_locked())
      tray.press.reset();
    else if (frame.hands[press.pointer].tracked.trigger <= .25f) {
      tray.press.reset();
      if (view->hover[press.pointer] == press.hit) {
        if (press.hit == recovery_restore_hit && tray.can_restore) tray.confirmation = press.source;
        else if (press.hit == recovery_confirm_hit && tray.confirmation == press.source && tray.can_restore) {
          tray.confirmation.reset();
          auto work = std::make_shared<AssetWork>();
          tray.work = work;
          restore_recovery_locked(*tray.selected, std::move(work));
        } else if (press.hit >= recovery_first_row && size_t(press.hit - recovery_first_row) < tray.count)
          tray.selected = tray.rows[size_t(press.hit - recovery_first_row)].object;
      }
    }
  }
  else if (view->avatar.press) {
    auto &tray = view->avatar;
    const auto press = *tray.press;
    const auto &pointer = frame.hands[press.pointer];
    if (!tracked_controller(pointer) || !pointer.tracked.aimValid || view->page != Page::Avatar ||
        press.instance != tray.instance || press.source != spatial_workspace_source_locked()) tray.press.reset();
    else if (pointer.tracked.trigger <= .25f) {
      tray.press.reset();
      if (view->hover[press.pointer] == avatar_first_row + int(press.row) && press.row < tray.count &&
          tray.rows[press.row].object == press.object && tray.rows[press.row].enabled) {
        if (state_.selection_focus) select_objects_locked(std::span<const uint64_t>(&press.object, 1), ObjectSelection::Extend);
        else select_object_locked(press.object);
      }
    }
  }
  else if (view->object_nodes.press) {
    auto &nodes = view->object_nodes;
    const auto press = *nodes.press;
    const auto &pointer = frame.hands[press.pointer];
    if (!tracked_aim(press.pointer) || nodes.busy || press.editable != nodes.editable ||
        press.page != view->page || press.object != nodes.object || press.field != nodes.field || press.paint != nodes.paint ||
        press.source != spatial_workspace_source_locked()) nodes.press.reset();
    else if (pointer.tracked.trigger <= .25f) {
      nodes.press.reset();
      if (press.hit == layer_delete_confirm) {
        if (nodes.editable && view->hover[press.pointer] == press.hit && nodes.delete_review) {
          nodes.delete_review.reset();
          delete_spatial_layer_locked(press);
        }
      } else if (const auto i = size_t(press.hit - object_node_first);
          view->hover[press.pointer] == press.hit && i < nodes.count && nodes.nodes[i].id == press.node) {
        if (press.page == Page::Shapes) {
          if (nodes.editable)
            select_shape_target_locked(uint32_t(press.node), {press.source[0], press.source[1], press.object, press.source[3]});
          else nodes.inspection = ObjectNodeInspection{content_, press.node, press.page, 0, false};
        } else if (press.page == Page::Joints) select_joint(uint32_t(press.node));
        else if (press.page == Page::Materials) {
          if (nodes.editable && texture_set_command_enabled_locked(SpatialCommand::TextureNext))
            select_material(press.object, uint32_t(press.node));
          else if (!nodes.editable) nodes.inspected_material = uint32_t(press.node);
        } else if (nodes.editable) select_active_layer_locked(press.node);
        else nodes.inspection = ObjectNodeInspection{content_, press.node, press.page, press.field, press.paint};
      }
    }
  }
  else if (view->texture_sets.press) {
    auto &tray = view->texture_sets;
    const auto press = *tray.press;
    const auto &pointer = frame.hands[press.pointer];
    const bool current = view->page == Page::TextureSets && tracked_aim(press.pointer) &&
        press.object == scene_.active().id && press.source == spatial_workspace_source_locked();
    const bool valid = press.faces
        ? !tray.busy && press.set == state_.active_texture_set && *press.faces == state_.texture_faces &&
          tray.controls[size_t(press.hit - first_slot)].enabled
        : tray.can_select;
    if (!current || !valid) tray.press.reset();
    else if (pointer.tracked.trigger <= .25f) {
      tray.press.reset();
      if (view->hover[press.pointer] == press.hit) {
        if (press.faces) {
          auto work = std::make_shared<AssetWork>();
          tray.work_source = press.source;
          tray.work = work;
          texture_set_command_locked(std::get<SpatialCommand>(tray.controls[size_t(press.hit - first_slot)].action),
                                     std::move(work));
        } else {
          const auto slot = size_t(press.hit - texture_set_first);
          const auto index = tray.page * texture_set_page_size + slot;
          if (slot < tray.count && state_.texture_sets[index].id == press.set)
            select_material(press.object, press.set);
        }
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
    auto &timeline = view->history;
    if (!tracked_aim(pressed.pointer) || pointer.joystick || !std::isfinite(pointer.tracked.trigger) ||
        pressed.source != spatial_workspace_source_locked() ||
        (pressed.draft_history && (!timeline.draft_ready || timeline.draft_history != pressed.draft_history)))
      timeline.press.reset();
    else if (pointer.tracked.trigger <= .25f) {
      timeline.press.reset();
      if (view->hover[pressed.pointer] == pressed.hit) {
        if (pressed.hit == history_return_hit) {
          if (timeline.return_graph) {
            const auto target = *std::exchange(timeline.return_graph, std::nullopt);
            view->page = target.page;
            if (target.page == Page::Selection && target.source != spatial_workspace_source_locked()) {
              view->selection_tray.node_target.reset();
              reveal_spatial_selection_node_locked({scene_.active().id, false});
            } else if (target.page == Page::Nodes && target.active_object != scene_.active().id) {
              reveal_spatial_active_node_locked();
            }
          }
        } else if (pressed.branch_tip) {
          const auto branch_index = size_t(pressed.hit - history_branch_first);
          const auto card_index = size_t(pressed.hit - first_slot) - history_first_card;
          const bool same_tip = !timeline.open_branch && branch_index < timeline.branch_count &&
              timeline.branches[branch_index].tip == pressed.branch_tip;
          const bool same_card = timeline.open_branch == pressed.branch_tip && card_index < timeline.count &&
              timeline.cards[card_index].content == pressed.card.content;
          const bool same_fork = timeline.open_branch == pressed.branch_tip && pressed.hit == history_restore_fork_hit &&
              timeline.fork && timeline.fork->content == pressed.card.content;
          if (timeline.show_branches && (same_tip || same_card || same_fork)) {
            timeline.show_branches = false;
            timeline.open_branch = 0;
            timeline.page = history_follow_current;
            restore_history_branch_locked(pressed.branch_tip, pressed.card.content);
          }
        } else {
          const auto index = size_t(pressed.hit - first_slot) - history_first_card;
          if (index < timeline.count && timeline.cards[index].content == pressed.card.content) {
            const auto steps = size_t(std::abs(pressed.card.steps));
            const bool redo = pressed.card.steps > 0;
            timeline.page = history_follow_current;
            timeline.draft_follow_current = true;
            if (view->draft.kind == Draft::Polygon) {
              PolygonJob job;
              job.action = redo ? PolygonAction::Redo : PolygonAction::Undo;
              job.history_steps = steps;
              queue_polygon_locked(std::move(job));
            } else if (view->draft.kind == Draft::Retopology) {
              queue_retopology_locked(redo ? RetopoAction::Redo : RetopoAction::Undo, {}, false, steps);
            } else if (view->draft.kind == Draft::Cut) {
              cut_history_locked(redo, steps);
            } else undo_locked(redo, steps);
          }
        }
      }
    }
  }
  else if (action == bake_entry_hit) {
    view->bake.back = view->page;
    view->page = Page::Bake;
    view->bake.additive = state_.bake_donors.size() > 1;
  } else if (action == skin_entry_hit) {
    view->skin.back = view->page;
    view->skin.batch = false;
    view->skin.cleanup = false;
    view->page = Page::Skin;
  } else if (action == fit_entry_hit) {
    view->fit = {};
    view->fit.target = scene_.active().id;
    view->fit.generation = state_.generation;
    view->fit.back = view->page;
    view->page = Page::RigFit;
    begin_rig_fit_locked();
  } else if (action == files_entry_hit) {
    const auto origin = view->page;
    const auto recovery = origin == Page::History && path_.empty() ? state_.recovery_save_path : std::filesystem::path{};
    auto previous = std::exchange(view->files, {});
    view->files.back = origin;
    if (origin == Page::History) view->files.mode = FileMode::Projects;
    view->page = Page::Files;
    try { browse_import_locked(recovery.parent_path(), true, recovery.filename().string()); }
    catch (...) {
      // The browser's transaction may have restored the workspace in place.
      state_.workspace->files = std::move(previous);
      state_.workspace->page = origin;
      throw;
    }
  } else if (action == recovery_entry_hit) {
    view->recovery = {};
    view->page = Page::Recovery;
    if (command_enabled_locked(SpatialCommand::RecoveryRefresh)) refresh_recovery_locked();
  } else if (action == avatar_entry_hit) {
    const auto instance = view->avatar.instance;
    view->avatar = {};
    view->avatar.instance = instance;
    view->page = Page::Avatar;
  } else if (action == node_actions_entry_hit) {
    view->page = Page::NodeActions;
  } else if (action == remesh_entry_hit) {
    view->remesh = {};
    view->remesh.back = view->page;
    view->page = Page::Remesh;
  } else if (action == cut_entry_hit) {
    if (command_enabled_locked(SpatialCommand::CutBegin)) begin_cut_locked(true);
  } else if (action == procedural_entry_hit) {
    auto &tray = view->procedural;
    const auto source = spatial_workspace_source_locked();
    const auto object = scene_.active().id;
    if (tray.source != source || tray.object != object) {
      tray = {};
      tray.source = source;
      tray.object = object;
      tray.options = state_.procedural_options;
    }
    tray.back = view->page;
    view->page = Page::Procedural;
  } else if (action == creator_entry_hit || (view->page == Page::Avatar && action == avatar_copy_hit)) {
    auto &tray = view->creator;
    tray = {};
    tray.back = view->page;
    tray.source = spatial_workspace_source_locked();
    if (action == avatar_copy_hit) {
      const auto &group = scene_.group(view->avatar.instance);
      tray.controls = *group.humanoid;
      tray.name = text::utf8_prefix(group.name, 123) + " copy";
      tray.preset.reset();
    } else tray.controls = humanoid_baseline_defaults(vroid_baselines.front());
    view->page = Page::Creator;
  } else if (action == projection_tab_hit) {
    view->page = view->page == Page::Projection ? Page::Tools : Page::Projection;
  } else if (action == sculpt_with_tray_hit) {
    if (view->sculpt_target) view->sculpt_target.reset();
    else arm_sculpt();
    input_.cancel();
  } else if (action == node_sculpt_hit || action == node_paint_hit) {
    view->page = Page::Tools;
    if (action == node_paint_hit) arm_paint();
    else arm_sculpt();
    input_.cancel();
    state_.workspace_release = true;
  } else if (view->page == Page::Tools && view->tools_busy) {
    if (action == tools_cancel_work_hit && state_.can_cancel_asset) cancel_asset_work_locked();
    if (action == tools_save_work_hit && state_.can_save_after_asset) file_locked(false);
  } else if (action == paint_with_tray_hit) {
    if (view->paint_target) view->paint_target.reset();
    else arm_paint();
  } else if (view->page == Page::Tools && view->paint_save_available && action == contact_paint_save_hit) {
    file_locked(false);
  } else if (view->page == Page::Tools && view->sculpt_save_available && action == sculpt_tray_save_hit) {
    file_locked(false);
  } else if (action == tools_layers_hit || action == tools_materials_hit) {
    const auto object = scene_.active().id;
    if (view->graph.selected != NodeKey{object, false}) focus_spatial_graph_node_locked({object, false});
    view->object_nodes = {};
    view->object_nodes.object = object;
    view->page = action == tools_materials_hit ? Page::Materials : Page::Layers;
  } else if (action == layer_brush_hit) {
    view->page = Page::Tools;
    if (view->object_nodes.paint) arm_paint();
    else arm_sculpt();
    input_.cancel();
    state_.workspace_release = true;
  } else if (view->page == Page::Tools && action == shape_brush_toggle_hit) {
    if (view->shape_brush.object) view->shape_brush.object.reset();
    else view->shape_brush.object = scene_.active().id;
  } else if (view->page == Page::Tools && view->shape_brush.can_save && action == shape_brush_save_hit) {
    file_locked(false);
  } else if (view->page == Page::Tools && view->shape_brush.available && action == shape_brush_graph_hit) {
    if (view->object_nodes.object != scene_.active().id) {
      view->object_nodes = {};
      view->object_nodes.object = scene_.active().id;
    }
    view->page = Page::Shapes;
  } else if (view->page == Page::Tools && action == weights_with_tray_hit) {
    auto &weight_paint = view->weight_paint;
    if (weight_paint.object) weight_paint.object.reset();
    else weight_paint.object = scene_.active().id;
    input_.cancel();
  } else if (view->page == Page::Tools && view->weight_paint.can_save && action == weight_tray_save_hit) {
    file_locked(false);
  } else if (view->page == Page::Tools && view->weight_paint.can_cancel && action == weight_tray_cancel_hit) {
    cancel_asset_work_locked();
  } else if (view->page == Page::Tools && view->weight_paint.available && action == joints_tab_hit) {
    if (view->object_nodes.object != scene_.active().id) {
      view->object_nodes = {};
      view->object_nodes.object = scene_.active().id;
    }
    view->page = Page::Joints;
  } else if (action == texture_sets_tab_hit) {
    view->page = Page::TextureSets;
  } else if (action == layers_tab_hit || action == shapes_tab_hit ||
             action == joints_tab_hit || action == materials_tab_hit) {
    if (object_nodes_page(view->page)) {
      if (!view->object_nodes.busy) view->page = Page::Nodes;
    } else {
      view->object_nodes = {};
      view->object_nodes.object = view->graph.selected->id;
      view->page = action == materials_tab_hit ? Page::Materials : action == shapes_tab_hit ? Page::Shapes :
          action == joints_tab_hit ? Page::Joints : Page::Layers;
    }
  } else if (action >= 0 && action < int(tabs.size())) {
    if (Page(action) == Page::History && view->page != Page::History) {
      const auto page = view->page;
      view->history.return_graph = view->draft.kind == Draft::None &&
          (page == Page::Nodes || page == Page::Selection || object_nodes_page(page))
          ? std::optional{HistoryGraphReturn{page, scene_.active().id, spatial_workspace_source_locked()}} : std::nullopt;
    }
    if (view->page == Page::Nodes && Page(action) == Page::Nodes && view->graph.can_show_active)
      reveal_spatial_active_node_locked();
    if (view->page == Page::Selection && Page(action) == Page::Nodes) {
      const auto target = std::exchange(view->selection_tray.node_target, std::nullopt);
      if (target) {
        const auto key = target->source == spatial_workspace_source_locked() ? target->key : NodeKey{scene_.active().id, false};
        focus_spatial_graph_node_locked(key);
      }
    }
    if (Page(action) == Page::Selection) {
      auto &tray = view->selection_tray;
      if (view->page == Page::Selection && tray.can_show_active) {
        const NodeKey active{scene_.active().id, false};
        reveal_spatial_selection_node_locked(active);
        tray.node_target = SelectionTray::NodeTarget{spatial_workspace_source_locked(), active};
      } else if (view->page != Page::Selection) {
        tray.revealed_node.reset();
        if (view->page == Page::History)
          reveal_spatial_selection_node_locked({scene_.active().id, false});
        else if (object_nodes_page(view->page))
          reveal_spatial_selection_node_locked({view->object_nodes.object, false});
        else if (view->page == Page::Nodes) {
          if (view->graph.selecting && !state_.selected_objects.empty())
            reveal_spatial_selection_node_locked({scene_.active().id, false});
          else if (!view->graph.selecting && view->graph.selected)
            reveal_spatial_selection_node_locked(*view->graph.selected);
        }
        if (tray.reveal_pending) tray.node_target.reset();
      }
    }
    if (view->page == Page::Selection || graph_selection) state_.selection_hover = {};
    view->page = Page(action);
    if (view->page != Page::Nodes) cancel_spatial_node_link_locked();
  }
  else if (view->functions_work) {
    if (action == functions_save_work_hit && (state_.can_save_after_asset || pending_paint) &&
        command_enabled_locked(SpatialCommand::Save)) command_locked(SpatialCommand::Save);
    if (action == functions_cancel_work_hit && state_.can_cancel_asset) cancel_asset_work_locked();
  } else if (workspace_document_controls(*view) && action >= node_document_first &&
             size_t(action - node_document_first) < node_document_commands.size()) {
    view->document_press = NodeDocumentPress{spatial_workspace_source_locked(), pointer_owner,
                                             size_t(action - node_document_first), view->page};
  } else if (action >= first_slot) {
    const auto slot = size_t(action - first_slot);
    std::optional<SpatialCommand> command;
    std::optional<VrParameter> parameter;
    bool resume_editing = false;
    switch (view->page) {
    case Page::AddSculpt: {
      auto &creation = view->sculpt_creation;
      if (creation.busy) {
        if (action == node_actions_cancel_work_hit && state_.can_cancel_asset) cancel_asset_work_locked();
        if (action == node_actions_save_hit && state_.can_save_after_asset) command = SpatialCommand::Save;
      } else if (action == sculpt_back_hit) {
        creation = {};
        view->page = Page::Nodes;
      } else if (action == sculpt_sphere_hit || action == sculpt_empty_hit) {
        creation.press = SculptCreation::Press{pointer_owner, action};
      }
      break;
    }
    case Page::Procedural: {
      auto &tray = view->procedural;
      if (tray.busy) {
        if (action == procedural_cancel_work_hit && state_.can_cancel_asset) cancel_asset_work_locked();
        if (action == procedural_save_hit && state_.can_save_after_asset) command = SpatialCommand::Save;
      } else if (action == procedural_back_hit) view->page = tray.back;
      else if (action == procedural_layers_hit) {
        view->graph.selected = NodeKey{tray.object, false};
        view->object_nodes = {};
        view->object_nodes.object = tray.object;
        view->page = Page::Layers;
      } else if (action == procedural_save_hit) command = SpatialCommand::Save;
      else if (action == procedural_apply_hit)
        tray.applying = ProceduralTray::ApplyPress{tray.source, tray.object, pointer_owner, tray.options};
      else if (action == procedural_next_seed_hit) ++tray.options.seed;
      else if (slot < procedural_controls.size()) parameter = procedural_controls[slot];
      break;
    }
    case Page::NodeActions:
      if (view->node_actions.busy) {
        if (action == node_actions_cancel_work_hit && state_.can_cancel_asset) cancel_asset_work_locked();
        if (action == node_actions_save_hit && state_.can_save_after_asset) command = SpatialCommand::Save;
      } else spatial_node_manage_locked(action, pointer_owner);
      break;
    case Page::Remesh: {
      auto &tray = view->remesh;
      if (tray.busy) {
        if (action == remesh_cancel_work_hit && state_.can_cancel_asset) cancel_asset_work_locked();
        if (action == remesh_save_hit && state_.can_save_after_asset) command = SpatialCommand::Save;
      } else if (action == remesh_back_hit) view->page = tray.back;
      else if (action == remesh_result_nodes_hit) {
        finish_spatial_node_operation_locked(true);
      } else if (action == remesh_result_again_hit) {
        tray.result = 0;
        tray.dimension = {};
      } else if (action == remesh_save_hit) command = SpatialCommand::Save;
      else if (action >= remesh_first_mode && size_t(action - remesh_first_mode) < remesh_modes.size()) {
        tray.mode = size_t(action - remesh_first_mode);
      } else if (action == remesh_increase_hit || action == remesh_decrease_hit) {
        auto &control = tray.dimension;
        const auto value = action == remesh_increase_hit ? control.value[0] * 1.1f : control.value[0] / 1.1f;
        control.value[0] = std::clamp(value, control.minimum, control.maximum);
      } else if (action == remesh_slider_hit || action == remesh_apply_hit) {
        float value = tray.dimension.value[0];
        if (action == remesh_slider_hit)
          value = tray.dimension.scalar_at(remesh_slider_fraction(targets[pointer_owner]->u));
        tray.press = RemeshPress{tray.source, pointer_owner, action, value};
      }
      break;
    }
    case Page::Creator: {
      auto &tray = view->creator;
      if (tray.busy) {
        if (action == creator_cancel_work_hit && state_.can_cancel_asset) cancel_asset_work_locked();
        if (action == creator_save_hit && state_.can_save_after_asset) command = SpatialCommand::Save;
      } else if (action == creator_back_hit) {
        view->page = tray.back;
        tray = {};
      } else if (action == creator_save_hit && tray.instance) command = SpatialCommand::Save;
      else if (action == creator_apply_hit && tray.instance) {
        focus_spatial_graph_node_locked({tray.instance, true});
        view->avatar = {};
        view->avatar.instance = tray.instance;
        view->page = Page::Avatar;
        tray = {};
      } else if (action == creator_apply_hit && tray.available) {
        tray.applying = CreatorTray::ApplyPress{tray.source, scene_.active().id, pointer_owner, tray.controls, tray.name};
      } else if (action == creator_previous_hit || action == creator_next_hit) {
        if (action == creator_previous_hit) --tray.page;
        else ++tray.page;
        tray.field = tray.page * asset_source_page_size;
      } else if (action == creator_decrease_hit || action == creator_increase_hit) {
        const auto &field = humanoid_fields[tray.field];
        const auto old = field.value(tray.controls);
        adjust_creator_field(tray, old + (action == creator_decrease_hit ? -field.step : field.step));
        if (old != field.value(tray.controls)) tray.preset.reset();
      } else if (action == creator_slider_hit) {
        const auto &field = humanoid_fields[tray.field];
        tray.press = CreatorPress{pointer_owner, tray.field, action, field.value(tray.controls)};
        const auto u = targets[pointer_owner]->u;
        adjust_creator_field(tray, std::lerp(field.minimum, field.maximum,
            (u - creator_slider_tile.x) / creator_slider_tile.width));
      } else if (action >= creator_first_base && action < creator_first_preset) {
        const auto *baseline = vroid_baselines[action - creator_first_base];
        if (tray.controls.baseline != baseline) {
          tray.controls = humanoid_baseline_defaults(baseline);
          tray.preset = HumanoidPreset::Neutral;
        }
      } else if (action >= creator_first_preset && action < creator_first_field) {
        tray.preset = HumanoidPreset(action - creator_first_preset);
        tray.controls = humanoid_preset(*tray.preset, tray.controls.baseline);
      } else if (action >= creator_first_field) {
        tray.press = CreatorPress{pointer_owner,
            tray.page * asset_source_page_size + size_t(action - creator_first_field), action, 0};
      }
      break;
    }
    case Page::Bake: {
      auto &bake = view->bake;
      if (bake.busy) {
        if (const auto work = bake.work.lock(); work && work == asset_work_.load()) {
          if (action == bake_cancel_hit && state_.can_cancel_asset) cancel_asset_work_locked();
          if (action == bake_save_hit && state_.can_save_after_asset) command = SpatialCommand::Save;
        }
      } else if (slot < bake.controls.size()) {
        const auto control = bake.controls[slot];
        if (!control.enabled) break;
        if (slot == bake_apply_slot || slot == bake_clear_slot) {
          const auto donors = slot == bake_apply_slot ? detail::current_bake_donors(state_) : std::span<const uint64_t>{};
          bake.command_press = BakeCommandPress{spatial_workspace_source_locked(), bake.target, bake.field,
              pointer_owner, slot, {donors.begin(), donors.end()}, state_.bake_settings};
        } else if (const auto candidate = std::get_if<SpatialCommand>(&control.action)) command = *candidate;
        else parameter = std::get<VrParameter>(control.action);
      } else if (action == bake_sources_hit || action == bake_cages_hit) {
        const bool cages = action == bake_cages_hit;
        if (bake.cages != cages) bake.page = 0;
        bake.cages = cages;
      } else if (action == bake_additive_hit) bake.additive = !bake.additive;
      else if (action == bake_back_hit) {
        view->page = bake.back;
        if (bake.back == Page::Materials) {
          if (view->object_nodes.object != bake.target) {
            view->object_nodes = {};
            view->object_nodes.object = bake.target;
          }
          view->graph.selected = NodeKey{bake.target, false};
        }
      }
      else if (action == bake_back_page) --bake.page;
      else if (action == bake_next_page) ++bake.page;
      else if (action >= bake_first_row && size_t(action - bake_first_row) < bake.count) {
        const auto row = size_t(action - bake_first_row);
        bake.press = BakePress{spatial_workspace_source_locked(), bake.target, bake.rows[row].object,
                               bake.field, pointer_owner, row, bake.cages};
      }
      break;
    }
    case Page::Skin: {
      auto &skin = view->skin;
      if (skin.busy) {
        if (const auto work = skin.work.lock(); work && work == asset_work_.load()) {
          if (action == skin_cancel_hit && state_.can_cancel_asset) cancel_asset_work_locked();
          if (action == skin_save_hit && state_.can_save_after_asset) command = SpatialCommand::Save;
        }
      } else if (action == skin_cleanup_hit) {
        skin.cleanup = true;
        skin.press.reset();
      } else if (skin.cleanup && action == skin_back_hit) {
        skin.cleanup = false;
      } else if (slot < skin.controls.size()) {
        const auto control = skin.controls[slot];
        if (!control.enabled) break;
        if (slot == skin_scope_slot) skin.batch = !skin.batch;
        else if (slot == skin_run_slot) {
          const bool batch = !skin.cleanup && skin.batch;
          skin.command_press = SkinCommandPress{spatial_workspace_source_locked(), skin.target,
              current_skin_options_locked(skin.cleanup), batch ? state_.selected_objects : std::vector<uint64_t>{},
              pointer_owner, skin.cleanup, batch};
        } else if (const auto candidate = std::get_if<SpatialCommand>(&control.action)) command = *candidate;
        else parameter = std::get<VrParameter>(control.action);
      } else if (action >= skin_first_method && action < skin_back_hit) {
        Transaction transaction(*this);
        state_.skin_options.mode = detail::skin_method_mode(action - skin_first_method);
        publish_locked(false, false);
        transaction.commit(false);
      } else if (action == skin_back_hit || action == skin_joints_hit) {
        view->page = action == skin_joints_hit ? Page::Joints : skin.back;
        if (view->page == Page::Joints) {
          if (skin.back != Page::Joints || view->object_nodes.object != skin.target) {
            view->object_nodes = {};
            view->object_nodes.object = skin.target;
          }
          view->graph.selected = NodeKey{skin.target, false};
        }
      } else if (action == skin_back_page) --skin.page;
      else if (action == skin_next_page) ++skin.page;
      else if (action >= skin_first_row && size_t(action - skin_first_row) < skin.count) {
        const auto row = size_t(action - skin_first_row);
        skin.press = SkinSourcePress{spatial_workspace_source_locked(), skin.target, skin.rows[row].object,
                                    pointer_owner, row, skin.method};
      }
      break;
    }
    case Page::RigFit: {
      auto &fit = view->fit;
      if (fit.busy) {
        if (const auto work = fit.work.lock(); work && work == asset_work_.load()) {
          if (action == fit_cancel_work_hit && state_.can_cancel_asset) cancel_asset_work_locked();
          if (action == fit_save_hit && state_.can_save_after_asset) command = SpatialCommand::Save;
        }
      } else if (action == fit_back_hit || (action == fit_apply_hit && fit.finished)) {
        const auto page = action == fit_apply_hit ? Page::Joints : fit.back;
        view->page = page;
        if (page == Page::Joints) {
          if (fit.back != Page::Joints || view->object_nodes.object != fit.target) {
            view->object_nodes = {};
            view->object_nodes.object = fit.target;
          }
          view->graph.selected = NodeKey{fit.target, false};
        }
        if (!fit.finished) rig_fit_command_locked(SpatialCommand::RigFitCancel);
      } else if (action == fit_save_hit && fit.finished) command = SpatialCommand::Save;
      else if (action == fit_apply_hit && fit.can_apply) {
        fit.apply_press = RigFitTray::ApplyPress{spatial_workspace_source_locked(), state_.rig_fit, pointer_owner};
      } else if (action == fit_mode_hit && mounted_fit) {
        fit.page = (fit.settings ? state_.rig_fit->role : state_.rig_fit->parameter) / asset_source_page_size;
        rig_fit_command_locked(SpatialCommand::RigFitOptions);
      } else if (slot < fit.controls.size() && fit.controls[slot].enabled) {
        rig_fit_command_locked(std::get<SpatialCommand>(fit.controls[slot].action), uint32_t(pointer_owner + 1));
      } else if (action == fit_previous_hit) --fit.page;
      else if (action == fit_next_hit) ++fit.page;
      else if (action >= fit_first_row && size_t(action - fit_first_row) < fit.count) {
        const auto row = size_t(action - fit_first_row);
        fit.press = RigFitPress{spatial_workspace_source_locked(), pointer_owner, row,
                               size_t(fit.rows[row].object), fit.settings};
      }
      break;
    }
    case Page::Files: {
      auto &files = view->files;
      const auto mode = files.mode;
      const bool owns_browser = owns_spatial_import_locked(*view);
      if (files.importing) {
        if (const auto work = files.work.lock(); work && work == asset_work_.load()) {
          if (action == files_cancel_work_hit && state_.can_cancel_asset) cancel_asset_work_locked();
          if (action == files_save_hit && state_.can_save_after_asset) command = SpatialCommand::Save;
        }
      } else if (files.save_as) {
        if (action == files_cancel_work_hit) {
          files.save_as->destination.clear();
          state_.error.clear();
        } else if (action == files_confirm_save_hit) {
          files.press = FilePress{files.save_as->source, files.save_as->request, pointer_owner, files.count,
                                  0, mode, action};
        }
      } else if (files.open_review) {
        if (action == files_cancel_work_hit) files.open_review.reset();
        else if (action == files_confirm_open_hit) {
          files.press = *files.open_review;
          files.press->pointer = pointer_owner;
          files.press->hit = action;
        }
      } else if (files.new_review) {
        if (action == files_cancel_work_hit) files.new_review.reset();
        else if (action == files_new_sphere_hit || action == files_new_empty_hit) {
          files.press = *files.new_review;
          files.press->pointer = pointer_owner;
          files.press->hit = action;
        }
      } else if (action == files_back_hit) {
        if (mode == FileMode::Options && owns_browser) {
          files.mode = FileMode::Import;
          files.page = import_view_->selected / asset_source_page_size;
        } else {
          view->page = files.back;
          if (owns_browser) import_command_locked(SpatialCommand::ImportCancel);
        }
      } else if (action == files_import_hit || action == files_export_hit || action == files_projects_hit) {
        const auto next = action == files_import_hit ? FileMode::Import :
            action == files_projects_hit ? FileMode::Projects : FileMode::Export;
        if (mode == next) break;
        files.mode = next;
        files.page = (next == FileMode::Export ? files.format : owns_browser ? import_view_->selected : 0) /
            asset_source_page_size;
        const auto filter = next == FileMode::Projects ? BrowserFilter::Projects : BrowserFilter::Models;
        if (next != FileMode::Export && (!owns_browser || import_view_->filter != filter)) {
          files.page = 0;
          browse_import_locked(owns_browser ? import_view_->directory : std::filesystem::path{}, true);
        }
      } else if (action == files_previous_hit) --files.page;
      else if (action == files_next_hit) ++files.page;
      else if (action == files_apply_hit && files.can_apply) {
        if (mode == FileMode::Export)
          files.press = FilePress{spatial_workspace_source_locked(), files.request, pointer_owner, files.count,
                                  files.format, mode, action};
        else if (owns_browser && mode == FileMode::Options) parameter = VrParameter::ImportUnitScale;
        else if (owns_browser && import_view_->selected < import_view_->entries.size() &&
                 import_view_->entries[import_view_->selected].directory) {
          const auto &browser = *import_view_;
          files.page = 0;
          browse_import_locked(browser.directory / browser.entries[browser.selected].name, true);
        } else if (mode == FileMode::Projects && files.can_review_open) {
          files.press = FilePress{spatial_workspace_source_locked(), files.request, pointer_owner, files.count,
                                  import_view_->selected, mode, action};
        } else if (owns_browser && mode == FileMode::Import)
          files.press = FilePress{spatial_workspace_source_locked(), files.request, pointer_owner, files.count,
                                  import_view_->selected, mode, action, import_view_};
      } else if (slot < files.controls.size() && files.controls[slot].enabled) {
        if ((mode == FileMode::Projects || mode == FileMode::Export) && slot == FilesTray::save_as_slot) {
          files.press = FilePress{spatial_workspace_source_locked(), files.request, pointer_owner, files.count,
                                  0, mode, action};
        } else if (mode == FileMode::Export) {
          if (slot == 0) command = SpatialCommand::Save;
          else if (slot == 1 && owns_browser) browse_import_locked(import_view_->directory, true);
          else if (const auto work = files.export_work.lock(); work && work->cancel()) state_.message = "Cancelling export";
        } else if (owns_browser && mode == FileMode::Options) import_command_locked(import_options[slot]);
        else if (mode == FileMode::Import && slot == FilesTray::show_import_slot && spatial_import_current_locked(*view) &&
                 files.imported_object == scene_.active().id) {
          Transaction transaction(*this);
          transaction.invalidate_import();
          view->page = Page::Nodes;
          const auto group = scene_.active().group;
          view->graph.children_of = group ? std::optional{group} : std::nullopt;
          view->graph.selecting = false;
          reveal_spatial_active_node_locked();
          publish_locked(false, false);
          transaction.commit(false);
        }
        else if (mode == FileMode::Projects && slot == 2) command = SpatialCommand::Save;
        else if (mode == FileMode::Projects && slot == FilesTray::new_project_slot) {
          files.press = FilePress{spatial_workspace_source_locked(), files.request, pointer_owner, files.count,
                                  0, mode, action};
        } else if (owns_browser && slot == 2) {
          files.mode = FileMode::Options;
          files.page = 0;
        } else if (owns_browser) {
          const auto directory = slot == 0 ? import_view_->directory.parent_path() : import_view_->directory;
          files.page = 0;
          browse_import_locked(directory, true);
        }
      } else if (action >= files_first_row && size_t(action - files_first_row) < files.count) {
        const auto row = size_t(action - files_first_row);
        files.press = FilePress{spatial_workspace_source_locked(), files.request, pointer_owner, row,
                               size_t(files.rows[row].object), mode, action};
      }
      break;
    }
    case Page::Recovery: {
      auto &tray = view->recovery;
      if (action == recovery_cancel_hit) {
        const auto work = tray.work.lock();
        if (tray.restoring && work && work == asset_work_.load() && state_.can_cancel_asset) cancel_asset_work_locked();
        else tray.confirmation.reset();
      } else if (action == recovery_back_hit) view->page = Page::Files;
      else if (action == recovery_refresh_hit) command = SpatialCommand::RecoveryRefresh;
      else if (action == recovery_save_hit) command = SpatialCommand::Save;
      else if (action == recovery_previous_hit) --tray.page;
      else if (action == recovery_next_hit) ++tray.page;
      else if (action == recovery_restore_hit || action == recovery_confirm_hit || action >= recovery_first_row)
        tray.press = RecoveryTray::Press{spatial_workspace_source_locked(), pointer_owner,
            action >= recovery_first_row ? size_t(action - recovery_first_row) : tray.count, action};
      break;
    }
    case Page::Avatar: {
      auto &avatar = view->avatar;
      if (avatar.busy) {
        if (action == avatar_cancel_work_hit && state_.can_cancel_asset) cancel_asset_work_locked();
        if (action == avatar_save_work_hit && state_.can_save_after_asset) command = SpatialCommand::Save;
      } else if (action == avatar_back_hit) view->page = Page::Nodes;
      else if (action == avatar_previous_hit) --avatar.page;
      else if (action == avatar_next_hit) ++avatar.page;
      else if (slot < avatar.controls.size() && avatar.controls[slot].enabled) {
        const auto editor = std::get<SpatialCommand>(avatar.controls[slot].action);
        if (editor == SpatialCommand::ExportAvatar) {
          view->files = {};
          view->files.mode = FileMode::Export;
          view->files.back = Page::Avatar;
          view->files.format = size_t(std::ranges::find(file_exports, AssetExportFormat::Avatar, &FileExportChoice::format) -
                                     file_exports.begin());
          view->page = Page::Files;
          browse_import_locked({}, true);
        } else if (editor == SpatialCommand::ExpressionBegin) open_spatial_expressions_locked();
        else open_spatial_avatar_editor_locked(editor, pointer_owner, frame.head);
      } else if (action >= avatar_first_row && size_t(action - avatar_first_row) < avatar.count) {
        const auto row = size_t(action - avatar_first_row);
        if (!avatar.rows[row].selected)
          avatar.press = AvatarPress{spatial_workspace_source_locked(), avatar.instance,
                                     avatar.rows[row].object, pointer_owner, row};
      }
      break;
    }
    case Page::Expressions: {
      auto &tray = view->expressions;
      if (tray.busy) {
        if (action == expression_cancel_work_hit && state_.can_cancel_asset) cancel_asset_work_locked();
        if (action == expression_save_hit && state_.can_save_after_asset) command = SpatialCommand::Save;
      } else if (action == expression_back_hit) end_expression_preview_locked(false, tray.session);
      else if (action == expression_bindings_hit) {
        tray.inspecting_bindings = !tray.inspecting_bindings;
        if (tray.inspecting_bindings) tray.catalog_page = std::exchange(tray.page, 0);
        else tray.page = tray.catalog_page;
      }
      else if (action == expression_previous_hit) --tray.page;
      else if (action == expression_next_hit) ++tray.page;
      else if (action == expression_weight_hit || action == expression_reset_hit || action == expression_apply_hit ||
               action >= expression_first_row) {
        const auto row = action >= expression_first_row ? size_t(action - expression_first_row) : tray.count;
        auto weight = tray.weight;
        if (action == expression_weight_hit)
          weight = tray.binary ? (tray.weight > 0 ? 0.f : 1.f) : expression_weight_at(targets[pointer_owner]->u);
        const auto binding = tray.inspecting_bindings && row < tray.count ? tray.binding_targets[row] : Vrm1ExpressionShapeTarget{};
        tray.press = ExpressionTray::Press{pointer_owner, row, tray.selected, action, weight, binding};
      }
      break;
    }
    case Page::Tools:
    case Page::Functions: {
      if (view->cut_committing) {
        if (action == cut_cancel_work_hit && state_.can_cancel_asset) command = SpatialCommand::CutCancel;
        if (action == cut_save_hit && state_.can_save_after_asset) command = SpatialCommand::Save;
        break;
      }
      if (view->page == Page::Tools && action >= brush_slider_first) {
        const auto index = size_t(action - brush_slider_first);
        if (index >= view->brush_slider_count || !view->brush_sliders[index].enabled) break;
        const auto &control = view->brush_sliders[index].control;
        view->brush_slider_press = BrushSliderPress{spatial_workspace_source_locked(), control.parameter,
            pointer_owner, index, control.value[0], brush_slider_fraction(index, targets[pointer_owner]->u)};
        break;
      }
      const auto control = view->page == Page::Tools ? view->tool_controls.at(slot) : view->function_controls.at(slot);
      if (!control.enabled) break;
      if (const auto brush = std::get_if<Tool>(&control.action)) {
        input_.select_tool(*brush);
        if (!sculpt_tools && !shape_tools) dismiss_spatial_workspace_locked();
      } else if (const auto action = std::get_if<SpatialCommand>(&control.action)) {
        if (*action == SpatialCommand::CutHand) view->cut_placing = pointer_owner;
        else if (*action == SpatialCommand::CutApply)
          view->cut_press = View::CutPress{state_.cut->request, pointer_owner, view->hover[pointer_owner]};
        else {
          command = *action;
          resume_editing = control.resume_editing && !sculpt_tools && !texture_tools && !weight_tools;
        }
      } else parameter = std::get<VrParameter>(control.action);
      break;
    }
    case Page::Selection: {
      auto &tray = view->selection_tray;
      if (slot == SelectDirect) configure_selection_locked(!state_.selection_mode, false);
      else if (slot == SelectGhost) command = SpatialCommand::SelectionFocus;
      else if (slot == SelectFloating) command = SpatialCommand::ObjectHierarchy;
      else if (slot == SelectMulti) tray.multi = !tray.multi;
      else if (slot == SelectVisible || slot == SelectClear) {
        tray.revealed_node.reset();
        tray.node_target.reset();
        if (slot == SelectVisible) {
          select_visible_objects_locked();
          if (!state_.selected_objects.empty())
            tray.node_target = SelectionTray::NodeTarget{spatial_workspace_source_locked(), {scene_.active().id, false}};
        } else select_objects_locked({}, ObjectSelection::Replace);
      }
      else if (slot == SelectIsolate)
        tray.press = SelectionPress{spatial_workspace_source_locked(),
            {tray.isolated ? tray.isolated : scene_.active().id, false}, pointer_owner, action, false};
      else if (action == selection_previous) --tray.page;
      else if (action == selection_next) ++tray.page;
      else if (action >= selection_first_row && action < selection_previous) {
        const auto at = selection_hit_row(action);
        if (at >= tray.count) break;
        const auto &row = tray.rows[at];
        tray.press = SelectionPress{spatial_workspace_source_locked(), {row.id, row.group}, pointer_owner, action, toggle_selection()};
      }
      break;
    }
    case Page::History: {
      auto &timeline = view->history;
      if (action == history_return_hit && timeline.return_graph) {
        timeline.press = HistoryPress{spatial_workspace_source_locked(), {}, pointer_owner, action};
      } else if (action == history_branches_hit) {
        if (timeline.open_branch) timeline.open_branch = 0;
        else timeline.show_branches = !timeline.show_branches;
      } else if (timeline.open_branch) {
        if (action == history_restore_fork_hit && timeline.fork)
          timeline.press = HistoryPress{spatial_workspace_source_locked(), *timeline.fork, pointer_owner, action,
                                        timeline.open_branch};
        else if (slot == history_older && timeline.branch_page) --timeline.branch_page;
        else if (slot == history_newer && timeline.branch_page + 1 < timeline.pages) ++timeline.branch_page;
        else if (slot >= history_first_card && slot - history_first_card < timeline.count) {
          const auto card = timeline.cards[slot - history_first_card];
          timeline.press = HistoryPress{spatial_workspace_source_locked(), card, pointer_owner, action, timeline.open_branch};
        }
      } else if (timeline.show_branches) {
        const auto index = size_t(action - history_branch_first);
        const auto browse = size_t(action - history_browse_first);
        if (browse < timeline.branch_count) {
          timeline.open_branch = timeline.branches[browse].tip;
          timeline.branch_page = 0;
        } else if (index < timeline.branch_count) {
          const auto &branch = timeline.branches[index];
          const HistoryCard card{branch.tip, 0, branch.edit, branch.saved, branch.selected_count, branch.target};
          timeline.press = HistoryPress{spatial_workspace_source_locked(), card, pointer_owner, action, card.content};
        }
      } else if (slot < history_first_card) {
        timeline.page = history_follow_current;
        timeline.draft_follow_current = true;
        if (slot != 1 && (!state_.retopology || !state_.retopology->busy) &&
            (!timeline.draft_history || timeline.draft_ready))
          command = slot == 0 ? SpatialCommand::Undo : SpatialCommand::Redo;
      } else if (slot == history_older) {
        if (timeline.page) { --timeline.page; timeline.draft_follow_current = false; }
      } else if (slot == history_newer) {
        if (timeline.page + 1 < timeline.pages) { ++timeline.page; timeline.draft_follow_current = false; }
      } else if (slot - history_first_card < timeline.count) {
        const auto card = timeline.cards[slot - history_first_card];
        if (card.steps && (!timeline.draft_history || timeline.draft_ready))
          timeline.press = HistoryPress{spatial_workspace_source_locked(), card, pointer_owner, action, 0,
                                        timeline.draft_history};
      }
      break;
    }
    case Page::Nodes:
      if (slot == EditUvs && view->graph.can_edit_uv) parameter = VrParameter::UvEdit;
      else if (slot == EditPolygons && view->graph.can_edit_polygons) {
        if (parameter_enabled_locked(VrParameter::PolygonConversion)) parameter = VrParameter::PolygonConversion;
        else command = SpatialCommand::PolygonBegin;
      }
      else if (slot == Retopologize && view->graph.can_retopologize) command = SpatialCommand::RetopoBegin;
      else spatial_node_action_locked(int(slot), pointer_owner, *targets[pointer_owner]);
      break;
    case Page::Projection: {
      auto &tray = view->projection;
      if (action == projection_paint_toggle) {
        if (tray.paint) tray.paint.reset();
        else if (tray.can_paint) {
          tray.paint = ProjectionPaintTarget{state_.projection, state_.generation, scene_.active().id,
              state_.edit_authority, state_.active_layer, state_.active_texture_set};
          view->ready.fill(false);
        }
      } else if (slot < tray.control_count) {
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
      if (tray.membership_busy) {
        if (action == texture_set_cancel_work && state_.can_cancel_asset) cancel_asset_work_locked();
        if (action == texture_set_save_work && state_.can_save_after_asset) command = SpatialCommand::Save;
      } else if (slot < tray.control_count) {
        const auto control = tray.controls[slot];
        if (!control.enabled) break;
        if (const auto candidate = std::get_if<SpatialCommand>(&control.action)) {
          if (*candidate == SpatialCommand::TexturePickFaces && tray.return_to_materials && tray.picking) {
            texture_set_command_locked(*candidate);
            tray.owns_face_pick = tray.return_to_materials = false;
            view->page = Page::Materials;
            break;
          }
          if (*candidate == SpatialCommand::TextureCreate || *candidate == SpatialCommand::TextureAssign) {
            tray.press = TextureSetPress{spatial_workspace_source_locked(), tray.object, tray.active, pointer_owner,
                                       action, std::make_shared<const std::vector<uint64_t>>(state_.texture_faces)};
            break;
          }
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
          tray.press = TextureSetPress{spatial_workspace_source_locked(), tray.object, entry.id, pointer_owner, action, {}};
      }
      break;
    }
    case Page::Layers:
    case Page::Shapes:
    case Page::Joints:
    case Page::Materials: {
      auto &nodes = view->object_nodes;
      if (nodes.edit_busy) {
        if (action == object_node_cancel_edit_work && state_.can_cancel_asset) cancel_asset_work_locked();
        if (action == object_node_save_edit && state_.can_save_after_asset) command = SpatialCommand::Save;
      } else if (nodes.delete_review) {
        if (action == layer_delete_cancel) nodes.delete_review.reset();
        else if (action == layer_delete_confirm) {
          nodes.press = nodes.delete_review->target;
          nodes.press->pointer = pointer_owner;
          nodes.press->hit = action;
        }
      } else if (action == layer_delete_hit && nodes.can_delete) {
        nodes.delete_review = LayerDeleteReview{
            {spatial_workspace_source_locked(), nodes.object, nodes.active, nodes.field,
             nodes.paint, pointer_owner, action, view->page}, nodes.rename_name};
      } else if (action == object_node_rename) {
        spatial_object_node_name_locked(action);
      } else if (action == shape_expressions_hit && nodes.can_open_expressions) {
        open_spatial_expressions_locked();
      } else if (view->page == Page::Shapes && action == first_slot && nodes.controls[0].enabled) {
        if (next_mesh_draft_session_ == UINT64_MAX) throw std::overflow_error("Shape weight preview identity exhausted");
        nodes.weight_drag = ShapeWeightDrag{spatial_workspace_source_locked(), ++next_mesh_draft_session_,
            pointer_owner, uint32_t(nodes.active), nodes.shape_weight, shape_weight_at(targets[pointer_owner]->u)};
        state_.error.clear();
      } else if (slot < nodes.control_count) {
        const auto control = nodes.controls[slot];
        if (!control.enabled) break;
        if (const auto candidate = std::get_if<SpatialCommand>(&control.action)) {
          command = *candidate;
          resume_editing = control.resume_editing;
        } else parameter = std::get<VrParameter>(control.action);
      } else if (action == object_node_previous) {
        if (nodes.page) --nodes.page;
      } else if (action == object_node_next) {
        if (nodes.page + 1 < nodes.pages) ++nodes.page;
      } else if (action == object_node_activate && nodes.can_activate) {
        activate_spatial_object_locked(nodes.object);
      } else if (action == material_layers) {
        view->page = view->page == Page::Materials ? Page::Layers : Page::Materials;
        nodes.active = UINT64_MAX;
        nodes.edit_error.clear();
      } else if (action == material_faces && nodes.can_edit_faces) {
        texture_set_command_locked(SpatialCommand::TexturePickFaces);
        view->texture_sets.owns_face_pick = view->texture_sets.return_to_materials = true;
        view->page = Page::TextureSets;
      } else if (action == joint_children) {
        nodes.joints.scope = uint32_t(nodes.active);
        nodes.page = 0;
      } else if (action == joint_all) {
        nodes.joints.scope.reset();
        nodes.page = nodes.active / object_node_page_size;
      } else if (action == joint_parent) {
        const auto parent = uint32_t(nodes.joints.parent);
        nodes.joints.scope.reset();
        select_joint(parent);
      } else if (!nodes.busy && action >= object_node_first &&
                 size_t(action - object_node_first) < nodes.count) {
        const auto &node = nodes.nodes[size_t(action - object_node_first)];
        if (node.id != nodes.active)
          nodes.press = ObjectNodePress{spatial_workspace_source_locked(), nodes.object, node.id, nodes.field,
                                       nodes.paint, pointer_owner, action, view->page, nodes.editable};
      }
      break;
    }
    }
    if (parameter && parameter_enabled_locked(*parameter)) {
      Resume return_to{std::make_shared<const View>(*view), spatial_workspace_source_locked(),
                       scene_.active().id, state_.active_texture_set, view->owner, pointer_owner, *parameter, {}};
      state_.panel = view->panel;
      close_spatial_workspace_locked(*parameter == VrParameter::ImportUnitScale && owns_spatial_import_locked(*view));
      const auto &origin = *return_to.view;
      control_event_locked({VrControlEventType::Begin, *parameter},
                           origin.page == Page::Procedural ? &origin.procedural.options : nullptr);
      input_.resume_control(*parameter, uint32_t(pointer_owner + 1), true);
      if (control_before_) {
        state_.workspace_resume = std::move(return_to);
        advance_spatial_workspace_resume_locked();
      }
    } else if (command && command_enabled_locked(*command)) {
      const auto panel = view->panel;
      const bool start_mounted_weights = *command == SpatialCommand::WeightToggle && !state_.weights.enabled &&
          view->page == Page::Joints;
      const bool start_mounted_shape = *command == SpatialCommand::ShapeSculpt && !state_.shape_sculpt &&
          view->page == Page::Shapes;
      RetopoInputScope admission(*this, *command == SpatialCommand::RetopoBegin && !state_.retopology);
      if (resume_editing || *command == SpatialCommand::ObjectHierarchy)
        dismiss_spatial_workspace_locked();
      if (*command == SpatialCommand::PolygonBegin) {
        state_.panel = panel;
        if (view && view->page == Page::Nodes) begin_polygon_locked(false, true);
        else polygon_command_locked(*command, uint32_t(pointer_owner + 1));
      } else if (*command == SpatialCommand::RetopoBegin) begin_retopology_locked(true);
      else if (start_mounted_weights) {
        view->page = Page::Tools;
        view->weight_paint.object = scene_.active().id;
        input_.cancel();
        command_locked(*command);
      } else if (start_mounted_shape) {
        view->page = Page::Tools;
        view->shape_brush.object = scene_.active().id;
        command_locked(*command);
      } else if (view && view->page == Page::Materials && *command == SpatialCommand::TextureMToon) {
        auto work = std::make_shared<AssetWork>();
        view->object_nodes.edit = {spatial_workspace_source_locked(), work};
        texture_set_command_locked(*command, std::move(work));
      } else command_locked(*command, view && view->page == Page::Tools);
      admission.commit();
    }
  } else if (face_pointer && !opening) texture_face_aim_locked(frame.hands[*face_pointer].tracked.aim, frame.time);
  else if (shape_pointer && !opening) {
    const auto pointer = *shape_pointer;
    if (begin_native_locked(uint32_t(pointer + 1))) {
      try { sample_shape_ray_locked(frame, pointer); }
      catch (...) { cancel_native_locked(); throw; }
    }
  }
  else if (paint_pointer && !opening) {
    const auto pointer = *paint_pointer;
    view->contact_paint_pointer = pointer;
    if (begin_native_locked(uint32_t(pointer + 1), NativeStrokeSpace::EvaluatedWorldBrush)) {
      try { sample_contact_paint_locked(frame, pointer); }
      catch (...) { cancel_native_locked(); throw; }
    } else view->contact_paint_pointer.reset();
  }
  const bool armed_editor = confirmed_editor && state_.workspace_release && release_neutral_input();
  if (armed_editor || before == published_.load()) publish_locked(false, false);
  return true;
}
}
