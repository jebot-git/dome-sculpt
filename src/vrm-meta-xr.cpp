// SPDX-License-Identifier: GPL-3.0-or-later
#include "vrm-meta-xr.hpp"
#include "dome/import.hpp"
#include "spatial-text-grid.hpp"
#include "text-utf8.hpp"
#include "vrm-meta-edit.hpp"
#include <algorithm>
#include <charconv>
#include <sstream>

namespace dome::detail {
namespace {
using J = nlohmann::json;
using C = SpatialCommand;
using K = VrmMetaKind;
enum Key { Layout = 40, Space, Erase, Newline, Left, Right, Clear, Unicode, Back, Use };
constexpr std::array<std::string_view, 3> layouts{
    "1234567890qwertyuiopasdfghjkl.zxcvbnm/-_",
    "!@#$%^&*()QWERTYUIOPASDFGHJKL:ZXCVBNM?+=",
    "`~[]{}<>\\|,;\"'!?+=:@#$%&()*-_/.,;~^<>[]}"};
constexpr std::string_view hex_keys = "1234567890abcdef";
constexpr auto text_limit = 1024 * 1024;
static_assert(layouts[0].size() == Layout && layouts[1].size() == Layout && layouts[2].size() == Layout);

size_t step(size_t count, size_t index, bool forward) {
  return (index + (forward ? 1 : count - 1)) % count;
}

bool text_field(K kind) { return kind == K::Text || kind == K::Lines; }

const J &get_value(const VrmMetaView &view) {
  static const J empty;
  const auto found = view.draft->find(view.selected_field().key);
  return found == view.draft->end() ? empty : *found;
}

std::string value_text(const J &value) {
  if (value.is_string()) return value.get<std::string>();
  std::string result;
  if (value.is_array()) for (const auto &line : value) {
    if (!result.empty()) result += '\n';
    result += line.get_ref<const std::string &>();
  }
  return result;
}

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

size_t choice_index(const VrmMetaField &field, const J &value) {
  if (value.is_null()) return 0;
  if (field.kind == K::Flag) return value == true ? 2 : 1;
  for (size_t i = 0; i < field.options.size(); ++i)
    if (value == field.options[i].value) return i + !field.required;
  return 0;
}

const ImportedImage *embedded(const ImportedAsset &asset, bool legacy, size_t index) {
  const auto id = legacy ? asset.textures.at(index).image : int(index);
  if (id < 0 || size_t(id) >= asset.images.size()) return nullptr;
  const auto &image = asset.images[size_t(id)];
  return image.mime_type == "image/png" || image.mime_type == "image/jpeg" ? &image : nullptr;
}
}

bool VrmMetaView::legacy() const { return !creator_vrm1 && asset->avatar_version == ImportedAvatarVersion::Vrm0; }
const VrmMetaField &VrmMetaView::selected_field() const { return vrm_meta_fields(legacy())[field]; }
bool VrmMetaView::modified() const {
  return (has_publication && resetting) || !thumbnail_file.empty() || thumbnail != initial_thumbnail ||
      (draft != initial && *draft != *initial);
}
bool VrmMetaView::inherits() const {
  return creator_vrm1 && resetting && thumbnail_file.empty() && thumbnail == default_thumbnail && *draft == *defaults;
}

std::string VrmMetaView::value_label() const {
  const auto &field = selected_field();
  const auto &value = get_value(*this);
  if (field.kind == K::Thumbnail) {
    if (!thumbnail_file.empty()) return thumbnail_file.filename().string();
    if (thumbnail) return "Imported thumbnail";
    if (value.is_null() || value == -1) return "None";
    const auto index = value.get<size_t>();
    auto label = std::string(legacy() ? "Texture " : "Image ") + std::to_string(index + 1);
    if (const auto *image = embedded(*asset, legacy(), index); image && !image->name.empty()) label += " / " + image->name;
    return label;
  }
  if (field.kind == K::Choice) return value.is_null() ? "Default" : field.options[choice_index(field, value) - !field.required].label;
  if (field.kind == K::Flag) return value.is_null() ? "Default" : value == true ? "Yes" : "No";
  const J &first = value.is_array() && !value.empty() ? value.front() : value;
  auto result = first.is_string() ? text::utf8_prefix(first.get_ref<const std::string &>(), 200) : std::string{};
  std::ranges::replace(result, '\n', ' ');
  return result.empty() ? "Empty" : result;
}

std::string VrmMetaView::keyboard_label(int key) const {
  if (key < Layout) {
    const auto chars = entering_scalar ? hex_keys : layouts[keyboard_layout];
    return size_t(key) < chars.size() ? std::string(1, chars[size_t(key)]) : "";
  }
  static constexpr std::array controls{"Shift", "Space", "Erase", "Enter", "Left", "Right", "Clear", "U+", "Back", "Use"};
  if (key == Use && entering_scalar) return "Insert";
  return controls[size_t(key - Layout)];
}

std::string VrmMetaView::keyboard_text() const {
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

bool VrmMetaView::enabled(C command) const {
  if (command == C::VrmMetaCancel) return true;
  if (page == vrm_meta_keyboard_page) {
    if (command < C::VrmMetaKeyFirst || command > C::VrmMetaKeyLast) return false;
    const int key = int(command) - int(C::VrmMetaKeyFirst);
    if (entering_scalar)
      return key < int(hex_keys.size()) ? scalar.size() < 6 :
          key == Back || key == Unicode || key == Erase || key == Clear || key == Use;
    if (key == Newline) return !entering_path && selected_field().rows > 1;
    if (key == Left || key == Erase) return cursor != 0;
    if (key == Right) return cursor != buffer.size();
    if (key == Clear) return !buffer.empty();
    return true;
  }
  const auto &field = selected_field();
  if (command == C::VrmMetaPrevious || command == C::VrmMetaNext || command == C::VrmMetaSave) return true;
  if (command == C::VrmMetaEdit) return text_field(field.kind);
  if (command == C::VrmMetaBrowse) return field.kind == K::Thumbnail;
  if (command == C::VrmMetaClear)
    return !field.required && (draft->contains(field.key) ||
        (field.kind == K::Thumbnail && (thumbnail || !thumbnail_file.empty())));
  if (command == C::VrmMetaPreviousValue || command == C::VrmMetaNextValue)
    return !text_field(field.kind);
  if (command == C::VrmMetaRestore)
    return (has_publication && !resetting) || thumbnail != default_thumbnail ||
        !thumbnail_file.empty() || (draft != defaults && *draft != *defaults);
  return command == C::VrmMetaApply && modified();
}

void VrmMetaView::set_value(J value) {
  auto next = std::make_shared<J>(*draft);
  if (value.is_null()) next->erase(selected_field().key);
  else (*next)[selected_field().key] = std::move(value);
  draft = std::move(next);
}

void VrmMetaView::keyboard(int key) {
  error.clear();
  const auto insert = [&](std::string_view text) {
    if (buffer.size() > text_limit - text.size()) {
      error = "Text exceeds the metadata size limit";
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
    return;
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
  } else {
    if (key == Use && (entering_path || buffer != value_text(get_value(*this)))) {
      const auto &field = selected_field();
      if ((entering_path || field.required) && buffer.empty()) {
        error = entering_path ? "Enter the PNG or JPEG file path" : "This field is required";
        return;
      }
      if (entering_path) {
        thumbnail_file = buffer;
        thumbnail.reset();
        set_value(nullptr);
      } else if (field.kind == K::Lines) {
        auto values = J::array();
        std::istringstream input(buffer);
        for (std::string line; std::getline(input, line);)
          if (!line.empty()) values.push_back(line);
        if (field.required && values.empty()) {
          error = "Enter at least one author";
          return;
        }
        set_value(values.empty() ? J() : std::move(values));
      } else {
        if (std::string_view(field.key) == "licenseUrl" &&
            buffer != defaults->at(field.key).get_ref<const std::string &>() && buffer != vrm1_public_license_url) {
          error = "Use https://vrm.dev/licenses/1.0/";
          return;
        }
        set_value(buffer.empty() ? J() : J(buffer));
      }
    }
    buffer.clear();
    page = vrm_meta_page;
  }
}

void VrmMetaView::act(C command) {
  if (command >= C::VrmMetaKeyFirst && command <= C::VrmMetaKeyLast) {
    keyboard(int(command) - int(C::VrmMetaKeyFirst));
    return;
  }
  error.clear();
  const auto &field_info = selected_field();
  if (command == C::VrmMetaPrevious || command == C::VrmMetaNext) {
    field = step(vrm_meta_fields(legacy()).size(), field, command == C::VrmMetaNext);
  } else if (command == C::VrmMetaEdit || command == C::VrmMetaBrowse) {
    entering_path = command == C::VrmMetaBrowse;
    buffer = entering_path ? thumbnail_file.string() : value_text(get_value(*this));
    cursor = buffer.size();
    keyboard_layout = 0;
    entering_scalar = false;
    page = vrm_meta_keyboard_page;
  } else if (command == C::VrmMetaRestore) {
    draft = defaults;
    thumbnail = default_thumbnail;
    thumbnail_file.clear();
    resetting = creator_vrm1;
  } else if (command == C::VrmMetaClear) {
    set_value(nullptr);
    if (field_info.kind == K::Thumbnail) { thumbnail.reset(); thumbnail_file.clear(); }
  } else if (command == C::VrmMetaPreviousValue || command == C::VrmMetaNextValue) {
    const bool forward = command == C::VrmMetaNextValue;
    if (field_info.kind == K::Thumbnail) {
      const bool old = legacy();
      const size_t count = (old ? asset->textures.size() : asset->images.size()) + 1;
      const auto &value = get_value(*this);
      auto index = value.is_null() || value == -1 ? 0 : value.get<size_t>() + 1;
      do { index = step(count, index, forward); } while (index && !embedded(*asset, old, index - 1));
      thumbnail.reset();
      thumbnail_file.clear();
      set_value(index ? J(index - 1) : J());
    } else {
      const bool flag = field_info.kind == K::Flag;
      const auto count = flag ? 3 : field_info.options.size() + !field_info.required;
      const auto index = step(count, choice_index(field_info, get_value(*this)), forward);
      if (!field_info.required && !index) set_value(nullptr);
      else if (flag) set_value(index == 2);
      else set_value(field_info.options[index - !field_info.required].value);
    }
  }
}
}
