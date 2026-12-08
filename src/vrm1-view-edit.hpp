// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "dome/source-placement.hpp"
#include <nlohmann/json.hpp>

namespace dome {
struct VrmViewEdit {
  std::shared_ptr<const CreatorSourceModel> model;
  nlohmann::json settings;
  size_t metadata_bytes;
};
}

namespace dome::detail {
inline constexpr unsigned vrm1_view_scene_version = 47;
inline constexpr unsigned vrm_view_scene_version = 48;
enum class Vrm1FirstPerson { Inherit, Auto, Both, ThirdOnly, FirstOnly };
Vrm1FirstPerson vrm1_first_person(const nlohmann::json &, uint32_t node);
void set_vrm1_first_person(nlohmann::json &, uint32_t node, Vrm1FirstPerson);
std::vector<uint32_t> vrm_view_mesh_nodes(const ImportedAsset &);
uint32_t vrm_view_mesh_key(const ImportedAsset &, uint32_t node);
Vrm1FirstPerson vrm_view_visibility(const nlohmann::json &, const ImportedAsset &, uint32_t node);
void set_vrm_view_visibility(nlohmann::json &, const ImportedAsset &, uint32_t node, Vrm1FirstPerson);
uint64_t vrm_view_edit_instance(const Scene &, const SculptObject &);
std::shared_ptr<const CreatorSourceModel> vrm_view_source_model(const Scene &, uint64_t);
std::vector<uint32_t> vrm_view_creator_camera_nodes(const Scene &, uint64_t);
const nlohmann::json &effective_vrm_view(const SceneGroup &, const std::shared_ptr<const CreatorSourceModel> &);
void replace_vrm_view(Scene &, uint64_t object, const nlohmann::json &,
                       const std::function<bool()> &cancelled = {});
void validate_vrm_view_edits(const Scene &);
void prune_vrm_view_edits(Scene &);
nlohmann::json encode_vrm_view_edits(const Scene &, nlohmann::json);
void decode_vrm_view_edits(Scene &, const nlohmann::json &, unsigned version);
void overlay_vrm_view(nlohmann::json &source, const VrmViewEdit &);
}
