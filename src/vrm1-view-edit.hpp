// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "dome/source-placement.hpp"
#include <nlohmann/json.hpp>

namespace dome {
struct Vrm1ViewEdit {
  std::shared_ptr<const CreatorSourceModel> model;
  nlohmann::json settings;
  size_t metadata_bytes;
};
}

namespace dome::detail {
inline constexpr unsigned vrm1_view_scene_version = 47;
enum class Vrm1FirstPerson { Inherit, Auto, Both, ThirdOnly, FirstOnly };
Vrm1FirstPerson vrm1_first_person(const nlohmann::json &, uint32_t node);
void set_vrm1_first_person(nlohmann::json &, uint32_t node, Vrm1FirstPerson);
const nlohmann::json &effective_vrm1_view(const SceneGroup &, const std::shared_ptr<const CreatorSourceModel> &);
void replace_vrm1_view(Scene &, uint64_t object, const nlohmann::json &,
                       const std::function<bool()> &cancelled = {});
void validate_vrm1_view_edits(const Scene &);
void prune_vrm1_view_edits(Scene &);
nlohmann::json encode_vrm1_view_edits(const Scene &, nlohmann::json);
void decode_vrm1_view_edits(Scene &, const nlohmann::json &);
void overlay_vrm1_view(nlohmann::json &source, const Vrm1ViewEdit &);
}
