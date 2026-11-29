// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "dome/math.hpp"

#if defined(__CUDACC__) || defined(__HIPCC__)
#define DOME_MORPH_DEVICE __device__
#else
#define DOME_MORPH_DEVICE
#endif

namespace dome::detail::morph_device {
inline constexpr uint32_t normal_chunk=4096;

DOME_MORPH_DEVICE inline Vec3 blend(Vec3 p,const Vec3 *delta,const float *weights,
                                    size_t vertex,size_t stride,size_t terms) {
  for(size_t t=0;t<terms;++t){
    const auto v=delta[t*stride+vertex];
    p.x+=v.x*weights[t];
    p.y+=v.y*weights[t];
    p.z+=v.z*weights[t];
  }
  return p;
}
DOME_MORPH_DEVICE inline Vec3 face(const Vec3 *positions,const uint32_t *triangle) {
  const auto a=positions[triangle[0]],b=positions[triangle[1]],c=positions[triangle[2]];
  const Vec3 u{b.x-a.x,b.y-a.y,b.z-a.z},v{c.x-a.x,c.y-a.y,c.z-a.z};
  return {u.y*v.z-u.z*v.y,u.z*v.x-u.x*v.z,u.x*v.y-u.y*v.x};
}
DOME_MORPH_DEVICE inline Vec3 accumulate(const Vec3 *faces,const uint32_t *corners,
    const uint32_t *offsets,uint32_t group,uint32_t resume,Vec3 prior) {
  const uint32_t first=offsets[group]+resume,last=offsets[group+1];
  const auto end=last-first<normal_chunk?last:first+normal_chunk;
  for(auto i=first;i<end;++i){
    const auto n=faces[corners[i]];
    prior.x+=n.x;
    prior.y+=n.y;
    prior.z+=n.z;
  }
  return prior;
}
template<class Sqrt>
DOME_MORPH_DEVICE Vec3 unit_normal(Vec3 n,Sqrt square_root) {
  const auto length=square_root(n.x*n.x+n.y*n.y+n.z*n.z);
  if(!(length>1e-12f))return {0,1,0};
  const auto scale=1.f/length;
  return {n.x*scale,n.y*scale,n.z*scale};
}
} // namespace dome::detail::morph_device

#undef DOME_MORPH_DEVICE
