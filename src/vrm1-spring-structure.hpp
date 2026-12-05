// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <cstddef>
#include <cstdint>
#include <nlohmann/json_fwd.hpp>
#include <optional>
#include <span>
#include <string>
#include <vector>
#include "vrm1-spring-edit.hpp"

namespace dome {
struct ImportedNode;
struct ImportedAsset;
namespace detail {
// Source indexes remain in glTF coordinates until the portable compiler remaps them.
enum class VrmSpringRecord { Chain, Collider, Group };
nlohmann::json empty_vrm_spring_structure(const ImportedAsset &);
const char *vrm_spring_table(VrmSpringRecord, bool legacy = false);
const nlohmann::json &vrm_spring_items(const nlohmann::json &, const char *key);
const nlohmann::json &vrm_spring_records(const nlohmann::json &, VrmSpringRecord, bool legacy = false);
std::string vrm_spring_node_label(const ImportedAsset &, size_t node);
std::string vrm_spring_record_label(const nlohmann::json &, const ImportedAsset &, VrmSpringRecord, size_t index);
std::string vrm_spring_record_name(const nlohmann::json &, bool legacy = false);
nlohmann::json vrm_spring_new_collider(size_t node);
bool vrm_spring_ancestor(std::span<const ImportedNode>, size_t ancestor, size_t node);
std::vector<uint8_t> vrm_spring_occupied(const nlohmann::json &, std::span<const ImportedNode>,
                                        std::optional<size_t> omit = {}, bool reserve_centers = false);
bool vrm_spring_path_free(std::span<const ImportedNode>, std::span<const uint8_t> occupied, size_t head, size_t tail);
bool vrm_spring_center_allowed(std::span<const ImportedNode>, std::span<const uint8_t> occupied, size_t head, size_t center);
nlohmann::json vrm_spring_joint_path(std::span<const ImportedNode>, size_t head, size_t tail);
std::optional<size_t> vrm_spring_joint_slot(std::span<const ImportedNode>,
                                          const nlohmann::json &chain, size_t node);
// Removing a collider also removes groups emptied by it and remaps surviving identities.
void erase_vrm_spring_record(nlohmann::json &, VrmSpringRecord, size_t index, bool legacy = false);
std::vector<uint8_t> vrm0_spring_root_candidates(const nlohmann::json &, std::span<const ImportedNode>);
nlohmann::json vrm0_spring_new_sphere();
std::string vrm0_spring_sphere_label(const nlohmann::json &, size_t index);
void set_vrm0_spring_center(nlohmann::json &, size_t node, size_t world);
bool valid_vrm_spring_endpoint(const std::array<float, 3> &);
std::array<float, 3> default_vrm_spring_endpoint(const ImportedAsset &, const nlohmann::json &chain);
std::array<float, 3> default_vrm0_spring_endpoint(const ImportedAsset &, uint32_t leaf);
void prune_vrm_spring_endpoints(VrmSpringEndpoints &, const nlohmann::json &extension, const ImportedAsset &);
std::string vrm_spring_endpoint_name(const ImportedAsset &, uint32_t parent);
}
}
