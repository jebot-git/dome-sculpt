// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "dome/rig.hpp"

namespace dome::detail {
struct MorphTerm {
  std::span<const Vec3> delta;
  float weight;
};
struct MorphNormalGroups {
  std::vector<uint32_t> vertices;
  size_t count;
};
using MorphNormalSelection=std::function<std::optional<MorphNormalGroups>(const Mesh &)>;

std::vector<MorphTerm> active_morph_terms(const MorphSet &,std::span<const float>);
bool morph_positions_changed(const Mesh &rest,const Mesh &posed);
// Operates on a detached rest copy. The caller owns validation and publication.
// The selector authenticates any shared normal domains against the actual pose.
void morph_geometry(Mesh &,std::span<const MorphTerm>,const MorphNormalSelection &,
                    const std::function<bool()> &cancelled);
} // namespace dome::detail
