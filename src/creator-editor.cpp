// SPDX-License-Identifier: GPL-3.0-or-later
#include "creator-editor.hpp"
#include "appearance.h"
#include "ui-conventions.hpp"
#include <FL/Fl_Button.H>
#include <FL/Fl_Check_Button.H>
#include <FL/Fl_Choice.H>
#include <FL/Fl_Input.H>
#include <FL/Fl_Scroll.H>
#include <FL/Fl_Value_Input.H>
#include <FL/fl_ask.H>
namespace dome {
void create_humanoid_dialog(Document &document) {
  auto draft = document.draft_scene();
  auto controls = humanoid_baseline_defaults("vroid-beta-female");
  std::string initial_name = "Humanoid";
  auto selected_group = draft.scene.active().group;
  for (auto &g : draft.scene.group_path(selected_group))
    if (g.humanoid && g.humanoid->baseline != "makehuman-hm08") { controls = *g.humanoid; initial_name = g.name + " copy"; }
  int row = std::max(28, dx::size + 12), width = std::max(600, dx::size * 38);
  int sx, sy, sw, sh; Fl::screen_work_area(sx, sy, sw, sh);
  width = std::min(width, sw - 40);
  int height = std::min(row * 24, sh - 60), label = width / 2;
  DomeDialog window(width, height, "Create humanoid");
  Fl_Scroll scroll(0, 0, width, height - row * 2);
  Fl_Group content(0, 0, width - 24, row * 34);
  content.resizable(nullptr);
  int y = row;
  Fl_Input name(label, y, width - label - 40, row - 4, "Name");
  name.value(initial_name.c_str()); y += row;
  Fl_Choice baseline(label, y, width - label - 40, row - 4, "VRoid base");
  baseline.add("Female (CC0)"); baseline.add("Male (CC0)");
  baseline.value(controls.baseline == "vroid-beta-male" ? 1 : 0);
  y += row;
  Fl_Choice profile(label, y, width - label - 40, row - 4, "Style preset");
  for (const auto *label : humanoid_preset_labels) profile.add(label);
  profile.value(0);
  y += row;
  struct Binding { Fl_Value_Input *input; float *value; };
  std::vector<Binding> bindings;
  for (const auto &field : humanoid_fields) {
    auto *input = new Fl_Value_Input(label, y, width - label - 40, row - 4, field.label);
    auto &value = field.value(controls);
    input->bounds(field.minimum, field.maximum);
    input->step(field.step);
    input->value(value);
    bindings.push_back({input, &value});
    y += row;
  }
  Fl_Check_Button keep(20, y, width - 50, row, "Keep existing objects");
  keep.value(1); y += row;
  content.size(width - 24, y + row);
  content.end(); scroll.end();
  Fl_Button cancel(width / 2 - 150, height - row * 2 + 8, 140, row, "Cancel"),
      create(width / 2 + 10, height - row * 2 + 8, 140, row, "Create");
  struct Context {
    Fl_Window *window;
    Fl_Input *name;
    HumanoidControls *controls;
    std::vector<Binding> *bindings;
    Fl_Choice *baseline;
    bool accepted = false;
  } context{&window, &name, &controls, &bindings, &baseline};
  profile.callback([](Fl_Widget *w, void *data) {
    auto &c = *static_cast<Context *>(data);
    auto preset = static_cast<Fl_Choice *>(w)->value();
    *c.controls = humanoid_preset(HumanoidPreset(preset), vroid_baselines[c.baseline->value()]);
    for (auto &binding : *c.bindings) binding.input->value(*binding.value);
  }, &context);
  baseline.callback([](Fl_Widget *w, void *data) {
    auto &c = *static_cast<Context *>(data);
    *c.controls = humanoid_baseline_defaults(vroid_baselines[static_cast<Fl_Choice *>(w)->value()]);
    for (auto &binding : *c.bindings) binding.input->value(*binding.value);
  }, &context);
  cancel.callback([](Fl_Widget *w, void *) { w->window()->hide(); });
  create.callback([](Fl_Widget *, void *data) {
    auto &c = *static_cast<Context *>(data);
    try {
      for (auto &binding : *c.bindings) *binding.value = float(binding.input->value());
      c.controls->validate();
      std::string name = c.name->value();
      if (name.empty() || name.size() > 128) throw std::invalid_argument("Name must contain 1 to 128 bytes");
      c.accepted = true; c.window->hide();
    } catch (const std::exception &e) { fl_alert("%s", e.what()); }
  }, &context);
  window.end(); window.set_modal(); dx::style(&window); window.show();
  while (window.shown()) Fl::wait();
  if (!context.accepted) return;
  document.create_avatar(std::move(controls), name.value(), keep.value(), draft.source);
}
} // namespace dome
