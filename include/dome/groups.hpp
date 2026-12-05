// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "navigation.hpp"
#include <memory>
#include <cstdint>
#include <string>
namespace dome {
struct HumanoidControls;
struct SourceNodePlacement;
struct Vrm1SpringEdit;
struct Vrm1ConstraintEdit;
struct Vrm1ViewEdit;
class NativeAffineEdit;
struct SceneGroup {
  uint64_t id = 0, parent = 0;
  std::string name;
  CanvasTransform transform{};
  std::shared_ptr<const HumanoidControls> humanoid{};
  std::shared_ptr<const SourceNodePlacement> source_placement{};
  std::shared_ptr<const NativeAffineEdit> affine_edit{};
  std::shared_ptr<const Vrm1SpringEdit> vrm1_springs{};
  std::shared_ptr<const Vrm1ConstraintEdit> vrm1_constraints{};
  std::shared_ptr<const Vrm1ViewEdit> vrm1_view{};
};
} // namespace dome
