// SPDX-License-Identifier: GPL-3.0-or-later
#include "vrm-spring-editor.hpp"
#include "appearance.h"
#include "dome/document.hpp"
#include "source-rest-graph.hpp"
#include "ui-conventions.hpp"
#include "vrm-node-picker.hpp"
#include "vrm1-constraint-edit.hpp"
#include "vrm1-spring-edit.hpp"
#include "vrm1-spring-structure.hpp"
#include <FL/Fl_Box.H>
#include <FL/Fl_Choice.H>
#include <FL/Fl_Hold_Browser.H>
#include <FL/Fl_Value_Input.H>
#include <algorithm>
#include <array>
#include <cmath>
#include <map>

namespace dome {
namespace {
using Constraint = ImportedVrmConstraint;
using Kind = Constraint::Kind;
constexpr std::array kind_names{"Roll", "Aim", "Rotation"};
constexpr std::array aim_axes{1, -1, 2, -2, 3, -3};

class ConstraintDialog : public DomeDialog {
public:
  ConstraintDialog(int width, int row, const ImportedAsset &asset, std::span<const Constraint> effective)
      : DomeDialog(width, row * 10 + 12, "VRM node constraints"), asset_(asset), row_(row),
        detail_x_(width * 2 / 5 + 24), detail_w_(width - detail_x_ - 16),
        list_(16, row, detail_x_ - 32, row * 7 - 8, "Constrained nodes"),
        restore_(16, row * 8, detail_x_ - 32, row - 6, "Restore original"),
        destination_button_(detail_x_, row, detail_w_, row - 6),
        source_button_(detail_x_, row * 2, detail_w_, row - 6),
        kind_(detail_x_, row * 4, detail_w_ / 3 - 10, row - 10, "&Type"),
        axis_(detail_x_ + detail_w_ / 3, row * 4, detail_w_ / 3 - 10, row - 10, "Axis"),
        weight_(detail_x_ + detail_w_ * 2 / 3, row * 4, detail_w_ / 3, row - 10, "Weight"),
        set_(detail_x_, row * 5 + 8, detail_w_ / 2 - 8, row - 6, "&Set constraint"),
        remove_(detail_x_ + detail_w_ / 2 + 8, row * 5 + 8, detail_w_ / 2 - 8, row - 6, "Re&move"),
        status_(detail_x_, row * 7, detail_w_, row * 2 - 6),
        cancel_(width - 318, row * 9 + 4, 144, row - 4, "Cancel"),
        apply_(width - 160, row * 9 + 4, 144, row - 4, "&Apply") {
    for (const auto &entry : effective) draft_.emplace(entry.destination, entry);
    for (auto *widget : std::array<Fl_Widget *, 4>{&list_, &kind_, &axis_, &weight_})
      widget->align(FL_ALIGN_TOP_LEFT);
    list_.format_char(0);
    destination_button_.align(FL_ALIGN_INSIDE | FL_ALIGN_CLIP);
    source_button_.align(FL_ALIGN_INSIDE | FL_ALIGN_CLIP);
    destination_button_.shortcut(FL_ALT | 'd');
    source_button_.shortcut(FL_ALT | 'o');
    status_.align(FL_ALIGN_LEFT | FL_ALIGN_INSIDE | FL_ALIGN_WRAP);
    for (const auto *name : kind_names) kind_.add(name);
    weight_.range(0, 1);
    weight_.step(.001);
    bind<&ConstraintDialog::select_record>(list_);
    bind<&ConstraintDialog::restore>(restore_);
    bind<&ConstraintDialog::choose_destination>(destination_button_);
    bind<&ConstraintDialog::choose_source>(source_button_);
    bind<&ConstraintDialog::change_kind>(kind_);
    bind<&ConstraintDialog::stage>(set_);
    bind<&ConstraintDialog::remove>(remove_);
    bind<&ConstraintDialog::cancel>(cancel_);
    bind<&ConstraintDialog::apply>(apply_);
    end();
    set_modal();
    if (!draft_.empty()) destination_ = draft_.begin()->first;
    refresh();
  }

