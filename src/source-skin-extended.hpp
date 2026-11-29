// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "paint-grid-filter-kernel.hpp"
#include <bit>

#if defined(__CUDACC__) || defined(__HIPCC__)
#define DOME_SKIN_WIDE_FN __host__ __device__ inline
#else
#define DOME_SKIN_WIDE_FN inline
#endif

namespace dome::detail::source_skin_device {
// The original affine point evaluator rounds each multiply and add to a
// 64-bit significand, then rounds the finished coordinate to binary64.
// Binary32 vertices and binary64 matrices cannot approach extended exponent
// overflow or underflow. Keep that finite domain on GPUs without FP80.
struct Extended {
  uint64_t significand=0;
  int exponent=0; // Exponent of the normalized leading bit.
  bool negative=false;
};
inline constexpr uint64_t leading=UINT64_C(1)<<63;
inline constexpr uint64_t fraction_mask=(UINT64_C(1)<<52)-1;

DOME_SKIN_WIDE_FN int leading_zeros(uint64_t bits) {
#if defined(__CUDA_ARCH__) || defined(__HIP_DEVICE_COMPILE__)
  return __clzll(bits);
#else
  return std::countl_zero(bits);
#endif
}
DOME_SKIN_WIDE_FN Extended extended(uint64_t bits) {
  const auto fraction=bits&fraction_mask;
  const int biased=int((bits>>52)&0x7ffu);
  const bool negative=bool(bits&leading);
  if(biased)return {leading|(fraction<<11),biased-1023,negative};
  if(!fraction)return {0,0,negative};
  const auto shift=leading_zeros(fraction);
  return {fraction<<shift,-1011-shift,negative};
}
DOME_SKIN_WIDE_FN Extended round_extended(uint64_t high,uint64_t low,int exponent,bool negative) {
  if(low>leading||(low==leading&&(high&1)))if(!++high){high=leading;++exponent;}
  return {high,exponent,negative};
}
DOME_SKIN_WIDE_FN Extended multiply(Extended a,Extended b) {
  const bool negative=a.negative!=b.negative;
  if(!a.significand||!b.significand)return {0,0,negative};
  auto product=softfloat64::softfloat_mul64To128(a.significand,b.significand);
  auto exponent=a.exponent+b.exponent+1;
  if(!(product.v64&leading)){
    product.v64=(product.v64<<1)|(product.v0>>63);
    product.v0<<=1;
    --exponent;
  }
  return round_extended(product.v64,product.v0,exponent,negative);
}
DOME_SKIN_WIDE_FN Extended add(Extended a,Extended b) {
  if(!a.significand&&!b.significand)return {0,0,a.negative&&b.negative};
  if(!a.significand)return b;
  if(!b.significand)return a;
  if(a.exponent<b.exponent||(a.exponent==b.exponent&&a.significand<b.significand)){
    const auto saved=a;a=b;b=saved;
  }
  const auto distance=a.exponent-b.exponent;
  uint64_t high=0,low=0;
  if(!distance)high=b.significand;
  else if(distance<64){
    high=b.significand>>distance;
    low=b.significand<<(64-distance);
  }else if(distance==64)low=b.significand;
  else if(distance<128){
    const auto shift=distance-64;
    low=(b.significand>>shift)|uint64_t((b.significand<<(64-shift))!=0);
  }else low=1;

  if(a.negative==b.negative){
    high+=a.significand;
    if(high<a.significand){
      low=(high<<63)|(low>>1)|(low&1);
      high=(high>>1)|leading;
      ++a.exponent;
    }
  }else{
    high=a.significand-high-uint64_t(low!=0);
    low=uint64_t(0)-low;
    if(!high){
      if(!low)return {};
      high=low;
      low=0;
      a.exponent-=64;
    }
    const auto shift=leading_zeros(high);
    if(shift){
      high=(high<<shift)|(low>>(64-shift));
      low<<=shift;
      a.exponent-=shift;
    }
  }
  return round_extended(high,low,a.exponent,a.negative);
}
DOME_SKIN_WIDE_FN uint64_t narrow(Extended value) {
  const uint64_t sign=value.negative?leading:0;
  if(!value.significand||value.exponent<-1075)return sign;
  if(value.exponent>1023)return sign|UINT64_C(0x7ff0000000000000);
  const bool subnormal=value.exponent<-1022;
  const auto shift=11+(subnormal?-1022-value.exponent:0);
  if(shift==64)return sign|uint64_t(value.significand>leading);
  const uint64_t retained=value.significand>>shift;
  const uint64_t tail=value.significand&((UINT64_C(1)<<shift)-1);
  const uint64_t half=UINT64_C(1)<<(shift-1);
  const uint64_t round=uint64_t(tail>half||(tail==half&&(retained&1)));
  const uint64_t exponent=subnormal?0:uint64_t(value.exponent+1022)<<52;
  return sign|(exponent+retained+round);
}
} // namespace dome::detail::source_skin_device

#undef DOME_SKIN_WIDE_FN
