// SPDX-License-Identifier: GPL-3.0-or-later
#include "vrm1-visibility-preview.hpp"
#include "source-rest-graph.hpp"
#include "vrm1-constraint-preview.hpp"
#include "vrm1-constraint-edit.hpp"
#include "vrm1-look-at.hpp"
#include "vrm0-view.hpp"
#include "creator-vrm.hpp"
#include "dome/material-bindings.hpp"
#include "source-rigid-pose.hpp"
#include "source-skin-link.hpp"
#include "vrm1-metadata.hpp"
#include "vrm1-spring-edit.hpp"
#include "vrm1-view-edit.hpp"
#include "vrm-meta-edit.hpp"
#include <algorithm>

namespace dome::detail {
namespace {
using J = nlohmann::json;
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

CanvasTransform camera_pose(const AffineTransform &placement, const VrmLookAtFrame &frame) {
  const auto point = placement.point(frame.origin);
  const auto direction = [&](Vec3 axis) {
    const auto rotated = frame.rotation.rotate(axis);
    const auto world = placement.direction({rotated.x, rotated.y, rotated.z});
    const auto norm = std::hypot(world[0], world[1], world[2]);
    if (!std::isfinite(norm) || norm <= 0) throw std::invalid_argument("Avatar head camera has a degenerate axis");
    return Vec3{float(world[0]/norm), float(world[1]/norm), float(world[2]/norm)};
  };
  // The look-at frame uses a +Z forward direction. Preserve a rigid,
  // right-handed viewport camera even if avatar placement contains shear.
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

uint64_t vrm_visibility_instance(const Scene &scene, const SculptObject &object) {
  if (!object.mesh_active || !object.visible || !object.group) return 0;
  auto source = source_rest_identity(scene, object);
  if (!source) {
    const auto path = scene.group_path(object.group);
    if (object.deformation && !object.deformation->source_skin_joints.empty())
      source = source_skin_link(path, *object.deformation);
    else source = source_accessory_attachment(path);
  }
  if (!source && object.appearance) {
    const auto *creator = vrm_creator_source(scene, object.group);
    if (creator && creator->asset->vrm_view && object.appearance->asset == creator->asset &&
        object.appearance->original_bytes == creator->original_bytes) return object.group;
  }
  if (!source || !source->model->asset->vrm_view) return 0;
  return source->source_instance;
}

VrmVisibilityPreview::VrmVisibilityPreview(const Scene &scene, uint64_t instance, VrmVisibilityMode mode,
                                             const std::function<bool()> &cancelled) {
  const bool mounted = mode == VrmVisibilityMode::HeadCamera;
  const bool first = mounted || mode == VrmVisibilityMode::FirstPerson;
  if (const auto *creator = vrm_creator_source(scene, instance)) {
    const auto &group = scene.group(instance);
    const auto model = vrm_view_source_model(scene, instance);
    const auto &asset = *model->asset;
    const auto &view = effective_vrm_view(group, model);
    auto source = read_vrm_source_json(*model->original_bytes, cancelled);
    auto &avatar = source.at("extensions").at("VRM");
    avatar["firstPerson"] = view.at("firstPerson");
    const auto head = creator_first_person_bone(avatar);
    head_nodes_.resize(asset.nodes.size());
    if (first) for (size_t node = 0; node < asset.nodes.size(); ++node) {
      stop(cancelled);
      for (int ancestor = int(node); ancestor >= 0; ancestor = asset.nodes.at(size_t(ancestor)).parent) {
        if (uint32_t(ancestor) != head) continue;
        head_nodes_[node] = 1;
        break;
      }
    }
    const SculptObject *driver = nullptr;
    for (const auto &part : scene.objects()) {
      stop(cancelled);
      if (part.group != instance || !part.visible || !part.mesh_active) continue;
      if (!part.appearance) {
        const auto &binding = part.material_bindings;
        if (binding && binding->uv_origin && binding->uv_origin->creator_kind == "vroid-groom" &&
            part.deformation && part.deformation->humanoid) {
          const auto &roles = part.deformation->humanoid->joints;
          if (const auto joint = roles.find("head"); joint != roles.end())
            members_.emplace(part.id, Member{first &&
                head_nodes_.at(creator->source_joint_nodes.at(joint->second)), false, {}});
        }
        continue;
      }
      const auto policy = vrm_view_visibility(view, asset, uint32_t(part.appearance->source_node));
      const bool skinned = part.deformation && part.deformation->skin;
      if (skinned && (!driver || part.id == scene.active().id)) driver = &part;
      const bool automatic = first && (policy == Vrm1FirstPerson::Auto || policy == Vrm1FirstPerson::Inherit);
      const bool hidden = first ? policy == Vrm1FirstPerson::ThirdOnly : policy == Vrm1FirstPerson::FirstOnly;
      members_.emplace(part.id, Member{hidden || (automatic && !skinned &&
          head_nodes_.at(size_t(part.appearance->source_node))), automatic && skinned, {}});
    }
    if (mounted && driver) {
      const auto joints = joint_nodes(*driver);
      const auto joint = std::ranges::find(joints, head);
      if (joint == joints.end()) throw std::invalid_argument("Creator camera requires a source joint");
      const auto slot = size_t(joint - joints.begin());
      const auto &rig = *driver->deformation->skeleton;
      const AffineTransform rest(rig.world().at(slot));
      const AffineTransform pose(rig.world(driver->deformation->pose).at(slot));
      const auto offset = avatar.at("firstPerson").value("firstPersonBoneOffset", J::object());
      const auto &world = asset.nodes.at(head).world;
      const creator_detail::CreatorShapeExport shape(*group.humanoid, model->original_bytes, cancelled);
      const auto point = shape.point({world[12] + offset.value("x", 0.f), world[13] + offset.value("y", 0.f),
                                      world[14] - offset.value("z", 0.f)});
      camera_ = camera_pose(scene.world_matrix(driver->id) * pose * rest.inverse(),
                            {{point.x, point.y, point.z}, Quat{}});
    }
    return;
  }
  const auto model = vrm_source_instance_model(scene, instance);
  if (!model || !model->asset->vrm_view)
    throw std::invalid_argument("Select an original VRM avatar for visibility preview");
  const bool legacy = model->asset->avatar_version == ImportedAvatarVersion::Vrm0;
  const auto &view = effective_vrm_view(scene.group(instance), model);
  uint64_t original_skin = 0;
  for (const auto &object : scene.objects()) {
    stop(cancelled);
    if (!object.mesh_active || !object.group) continue;
    auto source = source_rest_identity(scene, object);
    auto policy = Vrm1FirstPerson::Auto;
    const bool skinned = object.deformation && object.deformation->skin;
    if (source && source->source_instance == instance && source->model == model) {
      policy = vrm_view_visibility(view, *model->asset, source->source_node);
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
  const auto &nodes = model->asset->nodes;
  SourceRestGraph graph;
  if (original_skin) {
    graph = capture_source_rest_graph(scene, original_skin, cancelled);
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
  auto source = read_vrm_source_json(*model->original_bytes, cancelled);
  auto &avatar = source.at("extensions").at(legacy ? "VRM" : "VRMC_vrm");
  if (legacy) avatar["firstPerson"] = view.at("firstPerson");
  const auto head = legacy ? vrm0_first_person_bone(graph, avatar) :
      vrm1_humanoid_node(graph, avatar.at("humanoid").at("humanBones"), "head").value();
  if (mounted) {
    const auto pose = evaluate_vrm1_constraint_pose(graph,
        source_rest_pose(graph, cancelled, SourcePosePolicy::PreviewOneEditedView),
        effective_vrm1_constraints(scene.group(instance), model), cancelled);
    const auto frame = legacy ? vrm0_head_camera_frame(graph, pose, avatar)
        : vrm1_look_at_frame(graph, pose, avatar.at("humanoid").at("humanBones").at("head").at("node").get<uint32_t>(),
                             head, view.value("lookAt", J::object()));
    camera_ = camera_pose(vrm_model_placement(scene, instance), frame);
  }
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

void VrmVisibilityPreview::apply(MeshSnapshot &snapshot, size_t first_range, const Scene &scene,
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
