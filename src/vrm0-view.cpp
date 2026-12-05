// SPDX-License-Identifier: GPL-3.0-or-later
#include "vrm0-view.hpp"
#include "vrm1-view-edit.hpp"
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
  if (curve.size() % 4) throw std::invalid_argument("VRM 0.0 gaze curves require time, value and two tangents per key");
  struct Key { double time, value, in, out; };
  std::vector<Key> keys;
  keys.reserve(curve.size() / 4);
  for (size_t i = 0; i < curve.size(); i += 4) {
    if ((i & 1023) == 0 && cancelled && cancelled()) throw std::runtime_error("VRM gaze curve evaluation cancelled");
    keys.push_back({curve[i].get<double>(), curve[i+1].get<double>(), curve[i+2].get<double>(), curve[i+3].get<double>()});
  }
  std::stable_sort(keys.begin(), keys.end(), [](const Key &a, const Key &b) { return a.time < b.time; });
  if (t <= keys.front().time) return keys.front().value;
  if (t >= keys.back().time) return keys.back().value;
  const auto next = std::upper_bound(keys.begin(), keys.end(), t, [](double time, const Key &key) { return time < key.time; });
  const auto &a = *(next - 1), &b = *next;
  const double width = b.time - a.time;
  const double s = (t - a.time) / width;
  const double square = s * s, cube = square * s;
  return (2*cube - 3*square + 1)*a.value + (cube - 2*square + s)*width*a.out +
         (-2*cube + 3*square)*b.value + (cube - square)*width*b.in;
}
}

Vrm1FirstPerson vrm0_first_person(const J &first, uint32_t mesh) {
  const auto annotations = first.find("meshAnnotations");
  if (annotations == first.end()) return Vrm1FirstPerson::Auto;
  const auto found = std::ranges::find_if(*annotations, [&](const J &row) { return row.at("mesh") == mesh; });
  if (found == annotations->end()) return Vrm1FirstPerson::Auto;
  const auto flag = found->value("firstPersonFlag", "Auto");
  if (flag == "Both") return Vrm1FirstPerson::Both;
  if (flag == "FirstPersonOnly") return Vrm1FirstPerson::FirstOnly;
  if (flag == "ThirdPersonOnly") return Vrm1FirstPerson::ThirdOnly;
  return Vrm1FirstPerson::Auto;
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
