// SPDX-License-Identifier: GPL-3.0-or-later
#include "vrm1-spring-edit.hpp"
#include "vrm1-constraint-edit.hpp"
#include "vrm1-view-edit.hpp"
#include "vrm-meta-edit.hpp"
#include "source-rest-graph.hpp"
#include "vrm0-spring.hpp"
#include "vrm1-metadata.hpp"
#include "vrm-spring-data.hpp"
#include "vrm1-spring-structure.hpp"
#include "native-read-scope.hpp"
#include <set>

namespace dome::detail {
namespace {
using J = nlohmann::json;
constexpr size_t metadata_limit = 16 * 1024 * 1024;
constexpr size_t endpoint_limit = 256;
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
J encode_endpoints(const VrmSpringEndpoints &endpoints) {
  J records = J::array();
  for (const auto &[parent, translation] : endpoints)
    records.push_back({{"parent", parent}, {"translation", translation}});
  return records;
}

VrmSpringEndpoints decode_endpoints(const J &records) {
  if (!records.is_array() || records.empty() || records.size() > endpoint_limit)
    throw std::invalid_argument("Invalid spring endpoint table size");
  VrmSpringEndpoints endpoints;
  for (const auto &record : records) {
    if (!record.is_object() || record.size() != 2 || !record.at("parent").is_number_unsigned() ||
        record.at("parent").get<uint64_t>() > UINT32_MAX || !record.at("translation").is_array() ||
        record.at("translation").size() != 3 ||
        !std::ranges::all_of(record.at("translation"), [](const auto &axis) { return axis.is_number(); }))
      throw std::invalid_argument("Invalid spring endpoint record");
    const auto offset = record.at("translation").get<std::array<float, 3>>();
    if (!valid_vrm_spring_endpoint(offset) || !endpoints.emplace(record.at("parent").get<uint32_t>(), offset).second)
      throw std::invalid_argument("Invalid or duplicate spring endpoint");
  }
  return endpoints;
}

void check_endpoint_count(size_t count, const VrmSpringEndpoints &endpoints) {
  if (endpoints.size() > endpoint_limit || count > 100000 || endpoints.size() > 100000 - count)
    throw std::length_error("VRM spring endpoint count exceeds the source node budget");
}

void add_endpoints(J &spring, size_t count, const VrmSpringEndpoints &endpoints, const auto &append_node) {
  auto &chains = spring.at("springs");
  if (!chains.is_array() || chains.size() > count)
    throw std::invalid_argument("Spring endpoints need an original joint chain");
  std::map<uint32_t, J *> terminals;
  for (auto &chain : chains) {
    auto &joints = chain.at("joints");
    if (!joints.is_array() || joints.empty())
      throw std::invalid_argument("Spring endpoints need an original terminal joint");
    const auto node = joints.back().at("node").get<uint32_t>();
    if (endpoints.contains(node) && !terminals.emplace(node, &joints).second)
      throw std::invalid_argument("A spring endpoint must belong to one terminal joint");
  }
  size_t id = count;
  for (const auto &[parent, translation] : endpoints) {
    const auto at = terminals.find(parent);
    if (parent >= count || at == terminals.end() || !valid_vrm_spring_endpoint(translation))
      throw std::invalid_argument("A spring endpoint requires a terminal joint and a nonzero finite offset");
    append_node(id, parent, translation);
    at->second->push_back({{"node", id++}});
  }
}

std::shared_ptr<const VrmSpringEdit> prepare(const Model &model, const J &extension,
                                             const VrmSpringEndpoints &endpoints,
                                             const std::function<bool()> &cancelled) {
  if (!model || model->asset->avatar_version == ImportedAvatarVersion::None)
    throw std::invalid_argument("VRM spring edit requires an original VRM instance");
  if (cancelled && cancelled()) throw std::runtime_error("VRM spring edit cancelled");
  if (extension.is_null()) return {};
  const auto original = model->asset->vrm_spring_bone;
  const bool legacy = model->asset->avatar_version == ImportedAvatarVersion::Vrm0;
  if (!endpoints.empty()) check_endpoint_count(model->asset->nodes.size(), endpoints);
  if (endpoints.empty() && original && original->source && extension == *original->source) return {};
  if (legacy && !original && endpoints.empty() && extension.is_object() && extension.empty()) return {};
  if (!legacy && !original && endpoints.empty() && extension.is_object() && extension.size() == 1 &&
      extension.contains("specVersion") && extension.at("specVersion") == "1.0") return {};
  if (legacy)
    validate_vrm0_spring_metadata(extension, model->asset->nodes.size(), cancelled);
  std::shared_ptr<const ImportedVrmSpringBone> compiled;
  if (!legacy && !endpoints.empty()) {
    const auto &nodes = model->asset->nodes;
    // The authored table must independently resolve against the original
    // source. Only the derived terminal references use the added node IDs.
    const auto source = compile_vrm1_springs(extension, nodes, cancelled)->source;
    std::vector<int> endpoint_parents;
    endpoint_parents.reserve(endpoints.size());
    auto expanded = extension;
    add_endpoints(expanded, nodes.size(), endpoints, [&](size_t, uint32_t parent, const auto &) {
      if (cancelled && cancelled()) throw std::runtime_error("VRM spring edit cancelled");
      endpoint_parents.push_back(int(parent));
    });
    auto modern = compile_vrm1_springs(expanded, nodes, cancelled, endpoint_parents);
    modern->source = source;
    compiled = std::move(modern);
  } else if (!legacy) compiled = compile_vrm1_springs(extension, model->asset->nodes, cancelled);
  const auto bytes = extension.dump().size() + (endpoints.empty() ? 0 : encode_endpoints(endpoints).dump().size());
  if (bytes > metadata_limit)
    throw std::length_error("VRM spring edit exceeds the source metadata size limit");
  ImportLimits limits;
  limits.cancelled = cancelled;
  if (legacy) compiled = compile_vrm0_springs(extension, model->asset->nodes, limits, nullptr, endpoints);
  return std::make_shared<const VrmSpringEdit>(VrmSpringEdit{model, compiled, bytes, endpoints});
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
  const auto &edit = scene.group(id).vrm_springs;
  replace_vrm_spring_structure(scene, object_id, extension,
      (edit && !extension.is_null()) ? edit->endpoints : VrmSpringEndpoints{}, cancelled);
}

void replace_vrm_spring_structure(Scene &scene, uint64_t object_id, const J &extension,
    const VrmSpringEndpoints &endpoints, const std::function<bool()> &cancelled) {
  const auto id = vrm_spring_edit_instance(scene, scene.object(object_id));
  if (!id) throw std::invalid_argument("Select an editable original VRM mesh");
  const auto model = vrm_source_instance_model(scene, id);
  auto edit = prepare(model, extension, endpoints, cancelled);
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
  const bool endpoint = version == vrm_spring_endpoint_scene_version;
  for (const auto &group : scene.groups()) {
    const auto &edit = group.vrm_springs;
    if (!edit) continue;
    const bool has_endpoints = !edit->endpoints.empty();
    if (endpoint != has_endpoints ||
        (!endpoint && edit->model->asset->avatar_version != avatar_version(version))) continue;
    const auto &extension = *edit->springs->source;
    records.push_back({{"group", group.id}, {"extension", extension}});
    if (endpoint) records.back()["endpoints"] = encode_endpoints(edit->endpoints);
  }
  if (records.empty()) return payload;
  return {{"format", "dome-sculpt"}, {"version", version},
          {"spring_edits", std::move(records)}, {"payload", std::move(payload)}};
}
const J &scene_without_vrm_edit_envelopes(const J &scene) {
  const auto &version = scene.at("version");
  const auto &meta = (version == vrm1_meta_scene_version || version == vrm_meta_scene_version) ? scene.at("payload") : scene;
  const auto &endpoint = meta.at("version") == vrm_spring_endpoint_scene_version ? meta.at("payload") : meta;
  const auto &legacy = endpoint.at("version") == vrm0_spring_scene_version ? endpoint.at("payload") : endpoint;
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
  const bool endpoint = version == vrm_spring_endpoint_scene_version;
  for (const auto &record : records) {
    NativeReadScope::check();
    if (!record.is_object() || record.size() != (endpoint ? 3u : 2u) || !record.at("group").is_number_unsigned() ||
        !record.at("extension").is_object())
      throw std::invalid_argument("Invalid native spring edit");
    const auto id = record.at("group").get<uint64_t>();
    if (!seen.insert(id).second) throw std::invalid_argument("Duplicate native spring edit");
    const auto model = vrm_source_instance_model(scene, id);
    if (!model || (!endpoint && model->asset->avatar_version != avatar_version(version)) ||
        scene.group(id).vrm_springs)
      throw std::invalid_argument("Native spring edit does not match its original VRM version and instance");
    const auto endpoints = endpoint ? decode_endpoints(record.at("endpoints")) : VrmSpringEndpoints{};
    auto edit = prepare(model, record.at("extension"), endpoints, [] {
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

const VrmSpringEdit *vrm_export_spring_edit(
    const ObjectSurface &part, const CreatorAppearance &appearance) {
  const auto *group = vrm_export_source_instance(part, appearance);
  if (!group || !group->vrm_springs) return {};
  const auto &edit = *group->vrm_springs;
  if (edit.model->asset != appearance.asset || edit.model->original_bytes != appearance.original_bytes)
    throw std::invalid_argument("VRM spring edit belongs to a different source instance");
  return &edit;
}

void overlay_vrm_spring_endpoints(J &document, const VrmSpringEdit &edit) {
  if (edit.endpoints.empty()) return;
  auto &nodes = document.at("nodes");
  const auto append_node = [&](size_t id, uint32_t parent, const auto &translation) {
    nodes.at(parent)["children"].push_back(id);
    nodes.push_back({{"name", vrm_spring_endpoint_name(*edit.model->asset, parent)},
                     {"translation", translation}});
  };
  if (edit.model->asset->avatar_version == ImportedAvatarVersion::Vrm0) {
    for (const auto &[parent, translation] : edit.endpoints) append_node(nodes.size(), parent, translation);
  } else add_endpoints(document.at("extensions").at("VRMC_springBone"), nodes.size(), edit.endpoints, append_node);
}
}
