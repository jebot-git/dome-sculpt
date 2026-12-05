// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <cstddef>
#include <cstdint>
#include <nlohmann/json_fwd.hpp>
#include <optional>
#include <span>

namespace dome {
struct ImportedNode;
namespace detail {
// Source indexes remain in glTF coordinates until the portable compiler remaps them.
enum class VrmSpringRecord { Chain, Collider, Group };
const char *vrm_spring_table(VrmSpringRecord);
const nlohmann::json &vrm_spring_records(const nlohmann::json &, VrmSpringRecord);
bool vrm_spring_ancestor(std::span<const ImportedNode>, size_t ancestor, size_t node);
nlohmann::json vrm_spring_joint_path(std::span<const ImportedNode>, size_t head, size_t tail);
std::optional<size_t> vrm_spring_joint_slot(std::span<const ImportedNode>,
                                          const nlohmann::json &chain, size_t node);
// Removing a collider also removes groups emptied by it and remaps surviving identities.
void erase_vrm_spring_record(nlohmann::json &, VrmSpringRecord, size_t index);
}
}
