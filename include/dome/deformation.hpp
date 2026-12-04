// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "avatar.hpp"
#include <optional>
namespace dome {
struct RefinedSkinSource {
  uint64_t instance=0;
  uint32_t node=0;
  // Empty uses the original Shape Restore joint table. Rest fitting can
  // promote source ancestors into the live palette without changing vertices.
  std::vector<uint32_t> joint_nodes;
};
// Detached editable value. Scene owns only const instances, so history and
// worker snapshots can share authoring data without exposing mutable aliases.
struct DeformationState {
  uint64_t source = 0;
  std::optional<Skeleton> skeleton;
  std::optional<SkinWeights> skin;
  std::optional<MorphSet> morphs;
  std::optional<HumanoidMapping> humanoid;
  std::optional<HumanLandmarks> landmarks;
  std::optional<AvatarExpressions> expressions;
  // Empty vectors mean rest pose/zero morphs. These never replace rest
  // geometry.
  std::vector<JointTransform> pose;
  std::vector<float> morph_weights;
  // UV splits keep copies of one original smooth vertex in the same group.
  // Empty uses the current mesh's own vertex identities.
  std::vector<uint32_t> morph_normal_origins;
  // Keep the imported instance and mesh node independent from native
  // placement so reparenting cannot silently bind the skin to another rig.
  uint64_t source_skin_instance = 0;
  uint32_t source_skin_node = 0;
  std::vector<uint32_t> source_skin_joints;
  // A refined original skin still owns its imported mesh-node rig. Its joint
  // provenance comes from the exact imported Shape Restore checkpoint.
  std::optional<RefinedSkinSource> refined_skin_source;
  DeformationState() = default;
  explicit DeformationState(const Mesh &rest);
  void validate(const Mesh &rest) const;
  size_t resource_entries() const;
  Mesh preview(const Mesh &rest) const;
  nlohmann::json encode(const Mesh &rest) const;
  static DeformationState decode(const nlohmann::json &, const Mesh &rest);
};
} // namespace dome
