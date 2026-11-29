// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "dome/rig.hpp"

#if defined(__CUDACC__) || defined(__HIPCC__)
#define DOME_SKIN_DEVICE __device__
#else
#define DOME_SKIN_DEVICE
#endif

namespace dome::detail::skin_deformation {
struct Joint {
  float position[3][4];
  float normal[3][3];
};
struct Vertex {
  Vec3 position, normal;
  uint32_t first, end;
};
struct Result {
  Vec3 position, normal;
};

template<class Sqrt,class Finite>
DOME_SKIN_DEVICE Result evaluate(Vertex vertex,const Influence *influences,const Joint *joints,
                                  Sqrt square_root,Finite finite) {
  float position[3]{},normal[3]{};
  const auto xyz=vertex.position;
  const auto direction=vertex.normal;
  for(uint32_t i=vertex.first;i<vertex.end;++i){
    const auto influence=influences[i];
    const auto &joint=joints[influence.joint];
    for(unsigned axis=0;axis<3;++axis){
      const auto &p=joint.position[axis];
      const auto &n=joint.normal[axis];
      position[axis]+=(p[0]*xyz.x+p[1]*xyz.y+p[2]*xyz.z+p[3])*influence.weight;
      normal[axis]+=(n[0]*direction.x+n[1]*direction.y+n[2]*direction.z)*influence.weight;
    }
  }
  const float length=square_root(normal[0]*normal[0]+normal[1]*normal[1]+normal[2]*normal[2]);
  const float scale=finite(length)&&length>=1e-10f?1.f/length:0.f;
  return {{position[0],position[1],position[2]},
          scale!=0?Vec3{normal[0]*scale,normal[1]*scale,normal[2]*scale}:Vec3{}};
}
} // namespace dome::detail::skin_deformation

#undef DOME_SKIN_DEVICE
