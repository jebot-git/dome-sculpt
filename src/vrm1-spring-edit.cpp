// SPDX-License-Identifier: GPL-3.0-or-later
#include "vrm1-spring-edit.hpp"
#include "vrm1-constraint-edit.hpp"
#include "vrm1-view-edit.hpp"
#include "source-rest-graph.hpp"
#include "vrm1-metadata.hpp"
#include "vrm-spring-data.hpp"
#include "native-read-scope.hpp"
#include <set>

namespace dome::detail {
namespace {
using J = nlohmann::json;
constexpr size_t metadata_limit = 16 * 1024 * 1024;
using Model = std::shared_ptr<const CreatorSourceModel>;
}

Model vrm1_source_instance_model(const Scene &scene, uint64_t instance) {
  Model model;
  for (const auto &group : scene.groups()) {
    const auto &node = group.source_placement;
    if (!node || node->source_instance != instance) continue;
    const auto path = scene.group_path(group.id);
    const auto root = std::ranges::find(path, instance, &SceneGroup::id);
    if (root == path.end() || root->source_placement || root + 1 == path.end()) continue;
    int parent = -1;
    const auto genuine = std::all_of(root + 1, path.end(), [&](const SceneGroup &part) {
      const auto &placement = part.source_placement;
      if (!placement || placement->model != node->model || placement->source_instance != instance ||
          node->model->asset->nodes.at(placement->source_node).parent != parent) return false;
      parent = int(placement->source_node);
      return true;
    });
    if (!genuine) continue;
    if (model && model != node->model)
      throw std::invalid_argument("VRM edit has ambiguous source membership");
    model = node->model;
  }
  return model;
}

namespace {
std::shared_ptr<const Vrm1SpringEdit> prepare(const Model &model, const J &extension,
                                             const std::function<bool()> &cancelled) {
  if (!model || model->asset->avatar_version != ImportedAvatarVersion::Vrm1)
    throw std::invalid_argument("VRM spring edit requires an original VRM 1.0 instance");
  if (extension.is_null()) return {};
  const auto original = model->asset->vrm_spring_bone;
  if (original && original->vrm1_source && extension == *original->vrm1_source) return {};
  if (!original && extension.is_object() && extension.size() == 1 &&
      extension.contains("specVersion") && extension.at("specVersion") == "1.0") return {};
  const auto compiled = compile_vrm1_springs(extension, model->asset->nodes, cancelled);
  const auto bytes = extension.dump().size();
  if (bytes > metadata_limit)
    throw std::length_error("VRM spring edit exceeds the source metadata size limit");
  return std::make_shared<const Vrm1SpringEdit>(Vrm1SpringEdit{model, compiled, bytes});
}
}

uint64_t vrm1_spring_edit_instance(const Scene &scene, const SculptObject &object) {
  if (!object.visible || object.locked) return 0;
  const auto source = source_rest_identity(scene, object);
  if (!source || source->model->asset->avatar_version != ImportedAvatarVersion::Vrm1) return 0;
  const auto path = scene.group_path(object.group);
  return std::ranges::find(path, source->source_instance, &SceneGroup::id) == path.end()
      ? 0 : source->source_instance;
}

std::shared_ptr<const ImportedVrmSpringBone> effective_vrm_springs(const SceneGroup &group,
    const Model &model) {
  if (!group.vrm1_springs) return model->asset->vrm_spring_bone;
  if (group.vrm1_springs->model != model)
    throw std::invalid_argument("VRM spring edit belongs to a different source instance");
  return group.vrm1_springs->springs;
}

bool can_edit_vrm1_springs(const Scene &scene, const SculptObject &object) {
  const auto id = vrm1_spring_edit_instance(scene, object);
  if (!id) return false;
  const auto source = source_rest_identity(scene, object);
  const auto &group = scene.group(id);
  const auto springs = effective_vrm_springs(group, source->model);
  return group.vrm1_springs || (springs && (!springs->colliders.empty() ||
      std::ranges::any_of(springs->chains, [](const auto &chain) { return !chain.segments.empty(); })));
}

void replace_vrm1_springs(Scene &scene, uint64_t object_id, const J &extension,
                          const std::function<bool()> &cancelled) {
  const auto id = vrm1_spring_edit_instance(scene, scene.object(object_id));
  if (!id) throw std::invalid_argument("Select an editable original VRM 1.0 mesh");
  const auto model = vrm1_source_instance_model(scene, id);
  auto edit = prepare(model, extension, cancelled);
  size_t bytes = edit ? edit->metadata_bytes : 0;
  for (const auto &group : scene.groups())
    if (group.id != id && group.vrm1_springs) {
      if (group.vrm1_springs->metadata_bytes > metadata_limit - bytes)
        throw std::length_error("VRM spring edits exceed the scene metadata budget");
      bytes += group.vrm1_springs->metadata_bytes;
    }
  if (cancelled && cancelled()) throw std::runtime_error("VRM spring edit cancelled");
  scene.group(id).vrm1_springs = std::move(edit);
}

void validate_vrm1_spring_edits(const Scene &scene) {
  size_t bytes = 0;
  for (const auto &group : scene.groups())
    if (const auto &edit = group.vrm1_springs) {
      if (edit->model != vrm1_source_instance_model(scene, group.id) || !edit->springs || !edit->springs->vrm1_source)
        throw std::invalid_argument("VRM spring edit lost its original instance authority");
      if (edit->metadata_bytes > metadata_limit - bytes)
        throw std::length_error("VRM spring edits exceed the scene metadata budget");
      bytes += edit->metadata_bytes;
    }
}

void prune_vrm1_spring_edits(Scene &scene) {
  for (const auto &group : scene.groups())
    if (group.vrm1_springs && !vrm1_source_instance_model(scene, group.id))
      scene.group(group.id).vrm1_springs.reset();
}

J encode_vrm1_spring_edits(const Scene &scene, J payload) {
  J records = J::array();
  for (const auto &group : scene.groups())
    if (const auto &edit = group.vrm1_springs) {
      const auto &extension = *edit->springs->vrm1_source;
      records.push_back({{"group", group.id}, {"extension", extension}});
    }
  if (records.empty()) return payload;
  return {{"format", "dome-sculpt"}, {"version", vrm1_spring_scene_version},
          {"spring_edits", std::move(records)}, {"payload", std::move(payload)}};
}
const J &scene_without_vrm1_edit_envelope(const J &scene) {
  const auto &view = scene.at("version") == vrm1_view_scene_version ? scene.at("payload") : scene;
  const auto &constraints = view.at("version") == vrm1_constraint_scene_version ? view.at("payload") : view;
  return constraints.at("version") == vrm1_spring_scene_version ? constraints.at("payload") : constraints;
}

void decode_vrm1_spring_edits(Scene &scene, const J &records) {
  if (!records.is_array() || records.empty() || records.size() > scene.groups().size())
    throw std::invalid_argument("Scene spring edits need one record per imported instance");
  size_t bytes = 0;
  std::set<uint64_t> seen;
  for (const auto &record : records) {
    NativeReadScope::check();
    if (!record.is_object() || record.size() != 2 || !record.at("group").is_number_unsigned() ||
        !record.at("extension").is_object())
      throw std::invalid_argument("Invalid native spring edit");
    const auto id = record.at("group").get<uint64_t>();
    if (!seen.insert(id).second) throw std::invalid_argument("Duplicate native spring edit");
    const auto &extension = record.at("extension");
    auto edit = prepare(vrm1_source_instance_model(scene, id), extension, [] {
      NativeReadScope::check();
      return false;
    });
    if (!edit) throw std::invalid_argument("Native spring edit duplicates its original settings");
    if (edit->metadata_bytes > metadata_limit - bytes)
      throw std::length_error("VRM spring edits exceed the scene metadata budget");
    bytes += edit->metadata_bytes;
    scene.group(id).vrm1_springs = std::move(edit);
  }
}

const SceneGroup *vrm1_export_source_instance(
    const ObjectSurface &part, const CreatorAppearance &appearance) {
  for (auto at = part.groups.rbegin(); at != part.groups.rend(); ++at) {
    const auto &node = at->source_placement;
    if (!node || node->source_node != uint32_t(appearance.source_node) ||
        node->model->asset != appearance.asset || node->model->original_bytes != appearance.original_bytes)
      continue;
    const auto group = std::ranges::find(part.groups, node->source_instance, &SceneGroup::id);
    return group != part.groups.end() ? &*group : nullptr;
  }
  return nullptr;
}

std::shared_ptr<const ImportedVrmSpringBone> vrm1_export_spring_edit(
    const ObjectSurface &part, const CreatorAppearance &appearance) {
  const auto *group = vrm1_export_source_instance(part, appearance);
  if (!group || !group->vrm1_springs) return {};
  const auto &edit = *group->vrm1_springs;
  if (edit.model->asset != appearance.asset || edit.model->original_bytes != appearance.original_bytes)
    throw std::invalid_argument("VRM spring edit belongs to a different source instance");
  return edit.springs;
}
}
