// SPDX-License-Identifier: GPL-3.0-or-later
#include "source-skin-world-position.hpp"
#include "source-skin-world-device.hpp"
#include "affine-surface.hpp"

namespace dome::detail {
std::vector<Vec3> source_skin_weighted_positions(std::span<const Vec3> points,const SkinWeights &skin,
    std::span<const AffineTransform> matrices,AffineVector zero_weight_origin,size_t scratch_bytes,
    const std::function<bool()> &cancelled) {
  const auto stop=[&]{if(cancelled&&cancelled())throw std::runtime_error("Source skin world evaluation cancelled");};
  stop();
  if(points.empty()||points.size()!=skin.vertices.size()||matrices.empty()||matrices.size()>256)
    throw std::invalid_argument("Invalid source skin world position dimensions");
#ifdef DOME_SOURCE_SKIN_WORLD_REFERENCE
  source_skin_device::batch_capacity(points.size(),matrices.size(),scratch_bytes);
  std::vector<Vec3> result(points.size());
  for(size_t v=0;v<points.size();++v){
    if((v&1023)==0)stop();
    AffineVector position{};
    bool influenced=false;
    for(const auto influence:skin.vertices[v])if(influence.weight!=0){
      influenced=true;
      if(influence.joint>=matrices.size())throw std::invalid_argument("Invalid source skin world influence");
      const auto p=matrices[influence.joint].point(affine_vector(points[v]));
      for(size_t axis=0;axis<3;++axis)position[axis]+=p[axis]*influence.weight;
    }
    result[v]=affine_position(influenced?position:zero_weight_origin);
  }
#else
  auto result=source_skin_device::apply(points,skin,matrices,zero_weight_origin,scratch_bytes,cancelled);
#endif
  stop();
  return result;
}
} // namespace dome::detail
