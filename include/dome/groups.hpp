// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "navigation.hpp"
#include <array>
#include <optional>
#include <memory>
#include <cstdint>
#include <string>
namespace dome {
struct HumanoidControls;
struct SourceNodePlacement;
struct VrmSpringEdit;
struct Vrm1ConstraintEdit;
struct VrmViewEdit;
struct VrmMetaEdit;
class NativeAffineEdit;
struct SceneGroup {
  uint64_t id = 0, parent = 0;
  std::string name;
  CanvasTransform transform{};
  std::shared_ptr<const HumanoidControls> humanoid{};
  std::shared_ptr<const SourceNodePlacement> source_placement{};
  std::shared_ptr<const NativeAffineEdit> affine_edit{};
  std::shared_ptr<const VrmSpringEdit> vrm_springs{};
  std::shared_ptr<const Vrm1ConstraintEdit> vrm1_constraints{};
  std::shared_ptr<const VrmViewEdit> vrm_view{};
  std::shared_ptr<const VrmMetaEdit> vrm_meta{};
  std::shared_ptr<const VrmMetaEdit> creator_vrm1_meta{};
  std::optional<std::array<float, 2>> node_position;
};
} // namespace dome
