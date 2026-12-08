// SPDX-License-Identifier: GPL-3.0-or-later
#include "vrm-spring-editor.hpp"
#include "appearance.h"
#include "dome/document.hpp"
#include "source-rest-graph.hpp"
#include "ui-conventions.hpp"
#include "vrm-node-picker.hpp"
#include "vrm0-view.hpp"
#include "vrm1-metadata.hpp"
#include "vrm1-spring-edit.hpp"
#include "vrm1-spring-structure.hpp"
#include "vrm1-view-edit.hpp"
#include <FL/Fl_Box.H>
#include <FL/Fl_Check_Button.H>
#include <FL/Fl_Choice.H>
#include <FL/Fl_Float_Input.H>
#include <FL/Fl_Multiline_Input.H>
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

class CurveDialog : public DomeDialog {
public:
  CurveDialog(int width, int row, const J &initial)
      : DomeDialog(width,row * 9,"VRM 0.0 gaze curve"),
        help_(16,8,width - 32,row,"Enter [time, value, in tangent, out tangent, ...]. Clear for linear gaze."),
        values_(16,row + 12,width - 32,row * 5), status_(16,row * 7 - 14,width - 32,row),
        cancel_(width - 318,row * 8 - 3,144,row - 6,"Cancel"),
        apply_(width - 160,row * 8 - 3,144,row - 6,"&Apply") {
    help_.align(FL_ALIGN_LEFT | FL_ALIGN_INSIDE | FL_ALIGN_WRAP);
    status_.align(FL_ALIGN_LEFT | FL_ALIGN_INSIDE);
    values_.value(initial.is_null() ? "" : initial.dump().c_str());
    cancel_.callback([](Fl_Widget *, void *data) { static_cast<CurveDialog *>(data)->hide(); },this);
    apply_.callback([](Fl_Widget *, void *data) { static_cast<CurveDialog *>(data)->accept(); },this);
    end();
    set_modal();
  }

  std::optional<J> run() {
    dx::style(this);
    show();
    cancel_.take_focus();
    while (shown()) Fl::wait();
    return std::move(result_);
  }

private:
  void accept() {
    const std::string_view text(values_.value(),values_.size());
    if (text.find_first_not_of(" \t\r\n") == std::string_view::npos) result_ = J();
    else {
      // The text box accepts one flat array, which also bounds parser depth.
      if (text.find_first_of("[{",text.find_first_not_of(" \t\r\n") + 1) != std::string_view::npos) {
        status_.label("Enter a flat list of four numbers per curve key.");
        return;
      }
      auto curve = J::parse(text,nullptr,false);
      if (!curve.is_array() || curve.size() % 4 || std::ranges::any_of(curve,[](const J &value) {
            return !value.is_number() || !std::isfinite(value.get<double>()) || std::abs(value.get<double>()) > 1e20;
          })) {
        status_.label("Enter a flat list of four finite numbers per curve key.");
        return;
      }
      result_ = std::move(curve);
    }
    hide();
  }

  Fl_Box help_;
  Fl_Multiline_Input values_;
  Fl_Box status_;
  Fl_Button cancel_, apply_;
  std::optional<J> result_;
};

