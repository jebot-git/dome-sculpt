// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "source-rest-graph.hpp"
#include "dome/vrm-expression.hpp"

namespace dome::detail {
struct VrmLookAtFrame {
  AffineVector origin;
  Quat rotation;
};
enum class VrmForward { PositiveZ, NegativeZ };
struct VrmGazeAngles { double yaw, pitch; };

std::optional<uint32_t> vrm_humanoid_node(const SourceRestGraph &, std::optional<uint32_t> original, const char *role);
std::optional<uint32_t> vrm1_humanoid_node(const SourceRestGraph &, const nlohmann::json &bones,
                                          const char *role);
AffineTransform vrm_model_placement(const Scene &, uint64_t instance);
VrmLookAtFrame vrm_look_at_frame(const SourceRestGraph &, const SourceRestPose &, uint32_t head,
                                AffineVector offset, VrmForward);
VrmGazeAngles vrm_gaze_angles(const VrmLookAtFrame &, AffineVector target);
void pose_vrm_gaze_eye(const SourceRestGraph &, SourceRestPose &, uint32_t eye,
                      Quat gaze_axes, double yaw, double pitch);
void pose_vrm0_gaze_eye(const SourceRestGraph &, SourceRestPose &, uint32_t eye, double yaw, double pitch);
AffineVector vrm1_look_at_offset(const RigMatrix &original_head, const RigMatrix &fitted_head,
                                const nlohmann::json &look_at);
VrmLookAtFrame vrm1_look_at_frame(const SourceRestGraph &, const SourceRestPose &,
                                  uint32_t original_head, uint32_t head,
                                  const nlohmann::json &look_at);
Vrm1ExpressionWeights evaluate_vrm1_look_at(const SourceRestGraph &, SourceRestPose &,
    const nlohmann::json &avatar, const nlohmann::json &look_at, AffineVector model_target,
    const std::function<bool()> &cancelled);
}
