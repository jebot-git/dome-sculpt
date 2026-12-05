// SPDX-License-Identifier: GPL-3.0-or-later
#include "vrm-meta-editor.hpp"
#include "appearance.h"
#include "dome/document.hpp"
#include "ui-conventions.hpp"
#include "vrm-meta-edit.hpp"
#include <FL/Fl_Box.H>
#include <FL/Fl_Choice.H>
#include <FL/Fl_Input.H>
#include <FL/Fl_Multiline_Input.H>
#include <FL/Fl_Scroll.H>
#include <algorithm>
#include <sstream>

namespace dome {
namespace {
using J = nlohmann::json;

std::string lines(const J &value) {
  if (value.is_string()) return value.get<std::string>();
  std::string result;
  for (size_t i = 0; i < value.size(); ++i) {
    if (i) result += '\n';
    result += value.at(i).get_ref<const std::string &>();
  }
  return result;
}

J split_lines(const std::string &text) {
  J result = J::array();
  std::istringstream input(text);
  std::string line;
  while (std::getline(input, line)) {
    if (!line.empty() && line.back() == '\r') line.pop_back();
    if (!line.empty()) result.push_back(line);
  }
  return result;
}

class MetadataDialog : public DomeDialog {
public:
  MetadataDialog(int width, int height, int row, const ImportedAsset &asset, const J &initial)
      : DomeDialog(width, height, "VRM metadata"), asset_(asset), legacy_(asset.avatar_version == ImportedAvatarVersion::Vrm0), row_(row),
        left_(std::min(width / 2, std::max(155, dx::size * 13))), wide_(width - left_ - 42),
        draft_(initial),
        status_(14, height - 2 * row, width - 28, row),
        restore_(14, height - row, width / 3 - 10, row - 7, "&Restore source"),
        cancel_(width - 210, height - row, 94, row - 7, "&Cancel"),
        apply_(width - 104, height - row, 90, row - 7, "&Apply") {
    auto *scroll = new Fl_Scroll(12, 12, width - 24, height - 2 * row - 12);
    scroll->type(Fl_Scroll::VERTICAL_ALWAYS);
    scroll->begin();
    text(legacy_ ? "title" : "name", legacy_ ? "Title" : "Name", true);
    text("version", "Version");
    if (legacy_) {
      text("author", "Author", true);
      text("contactInformation", "Contact");
      text("reference", "Reference", false, 3);
      text("otherPermissionUrl", "Other permissions URL");
    } else {
      text("authors", "Authors", true, 3, true);
      text("copyrightInformation", "Copyright");
      text("contactInformation", "Contact");
      text("references", "References", false, 3, true);
      text("thirdPartyLicenses", "Third-party licenses", false, 3);
      text("licenseUrl", "VRM license URL", true);
    }
    text("otherLicenseUrl", "Other license URL");
    add_thumbnail();
    if (legacy_) add_legacy_usage();
    else add_modern_usage();
    scroll->end();
    end();
    status_.align(FL_ALIGN_LEFT | FL_ALIGN_INSIDE | FL_ALIGN_CLIP);
    restore_.callback([](Fl_Widget *, void *data) {
      auto &self = *static_cast<MetadataDialog *>(data);
      self.draft_ = *self.asset_.vrm_meta;
      self.refresh();
    }, this);
    cancel_.callback([](Fl_Widget *, void *data) { static_cast<MetadataDialog *>(data)->hide(); }, this);
    apply_.callback([](Fl_Widget *, void *data) { static_cast<MetadataDialog *>(data)->accept(); }, this);
    set_modal();
    refresh();
  }

  std::optional<J> run() {
    dx::style(this);
    show();
    cancel_.take_focus();
    while (shown()) Fl::wait();
    return std::move(result_);
  }

private:
  struct Text { const char *key; Fl_Input_ *widget; bool required, list; };
  struct Choice { const char *key; Fl_Choice *widget; std::vector<J> values; bool optional; };

  const char *thumbnail_key() const { return legacy_ ? "texture" : "thumbnailImage"; }

