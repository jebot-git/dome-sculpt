// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "compute-device-buffer.hpp"
#include "dome/affine.hpp"
#include "source-skin-world-kernel.hpp"

namespace dome::detail::source_skin_device {
std::vector<Vec3> apply(std::span<const Vec3>,const SkinWeights &,std::span<const AffineTransform>,
                        AffineVector zero_weight_origin,size_t scratch_bytes,const std::function<bool()> &);

inline constexpr size_t maximum_row=32;
inline size_t batch_capacity(size_t vertices,size_t joints,size_t scratch_bytes) {
  constexpr auto stride=2*(sizeof(Vertex)+sizeof(Output)+maximum_row*sizeof(Influence));
  const auto palette_bytes=2*joints*sizeof(Joint);
  if(scratch_bytes<palette_bytes+stride)throw std::length_error("Source skin world device workspace exceeded");
  return std::min({vertices,size_t(8192),(scratch_bytes-palette_bytes)/stride});
}

template<class Api>
std::vector<Vec3> run(Api &api,std::span<const Vec3> points,const SkinWeights &skin,
    std::span<const AffineTransform> matrices,AffineVector zero_weight_origin,size_t capacity,
    const std::function<bool()> &cancelled) {
  const auto stop=[&] {if(cancelled&&cancelled())throw std::runtime_error("Source skin world evaluation cancelled");};
  std::vector<Joint> joints(matrices.size());
  for(size_t j=0;j<matrices.size();++j)for(unsigned axis=0;axis<3;++axis)for(unsigned c=0;c<4;++c)
    joints[j].column[axis][c]=extended(std::bit_cast<uint64_t>(matrices[j].matrix()[c*4+axis]));
  PointBits origin{};
  for(size_t k=0;k<3;++k)origin.axis[k]=std::bit_cast<uint64_t>(zero_weight_origin[k]);
  DeviceBuffer<Api,Joint> palette(api,joints.size());
  DeviceBuffer<Api,Vertex> device_points(api,capacity);
  DeviceBuffer<Api,Influence> device_weights(api,capacity*maximum_row);
  DeviceBuffer<Api,Output> device_results(api,capacity);
  std::vector<Vertex> vertices(capacity);
  std::vector<Output> samples(capacity);
  std::vector<Influence> weights;
  weights.reserve(capacity*maximum_row);
  std::vector<Vec3> output(points.size());
  try{
    stop();
    api.upload(palette.data,joints.data(),joints.size()*sizeof(Joint));
    for(size_t first=0;first<points.size();first+=capacity){
      stop();
      const auto count=std::min(capacity,points.size()-first);
      weights.clear();
      for(size_t i=0;i<count;++i){
        const auto v=first+i;
        const auto &row=skin.vertices[v];
        if(row.size()>maximum_row||!finite(points[v]))throw std::invalid_argument("Invalid source skin world vertex");
        const auto offset=uint32_t(weights.size());
        for(const auto influence:row)if(influence.weight!=0){
          if(influence.joint>=joints.size()||!std::isfinite(influence.weight))
            throw std::invalid_argument("Invalid source skin world influence");
          weights.push_back(influence);
        }
        vertices[i]={points[v],offset,uint32_t(weights.size())};
      }
      api.upload(device_points.data,vertices.data(),count*sizeof(Vertex));
      if(!weights.empty())api.upload(device_weights.data,weights.data(),weights.size()*sizeof(Influence));
      api.source_skin_world(device_points.data,device_weights.data,palette.data,origin,device_results.data,count);
      api.read(samples.data(),device_results.data,count*sizeof(Output));
      stop();
      for(size_t i=0;i<count;++i){
        if(samples[i].point_overflow)throw std::overflow_error("Affine arithmetic exceeds finite double precision range");
        if(!finite(samples[i].position))throw std::overflow_error("Placed geometry exceeds the float rendering coordinate range");
        output[first+i]=samples[i].position;
      }
    }
  }catch(...){api.drain();throw;}
  return output;
}
} // namespace dome::detail::source_skin_device
