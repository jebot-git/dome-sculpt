// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "dome/input.hpp"
#include "vrm1-spring-structure.hpp"
#include <array>
#include <memory>

namespace dome::detail {
enum class SpringPicker { Head, Tail, NewCollider, Attachment, FirstMember, Center, Joint, LegacyRoot, LegacyLeaf };

// Immutable publication. Moving through records or source nodes shares the
// current extension. Only a staged structural edit makes a new copy.
struct VrmSpringStructureView {
  uint64_t generation, revision, object, edit_authority;
  uint32_t owner;
  std::shared_ptr<const ImportedAsset> asset;
  std::shared_ptr<const nlohmann::json> original, draft;
  VrmSpringRecord kind = VrmSpringRecord::Chain;
  std::array<size_t, 3> records{};
  size_t option = 0;
  int page = vrm_spring_structure_page;
  int picker_parent = vrm_spring_structure_page;
  SpringPicker picker = SpringPicker::Head;
  size_t pending_head = 0;
  std::shared_ptr<const std::vector<size_t>> candidates;
  std::string notice;
  VrmSpringEndpoints original_endpoints, endpoints;
  std::array<float, 3> endpoint_offset{};
  size_t endpoint_axis = 0;
  uint32_t endpoint_parent = 0;
  bool endpoint_fine = false;

  bool changed() const { return draft != original || endpoints != original_endpoints; }
  bool legacy() const;
  size_t record_count() const;
  size_t record_index() const { return records[static_cast<size_t>(kind)]; }
  const nlohmann::json &record() const;
  size_t option_count() const;
  bool member_selected() const;
  bool has_endpoint() const;
  bool enabled(SpatialCommand) const;
  void act(SpatialCommand);
  std::array<std::string, 3> display() const;

private:
  VrmSpringRecord member_kind() const;
  const char *member_key() const;
  const char *children_key() const;
  uint32_t terminal() const;
  void open_endpoint(uint32_t parent);
  void open_picker(SpringPicker, int parent);
  void accept_picker();
  void replace(nlohmann::json);
};
}
