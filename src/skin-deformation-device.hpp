// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "compute-device-buffer.hpp"
#include "skin-deformation-kernel.hpp"

namespace dome::detail::skin_deformation {
// The worker validates input owners and computes joint matrices. Device
// buffers keep those matrices resident for all batches of a detached pose.
void apply(std::span<const Joint>,const Mesh &,const SkinWeights &,Mesh &,
           const std::function<bool()> &);

inline void store(Mesh &posed,size_t vertex,Result result) {
  if(result.normal.x==0&&result.normal.y==0&&result.normal.z==0)
    throw std::invalid_argument("Skinned authored normal is singular");
  posed.positions[vertex]=result.position;
  posed.normals[vertex]=result.normal;
}

template<class Api>
void run(Api &api,std::span<const Joint> joints,const Mesh &rest,const SkinWeights &weights,
         Mesh &posed,const std::function<bool()> &cancelled) {
  const auto stop=[&]{if(cancelled&&cancelled())throw std::runtime_error("Skin deformation cancelled");};
  constexpr size_t batch_size=16'384;
  constexpr size_t influences_per_vertex=32; // Maximum validated SkinWeights row.
  const auto capacity=std::min(rest.positions.size(),batch_size);
  DeviceBuffer<Api,Joint> device_joints(api,joints.size());
  DeviceBuffer<Api,Vertex> device_vertices(api,capacity);
  DeviceBuffer<Api,Influence> device_influences(api,capacity*influences_per_vertex);
  DeviceBuffer<Api,Result> device_output(api,capacity);
  std::vector<Vertex> vertices(capacity);
  std::vector<Result> output(capacity);
  std::vector<Influence> influences;
  influences.reserve(capacity*influences_per_vertex);
  try{
    stop();
    api.upload(device_joints.data,joints.data(),joints.size_bytes());
    for(size_t first=0;first<rest.positions.size();first+=capacity){
      stop();
      const auto count=std::min(capacity,rest.positions.size()-first);
      influences.clear();
      for(size_t i=0;i<count;++i){
        const auto v=first+i;
        const auto &row=weights.vertices[v];
        const auto offset=uint32_t(influences.size());
        influences.insert(influences.end(),row.begin(),row.end());
        vertices[i]={rest.positions[v],rest.normals[v],offset,uint32_t(influences.size())};
      }
      api.upload(device_vertices.data,vertices.data(),count*sizeof(Vertex));
      api.upload(device_influences.data,influences.data(),influences.size()*sizeof(Influence));
      api.skin_vertices(device_joints.data,device_vertices.data,device_influences.data,device_output.data,count);
      api.read(output.data(),device_output.data,count*sizeof(Result));
      stop();
      for(size_t i=0;i<count;++i)store(posed,first+i,output[i]);
    }
  }catch(...){api.drain();throw;}
}
} // namespace dome::detail::skin_deformation
