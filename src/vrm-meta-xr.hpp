// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "dome/input.hpp"
#include "vrm-meta-fields.hpp"
#include <filesystem>
#include <memory>
#include <nlohmann/json_fwd.hpp>

namespace dome {
struct ImportedAsset;
struct ImportedImage;
namespace detail {
struct VrmMetaView {
  uint64_t generation, revision, object, edit_authority;
  uint32_t owner;
  std::shared_ptr<const ImportedAsset> asset;
  std::shared_ptr<const nlohmann::json> initial, draft, defaults;
  std::shared_ptr<const ImportedImage> initial_thumbnail, thumbnail, default_thumbnail;
  bool creator_vrm1 = false, has_publication = false, resetting = false;
  std::filesystem::path thumbnail_file;
  size_t field = 0;
  int page = vrm_meta_page;
  bool entering_path = false, entering_scalar = false;
  int keyboard_layout = 0;
  size_t cursor = 0;
  std::string buffer, scalar, error;

  bool legacy() const;
  const VrmMetaField &selected_field() const;
  bool modified() const;
  bool inherits() const;
  bool enabled(SpatialCommand) const;
  void act(SpatialCommand);
  std::string value_label() const;
  std::string keyboard_label(int key) const;
  std::string keyboard_text() const;

private:
  void keyboard(int key);
  void set_value(nlohmann::json);
};
}
}
