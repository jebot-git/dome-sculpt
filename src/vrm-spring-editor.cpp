// SPDX-License-Identifier: GPL-3.0-or-later
#include "vrm-spring-editor.hpp"
#include "appearance.h"
#include "dome/document.hpp"
#include "dome/import.hpp"
#include "source-rest-graph.hpp"
#include "ui-conventions.hpp"
#include "vrm-spring-data.hpp"
#include "vrm1-spring-edit.hpp"
#include <FL/Fl_Box.H>
#include <FL/Fl_Choice.H>
#include <FL/Fl_Float_Input.H>
#include <charconv>
#include <cmath>
#include <string_view>

namespace dome {
namespace {
using Json = nlohmann::json;
struct Field {
  const char *label;
  const char *key;
  double fallback = 0;
  double minimum = -1e20;
  double maximum = 1e20;
  int component = -1;
};
constexpr std::array<Field, 7> joint_fields{{
    {"Hit radius (m)", "hitRadius", 0, 0}, {"Stiffness", "stiffness", 1, 0},
    {"Drag", "dragForce", .5, 0, 1}, {"Gravity power", "gravityPower", 0, 0},
    {"Gravity X", "gravityDir", 0, -1e20, 1e20, 0},
    {"Gravity Y", "gravityDir", -1, -1e20, 1e20, 1},
    {"Gravity Z", "gravityDir", 0, -1e20, 1e20, 2},
}};
constexpr std::array<Field, 7> collider_fields{{
    {"Offset X (m)", "offset", 0, -1e20, 1e20, 0},
    {"Offset Y (m)", "offset", 0, -1e20, 1e20, 1},
    {"Offset Z (m)", "offset", 0, -1e20, 1e20, 2}, {"Radius (m)", "radius", 0, 0},
    {"Tail X (m)", "tail", 0, -1e20, 1e20, 0},
    {"Tail Y (m)", "tail", 0, -1e20, 1e20, 1},
    {"Tail Z (m)", "tail", 0, -1e20, 1e20, 2},
}};
struct Target {
  std::optional<size_t> chain;
  size_t index;
  std::string label;
};

std::string node_label(const ImportedAsset &asset, size_t index) {
  const auto &name = asset.nodes.at(index).name;
  return name.empty() ? "Node " + std::to_string(index) : name + " [" + std::to_string(index) + "]";
}
std::vector<Target> targets(const Json &extension, const ImportedAsset &asset) {
  std::vector<Target> out;
  if (extension.contains("springs")) {
    const auto &chains = extension.at("springs");
    for (size_t i = 0; i < chains.size(); ++i) {
      const auto &chain = chains.at(i);
      const auto label = chain.find("name");
      auto name = label != chain.end() && label->is_string() ? label->get<std::string>() : std::string{};
      if (name.empty()) name = "Spring " + std::to_string(i + 1);
      const auto &joints = chain.at("joints");
      for (size_t j = 0; j + 1 < joints.size(); ++j)
        out.push_back({i, j, name + " · " + node_label(asset, joints[j].at("node").get<size_t>())});
    }
  }
  if (extension.contains("colliders")) {
    const auto &colliders = extension.at("colliders");
    for (size_t i = 0; i < colliders.size(); ++i)
      out.push_back({{}, i, "Collider " + std::to_string(i + 1) + " · " +
          node_label(asset, colliders[i].at("node").get<size_t>())});
  }
  for (auto &entry : out)
    for (auto &ch : entry.label)
      if (ch == '\n' || ch == '\r' || ch == '\t') ch = ' ';
  return out;
}

double field_value(const Json &data, const Field &field) {
  const auto found = data.find(field.key);
  if (found == data.end()) return field.fallback;
  return (field.component < 0 ? *found : found->at(field.component)).get<double>();
}

class SpringDialog : public DomeDialog {
public:
  SpringDialog(int width, int row, Json extension, const ImportedAsset &asset, bool edited)
      : DomeDialog(width, row * 9 + 12, "VRM spring settings"), draft(std::move(extension)),
        targets_(targets(draft, asset)), target_(16, row, width - 32, std::max(16, row - dx::size - 7), "Joint or collider"),
        shape_(16, row * 2, width - 32, target_.h(), "Collider shape"),
        error_(16, row * 7 + 4, width - 32, row - 6),
        restore_(16, row * 8 + 4, (width - 56) / 3, row - 4, "Restore original"),
        cancel_(28 + (width - 56) / 3, row * 8 + 4, (width - 56) / 3, row - 4, "Cancel"),
        apply_(width - 16 - (width - 56) / 3, row * 8 + 4, (width - 56) / 3, row - 4, "Apply") {
    target_.align(FL_ALIGN_TOP_LEFT);
    shape_.align(FL_ALIGN_TOP_LEFT);
    shape_.add("Sphere");
    shape_.add("Capsule");
    for (size_t i = 0; i < inputs_.size(); ++i) {
      const int column_width = (width - 44) / 2;
      inputs_[i] = std::make_unique<Fl_Float_Input>(16 + int(i % 2) * (column_width + 12),
          row * (3 + int(i / 2)), column_width, target_.h());
      inputs_[i]->align(FL_ALIGN_TOP_LEFT);
    }
    error_.align(FL_ALIGN_LEFT | FL_ALIGN_INSIDE | FL_ALIGN_WRAP);
    if (!edited) restore_.deactivate();
    std::vector<Fl_Menu_Item> entries(targets_.size() + 1);
    for (size_t i = 0; i < targets_.size(); ++i) entries[i].label(targets_[i].label.c_str());
    target_.copy(entries.data());
    target_.callback([](Fl_Widget *, void *data) { static_cast<SpringDialog *>(data)->choose_target(); }, this);
    shape_.callback([](Fl_Widget *, void *data) { static_cast<SpringDialog *>(data)->choose_shape(); }, this);
    cancel_.callback([](Fl_Widget *, void *data) { static_cast<SpringDialog *>(data)->hide(); }, this);
    restore_.callback([](Fl_Widget *, void *data) {
      auto &self = *static_cast<SpringDialog *>(data);
      self.draft = nullptr;
      self.accepted = true;
      self.hide();
    }, this);
    apply_.callback([](Fl_Widget *, void *data) {
      auto &self = *static_cast<SpringDialog *>(data);
      if (self.store()) {
        self.accepted = true;
        self.hide();
      }
    }, this);
    end();
    set_modal();
    if (targets_.empty()) {
      target_.deactivate();
      apply_.deactivate();
      shape_.hide();
      for (auto &input : inputs_) input->hide();
      error_.label("This avatar has no spring joints or colliders to tune.");
    } else {
      target_.value(0);
      load();
    }
  }
  void run() {
    dx::style(this);
    show();
    cancel_.take_focus();
    while (shown()) Fl::wait();
  }
  Json draft;
  bool accepted = false;

private:
  Json &entry() {
    const auto &target = targets_.at(active_);
    if (target.chain) return draft.at("springs").at(*target.chain).at("joints").at(target.index);
    return draft.at("colliders").at(target.index).at("shape");
  }
  const char *shape_key() const { return capsule_ ? "capsule" : "sphere"; }
  bool collider() const { return !targets_[active_].chain; }
  size_t field_count() const { return collider() && !capsule_ ? 4 : inputs_.size(); }

