// SPDX-License-Identifier: GPL-3.0-or-later
#include "vrm1-view-edit.hpp"
#include "dome/scene.hpp"
#include "native-read-scope.hpp"
#include "source-rest-graph.hpp"
#include "vrm0-view.hpp"
#include "vrm-meta-edit.hpp"
#include "vrm1-metadata.hpp"
#include "vrm1-spring-edit.hpp"
#include <algorithm>
#include <set>

namespace dome::detail {
namespace {
using J = nlohmann::json;
using Model = std::shared_ptr<const CreatorSourceModel>;
void validate_creator_camera(const Scene &scene, uint64_t instance, const J &value) {
  if (const auto *creator = vrm_creator_source(scene, instance)) {
    const auto node = value.at("firstPerson").value("firstPersonBone", -1);
    if (node >= 0 && std::ranges::find(creator->source_joint_nodes, uint32_t(node)) == creator->source_joint_nodes.end())
      throw std::invalid_argument("Creator camera requires a source joint");
  }
}
constexpr size_t metadata_limit = 16 * 1024 * 1024;
constexpr std::array annotation_types{"", "auto", "both", "thirdPersonOnly", "firstPersonOnly"};
constexpr std::array legacy_types{"", "Auto", "Both", "ThirdPersonOnly", "FirstPersonOnly"};

const J &original(const Model &model) {
  if (!model || !model->asset || !model->asset->vrm_view)
    throw std::invalid_argument("First-person and look-at edits require an original VRM instance");
  return *model->asset->vrm_view;
}

std::shared_ptr<const VrmViewEdit> prepare(const Model &model, const J &value,
    const std::function<bool()> &cancelled) {
  if (value == original(model)) return {};
  if (model->asset->avatar_version == ImportedAvatarVersion::Vrm0) {
    if (!value.is_object() || value.size() != 1 || !value.contains("firstPerson"))
      throw std::invalid_argument("VRM 0.0 view edits require one first-person block");
    validate_vrm0_first_person(value.at("firstPerson"), model->asset->nodes.size(), model->asset->meshes.size(), cancelled);
    const auto &before = original(model).at("firstPerson");
    for (const auto *key : vrm0_look_at_ranges) {
      const auto &old_curve = before.value(key, J::object()).value("curve", J());
      const auto &curve = value.at("firstPerson").value(key, J::object()).value("curve", J());
      if (curve != old_curve && curve.size() % 4)
        throw std::invalid_argument("VRM 0.0 curve keys require time, value and two tangents");
    }
  } else validate_vrm1_view(value, model->asset->nodes, cancelled);
  const auto bytes = value.dump().size();
  if (bytes > metadata_limit) throw std::length_error("VRM view settings exceed metadata budget");
  return std::make_shared<const VrmViewEdit>(VrmViewEdit{model, value, bytes});
}

void check_budget(size_t &total, const VrmViewEdit &edit) {
  if (edit.metadata_bytes > metadata_limit - total)
    throw std::length_error("VRM view settings exceed the scene metadata budget");
  total += edit.metadata_bytes;
}
Vrm1FirstPerson read_visibility(const J &view, uint32_t index, bool legacy) {
  const auto &types = legacy ? legacy_types : annotation_types;
  const auto *identity = legacy ? "mesh" : "node";
  const auto *type_key = legacy ? "firstPersonFlag" : "type";
  const auto first = view.find("firstPerson");
  if (first == view.end() || !first->contains("meshAnnotations")) return Vrm1FirstPerson::Inherit;
  for (const auto &row : first->at("meshAnnotations")) {
    if (row.at(identity) != index) continue;
    const auto type = row.value(type_key, legacy ? "Auto" : "");
    const auto found = std::ranges::find(types, type);
    if (found != types.end()) return Vrm1FirstPerson(found - types.begin());
  }
  return Vrm1FirstPerson::Inherit;
}

void set_visibility(J &view, uint32_t index, Vrm1FirstPerson mode, bool legacy) {
  const auto &types = legacy ? legacy_types : annotation_types;
  const auto *identity = legacy ? "mesh" : "node";
  const auto *type_key = legacy ? "firstPersonFlag" : "type";
  if (mode == Vrm1FirstPerson::Inherit && !view.contains("firstPerson")) return;
  auto &group = view["firstPerson"];
  if (mode == Vrm1FirstPerson::Inherit && !group.contains("meshAnnotations")) return;
  auto &annotations = group["meshAnnotations"];
  if (annotations.is_null()) annotations = J::array();
  const auto first = std::ranges::find_if(annotations, [&](const J &row) { return row.at(identity) == index; });
  if (mode == Vrm1FirstPerson::Inherit) {
    auto kept = J::array();
    for (auto &row : annotations)
      if (row.at(identity) != index) kept.push_back(std::move(row));
    if (kept.empty()) {
      group.erase("meshAnnotations");
      if (!legacy && group.empty()) view.erase("firstPerson");
    } else annotations = std::move(kept);
  } else if (first != annotations.end()) {
    (*first)[type_key] = types.at(size_t(mode));
  } else {
    annotations.push_back({{identity, index}, {type_key, types.at(size_t(mode))}});
  }
}
}

Vrm1FirstPerson vrm1_first_person(const J &view, uint32_t node) {
  return read_visibility(view, node, false);
}

void set_vrm1_first_person(J &view, uint32_t node, Vrm1FirstPerson mode) {
  set_visibility(view, node, mode, false);
}

uint32_t vrm_view_mesh_key(const ImportedAsset &asset, uint32_t node) {
  if (asset.avatar_version != ImportedAvatarVersion::Vrm0) return node;
  const auto mesh = asset.nodes.at(node).mesh;
  if (mesh < 0) throw std::invalid_argument("The selected source node has no mesh");
  return uint32_t(mesh);
}

std::vector<uint32_t> vrm_view_mesh_nodes(const ImportedAsset &asset) {
  std::vector<uint32_t> nodes;
  std::set<uint32_t> represented;
  for (uint32_t node = 0; node < asset.nodes.size(); ++node)
    if (asset.nodes[node].mesh >= 0 && represented.insert(vrm_view_mesh_key(asset,node)).second)
      nodes.push_back(node);
  return nodes;
}

Vrm1FirstPerson vrm_view_visibility(const J &view, const ImportedAsset &asset, uint32_t node) {
  return read_visibility(view, vrm_view_mesh_key(asset,node), asset.avatar_version == ImportedAvatarVersion::Vrm0);
}

void set_vrm_view_visibility(J &view, const ImportedAsset &asset, uint32_t node, Vrm1FirstPerson mode) {
  set_visibility(view, vrm_view_mesh_key(asset,node), mode, asset.avatar_version == ImportedAvatarVersion::Vrm0);
}

uint64_t vrm_view_edit_instance(const Scene &scene, const SculptObject &object) {
  if (!object.visible || object.locked) return 0;
  const auto source = source_rest_identity(scene, object);
  if (!source && object.appearance && object.appearance->source_node >= 0 && object.mesh_active) {
    const auto *creator = vrm_creator_source(scene, object.group);
    if (creator && creator->asset->vrm_view && object.appearance->asset == creator->asset &&
        object.appearance->original_bytes == creator->original_bytes) return object.group;
  }
  if (!source || !source->model->asset->vrm_view) return 0;
  const auto path = scene.group_path(object.group);
  return std::ranges::find(path, source->source_instance, &SceneGroup::id) == path.end()
      ? 0 : source->source_instance;
}

Model vrm_view_source_model(const Scene &scene, uint64_t instance) {
  if (auto model = vrm_source_instance_model(scene, instance)) return model;
  if (const auto *creator = vrm_creator_source(scene, instance)) {
    const auto &edit = scene.group(instance).vrm_view;
    if (edit && edit->model && edit->model->asset == creator->asset &&
        edit->model->original_bytes == creator->original_bytes) return edit->model;
    return std::make_shared<const CreatorSourceModel>(*creator);
  }
  return {};
}

std::vector<uint32_t> vrm_view_creator_camera_nodes(const Scene &scene, uint64_t instance) {
  const auto *creator = vrm_creator_source(scene, instance);
  if (!creator) return {};
  auto nodes = creator->source_joint_nodes;
  std::ranges::sort(nodes);
  return nodes;
}

const J &effective_vrm_view(const SceneGroup &group, const Model &model) {
  if (!group.vrm_view) return original(model);
  if (group.vrm_view->model != model)
    throw std::invalid_argument("VRM view settings belong to a different source instance");
  return group.vrm_view->settings;
}

void replace_vrm_view(Scene &scene, uint64_t object, const J &settings,
                       const std::function<bool()> &cancelled) {
  const auto instance = vrm_view_edit_instance(scene, scene.object(object));
  auto edit = prepare(instance ? vrm_view_source_model(scene, instance) : nullptr, settings, cancelled);
  if (edit) validate_creator_camera(scene, instance, edit->settings);
  size_t total = edit ? edit->metadata_bytes : 0;
  for (const auto &other : scene.groups())
    if (other.id != instance && other.vrm_view) check_budget(total, *other.vrm_view);
  if (cancelled && cancelled()) throw std::runtime_error("VRM view authoring cancelled");
  scene.group(instance).vrm_view = std::move(edit);
}

void validate_vrm_view_edits(const Scene &scene) {
  size_t bytes = 0;
  for (const auto &group : scene.groups())
    if (const auto &edit = group.vrm_view) {
      if (edit->model != vrm_view_source_model(scene, group.id) || !edit->model->asset->vrm_view)
        throw std::invalid_argument("VRM view edit lost its original instance authority");
      check_budget(bytes, *edit);
    }
}

void prune_vrm_view_edits(Scene &scene) {
  for (const auto &group : scene.groups())
    if (group.vrm_view && group.vrm_view->model != vrm_view_source_model(scene, group.id))
      scene.group(group.id).vrm_view.reset();
}

J encode_vrm_view_edits(const Scene &scene, J payload) {
  auto records = J::array();
  unsigned version = vrm1_view_scene_version;
  for (const auto &group : scene.groups()) if (group.vrm_view) {
    if (group.vrm_view->model->asset->avatar_version == ImportedAvatarVersion::Vrm0) version = vrm_view_scene_version;
    records.push_back({{"group", group.id}, {"settings", group.vrm_view->settings}});
  }
  if (records.empty()) return payload;
  return {{"format", "dome-sculpt"}, {"version", version},
          {"view_edits", std::move(records)}, {"payload", std::move(payload)}};
}

void decode_vrm_view_edits(Scene &scene, const J &records, unsigned version) {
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
    const auto model = vrm_view_source_model(scene, id);
    if (model && model->asset->avatar_version == ImportedAvatarVersion::Vrm0 && version != vrm_view_scene_version)
      throw std::invalid_argument("Legacy view edits need the current VRM view archive");
    auto edit = prepare(model, record.at("settings"), cancelled);
    if (!edit) throw std::invalid_argument("Native view edit duplicates original settings");
    validate_creator_camera(scene, id, edit->settings);
    check_budget(bytes, *edit);
    scene.group(id).vrm_view = std::move(edit);
  }
}

void overlay_vrm_view(J &source, const VrmViewEdit &edit) {
  if (edit.model->asset->avatar_version == ImportedAvatarVersion::Vrm0) {
    source.at("extensions").at("VRM")["firstPerson"] = edit.settings.at("firstPerson");
    return;
  }
  auto &avatar = source.at("extensions").at("VRMC_vrm");
  for (const char *name : vrm1_view_fields)
    if (edit.settings.contains(name)) avatar[name] = edit.settings.at(name);
    else avatar.erase(name);
}
}
