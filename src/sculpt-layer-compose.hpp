// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "paint-grid-filter-kernel.hpp"
#include <memory>
#include <span>

namespace dome::sculpt_layers {
struct Contribution {
  uint64_t displacement, opacity;
};
inline constexpr size_t batch_points = 16384;

#if defined(__CUDACC__) || defined(__HIPCC__)
__host__ __device__
#endif
inline uint32_t compose(const Contribution *terms, uint32_t first, uint32_t end, uint32_t band) {
  using namespace softfloat64;
  float64_t value{paint_grid::widen_float_bits(band)};
  for (auto i = first; i < end; ++i) {
    const auto &term = terms[i];
    value = f64_add(value, f64_mul({term.displacement}, {term.opacity}));
  }
  // Match the native field's conversion to float followed by symmetric clamping.
  const auto rounded = paint_grid::narrow_float_bits(value.v);
  return (rounded & 0x7fffffffU) > band ? (rounded & 0x80000000U) | band : rounded;
}

// Each batch uses monotonic row offsets into the compact, layer-ordered terms.
// Only the rebuilt field scalars are copied back. Coordinates stay on the host.
class Composer {
  struct Impl;
  std::unique_ptr<Impl> impl_;
public:
  Composer(size_t point_capacity, size_t term_capacity);
  ~Composer();
  void evaluate(std::span<const uint32_t> rows, std::span<const Contribution> terms,
                uint32_t band, std::span<uint32_t> values);
};
} // namespace dome::sculpt_layers
