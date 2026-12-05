// SPDX-License-Identifier: GPL-3.0-or-later
#include "vrm1-look-at.hpp"
#include "vrm1-constraint-preview.hpp"
#include "vrm1-metadata.hpp"
#include <nlohmann/json.hpp>
#include <numbers>

namespace dome::detail {
namespace {
using J = nlohmann::json;
constexpr double radians_to_degrees = 180.0 / std::numbers::pi;

Quat model_rotation(const SourceRestGraph &graph, std::span<const RigMatrix> local, int node) {
  Quat rotation;
  for (int n = node; n >= 0; n = graph.parents.at(size_t(n))) {
    const auto &source = graph.model->asset->nodes.at(size_t(n));
    rotation = vrm1_node_reference(source, local[size_t(n)]).rotation * rotation;
  }
  return rotation.unit();
}

double range(const J &look, const char *key, double angle, double default_scale) {
  const auto found = look.find(key);
  const auto limit = found == look.end() ? 90.0 : found->value("inputMaxValue", 90.0);
  const auto scale = found == look.end() ? default_scale : found->value("outputScale", default_scale);
  if (angle < 1e-5) return 0;
  return scale * (limit == 0 ? 1.0 : std::min(angle / limit, 1.0));
}

Quat gaze_delta(double yaw, double pitch) {
  // Reduce large, valid user scales before the conversion to native floats.
  const double half_yaw = std::remainder(yaw, 360.0) / (2 * radians_to_degrees);
  const double half_pitch = std::remainder(pitch, 360.0) / (2 * radians_to_degrees);
  const Quat horizontal{float(std::cos(half_yaw)), 0, float(std::sin(half_yaw)), 0};
  const Quat vertical{float(std::cos(half_pitch)), float(std::sin(half_pitch)), 0, 0};
  return horizontal * vertical;
}

void replace_eye_rotation(const ImportedNode &node, RigMatrix &transform, Quat rotation) {
  const auto current = vrm1_node_reference(node, transform);
  auto local = rotation.unit().matrix();
  const float scale[]{current.scale.x, current.scale.y, current.scale.z};
  for (size_t column = 0; column < 3; ++column)
    for (size_t row = 0; row < 3; ++row) local[4 * column + row] *= scale[column];
  std::copy(transform.begin() + 12, transform.end(), local.begin() + 12);
  transform = local;
}
}

void pose_vrm_gaze_eye(const SourceRestGraph &graph, SourceRestPose &pose, uint32_t eye,
              Quat gaze_axes, double yaw, double pitch) {
  const auto &node = graph.model->asset->nodes.at(eye);
  const auto rest = vrm1_node_reference(node, graph.rest_local[eye]);
  const auto parent = model_rotation(graph, pose.local, graph.parents[eye]);
  const auto axes = parent.inverse() * gaze_axes;
  replace_eye_rotation(node, pose.local[eye], axes * gaze_delta(yaw, pitch) * axes.inverse() * rest.rotation);
}

void pose_vrm0_gaze_eye(const SourceRestGraph &graph, SourceRestPose &pose, uint32_t eye,
                        double yaw, double pitch) {
  const auto &node = graph.model->asset->nodes.at(eye);
  const auto rest = vrm1_node_reference(node, graph.rest_local[eye]);
  replace_eye_rotation(node, pose.local[eye], rest.rotation * gaze_delta(yaw, -pitch));
}

std::optional<uint32_t> vrm_humanoid_node(const SourceRestGraph &graph, std::optional<uint32_t> original,
                                        const char *role) {
  std::optional<uint32_t> authored;
  for (const auto &part : graph.parts) {
    if (!part.deformation || !part.deformation->humanoid) continue;
    const auto &joints = part.deformation->humanoid->joints;
    const auto found = joints.find(role);
    if (found == joints.end()) continue;
    const auto node = part.joint_nodes.at(found->second);
    if (original == node) continue;
    if (authored && *authored != node)
      throw std::invalid_argument(std::string("Source skins disagree on humanoid role ") + role);
    authored = node;
  }
  return authored ? authored : original;
}

std::optional<uint32_t> vrm1_humanoid_node(const SourceRestGraph &graph, const J &bones, const char *role) {
  const auto source = bones.find(role);
  return vrm_humanoid_node(graph, source == bones.end() ? std::nullopt
      : std::optional(source->at("node").get<uint32_t>()), role);
}

AffineTransform vrm_model_placement(const Scene &scene, uint64_t instance) {
  AffineTransform placement;
  for (const auto &group : scene.group_path(instance)) placement = placement * group_local_matrix(group);
  return placement;
}

VrmLookAtFrame vrm_look_at_frame(const SourceRestGraph &graph, const SourceRestPose &pose,
                                uint32_t head, AffineVector offset, VrmForward forward) {
  const auto rest = model_rotation(graph, graph.rest_local, int(head));
  const auto current = model_rotation(graph, pose.local, int(head));
  const Quat facing = forward == VrmForward::NegativeZ ? Quat{0, 0, 1, 0} : Quat{};
  return {AffineTransform(pose.world.at(head)).point(offset), (current * rest.inverse() * facing).unit()};
}

AffineVector vrm1_look_at_offset(const RigMatrix &original_head, const RigMatrix &fitted_head, const J &look) {
  const auto offset = look.value("offsetFromHeadBone", vrm1_default_head_offset);
  if (original_head == fitted_head) return offset;
  return AffineTransform(fitted_head).inverse().point(AffineTransform(original_head).point(offset));
}

VrmLookAtFrame vrm1_look_at_frame(const SourceRestGraph &graph, const SourceRestPose &pose,
                                uint32_t original_head, uint32_t head, const J &look) {
  const auto offset = vrm1_look_at_offset(graph.model->asset->nodes.at(original_head).world,
                                         graph.rest_world.at(head), look);
  return vrm_look_at_frame(graph, pose, head, offset, VrmForward::PositiveZ);
}

VrmGazeAngles vrm_gaze_angles(const VrmLookAtFrame &frame, AffineVector target) {
  const AffineVector offset{target[0] - frame.origin[0], target[1] - frame.origin[1], target[2] - frame.origin[2]};
  const double distance = std::hypot(offset[0], offset[1], offset[2]);
  if (!std::isfinite(distance)) throw std::invalid_argument("VRM gaze target has an invalid position");
  const auto local = distance == 0 ? Vec3{0, 0, 1}
      : frame.rotation.inverse().rotate({float(offset[0]/distance), float(offset[1]/distance), float(offset[2]/distance)});
  return {std::atan2(double(local.x), double(local.z)) * radians_to_degrees,
          std::atan2(-double(local.y), std::hypot(double(local.x), double(local.z))) * radians_to_degrees};
}

Vrm1ExpressionWeights evaluate_vrm1_look_at(const SourceRestGraph &graph, SourceRestPose &pose,
    const J &avatar, const J &look, AffineVector target, const std::function<bool()> &cancelled) {
  const auto &bones = avatar.at("humanoid").at("humanBones");
  const auto head = vrm1_humanoid_node(graph, bones, "head").value();
  const auto frame = vrm1_look_at_frame(graph, pose, bones.at("head").at("node").get<uint32_t>(), head, look);
  const auto [yaw, pitch] = vrm_gaze_angles(frame, target);
  const char *vertical = pitch < 0 ? "rangeMapVerticalUp" : "rangeMapVerticalDown";
  Vrm1ExpressionWeights weights;
  if (look.value("type", "bone") == "expression") {
    const auto presets = avatar.value("expressions", J::object()).value("preset", J::object());
    const char *horizontal_expression = yaw < 0 ? "lookRight" : "lookLeft";
    const char *vertical_expression = pitch < 0 ? "lookUp" : "lookDown";
    if (presets.contains(horizontal_expression))
      weights.preset[horizontal_expression] = float(std::clamp(range(look, "rangeMapHorizontalOuter", std::abs(yaw), 1), 0.0, 1.0));
    if (presets.contains(vertical_expression))
      weights.preset[vertical_expression] = float(std::clamp(range(look, vertical, std::abs(pitch), 1), 0.0, 1.0));
  } else {
    const auto left = vrm1_humanoid_node(graph, bones, "leftEye");
    const auto right = vrm1_humanoid_node(graph, bones, "rightEye");
    if (!left && !right) throw std::invalid_argument("This VRM avatar has no humanoid eye bones");
    const double mapped_pitch = std::copysign(1.0, pitch) * range(look, vertical, std::abs(pitch), 10);
    const auto eye_yaw = [&](bool outer) {
      return std::copysign(1.0, yaw) * range(look, outer ? "rangeMapHorizontalOuter" : "rangeMapHorizontalInner",
                                            std::abs(yaw), 10);
    };
    if (left) pose_vrm_gaze_eye(graph, pose, *left, frame.rotation, eye_yaw(yaw >= 0), mapped_pitch);
    if (right) pose_vrm_gaze_eye(graph, pose, *right, frame.rotation, eye_yaw(yaw < 0), mapped_pitch);
    evaluate_source_pose_world(graph, pose, cancelled);
  }
  return weights;
}
}