  void add_thumbnail() {
    thumbnail_ = new Fl_Choice(left_, y_, wide_, row_ - 8, "Thumbnail image");
    thumbnail_->add("None");
    const auto count = legacy_ ? asset_.textures.size() : asset_.images.size();
    for (size_t i = 0; i < count; ++i) {
      const auto image_id = legacy_ ? asset_.textures[i].image : int(i);
      const auto *image = image_id >= 0 && size_t(image_id) < asset_.images.size() ? &asset_.images[size_t(image_id)] : nullptr;
      const bool embedded = image && (image->mime_type == "image/png" || image->mime_type == "image/jpeg");
      if (!embedded && draft_.value(thumbnail_key(), int64_t(-1)) != int64_t(i) &&
          asset_.vrm_meta->value(thumbnail_key(), int64_t(-1)) != int64_t(i)) continue;
      auto label = (legacy_ ? "Texture " : "Image ") + std::to_string(i + 1);
      if (image && !image->name.empty()) {
        auto name = image->name;
        // FLTK treats menu delimiters as hierarchy and shortcut syntax.
        std::ranges::replace_if(name, [](unsigned char ch) {
          return ch < 32 || ch == '/' || ch == '\\' || ch == '|' || ch == '&';
        }, ' ');
        label += ": " + name;
      }
      thumbnail_->add(label.c_str());
      image_ids_.push_back(i);
    }
    y_ += row_;
  }

  void add_legacy_usage() {
    choice("allowedUserName", "Avatar use", {"OnlyAuthor", "ExplicitlyLicensedPerson", "Everyone"},
           {"Author only", "Separately licensed users", "Everyone"});
    choice("violentUssageName", "Violent content", {"Disallow", "Allow"}, {"Disallow", "Allow"});
    choice("sexualUssageName", "Sexual content", {"Disallow", "Allow"}, {"Disallow", "Allow"});
    choice("commercialUssageName", "Commercial use", {"Disallow", "Allow"}, {"Disallow", "Allow"});
    choice("licenseName", "License", {"Redistribution_Prohibited", "CC0", "CC_BY", "CC_BY_NC", "CC_BY_SA",
               "CC_BY_NC_SA", "CC_BY_ND", "CC_BY_NC_ND", "Other"},
           {"Redistribution prohibited", "CC0", "CC BY", "CC BY-NC", "CC BY-SA", "CC BY-NC-SA",
               "CC BY-ND", "CC BY-NC-ND", "Other"}, false);
  }

  void add_modern_usage() {
    choice("avatarPermission", "Avatar use", {"onlyAuthor", "onlySeparatelyLicensedPerson", "everyone"},
           {"Author only", "Separately licensed users", "Everyone"});
    choice("commercialUsage", "Commercial use", {"personalNonProfit", "personalProfit", "corporation"},
           {"Personal nonprofit", "Personal profit", "Corporations"});
    choice("creditNotation", "Credit", {"required", "unnecessary"}, {"Required", "Optional"});
    choice("modification", "Modification", {"prohibited", "allowModification", "allowModificationRedistribution"},
           {"Prohibited", "Allowed", "Allow redistribution of edits"});
    flag("allowRedistribution", "Redistribution");
    flag("allowExcessivelyViolentUsage", "Violent content");
    flag("allowExcessivelySexualUsage", "Sexual content");
    flag("allowPoliticalOrReligiousUsage", "Political or religious use");
    flag("allowAntisocialOrHateUsage", "Antisocial or hate content");
  }

  void text(const char *key, const char *label, bool required = false, int rows = 1, bool list = false) {
    Fl_Input_ *widget = rows == 1
        ? static_cast<Fl_Input_ *>(new Fl_Input(left_, y_, wide_, row_ - 8, label))
        : static_cast<Fl_Input_ *>(new Fl_Multiline_Input(left_, y_, wide_, row_ * rows - 8, label));
    if (list) widget->tooltip("One entry per line");
    texts_.push_back({key, widget, required, list});
    y_ += row_ * rows;
  }

