// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <cstddef>
#include <cstdint>
#include <nlohmann/json_fwd.hpp>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace dome {
struct ImportedNode;
struct ImportedAsset;
namespace detail {
// Source indexes remain in glTF coordinates until the portable compiler remaps them.
enum class VrmSpringRecord { Chain, Collider, Group };
const char *vrm_spring_table(VrmSpringRecord);
const nlohmann::json &vrm_spring_records(const nlohmann::json &, VrmSpringRecord);
std::string vrm_spring_node_label(const ImportedAsset &, size_t node);
std::string vrm_spring_record_label(const nlohmann::json &, const ImportedAsset &, VrmSpringRecord, size_t index);
std::string vrm_spring_record_name(const nlohmann::json &);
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
void erase_vrm_spring_record(nlohmann::json &, VrmSpringRecord, size_t index);
}
}
