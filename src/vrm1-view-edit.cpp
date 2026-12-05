// SPDX-License-Identifier: GPL-3.0-or-later
#include "vrm1-view-edit.hpp"
#include "dome/scene.hpp"
#include "native-read-scope.hpp"
#include "vrm1-metadata.hpp"
#include "vrm1-spring-edit.hpp"
#include <algorithm>
#include <set>

namespace dome::detail {
namespace {
using J = nlohmann::json;
using Model = std::shared_ptr<const CreatorSourceModel>;
constexpr size_t metadata_limit = 16 * 1024 * 1024;
constexpr std::array annotation_types{"", "auto", "both", "thirdPersonOnly", "firstPersonOnly"};

const J &original(const Model &model) {
  if (!model || !model->asset || !model->asset->vrm1_view ||
      model->asset->avatar_version != ImportedAvatarVersion::Vrm1)
    throw std::invalid_argument("First-person and look-at edits require an original VRM 1.0 instance");
  return *model->asset->vrm1_view;
}

std::shared_ptr<const Vrm1ViewEdit> prepare(const Model &model, const J &value,
    const std::function<bool()> &cancelled) {
  if (value == original(model)) return {};
  validate_vrm1_view(value, model->asset->nodes, cancelled);
  const auto bytes = value.dump().size();
  if (bytes > metadata_limit) throw std::length_error("VRM view settings exceed metadata budget");
  return std::make_shared<const Vrm1ViewEdit>(Vrm1ViewEdit{model, value, bytes});
}

void check_budget(size_t &total, const Vrm1ViewEdit &edit) {
  if (edit.metadata_bytes > metadata_limit - total)
    throw std::length_error("VRM view settings exceed the scene metadata budget");
  total += edit.metadata_bytes;
}
}

Vrm1FirstPerson vrm1_first_person(const J &view, uint32_t node) {
  const auto first = view.find("firstPerson");
  if (first == view.end() || !first->contains("meshAnnotations")) return Vrm1FirstPerson::Inherit;
  for (const auto &row : first->at("meshAnnotations")) {
    if (row.at("node") != node) continue;
    const auto type = row.at("type").get<std::string>();
    const auto found = std::ranges::find(annotation_types, type);
    if (found != annotation_types.end()) return Vrm1FirstPerson(found - annotation_types.begin());
  }
  return Vrm1FirstPerson::Inherit;
}

void set_vrm1_first_person(J &view, uint32_t node, Vrm1FirstPerson mode) {
  if (mode == Vrm1FirstPerson::Inherit && !view.contains("firstPerson")) return;
  auto &group = view["firstPerson"];
  if (mode == Vrm1FirstPerson::Inherit && !group.contains("meshAnnotations")) return;
  auto &annotations = group["meshAnnotations"];
  if (annotations.is_null()) annotations = J::array();
  const auto first = std::ranges::find_if(annotations, [&](const J &row) { return row.at("node") == node; });
  if (mode == Vrm1FirstPerson::Inherit) {
    auto kept = J::array();
    for (auto &row : annotations)
      if (row.at("node") != node) kept.push_back(std::move(row));
    if (kept.empty()) {
      group.erase("meshAnnotations");
      if (group.empty()) view.erase("firstPerson");
    } else annotations = std::move(kept);
  } else if (first != annotations.end()) {
    (*first)["type"] = annotation_types.at(size_t(mode));
  } else {
    annotations.push_back({{"node", node}, {"type", annotation_types.at(size_t(mode))}});
  }
}

const J &effective_vrm1_view(const SceneGroup &group, const Model &model) {
  if (!group.vrm1_view) return original(model);
  if (group.vrm1_view->model != model)
    throw std::invalid_argument("VRM view settings belong to a different source instance");
  return group.vrm1_view->settings;
}

void replace_vrm1_view(Scene &scene, uint64_t object, const J &settings,
                       const std::function<bool()> &cancelled) {
  const auto instance = vrm1_spring_edit_instance(scene, scene.object(object));
  auto edit = prepare(instance ? vrm1_source_instance_model(scene, instance) : nullptr, settings, cancelled);
  size_t total = edit ? edit->metadata_bytes : 0;
  for (const auto &other : scene.groups())
    if (other.id != instance && other.vrm1_view) check_budget(total, *other.vrm1_view);
  if (cancelled && cancelled()) throw std::runtime_error("VRM view authoring cancelled");
  scene.group(instance).vrm1_view = std::move(edit);
}

void validate_vrm1_view_edits(const Scene &scene) {
  size_t bytes = 0;
  for (const auto &group : scene.groups())
    if (const auto &edit = group.vrm1_view) {
      if (edit->model != vrm1_source_instance_model(scene, group.id) || !edit->model->asset->vrm1_view)
        throw std::invalid_argument("VRM view edit lost its original instance authority");
      check_budget(bytes, *edit);
    }
}

void prune_vrm1_view_edits(Scene &scene) {
  for (const auto &group : scene.groups())
    if (group.vrm1_view && !vrm1_source_instance_model(scene, group.id))
      scene.group(group.id).vrm1_view.reset();
}

J encode_vrm1_view_edits(const Scene &scene, J payload) {
  auto records = J::array();
  for (const auto &group : scene.groups())
    if (group.vrm1_view)
      records.push_back({{"group", group.id}, {"settings", group.vrm1_view->settings}});
  if (records.empty()) return payload;
  return {{"format", "dome-sculpt"}, {"version", vrm1_view_scene_version},
          {"view_edits", std::move(records)}, {"payload", std::move(payload)}};
}

void decode_vrm1_view_edits(Scene &scene, const J &records) {
  if (!records.is_array() || records.empty() || records.size() > scene.groups().size())
    throw std::invalid_argument("VRM view edits need one record per imported instance");
  std::set<uint64_t> seen;
  size_t bytes = 0;
  const auto cancelled = [] { NativeReadScope::check(); return false; };
  for (const auto &record : records) {
    NativeReadScope::check();
    if (!record.is_object() || record.size() != 2 || !record.at("group").is_number_unsigned() ||
        !record.at("settings").is_object())
      throw std::invalid_argument("Invalid native VRM view edit");
    const auto id = record.at("group").get<uint64_t>();
    if (!seen.insert(id).second) throw std::invalid_argument("Duplicate native VRM view edit");
    auto edit = prepare(vrm1_source_instance_model(scene, id), record.at("settings"), cancelled);
    if (!edit) throw std::invalid_argument("Native view edit duplicates original settings");
    check_budget(bytes, *edit);
    scene.group(id).vrm1_view = std::move(edit);
  }
}

void overlay_vrm1_view(J &source, const Vrm1ViewEdit &edit) {
  auto &avatar = source.at("extensions").at("VRMC_vrm");
  for (const char *name : vrm1_view_fields)
    if (edit.settings.contains(name)) avatar[name] = edit.settings.at(name);
    else avatar.erase(name);
}
}
