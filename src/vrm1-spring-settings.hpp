// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <nlohmann/json_fwd.hpp>
#include <optional>
#include <span>
#include <string>
#include <vector>
#include "vrm1-spring-edit.hpp"

namespace dome {
struct ImportedAsset;
namespace detail {
struct SpringField {
  const char *label;
  const char *key;
  double step;
  double fallback = 0;
  double minimum = -1e20;
  double maximum = 1e20;
  int component = -1;
  bool named_components = false;
  double sign = 1;
};
struct SpringTarget {
  std::optional<size_t> chain;
  size_t index;
  std::string label;
  bool legacy = false;
  size_t collider_group = 0;
  bool collider() const { return !chain; }
  bool shape_editable() const { return collider() && !legacy; }
};
std::vector<SpringTarget> vrm_spring_targets(const nlohmann::json &, const ImportedAsset &,
                                            const VrmSpringEndpoints & = {});
std::span<const SpringField> vrm_spring_fields(const SpringTarget &, bool capsule);
const nlohmann::json &vrm_spring_entry(const nlohmann::json &, const SpringTarget &);
nlohmann::json &vrm_spring_entry(nlohmann::json &, const SpringTarget &);
const char *vrm_collider_shape_key(bool capsule);
double vrm_spring_field_value(const nlohmann::json &, const SpringField &);
void set_vrm_spring_field(nlohmann::json &, const SpringField &, double);
void set_vrm_collider_shape(nlohmann::json &, bool capsule);

struct SpringTargetEdit {
  std::optional<bool> capsule;
  std::array<std::optional<double>, 7> values;
  bool empty() const;
};

// A snapshot shares only the original metadata and catalog. Controller
// adjustments stage the changed values, leaving unrelated JSON on its owner.
struct VrmSpringSettingsView {
  uint64_t generation, revision, object, edit_authority;
  uint32_t owner;
  std::shared_ptr<const nlohmann::json> original;
  std::shared_ptr<const std::vector<SpringTarget>> catalog;
  size_t target = 0, field = 0;
  bool fine = false;
  std::map<size_t, SpringTargetEdit> changes;

  const SpringTarget &selection() const { return catalog->at(target); }
  bool capsule() const;
  std::span<const SpringField> fields() const;
  double default_value(size_t field) const;
  double value(size_t field) const;
  void adjust(bool increase);
  void toggle_shape();
  nlohmann::json applied(const std::function<bool()> &cancelled) const;
};
}
}
