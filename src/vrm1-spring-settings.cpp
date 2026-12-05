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
constexpr std::array<SpringField, 7> legacy_group_fields{{
    {"Hit radius (m)", "hitRadius", .005, 0, 0}, {"Stiffness", "stiffiness", .1, 1, 0},
    {"Drag", "dragForce", .05, .4, 0, 1}, {"Gravity power", "gravityPower", .05, 0, 0},
    {"Gravity X", "gravityDir", .1, 0, -1e20, 1e20, 0, true},
    {"Gravity Y", "gravityDir", .1, -1, -1e20, 1e20, 1, true},
    {"Gravity Z", "gravityDir", .1, 0, -1e20, 1e20, 2, true},
}};
// Present offsets in the editor's coordinate system and keep the original Unity Z in the file.
constexpr std::array<SpringField, 4> legacy_collider_fields{{
    {"Offset X (m)", "offset", .005, 0, -1e20, 1e20, 0, true},
    {"Offset Y (m)", "offset", .005, 0, -1e20, 1e20, 1, true},
    {"Offset Z (m)", "offset", .005, 0, -1e20, 1e20, 2, true, -1},
    {"Radius (m)", "radius", .005, 0, 0},
}};
constexpr std::array component_keys{"x", "y", "z"};
constexpr double capsule_tail_length = .07;

std::string node_label(const ImportedAsset &asset, size_t index) {
  const auto &name = asset.nodes.at(index).name;
  return name.empty() ? "Node " + std::to_string(index) : name + " [" + std::to_string(index) + "]";
}

template<class Value>
Value &spring_entry(Value &extension, const SpringTarget &target) {
  if (target.legacy) {
    if (target.chain) return extension.at("boneGroups").at(*target.chain);
    return extension.at("colliderGroups").at(target.collider_group).at("colliders").at(target.index);
  }
  if (target.chain) return extension.at("springs").at(*target.chain).at("joints").at(target.index);
  return extension.at("colliders").at(target.index).at("shape");
}

void legacy_spring_targets(std::vector<SpringTarget> &out, const Json &extension,
                           const ImportedAsset &asset) {
  if (const auto groups = extension.find("boneGroups"); groups != extension.end()) {
    for (size_t i = 0; i < groups->size(); ++i) {
      const auto comment = groups->at(i).value("comment", std::string{});
      auto name = "Bone group " + std::to_string(i + 1);
      if (!comment.empty()) name += " · " + comment;
      out.push_back({i, 0, std::move(name), true});
    }
  }
  if (const auto groups = extension.find("colliderGroups"); groups != extension.end()) {
    for (size_t i = 0; i < groups->size(); ++i) {
      const auto &group = groups->at(i);
      const auto node = node_label(asset, group.at("node").get<size_t>());
      for (size_t j = 0; j < group.at("colliders").size(); ++j)
        out.push_back({{}, j, "Sphere " + std::to_string(i + 1) + "." + std::to_string(j + 1) +
            " · " + node, true, i});
    }
  }
}
}

std::vector<SpringTarget> vrm_spring_targets(const Json &extension, const ImportedAsset &asset,
                                            const VrmSpringEndpoints &endpoints) {
  std::vector<SpringTarget> out;
  const bool legacy = asset.avatar_version == ImportedAvatarVersion::Vrm0;
  if (legacy) legacy_spring_targets(out, extension, asset);
  if (!legacy && extension.contains("springs")) {
    const auto &chains = extension.at("springs");
    for (size_t i = 0; i < chains.size(); ++i) {
      const auto &chain = chains.at(i);
      const auto label = chain.find("name");
      auto name = label != chain.end() && label->is_string() ? label->get<std::string>() : std::string{};
      if (name.empty()) name = "Spring " + std::to_string(i + 1);
      const auto &joints = chain.at("joints");
      const auto terminal = joints.back().at("node").get<uint32_t>();
      const auto count = joints.size() - (endpoints.contains(terminal) ? 0 : 1);
      for (size_t j = 0; j < count; ++j)
        out.push_back({i, j, name + " · " + node_label(asset, joints[j].at("node").get<size_t>())});
    }
  }
  if (!legacy && extension.contains("colliders")) {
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

std::span<const SpringField> vrm_spring_fields(const SpringTarget &target, bool capsule) {
  if (target.legacy) {
    if (target.collider()) return legacy_collider_fields;
    return legacy_group_fields;
  }
  if (target.collider()) return std::span(collider_fields).first(capsule ? collider_fields.size() : 4);
  return joint_fields;
}
const Json &vrm_spring_entry(const Json &extension, const SpringTarget &target) {
  return spring_entry(extension, target);
}
Json &vrm_spring_entry(Json &extension, const SpringTarget &target) {
  return spring_entry(extension, target);
}
const char *vrm_collider_shape_key(bool capsule) { return capsule ? "capsule" : "sphere"; }

double vrm_spring_field_value(const Json &data, const SpringField &field) {
  const auto found = data.find(field.key);
  if (found == data.end()) return field.fallback;
  if (field.named_components)
    return field.sign * found->value(component_keys.at(field.component), 0.);
  return (field.component < 0 ? *found : found->at(field.component)).get<double>();
}
void set_vrm_spring_field(Json &data, const SpringField &field, double value) {
  if (!std::isfinite(value) || value < field.minimum || value > field.maximum)
    throw std::invalid_argument(std::string("Invalid value for ") + field.label);
  if (value == vrm_spring_field_value(data, field)) return;
  if (field.component < 0) data[field.key] = value;
  else if (field.named_components) {
    if (!data.contains(field.key)) {
      data[field.key] = Json::object();
      if (std::string_view(field.key) == "gravityDir") data[field.key]["y"] = -1;
    }
    data[field.key][component_keys.at(field.component)] = field.sign * value;
  }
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
  return selection().shape_editable() && vrm_spring_entry(*original, selection()).contains("capsule");
}
std::span<const SpringField> VrmSpringSettingsView::fields() const {
  return vrm_spring_fields(selection(), capsule());
}
double VrmSpringSettingsView::default_value(size_t index) const {
  const auto &entry = vrm_spring_entry(*original, selection());
  const auto &field_info = fields()[index];
  if (!selection().shape_editable()) return vrm_spring_field_value(entry, field_info);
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
  if (!selection().shape_editable()) return;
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
    if (!target.shape_editable()) {
      const auto fields = vrm_spring_fields(target, false);
      for (size_t i = 0; i < fields.size(); ++i)
        if (edit.values[i]) set_vrm_spring_field(entry, fields[i], *edit.values[i]);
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
