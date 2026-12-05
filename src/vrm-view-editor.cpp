// SPDX-License-Identifier: GPL-3.0-or-later
#include "vrm-spring-editor.hpp"
#include "appearance.h"
#include "dome/document.hpp"
#include "source-rest-graph.hpp"
#include "ui-conventions.hpp"
#include "vrm-node-picker.hpp"
#include "vrm1-metadata.hpp"
#include "vrm1-spring-edit.hpp"
#include "vrm1-spring-structure.hpp"
#include "vrm1-view-edit.hpp"
#include <FL/Fl_Box.H>
#include <FL/Fl_Check_Button.H>
#include <FL/Fl_Choice.H>
#include <FL/Fl_Float_Input.H>
#include <charconv>
#include <cmath>

namespace dome {
namespace {
using J = nlohmann::json;
using Visibility = detail::Vrm1FirstPerson;

std::string display_number(const J &value) {
  if (value.is_null()) return {};
  char text[64];
  const auto [end, error] = std::to_chars(text, text + sizeof(text), value.get<double>(),
                                          std::chars_format::general, 7);
  if (error != std::errc{}) throw std::invalid_argument("Cannot display VRM view settings");
  return std::string(text, end);
}

J read_number(const Fl_Float_Input &input, const J &original, double low, double high) {
  std::string_view text(input.value(), input.size());
  if (text.empty()) return {};
  if (!original.is_null() && text == display_number(original)) return original;
  if (text.starts_with('+')) text.remove_prefix(1);
  double number;
  const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), number);
  if (error != std::errc{} || end != text.end() || !std::isfinite(number) || number < low || number > high)
    throw std::invalid_argument("Check the numeric fields. Input angles must be 0 to 180.");
  return number;
}

class ViewDialog : public DomeDialog {
public:
  ViewDialog(int width, int row, const ImportedAsset &asset, const J &initial)
      : DomeDialog(width, row * 12 + 12, "VRM first-person and look-at"), asset_(asset),
        draft_(initial), row_(row), column_(width / 3), field_width_(width / 3 - 20),
        mesh_(16, row, width * 2 / 3 - 24, row - 6, "&Choose mesh node..."),
        visibility_(width * 2 / 3 + 4, row, field_width_, row - 8, "&Visibility"),
        gaze_(16, row * 2 + 5, column_ - 22, row - 6, "&Look-at settings"),
        kind_(column_ + 6, row * 2 + 5, field_width_, row - 8, "&Type"),
        offset_label_(16, row * 4 - 22, column_ - 20, row, "Head offset (metres)"),
        input_label_(column_, row * 5 - 8, column_, row - 8, "Input limit (degrees)"),
        output_label_(column_ * 2, row * 5 - 8, column_, row - 8, "Output scale"),
        status_(16, row * 10, width - 32, row - 5),
        restore_(16, row * 11 + 4, column_ - 16, row - 4, "Restore &original"),
        cancel_(width - 318, row * 11 + 4, 144, row - 4, "Cancel"),
        apply_(width - 160, row * 11 + 4, 144, row - 4, "&Apply") {
    for (auto *choice : {&visibility_, &kind_}) choice->align(FL_ALIGN_TOP_LEFT);
    for (const auto *name : {"Inherit (Auto)", "Auto", "Both", "Third person only", "First person only"})
      visibility_.add(name);
    for (const auto *name : {"Unspecified", "Bone", "Expression"}) kind_.add(name);
    mesh_.align(FL_ALIGN_INSIDE | FL_ALIGN_CLIP);
    mesh_.shortcut(FL_ALT | 'c');
    status_.align(FL_ALIGN_LEFT | FL_ALIGN_INSIDE | FL_ALIGN_WRAP);
    offset_label_.align(FL_ALIGN_LEFT | FL_ALIGN_INSIDE);
    constexpr std::array offsets{"X", "Y", "Z"};
    constexpr std::array names{"Horizontal inner", "Horizontal outer", "Vertical up", "Vertical down"};
    const int offset_width = (2 * column_ - 32) / 3;
    for (size_t i = 0; i < offset_.size(); ++i) {
      offset_[i] = std::make_unique<Fl_Float_Input>(column_ + int(i) * offset_width + 6,
          row * 4 - 6, offset_width - 12, row - 8, offsets[i]);
      offset_[i]->align(FL_ALIGN_TOP_LEFT);
    }
    for (size_t i = 0; i < ranges_.size(); ++i) {
      const auto y = row * (6 + int(i)) - 8;
      names_[i] = std::make_unique<Fl_Box>(16, y, column_ - 24, row - 7, names[i]);
      names_[i]->align(FL_ALIGN_LEFT | FL_ALIGN_INSIDE);
      ranges_[i].input = std::make_unique<Fl_Float_Input>(column_ + 6, y, field_width_, row - 7);
      ranges_[i].output = std::make_unique<Fl_Float_Input>(column_ * 2 + 6, y, field_width_, row - 7);
    }
    bind<&ViewDialog::choose_mesh>(mesh_);
    bind<&ViewDialog::change_visibility>(visibility_);
    bind<&ViewDialog::update_gaze>(gaze_);
    bind<&ViewDialog::restore>(restore_);
    bind<&ViewDialog::cancel>(cancel_);
    bind<&ViewDialog::apply>(apply_);
    end();
    set_modal();
    const auto node = std::ranges::find_if(asset_.nodes, [](const auto &part) { return part.mesh >= 0; });
    if (node != asset_.nodes.end()) mesh_node_ = uint32_t(node - asset_.nodes.begin());
    refresh();
  }

