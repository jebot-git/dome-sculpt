// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "dome/source-placement.hpp"
#include <nlohmann/json.hpp>

namespace dome {
struct VrmMetaEdit {
  std::shared_ptr<const CreatorSourceModel> model;
  nlohmann::json metadata;
  std::shared_ptr<const ImportedImage> thumbnail;
  size_t metadata_bytes;
};
}

namespace dome::detail {
const CreatorAppearance *vrm_creator_source(const Scene &, uint64_t instance);
inline constexpr unsigned vrm1_meta_scene_version = 51;
inline constexpr unsigned vrm_meta_scene_version = 52;
inline constexpr unsigned vrm_thumbnail_scene_version = 53;
inline constexpr unsigned creator_vrm1_meta_scene_version = 54;
inline bool is_vrm_meta_scene_version(const nlohmann::json &version) {
  return version == vrm1_meta_scene_version || version == vrm_meta_scene_version ||
         version == vrm_thumbnail_scene_version || version == creator_vrm1_meta_scene_version;
}
inline constexpr auto vrm1_public_license_url = "https://vrm.dev/licenses/1.0/";
void validate_vrm0_meta(const nlohmann::json &, size_t textures, const std::function<bool()> & = {});
void validate_vrm_meta(const nlohmann::json &, const ImportedAsset &, bool creator_vrm1 = false);
uint64_t vrm_meta_edit_instance(const Scene &, const SculptObject &);
std::shared_ptr<const CreatorSourceModel> vrm_meta_source_model(const Scene &, uint64_t instance);
const nlohmann::json &effective_vrm_meta(const SceneGroup &, const std::shared_ptr<const CreatorSourceModel> &);
struct VrmMetaSource {
  std::shared_ptr<const CreatorSourceModel> model;
  std::shared_ptr<const nlohmann::json> initial, defaults;
  std::shared_ptr<const ImportedImage> thumbnail, default_thumbnail;
  bool legacy = false;
};
bool can_edit_creator_vrm1_meta(const Scene &, const SculptObject &);
VrmMetaSource vrm_meta_editor_source(const Scene &, const SculptObject &, bool creator_vrm1);
nlohmann::json creator_vrm1_meta_defaults(const nlohmann::json &legacy);
std::shared_ptr<const ImportedImage> load_vrm_thumbnail(const std::filesystem::path &,
                                                       const std::function<bool()> &cancelled = {});
void replace_vrm_meta(Scene &, uint64_t object, const nlohmann::json &,
                       const std::function<bool()> &cancelled = {},
                       std::shared_ptr<const ImportedImage> thumbnail = {});
// A null metadata pointer restores the inherited creator publication settings.
void replace_creator_vrm1_meta(Scene &, uint64_t object, const nlohmann::json *,
                               const std::function<bool()> &cancelled = {},
                               std::shared_ptr<const ImportedImage> thumbnail = {});
void validate_vrm_meta_edits(const Scene &);
void prune_vrm_meta_edits(Scene &);
nlohmann::json encode_vrm_meta_edits(const Scene &, nlohmann::json);
void decode_vrm_meta_edits(Scene &, const nlohmann::json &, unsigned version);
}
