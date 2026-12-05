// SPDX-License-Identifier: GPL-3.0-or-later
#include "vrm-meta-editor.hpp"
#include "appearance.h"
#include "dome/document.hpp"
#include "ui-conventions.hpp"
#include "vrm-meta-edit.hpp"
#include "vrm-meta-fields.hpp"
#include <FL/Fl_Box.H>
#include <FL/Fl_Choice.H>
#include <FL/Fl_File_Chooser.H>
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

std::string menu_text(std::string value) {
  // FLTK treats menu delimiters as hierarchy and shortcut syntax.
  std::ranges::replace_if(value, [](unsigned char ch) {
    return ch < 32 || ch == '/' || ch == '\\' || ch == '|' || ch == '&';
  }, ' ');
  return value;
}

struct MetadataDraft {
  J metadata;
  std::shared_ptr<const ImportedImage> thumbnail;
  std::filesystem::path thumbnail_file;
  bool inherit = false;
};

class MetadataDialog : public DomeDialog {
public:
  MetadataDialog(int width, int height, int row, const detail::VrmMetaSource &source, bool creator_vrm1)
      : DomeDialog(width, height, creator_vrm1 ? "Creator VRM 1.0 metadata" : "VRM metadata"),
        asset_(*source.model->asset), source_(source), legacy_(source.legacy), creator_vrm1_(creator_vrm1), row_(row),
        left_(std::min(width / 2, std::max(155, dx::size * 13))), wide_(width - left_ - 42),
        draft_(*source.initial), imported_thumbnail_(source.thumbnail),
        status_(14, height - 2 * row, width - 28, row),
        restore_(14, height - row, width / 3 - 10, row - 7, creator_vrm1_ ? "&Use legacy defaults" : "&Restore source"),
        cancel_(width - 210, height - row, 94, row - 7, "&Cancel"),
        apply_(width - 104, height - row, 90, row - 7, "&Apply") {
    auto *scroll = new Fl_Scroll(12, 12, width - 24, height - 2 * row - 12);
    scroll->type(Fl_Scroll::VERTICAL_ALWAYS);
    scroll->begin();
    using Kind = detail::VrmMetaKind;
    for (const auto &field : detail::vrm_meta_fields(legacy_)) {
      switch (field.kind) {
      case Kind::Thumbnail: add_thumbnail(); break;
      case Kind::Flag: choice(field.key, field.label, {false, true}, {"No", "Yes"}); break;
      case Kind::Choice: {
        std::vector<J> values;
        std::vector<const char *> labels;
        for (const auto &option : field.options) {
          values.emplace_back(option.value);
          labels.push_back(option.label);
        }
        choice(field.key, field.label, std::move(values), std::move(labels), !field.required);
        break;
      }
      case Kind::Text:
      case Kind::Lines: text(field.key, field.label, field.required, field.rows, field.kind == Kind::Lines); break;
      }
    }
    scroll->end();
    end();
    status_.align(FL_ALIGN_LEFT | FL_ALIGN_INSIDE | FL_ALIGN_CLIP);
    restore_.callback([](Fl_Widget *, void *data) {
      auto &self = *static_cast<MetadataDialog *>(data);
      self.draft_ = *self.source_.defaults;
      self.clear_pending_thumbnail();
      self.inherit_ = self.creator_vrm1_;
      if (self.imported_index_ >= 0) self.thumbnail_->remove(self.imported_index_);
      self.imported_thumbnail_ = self.source_.default_thumbnail;
      self.imported_index_ = self.imported_thumbnail_ ? self.thumbnail_->add("Imported thumbnail") : -1;
      self.refresh(bool(self.imported_thumbnail_));
    }, this);
    cancel_.callback([](Fl_Widget *, void *data) { static_cast<MetadataDialog *>(data)->hide(); }, this);
    apply_.callback([](Fl_Widget *, void *data) { static_cast<MetadataDialog *>(data)->accept(); }, this);
    set_modal();
    refresh(bool(imported_thumbnail_));
  }

  std::optional<MetadataDraft> run() {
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
    const auto button_width = std::min(wide_ / 2, std::max(95, dx::size * 8));
    thumbnail_ = new Fl_Choice(left_, y_, wide_ - button_width - 8, row_ - 8, "Thumbnail image");
    auto *browse = new Fl_Button(left_ + wide_ - button_width, y_, button_width, row_ - 8, "&Browse...");
    browse->tooltip(legacy_ ? "Choose a PNG or JPEG thumbnail" : "Choose a square PNG or JPEG thumbnail");
    browse->callback([](Fl_Widget *, void *data) { static_cast<MetadataDialog *>(data)->browse_thumbnail(); }, this);
    thumbnail_->add("None");
    const auto count = legacy_ ? asset_.textures.size() : asset_.images.size();
    for (size_t i = 0; i < count; ++i) {
      const auto image_id = legacy_ ? asset_.textures[i].image : int(i);
      const auto *image = image_id >= 0 && size_t(image_id) < asset_.images.size() ? &asset_.images[size_t(image_id)] : nullptr;
      const bool embedded = image && (image->mime_type == "image/png" || image->mime_type == "image/jpeg");
      if (!embedded && draft_.value(thumbnail_key(), int64_t(-1)) != int64_t(i) &&
          source_.defaults->value(thumbnail_key(), int64_t(-1)) != int64_t(i)) continue;
      auto label = (legacy_ ? "Texture " : "Image ") + std::to_string(i + 1);
      if (image && !image->name.empty()) label += ": " + menu_text(image->name);
      thumbnail_->add(label.c_str());
      image_ids_.push_back(i);
    }
    if (imported_thumbnail_) imported_index_ = thumbnail_->add("Imported thumbnail");
    y_ += row_;
  }

