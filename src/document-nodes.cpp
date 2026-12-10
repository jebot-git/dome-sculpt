// SPDX-License-Identifier: GPL-3.0-or-later
#include "dome/document.hpp"
#include "dome/material-bindings.hpp"
#include "dome/source-placement.hpp"
#include "dome/texture-sets.hpp"
#include "document-authority-transition.hpp"
#include "document-transaction.hpp"
#include <charconv>
#include <numbers>
#include <utility>

namespace dome {
namespace {
using namespace spatial_workspace;

bool protected_group(const SceneGroup &group) {
  return group.humanoid || group.source_placement || group.vrm_springs || group.vrm1_constraints ||
         group.vrm_view || group.vrm_meta || group.creator_vrm1_meta;
}

bool descends_from(const Scene &scene, uint64_t parent, uint64_t ancestor) {
  for (; parent; parent = scene.group(parent).parent)
    if (parent == ancestor) return true;
  return false;
}

bool exists(const Scene &scene, NodeKey key) {
  if (!key.id) return key.group;
  if (key.group) return std::ranges::find(scene.groups(), key.id, &SceneGroup::id) != scene.groups().end();
  return std::ranges::find(scene.objects(), key.id, &SculptObject::id) != scene.objects().end();
}

bool ordinary_path(const Scene &scene, uint64_t parent) {
  for (; parent; parent = scene.group(parent).parent)
    if (protected_group(scene.group(parent))) return false;
  return true;
}

bool eligible_parent(const Scene &scene, NodeKey child, NodeKey target) {
  return target.group && (!child.group || !descends_from(scene, target.id, child.id)) &&
         ordinary_path(scene, target.id);
}

size_t node_page(const Scene &scene, NodeKey key, std::optional<uint64_t> scope = {}) {
  if (!key.id || (key.group && scope == key.id)) return 0;
  const auto group_count = [&](auto end) {
    return scope ? std::ranges::count(scene.groups().begin(), end, *scope, &SceneGroup::parent)
                 : end - scene.groups().begin();
  };
  if (key.group) {
    const auto at = std::ranges::find(scene.groups(), key.id, &SceneGroup::id);
    return size_t(group_count(at)) / graph_page_size;
  }
  const auto at = std::ranges::find(scene.objects(), key.id, &SculptObject::id);
  const auto index = group_count(scene.groups().end()) +
      (scope ? std::ranges::count(scene.objects().begin(), at, *scope, &SculptObject::group)
             : at - scene.objects().begin());
  return size_t(index) / graph_page_size;
}

size_t object_node_page(const Scene &scene, const SculptObject &object, std::optional<uint64_t> scope) {
  return node_page(scene, {object.id, false}, scope == object.group ? scope : std::nullopt);
}

uint64_t parent_of(const Scene &scene, NodeKey key) {
  return key.group ? scene.group(key.id).parent : scene.object(key.id).group;
}

bool graph_anchor(NodeKey key, std::optional<uint64_t> scope) {
  return key.group && key.id == scope.value_or(0);
}

void restore_history_graph(const Scene &before, const Scene &after, std::optional<NodeKey> &selected,
                           std::optional<uint64_t> &scope, size_t &page, bool follow_active) {
  // The first visit to Nodes should start on the active object at that time.
  if (!selected && !follow_active) return;
  if (follow_active || !selected || !exists(after, *selected)) {
    selected = NodeKey{after.active().id, false};
  } else {
    // Keep an intentionally paged-away card and a scoped group anchor where they were.
    const auto key = *selected;
    if (!exists(before, key) || graph_anchor(key, scope)) return;
    if (scope && (!key.id || parent_of(before, key) != *scope)) return;
    if (node_page(before, key, scope) != page) return;
  }
  if (scope) {
    const auto parent = parent_of(after, *selected);
    scope = parent ? std::optional{parent} : std::nullopt;
  }
  page = node_page(after, *selected, scope);
}

CanvasTransform &local(Scene &scene, NodeKey key) {
  return key.group ? scene.group(key.id).transform : scene.object(key.id).transform;
}

auto &affine_edit(Scene &scene, NodeKey key) {
  return key.group ? scene.group(key.id).affine_edit : scene.object(key.id).affine_edit;
}

bool valid_grip(const SpatialHand &hand) {
  return hand.kind == DeviceKind::Controller && hand.tracked.valid && ob::finite(hand.tracked.grip);
}

ob::Vec3 vector(AffineVector p) {
  return {float(p[0]), float(p[1]), float(p[2])};
}

constexpr std::array transform_edits{Edit::Move, Edit::Rotate, Edit::Scale};

bool has_affine_group(const std::vector<SceneGroup> &path) {
  return std::ranges::any_of(path, [](const auto &group) { return bool(group.affine_edit); });
}

AffineTransform group_matrix(const std::vector<SceneGroup> &path) {
  AffineTransform result;
  for (const auto &group : path) result = result * group_local_matrix(group);
  return result;
}

CanvasTransform group_pose(const std::vector<SceneGroup> &path) {
  CanvasTransform result;
  for (const auto &group : path) result = ob::compose(result, group.transform);
  return result;
}

void reparent(Scene &scene, NodeKey key, uint64_t parent) {
  auto old_path = scene.group_path(parent_of(scene, key));
  auto new_path = scene.group_path(parent);
  auto &edit = affine_edit(scene, key);
  auto &transform = local(scene, key);
  if (edit || has_affine_group(old_path) || has_affine_group(new_path)) {
    const auto prefix = group_matrix(new_path).inverse() * group_matrix(old_path);
    edit = std::make_shared<const NativeAffineEdit>(edit ? prefix * edit->matrix() : prefix);
  } else {
    transform = ob::compose(ob::compose(ob::inverse(group_pose(new_path)), group_pose(old_path)), transform);
    validate_transform(transform);
  }
  if (key.group) scene.group(key.id).parent = parent;
  else scene.object(key.id).group = parent;
}

ob::Vec3 selection_pivot(const Scene &scene, std::span<const uint64_t> ids) {
  AffineVector sum{};
  for (const auto id : ids) {
    const auto at = scene.world_matrix(id).point({});
    for (size_t i = 0; i < sum.size(); ++i) sum[i] += at[i];
  }
  for (auto &value : sum) value /= double(ids.size());
  return vector(sum);
}

void transform_selection(Scene &draft, std::span<const uint64_t> ids, CanvasTransform delta) {
  const auto matrix = affine_similarity(delta);
  for (const auto id : ids) {
    auto &object = draft.object(id);
    const auto path = draft.group_path(object.group);
    if (object.affine_edit || has_affine_group(path)) {
      const auto parent = group_matrix(path);
      auto prefix = parent.inverse() * matrix * parent;
      if (object.affine_edit) prefix = prefix * object.affine_edit->matrix();
      object.affine_edit = std::make_shared<const NativeAffineEdit>(prefix);
    } else {
      const auto parent = group_pose(path);
      object.transform = ob::compose(ob::inverse(parent), ob::compose(delta, ob::compose(parent, object.transform)));
      validate_transform(object.transform);
    }
  }
}

CanvasTransform selection_step(int action, TransformMode mode, ob::Vec3 pivot) {
  CanvasTransform delta;
  if (mode == TransformMode::Scale) {
    delta.scale = action == ScaleUp ? 1.1f : 1.f / 1.1f;
  } else {
    const auto axis = (action - XDown) / 2;
    const float direction = (action - XDown) % 2 ? 1.f : -1.f;
    if (mode == TransformMode::Move) {
      const std::array axes{&delta.position.x, &delta.position.y, &delta.position.z};
      *axes[axis] = direction * .05f;
      return delta;
    }
    constexpr float half_step = std::numbers::pi_v<float> / 24.f;
    delta.orientation.w = std::cos(half_step);
    const std::array axes{&delta.orientation.x, &delta.orientation.y, &delta.orientation.z};
    *axes[axis] = direction * std::sin(half_step);
  }
  delta.position = pivot - ob::rotate(delta.orientation, pivot * delta.scale);
  return delta;
}

std::string decimal_value(float value) {
  char text[64];
  const auto written = std::to_chars(text, text + sizeof(text), value, std::chars_format::fixed);
  if (written.ec != std::errc{}) throw std::logic_error("Cannot format the node transform");
  return std::string(text, written.ptr);
}

ob::Quat rotation_delta(const std::array<float, 3> &degrees) {
  ob::Quat turn{};
  for (size_t i = 0; i < degrees.size(); ++i) {
    const float half_angle = degrees[i] * (std::numbers::pi_v<float> / 360.f);
    if (!half_angle) continue;
    ob::Quat axis{0, 0, 0, std::cos(half_angle)};
    const std::array components{&axis.x, &axis.y, &axis.z};
    *components[i] = std::sin(half_angle);
    turn = ob::multiply(axis, turn);
  }
  return turn;
}

std::optional<Scene> proposed_node_transform(const Scene &scene, NodeTransformValues &draft) {
  draft.error.clear();
  const auto mode = draft.mode;
  const bool scale = mode == TransformMode::Scale;
  std::array<float, 3> values{};
  for (size_t i = 0; i < (scale ? 1u : values.size()); ++i) {
    const auto &value = draft.values[i];
    const auto end = value.data() + value.size();
    const auto parsed = std::from_chars(value.data(), end, values[i], std::chars_format::fixed);
    if (parsed.ec != std::errc{} || parsed.ptr != end || !std::isfinite(values[i])) {
      draft.component = i;
      draft.error = "Enter a finite decimal value";
      return {};
    }
  }
  if (scale && values[0] <= 0.f) {
    draft.error = "Scale must be positive";
    return {};
  }
  if (mode == TransformMode::Rotate)
    for (auto &value : values) value = std::remainder(value, 360.f);

  const bool batch = !draft.selection.empty();
  const auto key = draft.node;
  const auto current = batch ? CanvasTransform{} :
      (key.group ? scene.group(key.id).transform : scene.object(key.id).transform);
  if ((mode == TransformMode::Rotate && values == std::array<float, 3>{}) ||
      (scale && values[0] == current.scale) ||
      (mode == TransformMode::Move && values == std::array{current.position.x, current.position.y, current.position.z}))
    return {};

  Scene candidate = scene;
  const ob::Vec3 offset{values[0], values[1], values[2]};
  const ob::Quat turn = mode == TransformMode::Rotate ? rotation_delta(values) : ob::Quat{};
  if (batch) {
    CanvasTransform delta;
    const auto pivot = selection_pivot(scene, draft.selection);
    if (mode == TransformMode::Move) {
      validate_transform({pivot + offset, {}, 1.f});
      delta.position = offset;
    } else {
      delta.orientation = turn;
      delta.scale = scale ? values[0] : 1.f;
      validate_transform({pivot, turn, delta.scale});
      delta.position = pivot - ob::rotate(turn, pivot * delta.scale);
    }
    transform_selection(candidate, draft.selection, delta);
  } else {
    auto &placement = local(candidate, key);
    if (mode == TransformMode::Move) placement.position = offset;
    else if (scale) placement.scale = values[0];
    else placement.orientation = ob::multiply(turn, placement.orientation);
    validate_transform(placement);
  }
  return candidate;
}
} // namespace

std::array<uint64_t, 4> Document::spatial_workspace_source_locked() const {
  return {state_.generation, state_.revision, content_, state_.edit_authority};
}

bool Document::can_edit_spatial_node_locked(spatial_workspace::NodeKey key) const {
  if (!key.id || !exists(scene_, key) || !spatial_workspace_ready_locked()) return false;
  const auto editable_object = [&](const SculptObject &object) {
    return object_editable_locked(object.id) && !object.appearance && !object.rig_source &&
        (!object.material_bindings || !object.material_bindings->uv_origin ||
         !object.material_bindings->uv_origin->appearance);
  };
  if (!key.group) {
    const auto &object = scene_.object(key.id);
    return ordinary_path(scene_, object.group) && editable_object(object);
  }
  if (!ordinary_path(scene_, key.id)) return false;
  for (const auto &group : scene_.groups())
    if (protected_group(group) && descends_from(scene_, group.parent, key.id)) return false;
  for (const auto &object : scene_.objects())
    if (descends_from(scene_, object.group, key.id) && !editable_object(object)) return false;
  return true;
}

void Document::restore_spatial_graph_location_locked(NodeGraph &graph, const TrayLocation &location) const {
  graph.transform_mode = location.transform_mode;
  graph.selecting = location.graph_selecting;
  if (location.active_object != scene_.active().id || !location.node || !exists(scene_, *location.node)) return;
  graph.selected = location.node;
  graph.page = location.graph_page;
  if (!location.children_of) return;
  const NodeKey anchor{*location.children_of, true};
  const auto key = *location.node;
  if (exists(scene_, anchor) && (key == anchor || (key.id && parent_of(scene_, key) == anchor.id)))
    graph.children_of = anchor.id;
  else graph.page = node_page(scene_, key);
}

void Document::focus_spatial_graph_node_locked(NodeKey key) {
  if (!exists(scene_, key)) return;
  auto &graph = state_.workspace->graph;
  graph.selected = key;
  graph.children_of.reset();
  graph.page = node_page(scene_, key);
  graph.selecting = false;
  graph.notice.clear();
}

void Document::reveal_spatial_active_node_locked() {
  auto &graph = state_.workspace->graph;
  const auto group = scene_.active().group;
  if (graph.children_of && graph.children_of != group)
    graph.children_of = group ? std::optional{group} : std::nullopt;
  finish_spatial_node_operation_locked(false);
  graph.notice.clear();
}

bool Document::can_activate_spatial_object_locked(const SculptObject &object) const {
  return object.id != scene_.active().id && object.visible && !object.locked &&
      !(state_.isolate_held && state_.held_object && state_.held_object != object.id);
}

void Document::activate_spatial_object_locked(uint64_t id) {
  if (id == scene_.active().id) return;
  if (state_.selection_focus) select_objects_locked(std::span{&id, 1}, ObjectSelection::Extend);
  else select_object_locked(id);
}

void Document::reveal_spatial_selection_node_locked(NodeKey key) {
  if (!key.id || !exists(scene_, key)) return;
  for (auto parent = parent_of(scene_, key); parent; parent = scene_.group(parent).parent)
    std::erase(state_.collapsed_groups, parent);
  state_.workspace->selection_tray.reveal_pending = key;
}

void Document::finish_topology_tray_locked(DraftContext draft, uint64_t previous, bool keep_functions_latches) {
  const auto &active = scene_.active();
  const bool cut = draft.kind == Draft::Cut;
  if (auto &location = state_.workspace_location; location && location->draft == draft &&
      location->generation == state_.generation &&
      (location->topology_return_to_nodes || (cut && location->page == Page::Functions))) {
    if (location->topology_return_to_nodes) location->page = Page::Nodes;
    location->draft = {};
    location->topology_return_to_nodes = false;
    if (active.id != previous) {
      location->active_object = active.id;
      location->node = NodeKey{active.id, false};
      location->children_of = cut ? std::optional{active.group} : std::nullopt;
      location->graph_page = object_node_page(scene_, active, location->children_of);
    }
  }
  auto &view = state_.workspace;
  if (!view || view->draft != draft) return;
  if (view->topology_return_to_nodes) {
    view->page = Page::Nodes;
    if (active.id != previous) {
      if (cut) {
        view->graph.children_of = active.group;
        finish_spatial_node_operation_locked(true);
      } else focus_spatial_graph_node_locked({active.id, false});
    }
    state_.workspace_release = true;
  } else {
    if (view->page != Page::Functions || (keep_functions_latches && !view->functions_work)) return;
    if (cut && active.id != previous) {
      view->graph.children_of = active.group;
      finish_spatial_node_operation_locked(false);
    }
    if (!keep_functions_latches) state_.workspace_release = true;
  }
  view->draft = {};
  view->topology_return_to_nodes = false;
  view->retopology_pointer.reset();
  view->cut_placing.reset();
  view->cut_press.reset();
  view->cut_committing = false;
  view->hover.fill(-1);
}

void Document::update_spatial_nodes_locked() {
  auto &view = *state_.workspace;
  auto &graph = view.graph;
  const auto source = spatial_workspace_source_locked();
  if (graph.card_press && (graph.card_press->source != source ||
      (graph.card_press->action == MakeActive && graph.card_press->activation_epoch != state_.input_epoch)))
    graph.card_press.reset();
  if (graph.editor_press && (graph.editor_press->source != source || graph.selected != graph.editor_press->key))
    graph.editor_press.reset();
  if ((graph.move && graph.move->source != source) || (graph.link && !spatial_node_link_current_locked(graph))) {
    graph.move.reset();
    cancel_spatial_node_link_locked();
    graph.notice = "Scene changed. Start the edit again.";
  }
  if (graph.children_of && !exists(scene_, {*graph.children_of, true})) graph.children_of.reset();
  if (!graph.selected || !exists(scene_, *graph.selected)) {
    graph.selected = NodeKey{scene_.active().id, false};
    graph.children_of.reset();
    graph.page = node_page(scene_, *graph.selected);
  }
  const auto &groups = scene_.groups();
  const auto &objects = scene_.objects();
  const auto scope = graph.children_of;
  const bool ready = spatial_workspace_ready_locked();
  const auto count = scope
      ? size_t(std::ranges::count(groups, *scope, &SceneGroup::parent) +
               std::ranges::count(objects, *scope, &SculptObject::group))
      : groups.size() + (graph.link ? 0 : objects.size());
  graph.can_add_group = groups.size() < 128 && ready &&
                        (!scope || ordinary_path(scene_, *scope));
  graph.can_add_sculpt = !graph.link && !graph.drag && !graph.selecting && objects.size() < 256 &&
      ready && !(state_.isolate_held && state_.held_object) &&
      (!scope || ordinary_path(scene_, *scope));
  graph.pages = std::max(size_t(1), (count + graph_page_size - 1) / graph_page_size);
  graph.page = std::min(graph.page, graph.pages - 1);
  const auto pick = *graph.selected;
  graph.selection_count = graph.selecting ? state_.selected_objects.size() : 0;
  graph.editable = graph.selecting ? graph.selection_count &&
      std::ranges::all_of(state_.selected_objects, [&](uint64_t id) {
        return can_edit_spatial_node_locked({id, false});
      }) : can_edit_spatial_node_locked(pick);
  if (graph.selecting && !graph.editable) graph.can_add_group = false;
  if (graph.values && !spatial_node_values_current_locked(graph)) {
    graph.values.reset();
    graph.notice = "Scene changed. Open Set values again.";
  }
  graph.has_shape_nodes = false;
  graph.has_joint_nodes = false;
  graph.has_material_nodes = false;
  graph.can_edit_uv = graph.can_edit_polygons = graph.can_retopologize = graph.can_cut = graph.can_remesh = false;
  graph.can_sculpt = false;
  graph.can_paint = false;
  graph.can_activate = false;
  if (!pick.group) {
    const auto &object = scene_.object(pick.id);
    graph.can_sculpt = !graph.selecting && !graph.link && !graph.drag && !graph.move && ready &&
        !state_.selection_mode && !state_.weights.enabled && !object.texture_sets &&
        sculpt_volume_editable_locked(object) && (object.volume->sculpt_settings().mask_edit || object.volume->editable_layer());
    graph.can_paint = ready && view.draft.kind == Draft::None && !graph.selecting && !graph.link &&
        !graph.drag && !graph.move && !graph.card_press && !graph.values && mounted_paint_field_editable_locked(object);
    const bool ready_card = ready && view.draft.kind == Draft::None && !graph.selecting && !graph.link &&
        !graph.drag && !graph.move && !graph.values;
    graph.can_activate = ready_card && can_activate_spatial_object_locked(object);
    if (ready_card && (object_editable_locked(object.id) || graph.can_activate)) {
      const bool isolated = state_.isolate_held && state_.held_object;
      graph.can_edit_uv = object.mesh_active && bool(object.painted);
      graph.can_edit_polygons = !polygon_closing_;
      graph.can_retopologize = !isolated && retopology_source_supported_locked(object);
      graph.can_cut = !state_.shape_sculpt && cut_source_supported_locked(object);
      graph.can_remesh = std::ranges::any_of(remesh_modes, [&](const auto &mode) {
        return (!isolated || mode.parameter == VrParameter::SculptResolution) &&
            remesh_source_supported_locked(mode.parameter, object);
      });
    }
    graph.has_material_nodes = object.mesh_active && object.painted;
    graph.has_shape_nodes = object.mesh_active && object.painted &&
        ((object.visible && !object.locked) ||
         (object.deformation && object.deformation->morphs && !object.deformation->morphs->targets.empty()));
    graph.has_joint_nodes = object.mesh_active && object.painted && object.deformation && object.deformation->skeleton;
  }
  graph.has_children = pick.id && pick.group &&
      (std::ranges::find(groups, pick.id, &SceneGroup::parent) != groups.end() ||
       std::ranges::find(objects, pick.id, &SculptObject::group) != objects.end());
  if (pick.id) {
    const auto parent = parent_of(scene_, pick);
    graph.name = pick.group ? scene_.group(pick.id).name : scene_.object(pick.id).name;
    graph.parent = parent ? scene_.group(parent).name : "Scene root";
    graph.transform = local(scene_, pick);
    graph.affine = pick.group ? bool(scene_.group(pick.id).affine_edit) : bool(scene_.object(pick.id).affine_edit);
  } else {
    graph.name = "Scene root";
    graph.parent.clear();
    graph.transform = {};
    graph.affine = false;
  }
  if (graph.drag && (graph.drag->source != source || !graph.editable)) {
    graph.drag.reset();
    graph.notice = "Scene changed. Start the transform again.";
  }
  if (graph.drag && graph.drag->moved) {
    const auto &drag = *graph.drag;
    graph.transform = drag.preview;
    const auto matrix = affine_similarity(drag.delta);
    // The existing GPU draw packets take these immutable placement overrides.
    // The authored scene and the geometry worker still use their accepted pose.
    for (size_t i = 0; i < state_.objects.size(); ++i) {
      if (!drag.objects.test(i)) continue;
      auto &display = state_.objects[i];
      if (display.affine_world) display.affine_world = matrix * *display.affine_world;
      else display.world_transform = ob::compose(drag.delta, display.world_transform);
    }
  }
  if (graph.values && graph.values->preview) {
    for (const auto &placement : *graph.values->preview) {
      auto &display = state_.objects[placement.object];
      if (const auto *affine = std::get_if<AffineTransform>(&placement.world)) {
        display.affine_world = *affine;
      } else {
        display.world_transform = std::get<CanvasTransform>(placement.world);
      }
    }
  }
  graph.nodes.clear();
  graph.nodes.reserve(graph_page_size + 1);
  if (scope) {
    const auto &group = scene_.group(*scope);
    graph.nodes.push_back({{group.id, true}, group.parent, group.name, {}, {}, true});
  } else graph.nodes.push_back({{}, 0, "Scene root", {}, {}, true});
  size_t cursor = 0;
  const auto start = graph.page * graph_page_size;
  const auto append = [&](NodeKey key, uint64_t parent, const std::string &name,
                          const std::optional<std::array<float, 2>> &position) {
    if (scope && parent != *scope) return;
    const auto index = cursor++;
    if (index < start || index >= start + graph_page_size) return;
    const auto slot = index - start;
    const std::array<float, 2> defaults{float(slot % 3) * .5f, float(slot / 3)};
    Node node{key, parent, name, position.value_or(defaults)};
    if (graph.link)
      node.parent_candidate = graph.selecting ? key.group && ordinary_path(scene_, key.id) : eligible_parent(scene_, pick, key);
    else if (!scope && parent) {
      const auto page = node_page(scene_, {parent, true});
      if (page != graph.page) node.parent_page = page;
    }
    graph.nodes.push_back(std::move(node));
  };
  for (const auto &group : groups) append({group.id, true}, group.parent, group.name, group.node_position);
  if (!graph.link) {
    for (const auto &object : objects) append({object.id, false}, object.group, object.name, object.node_position);
  }
  if (graph.can_activate && std::ranges::find(graph.nodes, pick, &Node::key) == graph.nodes.end())
    graph.can_activate = false;
  const NodeKey active{scene_.active().id, false};
  graph.can_show_active = view.draft.kind == Draft::None && !graph.selecting && !graph.link && !graph.drag &&
      !graph.move && !graph.values && !graph.card_press &&
      (pick != active || std::ranges::find(graph.nodes, active, &Node::key) == graph.nodes.end());
  if (graph.selecting && !graph.link) {
    std::array<uint64_t, 256> sorted_ids;
    const auto end = std::ranges::copy(state_.selected_objects, sorted_ids.begin()).out;
    std::sort(sorted_ids.begin(), end);
    const auto selected = [&](uint64_t id) { return std::binary_search(sorted_ids.begin(), end, id); };
    for (auto &node : graph.nodes) {
      if (!node.key.group) {
        if (selected(node.key.id)) node.membership = NodeMembership::Selected;
        continue;
      }
      size_t count = 0, marked = 0;
      for (const auto &object : objects) {
        const bool member = node.key.id ? descends_from(scene_, object.group, node.key.id) : object.visible;
        if (!member) continue;
        ++count;
        marked += selected(object.id);
      }
      if (marked) node.membership = marked == count ? NodeMembership::Selected : NodeMembership::Partial;
    }
  }
}

void Document::cancel_spatial_node_link_locked() {
  auto &graph = state_.workspace->graph;
  if (!graph.link) return;
  graph.page = graph.link->page;
  graph.children_of = graph.link->children_of;
  graph.link.reset();
  graph.card_press.reset();
}

void Document::update_spatial_node_actions_locked() {
  auto &view = *state_.workspace;
  auto &actions = view.node_actions;
  if (view.page != Page::Nodes && view.page != Page::NodeActions) return;
  if (view.page == Page::Nodes) {
    actions = {};
    if (view.graph.link || view.graph.drag) return;
    if (view.graph.selecting) {
      if (state_.selected_objects.empty()) return;
      actions.selection = state_.selected_objects;
      actions.target = {scene_.active().id, false};
    } else {
      if (!view.graph.selected || !view.graph.selected->id) return;
      actions.target = *view.graph.selected;
    }
  }
  const auto target = actions.target;
  if (!exists(scene_, target) || (!actions.selection.empty() && actions.selection != state_.selected_objects)) {
    actions = {};
    view.page = Page::Nodes;
    update_spatial_nodes_locked();
    update_spatial_node_actions_locked();
    return;
  }
  const auto source = spatial_workspace_source_locked();
  const auto work = actions.work.lock();
  const bool current_work = state_.asset_busy && work && work == asset_work_.load();
  actions.busy = current_work && actions.source == source;
  if (current_work && !actions.busy) actions.work.reset();
  if (actions.source != source && (actions.rename || actions.review)) {
    actions.rename.reset();
    actions.review.reset();
    actions.confirm_pointer.reset();
    actions.error = "Scene changed. Start the edit again.";
  }
  actions.source = source;
  const bool ready = spatial_workspace_ready_locked();
  const bool held_isolation = state_.isolate_held && state_.held_object;
  auto &enabled = actions.enabled;
  enabled = {};
  if (!actions.selection.empty()) {
    const auto count = actions.selection.size();
    actions.name = std::to_string(count) + (count == 1 ? " object selected" : " objects selected");
    const bool structural = ready && !held_isolation && std::ranges::all_of(actions.selection, [&](uint64_t id) {
      return can_edit_spatial_node_locked({id, false});
    });
    const bool can_lock = ready && (!held_isolation ||
        (count == 1 && actions.selection.front() == state_.held_object));
    for (const auto id : actions.selection) {
      const auto &object = scene_.object(id);
      if (ready) enabled[size_t(object.visible ? NodeAction::Visibility : NodeAction::Show)] = true;
      if (can_lock) enabled[size_t(object.locked ? NodeAction::Unlock : NodeAction::Lock)] = true;
    }
    enabled[size_t(NodeAction::Duplicate)] = structural && scene_.objects().size() + count <= 256;
    enabled[size_t(NodeAction::Delete)] = structural && count < scene_.objects().size();
  } else if (target.group) {
    const auto &group = scene_.group(target.id);
    actions.name = group.name;
    actions.destination = group.parent ? scene_.group(group.parent).name : "Scene root";
    const bool structural = ready && can_edit_spatial_node_locked(target);
    enabled[size_t(NodeAction::Rename)] = structural;
    enabled[size_t(NodeAction::Ungroup)] = structural && !held_isolation;
  } else {
    const auto &object = scene_.object(target.id);
    actions.name = object.name;
    actions.visible = object.visible;
    actions.locked = object.locked;
    const bool structural = ready && can_edit_spatial_node_locked(target);
    enabled[size_t(NodeAction::Rename)] = ready && object_editable_locked(target.id);
    enabled[size_t(NodeAction::Visibility)] = ready;
    enabled[size_t(NodeAction::Lock)] = ready && (!held_isolation || state_.held_object == target.id);
    enabled[size_t(NodeAction::Duplicate)] = structural && !held_isolation && scene_.objects().size() < 256;
    enabled[size_t(NodeAction::Delete)] = structural && scene_.objects().size() > 1;
  }
  actions.available = std::ranges::any_of(enabled, std::identity{});
}

void Document::finish_spatial_node_operation_locked(bool return_to_nodes) {
  auto &view = *state_.workspace;
  const auto &object = scene_.active();
  const NodeKey active{object.id, false};
  view.node_actions.target = active;
  if (!view.node_actions.selection.empty()) view.node_actions.selection = state_.selected_objects;
  view.graph.selected = active;
  if (return_to_nodes) view.page = Page::Nodes;
  if (view.graph.children_of != object.group) view.graph.children_of.reset();
  view.graph.page = object_node_page(scene_, object, view.graph.children_of);
}

void Document::finish_spatial_node_actions_locked(const std::shared_ptr<AssetWork> &work, const Scene &before,
                                                 uint64_t authority) {
  const auto edit = work->scene_edit;
  if (edit != Edit::Ungroup && edit != Edit::DeleteObject && edit != Edit::DuplicateObject) return;
  auto &view = state_.workspace;
  auto &location = state_.workspace_location;
  const bool mounted = view && view->page == Page::NodeActions && view->node_actions.work.lock() == work;
  const bool parked = location && location->node_actions && location->generation == state_.generation &&
      location->active_object == before.active().id && location->node_actions->source[3] == authority &&
      location->node_actions->work.lock() == work;
  if (!mounted && !parked) return;
  const auto &active = scene_.active();
  if (edit == Edit::Ungroup) {
    const auto target = mounted ? view->node_actions.target : location->node_actions->target;
    const auto parent = before.group(target.id).parent;
    const auto scope = parent ? std::optional{parent} : std::nullopt;
    if (mounted) {
      focus_spatial_graph_node_locked({parent, true});
      view->graph.children_of = scope;
      view->graph.page = 0;
      view->page = Page::Nodes;
      state_.workspace_release = true;
    }
    if (parked) {
      location->node = NodeKey{parent, true};
      location->children_of = scope;
      location->graph_page = 0;
      location->graph_selecting = false;
    }
  } else {
    if (mounted) {
      finish_spatial_node_operation_locked(edit == Edit::DeleteObject);
      if (edit == Edit::DeleteObject) state_.workspace_release = true;
    }
    if (parked) {
      location->node = NodeKey{active.id, false};
      if (location->children_of != active.group) location->children_of.reset();
      location->graph_page = object_node_page(scene_, active, location->children_of);
    }
  }
  if (parked) {
    location->node_actions.reset();
    location->active_object = active.id;
    location->content = content_;
  }
}

void Document::focus_spatial_history_result_locked(const Scene &before, bool branch_restore,
                                                    size_t restored_shape) {
  auto &view = state_.workspace;
  const auto &active = scene_.active();
  const auto &previous = before.active();
  const bool active_changed = active.id != previous.id;
  if (!view) {
    auto &location = state_.workspace_location;
    if (!location || location->draft.kind != Draft::None || location->generation != state_.generation) return;
    const bool follow_active = branch_restore || location->active_object != active.id;
    if (follow_active && object_nodes_page(location->page)) location->page = Page::Nodes;
    if (follow_active && location->history_return_graph && object_nodes_page(location->history_return_graph->page))
      location->history_return_graph.reset();
    restore_history_graph(before, scene_, location->node, location->children_of, location->graph_page, follow_active);
    location->active_object = active.id;
    return;
  }
  if (branch_restore || active_changed || previous.mesh_active != active.mesh_active) {
    // Branches can reuse layer IDs, shape names and joint slots after their fork.
    view->paint_target.reset();
    view->sculpt_target.reset();
    view->shape_brush.object.reset();
    view->weight_paint.object.reset();
  } else {
    if (view->shape_brush.object) {
      const auto keys = [](const SculptObject &object) -> const MorphSet * {
        return object.deformation && object.deformation->morphs ? &*object.deformation->morphs : nullptr;
      };
      const auto *from = keys(previous);
      const auto *to = keys(active);
      if (!from || !to || from->topology != to->topology || state_.morph_target >= from->targets.size() ||
          restored_shape >= to->targets.size() || from->targets[state_.morph_target].name != to->targets[restored_shape].name)
        view->shape_brush.object.reset();
    }
    if (view->weight_paint.object) {
      const auto bones = [](const SculptObject &object) -> std::span<const Bone> {
        if (!object.deformation || !object.deformation->skeleton) return {};
        return object.deformation->skeleton->bones;
      };
      // Joint selection and weight locks are indexed by the rig's ordered bones.
      if (!std::ranges::equal(bones(previous), bones(active), [](const Bone &a, const Bone &b) {
            return a.name == b.name && a.parent == b.parent && a.deform == b.deform;
          }))
        view->weight_paint.object.reset();
    }
  }
  if (view->draft.kind != Draft::None) return;
  const bool timeline = view->page == Page::History;
  const bool selection = view->page == Page::Selection;
  if (timeline) view->history.page = history_follow_current;
  if ((branch_restore || active_changed) && view->history.return_graph &&
      object_nodes_page(view->history.return_graph->page))
    view->history.return_graph.reset();
  if (selection) {
    view->selection_tray.node_target.reset();
    reveal_spatial_selection_node_locked({active.id, false});
  }
  const bool replace_object_editor = object_nodes_page(view->page) &&
      (branch_restore || (active_changed && view->object_nodes.object == previous.id));
  if (replace_object_editor || (branch_restore && view->page == Page::NodeActions)) view->page = Page::Nodes;
  if (branch_restore || replace_object_editor) view->object_nodes = {};
  auto &graph = view->graph;
  const bool follow_active = branch_restore || replace_object_editor ||
      (active_changed && (timeline || selection || graph.selected == NodeKey{previous.id, false}));
  cancel_spatial_node_link_locked();
  restore_history_graph(before, scene_, graph.selected, graph.children_of, graph.page, follow_active);
  if (follow_active) graph.notice.clear();
}

void Document::finish_spatial_remesh_locked(const std::shared_ptr<AssetWork> &work, uint64_t previous) {
  const auto &active = scene_.active();
  if (auto &view = state_.workspace; view && view->page == Page::Remesh && view->remesh.work.lock() == work) {
    if (view->remesh.back == Page::Nodes) {
      if (active.id == previous) view->page = Page::Nodes;
      else finish_spatial_node_operation_locked(true);
      view->remesh = {};
      state_.workspace_release = true;
    } else {
      view->remesh.result = active.id;
      view->remesh.source = {};
    }
  } else if (auto &location = state_.workspace_location; location && location->generation == state_.generation &&
             location->active_object == previous && location->remesh && location->remesh->work.lock() == work) {
    auto &tray = *location->remesh;
    if (tray.back == Page::Functions) {
      location->active_object = active.id;
      location->content = content_;
      tray.result = active.id;
      tray.source = spatial_workspace_source_locked();
      tray.busy = false;
      tray.work.reset();
      return;
    }
    location->remesh.reset();
    if (active.id != previous) {
      location->active_object = active.id;
      location->node = NodeKey{active.id, false};
      if (location->children_of != active.group) location->children_of.reset();
      location->graph_page = object_node_page(scene_, active, location->children_of);
    }
  }
}

void Document::finish_spatial_sculpt_creation_locked(const std::shared_ptr<AssetWork> &work, uint64_t previous) {
  if (work->scene_edit != Edit::AddSculpt || previous == scene_.active().id) return;
  if (auto &view = state_.workspace; view && view->page == Page::AddSculpt && view->sculpt_creation.work.lock() == work) {
    view->sculpt_creation = {};
    finish_spatial_node_operation_locked(true);
    state_.workspace_release = true;
  }
  auto &location = state_.workspace_location;
  if (!location || location->generation != state_.generation || location->active_object != previous ||
      !location->sculpt_creation || location->sculpt_creation->source[3] != state_.edit_authority ||
      location->sculpt_creation->work.lock() != work) return;
  const auto &active = scene_.active();
  location->sculpt_creation.reset();
  location->node = NodeKey{active.id, false};
  location->active_object = active.id;
  location->content = content_;
  if (location->children_of != active.group) location->children_of.reset();
  location->graph_page = object_node_page(scene_, active, location->children_of);
}

void Document::finish_spatial_import_locked(const std::shared_ptr<AssetWork> &work, uint64_t previous) {
  if (work->scene_edit != Edit::ImportMesh) return;
  const auto &active = scene_.active();
  if (auto &view = state_.workspace; view && owns_spatial_import_locked(*view) && view->files.work.lock() == work) {
    view->files.rebase = true;
    if (active.id != previous) view->files.imported_object = active.id;
  }
  auto &location = state_.workspace_location;
  if (!location || !location->files || location->generation != state_.generation ||
      location->active_object != previous || location->files->source[3] != state_.edit_authority ||
      location->files->work.lock() != work) return;
  location->files.reset();
  location->page = Page::Nodes;
  location->node = NodeKey{active.id, false};
  location->active_object = active.id;
  location->content = content_;
  location->children_of = active.group ? std::optional{active.group} : std::nullopt;
  location->graph_page = object_node_page(scene_, active, location->children_of);
}

void Document::add_spatial_sculpt_locked(bool sphere) {
  auto &creation = state_.workspace->sculpt_creation;
  const auto parent = creation.parent;
  if (creation.source != spatial_workspace_source_locked() || !spatial_workspace_ready_locked() ||
      (state_.isolate_held && state_.held_object) || scene_.objects().size() >= 256 ||
      !ordinary_path(scene_, parent)) return;
  auto work = std::make_shared<AssetWork>();
  work->scene_edit = Edit::AddSculpt;
  creation.work = work;
  queue_scene_operation_locked("Add sculpt", [parent, sphere, work](Scene &draft, const auto &cancelled) {
    if (cancelled()) return;
    const auto &active = draft.active();
    // Imported affine placement supplies the anchor without skewing the new sculpt.
    auto placement = draft.has_affine_placement(active.id)
        ? CanvasTransform{vector(draft.world_matrix(active.id).point({})), {}, 1.f}
        : draft.world_transform(active.id);
    placement.position.x = std::min(100.f, placement.position.x + .6f);
    auto volume = sculpt_starter(sphere, active.volume->voxel_size(), .25f, cancelled);
    const auto id = draft.add(sphere ? "Clay sphere" : "Empty sculpt", std::move(volume), placement);
    if (parent) reparent(draft, {id, false}, parent);
    work->selection_after = std::vector<uint64_t>{id};
  }, {state_.generation, state_.revision, scene_.active().id, state_.edit_authority}, {}, work);
}

void Document::manage_spatial_node_selection_locked(NodeAction kind) {
  auto &actions = state_.workspace->node_actions;
  const auto &selection = actions.selection;
  if (selection != state_.selected_objects) return;
  if (kind == NodeAction::Duplicate) {
    const auto work = std::make_shared<AssetWork>();
    work->scene_edit = Edit::DuplicateObject;
    actions.work = work;
    queue_scene_operation_locked("Duplicate selected objects",
        [selected = selection, work](Scene &draft, const auto &cancelled) {
      if (cancelled()) return;
      const auto previous = draft.active().id;
      std::vector<uint64_t> copies;
      copies.reserve(selected.size());
      uint64_t active_copy = 0;
      for (const auto id : selected) {
        if (cancelled()) return;
        const auto copy = draft.duplicate(id);
        copies.push_back(copy);
        if (id == previous) active_copy = copy;
      }
      transform_selection(draft, copies, {{.6f, 0, 0}, {}, 1});
      draft.select(active_copy ? active_copy : copies.back());
      work->selection_after = std::move(copies);
    }, {state_.generation, state_.revision, scene_.active().id, state_.edit_authority}, {}, work);
    return;
  }
  const bool visibility = kind == NodeAction::Visibility || kind == NodeAction::Show;
  const bool keep_held = kind == NodeAction::Show || kind == NodeAction::Unlock ||
      std::ranges::find(selection, state_.held_object) == selection.end();
  AuthorityTransition authority(*this);
  Scene draft = scene_;
  for (const auto id : selection) {
    auto &object = draft.object(id);
    if (visibility) object.visible = kind == NodeAction::Show;
    else object.locked = kind == NodeAction::Lock;
  }
  if (!keep_held) {
    invalidate_object_authority_locked();
    state_.held_object = 0;
  }
  auto before = std::exchange(scene_, std::move(draft));
  scene_changed_locked(std::move(before), visibility ? Edit::ObjectVisibility : Edit::ObjectLock);
  authority.commit();
}

void Document::spatial_node_manage_locked(int action, size_t pointer, bool released) {
  auto &view = *state_.workspace;
  auto &actions = view.node_actions;
  const auto target = actions.target;
  if (actions.source != spatial_workspace_source_locked() || !exists(scene_, target)) return;
  actions.error.clear();
  try {
    if (action == node_actions_back_hit) {
      if (actions.review) {
        actions.review.reset();
        actions.confirm_pointer.reset();
      }
      else view.page = Page::Nodes;
      return;
    }
    if (actions.review && action != node_actions_confirm_hit) return;
    if (action >= workspace_key_first) {
      if (!actions.rename || !actions.enabled[size_t(NodeAction::Rename)]) return;
      const auto pressed = actions.rename->press(action - workspace_key_first, false, 256, actions.error);
      if (pressed == detail::TextAction::Edit) return;
      if (pressed == detail::TextAction::Use && actions.rename->buffer.empty()) {
        actions.error = "Enter a name";
        return;
      }
      auto name = std::move(actions.rename->buffer);
      actions.rename.reset();
      if (pressed == detail::TextAction::Back || name == actions.name) return;
      Scene draft = scene_;
      if (target.group) draft.group(target.id).name = std::move(name);
      else draft.object(target.id).name = std::move(name);
      auto before = std::exchange(scene_, std::move(draft));
      scene_changed_locked(std::move(before), Edit::RenameNode);
      return;
    }
    if (action == node_actions_confirm_hit && !actions.review) return;
    const auto slot = action == node_actions_confirm_hit ? size_t(*actions.review) : size_t(action - first_slot);
    if (slot >= actions.enabled.size() || !actions.enabled[slot]) return;
    const auto kind = NodeAction(slot);
    if ((kind == NodeAction::Delete || kind == NodeAction::Ungroup) && !actions.review) {
      actions.review = kind;
      actions.pointer = pointer;
      return;
    }
    if (action == node_actions_confirm_hit && !released) {
      actions.confirm_pointer = pointer;
      return;
    }
    if (kind == NodeAction::Delete) {
      const bool batch = !actions.selection.empty();
      auto removed = batch ? actions.selection : std::vector<uint64_t>{target.id};
      auto remaining = state_.selected_objects;
      std::erase_if(remaining, [&](uint64_t id) { return std::ranges::find(removed, id) != removed.end(); });
      const auto work = std::make_shared<AssetWork>();
      work->scene_edit = Edit::DeleteObject;
      actions.work = work;
      queue_scene_operation_locked(batch ? "Delete selected objects" : "Delete object",
          [removed = std::move(removed), remaining = std::move(remaining), batch, focus = state_.selection_focus, work]
          (Scene &draft, const auto &cancelled) mutable {
        if (cancelled()) return;
        const auto previous = draft.active().id;
        draft.erase_objects(removed);
        const bool active_removed = draft.active().id != previous;
        if (batch && active_removed && (!draft.active().visible || draft.active().locked)) {
          const auto editable = std::ranges::find_if(draft.objects(), [](const auto &object) {
            return object.visible && !object.locked;
          });
          if (editable != draft.objects().end()) draft.select(editable->id);
        }
        if (batch || (focus && active_removed)) remaining = {draft.active().id};
        work->selection_after = std::move(remaining);
      }, {state_.generation, state_.revision, scene_.active().id, state_.edit_authority}, {}, work);
      actions.review.reset();
      return;
    }
    if (!actions.selection.empty()) {
      manage_spatial_node_selection_locked(kind);
      return;
    }
    switch (kind) {
      case NodeAction::Rename:
        actions.rename.emplace().open(actions.name);
        return;
      case NodeAction::Ungroup: {
        const auto work = std::make_shared<AssetWork>();
        work->scene_edit = Edit::Ungroup;
        work->selection_after = state_.selected_objects;
        actions.work = work;
        actions.review.reset();
        queue_scene_operation_locked("Ungroup", [id = target.id](Scene &draft, const auto &cancelled) {
          const auto parent = draft.group(id).parent;
          for (const auto &group : draft.groups()) {
            if (cancelled()) return;
            if (group.parent == id) reparent(draft, {group.id, true}, parent);
          }
          for (const auto &object : draft.objects()) {
            if (cancelled()) return;
            if (object.group == id) reparent(draft, {object.id, false}, parent);
          }
          if (!cancelled()) draft.erase_group(id, false);
        }, {state_.generation, state_.revision, scene_.active().id, state_.edit_authority}, {}, work);
        return;
      }
      case NodeAction::Duplicate: {
        const auto work = std::make_shared<AssetWork>();
        work->scene_edit = Edit::DuplicateObject;
        actions.work = work;
        queue_scene_operation_locked("Duplicate object", [id = target.id](Scene &scene, const auto &cancelled) {
          if (cancelled()) return;
          auto &copy = scene.object(scene.duplicate(id));
          copy.transform.position.x = std::min(100.f, copy.transform.position.x + .6f);
        }, {state_.generation, state_.revision, scene_.active().id, state_.edit_authority}, {}, work);
        return;
      }
      default: break;
    }
    AuthorityTransition authority(*this);
    Scene draft = scene_;
    auto &object = draft.object(target.id);
    const bool visibility = kind == NodeAction::Visibility;
    if (visibility) object.visible = !object.visible;
    else object.locked = !object.locked;
    if (visibility || (state_.held_object == target.id && object.locked)) {
      invalidate_object_authority_locked();
      if (state_.held_object == target.id) state_.held_object = 0;
    }
    auto before = std::exchange(scene_, std::move(draft));
    scene_changed_locked(std::move(before), visibility ? Edit::ObjectVisibility : Edit::ObjectLock);
    authority.commit();
  } catch (const std::exception &error) {
    if (state_.workspace) state_.workspace->node_actions.error = error.what();
  }
}

void Document::spatial_node_action_locked(int action, size_t pointer, const PanelRayHit &hit) {
  auto &view = *state_.workspace;
  auto &graph = view.graph;
  graph.notice.clear();
  if (action == MakeActive) {
    if (graph.can_activate)
      graph.card_press = NodeCardPress{spatial_workspace_source_locked(), *graph.selected, pointer, action, false,
                                      state_.input_epoch};
    return;
  }
  if (action == AddSculpt) {
    if (!graph.can_add_sculpt) return;
    auto &creation = view.sculpt_creation;
    creation = {};
    creation.source = spatial_workspace_source_locked();
    creation.parent = graph.children_of.value_or(0);
    creation.destination = creation.parent ? scene_.group(creation.parent).name : "Scene root";
    view.page = Page::AddSculpt;
    return;
  }
  if (action == SelectObjects) {
    if (graph.link || !spatial_workspace_ready_locked()) return;
    graph.selecting = !graph.selecting;
    if (graph.selecting && !state_.selection_focus) {
      const auto active = scene_.active().id;
      if (state_.selected_objects.empty()) select_objects_locked(std::span<const uint64_t>(&active, 1), ObjectSelection::Replace);
      else select_objects_locked(state_.selected_objects, ObjectSelection::Replace);
    }
    return;
  }
  if (action == ClearObjects) {
    if (graph.selecting && !graph.link) select_objects_locked({}, ObjectSelection::Replace);
    return;
  }
  if (action == PageBack || action == PageForward) {
    if (action == PageBack && graph.page) --graph.page;
    if (action == PageForward && graph.page + 1 < graph.pages) ++graph.page;
    return;
  }
  if (action >= graph_first_node) {
    const auto node = graph.nodes.at(size_t(action - graph_first_node));
    if (graph.link || graph.selecting) {
      if (graph.link && !node.parent_candidate) {
        graph.notice = "Choose an eligible parent group or Scene root.";
        return;
      }
      graph.card_press = NodeCardPress{spatial_workspace_source_locked(), node.key, pointer, action, bool(graph.link)};
      return;
    }
    graph.selected = node.key;
    if (!node.anchor && node.key.id) {
      graph.move = NodeGesture{spatial_workspace_source_locked(), node.key, pointer, node.position,
          {hit.u, hit.v}, node.position};
    }
    return;
  }
  if (action == ShowParent || action == ShowChildren) {
    if (graph.link || !graph.selected) return;
    const auto key = *graph.selected;
    if (action == ShowParent && key.id) {
      graph.selected = NodeKey{parent_of(scene_, key), true};
      if (graph.selected->id || graph.children_of) graph.page = node_page(scene_, *graph.selected);
      graph.children_of.reset();
    } else if (action == ShowChildren) {
      if (graph.has_children && graph.children_of != key.id) {
        graph.children_of = key.id;
        graph.page = 0;
      } else if (graph.children_of) {
        graph.children_of.reset();
        graph.page = node_page(scene_, key);
      }
    }
    return;
  }
  if (action == AddGroup) {
    if (graph.link || !graph.can_add_group) return;
    const auto prior = graph.selected;
    const auto prior_page = graph.page;
    try {
      Scene draft = scene_;
      const auto parent = graph.children_of.value_or(0);
      CanvasTransform pose;
      if (graph.selecting) {
        const auto pivot = selection_pivot(scene_, state_.selected_objects);
        pose.position = vector(group_matrix(scene_.group_path(parent)).inverse().point({pivot.x, pivot.y, pivot.z}));
      }
      const auto id = draft.add_group("Group", pose, parent);
      draft.group(id).name += " " + std::to_string(id);
      if (graph.selecting)
        for (const auto object : state_.selected_objects) reparent(draft, {object, false}, id);
      graph.selected = NodeKey{id, true};
      graph.page = graph.children_of
          ? size_t(std::ranges::count(draft.groups(), *graph.children_of, &SceneGroup::parent) - 1) / graph_page_size
          : node_page(draft, {id, true});
      auto before = std::exchange(scene_, std::move(draft));
      scene_changed_locked(std::move(before), graph.selecting ? Edit::GroupSelection : Edit::Group);
    } catch (const std::invalid_argument &) {
      auto &restored = state_.workspace->graph;
      restored.selected = prior;
      restored.page = prior_page;
      restored.notice = "The new group would exceed the placement limits.";
    }
    return;
  }
  if (action >= MoveMode && action <= ScaleMode) {
    if (!graph.link) graph.transform_mode = TransformMode(action - MoveMode);
    return;
  }
  if (!graph.selected || !graph.editable) return;
  if (action == Parent) {
    if (graph.link) cancel_spatial_node_link_locked();
    else {
      graph.link = NodeLink{spatial_workspace_source_locked(), *graph.selected,
          graph.selecting ? state_.selected_objects : std::vector<uint64_t>{}, graph.page, graph.children_of};
      graph.children_of.reset();
      const auto parent = graph.selecting ? scene_.active().group : parent_of(scene_, *graph.selected);
      graph.page = node_page(scene_, {parent, true});
    }
    return;
  }
  if (graph.link) return;
  if (action == SetTransformValues) {
    open_spatial_node_values_locked();
    return;
  }
  if (action == DragTransform) {
    begin_spatial_node_drag_locked(pointer);
    return;
  }
  if (graph.selecting) {
    const bool step = graph.transform_mode == TransformMode::Scale ? action == ScaleUp || action == ScaleDown :
        action >= XDown && action <= ZUp;
    if (!step) return;
    try {
      Scene draft = scene_;
      const auto pivot = selection_pivot(scene_, state_.selected_objects);
      transform_selection(draft, state_.selected_objects, selection_step(action, graph.transform_mode, pivot));
      auto before = std::exchange(scene_, std::move(draft));
      scene_changed_locked(std::move(before), transform_edits[size_t(graph.transform_mode)]);
    } catch (const std::invalid_argument &) {
      state_.workspace->graph.notice = "The selection would exceed the placement limits.";
    }
    return;
  }
  const auto key = *graph.selected;
  Scene draft = scene_;
  auto &transform = local(draft, key);
  if (graph.transform_mode == TransformMode::Scale) {
    if (action != ScaleUp && action != ScaleDown) return;
    const auto next = std::clamp(action == ScaleUp ? transform.scale * 1.1f : transform.scale / 1.1f, .001f, 100.f);
    if (next == transform.scale) return;
    transform.scale = next;
  } else {
    if (action < XDown || action > ZUp) return;
    const int axis = (action - XDown) / 2;
    const float direction = (action - XDown) % 2 ? 1.f : -1.f;
    if (graph.transform_mode == TransformMode::Rotate) {
      constexpr float half_step = std::numbers::pi_v<float> / 24.f;
      ob::Quat delta{0, 0, 0, std::cos(half_step)};
      const std::array axes{&delta.x, &delta.y, &delta.z};
      *axes[axis] = direction * std::sin(half_step);
      transform.orientation = ob::multiply(delta, transform.orientation);
    } else {
      const std::array axes{&transform.position.x, &transform.position.y, &transform.position.z};
      auto &value = *axes[axis];
      const auto next = std::clamp(value + direction * .05f, -100.f, 100.f);
      if (value == next) return;
      value = next;
    }
  }
  try {
    auto before = std::exchange(scene_, std::move(draft));
    scene_changed_locked(std::move(before), transform_edits[size_t(graph.transform_mode)]);
  } catch (const std::invalid_argument &) {
    state_.workspace->graph.notice = "The transform would exceed the placement limits.";
  }
}

bool Document::spatial_node_values_current_locked(const NodeGraph &graph) const {
  const auto &values = *graph.values;
  return graph.editable && graph.selected == values.node && values.source == spatial_workspace_source_locked() &&
      (graph.selecting ? values.selection == state_.selected_objects : values.selection.empty());
}

void Document::open_spatial_node_values_locked() {
  auto &graph = state_.workspace->graph;
  NodeTransformValues draft{
    .source = spatial_workspace_source_locked(), .node = *graph.selected, .mode = graph.transform_mode,
    .selection = graph.selecting ? state_.selected_objects : std::vector<uint64_t>{},
    .values = {"0", "0", "0"}, .apply_pointer = {}, .preview = {}, .error = {}
  };
  if (draft.mode == TransformMode::Scale) {
    draft.values[0] = graph.selecting ? "1" : decimal_value(graph.transform.scale);
  } else if (draft.mode == TransformMode::Move && !graph.selecting) {
    const auto &p = graph.transform.position;
    draft.values = {decimal_value(p.x), decimal_value(p.y), decimal_value(p.z)};
  }
  graph.values = std::move(draft);
}

void Document::edit_spatial_node_values_locked(const SpatialFrame &frame, int action, size_t pointer) {
  auto &view = *state_.workspace;
  auto &graph = view.graph;
  auto &draft = *graph.values;
  if (!spatial_node_values_current_locked(graph)) {
    graph.values.reset();
    return;
  }
  if (const auto apply = draft.apply_pointer) {
    const auto &hand = frame.hands[*apply];
    if (!valid_grip(hand) || !hand.tracked.aimValid || !ob::finite(hand.tracked.aim) ||
        !std::isfinite(hand.tracked.trigger)) {
      draft.apply_pointer.reset();
      draft.preview.reset();
      view.ready[*apply] = false;
    } else if (hand.tracked.trigger <= .25f) {
      draft.apply_pointer.reset();
      draft.preview.reset();
      if (view.hover[*apply] == transform_value_apply) apply_spatial_node_values_locked();
    }
    return;
  }
  if (action == transform_value_cancel) {
    graph.values.reset();
  } else if (action == transform_value_apply) {
    preview_spatial_node_values_locked(pointer);
  } else if (action >= transform_value_axis_first && action < transform_value_key_first) {
    draft.component = size_t(action - transform_value_axis_first);
  } else if (action >= transform_value_key_first && action < transform_value_cancel) {
    auto &value = draft.values[draft.component];
    const auto key = transform_value_keys[size_t(action - transform_value_key_first)];
    draft.error.clear();
    if (key == "Clear") value.clear();
    else if (key == "Erase") {
      if (!value.empty()) value.pop_back();
    } else if (key == "±") {
      if (value.starts_with('-')) value.erase(0, 1);
      else if (value.size() < 24) value.insert(0, 1, '-');
    } else if (value.size() < 24 && (key != "." || value.find('.') == std::string::npos)) {
      value += key;
    }
  }
}

void Document::preview_spatial_node_values_locked(size_t pointer) {
  auto &draft = *state_.workspace->graph.values;
  try {
    const auto candidate = proposed_node_transform(scene_, draft);
    if (!draft.error.empty()) return;
    if (candidate) {
      const auto key = draft.node;
      const bool batch = !draft.selection.empty();
      if (!batch && key.group) {
        for (const auto &group : candidate->groups()) {
          if (group.id != key.id && !descends_from(*candidate, group.parent, key.id)) continue;
          const auto path = candidate->group_path(group.id);
          if (has_affine_group(path)) (void)group_matrix(path);
          else validate_transform(group_pose(path));
        }
      }
      auto preview = std::make_shared<std::vector<NodePlacementPreview>>();
      const auto &objects = candidate->objects();
      preview->reserve(batch ? draft.selection.size() : key.group ? objects.size() : 1);
      const auto canvas = affine_similarity(state_.canvas);
      for (size_t index = 0; index < objects.size(); ++index) {
        const auto &obj = objects[index];
        const bool affected = batch ? std::ranges::find(draft.selection, obj.id) != draft.selection.end() :
            (key.group ? descends_from(*candidate, obj.group, key.id) : obj.id == key.id);
        if (!affected) continue;
        const auto path = candidate->group_path(obj.group);
        if (dome::has_affine_placement(obj, path)) {
          const auto world = group_matrix(path) * object_local_matrix(obj);
          // Both local-mesh and packed-world draws use these float GPU matrices.
          const auto placed = canvas * world;
          const auto motion = placed * scene_.world_matrix(obj.id).inverse();
          for (const auto &model : {placed, motion}) {
            (void)model.float_matrix();
            const auto normals = model.inverse().matrix();
            for (size_t column = 0; column < 3; ++column)
              for (size_t row = 0; row < 3; ++row)
                if (!std::isfinite(float(normals[column * 4 + row])))
                  throw std::overflow_error("Preview normal matrix exceeds GPU range");
          }
          preview->push_back({index, world});
        } else {
          const auto world = ob::compose(group_pose(path), obj.transform);
          validate_transform(world);
          preview->push_back({index, world});
        }
      }
      draft.preview = std::move(preview);
    }
    draft.apply_pointer = pointer;
  } catch (const std::invalid_argument &) {
    draft.error = "The transform would exceed the placement limits";
  } catch (const std::overflow_error &) {
    draft.error = "The proposed placement exceeds the viewport range";
  }
}

void Document::apply_spatial_node_values_locked() {
  auto &graph = state_.workspace->graph;
  auto &draft = *graph.values;
  const auto mode = draft.mode;
  std::optional<NodeTransformValues> review;
  try {
    auto candidate = proposed_node_transform(scene_, draft);
    if (!candidate) {
      if (draft.error.empty()) graph.values.reset();
      return;
    }
    review = std::move(graph.values);
    graph.values.reset();
    auto before = std::exchange(scene_, std::move(*candidate));
    scene_changed_locked(std::move(before), transform_edits[size_t(mode)]);
  } catch (const std::invalid_argument &) {
    auto &restored = state_.workspace->graph.values;
    if (review) restored = std::move(review);
    restored->error = "The transform would exceed the placement limits";
  }
}

bool Document::spatial_node_link_current_locked(const NodeGraph &graph) const {
  const auto &link = *graph.link;
  return link.source == spatial_workspace_source_locked() && graph.selected == link.node &&
      (graph.selecting ? link.selection == state_.selected_objects : link.selection.empty());
}

void Document::spatial_node_connect_locked(NodeKey parent) {
  auto &graph = state_.workspace->graph;
  const auto key = *graph.selected;
  if (!graph.editable || !spatial_node_link_current_locked(graph)) {
    cancel_spatial_node_link_locked();
    graph.notice = "Scene or edit authority changed.";
    return;
  }
  const bool already_attached = graph.selecting ? std::ranges::all_of(state_.selected_objects,
      [&](uint64_t id) { return scene_.object(id).group == parent.id; }) : parent_of(scene_, key) == parent.id;
  if (already_attached) {
    cancel_spatial_node_link_locked();
    return;
  }
  const auto link = *graph.link;
  const auto targets_page = graph.page;
  Scene draft = scene_;
  try {
    if (graph.selecting) {
      for (const auto id : state_.selected_objects)
        if (draft.object(id).group != parent.id) reparent(draft, {id, false}, parent.id);
      graph.selected = NodeKey{scene_.active().id, false};
    } else reparent(draft, key, parent.id);
    graph.link.reset();
    graph.page = node_page(draft, *graph.selected);
    auto before = std::exchange(scene_, std::move(draft));
    scene_changed_locked(std::move(before), Edit::Parent);
  } catch (const std::invalid_argument &) {
    auto &restored = state_.workspace->graph;
    restored.selected = key;
    restored.link = link;
    restored.page = targets_page;
    restored.notice = "The new parent would exceed the placement limits.";
  }
}

void Document::spatial_node_card_locked(const SpatialFrame &frame) {
  auto &view = *state_.workspace;
  auto &graph = view.graph;
  const auto press = *graph.card_press;
  const auto &hand = frame.hands[press.pointer];
  const bool activates = press.action == MakeActive;
  if (!valid_grip(hand) || !hand.tracked.aimValid || !ob::finite(hand.tracked.aim) ||
      !std::isfinite(hand.tracked.trigger) || press.source != spatial_workspace_source_locked() ||
      press.linking != bool(graph.link) || (!press.linking && !activates && !graph.selecting)) {
    graph.card_press.reset();
    return;
  }
  if (hand.tracked.trigger > .25f) return;
  graph.card_press.reset();
  if (view.hover[press.pointer] != first_slot + press.action) return;
  if (activates) {
    if (graph.can_activate && graph.selected == press.key) {
      activate_spatial_object_locked(press.key.id);
      state_.workspace_release = true;
    }
    return;
  }
  const auto index = size_t(press.action - graph_first_node);
  if (index >= graph.nodes.size() || graph.nodes[index].key != press.key) return;
  if (press.linking) {
    if (graph.selected && graph.nodes[index].parent_candidate)
      spatial_node_connect_locked(press.key);
    return;
  }
  graph.selected = press.key;
  if (!press.key.group) {
    select_objects_locked(std::span<const uint64_t>(&press.key.id, 1), ObjectSelection::Toggle);
  } else if (press.key.id) {
    select_group_locked(press.key.id, ObjectSelection::Toggle);
  } else {
    std::vector<uint64_t> visible;
    for (const auto &object : scene_.objects())
      if (object.visible) visible.push_back(object.id);
    const auto operation = graph.nodes[index].membership == NodeMembership::Selected ?
        ObjectSelection::Toggle : ObjectSelection::Extend;
    select_objects_locked(visible, operation);
  }
}

void Document::spatial_node_move_locked(const SpatialFrame &frame, const std::optional<PanelRayHit> &hit) {
  auto &graph = state_.workspace->graph;
  auto &move = *graph.move;
  const auto &hand = frame.hands[move.pointer];
  if (!hand.tracked.valid || !hand.tracked.aimValid || move.source != spatial_workspace_source_locked()) {
    graph.move.reset();
    graph.notice = "Node move cancelled.";
    return;
  }
  if (hit)
    move.preview = {std::clamp(move.start[0] + (hit->u - move.offset[0]) / .69f, 0.f, 1.f),
                    std::clamp(move.start[1] + (hit->v - move.offset[1]) / node_card_vertical_travel, 0.f, 1.f)};
  if (hand.tracked.trigger > .25f) return;
  const auto finished = move;
  graph.move.reset();
  if (std::abs(finished.preview[0] - finished.start[0]) + std::abs(finished.preview[1] - finished.start[1]) < .02f) return;
  Transaction transaction(*this);
  auto &position = finished.key.group ? scene_.group(finished.key.id).node_position : scene_.object(finished.key.id).node_position;
  position = finished.preview;
  record_locked({.before = transaction.before(), .after = scene_, .kind = Edit::Arrange});
  publish_locked(false, false);
  transaction.commit();
}

void Document::begin_spatial_node_drag_locked(size_t pointer) {
  auto &graph = state_.workspace->graph;
  const auto &hand = state_.hands[pointer];
  const auto &other = state_.hands[1 - pointer];
  if (!valid_grip(hand)) return;
  const auto key = *graph.selected;
  NodeTransformDrag drag{};
  drag.source = spatial_workspace_source_locked();
  drag.key = key;
  drag.pointer = pointer;
  drag.mode = graph.transform_mode;
  drag.grip = hand.tracked.grip;
  if (drag.mode == TransformMode::Scale) {
    const auto separation = ob::length(hand.tracked.grip.position - other.tracked.grip.position);
    if (!valid_grip(other) || !std::isfinite(separation) || separation < .06f) {
      graph.notice = "Move both tracked controllers apart to scale.";
      return;
    }
    drag.separation = separation;
  }
  if (graph.selecting) {
    drag.selection = state_.selected_objects;
    drag.pivot = selection_pivot(scene_, drag.selection);
    drag.start.position = drag.pivot;
    drag.preview = drag.start;
    for (size_t i = 0; i < scene_.objects().size(); ++i)
      drag.objects.set(i, std::ranges::find(drag.selection, scene_.objects()[i].id) != drag.selection.end());
    graph.drag = std::move(drag);
    return;
  }
  drag.start = drag.preview = local(scene_, key);
  const auto path = scene_.group_path(parent_of(scene_, key));
  const auto &edit = affine_edit(scene_, key);
  drag.parent = group_matrix(path);
  if (!edit && !has_affine_group(path)) drag.parent_rotation = group_pose(path).orientation;
  const auto prefix = edit ? drag.parent * edit->matrix() : drag.parent;
  drag.local_from_model = prefix.inverse();
  drag.pivot = vector(prefix.point({drag.start.position.x, drag.start.position.y, drag.start.position.z}));
  for (size_t i = 0; i < scene_.objects().size(); ++i) {
    const auto &object = scene_.objects()[i];
    drag.objects.set(i, key.group ? descends_from(scene_, object.group, key.id) : object.id == key.id);
  }
  graph.drag = std::move(drag);
}

void Document::spatial_node_drag_locked(const SpatialFrame &frame) {
  auto &graph = state_.workspace->graph;
  auto &drag = *graph.drag;
  const auto &hand = frame.hands[drag.pointer];
  const auto &other = frame.hands[1 - drag.pointer];
  if (!valid_grip(hand) || !std::isfinite(hand.tracked.trigger) ||
      (drag.mode == TransformMode::Scale && !valid_grip(other)) ||
      drag.source != spatial_workspace_source_locked() || !graph.editable) {
    graph.drag.reset();
    graph.notice = "Node transform cancelled.";
    return;
  }
  drag.preview = drag.start;
  drag.delta = {};
  drag.moved = false;
  const auto canvas_inverse = ob::conjugate(state_.canvas.orientation);
  switch (drag.mode) {
  case TransformMode::Move: {
    const auto motion = hand.tracked.grip.position - drag.grip.position;
    if (ob::length(motion) < .001f) break;
    drag.moved = true;
    drag.delta.position = ob::rotate(canvas_inverse, motion) * (1.f / state_.canvas.scale);
    const auto &p = drag.delta.position;
    drag.preview.position = drag.start.position + vector(drag.local_from_model.direction({p.x, p.y, p.z}));
    break;
  }
  case TransformMode::Rotate: {
    const auto turn = ob::multiply(hand.tracked.grip.orientation, ob::conjugate(drag.grip.orientation));
    if (ob::length({turn.x, turn.y, turn.z}) < .00436f) break;
    drag.moved = true;
    drag.delta.orientation = ob::multiply(ob::multiply(canvas_inverse, turn), state_.canvas.orientation);
    drag.delta.position = drag.pivot - ob::rotate(drag.delta.orientation, drag.pivot);
    if (drag.parent_rotation) {
      const auto inv = ob::conjugate(*drag.parent_rotation);
      const auto local_turn = ob::multiply(ob::multiply(inv, drag.delta.orientation), *drag.parent_rotation);
      drag.preview.orientation = ob::multiply(local_turn, drag.start.orientation);
    }
    break;
  }
  case TransformMode::Scale: {
    const auto distance = ob::length(hand.tracked.grip.position - other.tracked.grip.position);
    const auto factor = distance / drag.separation;
    if (!std::isfinite(factor)) {
      graph.drag.reset();
      graph.notice = "Node transform cancelled.";
      return;
    }
    if (std::abs(factor - 1) < .005f) break;
    drag.preview.scale = std::clamp(drag.start.scale * factor, .001f, 100.f);
    drag.moved = drag.preview.scale != drag.start.scale;
    drag.delta.scale = drag.preview.scale / drag.start.scale;
    drag.delta.position = drag.pivot - drag.pivot * drag.delta.scale;
    break;
  }
  }
  try {
    validate_transform(drag.preview);
    if (!ob::finite(drag.delta)) throw std::invalid_argument("Invalid tracking transform");
    if (hand.tracked.trigger > .25f) return;
    auto finished = std::move(drag);
    graph.drag.reset();
    if (!finished.moved) return;
    Scene draft = scene_;
    if (!finished.selection.empty()) transform_selection(draft, finished.selection, finished.delta);
    else {
      local(draft, finished.key) = finished.preview;
      if (finished.mode == TransformMode::Rotate && !finished.parent_rotation) {
        // Conjugate the rigid gesture into the native affine placement.
        auto &edit = affine_edit(draft, finished.key);
        const auto matrix = finished.parent.inverse() * affine_similarity(finished.delta) * finished.parent;
        edit = std::make_shared<const NativeAffineEdit>(edit ? matrix * edit->matrix() : matrix);
      }
    }
    auto before = std::exchange(scene_, std::move(draft));
    scene_changed_locked(std::move(before), transform_edits[size_t(finished.mode)]);
  } catch (const std::invalid_argument &) {
    state_.workspace->graph.drag.reset();
    state_.workspace->graph.notice = "The transform would exceed the placement limits.";
  }
}
}