  std::optional<J> run() {
    dx::style(this);
    show();
    cancel_.take_focus();
    while (shown()) Fl::wait();
    if (accepted_) return std::move(draft_);
    return {};
  }

private:
  template<void (ViewDialog::*Method)()> void bind(Fl_Widget &widget) {
    widget.callback([](Fl_Widget *, void *data) { (static_cast<ViewDialog *>(data)->*Method)(); }, this);
  }
  static void enable(Fl_Widget &widget, bool active) {
    if (active) widget.activate();
    else widget.deactivate();
  }
  void update_mesh() {
    enable(mesh_, bool(mesh_node_));
    enable(visibility_, bool(mesh_node_));
    if (mesh_node_) {
      mesh_.copy_label(("&Choose mesh   " + detail::vrm_spring_node_label(asset_, *mesh_node_)).c_str());
      visibility_.value(int(detail::vrm1_first_person(draft_, *mesh_node_)));
    }
  }
  void choose_mesh() {
    if (const auto picked = detail::pick_vrm_source_node("Choose first-person mesh", w() - 24, row_, asset_,
          [&](size_t i) { return asset_.nodes[i].mesh >= 0; })) {
      mesh_node_ = uint32_t(*picked);
      update_mesh();
    }
  }
  void change_visibility() {
    const auto selected = Visibility(visibility_.value());
    if (mesh_node_ && detail::vrm1_first_person(draft_, *mesh_node_) != selected)
      detail::set_vrm1_first_person(draft_, *mesh_node_, selected);
  }
  void update_gaze() {
    const bool active = gaze_.value();
    for (auto *widget : std::array<Fl_Widget *, 4>{&kind_, &offset_label_, &input_label_, &output_label_})
      enable(*widget, active);
    for (auto &point : offset_) enable(*point, active);
    for (auto &name : names_) enable(*name, active);
    for (auto &range : ranges_) {
      enable(*range.input, active);
      enable(*range.output, active);
    }
  }
  void refresh() {
    gaze_.value(draft_.contains("lookAt"));
    const auto look = draft_.value("lookAt", J::object());
    const auto kind = look.value("type", "");
    kind_.value(kind == "expression" ? 2 : kind == "bone" ? 1 : 0);
    const auto offset = look.value("offsetFromHeadBone", J::array({nullptr, nullptr, nullptr}));
    for (size_t i = 0; i < offset_.size(); ++i) offset_[i]->value(display_number(offset.at(i)).c_str());
    for (size_t i = 0; i < ranges_.size(); ++i) {
      const auto &range = look.value(detail::vrm1_look_at_ranges[i], J::object());
      ranges_[i].input->value(display_number(range.value("inputMaxValue", J())).c_str());
      ranges_[i].output->value(display_number(range.value("outputScale", J())).c_str());
    }
    update_gaze();
    update_mesh();
  }
  void restore() {
    draft_ = *asset_.vrm1_view;
    refresh();
    status_.label("Original settings staged. Apply to restore them.");
  }
  void cancel() { hide(); }
  void apply() {
    try {
      if (!gaze_.value()) draft_.erase("lookAt");
      else {
        auto look = draft_.value("lookAt", J::object());
        if (kind_.value()) look["type"] = kind_.value() == 2 ? "expression" : "bone";
        else look.erase("type");
        const auto previous = look.value("offsetFromHeadBone", J::array({nullptr, nullptr, nullptr}));
        auto point = J::array();
        bool has_offset = false;
        for (size_t i = 0; i < offset_.size(); ++i) {
          auto number = read_number(*offset_[i], previous.at(i), -1e20, 1e20);
          has_offset |= !number.is_null();
          point.push_back(number.is_null() ? J(0) : std::move(number));
        }
        if (has_offset) look["offsetFromHeadBone"] = std::move(point);
        else look.erase("offsetFromHeadBone");
        for (size_t i = 0; i < ranges_.size(); ++i) {
          const auto key = detail::vrm1_look_at_ranges[i];
          auto map = look.value(key, J::object());
          const bool had_value = map.contains("inputMaxValue") || map.contains("outputScale");
          auto input = read_number(*ranges_[i].input, map.value("inputMaxValue", J()), 0, 180);
          auto output = read_number(*ranges_[i].output, map.value("outputScale", J()), -1e20, 1e20);
          if (!input.is_null()) map["inputMaxValue"] = std::move(input);
          else map.erase("inputMaxValue");
          if (!output.is_null()) map["outputScale"] = std::move(output);
          else map.erase("outputScale");
          if (!map.empty() || (look.contains(key) && !had_value)) look[key] = std::move(map);
          else look.erase(key);
        }
        draft_["lookAt"] = std::move(look);
      }
      accepted_ = true;
      hide();
    } catch (const std::invalid_argument &error) {
      status_.copy_label(error.what());
    }
  }

