// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "source-rest-graph.hpp"

namespace dome::detail {
struct CreatorRigPreviewPlan;
JointTransform vrm1_node_reference(const ImportedNode &, const RigMatrix &);
SourceRestPose evaluate_vrm1_constraint_pose(const SourceRestGraph &, SourceRestPose,
    const std::function<bool()> &cancelled);
SourceRestPose evaluate_vrm1_constraint_pose(const SourceRestGraph &, SourceRestPose,
    std::span<const ImportedVrmConstraint>, const std::function<bool()> &cancelled);

// Detached geometry-worker view. An explicit scope can include hidden donors
// or guides. Otherwise the view evaluates the visible meshes.
std::optional<Scene> vrm1_constraint_preview(const Scene &,
    const std::function<bool()> &cancelled, std::span<const uint64_t> objects = {});
std::optional<Scene> vrm1_gaze_preview(const Scene &, uint64_t instance, Vec3 target,
    const std::function<bool()> &cancelled, std::shared_ptr<const CreatorRigPreviewPlan> *cache = nullptr);
}