  std::optional<std::vector<Constraint>> run() {
    dx::style(this);
    show();
    cancel_.take_focus();
    while (shown()) Fl::wait();
    if (!accepted_) return {};
    std::vector<Constraint> result;
    for (const auto &[node, constraint] : draft_) result.push_back(constraint);
    return result;
  }

private:
  template<void (ConstraintDialog::*Method)()> void bind(Fl_Widget &widget) {
    widget.callback([](Fl_Widget *, void *data) { (static_cast<ConstraintDialog *>(data)->*Method)(); }, this);
  }
  void select_record() {
    if (list_.value() < 1) return;
    destination_ = rows_.at(list_.value() - 1);
    load();
  }
  void choose_destination() {
    if (const auto id = detail::pick_vrm_source_node("Choose constraint destination", w() - 24, row_,
          asset_, [](size_t) { return true; })) {
      destination_ = uint32_t(*id);
      refresh();
    }
  }
  void choose_source() {
    if (const auto id = detail::pick_vrm_source_node("Choose constraint source", w() - 24, row_, asset_,
          [&](size_t i) { return i != *destination_; })) {
      source_ = uint32_t(*id);
      update_buttons();
    }
  }
  void axes(int axis) {
    axis_.clear();
    switch (Kind(kind_.value())) {
      case Kind::Roll:
        for (const auto *name : {"X", "Y", "Z"}) axis_.add(name);
        axis_.value(axis >= 1 && axis <= 3 ? axis - 1 : 0);
        if (destination_) axis_.activate();
        return;
      case Kind::Aim: {
        for (const auto *name : {"+X", "-X", "+Y", "-Y", "+Z", "-Z"}) axis_.add(name);
        const auto at = std::ranges::find(aim_axes, axis);
        axis_.value(at == aim_axes.end() ? 0 : int(at - aim_axes.begin()));
        if (destination_) axis_.activate();
        return;
      }
      case Kind::Rotation:
        axis_.add("All");
        axis_.value(0);
        axis_.deactivate();
    }
  }
  void change_kind() { axes(0); }
  void stage() {
    if (!destination_ || !source_) return;
    const auto weight = weight_.value();
    if (!std::isfinite(weight) || weight < 0 || weight > 1) {
      status_.label("Enter a weight from 0 to 1.");
      return;
    }
    const auto type = Kind(kind_.value());
    int8_t axis = 0;
    if (type == Kind::Roll) axis = int8_t(axis_.value() + 1);
    if (type == Kind::Aim) axis = int8_t(aim_axes.at(axis_.value()));
    draft_.insert_or_assign(*destination_, Constraint{*destination_, *source_, type, axis, float(weight)});
    refresh();
    status_.label("Constraint staged. Apply to update the avatar.");
  }
  void remove() {
    draft_.erase(*destination_);
    refresh();
    status_.label("Removal staged. Apply to update the avatar.");
  }
  void restore() {
    draft_.clear();
    for (const auto &entry : asset_.vrm_constraints) draft_.emplace(entry.destination, entry);
    refresh();
    status_.label("Original constraints staged. Apply to restore them.");
  }
  void refresh() {
    rows_.clear();
    list_.clear();
    for (const auto &[node, entry] : draft_) {
      rows_.push_back(node);
      const auto label = detail::vrm_spring_node_label(asset_, node) + "   " + kind_names.at(size_t(entry.kind));
      list_.add(label.c_str());
      if (destination_ == node) list_.value(int(rows_.size()));
    }
    load();
  }
  void load() {
    source_.reset();
    kind_.value(int(Kind::Rotation));
    weight_.value(1);
    int axis = 0;
    if (destination_) {
      if (const auto it = draft_.find(*destination_); it != draft_.end()) {
        source_ = it->second.source;
        kind_.value(int(it->second.kind));
        weight_.value(it->second.weight);
        axis = it->second.axis;
      }
    }
    axes(axis);
    update_buttons();
    status_.label("");
  }
  void update_buttons() {
    destination_button_.copy_label(destination_
        ? ("&Destination   " + detail::vrm_spring_node_label(asset_, *destination_)).c_str()
        : "Choose &destination...");
    source_button_.copy_label(source_
        ? ("S&ource   " + detail::vrm_spring_node_label(asset_, *source_)).c_str()
        : "Choose s&ource...");
    auto enable = [](Fl_Widget &widget, bool value) {
      if (value) widget.activate();
      else widget.deactivate();
    };
    enable(source_button_, bool(destination_));
    enable(kind_, bool(destination_));
    enable(weight_, bool(destination_));
    enable(set_, destination_ && source_);
    enable(remove_, destination_ && draft_.contains(*destination_));
  }
  void cancel() { hide(); }
  void apply() { accepted_ = true; hide(); }

  const ImportedAsset &asset_;
  int row_, detail_x_, detail_w_;
  std::map<uint32_t, Constraint> draft_;
  std::vector<uint32_t> rows_;
  std::optional<uint32_t> destination_, source_;
  bool accepted_ = false;
  Fl_Hold_Browser list_;
  Fl_Button restore_, destination_button_, source_button_;
  Fl_Choice kind_, axis_;
  Fl_Value_Input weight_;
  Fl_Button set_, remove_;
  Fl_Box status_;
  Fl_Button cancel_, apply_;
};
}

void edit_vrm_constraints_dialog(Document &document) {
  if (!document.frame().state->can_edit_vrm1_spring_structure)
    throw std::logic_error("Select an editable VRM 1.0 avatar and stop spring preview");
  const auto draft = document.draft_scene();
  const auto &active = draft.scene.active();
  const auto instance = detail::vrm1_spring_edit_instance(draft.scene, active);
  const auto source = detail::source_rest_identity(draft.scene, active);
  if (!instance || !source) throw std::logic_error("The selected VRM source changed");
  const auto effective = detail::effective_vrm1_constraints(draft.scene.group(instance), source->model);
  int x, y, width, height;
  Fl::screen_work_area(x, y, width, height);
  const int row = std::min(std::max(34, dx::size + 16), std::max(26, (height - 72) / 11));
  ConstraintDialog dialog(std::min(std::max(740, dx::size * 42), width - 24), row,
                          *source->model->asset, effective);
  auto result = dialog.run();
  if (!result || std::ranges::equal(*result, effective, detail::same_vrm1_constraint)) return;
  document.edit_scene("Edit VRM node constraints",
      [object = active.id, entries = std::move(*result)](Scene &scene, const auto &stop) {
        detail::replace_vrm1_constraints(scene, object, entries, stop);
      }, draft.source);
}
}
