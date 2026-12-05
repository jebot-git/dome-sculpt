// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "vrm1-look-at.hpp"

namespace dome::detail {
enum class Vrm1FirstPerson;

Vrm1FirstPerson vrm0_first_person(const nlohmann::json &first_person, uint32_t mesh);
uint32_t vrm0_first_person_bone(const SourceRestGraph &, const nlohmann::json &avatar);
VrmLookAtFrame vrm0_head_camera_frame(const SourceRestGraph &, const SourceRestPose &, const nlohmann::json &avatar);
Vrm1ExpressionWeights evaluate_vrm0_look_at(const SourceRestGraph &, SourceRestPose &,
    const nlohmann::json &avatar, AffineVector model_target, const std::function<bool()> &cancelled);
}
