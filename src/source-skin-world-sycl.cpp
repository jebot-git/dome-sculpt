// SPDX-License-Identifier: GPL-3.0-or-later
#include "source-skin-world-device.hpp"
#include "weight-transfer-sycl-memory.hpp"

namespace dome::detail::source_skin_device {
class SourceWorldVertices;
namespace {
class SyclSourceSkin : public weight_transfer::SyclSurfaceMemory {
public:
  void source_skin_world(const Vertex *points,const Influence *weights,const Joint *joints,
                         PointBits origin,Output *result,size_t count){
    queue_.parallel_for<SourceWorldVertices>(sycl::range<1>{count},[=](sycl::id<1> id){
      const auto v=id[0];
      result[v]=evaluate(points[v],weights,joints,origin);
    });
  }
};
} // namespace
std::vector<Vec3> apply(std::span<const Vec3> points,const SkinWeights &skin,
    std::span<const AffineTransform> matrices,AffineVector origin,size_t scratch_bytes,
    const std::function<bool()> &cancelled) {
  const auto capacity=batch_capacity(points.size(),matrices.size(),scratch_bytes);
  SyclSourceSkin api;
  return run(api,points,skin,matrices,origin,capacity,cancelled);
}
} // namespace dome::detail::source_skin_device
