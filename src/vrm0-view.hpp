// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "vrm1-look-at.hpp"

namespace dome::detail {
inline constexpr const char *vrm0_look_at_ranges[] = {"lookAtHorizontalInner", "lookAtHorizontalOuter",
    "lookAtVerticalUp", "lookAtVerticalDown"};
void validate_vrm0_first_person(const nlohmann::json &, size_t nodes, size_t meshes,
                                const std::function<bool()> &cancelled = {});

uint32_t vrm0_first_person_bone(const SourceRestGraph &, const nlohmann::json &avatar);
VrmLookAtFrame vrm0_head_camera_frame(const SourceRestGraph &, const SourceRestPose &, const nlohmann::json &avatar);
Vrm1ExpressionWeights evaluate_vrm0_look_at(const SourceRestGraph &, SourceRestPose &,
    const nlohmann::json &avatar, AffineVector model_target, const std::function<bool()> &cancelled);
}
