// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "dome/source-placement.hpp"
#include <nlohmann/json.hpp>

namespace dome {
struct VrmMetaEdit {
  std::shared_ptr<const CreatorSourceModel> model;
  nlohmann::json metadata;
  size_t metadata_bytes;
};
}

namespace dome::detail {
inline constexpr unsigned vrm1_meta_scene_version = 51;
inline constexpr unsigned vrm_meta_scene_version = 52;
inline constexpr auto vrm1_public_license_url = "https://vrm.dev/licenses/1.0/";
void validate_vrm0_meta(const nlohmann::json &, size_t textures, const std::function<bool()> & = {});
void validate_vrm_meta(const nlohmann::json &, const ImportedAsset &);
uint64_t vrm_meta_edit_instance(const Scene &, const SculptObject &);
std::shared_ptr<const CreatorSourceModel> vrm_meta_source_model(const Scene &, uint64_t instance);
const nlohmann::json &effective_vrm_meta(const SceneGroup &, const std::shared_ptr<const CreatorSourceModel> &);
void replace_vrm_meta(Scene &, uint64_t object, const nlohmann::json &,
                       const std::function<bool()> &cancelled = {});
void validate_vrm_meta_edits(const Scene &);
void prune_vrm_meta_edits(Scene &);
nlohmann::json encode_vrm_meta_edits(const Scene &, nlohmann::json);
void decode_vrm_meta_edits(Scene &, const nlohmann::json &, unsigned version);
}