  void load() {
    auto &data = entry();
    capsule_ = collider() && data.contains("capsule");
    if (collider()) {
      shape_.show();
      shape_.value(capsule_ ? 1 : 0);
    } else shape_.hide();
    const auto &values = collider() ? data.at(shape_key()) : data;
    const auto &fields = collider() ? collider_fields : joint_fields;
    for (size_t i = 0; i < inputs_.size(); ++i) {
      auto &input = *inputs_[i];
      if (i >= field_count()) {
        input.hide();
        continue;
      }
      input.label(fields[i].label);
      char buf[64];
      const auto value = field_value(values, fields[i]);
      const auto narrowed = float(value);
      const auto result = double(narrowed) == value ? std::to_chars(buf, std::end(buf), narrowed)
                                                   : std::to_chars(buf, std::end(buf), value);
      displayed_[i].assign(buf, result.ptr);
      input.value(displayed_[i].c_str());
      input.show();
    }
    error_.label("");
    redraw();
  }

  bool store() {
    const auto &fields = collider() ? collider_fields : joint_fields;
    std::array<double, 7> values{};
    for (size_t i = 0; i < field_count(); ++i) {
      const auto &field = fields[i];
      auto &input = *inputs_[i];
      std::string_view text(input.value(), input.size());
      if (text == displayed_[i]) continue;
      if (text.starts_with('+')) text.remove_prefix(1);
      const auto parsed = std::from_chars(text.data(), text.data() + text.size(), values[i]);
      if (parsed.ec != std::errc{} || parsed.ptr != text.data() + text.size() ||
          !std::isfinite(values[i]) || values[i] < field.minimum || values[i] > field.maximum) {
        error_.copy_label((std::string("Enter a valid ") + field.label + ".").c_str());
        input.take_focus();
        redraw();
        return false;
      }
    }
    auto &data = collider() ? entry().at(shape_key()) : entry();
    for (size_t i = 0; i < field_count(); ++i) {
      const auto &field = fields[i];
      if (inputs_[i]->value() == displayed_[i] || values[i] == field_value(data, field)) continue;
      if (field.component < 0) data[field.key] = values[i];
      else {
        if (!data.contains(field.key)) data[field.key] = Json::array({0, -1, 0});
        data[field.key][field.component] = values[i];
      }
    }
    error_.label("");
    redraw();
    return true;
  }

