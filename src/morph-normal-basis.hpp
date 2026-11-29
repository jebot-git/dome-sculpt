// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "dome/rig.hpp"

namespace dome::detail {
Mesh evaluate_morph(const MorphSet &,const Mesh &,std::span<const float> weights,
    std::span<const uint32_t> normal_origins,const SkinWeights *,const std::function<bool()> &);

enum class MorphNormalBasis { Geometry, PreserveRestForUnchanged };

Mesh morph_target_surface(const Mesh &rest, const MorphSet &morphs, size_t target,
                         MorphNormalBasis basis,
                         const std::function<bool()> &cancelled);

} // namespace dome::detail
