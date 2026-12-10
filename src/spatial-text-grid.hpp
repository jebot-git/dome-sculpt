// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <optional>

namespace dome::detail {
inline constexpr int spatial_text_columns = 10, spatial_text_rows = 5;
inline constexpr int spatial_text_key_count = spatial_text_columns * spatial_text_rows;
inline constexpr int spatial_text_use_key = spatial_text_key_count - 1;
inline constexpr float spatial_text_left = .022f, spatial_text_top = .205f;
inline constexpr float spatial_text_cell_w = .096f, spatial_text_cell_h = .151f, spatial_text_gap = .006f;

inline std::optional<int> spatial_text_hit(float u, float v) {
  const auto x = (u - spatial_text_left) / spatial_text_cell_w;
  const auto y = (v - spatial_text_top) / spatial_text_cell_h;
  if (!(x >= 0 && x < spatial_text_columns && y >= 0 && y < spatial_text_rows)) return {};
  const int column = int(x), row = int(y);
  if ((x - column) * spatial_text_cell_w >= spatial_text_cell_w - spatial_text_gap ||
      (y - row) * spatial_text_cell_h >= spatial_text_cell_h - spatial_text_gap) return {};
  return row * spatial_text_columns + column;
}
}
