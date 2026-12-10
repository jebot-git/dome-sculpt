// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "dome/rig.hpp"
#include <memory>

namespace dome::detail::weight_cleanup {
inline constexpr size_t batch_rows = 2048;
inline constexpr uint32_t max_influences = 32;

enum class Failure : uint32_t { None, LockedCap, NoRemainder };
struct Row {
  uint32_t offset, count;
  Failure failure = Failure::None;
};

class Query {
public:
  virtual ~Query() = default;
  virtual void clean(std::span<Influence> influences, std::span<Row> rows, WeightLimits limits) = 0;
};
std::unique_ptr<Query> upload(std::span<const uint8_t> locks);
}
