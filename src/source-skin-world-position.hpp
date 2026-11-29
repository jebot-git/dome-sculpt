// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "dome/affine.hpp"
#include "dome/rig.hpp"

namespace dome::detail {
std::vector<Vec3> source_skin_weighted_positions(std::span<const Vec3>,const SkinWeights &,
    std::span<const AffineTransform>,AffineVector zero_weight_origin,size_t scratch_bytes,
    const std::function<bool()> &cancelled);
} // namespace dome::detail
