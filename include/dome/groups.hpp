// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "navigation.hpp"
#include <memory>
#include <cstdint>
#include <string>
namespace dome {
struct HumanoidControls;
struct SourceNodePlacement;
struct VrmSpringEdit;
struct Vrm1ConstraintEdit;
struct VrmViewEdit;
struct Vrm1MetaEdit;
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
  std::shared_ptr<const Vrm1MetaEdit> vrm1_meta{};
};
} // namespace dome
