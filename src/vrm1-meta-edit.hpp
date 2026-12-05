// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "dome/source-placement.hpp"
#include <nlohmann/json.hpp>

namespace dome {
struct Vrm1MetaEdit {
  std::shared_ptr<const CreatorSourceModel> model;
  nlohmann::json metadata;
  size_t metadata_bytes;
};
}

namespace dome::detail {
inline constexpr unsigned vrm1_meta_scene_version = 51;
inline constexpr auto vrm1_public_license_url = "https://vrm.dev/licenses/1.0/";
const nlohmann::json &effective_vrm1_meta(const SceneGroup &, const std::shared_ptr<const CreatorSourceModel> &);
void replace_vrm1_meta(Scene &, uint64_t object, const nlohmann::json &,
                       const std::function<bool()> &cancelled = {});
void validate_vrm1_meta_edits(const Scene &);
void prune_vrm1_meta_edits(Scene &);
nlohmann::json encode_vrm1_meta_edits(const Scene &, nlohmann::json);
void decode_vrm1_meta_edits(Scene &, const nlohmann::json &);
}
