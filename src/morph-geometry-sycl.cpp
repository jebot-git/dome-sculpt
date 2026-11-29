// SPDX-License-Identifier: GPL-3.0-or-later
#include "morph-geometry-device.hpp"
#include "weight-transfer-sycl-memory.hpp"

namespace dome::detail::morph_device {
class BlendPositions;
class FaceNormals;
class AccumulateNormals;
class VertexNormals;
namespace {
class SyclMorph : public weight_transfer::SyclSurfaceMemory {
public:
  void morph_blend(Vec3 *positions,const Vec3 *delta,const float *weights,size_t terms,size_t count){
    queue_.parallel_for<BlendPositions>(sycl::range<1>{count},[=](sycl::id<1> id){
      positions[id[0]]=blend(positions[id[0]],delta,weights,id[0],count,terms);
    });
  }
  void morph_faces(const Vec3 *positions,const uint32_t *indices,Vec3 *output,size_t first,size_t count){
    queue_.parallel_for<FaceNormals>(sycl::range<1>{count},[=](sycl::id<1> id){
      const auto f=first+id[0];
      output[f]=face(positions,indices+3*f);
    });
  }
  void morph_accumulate(const Vec3 *faces,const uint32_t *corners,const uint32_t *offsets,
      const uint32_t *groups,Vec3 *sums,size_t first,size_t count,uint32_t resume){
    queue_.parallel_for<AccumulateNormals>(sycl::range<1>{count},[=](sycl::id<1> id){
      const auto row=first+id[0];
      const auto group=groups?groups[row]:uint32_t(row);
      sums[group]=accumulate(faces,corners,offsets,group,resume,resume?sums[group]:Vec3{});
    });
  }
  void morph_normals(const Vec3 *sums,const uint32_t *groups,Vec3 *output,size_t first,size_t count){
    queue_.parallel_for<VertexNormals>(sycl::range<1>{count},[=](sycl::id<1> id){
      const auto v=first+id[0];
      output[v]=unit_normal(sums[groups?groups[v]:v],[](float x){return sycl::sqrt(x);});
    });
  }
};
} // namespace
} // namespace dome::detail::morph_device

void dome::detail::morph_geometry(Mesh &mesh,std::span<const MorphTerm> terms,
    const MorphNormalSelection &select,const std::function<bool()> &cancelled) {
  morph_device::SyclMorph api;
  morph_device::run(api,mesh,terms,select,cancelled);
}
