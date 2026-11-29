// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "compute-device-buffer.hpp"
#include "normal-frame-pose.hpp"
#include "normal-frame-runtime.hpp"

namespace dome::detail::frame_pose {
template<class Api>
void run(Api &api,const NormalFrameLayout &layout,const Channels &channels,std::span<const Joint> joints,
         const SkinWeights *skin,PosedNormalFrames &out,const std::function<bool()> &cancelled) {
  const auto stop=[&]{if(cancelled&&cancelled())throw std::runtime_error("Normal frame preview cancelled");};
  size_t max_terms=0;
  for(const auto &channel:channels)max_terms=std::max(max_terms,channel.active.size());
  // Bound packed direction deltas to 3 MiB even for a many-target pose.
  const auto capacity=std::min({layout.vertices.size(),size_t(8192),131'072/std::max(size_t(1),max_terms)});
  DeviceBuffer<Api,Joint> palette(api,joints.size());
  DeviceBuffer<Api,Row> device_rows(api,skin?capacity:0);
  DeviceBuffer<Api,Influence> device_influences(api,skin?capacity*32:0);
  DeviceBuffer<Api,Sample> device_samples(api,capacity);
  DeviceBuffer<Api,Directions> device_deltas(api,capacity*max_terms);
  std::array<std::vector<Term>,3> terms;
  std::array<std::unique_ptr<DeviceBuffer<Api,Term>>,3> device_terms;
  for(size_t r=0;r<channels.size();++r)if(!channels[r].active.empty()){
    auto &list=terms[r];
    for(const auto &[target,weight]:channels[r].active)
      list.push_back({weight,(target->normals.empty()?0:normal_bit)|(target->tangents.empty()?0:tangent_bit)});
    device_terms[r]=std::make_unique<DeviceBuffer<Api,Term>>(api,list.size());
  }
  std::vector<Sample> samples(capacity);
  std::vector<Row> rows(skin?capacity:0);
  std::vector<Influence> influences;
  if(skin)influences.reserve(capacity*32);
  std::vector<Directions> deltas(capacity*max_terms);
  try{
    stop();
    if(palette.data)api.upload(palette.data,joints.data(),joints.size_bytes());
    for(size_t r=0;r<terms.size();++r)if(device_terms[r])
      api.upload(device_terms[r]->data,terms[r].data(),terms[r].size()*sizeof(Term));
    for(size_t first=0;first<layout.vertices.size();first+=capacity){
      stop();
      const auto count=std::min(capacity,layout.vertices.size()-first);
      if(skin){
        influences.clear();
        for(size_t v=0;v<count;++v){
          const auto &row=skin->vertices.at(layout.vertices[first+v]);
          const auto offset=uint32_t(influences.size());
          influences.insert(influences.end(),row.begin(),row.end());
          rows[v]={offset,uint32_t(influences.size())};
        }
        // All selected roles read these same ordered influences.
        api.upload(device_rows.data,rows.data(),count*sizeof(Row));
        api.upload(device_influences.data,influences.data(),influences.size()*sizeof(Influence));
      }
      for(size_t r=0;r<channels.size();++r)if(const auto *frame=channels[r].frame){
        stop();
        const auto &active=channels[r].active;
        for(size_t t=0;t<active.size();++t){
          const auto &target=*active[t].target;
          const auto mask=terms[r][t].mask;
          for(size_t v=0;v<count;++v){
            const auto c=layout.corners.at(first+v);
            deltas[t*count+v]={mask&normal_bit?target.normals.at(c):Vec3{},
                               mask&tangent_bit?target.tangents.at(c):Vec3{}};
          }
        }
        for(size_t v=0;v<count;++v)samples[v]=base_sample(*frame,layout.corners.at(first+v));
        api.upload(device_samples.data,samples.data(),count*sizeof(Sample));
        if(!active.empty())api.upload(device_deltas.data,deltas.data(),active.size()*count*sizeof(Directions));
        const bool has_tangents=!frame->tangents.empty();
        api.pose_frames(device_samples.data,device_deltas.data,device_terms[r]?device_terms[r]->data:nullptr,
            active.size(),device_rows.data,device_influences.data,palette.data,has_tangents,count);
        api.read(samples.data(),device_samples.data,count*sizeof(Sample));
        stop();
        for(size_t v=0;v<count;++v)append(out,r,has_tangents,samples[v]);
      }
    }
  }catch(...){api.drain();throw;}
}
} // namespace dome::detail::frame_pose
