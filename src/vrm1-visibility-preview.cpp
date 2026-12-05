// SPDX-License-Identifier: GPL-3.0-or-later
#include "vrm1-visibility-preview.hpp"
#include "source-rest-graph.hpp"
#include "vrm1-constraint-preview.hpp"
#include "vrm1-constraint-edit.hpp"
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

Quat model_rotation(const SourceRestGraph &graph, std::span<const RigMatrix> local, uint32_t node) {
  Quat rotation;
  for (int n = int(node); n >= 0; n = graph.parents.at(size_t(n))) {
    const auto &source = graph.model->asset->nodes.at(size_t(n));
    rotation = vrm1_node_reference(source, local[size_t(n)]).rotation * rotation;
  }
  return rotation.unit();
}

CanvasTransform camera_pose(const Scene &scene, const SourceRestGraph &graph, uint32_t head,
                            const nlohmann::json &view, const std::function<bool()> &cancelled) {
  const auto &group = scene.group(graph.instance);
  const auto pose = evaluate_vrm1_constraint_pose(graph,
      source_rest_pose(graph, cancelled, SourcePosePolicy::PreviewOneEditedView),
      effective_vrm1_constraints(group, graph.model), cancelled);
  AffineTransform placement;
  for (const auto &parent : scene.group_path(graph.instance)) placement = placement * group_local_matrix(parent);
  const auto look = view.find("lookAt");
  const std::array<double, 3> fallback{0., .06, 0.};
  const auto offset = look == view.end() ? fallback : look->value("offsetFromHeadBone", fallback);
  const auto point = (placement * AffineTransform(pose.world.at(head))).point(offset);
  const auto gaze = (model_rotation(graph, pose.local, head) *
                     model_rotation(graph, graph.rest_local, head).inverse()).unit();
  const auto direction = [&](Vec3 axis) {
    const auto rotated = gaze.rotate(axis);
    const auto world = placement.direction({rotated.x, rotated.y, rotated.z});
    const auto norm = std::hypot(world[0], world[1], world[2]);
    if (!std::isfinite(norm) || norm <= 0) throw std::invalid_argument("Avatar head camera has a degenerate axis");
    return Vec3{float(world[0]/norm), float(world[1]/norm), float(world[2]/norm)};
  };
  // VRM looks forward along +Z and the viewport camera uses -Z. Preserve a
  // rigid, right-handed camera even when the avatar placement contains shear.
  const auto forward = direction({0, 0, 1});
  const auto right = normalized(cross(forward, direction({0, 1, 0})));
  const auto up = normalized(cross(right, forward));
  ImportedNode basis;
  basis.has_matrix = true;
  basis.local = {right.x,right.y,right.z,0, up.x,up.y,up.z,0,
                 -forward.x,-forward.y,-forward.z,0, 0,0,0,1};
  const auto q = vrm1_node_reference(basis, basis.local).rotation.unit();
  const CanvasTransform result{{float(point[0]), float(point[1]), float(point[2])}, {q.x,q.y,q.z,q.w}, 1};
  if (!ob::finite(result)) throw std::invalid_argument("Avatar head camera exceeds the viewport coordinate range");
  return result;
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
  const bool mounted = mode == VrmVisibilityMode::HeadCamera;
  const bool first = mounted || mode == VrmVisibilityMode::FirstPerson;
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
  const bool automatic = first && std::ranges::any_of(members_, [](const auto &entry) {return bool(entry.second.source);});
  if (!mounted && !automatic) return;
  const auto source = read_vrm1_source_json(*model->original_bytes, cancelled);
  const auto imported_head = source.at("extensions").at("VRMC_vrm").at("humanoid")
      .at("humanBones").at("head").at("node").get<uint32_t>();
  const auto &nodes = model->asset->nodes;
  SourceRestGraph graph;
  std::optional<uint32_t> authored_head;
  if (original_skin) {
    graph = capture_source_rest_graph(scene, original_skin, cancelled);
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
    graph.model = model;
    graph.instance = instance;
    for (const auto &node : nodes) {
      stop(cancelled);
      graph.parents.push_back(node.parent);
      graph.rest_local.push_back(node.local);
      graph.rest_world.push_back(node.world);
    }
  }
  const auto head = authored_head.value_or(imported_head);
  if (mounted) camera_ = camera_pose(scene, graph, head, view, cancelled);
  if (!automatic) return;
  head_nodes_.resize(nodes.size());
  for (size_t node = 0; node < nodes.size(); ++node) {
    stop(cancelled);
    for (int ancestor = int(node); ancestor >= 0; ancestor = graph.parents.at(size_t(ancestor))) {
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
