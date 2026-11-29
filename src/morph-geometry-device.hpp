// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "compute-device-buffer.hpp"
#include "morph-geometry.hpp"
#include "morph-geometry-kernel.hpp"

namespace dome::detail::morph_device {
inline constexpr size_t max_batch=65'536;

template<class Api>
void recalculate_normals(Api &api,Mesh &mesh,const Vec3 *positions,const MorphNormalGroups &groups,
                         const auto &stop) {
  const auto group=[&](uint32_t v){return groups.vertices.empty()?v:groups.vertices[v];};
  std::vector<uint32_t> offsets(groups.count+1);
  for(size_t c=0;c<mesh.indices.size();++c){
    if((c&4095)==0)stop();
    ++offsets[group(mesh.indices[c])+1];
  }
  for(size_t g=1;g<offsets.size();++g){
    if((g&4095)==0)stop();
    offsets[g]+=offsets[g-1];
  }
  std::vector<uint32_t> corners(mesh.indices.size());
  {
    // Stable incidence order reproduces the authored triangle/corner sum
    // without floating-point atomics or an order-dependent parallel reduction.
    auto cursor=offsets;
    for(size_t c=0;c<mesh.indices.size();++c){
      if((c&4095)==0)stop();
      corners[cursor[group(mesh.indices[c])]++]=uint32_t(c/3);
    }
  }
  const auto degree=[&](uint32_t g){return offsets[g+1]-offsets[g];};
  std::vector<uint32_t> high_valence;
  for(size_t g=0;g<groups.count;++g){
    if((g&4095)==0)stop();
    if(degree(uint32_t(g))>normal_chunk)high_valence.push_back(uint32_t(g));
  }
  std::ranges::sort(high_valence,[&](auto a,auto b){return degree(a)>degree(b);});

  DeviceBuffer<Api,uint32_t> indices(api,mesh.indices.size()),incidences(api,corners.size()),
      rows(api,offsets.size()),mapping(api,groups.vertices.size()),tail(api,high_valence.size());
  DeviceBuffer<Api,Vec3> faces(api,mesh.indices.size()/3),sums(api,groups.count),
      output(api,mesh.normals.size());
  const auto batch=[&](size_t total,const auto &launch){
    for(size_t first=0;first<total;first+=max_batch){
      stop();
      launch(first,std::min(max_batch,total-first));
      api.wait();
    }
  };
  try{
    stop();
    api.upload(indices.data,mesh.indices.data(),mesh.indices.size()*sizeof(uint32_t));
    api.upload(incidences.data,corners.data(),corners.size()*sizeof(uint32_t));
    api.upload(rows.data,offsets.data(),offsets.size()*sizeof(uint32_t));
    if(mapping.data)api.upload(mapping.data,groups.vertices.data(),groups.vertices.size()*sizeof(uint32_t));
    if(tail.data)api.upload(tail.data,high_valence.data(),high_valence.size()*sizeof(uint32_t));
    batch(mesh.indices.size()/3,[&](size_t first,size_t count){
      api.morph_faces(positions,indices.data,faces.data,first,count);
    });
    batch(groups.count,[&](size_t first,size_t count){
      api.morph_accumulate(faces.data,incidences.data,rows.data,nullptr,sums.data,first,count,0);
    });
    size_t remaining=high_valence.size();
    for(uint32_t resume=normal_chunk;remaining;resume+=normal_chunk){
      while(remaining&&degree(high_valence[remaining-1])<=resume)--remaining;
      batch(remaining,[&](size_t first,size_t count){
        api.morph_accumulate(faces.data,incidences.data,rows.data,tail.data,sums.data,first,count,resume);
      });
    }
    batch(mesh.normals.size(),[&](size_t first,size_t count){
      api.morph_normals(sums.data,mapping.data,output.data,first,count);
    });
    api.read(mesh.normals.data(),output.data,mesh.normals.size()*sizeof(Vec3));
    stop();
  }catch(...){api.drain();throw;}
}

template<class Api>
void run(Api &api,Mesh &mesh,std::span<const MorphTerm> terms,const MorphNormalSelection &select,
         const std::function<bool()> &cancelled) {
  const auto stop=[&]{if(cancelled&&cancelled())throw std::runtime_error("Morph geometry evaluation cancelled");};
  stop();
  DeviceBuffer<Api,Vec3> positions(api,mesh.positions.size());
  try{
    api.upload(positions.data,mesh.positions.data(),mesh.positions.size()*sizeof(Vec3));
    api.wait();
  }catch(...){api.drain();throw;}
  if(!terms.empty()){
    // Keep one bounded upload for a block of vertices regardless of the
    // number of active terms. Retain the evaluated positions for normals.
    const size_t capacity=std::min(mesh.positions.size(),std::min(max_batch,524'288/terms.size()));
    std::vector<Vec3> deltas(capacity*terms.size());
    std::vector<float> weights;
    for(const auto &term:terms)weights.push_back(term.weight);
    DeviceBuffer<Api,Vec3> device_deltas(api,deltas.size());
    DeviceBuffer<Api,float> device_weights(api,weights.size());
    try{
      api.upload(device_weights.data,weights.data(),weights.size()*sizeof(float));
      for(size_t first=0;first<mesh.positions.size();first+=capacity){
        stop();
        const auto count=std::min(capacity,mesh.positions.size()-first);
        for(size_t t=0;t<terms.size();++t)
          std::copy_n(terms[t].delta.data()+first,count,deltas.data()+t*count);
        api.upload(device_deltas.data,deltas.data(),count*terms.size()*sizeof(Vec3));
        api.morph_blend(positions.data+first,device_deltas.data,device_weights.data,terms.size(),count);
        api.wait();
      }
      api.read(mesh.positions.data(),positions.data,mesh.positions.size()*sizeof(Vec3));
    }catch(...){api.drain();throw;}
  }
  stop();
  if(select)if(const auto normals=select(mesh))recalculate_normals(api,mesh,positions.data,*normals,stop);
  stop();
}
} // namespace dome::detail::morph_device