  void clear_pending_thumbnail() {
    if (pending_index_ >= 0) thumbnail_->remove(pending_index_);
    pending_index_ = -1;
    pending_thumbnail_.clear();
  }

  void browse_thumbnail() {
    const auto *selected = fl_file_chooser("Choose avatar thumbnail", "*.{png,jpg,jpeg,PNG,JPG,JPEG}", nullptr);
    if (!selected) return;
    clear_pending_thumbnail();
    pending_thumbnail_ = selected;
    auto label = "New thumbnail: " + menu_text(pending_thumbnail_.filename().string());
    pending_index_ = thumbnail_->add(label.c_str());
    thumbnail_->value(pending_index_);
  }

  void text(const char *key, const char *label, bool required, int rows, bool list) {
    Fl_Input_ *widget = rows == 1
        ? static_cast<Fl_Input_ *>(new Fl_Input(left_, y_, wide_, row_ - 8, label))
        : static_cast<Fl_Input_ *>(new Fl_Multiline_Input(left_, y_, wide_, row_ * rows - 8, label));
    if (list) widget->tooltip("One entry per line");
    texts_.push_back({key, widget, required, list});
    y_ += row_ * rows;
  }

  void choice(const char *key, const char *label, std::vector<J> values,
              std::vector<const char *> options, bool optional = true) {
    auto *widget = new Fl_Choice(left_, y_, wide_, row_ - 8, label);
    if (optional) widget->add("Default");
    for (const auto *option : options) widget->add(option);
    choices_.push_back({key, widget, std::move(values), optional});
    y_ += row_;
  }

  void refresh(bool imported) {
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
    thumbnail_->value(imported ? imported_index_ : found == image_ids_.end() ? 0 : 1 + int(found - image_ids_.begin()));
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
    const int selected = thumbnail_->value();
    const bool pending = selected == pending_index_ && !pending_thumbnail_.empty();
    const bool imported = selected == imported_index_ && imported_thumbnail_;
    if (pending || imported) candidate.erase(thumbnail_key());
    else if (selected > 0) candidate[thumbnail_key()] = image_ids_.at(size_t(selected - 1));
    else if (!legacy_ || draft_.value(thumbnail_key(), int64_t(-2)) != -1) candidate.erase(thumbnail_key());
    const auto thumbnail = imported ? imported_thumbnail_ : nullptr;
    const bool inherit = inherit_ && !pending && candidate == *source_.defaults && thumbnail == source_.default_thumbnail;
    try { if (!inherit) detail::validate_vrm_meta(candidate, asset_, creator_vrm1_); }
    catch (const std::exception &error) {
      status_.copy_label(error.what());
      return;
    }
    result_ = MetadataDraft{std::move(candidate), thumbnail,
                            pending ? pending_thumbnail_ : std::filesystem::path{}, inherit};
    hide();
  }

  const ImportedAsset &asset_;
  const detail::VrmMetaSource &source_;
  bool legacy_, creator_vrm1_, inherit_ = false;
  int row_, left_, wide_, y_ = 15;
  J draft_;
  std::shared_ptr<const ImportedImage> imported_thumbnail_;
  std::filesystem::path pending_thumbnail_;
  int imported_index_ = -1, pending_index_ = -1;
  Fl_Box status_;
  Fl_Button restore_, cancel_, apply_;
  Fl_Choice *thumbnail_ = nullptr;
  std::vector<size_t> image_ids_;
  std::vector<Text> texts_;
  std::vector<Choice> choices_;
  std::optional<MetadataDraft> result_;
};
}

void edit_vrm_meta_dialog(Document &document, bool creator_vrm1) {
  const auto state = document.frame().state;
  if (!(creator_vrm1 ? state->can_edit_creator_vrm1_meta : state->can_edit_vrm_meta))
    throw std::logic_error("Select an editable VRM avatar and stop preview");
  const auto draft = document.draft_scene();
  const auto &active = draft.scene.active();
  const auto source = detail::vrm_meta_editor_source(draft.scene, active, creator_vrm1);
  int x, y, width, height;
  Fl::screen_work_area(x, y, width, height);
  MetadataDialog dialog(std::min(std::max(720, dx::size * 44), width - 24),
                        std::min(std::max(560, dx::size * 37), height - 24), std::max(32, dx::size + 14),
                        source, creator_vrm1);
  auto result = dialog.run();
  if (!result) return;
  if (result->inherit ? !draft.scene.group(active.group).creator_vrm1_meta
                      : result->thumbnail_file.empty() && result->thumbnail == source.thumbnail &&
                        result->metadata == *source.initial) return;
  document.edit_scene(creator_vrm1 ? "Edit creator VRM 1.0 metadata" : "Edit VRM metadata",
                      [object = active.id, creator_vrm1, value = std::move(*result)](Scene &scene, const auto &stop) {
    auto thumbnail = value.thumbnail_file.empty() ? value.thumbnail : detail::load_vrm_thumbnail(value.thumbnail_file, stop);
    if (creator_vrm1) detail::replace_creator_vrm1_meta(scene, object, value.inherit ? nullptr : &value.metadata,
                                                        stop, std::move(thumbnail));
    else detail::replace_vrm_meta(scene, object, value.metadata, stop, std::move(thumbnail));
  }, draft.source);
}
}
