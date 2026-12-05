// SPDX-License-Identifier: GPL-3.0-or-later
#include "vrm0-view.hpp"
#include "vrm0-curve.hpp"
#include <nlohmann/json.hpp>
#include <algorithm>
#include <numbers>

namespace dome::detail {
namespace {
using J = nlohmann::json;

std::optional<uint32_t> humanoid_node(const SourceRestGraph &graph, const J &avatar, const char *role) {
  const auto &bones = avatar.at("humanoid").at("humanBones");
  const auto found = std::ranges::find_if(bones, [&](const J &bone) { return bone.at("bone") == role; });
  return vrm_humanoid_node(graph, found == bones.end() ? std::nullopt
      : std::optional(found->at("node").get<uint32_t>()), role);
}

uint32_t head_node(const SourceRestGraph &graph, const J &avatar) {
  const auto head = humanoid_node(graph, avatar, "head");
  if (!head) throw std::invalid_argument("This VRM 0.0 avatar has no humanoid head");
  return *head;
}

double curve_value(const J &curve, double t, const std::function<bool()> &cancelled) {
  if (curve.empty()) return 0;
  const auto count = vrm0_curve_key_count(&curve);
  if (!count) throw std::invalid_argument("VRM 0.0 gaze curves require time, value and two tangents per key");
  std::vector<Vrm0CurveKey> keys;
  keys.reserve(count);
  for (size_t i = 0; i < count; ++i) {
    if ((i & 255) == 0 && cancelled && cancelled()) throw std::runtime_error("VRM gaze curve evaluation cancelled");
    keys.push_back(vrm0_curve_key(&curve,i));
  }
  const auto time = [](const Vrm0CurveKey &key) { return key[0]; };
  std::ranges::stable_sort(keys,{},time);
  if (t <= time(keys.front())) return keys.front()[1];
  if (t >= time(keys.back())) return keys.back()[1];
  const auto next = std::ranges::upper_bound(keys,t,{},time);
  return sample_vrm0_curve_segment(*(next - 1),*next,t).value;
}
}

uint32_t vrm0_first_person_bone(const SourceRestGraph &graph, const J &avatar) {
  const auto bone = avatar.at("firstPerson").value("firstPersonBone", -1);
  return bone < 0 ? head_node(graph, avatar) : uint32_t(bone);
}

VrmLookAtFrame vrm0_head_camera_frame(const SourceRestGraph &graph, const SourceRestPose &pose,
                                     const J &avatar) {
  const auto offset = avatar.at("firstPerson").value("firstPersonBoneOffset", J::object());
  const auto point = AffineVector{offset.value("x", 0.0), offset.value("y", 0.0), -offset.value("z", 0.0)};
  return vrm_look_at_frame(graph, pose, vrm0_first_person_bone(graph, avatar), point, VrmForward::NegativeZ);
}

Vrm1ExpressionWeights evaluate_vrm0_look_at(const SourceRestGraph &graph, SourceRestPose &pose,
    const J &avatar, AffineVector target, const std::function<bool()> &cancelled) {
  const auto &first = avatar.at("firstPerson");
  const bool expressions = first.value("lookAtTypeName", "Bone") == "BlendShape";
  // Legacy gaze originates at the humanoid head. The headset offset belongs
  // to the separately authored first-person camera.
  const auto local = AffineTransform(pose.world.at(head_node(graph, avatar))).inverse().point(target);
  if (!std::isfinite(std::hypot(local[0],local[1],local[2])))
    throw std::invalid_argument("VRM gaze target has an invalid position");
  constexpr double degrees = 180.0 / std::numbers::pi;
  // VRM 0.0 projects the target onto the head's local axes and uses the
  // magnitude of the forward projection, even behind the head.
  const auto yaw = std::atan2(-local[0], std::abs(local[2])) * degrees;
  const auto pitch = std::atan2(-local[1], std::hypot(local[0],local[2])) * degrees;
  const auto apply_range = [&](const char *key, double angle) {
    const auto map = first.find(key);
    const auto limit = map == first.end() ? 90.0 : map->value("xRange", 90.0);
    const auto scale = map == first.end() ? 10.0 : map->value("yRange", 10.0);
    const auto t = std::clamp(std::abs(angle) / std::max(limit, .001), 0.0, 1.0);
    return scale * (map == first.end() || !map->contains("curve") ? t : curve_value(map->at("curve"), t, cancelled));
  };
  const auto vertical = pitch > 0 ? "lookAtVerticalDown" : "lookAtVerticalUp";
  Vrm1ExpressionWeights weights;
  if (expressions) {
    weights.preset[yaw > 0 ? "lookLeft" : "lookRight"] = float(std::clamp(apply_range("lookAtHorizontalOuter", yaw), 0.0, 1.0));
    weights.preset[pitch > 0 ? "lookDown" : "lookUp"] = float(std::clamp(apply_range(vertical, pitch), 0.0, 1.0));
  } else {
    const auto left = humanoid_node(graph, avatar, "leftEye");
    const auto right = humanoid_node(graph, avatar, "rightEye");
    if (!left && !right) throw std::invalid_argument("This VRM 0.0 avatar has no humanoid eye bones");
    const auto mapped_pitch = std::copysign(1.0, pitch) * apply_range(vertical, pitch);
    const auto mapped_yaw = [&](bool outer) {
      return std::copysign(1.0, yaw) * apply_range(outer ? "lookAtHorizontalOuter" : "lookAtHorizontalInner", yaw);
    };
    if (left) pose_vrm0_gaze_eye(graph, pose, *left, mapped_yaw(yaw > 0), mapped_pitch);
    if (right) pose_vrm0_gaze_eye(graph, pose, *right, mapped_yaw(yaw <= 0), mapped_pitch);
    evaluate_source_pose_world(graph, pose, cancelled);
  }
  return weights;
}
}