class ViewDialog : public DomeDialog {
public:
  ViewDialog(int width, int row, const ImportedAsset &asset, const J &initial,
             std::vector<uint32_t> camera_nodes)
      : DomeDialog(width, row * 12 + 12, "VRM first-person and look-at"), asset_(asset),
        legacy_(asset.avatar_version == ImportedAvatarVersion::Vrm0), mesh_nodes_(detail::vrm_view_mesh_nodes(asset)),
        camera_nodes_(std::move(camera_nodes)),
        draft_(initial), row_(row), column_(width / 3), field_width_(width / 3 - 20),
        mesh_(16, row, width * 2 / 3 - 24, row - 6, "&Choose mesh node..."),
        visibility_(width * 2 / 3 + 4, row, field_width_, row - 8, "&Visibility"),
        gaze_(16, row * 2 + 5, column_ - 22, row - 6, "&Look-at settings"),
        kind_(column_ + 6, row * 2 + 5, field_width_, row - 8, "&Type"),
        camera_(column_ * 2 + 6, row * 2 + 5, field_width_, row - 8),
        default_camera_(16, row * 2 + 5, column_ - 22, row - 6, "Use humanoid &head"),
        camera_label_(column_ * 2 + 6, row * 2 - 12, field_width_, row - 16, "Camera bone"),
        offset_label_(16, row * 4 - 22, column_ - 20, row, legacy_ ? "Legacy offset (metres)" : "Head offset (metres)"),
        input_label_(column_, row * 5 - 8, column_, row - 8, "Input limit (degrees)"),
        output_label_(column_ * 2, row * 5 - 8, legacy_ ? field_width_ / 2 + 12 : column_, row - 8, "Output scale"),
        status_(16, row * 10, width - 32, row - 5),
        restore_(16, row * 11 + 4, column_ - 16, row - 4, "Restore &original"),
        cancel_(width - 318, row * 11 + 4, 144, row - 4, "Cancel"),
        apply_(width - 160, row * 11 + 4, 144, row - 4, "&Apply") {
    for (auto *choice : {&visibility_, &kind_}) choice->align(FL_ALIGN_TOP_LEFT);
    for (const auto *name : {"Inherit (Auto)", "Auto", "Both", "Third person only", "First person only"})
      visibility_.add(name);
    for (const auto *name : {"Unspecified", "Bone", legacy_ ? "Blend shape" : "Expression"}) kind_.add(name);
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
      const auto output_width = legacy_ ? field_width_ / 2 : field_width_;
      ranges_[i].output = std::make_unique<Fl_Float_Input>(column_ * 2 + 6, y, output_width, row - 7);
      if (legacy_) {
        ranges_[i].curve = std::make_unique<Fl_Button>(column_ * 2 + output_width + 14,y,field_width_ - output_width - 8,row - 7,"Curve...");
        ranges_[i].curve->callback([](Fl_Widget *widget, void *data) { static_cast<ViewDialog *>(data)->curve_dialog(widget); },this);
      }
    }
    bind<&ViewDialog::choose_mesh>(mesh_);
    bind<&ViewDialog::change_visibility>(visibility_);
    bind<&ViewDialog::update_gaze>(gaze_);
    bind<&ViewDialog::choose_camera>(camera_);
    bind<&ViewDialog::reset_camera>(default_camera_);
    bind<&ViewDialog::restore>(restore_);
    bind<&ViewDialog::cancel>(cancel_);
    bind<&ViewDialog::apply>(apply_);
    end();
    set_modal();
    if (legacy_) {
      gaze_.hide();
      camera_label_.align(FL_ALIGN_LEFT | FL_ALIGN_INSIDE);
      camera_.align(FL_ALIGN_LEFT | FL_ALIGN_INSIDE | FL_ALIGN_CLIP);
      camera_.shortcut(FL_ALT | 'b');
    } else {
      camera_.hide();
      default_camera_.hide();
      camera_label_.hide();
    }
    if (!mesh_nodes_.empty()) mesh_node_ = mesh_nodes_.front();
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
  const char *range_key(size_t i) const {
    return legacy_ ? detail::vrm0_look_at_ranges[i] : detail::vrm1_look_at_ranges[i];
  }
  const char *input_key() const { return legacy_ ? "xRange" : "inputMaxValue"; }
  const char *output_key() const { return legacy_ ? "yRange" : "outputScale"; }
  void update_mesh() {
    enable(mesh_, bool(mesh_node_));
    enable(visibility_, bool(mesh_node_));
    if (mesh_node_) {
      const auto label = legacy_ ? asset_.meshes.at(detail::vrm_view_mesh_key(asset_,*mesh_node_)).name :
          detail::vrm_spring_node_label(asset_, *mesh_node_);
      mesh_.copy_label(("&Choose mesh   " + label).c_str());
      visibility_.value(int(detail::vrm_view_visibility(draft_,asset_,*mesh_node_)));
    }
  }
  void choose_mesh() {
    if (const auto picked = detail::pick_vrm_source_node("Choose first-person mesh", w() - 24, row_, asset_,
          [&](size_t i) { return std::ranges::binary_search(mesh_nodes_,i); })) {
      mesh_node_ = uint32_t(*picked);
      update_mesh();
    }
  }
  void change_visibility() {
    const auto selected = Visibility(visibility_.value());
    if (mesh_node_ && detail::vrm_view_visibility(draft_,asset_,*mesh_node_) != selected)
      detail::set_vrm_view_visibility(draft_,asset_,*mesh_node_,selected);
  }
  void update_camera() {
    const auto &first = draft_.at("firstPerson");
    const auto node = first.value("firstPersonBone",-1);
    const auto label = node < 0 ? "Humanoid head" : detail::vrm_spring_node_label(asset_,uint32_t(node));
    camera_.copy_label(label.c_str());
    enable(default_camera_,first.contains("firstPersonBone"));
  }
  void choose_camera() {
    if (const auto picked = detail::pick_vrm_source_node("Choose first-person camera bone",w()-24,row_,asset_,
          [&](size_t node) { return camera_nodes_.empty() || std::ranges::binary_search(camera_nodes_, uint32_t(node)); })) {
      draft_.at("firstPerson")["firstPersonBone"] = *picked;
      update_camera();
    }
  }
  void reset_camera() {
    draft_.at("firstPerson").erase("firstPersonBone");
    update_camera();
  }
  void curve_dialog(Fl_Widget *button) {
    const auto range = std::ranges::find_if(ranges_,[&](const auto &item) {return item.curve.get() == button;});
    if (range == ranges_.end()) return;
    auto &first = draft_.at("firstPerson");
    const auto *key = range_key(size_t(range-ranges_.begin()));
    auto settings = first.value(key,J::object());
    CurveDialog dialog(w()-24,row_,settings.value("curve",J()));
    if (auto result = dialog.run()) {
      if (result->is_null()) settings.erase("curve");
      else settings["curve"] = std::move(*result);
      if (settings.empty()) first.erase(key);
      else first[key] = std::move(settings);
    }
  }
  void update_gaze() {
    const bool active = legacy_ || gaze_.value();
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
    const auto look = draft_.value(legacy_ ? "firstPerson" : "lookAt", J::object());
    const auto kind = look.value(legacy_ ? "lookAtTypeName" : "type", "");
    kind_.value(kind == (legacy_ ? "BlendShape" : "expression") ? 2 : kind == (legacy_ ? "Bone" : "bone") ? 1 : 0);
    const auto offset = legacy_ ? look.value("firstPersonBoneOffset",J::object()) :
        look.value("offsetFromHeadBone", J::array({nullptr, nullptr, nullptr}));
    for (size_t i = 0; i < offset_.size(); ++i) {
      constexpr const char *axes[]{"x","y","z"};
      offset_[i]->value(display_number(legacy_ ? offset.value(axes[i],J()) : offset.at(i)).c_str());
    }
    for (size_t i = 0; i < ranges_.size(); ++i) {
      const auto range = look.value(range_key(i), J::object());
      ranges_[i].input->value(display_number(range.value(input_key(), J())).c_str());
      ranges_[i].output->value(display_number(range.value(output_key(), J())).c_str());
    }
    update_gaze();
    update_mesh();
    if (legacy_) update_camera();
  }
  void restore() {
    draft_ = *asset_.vrm_view;
    refresh();
    status_.label("Original settings staged. Apply to restore them.");
  }
  void cancel() { hide(); }
  void read_ranges(J &look) const {
    for (size_t i = 0; i < ranges_.size(); ++i) {
      const auto key = range_key(i);
      auto map = look.value(key, J::object());
      const bool had_value = map.contains(input_key()) || map.contains(output_key());
      auto input = read_number(*ranges_[i].input, map.value(input_key(), J()), 0, 180);
      auto output = read_number(*ranges_[i].output, map.value(output_key(), J()), -1e20, 1e20);
      if (!input.is_null()) map[input_key()] = std::move(input);
      else map.erase(input_key());
      if (!output.is_null()) map[output_key()] = std::move(output);
      else map.erase(output_key());
      if (!map.empty() || (look.contains(key) && !had_value)) look[key] = std::move(map);
      else look.erase(key);
    }
  }
  void apply() {
    try {
      if (legacy_) {
        auto look = draft_.at("firstPerson");
        if (kind_.value()) look["lookAtTypeName"] = kind_.value() == 2 ? "BlendShape" : "Bone";
        else look.erase("lookAtTypeName");
        auto point = look.value("firstPersonBoneOffset",J::object());
        constexpr const char *axes[]{"x","y","z"};
        for (size_t i = 0; i < offset_.size(); ++i) {
          auto number = read_number(*offset_[i],point.value(axes[i],J()),-1e20,1e20);
          if (number.is_null()) point.erase(axes[i]);
          else point[axes[i]] = std::move(number);
        }
        if (!point.empty()) look["firstPersonBoneOffset"] = std::move(point);
        else if (look.contains("firstPersonBoneOffset") && !look.at("firstPersonBoneOffset").empty()) look.erase("firstPersonBoneOffset");
        read_ranges(look);
        draft_["firstPerson"] = std::move(look);
      } else if (!gaze_.value()) draft_.erase("lookAt");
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
        read_ranges(look);
        draft_["lookAt"] = std::move(look);
      }
      accepted_ = true;
      hide();
    } catch (const std::invalid_argument &error) {
      status_.copy_label(error.what());
    }
  }

  const ImportedAsset &asset_;
  bool legacy_;
  std::vector<uint32_t> mesh_nodes_, camera_nodes_;
  J draft_;
  int row_, column_, field_width_;
  std::optional<uint32_t> mesh_node_;
  bool accepted_ = false;
  Fl_Button mesh_;
  Fl_Choice visibility_;
  Fl_Check_Button gaze_;
  Fl_Choice kind_;
  Fl_Button camera_, default_camera_;
  Fl_Box camera_label_, offset_label_, input_label_, output_label_, status_;
  Fl_Button restore_, cancel_, apply_;
  std::array<std::unique_ptr<Fl_Float_Input>, 3> offset_;
  std::array<std::unique_ptr<Fl_Box>, 4> names_;
  struct RangeFields { std::unique_ptr<Fl_Float_Input> input, output; std::unique_ptr<Fl_Button> curve; };
  std::array<RangeFields, 4> ranges_;
};
}

void edit_vrm_view_dialog(Document &document) {
  if (!document.frame().state->can_edit_vrm_view)
    throw std::logic_error("Select an editable VRM avatar and stop preview");
  const auto draft = document.draft_scene();
  const auto &active = draft.scene.active();
  const auto instance = detail::vrm_view_edit_instance(draft.scene, active);
  const auto model = detail::vrm_view_source_model(draft.scene, instance);
  if (!model) throw std::logic_error("The selected VRM source changed");
  const auto &initial = detail::effective_vrm_view(draft.scene.group(instance), model);
  int x, y, width, height;
  Fl::screen_work_area(x, y, width, height);
  const int row = std::min(std::max(34, dx::size + 16), std::max(26, (height - 72) / 13));
  ViewDialog dialog(std::min(std::max(700, dx::size * 42), width - 24), row, *model->asset, initial,
                    detail::vrm_view_creator_camera_nodes(draft.scene, instance));
  auto result = dialog.run();
  if (!result || *result == initial) return;
  document.edit_scene("Edit VRM first-person and look-at",
      [object = active.id, settings = std::move(*result)](Scene &scene, const auto &stop) {
        detail::replace_vrm_view(scene, object, settings, stop);
      }, draft.source);
}
}
