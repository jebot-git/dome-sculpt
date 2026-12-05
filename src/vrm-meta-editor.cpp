// SPDX-License-Identifier: GPL-3.0-or-later
#include "vrm-meta-editor.hpp"
#include "appearance.h"
#include "dome/document.hpp"
#include "source-rest-graph.hpp"
#include "ui-conventions.hpp"
#include "vrm1-meta-edit.hpp"
#include "vrm1-metadata.hpp"
#include "vrm1-spring-edit.hpp"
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
      : DomeDialog(width, height, "VRM metadata"), asset_(asset), row_(row),
        left_(std::min(width / 2, std::max(155, dx::size * 13))), wide_(width - left_ - 42),
        draft_(initial),
        status_(14, height - 2 * row, width - 28, row),
        restore_(14, height - row, width / 3 - 10, row - 7, "&Restore source"),
        cancel_(width - 210, height - row, 94, row - 7, "&Cancel"),
        apply_(width - 104, height - row, 90, row - 7, "&Apply") {
    auto *scroll = new Fl_Scroll(12, 12, width - 24, height - 2 * row - 12);
    scroll->type(Fl_Scroll::VERTICAL_ALWAYS);
    scroll->begin();
    text("name", "Name", true);
    text("version", "Version");
    text("authors", "Authors", true, 3, true);
    text("copyrightInformation", "Copyright");
    text("contactInformation", "Contact");
    text("references", "References", false, 3, true);
    text("thirdPartyLicenses", "Third-party licenses", false, 3);
    text("licenseUrl", "VRM license URL", true);
    text("otherLicenseUrl", "Other license URL");
    thumbnail_ = new Fl_Choice(left_, y_, wide_, row_ - 8, "Thumbnail image");
    thumbnail_->add("None");
    for (size_t i = 0; i < asset_.images.size(); ++i) {
      const auto &image = asset_.images[i];
      if (image.mime_type != "image/png" && image.mime_type != "image/jpeg" &&
          draft_.value("thumbnailImage", size_t(-1)) != i) continue;
      auto label = "Image " + std::to_string(i + 1);
      if (!image.name.empty()) {
        auto name = image.name;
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
    scroll->end();
    end();
    status_.align(FL_ALIGN_LEFT | FL_ALIGN_INSIDE | FL_ALIGN_CLIP);
    restore_.callback([](Fl_Widget *, void *data) {
      auto &self = *static_cast<MetadataDialog *>(data);
      self.draft_ = *self.asset_.vrm1_meta;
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
  struct Choice { const char *key; Fl_Choice *widget; std::vector<J> values; };

  void text(const char *key, const char *label, bool required = false, int rows = 1, bool list = false) {
    Fl_Input_ *widget = rows == 1
        ? static_cast<Fl_Input_ *>(new Fl_Input(left_, y_, wide_, row_ - 8, label))
        : static_cast<Fl_Input_ *>(new Fl_Multiline_Input(left_, y_, wide_, row_ * rows - 8, label));
    if (list) widget->tooltip("One entry per line");
    texts_.push_back({key, widget, required, list});
    y_ += row_ * rows;
  }

  void choice(const char *key, const char *label, std::vector<J> values,
              std::initializer_list<const char *> options) {
    auto *widget = new Fl_Choice(left_, y_, wide_, row_ - 8, label);
    widget->add("Default");
    for (const auto *option : options) widget->add(option);
    choices_.push_back({key, widget, std::move(values)});
    y_ += row_;
  }

  void flag(const char *key, const char *label) { choice(key, label, {false, true}, {"No", "Yes"}); }

  void refresh() {
    for (const auto &[key, widget, required, list] : texts_) {
      const auto value = draft_.find(key);
      const auto text = value == draft_.end() ? std::string{} : lines(*value);
      widget->value(text.data(), int(text.size()));
    }
    for (const auto &[key, widget, values] : choices_) {
      const auto found = std::ranges::find(values, draft_.value(key, J()));
      widget->value(found == values.end() ? 0 : 1 + int(found - values.begin()));
    }
    const auto found = std::ranges::find(image_ids_, draft_.value("thumbnailImage", size_t(-1)));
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
    for (const auto &[key, widget, values] : choices_) {
      if (widget->value() == 0) candidate.erase(key);
      else candidate[key] = values.at(size_t(widget->value() - 1));
    }
    if (thumbnail_->value() == 0) candidate.erase("thumbnailImage");
    else candidate["thumbnailImage"] = image_ids_.at(size_t(thumbnail_->value() - 1));
    try { detail::validate_vrm1_meta(candidate, asset_.images.size()); }
    catch (const std::exception &error) {
      status_.copy_label(error.what());
      return;
    }
    result_ = std::move(candidate);
    hide();
  }

  const ImportedAsset &asset_;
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

void edit_vrm1_meta_dialog(Document &document) {
  if (!document.frame().state->can_edit_vrm_constraints)
    throw std::logic_error("Select an editable VRM 1.0 avatar and stop preview");
  const auto draft = document.draft_scene();
  const auto &active = draft.scene.active();
  const auto source = detail::source_rest_identity(draft.scene, active);
  if (!source || !source->model->asset->vrm1_meta) throw std::logic_error("The selected VRM source changed");
  const auto &initial = detail::effective_vrm1_meta(draft.scene.group(source->source_instance), source->model);
  int x, y, width, height;
  Fl::screen_work_area(x, y, width, height);
  MetadataDialog dialog(std::min(std::max(720, dx::size * 44), width - 24),
                        std::min(std::max(560, dx::size * 37), height - 24), std::max(32, dx::size + 14),
                        *source->model->asset, initial);
  auto result = dialog.run();
  if (!result || *result == initial) return;
  document.edit_scene("Edit VRM metadata", [object = active.id, value = std::move(*result)](Scene &scene, const auto &stop) {
    detail::replace_vrm1_meta(scene, object, value, stop);
  }, draft.source);
}
}
