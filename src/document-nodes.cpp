// SPDX-License-Identifier: GPL-3.0-or-later
#include "dome/document.hpp"
#include "dome/material-bindings.hpp"
#include "dome/source-placement.hpp"
#include "document-transaction.hpp"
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

uint64_t parent_of(const Scene &scene, NodeKey key) {
  return key.group ? scene.group(key.id).parent : scene.object(key.id).group;
}

CanvasTransform &local(Scene &scene, NodeKey key) {
  return key.group ? scene.group(key.id).transform : scene.object(key.id).transform;
}

void reparent(Scene &scene, NodeKey key, uint64_t parent) {
  auto old_path = scene.group_path(parent_of(scene, key));
  auto new_path = scene.group_path(parent);
  auto &edit = key.group ? scene.group(key.id).affine_edit : scene.object(key.id).affine_edit;
  auto &transform = local(scene, key);
  const auto affine_group = [](const auto &group) { return bool(group.affine_edit); };
  if (edit || std::ranges::any_of(old_path, affine_group) || std::ranges::any_of(new_path, affine_group)) {
    const auto matrix = [](const auto &path) {
      AffineTransform result;
      for (const auto &group : path) result = result * group_local_matrix(group);
      return result;
    };
    const auto prefix = matrix(new_path).inverse() * matrix(old_path);
    edit = std::make_shared<const NativeAffineEdit>(edit ? prefix * edit->matrix() : prefix);
  } else {
    const auto similarity = [](const auto &path) {
      CanvasTransform result;
      for (const auto &group : path) result = ob::compose(result, group.transform);
      return result;
    };
    transform = ob::compose(ob::compose(ob::inverse(similarity(new_path)), similarity(old_path)), transform);
    validate_transform(transform);
  }
  if (key.group) scene.group(key.id).parent = parent;
  else scene.object(key.id).group = parent;
}
}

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

void Document::update_spatial_nodes_locked() {
  auto &view = *state_.workspace;
  auto &graph = view.graph;
  const auto source = spatial_workspace_source_locked();
  if ((graph.move && graph.move->source != source) || (graph.link && *graph.link != source)) {
    graph.move.reset();
    graph.link.reset();
    graph.notice = "Scene changed. Start the edit again.";
  }
  const auto group_count = scene_.groups().size();
  graph.can_add_group = group_count < 128 && spatial_workspace_ready_locked();
  const auto count = group_count + scene_.objects().size();
  graph.pages = (count + graph_page_size - 1) / graph_page_size;
  if (!graph.selected || !exists(scene_, *graph.selected)) {
    graph.selected = NodeKey{scene_.active().id, false};
    const auto active = std::ranges::find(scene_.objects(), scene_.active().id, &SculptObject::id);
    graph.page = (group_count + size_t(active - scene_.objects().begin())) / graph_page_size;
  }
  graph.page = std::min(graph.page, graph.pages - 1);
  const auto pick = *graph.selected;
  graph.editable = can_edit_spatial_node_locked(pick);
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
  graph.nodes.clear();
  graph.nodes.reserve(graph_page_size + 1);
  graph.nodes.push_back({{}, 0, "Scene root"});
  for (size_t i = 0; i < graph_page_size && graph.page * graph_page_size + i < count; ++i) {
    const auto index = graph.page * graph_page_size + i;
    const std::array<float, 2> position{float(i % 3) * .5f, float(i / 3)};
    if (index < group_count) {
      const auto &group = scene_.groups()[index];
      graph.nodes.push_back({{group.id, true}, group.parent, group.name, group.node_position.value_or(position)});
    } else {
      const auto &object = scene_.objects()[index - group_count];
      graph.nodes.push_back({{object.id, false}, object.group, object.name, object.node_position.value_or(position)});
    }
  }
}

void Document::spatial_node_action_locked(int action, size_t pointer, const PanelRayHit &hit) {
  auto &graph = state_.workspace->graph;
  graph.notice.clear();
  if (action == PageBack || action == PageForward) {
    if (action == PageBack && graph.page) --graph.page;
    if (action == PageForward && graph.page + 1 < graph.pages) ++graph.page;
    return;
  }
  if (action >= graph_first_node) {
    const auto node = graph.nodes.at(size_t(action - graph_first_node));
    if (graph.link) {
      const auto key = *graph.selected;
      if (!node.key.group || (key.group && descends_from(scene_, node.key.id, key.id)) ||
          !ordinary_path(scene_, node.key.id)) {
        graph.notice = "Choose an eligible parent group or Scene root.";
        return;
      }
      if (*graph.link != spatial_workspace_source_locked() || !can_edit_spatial_node_locked(key)) {
        graph.link.reset();
        graph.notice = "Scene or edit authority changed.";
        return;
      }
      graph.link.reset();
      if (parent_of(scene_, key) == node.key.id) return;
      Scene draft = scene_;
      try {
        reparent(draft, key, node.key.id);
        auto before = std::exchange(scene_, std::move(draft));
        scene_changed_locked(std::move(before), Edit::Parent);
      } catch (const std::invalid_argument &) {
        state_.workspace->graph.notice = "The new parent would exceed the placement limits.";
      }
      return;
    }
    graph.selected = node.key;
    if (node.key.id) {
      graph.move = NodeGesture{spatial_workspace_source_locked(), node.key, pointer, node.position,
          {hit.u, hit.v}, node.position};
    }
    return;
  }
  if (action == AddGroup) {
    if (graph.link || !graph.can_add_group) return;
    Scene draft = scene_;
    const auto id = draft.add_group("Group");
    draft.group(id).name += " " + std::to_string(id);
    graph.selected = NodeKey{id, true};
    graph.page = (draft.groups().size() - 1) / graph_page_size;
    auto before = std::exchange(scene_, std::move(draft));
    scene_changed_locked(std::move(before), Edit::Group);
    return;
  }
  if (action >= MoveMode && action <= ScaleMode) {
    if (!graph.link) graph.transform_mode = TransformMode(action - MoveMode);
    return;
  }
  if (!graph.selected || !can_edit_spatial_node_locked(*graph.selected)) return;
  if (action == Parent) {
    if (graph.link) graph.link.reset();
    else graph.link = spatial_workspace_source_locked();
    return;
  }
  if (graph.link) return;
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
    constexpr std::array edits{Edit::Move, Edit::Rotate, Edit::Scale};
    scene_changed_locked(std::move(before), edits[size_t(graph.transform_mode)]);
  } catch (const std::invalid_argument &) {
    state_.workspace->graph.notice = "The transform would exceed the placement limits.";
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
                    std::clamp(move.start[1] + (hit->v - move.offset[1]) / .23f, 0.f, 1.f)};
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
}
