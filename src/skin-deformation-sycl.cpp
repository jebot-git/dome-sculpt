// SPDX-License-Identifier: GPL-3.0-or-later
#include "skin-deformation-device.hpp"
#include "weight-transfer-sycl-memory.hpp"

namespace dome::detail::skin_deformation {
class WeightedVertices;
namespace {
class SyclSkin : public weight_transfer::SyclSurfaceMemory {
public:
  void skin_vertices(const Joint *joints,const Vertex *vertices,const Influence *influences,
                     Result *output,size_t count){
    queue_.parallel_for<WeightedVertices>(sycl::range<1>{count},[=](sycl::id<1> id){
      output[id[0]]=evaluate(vertices[id[0]],influences,joints,
          [](float value){return sycl::sqrt(value);},[](float value){return sycl::isfinite(value);});
    });
  }
};
} // namespace

void apply(std::span<const Joint> joints,const Mesh &rest,const SkinWeights &weights,Mesh &posed,
           const std::function<bool()> &cancelled) {
  SyclSkin api;
  run(api,joints,rest,weights,posed,cancelled);
}
} // namespace dome::detail::skin_deformation
