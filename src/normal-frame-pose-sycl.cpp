// SPDX-License-Identifier: GPL-3.0-or-later
#include "normal-frame-pose-device.hpp"
#include "weight-transfer-sycl-memory.hpp"

namespace dome::detail::frame_pose {
class EvaluateCornerFrames;
namespace {
class SyclFramePose : public weight_transfer::SyclSurfaceMemory {
public:
  void pose_frames(Sample *samples,const Directions *deltas,const Term *terms,size_t term_count,
      const Row *rows,const Influence *influences,const Joint *joints,bool has_tangents,size_t count){
    queue_.parallel_for<EvaluateCornerFrames>(sycl::range<1>{count},[=](sycl::id<1> id){
      const auto v=id[0];
      samples[v]=evaluate(samples[v],deltas,terms,term_count,v,count,rows,influences,joints,has_tangents);
    });
  }
};
} // namespace

void apply(const NormalFrameLayout &layout,const Channels &channels,std::span<const Joint> joints,
           const SkinWeights *skin,PosedNormalFrames &out,const std::function<bool()> &cancelled) {
  SyclFramePose api;
  run(api,layout,channels,joints,skin,out,cancelled);
}
} // namespace dome::detail::frame_pose