  void choose_target() {
    const int next = target_.value();
    if (next < 0 || !store()) {
      target_.value(int(active_));
      return;
    }
    active_ = size_t(next);
    load();
  }
  void choose_shape() {
    const bool capsule = shape_.value() == 1;
    if (capsule == capsule_) return;
    if (!store()) {
      shape_.value(capsule_ ? 1 : 0);
      return;
    }
    auto &shape = entry();
    auto parameters = std::move(shape.at(shape_key()));
    shape.erase(shape_key());
    if (capsule) {
      auto tail = parameters.at("offset");
      tail[1] = tail.at(1).get<double>() + .07;
      parameters["tail"] = std::move(tail);
    } else parameters.erase("tail");
    shape[capsule ? "capsule" : "sphere"] = std::move(parameters);
    load();
  }

  std::vector<Target> targets_;
  size_t active_ = 0;
  bool capsule_ = false;
  Fl_Choice target_, shape_;
  Fl_Box error_;
  Fl_Button restore_, cancel_, apply_;
  std::array<std::unique_ptr<Fl_Float_Input>, 7> inputs_;
  std::array<std::string, 7> displayed_;
};

struct SpringEditSource {
  AssetSource expected;
  std::shared_ptr<const ImportedAsset> asset;
  Json metadata;
  bool edited;
};

SpringEditSource spring_edit_source(Document &doc) {
  const auto draft = doc.draft_scene();
  const auto &object = draft.scene.active();
  const auto id = detail::vrm1_spring_edit_instance(draft.scene, object);
  const auto source = detail::source_rest_identity(draft.scene, object);
  if (!id || !source) throw std::logic_error("The selected VRM source changed");
  const auto &group = draft.scene.group(id);
  const auto settings = detail::effective_vrm_springs(group, source->model);
  return {draft.source, source->model->asset,
          settings && settings->vrm1_source ? *settings->vrm1_source : Json{{"specVersion", "1.0"}},
          bool(group.vrm1_springs)};
}

void apply_spring_edit(Document &doc, const SpringEditSource &source, const char *label, Json settings) {
  if (source.metadata == settings) return;
  doc.edit_scene(label, [object = source.expected.object, settings = std::move(settings)](Scene &scene, const auto &stop) {
    detail::replace_vrm1_springs(scene, object, settings, stop);
  }, source.expected);
}
}

void edit_vrm_springs_dialog(Document &doc) {
  if (!doc.frame().state->can_edit_vrm1_springs)
    throw std::logic_error("Select an editable VRM 1.0 avatar and stop spring preview");
  const auto source = spring_edit_source(doc);
  int x, y, width, height;
  Fl::screen_work_area(x, y, width, height);
  const int row = std::min(std::max(40, dx::size * 2 + 12), std::max(28, (height - 36) / 9));
  SpringDialog dialog(std::min(std::max(590, dx::size * 35), width - 24), row,
                      source.metadata, *source.asset, source.edited);
  dialog.run();
  if (dialog.accepted)
    apply_spring_edit(doc, source, dialog.draft.is_null() ? "Restore VRM springs" : "Edit VRM springs",
                      std::move(dialog.draft));
}

void edit_vrm_spring_structure_dialog(Document &doc) {
  if (!doc.frame().state->can_edit_vrm1_spring_structure)
    throw std::logic_error("Select an editable VRM 1.0 avatar and stop spring preview");
  const auto source = spring_edit_source(doc);
  if (auto work = detail::vrm_spring_structure_dialog(source.metadata, *source.asset))
    apply_spring_edit(doc, source, "Edit VRM spring structure", std::move(*work));
}
}
