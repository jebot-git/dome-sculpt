// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "dome/import.hpp"
#include "dome/input.hpp"
#include <memory>

namespace dome::detail {
enum class ConstraintPicker { Destination, NewSource, ExistingSource };

struct VrmConstraintView {
  uint64_t generation, revision, object, edit_authority;
  uint32_t owner;
  std::shared_ptr<const ImportedAsset> asset;
  std::shared_ptr<const std::vector<ImportedVrmConstraint>> original, draft;
  size_t selected = 0, option = 0;
  int page = vrm_constraint_page;
  bool fine = false, matches_import = true;
  ConstraintPicker picker = ConstraintPicker::Destination;
  uint32_t pending_destination = 0;
  std::shared_ptr<const std::vector<uint32_t>> candidates;

  bool changed() const { return draft != original; }
  const ImportedVrmConstraint *current() const;
  bool enabled(SpatialCommand) const;
  void act(SpatialCommand);
  std::array<std::string, 3> display() const;

private:
  void open_picker(ConstraintPicker, uint32_t at = 0);
  void accept_picker();
  void replace(std::vector<ImportedVrmConstraint>);
  void edit(ImportedVrmConstraint);
};
}
