// SPDX-License-Identifier: GPL-3.0-or-later
#include "vrm1-constraint-xr.hpp"
#include "vrm1-constraint-edit.hpp"
#include "vrm1-spring-structure.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>

namespace dome::detail {
namespace {
using Command = SpatialCommand;
using Kind = ImportedVrmConstraint::Kind;
constexpr std::array<int8_t, 3> roll_axes{1, 2, 3};
constexpr std::array<int8_t, 6> aim_axes{1, -1, 2, -2, 3, -3};
constexpr std::array kind_names{"Roll", "Aim", "Rotation"};

bool same(std::span<const ImportedVrmConstraint> a, std::span<const ImportedVrmConstraint> b) {
  return std::ranges::equal(a, b, same_vrm1_constraint);
}
}

const ImportedVrmConstraint *VrmConstraintView::current() const {
  return selected < draft->size() ? &(*draft)[selected] : nullptr;
}

bool VrmConstraintView::enabled(Command command) const {
  const auto *entry = current();
  if (page == vrm_constraint_picker_page) {
    switch (command) {
      case Command::ConstraintPickPrevious:
      case Command::ConstraintPickEarlier: return option > 0;
      case Command::ConstraintPickNext:
      case Command::ConstraintPickLater: return option + 1 < candidates->size();
      case Command::ConstraintPickSelect: return option < candidates->size();
      case Command::ConstraintBack: return true;
      default: return false;
    }
  }
  if (page == vrm_constraint_settings_page) {
    switch (command) {
      case Command::ConstraintPreviousAxis:
      case Command::ConstraintNextAxis: return entry && entry->kind != Kind::Rotation;
      case Command::ConstraintDecrease: return entry && entry->weight > 0;
      case Command::ConstraintIncrease: return entry && entry->weight < 1;
      case Command::ConstraintFine:
      case Command::ConstraintBack: return true;
      default: return false;
    }
  }
  switch (command) {
    case Command::ConstraintPrevious:
    case Command::ConstraintNext: return draft->size() > 1;
    case Command::ConstraintAdd: return asset->nodes.size() > 1 && draft->size() < asset->nodes.size();
    case Command::ConstraintSource: return entry && asset->nodes.size() > 2;
    case Command::ConstraintRoll: return entry && entry->kind != Kind::Roll;
    case Command::ConstraintAim: return entry && entry->kind != Kind::Aim;
    case Command::ConstraintRotation: return entry && entry->kind != Kind::Rotation;
    case Command::ConstraintSettings:
    case Command::ConstraintRemove: return entry != nullptr;
    case Command::ConstraintRestore: return !matches_import;
    case Command::ConstraintCancel: return true;
    case Command::ConstraintApply: return changed();
    default: return false;
  }
}

void VrmConstraintView::open_picker(ConstraintPicker role, uint32_t at) {
  auto nodes = std::make_shared<std::vector<uint32_t>>();
  nodes->reserve(asset->nodes.size());
  auto constraint = draft->begin();
  for (uint32_t node = 0; node < asset->nodes.size(); ++node) {
    if (role == ConstraintPicker::Destination) {
      if (constraint != draft->end() && constraint->destination == node) {
        ++constraint;
        continue;
      }
    } else if (node == pending_destination) {
      continue;
    }
    nodes->push_back(node);
  }
  const auto found = std::ranges::lower_bound(*nodes, at);
  option = found == nodes->end() ? 0 : size_t(found - nodes->begin());
  picker = role;
  candidates = std::move(nodes);
  page = vrm_constraint_picker_page;
}

void VrmConstraintView::accept_picker() {
  const auto node = candidates->at(option);
  if (picker == ConstraintPicker::Destination) {
    pending_destination = node;
    open_picker(ConstraintPicker::NewSource);
    return;
  }
  auto entry = picker == ConstraintPicker::ExistingSource
      ? *current() : ImportedVrmConstraint{pending_destination, node, Kind::Rotation};
  entry.source = node;
  edit(entry);
  candidates.reset();
  page = vrm_constraint_page;
}

void VrmConstraintView::replace(std::vector<ImportedVrmConstraint> entries) {
  matches_import = same(entries, asset->vrm_constraints);
  draft = same(entries, *original) ? original
      : std::make_shared<const std::vector<ImportedVrmConstraint>>(std::move(entries));
  selected = draft->empty() ? 0 : std::min(selected, draft->size() - 1);
}

void VrmConstraintView::edit(ImportedVrmConstraint entry) {
  auto entries = *draft;
  const auto pos = std::ranges::lower_bound(entries, entry.destination, {}, &ImportedVrmConstraint::destination);
  selected = size_t(pos - entries.begin());
  if (pos == entries.end() || pos->destination != entry.destination) entries.insert(pos, entry);
  else *pos = entry;
  replace(std::move(entries));
}

void VrmConstraintView::act(Command command) {
  switch (command) {
    case Command::ConstraintPrevious: selected = (selected + draft->size() - 1) % draft->size(); break;
    case Command::ConstraintNext: selected = (selected + 1) % draft->size(); break;
    case Command::ConstraintAdd: open_picker(ConstraintPicker::Destination); break;
    case Command::ConstraintSource:
      pending_destination = current()->destination;
      open_picker(ConstraintPicker::ExistingSource, current()->source);
      break;
    case Command::ConstraintPickPrevious: --option; break;
    case Command::ConstraintPickNext: ++option; break;
    case Command::ConstraintPickEarlier: option -= std::min<size_t>(10, option); break;
    case Command::ConstraintPickLater: option = std::min(option + 10, candidates->size() - 1); break;
    case Command::ConstraintPickSelect: accept_picker(); break;
    case Command::ConstraintBack:
      if (page == vrm_constraint_picker_page && picker == ConstraintPicker::NewSource)
        open_picker(ConstraintPicker::Destination, pending_destination);
      else {
        candidates.reset();
        page = vrm_constraint_page;
      }
      break;
    case Command::ConstraintRoll:
    case Command::ConstraintAim:
    case Command::ConstraintRotation: {
      auto entry = *current();
      entry.kind = Kind(int(command) - int(Command::ConstraintRoll));
      entry.axis = entry.kind == Kind::Rotation ? 0 : 1;
      edit(entry);
      break;
    }
    case Command::ConstraintSettings: page = vrm_constraint_settings_page; break;
    case Command::ConstraintPreviousAxis:
    case Command::ConstraintNextAxis: {
      auto entry = *current();
      const auto axes = entry.kind == Kind::Roll ? std::span<const int8_t>(roll_axes)
                                                : std::span<const int8_t>(aim_axes);
      const auto offset = std::ranges::find(axes, entry.axis) - axes.begin();
      entry.axis = axes[(offset + (command == Command::ConstraintNextAxis ? 1 : axes.size() - 1)) % axes.size()];
      edit(entry);
      break;
    }
    case Command::ConstraintDecrease:
    case Command::ConstraintIncrease: {
      auto entry = *current();
      const auto step = (fine ? .005 : .05) * (command == Command::ConstraintIncrease ? 1 : -1);
      entry.weight = float(std::clamp(std::round((entry.weight + step) * 1e6) / 1e6, 0., 1.));
      edit(entry);
      break;
    }
    case Command::ConstraintFine: fine = !fine; break;
    case Command::ConstraintRemove: {
      auto entries = *draft;
      entries.erase(entries.begin() + selected);
      replace(std::move(entries));
      break;
    }
    case Command::ConstraintRestore: replace(asset->vrm_constraints); break;
    default: break;
  }
}

std::array<std::string, 3> VrmConstraintView::display() const {
  if (page == vrm_constraint_picker_page) {
    return {picker == ConstraintPicker::Destination ? "Choose destination" : "Choose source",
        vrm_spring_node_label(*asset, candidates->at(option)),
        std::to_string(option + 1) + " / " + std::to_string(candidates->size())};
  }
  const auto *entry = current();
  if (!entry) return {"No constraints", "Choose Add to create one", changed() ? "Draft edited" : ""};
  const auto destination = vrm_spring_node_label(*asset, entry->destination);
  std::string type = kind_names.at(size_t(entry->kind));
  if (entry->axis) {
    type += "  ";
    if (entry->kind == Kind::Aim) type += entry->axis < 0 ? "-" : "+";
    type += char('X' + std::abs(int(entry->axis)) - 1);
  }
  char weight[32];
  std::snprintf(weight, sizeof(weight), "%.5g", double(entry->weight));
  type += "   Weight  ";
  type += weight;
  if (page == vrm_constraint_settings_page)
    return {destination, type, fine ? "Fine  0.005" : "Coarse  0.05"};
  return {destination, "Source  " + vrm_spring_node_label(*asset, entry->source),
      type + (changed() ? "  ·  Draft edited" : "")};
}
}