  void choice(const char *key, const char *label, std::vector<J> values,
              std::initializer_list<const char *> options, bool optional = true) {
    auto *widget = new Fl_Choice(left_, y_, wide_, row_ - 8, label);
    if (optional) widget->add("Default");
    for (const auto *option : options) widget->add(option);
    choices_.push_back({key, widget, std::move(values), optional});
    y_ += row_;
  }

  void flag(const char *key, const char *label) { choice(key, label, {false, true}, {"No", "Yes"}); }

  void refresh() {
    for (const auto &[key, widget, required, list] : texts_) {
      const auto value = draft_.find(key);
      const auto text = value == draft_.end() ? std::string{} : lines(*value);
      widget->value(text.data(), int(text.size()));
    }
    for (const auto &[key, widget, values, optional] : choices_) {
      const auto found = std::ranges::find(values, draft_.value(key, J()));
      widget->value(found == values.end() ? 0 : int(optional) + int(found - values.begin()));
    }
    const auto found = std::ranges::find(image_ids_, draft_.value(thumbnail_key(), size_t(-1)));
    thumbnail_->value(found == image_ids_.end() ? 0 : 1 + int(found - image_ids_.begin()));
    status_.label("");
  }

  void accept() {
    auto candidate = draft_;
    for (const auto &[key, widget, required, list] : texts_) {
      const std::string text(widget->value(), size_t(widget->size()));
      if (draft_.contains(key) && text == lines(draft_.at(key))) continue;
      if (text.empty() && !required) candidate.erase(key);
      else candidate[key] = list ? split_lines(text) : J(text);
    }
    for (const auto &[key, widget, values, optional] : choices_) {
      if (optional && widget->value() == 0) candidate.erase(key);
      else candidate[key] = values.at(size_t(widget->value() - int(optional)));
    }
    if (thumbnail_->value() != 0) candidate[thumbnail_key()] = image_ids_.at(size_t(thumbnail_->value() - 1));
    else if (!legacy_ || draft_.value(thumbnail_key(), int64_t(-2)) != -1) candidate.erase(thumbnail_key());
    try { detail::validate_vrm_meta(candidate, asset_); }
    catch (const std::exception &error) {
      status_.copy_label(error.what());
      return;
    }
    result_ = std::move(candidate);
    hide();
  }

  const ImportedAsset &asset_;
  bool legacy_;
  int row_, left_, wide_, y_ = 15;
  J draft_;
  Fl_Box status_;
  Fl_Button restore_, cancel_, apply_;
  Fl_Choice *thumbnail_ = nullptr;
  std::vector<size_t> image_ids_;
  std::vector<Text> texts_;
  std::vector<Choice> choices_;
  std::optional<J> result_;
};
}

void edit_vrm_meta_dialog(Document &document) {
  if (!document.frame().state->can_edit_vrm_meta)
    throw std::logic_error("Select an editable VRM avatar and stop preview");
  const auto draft = document.draft_scene();
  const auto &active = draft.scene.active();
  const auto instance = detail::vrm_meta_edit_instance(draft.scene, active);
  const auto model = instance ? detail::vrm_meta_source_model(draft.scene, instance) : nullptr;
  if (!model || !model->asset->vrm_meta) throw std::logic_error("The selected VRM source changed");
  const auto &initial = detail::effective_vrm_meta(draft.scene.group(instance), model);
  int x, y, width, height;
  Fl::screen_work_area(x, y, width, height);
  MetadataDialog dialog(std::min(std::max(720, dx::size * 44), width - 24),
                        std::min(std::max(560, dx::size * 37), height - 24), std::max(32, dx::size + 14),
                        *model->asset, initial);
  auto result = dialog.run();
  if (!result || *result == initial) return;
  document.edit_scene("Edit VRM metadata", [object = active.id, value = std::move(*result)](Scene &scene, const auto &stop) {
    detail::replace_vrm_meta(scene, object, value, stop);
  }, draft.source);
}
}
