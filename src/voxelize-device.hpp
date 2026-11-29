// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "weight-transfer-device.hpp"
#include <functional>

namespace dome::detail::voxelize {
inline constexpr size_t batch_capacity=8192;

struct Grid {
  Int3 low;
  uint32_t width,height;
  float spacing;
  Vec3 directions[3],inverse_directions[3];
  uint64_t margin_squared,surface_epsilon;
};

class Query {
public:
  virtual ~Query()=default;
  // Return the squared distance with the IEEE sign bit marking the interior.
  virtual void evaluate(uint32_t first,std::span<uint64_t>,
                        const std::function<bool()> &cancelled)=0;
};

std::unique_ptr<Query> upload(const weight_transfer::Surface &,std::span<const uint64_t> ray_inverses,
                              Grid);
}
