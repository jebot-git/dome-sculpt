// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "normal-frame-pose-kernel.hpp"
#include "dome/normal-frames.hpp"

namespace dome::detail {
struct NormalFrameLayout;
struct PosedNormalFrames;

namespace frame_pose {
struct ActiveTarget {
  const NormalFrameTarget *target;
  float weight;
};
struct Channel {
  const NormalFrames *frame=nullptr;
  std::vector<ActiveTarget> active;
};
using Channels=std::array<Channel,3>;

Sample base_sample(const NormalFrames &,uint32_t corner);
void append(PosedNormalFrames &,size_t role,bool has_tangents,Sample);
void apply(const NormalFrameLayout &,const Channels &,std::span<const Joint>,const SkinWeights *,
           PosedNormalFrames &,const std::function<bool()> &);
} // namespace frame_pose
} // namespace dome::detail
