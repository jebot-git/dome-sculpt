// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "dome/rig.hpp"

namespace dome::detail {
Mesh evaluate_skinned_mesh(const Mesh &,const SkinWeights &,const Skeleton &,
                           std::span<const JointTransform>,const std::function<bool()> &);
} // namespace dome::detail
