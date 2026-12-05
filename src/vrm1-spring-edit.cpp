// SPDX-License-Identifier: GPL-3.0-or-later
#include "vrm1-spring-edit.hpp"
#include "vrm1-constraint-edit.hpp"
#include "vrm1-view-edit.hpp"
#include "source-rest-graph.hpp"
#include "vrm0-spring.hpp"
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

Model vrm_source_instance_model(const Scene &scene, uint64_t instance) {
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
std::shared_ptr<const VrmSpringEdit> prepare(const Model &model, const J &extension,
                                             const std::function<bool()> &cancelled) {
  if (!model || model->asset->avatar_version == ImportedAvatarVersion::None)
    throw std::invalid_argument("VRM spring edit requires an original VRM instance");
  if (cancelled && cancelled()) throw std::runtime_error("VRM spring edit cancelled");
  if (extension.is_null()) return {};
  const auto original = model->asset->vrm_spring_bone;
  const bool legacy = model->asset->avatar_version == ImportedAvatarVersion::Vrm0;
  if (original && original->source && extension == *original->source) return {};
  if (legacy && !original && extension.is_object() && extension.empty()) return {};
  if (!legacy && !original && extension.is_object() && extension.size() == 1 &&
      extension.contains("specVersion") && extension.at("specVersion") == "1.0") return {};
  if (legacy)
    validate_vrm0_spring_metadata(extension, model->asset->nodes.size(), cancelled);
  const auto modern = legacy ? nullptr : compile_vrm1_springs(extension, model->asset->nodes, cancelled);
  const auto bytes = extension.dump().size();
  if (bytes > metadata_limit)
    throw std::length_error("VRM spring edit exceeds the source metadata size limit");
  ImportLimits limits;
  limits.cancelled = cancelled;
  const auto compiled = legacy ? compile_vrm0_springs(extension, model->asset->nodes, limits) : modern;
  return std::make_shared<const VrmSpringEdit>(VrmSpringEdit{model, compiled, bytes});
}

uint64_t spring_edit_instance(const Scene &scene, const SculptObject &object, bool allow_legacy) {
  if (!object.visible || object.locked) return 0;
  const auto source = source_rest_identity(scene, object);
  if (!source) return 0;
  const auto version = source->model->asset->avatar_version;
  if (version != ImportedAvatarVersion::Vrm1 && !(allow_legacy && version == ImportedAvatarVersion::Vrm0))
    return 0;
  const auto path = scene.group_path(object.group);
  return std::ranges::find(path, source->source_instance, &SceneGroup::id) == path.end()
      ? 0 : source->source_instance;
}

void count_edit(size_t &total, const VrmSpringEdit &edit) {
  if (edit.metadata_bytes > metadata_limit - total)
    throw std::length_error("VRM spring edits exceed the scene metadata budget");
  total += edit.metadata_bytes;
}

ImportedAvatarVersion avatar_version(unsigned scene_version) {
  return scene_version == vrm0_spring_scene_version ? ImportedAvatarVersion::Vrm0 : ImportedAvatarVersion::Vrm1;
}
}

uint64_t vrm1_spring_edit_instance(const Scene &scene, const SculptObject &object) {
  return spring_edit_instance(scene, object, false);
}

uint64_t vrm_spring_edit_instance(const Scene &scene, const SculptObject &object) {
  return spring_edit_instance(scene, object, true);
}

std::shared_ptr<const ImportedVrmSpringBone> effective_vrm_springs(const SceneGroup &group,
    const Model &model) {
  if (!group.vrm_springs) return model->asset->vrm_spring_bone;
  if (group.vrm_springs->model != model)
    throw std::invalid_argument("VRM spring edit belongs to a different source instance");
  return group.vrm_springs->springs;
}

bool can_edit_vrm_spring_settings(const Scene &scene, const SculptObject &object) {
  const auto id = vrm_spring_edit_instance(scene, object);
  if (!id) return false;
  const auto source = source_rest_identity(scene, object);
  const auto &group = scene.group(id);
  const auto springs = effective_vrm_springs(group, source->model);
  if (source->model->asset->avatar_version == ImportedAvatarVersion::Vrm0) {
    if (!springs) return false;
    const auto groups = springs->source->find("boneGroups");
    return !springs->colliders.empty() || (groups != springs->source->end() && !groups->empty());
  }
  return group.vrm_springs || (springs && (!springs->colliders.empty() ||
      std::ranges::any_of(springs->chains, [](const auto &chain) { return !chain.segments.empty(); })));
}

