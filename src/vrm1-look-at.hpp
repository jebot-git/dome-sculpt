// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "source-rest-graph.hpp"
#include "dome/vrm-expression.hpp"

namespace dome::detail {
struct Vrm1LookAtFrame {
  AffineVector origin;
  Quat rotation;
};

std::optional<uint32_t> vrm1_humanoid_node(const SourceRestGraph &, const nlohmann::json &bones,
                                          const char *role);
AffineTransform vrm1_model_placement(const Scene &, uint64_t instance);
Vrm1LookAtFrame vrm1_look_at_frame(const SourceRestGraph &, const SourceRestPose &, uint32_t head,
                                  const nlohmann::json &look_at);
Vrm1ExpressionWeights evaluate_vrm1_look_at(const SourceRestGraph &, SourceRestPose &,
    const nlohmann::json &avatar, const nlohmann::json &look_at, AffineVector model_target,
    const std::function<bool()> &cancelled);
}
