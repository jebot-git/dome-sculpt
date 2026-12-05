// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "dome/source-placement.hpp"
#include <nlohmann/json_fwd.hpp>

namespace dome {
struct ObjectSurface;
struct Vrm1SpringEdit {
  std::shared_ptr<const CreatorSourceModel> model;
  std::shared_ptr<const ImportedVrmSpringBone> springs;
  size_t metadata_bytes;
};
}

namespace dome::detail {
inline constexpr unsigned vrm1_spring_scene_version = 45;
uint64_t vrm1_spring_edit_instance(const Scene &, const SculptObject &);
std::shared_ptr<const CreatorSourceModel> vrm1_source_instance_model(const Scene &, uint64_t);
const SceneGroup *vrm1_export_source_instance(const ObjectSurface &, const CreatorAppearance &);
bool can_edit_vrm1_springs(const Scene &, const SculptObject &);
std::shared_ptr<const ImportedVrmSpringBone> effective_vrm_springs(
    const SceneGroup &, const std::shared_ptr<const CreatorSourceModel> &);
// A null extension restores the original file settings.
void replace_vrm1_springs(Scene &, uint64_t object, const nlohmann::json &extension,
                          const std::function<bool()> &cancelled = {});
void validate_vrm1_spring_edits(const Scene &);
void prune_vrm1_spring_edits(Scene &);
nlohmann::json encode_vrm1_spring_edits(const Scene &, nlohmann::json payload);
const nlohmann::json &scene_without_vrm1_edit_envelope(const nlohmann::json &);
void decode_vrm1_spring_edits(Scene &, const nlohmann::json &records);
std::shared_ptr<const ImportedVrmSpringBone> vrm1_export_spring_edit(
    const ObjectSurface &, const CreatorAppearance &);
}