  const ImportedAsset &asset_;
  J draft_;
  int row_, column_, field_width_;
  std::optional<uint32_t> mesh_node_;
  bool accepted_ = false;
  Fl_Button mesh_;
  Fl_Choice visibility_;
  Fl_Check_Button gaze_;
  Fl_Choice kind_;
  Fl_Box offset_label_, input_label_, output_label_, status_;
  Fl_Button restore_, cancel_, apply_;
  std::array<std::unique_ptr<Fl_Float_Input>, 3> offset_;
  std::array<std::unique_ptr<Fl_Box>, 4> names_;
  struct RangeFields { std::unique_ptr<Fl_Float_Input> input, output; };
  std::array<RangeFields, 4> ranges_;
};
}

void edit_vrm_view_dialog(Document &document) {
  if (!document.frame().state->can_edit_vrm1_spring_structure)
    throw std::logic_error("Select an editable VRM 1.0 avatar and stop spring preview");
  const auto draft = document.draft_scene();
  const auto &active = draft.scene.active();
  const auto instance = detail::vrm1_spring_edit_instance(draft.scene, active);
  const auto source = detail::source_rest_identity(draft.scene, active);
  if (!instance || !source) throw std::logic_error("The selected VRM source changed");
  const auto &initial = detail::effective_vrm1_view(draft.scene.group(instance), source->model);
  int x, y, width, height;
  Fl::screen_work_area(x, y, width, height);
  const int row = std::min(std::max(34, dx::size + 16), std::max(26, (height - 72) / 13));
  ViewDialog dialog(std::min(std::max(700, dx::size * 42), width - 24), row, *source->model->asset, initial);
  auto result = dialog.run();
  if (!result || *result == initial) return;
  document.edit_scene("Edit VRM first-person and look-at",
      [object = active.id, settings = std::move(*result)](Scene &scene, const auto &stop) {
        detail::replace_vrm1_view(scene, object, settings, stop);
      }, draft.source);
}
}
