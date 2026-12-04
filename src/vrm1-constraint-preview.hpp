// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "source-rest-graph.hpp"

namespace dome::detail {
SourceRestPose evaluate_vrm1_constraint_pose(const SourceRestGraph &, SourceRestPose,
    const std::function<bool()> &cancelled);

// Detached mesh-worker view. The authored pose, archive and export inputs
// remain the authority for editing, history and native file I/O.
std::optional<Scene> vrm1_constraint_preview(const Scene &,
    const std::function<bool()> &cancelled);
}
