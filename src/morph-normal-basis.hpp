// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "dome/rig.hpp"

namespace dome::detail {
std::vector<uint32_t> morph_seam_groups(std::span<const Vec3> evaluated_positions,
    std::span<const uint32_t> normal_origins,const SkinWeights *,const std::function<bool()> &);
Mesh evaluate_morph(const MorphSet &,const Mesh &,std::span<const float> weights,
    std::span<const uint32_t> normal_origins,const SkinWeights *,const std::function<bool()> &);

enum class MorphNormalBasis { Geometry, PreserveRestForUnchanged };

Mesh morph_target_surface(const Mesh &rest, const MorphSet &morphs, size_t target,
                         MorphNormalBasis basis,
                         const std::function<bool()> &cancelled,
                         std::span<const uint32_t> normal_origins = {},
                         const SkinWeights *skin = nullptr);

} // namespace dome::detail
