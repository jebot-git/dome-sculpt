// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <cstddef>
#include <string>

namespace dome::detail {
enum class TextAction { Edit, Back, Use };

struct SpatialText {
  bool entering_scalar = false;
  int keyboard_layout = 0;
  size_t cursor = 0;
  std::string buffer, scalar;

  void open(std::string value);
  std::string label(int key) const;
  std::string display() const;
  bool enabled(int key, bool multiline) const;
  TextAction press(int key, bool multiline, size_t limit, std::string &error);
};
}
