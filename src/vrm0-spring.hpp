// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "dome/import.hpp"
#include "vrm-spring-data.hpp"
#include <nlohmann/json_fwd.hpp>

namespace dome::detail {
void validate_vrm0_spring_metadata(const nlohmann::json &secondary_animation, size_t nodes,
                                   const std::function<bool()> &cancelled = {});
// The caller authenticates the VRM version, validates the secondaryAnimation
// JSON and imports the original hierarchy before compiling.
std::shared_ptr<const ImportedVrmSpringBone> compile_vrm0_springs(
    nlohmann::json secondary_animation, std::span<const ImportedNode>, const ImportLimits &,
    bool *overlapping_groups = nullptr, const VrmSpringEndpoints & = {});
// Original node ID to the first group that simulates it as a leaf.
std::vector<int> vrm0_spring_leaf_owners(const nlohmann::json &, std::span<const ImportedNode>);
}
