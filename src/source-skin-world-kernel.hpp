// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "dome/rig.hpp"
#include "source-skin-extended.hpp"

#if defined(__CUDACC__) || defined(__HIPCC__)
#define DOME_SKIN_WORLD_FN __host__ __device__ inline
#else
#define DOME_SKIN_WORLD_FN inline
#endif

namespace dome::detail::source_skin_device {
struct Joint { Extended column[3][4]; };
struct Vertex { Vec3 position; uint32_t first,end; };
struct PointBits { uint64_t axis[3]; };
struct Output { Vec3 position; bool point_overflow; };

DOME_SKIN_WORLD_FN uint32_t float_bits(float input) {
#if defined(__CUDA_ARCH__) || defined(__HIP_DEVICE_COMPILE__)
  return __float_as_uint(input);
#else
  return std::bit_cast<uint32_t>(input);
#endif
}
DOME_SKIN_WORLD_FN float from_float_bits(uint32_t input) {
#if defined(__CUDA_ARCH__) || defined(__HIP_DEVICE_COMPILE__)
  return __uint_as_float(input);
#else
  return std::bit_cast<float>(input);
#endif
}
DOME_SKIN_WORLD_FN Output evaluate(Vertex vertex,const Influence *weights,const Joint *joints,PointBits origin) {
  const Extended input[]{extended(paint_grid::widen_float_bits(float_bits(vertex.position.x))),
      extended(paint_grid::widen_float_bits(float_bits(vertex.position.y))),
      extended(paint_grid::widen_float_bits(float_bits(vertex.position.z)))};
  PointBits point{};
  for(auto i=vertex.first;i<vertex.end;++i){
    const auto influence=weights[i];
    const auto weight=paint_grid::widen_float_bits(float_bits(influence.weight));
    const auto &joint=joints[influence.joint];
    for(unsigned axis=0;axis<3;++axis){
      const auto &column=joint.column[axis];
      auto x=column[3];
      for(unsigned c=0;c<3;++c)x=add(x,multiply(column[c],input[c]));
      const auto transformed=narrow(x);
      const auto magnitude=transformed&~leading;
      if(magnitude>=UINT64_C(0x7ff0000000000000)||(!magnitude&&x.significand))return {{},true};
      point.axis[axis]=paint_grid::add(point.axis[axis],paint_grid::mul(transformed,weight));
    }
  }
  if(vertex.first==vertex.end)point=origin;
  return {{from_float_bits(paint_grid::narrow_float_bits(point.axis[0])),
           from_float_bits(paint_grid::narrow_float_bits(point.axis[1])),
           from_float_bits(paint_grid::narrow_float_bits(point.axis[2]))},false};
}
} // namespace dome::detail::source_skin_device

#undef DOME_SKIN_WORLD_FN
