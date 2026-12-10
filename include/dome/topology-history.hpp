// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <cstddef>
#include <string_view>
#include <vector>

namespace dome {
struct TopologyHistory {
  std::vector<std::string_view> states;
  std::size_t current = 0;
};
}