void replace_vrm_springs(Scene &scene, uint64_t object_id, const J &extension,
                          const std::function<bool()> &cancelled) {
  const auto id = vrm_spring_edit_instance(scene, scene.object(object_id));
  if (!id) throw std::invalid_argument("Select an editable original VRM mesh");
  const auto model = vrm_source_instance_model(scene, id);
  auto edit = prepare(model, extension, cancelled);
  size_t bytes = edit ? edit->metadata_bytes : 0;
  for (const auto &group : scene.groups())
    if (group.id != id && group.vrm_springs) count_edit(bytes, *group.vrm_springs);
  if (cancelled && cancelled()) throw std::runtime_error("VRM spring edit cancelled");
  scene.group(id).vrm_springs = std::move(edit);
}

void validate_vrm_spring_edits(const Scene &scene) {
  size_t bytes = 0;
  for (const auto &group : scene.groups())
    if (const auto &edit = group.vrm_springs) {
      if (edit->model != vrm_source_instance_model(scene, group.id) || !edit->springs || !edit->springs->source)
        throw std::invalid_argument("VRM spring edit lost its original instance authority");
      count_edit(bytes, *edit);
    }
}

void prune_vrm_spring_edits(Scene &scene) {
  for (const auto &group : scene.groups())
    if (group.vrm_springs && !vrm_source_instance_model(scene, group.id))
      scene.group(group.id).vrm_springs.reset();
}

J encode_vrm_spring_edits(const Scene &scene, J payload, unsigned version) {
  J records = J::array();
  for (const auto &group : scene.groups())
    if (const auto &edit = group.vrm_springs; edit && edit->model->asset->avatar_version == avatar_version(version)) {
      const auto &extension = *edit->springs->source;
      records.push_back({{"group", group.id}, {"extension", extension}});
    }
  if (records.empty()) return payload;
  return {{"format", "dome-sculpt"}, {"version", version},
          {"spring_edits", std::move(records)}, {"payload", std::move(payload)}};
}
const J &scene_without_vrm_edit_envelopes(const J &scene) {
  const auto &legacy = scene.at("version") == vrm0_spring_scene_version ? scene.at("payload") : scene;
  const auto &view = legacy.at("version") == vrm1_view_scene_version ||
      legacy.at("version") == vrm_view_scene_version ? legacy.at("payload") : legacy;
  const auto &constraints = view.at("version") == vrm1_constraint_scene_version ? view.at("payload") : view;
  return constraints.at("version") == vrm1_spring_scene_version ? constraints.at("payload") : constraints;
}

void decode_vrm_spring_edits(Scene &scene, const J &records, unsigned version) {
  if (!records.is_array() || records.empty() || records.size() > scene.groups().size())
    throw std::invalid_argument("Scene spring edits need one record per imported instance");
  size_t bytes = 0;
  for (const auto &group : scene.groups())
    if (group.vrm_springs) count_edit(bytes, *group.vrm_springs);
  std::set<uint64_t> seen;
  for (const auto &record : records) {
    NativeReadScope::check();
    if (!record.is_object() || record.size() != 2 || !record.at("group").is_number_unsigned() ||
        !record.at("extension").is_object())
      throw std::invalid_argument("Invalid native spring edit");
    const auto id = record.at("group").get<uint64_t>();
    if (!seen.insert(id).second) throw std::invalid_argument("Duplicate native spring edit");
    const auto model = vrm_source_instance_model(scene, id);
    if (!model || model->asset->avatar_version != avatar_version(version) || scene.group(id).vrm_springs)
      throw std::invalid_argument("Native spring edit does not match its original VRM version and instance");
    auto edit = prepare(model, record.at("extension"), [] {
      NativeReadScope::check();
      return false;
    });
    if (!edit) throw std::invalid_argument("Native spring edit duplicates its original settings");
    count_edit(bytes, *edit);
    scene.group(id).vrm_springs = std::move(edit);
  }
}

const SceneGroup *vrm_export_source_instance(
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

std::shared_ptr<const ImportedVrmSpringBone> vrm_export_spring_edit(
    const ObjectSurface &part, const CreatorAppearance &appearance) {
  const auto *group = vrm_export_source_instance(part, appearance);
  if (!group || !group->vrm_springs) return {};
  const auto &edit = *group->vrm_springs;
  if (edit.model->asset != appearance.asset || edit.model->original_bytes != appearance.original_bytes)
    throw std::invalid_argument("VRM spring edit belongs to a different source instance");
  return edit.springs;
}
}
