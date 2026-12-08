// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "dome/input.hpp"
#include <map>
#include <memory>
#include <nlohmann/json_fwd.hpp>
#include <vector>

namespace dome {
struct ImportedAsset;
namespace detail {
enum class Vrm1FirstPerson;
class Vrm0CurveEdit;

struct VrmLookAtSettings {
  enum class Type { Default, Bone, Expression };
  struct Range {
    std::optional<double> input, output;
    bool operator==(const Range &) const = default;
  };
  bool present = false;
  Type type = Type::Default;
  std::optional<std::array<double, 3>> offset;
  std::optional<int> camera_node;
  std::array<Range, 4> ranges;
  bool operator==(const VrmLookAtSettings &) const = default;
};

struct VrmViewSettingsView {
  uint64_t generation, revision, object, edit_authority;
  uint32_t owner;
  std::shared_ptr<const ImportedAsset> asset;
  std::shared_ptr<const nlohmann::json> initial;
  std::shared_ptr<const std::vector<uint32_t>> meshes;
  std::shared_ptr<const std::vector<uint32_t>> camera_nodes;
  size_t mesh = 0, field = 0;
  Vrm1FirstPerson base_visibility{};
  int page = vrm_view_settings_page, range = -1;
  bool restored = false, fine = false;
  VrmLookAtSettings original_look, look;
  std::map<uint32_t, Vrm1FirstPerson> visibility_edits;
  std::array<std::shared_ptr<const Vrm0CurveEdit>,4> curve_edits{};
  size_t curve_key = 0, curve_field = 0;

  const nlohmann::json &base() const;
  bool legacy() const;
  bool supports_curve() const;
  Vrm1FirstPerson visibility() const;
  void update_base_visibility();
  bool modified() const;
  bool enabled(SpatialCommand) const;
  void act(SpatialCommand);
  std::optional<bool> marked(SpatialCommand) const;
  std::array<std::string, 3> display() const;
  nlohmann::json applied(const std::function<bool()> &cancelled) const;

private:
  void curve_action(SpatialCommand);
};

VrmLookAtSettings read_vrm_look_at(const nlohmann::json &view, bool legacy = false);
}
}
