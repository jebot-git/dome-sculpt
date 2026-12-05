// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "dome/source-placement.hpp"
#include <nlohmann/json.hpp>

namespace dome {
struct Vrm1ConstraintEdit {
  std::shared_ptr<const CreatorSourceModel> model;
  std::vector<ImportedVrmConstraint> constraints;
  nlohmann::json changes;
  size_t metadata_bytes;
};
}

namespace dome::detail {
inline constexpr unsigned vrm1_constraint_scene_version = 46;
std::span<const ImportedVrmConstraint> effective_vrm1_constraints(
    const SceneGroup &, const std::shared_ptr<const CreatorSourceModel> &);
bool same_vrm1_constraint(const ImportedVrmConstraint &, const ImportedVrmConstraint &);
void replace_vrm1_constraints(Scene &, uint64_t object,
    std::span<const ImportedVrmConstraint>, const std::function<bool()> &cancelled = {});
void validate_vrm1_constraint_edits(const Scene &);
void prune_vrm1_constraint_edits(Scene &);
nlohmann::json encode_vrm1_constraint_edits(const Scene &, nlohmann::json);
void decode_vrm1_constraint_edits(Scene &, const nlohmann::json &);
void overlay_vrm1_constraints(nlohmann::json &, const Vrm1ConstraintEdit &,
                              const std::function<bool()> &cancelled);
}
