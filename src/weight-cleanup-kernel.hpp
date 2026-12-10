// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "weight-cleanup-device.hpp"
#include <bit>

#if defined(__CUDACC__) || defined(__HIPCC__)
#define DOME_CLEANUP_INLINE __host__ __device__ inline
#else
#define DOME_CLEANUP_INLINE inline
#endif

namespace dome::detail::weight_cleanup {
inline constexpr auto excess_mass = std::bit_cast<uint64_t>(1.000001);
inline constexpr auto negligible_mass = std::bit_cast<uint64_t>(1e-6);

template<class Precision>
DOME_CLEANUP_INLINE void clean_weights(Influence *packed, Row &row, const uint8_t *locks, WeightLimits limits) {
  using Scalar = typename Precision::Scalar;
  auto *weights = packed + row.offset;
  uint32_t unlocked[max_influences];
  uint32_t unlocked_count = 0, locked_count = 0;
  Scalar locked_mass(0.f);
  uint32_t locked_mask = 0;
  for (uint32_t i = 0; i < row.count; ++i) {
    const auto weight = weights[i];
    if (locks[weight.joint]) {
      ++locked_count;
      locked_mass = locked_mass + Scalar(weight.weight);
      locked_mask |= uint32_t(1) << i;
    } else if (weight.weight > limits.prune) {
      // Stronger influences win. Joint identity breaks ties independently of source order.
      uint32_t slot = unlocked_count++;
      while (slot) {
        const auto other = weights[unlocked[slot - 1]];
        if (other.weight > weight.weight || (other.weight == weight.weight && other.joint < weight.joint)) break;
        unlocked[slot] = unlocked[slot - 1];
        --slot;
      }
      unlocked[slot] = i;
    }
  }
  if (locked_count > limits.max_influences ||
      Precision::from_bits(excess_mass) < locked_mass) {
    row.failure = Failure::LockedCap;
    return;
  }
  const Scalar remainder = Scalar(1.f) - locked_mass;
  uint32_t free_mask = 0;
  Scalar total(0.f);
  if (Precision::from_bits(negligible_mass) < remainder) {
    const auto capacity = limits.max_influences - locked_count;
    const auto count = unlocked_count < capacity ? unlocked_count : capacity;
    if (count == 0) {
      row.failure = Failure::NoRemainder;
      return;
    }
    for (uint32_t i = 0; i < count; ++i) {
      free_mask |= uint32_t(1) << unlocked[i];
      total = total + Scalar(weights[unlocked[i]].weight);
    }
  }
  uint32_t kept = 0;
  for (uint32_t i = 0; i < row.count; ++i) {
    const auto bit = uint32_t(1) << i;
    if (locked_mask & bit) weights[kept++] = weights[i];
    else if (free_mask & bit) {
      Influence influence = weights[i];
      influence.weight = Precision::narrow(Scalar(influence.weight) / total * remainder);
      if (influence.weight > 0) weights[kept++] = influence;
    }
  }
  row.count = kept;
}
}
#undef DOME_CLEANUP_INLINE
