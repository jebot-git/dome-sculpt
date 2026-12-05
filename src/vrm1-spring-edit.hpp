// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "dome/source-placement.hpp"
#include <map>
#include <nlohmann/json_fwd.hpp>

namespace dome {
struct ObjectSurface;
using VrmSpringEndpoints = std::map<uint32_t, std::array<float, 3>>;
struct VrmSpringEdit {
  std::shared_ptr<const CreatorSourceModel> model;
  std::shared_ptr<const ImportedVrmSpringBone> springs;
  size_t metadata_bytes;
  VrmSpringEndpoints endpoints;
};
}

namespace dome::detail {
inline constexpr unsigned vrm1_spring_scene_version = 45;
inline constexpr unsigned vrm0_spring_scene_version = 49;
inline constexpr unsigned vrm_spring_endpoint_scene_version = 50;
uint64_t vrm_spring_edit_instance(const Scene &, const SculptObject &);
uint64_t vrm1_spring_edit_instance(const Scene &, const SculptObject &);
std::shared_ptr<const CreatorSourceModel> vrm_source_instance_model(const Scene &, uint64_t);
const SceneGroup *vrm_export_source_instance(const ObjectSurface &, const CreatorAppearance &);
bool can_edit_vrm_spring_settings(const Scene &, const SculptObject &);
std::shared_ptr<const ImportedVrmSpringBone> effective_vrm_springs(
    const SceneGroup &, const std::shared_ptr<const CreatorSourceModel> &);
// A null extension restores the original file settings.
void replace_vrm_springs(Scene &, uint64_t object, const nlohmann::json &extension,
                          const std::function<bool()> &cancelled = {});
void replace_vrm_spring_structure(Scene &, uint64_t object, const nlohmann::json &extension,
                                  const VrmSpringEndpoints &, const std::function<bool()> &cancelled = {});
void validate_vrm_spring_edits(const Scene &);
void prune_vrm_spring_edits(Scene &);
nlohmann::json encode_vrm_spring_edits(const Scene &, nlohmann::json payload, unsigned version);
const nlohmann::json &scene_without_vrm_edit_envelopes(const nlohmann::json &);
void decode_vrm_spring_edits(Scene &, const nlohmann::json &records, unsigned version);
const VrmSpringEdit *vrm_export_spring_edit(const ObjectSurface &, const CreatorAppearance &);
void overlay_vrm_spring_endpoints(nlohmann::json &document, const VrmSpringEdit &);
}
