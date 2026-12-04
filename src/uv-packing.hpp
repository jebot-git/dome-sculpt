// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <span>
#include <vector>

namespace dome::detail {
// A chart with any pinned coordinate reserves its original rectangle. Each
// movable chart receives one uniform transform. The caller owns continuity,
// winding and overlap validation for its particular surface.
std::vector<std::array<float, 2>> pack_uv_rectangles(
    std::span<const std::array<float, 2>> uv,
    std::span<const std::vector<uint32_t>> charts, std::span<const uint8_t> pins,
    float padding, bool allow_rotation, size_t maximum_rectangles,
    const std::function<void()> &step);
}
