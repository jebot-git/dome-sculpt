// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "dome/rig.hpp"

#if defined(__CUDACC__) || defined(__HIPCC__)
#define DOME_FRAME_DEVICE __device__
#else
#define DOME_FRAME_DEVICE
#endif

namespace dome::detail::frame_pose {
struct Directions { Vec3 normal, tangent; };
struct Sample { Directions directions; float handedness=1; };
struct Joint { float normal[3][3], tangent[3][3]; };
struct Row { uint32_t first, end; };
struct Term { float weight; uint32_t mask; };
inline constexpr uint32_t normal_bit=1,tangent_bit=2;

DOME_FRAME_DEVICE inline Vec3 direction(const float (&matrix)[3][3],Vec3 v) {
  return {matrix[0][0]*v.x+matrix[0][1]*v.y+matrix[0][2]*v.z,
          matrix[1][0]*v.x+matrix[1][1]*v.y+matrix[1][2]*v.z,
          matrix[2][0]*v.x+matrix[2][1]*v.y+matrix[2][2]*v.z};
}
DOME_FRAME_DEVICE inline void add(Vec3 &out,Vec3 value,float weight) {
  out.x+=value.x*weight;
  out.y+=value.y*weight;
  out.z+=value.z*weight;
}
DOME_FRAME_DEVICE inline Sample evaluate(Sample sample,const Directions *deltas,const Term *terms,
    size_t term_count,size_t vertex,size_t stride,const Row *rows,const Influence *influences,
    const Joint *joints,bool has_tangents) {
  for(size_t t=0;t<term_count;++t){
    const auto &delta=deltas[t*stride+vertex];
    const auto term=terms[t];
    if(term.mask&normal_bit)add(sample.directions.normal,delta.normal,term.weight);
    if(term.mask&tangent_bit)add(sample.directions.tangent,delta.tangent,term.weight);
  }
  if(rows){
    Directions posed{};
    for(auto i=rows[vertex].first;i<rows[vertex].end;++i){
      const auto influence=influences[i];
      const auto &joint=joints[influence.joint];
      add(posed.normal,direction(joint.normal,sample.directions.normal),influence.weight);
      if(has_tangents)add(posed.tangent,direction(joint.tangent,sample.directions.tangent),influence.weight);
    }
    sample.directions=posed;
  }
  return sample;
}
} // namespace dome::detail::frame_pose

#undef DOME_FRAME_DEVICE
