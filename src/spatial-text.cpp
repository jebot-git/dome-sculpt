// SPDX-License-Identifier: GPL-3.0-or-later
#include "dome/spatial-text.hpp"
#include "spatial-text-grid.hpp"
#include "text-utf8.hpp"
#include <array>
#include <charconv>
#include <cstdint>
#include <string_view>
#include <utility>

namespace dome::detail {
namespace {
enum Key { Layout = 40, Space, Erase, Newline, Left, Right, Clear, Unicode, Back, Use = spatial_text_use_key };
constexpr std::array<std::string_view, 3> layouts{
    "1234567890qwertyuiopasdfghjkl.zxcvbnm/-_",
    "!@#$%^&*()QWERTYUIOPASDFGHJKL:ZXCVBNM?+=",
    "`~[]{}<>\\|,;\"'!?+=:@#$%&()*-_/.,;~^<>[]}"};
constexpr std::string_view hex_keys = "1234567890abcdef";
static_assert(layouts[0].size() == Layout && layouts[1].size() == Layout && layouts[2].size() == Layout);

size_t previous_character(std::string_view value, size_t cursor) {
  if (cursor) do { --cursor; } while (cursor && (uint8_t(value[cursor]) & 0xc0) == 0x80);
  return cursor;
}

size_t next_character(std::string_view value, size_t cursor) {
  if (cursor < value.size()) do { ++cursor; } while (cursor < value.size() && (uint8_t(value[cursor]) & 0xc0) == 0x80);
  return cursor;
}

std::string codepoint(std::string_view text) {
  uint32_t value = 0;
  const auto result = std::from_chars(text.data(), text.data() + text.size(), value, 16);
  if (result.ec != std::errc{} || result.ptr != text.data() + text.size() ||
      value < 32 || value == 127 || value > 0x10ffff || (value >= 0xd800 && value <= 0xdfff)) return {};
  std::string encoded;
  if (value <= 0x7f) encoded += char(value);
  else {
    const int continuation = value <= 0x7ff ? 1 : value <= 0xffff ? 2 : 3;
    constexpr uint8_t prefix[]{0, 0xc0, 0xe0, 0xf0};
    encoded += char(prefix[continuation] | (value >> (6 * continuation)));
    for (int i = continuation - 1; i >= 0; --i) encoded += char(0x80 | ((value >> (6 * i)) & 0x3f));
  }
  return encoded;
}

}
void SpatialText::open(std::string value) {
  *this = {};
  buffer = std::move(value);
  cursor = buffer.size();
}

std::string SpatialText::label(int key) const {
  if (key < 0 || key >= spatial_text_key_count) return {};
  if (key < Layout) {
    const auto chars = entering_scalar ? hex_keys : layouts[keyboard_layout];
    return size_t(key) < chars.size() ? std::string(1, chars[size_t(key)]) : "";
  }
  static constexpr std::array controls{"Shift", "Space", "Erase", "Enter", "Left", "Right", "Clear", "U+", "Back", "Use"};
  if (key == Use && entering_scalar) return "Insert";
  return controls[size_t(key - Layout)];
}

std::string SpatialText::display() const {
  if (entering_scalar) return "U+" + scalar + "|";
  const auto first_break = cursor ? buffer.rfind('\n', cursor - 1) : std::string::npos;
  const auto last_break = buffer.find('\n', cursor);
  size_t first = first_break == std::string::npos ? 0 : first_break + 1;
  const size_t last = last_break == std::string::npos ? buffer.size() : last_break;
  if (cursor - first > 54) {
    first = cursor - 54;
    while ((uint8_t(buffer[first]) & 0xc0) == 0x80) ++first;
  }
  return buffer.substr(first, cursor - first) + "|" + text::utf8_prefix(std::string_view(buffer).substr(cursor, last - cursor), 54);
}

bool SpatialText::enabled(int key, bool multiline) const {
  if (key < 0 || key >= spatial_text_key_count) return false;
  if (entering_scalar)
    return key < int(hex_keys.size()) ? scalar.size() < 6 :
        key == Back || key == Unicode || key == Erase || key == Clear || key == Use;
  if (key == Newline) return multiline;
  if (key == Left || key == Erase) return cursor != 0;
  if (key == Right) return cursor != buffer.size();
  if (key == Clear) return !buffer.empty();
  return true;
}

TextAction SpatialText::press(int key, bool multiline, size_t limit, std::string &error) {
  if (!enabled(key, multiline)) return TextAction::Edit;
  error.clear();
  const auto insert = [&](std::string_view text) {
    if (text.size() > limit || buffer.size() > limit - text.size()) {
      error = "Text exceeds the size limit";
      return;
    }
    buffer.insert(cursor, text);
    cursor += text.size();
  };
  if (entering_scalar) {
    if (key < int(hex_keys.size())) scalar += hex_keys[size_t(key)];
    else if (key == Erase && !scalar.empty()) scalar.pop_back();
    else if (key == Clear) scalar.clear();
    else if (key == Back || key == Unicode) entering_scalar = false;
    else if (key == Use) {
      const auto encoded = codepoint(scalar);
      if (encoded.empty()) error = "Enter a valid Unicode code point";
      else { insert(encoded); entering_scalar = false; }
    }
    return TextAction::Edit;
  }
  if (key < Layout) insert(layouts[keyboard_layout].substr(size_t(key), 1));
  else if (key == Layout) keyboard_layout = (keyboard_layout + 1) % int(layouts.size());
  else if (key == Space) insert(" ");
  else if (key == Newline) insert("\n");
  else if (key == Left) cursor = previous_character(buffer, cursor);
  else if (key == Right) cursor = next_character(buffer, cursor);
  else if (key == Erase) {
    const auto previous = previous_character(buffer, cursor);
    buffer.erase(previous, cursor - previous);
    cursor = previous;
  } else if (key == Clear) {
    buffer.clear();
    cursor = 0;
  } else if (key == Unicode) {
    scalar.clear();
    entering_scalar = true;
  } else if (key == Back) return TextAction::Back;
  else if (key == Use) return TextAction::Use;
  return TextAction::Edit;
}
}
