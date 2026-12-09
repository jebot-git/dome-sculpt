// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "dome/paint.hpp"
#include "dome/source-maps.hpp"
#include "paint-composite-kernel.hpp"
#include "paint-source-coordinate-kernel.hpp"
#include "source-uv-sampler.hpp"

namespace dome::detail {
static_assert(sizeof(paint_compute::Quantization) == SourceUvSampler::table_bytes);
struct MappedSourceImage {
  const uint8_t *rgba;
  uint32_t width, height;
  int wrap_s, wrap_t;
  bool nearest, srgb;
  SourceUvSampler::Output format;
  uint32_t affine[6]{};
  bool apply_affine=false;
};

inline MappedSourceImage mapped_source_image(const PaintSourceTexture &source,const uint8_t *device,
    bool srgb,SourceUvSampler::Output format,SourceUvSampler::Transform mode) {
  MappedSourceImage result{device,source.image->width,source.image->height,source.wrap_s,source.wrap_t,
      source.mag_filter==9728,srgb,format};
  result.apply_affine=mode==SourceUvSampler::Transform::SourceAffine&&
      source.uv_transform!=std::array<float,6>{1,0,0,1,0,0};
  for(size_t k=0;k<6;++k)result.affine[k]=std::bit_cast<uint32_t>(source.uv_transform[k]);
  return result;
}

#if defined(__CUDACC__) || defined(__HIPCC__)
__host__ __device__
#elif defined(__SYCL_DEVICE_ONLY__)
[[clang::noinline]]
#endif
inline uint64_t source_affine_axis(uint32_t c0,uint32_t c1,uint32_t offset,uint64_t u,uint64_t v) {
  using namespace paint_grid;
  return add(add(mul(widen_float_bits(c0),u),mul(widen_float_bits(c1),v)),
             widen_float_bits(offset));
}

#if defined(__CUDACC__) || defined(__HIPCC__)
__host__ __device__
#endif
inline void sample_projection_channels(MappedSourceImage image, SourceUvSampler::Coordinate uv,
                                       const paint_compute::Quantization &table, float (&result)[4]) {
  using namespace paint_compute;
  // Projection historically rounds the pixel coordinate in binary32 before
  // subtracting the half-texel. Its associated filter also weights RGB before
  // multiplying by alpha. Preserve both orders across the device backends.
  const float x = sub(mul(uv.u, float(image.width)), .5f), y = sub(mul(uv.v, float(image.height)), .5f);
  const int left = x < 0 ? -1 : int(x), top = y < 0 ? -1 : int(y);
  const float fx = sub(x, float(left)), fy = sub(y, float(top));
  const auto clamp_pixel = [](int at, uint32_t size) {
    return at < 0 ? 0u : uint32_t(at) < size ? uint32_t(at) : size - 1;
  };
  const bool associated = image.format == SourceUvSampler::Output::ProjectionAssociatedRgba;
  for (auto &channel : result) channel = 0;
  for (unsigned tap = 0; tap < 4; ++tap) {
    const bool right = tap & 1, bottom = tap & 2;
    const auto px = clamp_pixel(left + int(right), image.width);
    const auto py = clamp_pixel(top + int(bottom), image.height);
    const auto *rgba = image.rgba + (size_t(py) * image.width + px) * 4;
    const float weight = mul(right ? fx : sub(1, fx), bottom ? fy : sub(1, fy));
    const float alpha = table.unit[rgba[3]];
    for (unsigned c = 0; c < 3; ++c) {
      const float color = image.srgb ? table.srgb[rgba[c]] : table.unit[rgba[c]];
      result[c] = add(result[c], mul(mul(color, weight), associated ? alpha : 1));
    }
    result[3] = add(result[3], mul(alpha, weight));
  }
}

#if defined(__CUDACC__) || defined(__HIPCC__)
__host__ __device__
#endif
inline void sample_mapped_source_channels(MappedSourceImage image,
    SourceUvSampler::Coordinate coordinate,const paint_compute::Quantization &table,float (&color)[4]) {
  using namespace paint_compute;
  using Output = SourceUvSampler::Output;
  if (image.format == Output::ProjectionRgba || image.format == Output::ProjectionAssociatedRgba) {
    sample_projection_channels(image, coordinate, table, color);
    return;
  }
  auto u = paint_grid::widen_float_bits(bits(coordinate.u));
  auto v = paint_grid::widen_float_bits(bits(coordinate.v));
  if(image.apply_affine){
    // Each product has two binary32 operands and fits exactly in binary64.
    // Add in the same order as the reference sampler without FMA or FLOAT narrowing.
    const auto x=u,y=v;
    u=source_affine_axis(image.affine[0],image.affine[1],image.affine[4],x,y);
    v=source_affine_axis(image.affine[2],image.affine[3],image.affine[5],x,y);
  }
  const SourcePixelTaps taps{
    coordinates::axis(u, image.width, image.wrap_s, image.nearest),
    coordinates::axis(v, image.height, image.wrap_t, image.nearest)
  };
  sample_source_taps(image.rgba,image.width,image.nearest,taps,image.srgb,table,color,
                    image.format==SourceUvSampler::Output::LinearAssociatedRgba);
}

#if defined(__CUDACC__) || defined(__HIPCC__)
__host__ __device__
#endif
inline void sample_mapped_source(MappedSourceImage image,
    SourceUvSampler::Coordinate coordinate, const paint_compute::Quantization &table,
    uint32_t *output, size_t at) {
  using namespace paint_compute;
  float color[4];
  sample_mapped_source_channels(image,coordinate,table,color);
  using Output = SourceUvSampler::Output;
  if (image.format == Output::EncodedRgba) {
    uint32_t rgba = 0;
    for (unsigned c = 0; c < 4; ++c) {
      const uint32_t byte = image.srgb && c < 3 ? srgb_byte(color[c], table) : linear_byte(color[c]);
      rgba |= byte << (8 * c);
    }
    output[at] = rgba;
  } else if (image.format == Output::LinearRgba || image.format == Output::LinearAssociatedRgba ||
             image.format == Output::ProjectionRgba || image.format == Output::ProjectionAssociatedRgba) {
    for (unsigned c = 0; c < 4; ++c) output[4 * at + c] = bits(color[c]);
  } else {
    output[at] = bits(color[unsigned(image.format)]);
  }
}

#if defined(__CUDACC__) || defined(__HIPCC__)
__host__ __device__
#endif
inline uint32_t rewrite_source_texel(const uint8_t *rgba,bool srgb,SourceUvSampler::TexelAffine affine,
    const paint_compute::Quantization &table) {
  using namespace paint_compute;
  uint32_t packed=0;
  for(unsigned c=0;c<4;++c){
    auto value=rgba[c];
    if(affine.channels&(1u<<c)){
      const bool nonlinear=srgb&&c<3;
      const float source=nonlinear?table.srgb[value]:table.unit[value];
      const float mapped=add(mul(source,affine.scale[c]),affine.offset[c]);
      value=nonlinear?srgb_byte(mapped,table):linear_byte(mapped);
    }
    packed|=uint32_t(value)<<(8*c);
  }
  return packed;
}
}
