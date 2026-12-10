// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "compute-device-buffer.hpp"
#include "weight-cleanup-kernel.hpp"

namespace dome::detail::weight_cleanup {
template<class Api>
class DeviceQuery final : public Query {
  Api api_;
  DeviceBuffer<Api, Influence> influences_{api_, batch_rows * max_influences};
  DeviceBuffer<Api, Row> rows_{api_, batch_rows};
  DeviceBuffer<Api, uint8_t> locks_;

public:
  explicit DeviceQuery(std::span<const uint8_t> locks) : locks_(api_, locks.size()) {
    try {
      api_.upload(locks_.data, locks.data(), locks.size_bytes());
      api_.wait();
    } catch (...) {
      api_.drain();
      throw;
    }
  }

  void clean(std::span<Influence> influences, std::span<Row> rows, WeightLimits limits) override {
    try {
      api_.upload(influences_.data, influences.data(), influences.size_bytes());
      api_.upload(rows_.data, rows.data(), rows.size_bytes());
      api_.clean_weights(influences_.data, rows_.data, locks_.data, rows.size(), limits);
      api_.read(rows.data(), rows_.data, rows.size_bytes());
      api_.read(influences.data(), influences_.data, influences.size_bytes());
    } catch (...) {
      api_.drain();
      throw;
    }
  }
};
}
