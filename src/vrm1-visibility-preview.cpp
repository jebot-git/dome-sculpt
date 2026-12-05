// SPDX-License-Identifier: GPL-3.0-or-later
#include "vrm1-visibility-preview.hpp"
#include "source-rest-graph.hpp"
#include "source-rigid-pose.hpp"
#include "source-skin-link.hpp"
#include "vrm1-metadata.hpp"
#include "vrm1-spring-edit.hpp"
#include "vrm1-view-edit.hpp"
#include <algorithm>

namespace dome::detail {
namespace {
void stop(const std::function<bool()> &cancelled) {
  if (cancelled && cancelled()) throw std::runtime_error("VRM visibility preview cancelled");
}

std::span<const uint32_t> joint_nodes(const SculptObject &object) {
  if (object.deformation && !object.deformation->source_skin_joints.empty())
    return object.deformation->source_skin_joints;
  if (const auto appearance = source_rig_appearance(object))
    return source_rig_nodes(object.deformation.get(), *appearance);
  return {};
}
}

uint64_t vrm1_visibility_instance(const Scene &scene, const SculptObject &object) {
  if (!object.mesh_active || !object.visible || !object.group) return 0;
  auto source = source_rest_identity(scene, object);
  if (!source) {
    const auto path = scene.group_path(object.group);
    if (object.deformation && !object.deformation->source_skin_joints.empty())
      source = source_skin_link(path, *object.deformation);
    else source = source_accessory_attachment(path);
  }
  if (!source || source->model->asset->avatar_version != ImportedAvatarVersion::Vrm1) return 0;
  return source->source_instance;
}

Vrm1VisibilityPreview::Vrm1VisibilityPreview(const Scene &scene, uint64_t instance, VrmVisibilityMode mode,
                                             const std::function<bool()> &cancelled) {
  const auto model = vrm1_source_instance_model(scene, instance);
  if (!model || model->asset->avatar_version != ImportedAvatarVersion::Vrm1)
    throw std::invalid_argument("Select an original VRM 1.0 avatar for visibility preview");
  const bool first = mode == VrmVisibilityMode::FirstPerson;
  const auto &view = effective_vrm1_view(scene.group(instance), model);
  uint64_t original_skin = 0;
  for (const auto &object : scene.objects()) {
    stop(cancelled);
    if (!object.mesh_active || !object.group) continue;
    auto source = source_rest_identity(scene, object);
    auto policy = Vrm1FirstPerson::Auto;
    const bool skinned = object.deformation && object.deformation->skin;
    if (source && source->source_instance == instance && source->model == model) {
      policy = vrm1_first_person(view, source->source_node);
      if (skinned && !original_skin) original_skin = object.id;
    } else if (!source) {
      const auto path = scene.group_path(object.group);
      if (skinned) source = source_skin_link(path, *object.deformation);
      else source = source_accessory_attachment(path);
    }
    if (!source || source->source_instance != instance || source->model != model) continue;
    const bool automatic = policy == Vrm1FirstPerson::Auto || policy == Vrm1FirstPerson::Inherit;
    members_.emplace(object.id, Member{
        first ? policy == Vrm1FirstPerson::ThirdOnly : policy == Vrm1FirstPerson::FirstOnly,
        first && automatic && skinned, first && automatic ? std::move(source) : nullptr});
  }
  if (!first || std::ranges::none_of(members_, [](const auto &entry) {return bool(entry.second.source);})) return;
  const auto source = read_vrm1_source_json(*model->original_bytes, cancelled);
  const auto imported_head = source.at("extensions").at("VRMC_vrm").at("humanoid")
      .at("humanBones").at("head").at("node").get<uint32_t>();
  const auto &nodes = model->asset->nodes;
  std::vector<int> parents;
  std::optional<uint32_t> authored_head;
  if (original_skin) {
    auto graph = capture_source_rest_graph(scene, original_skin, cancelled);
    parents = std::move(graph.parents);
    for (const auto &part : graph.parts) {
      stop(cancelled);
      const auto &d = part.deformation;
      if (!d || !d->humanoid) continue;
      const auto found = d->humanoid->joints.find("head");
      if (found == d->humanoid->joints.end()) continue;
      const auto head = part.joint_nodes.at(found->second);
      if (head != imported_head) {
        if (authored_head && *authored_head != head)
          throw std::invalid_argument("Original skins disagree on the current humanoid head");
        authored_head = head;
      }
    }
  } else {
    for (const auto &node : nodes) parents.push_back(node.parent);
  }
  const auto head = authored_head.value_or(imported_head);
  head_nodes_.resize(nodes.size());
  for (size_t node = 0; node < nodes.size(); ++node) {
    stop(cancelled);
    for (int ancestor = int(node); ancestor >= 0; ancestor = parents.at(size_t(ancestor))) {
      if (uint32_t(ancestor) != head) continue;
      head_nodes_[node] = 1;
      break;
    }
  }
  for (auto &[object, member] : members_)
    if (member.source && !member.skin_auto)
      member.hidden = head_nodes_.at(member.source->source_node) != 0;
}

void Vrm1VisibilityPreview::apply(MeshSnapshot &snapshot, size_t first_range, const Scene &scene,
    uint64_t object_id, size_t packed_offset, std::span<const uint32_t> packed_vertices,
    const std::function<bool()> &cancelled) const {
  const auto member = members_.find(object_id);
  if (member == members_.end()) return;
  auto ranges = std::span(snapshot.ranges).subspan(first_range);
  using Spans = std::vector<SurfaceRange::DrawSpan>;
  if (member->second.hidden) {
    const auto none = std::make_shared<const Spans>();
    for (auto &range : ranges) range.visible_spans = none;
    return;
  }
  if (!member->second.skin_auto || ranges.empty()) return;
  const auto &object = scene.object(object_id);
  const auto &weights = object.deformation->skin->vertices;
  const auto joints = joint_nodes(object);
  if (joints.empty() || joints.size() != object.deformation->skeleton->bones.size())
    throw std::invalid_argument("VRM automatic visibility needs original source joint identities");
  std::vector<uint8_t> head_vertex(weights.size()), head_joint;
  head_joint.reserve(joints.size());
  for (const auto joint : joints) head_joint.push_back(head_nodes_.at(joint));
  for (size_t i = 0; i < weights.size(); ++i) {
    if ((i & 1023) == 0) stop(cancelled);
    head_vertex[i] = std::ranges::any_of(weights[i], [&](const auto &influence) {
      return influence.weight > 0 && head_joint.at(influence.joint);
    });
  }
  const auto is_head = [&](size_t corner) {
    const auto vertex = snapshot.mesh.indices.at(corner);
    if (vertex < packed_offset || (!packed_vertices.empty() && vertex - packed_offset >= packed_vertices.size()))
      throw std::invalid_argument("VRM visibility preview lost its packed vertex mapping");
    const auto packed = vertex - packed_offset;
    const auto native = packed_vertices.empty() ? packed : packed_vertices[packed];
    return head_vertex.at(native) != 0;
  };
  for (auto &range : ranges) {
    const auto end = range.first + range.count;
    size_t start = range.first;
    Spans spans;
    for (size_t i = range.first; i < end; i += 3) {
      if ((i & 1023) == 0) stop(cancelled);
      if (!is_head(i) && !is_head(i + 1) && !is_head(i + 2)) continue;
      if (i > start) spans.push_back({start, i - start});
      start = i + 3;
    }
    if (start == range.first) continue;
    if (start < end) spans.push_back({start, end - start});
    range.visible_spans = std::make_shared<const Spans>(std::move(spans));
  }
}
}
