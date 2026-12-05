// SPDX-License-Identifier: GPL-3.0-or-later
#include "vrm1-spring-settings.hpp"
#include "dome/import.hpp"
#include <algorithm>
#include <cmath>
#include <nlohmann/json.hpp>

namespace dome::detail {
namespace {
using Json = nlohmann::json;
constexpr std::array<SpringField, 7> joint_fields{{
    {"Hit radius (m)", "hitRadius", .005, 0, 0}, {"Stiffness", "stiffness", .1, 1, 0},
    {"Drag", "dragForce", .05, .5, 0, 1}, {"Gravity power", "gravityPower", .05, 0, 0},
    {"Gravity X", "gravityDir", .1, 0, -1e20, 1e20, 0},
    {"Gravity Y", "gravityDir", .1, -1, -1e20, 1e20, 1},
    {"Gravity Z", "gravityDir", .1, 0, -1e20, 1e20, 2},
}};
constexpr std::array<SpringField, 7> collider_fields{{
    {"Offset X (m)", "offset", .005, 0, -1e20, 1e20, 0},
    {"Offset Y (m)", "offset", .005, 0, -1e20, 1e20, 1},
    {"Offset Z (m)", "offset", .005, 0, -1e20, 1e20, 2}, {"Radius (m)", "radius", .005, 0, 0},
    {"Tail X (m)", "tail", .005, 0, -1e20, 1e20, 0},
    {"Tail Y (m)", "tail", .005, 0, -1e20, 1e20, 1},
    {"Tail Z (m)", "tail", .005, 0, -1e20, 1e20, 2},
}};
constexpr double capsule_tail_length = .07;

std::string node_label(const ImportedAsset &asset, size_t index) {
  const auto &name = asset.nodes.at(index).name;
  return name.empty() ? "Node " + std::to_string(index) : name + " [" + std::to_string(index) + "]";
}
}

std::vector<SpringTarget> vrm_spring_targets(const Json &extension, const ImportedAsset &asset) {
  std::vector<SpringTarget> out;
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

std::span<const SpringField> vrm_spring_fields(bool collider, bool capsule) {
  if (collider) return std::span(collider_fields).first(capsule ? collider_fields.size() : 4);
  return joint_fields;
}
const Json &vrm_spring_entry(const Json &extension, const SpringTarget &target) {
  if (target.chain) return extension.at("springs").at(*target.chain).at("joints").at(target.index);
  return extension.at("colliders").at(target.index).at("shape");
}
Json &vrm_spring_entry(Json &extension, const SpringTarget &target) {
  if (target.chain) return extension.at("springs").at(*target.chain).at("joints").at(target.index);
  return extension.at("colliders").at(target.index).at("shape");
}
const char *vrm_collider_shape_key(bool capsule) { return capsule ? "capsule" : "sphere"; }

double vrm_spring_field_value(const Json &data, const SpringField &field) {
  const auto found = data.find(field.key);
  if (found == data.end()) return field.fallback;
  return (field.component < 0 ? *found : found->at(field.component)).get<double>();
}
void set_vrm_spring_field(Json &data, const SpringField &field, double value) {
  if (!std::isfinite(value) || value < field.minimum || value > field.maximum)
    throw std::invalid_argument(std::string("Invalid value for ") + field.label);
  if (value == vrm_spring_field_value(data, field)) return;
  if (field.component < 0) data[field.key] = value;
  else {
    if (!data.contains(field.key)) data[field.key] = Json::array({0, -1, 0});
    data[field.key][field.component] = value;
  }
}
void set_vrm_collider_shape(Json &shape, bool capsule) {
  const auto from = vrm_collider_shape_key(!capsule);
  if (!shape.contains(from)) return;
  auto parameters = std::move(shape.at(from));
  shape.erase(from);
  if (capsule) {
    auto tail = parameters.at("offset");
    tail[1] = tail.at(1).get<double>() + capsule_tail_length;
    parameters["tail"] = std::move(tail);
  } else parameters.erase("tail");
  shape[vrm_collider_shape_key(capsule)] = std::move(parameters);
}

bool SpringTargetEdit::empty() const {
  return !capsule && std::ranges::none_of(values, [](const auto &v) { return v.has_value(); });
}
bool VrmSpringSettingsView::capsule() const {
  const auto edit = changes.find(target);
  if (edit != changes.end() && edit->second.capsule) return *edit->second.capsule;
  return selection().collider() && vrm_spring_entry(*original, selection()).contains("capsule");
}
std::span<const SpringField> VrmSpringSettingsView::fields() const {
  return vrm_spring_fields(selection().collider(), capsule());
}
double VrmSpringSettingsView::default_value(size_t index) const {
  const auto &entry = vrm_spring_entry(*original, selection());
  const auto &field_info = fields()[index];
  if (!selection().collider()) return vrm_spring_field_value(entry, field_info);
  if (index >= 4 && !entry.contains("capsule"))
    return value(index - 4) + (index == 5 ? capsule_tail_length : 0.);
  return vrm_spring_field_value(entry.at(vrm_collider_shape_key(entry.contains("capsule"))), field_info);
}
double VrmSpringSettingsView::value(size_t index) const {
  const auto edit = changes.find(target);
  if (edit != changes.end() && edit->second.values.at(index)) return *edit->second.values.at(index);
  return default_value(index);
}
void VrmSpringSettingsView::adjust(bool increase) {
  const auto &info = fields()[field];
  const double step = info.step * (fine ? .1 : 1.);
  const double current = value(field);
  const double updated = std::clamp(current + (increase ? step : -step), info.minimum, info.maximum);
  if (updated == current) return;
  const double original_value = default_value(field);
  auto &edit = changes[target];
  if (std::abs(original_value - updated) <= step * 1e-8) edit.values.at(field).reset();
  else edit.values.at(field) = updated;
  if (edit.empty()) changes.erase(target);
}
void VrmSpringSettingsView::toggle_shape() {
  if (!selection().collider()) return;
  const bool next = !capsule();
  const bool source_capsule = vrm_spring_entry(*original, selection()).contains("capsule");
  auto &edit = changes[target];
  edit.capsule = next == source_capsule ? std::nullopt : std::optional(next);
  if (!next) {
    for (size_t i = 4; i < edit.values.size(); ++i) edit.values[i].reset();
    field = std::min(field, size_t(3));
  }
  if (edit.empty()) changes.erase(target);
}
Json VrmSpringSettingsView::applied(const std::function<bool()> &cancelled) const {
  auto result = *original;
  for (const auto &[index, edit] : changes) {
    if (cancelled && cancelled()) throw std::runtime_error("VRM spring edit cancelled");
    const auto &target = catalog->at(index);
    auto &entry = vrm_spring_entry(result, target);
    if (!target.collider()) {
      for (size_t i = 0; i < edit.values.size(); ++i)
        if (edit.values[i]) set_vrm_spring_field(entry, joint_fields[i], *edit.values[i]);
      continue;
    }
    auto &current = entry.at(vrm_collider_shape_key(entry.contains("capsule")));
    for (size_t i = 0; i < 4; ++i)
      if (edit.values[i]) set_vrm_spring_field(current, collider_fields[i], *edit.values[i]);
    if (edit.capsule) set_vrm_collider_shape(entry, *edit.capsule);
    if (entry.contains("capsule"))
      for (size_t i = 4; i < edit.values.size(); ++i)
        if (edit.values[i]) set_vrm_spring_field(entry.at("capsule"), collider_fields[i], *edit.values[i]);
  }
  return result;
}
}
