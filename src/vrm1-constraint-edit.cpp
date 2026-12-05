// SPDX-License-Identifier: GPL-3.0-or-later
#include "vrm1-constraint-edit.hpp"
#include "dome/scene.hpp"
#include "native-read-scope.hpp"
#include "vrm1-metadata.hpp"
#include "vrm1-spring-edit.hpp"
#include <algorithm>
#include <cmath>
#include <set>

namespace dome::detail {
namespace {
using J = nlohmann::json;
using Kind = ImportedVrmConstraint::Kind;
using Model = std::shared_ptr<const CreatorSourceModel>;
constexpr auto extension_name = "VRMC_node_constraint";
constexpr size_t metadata_limit = 16 * 1024 * 1024;

void check_stop(const std::function<bool()> &cancelled) {
  if (cancelled && cancelled()) throw std::runtime_error("VRM constraint editing cancelled");
}

const J *constraint_at(const J &node) {
  const auto extensions = node.find("extensions");
  if (extensions == node.end()) return nullptr;
  const auto entry = extensions->find(extension_name);
  return entry == extensions->end() ? nullptr : &*entry;
}

void write_changes(J &source, const J &changes, const std::function<bool()> &cancelled) {
  auto &nodes = source.at("nodes");
  size_t next = 0;
  for (const auto &record : changes) {
    check_stop(cancelled);
    if (!record.is_array() || record.size() != 2 || !record[0].is_number_unsigned() ||
        (!record[1].is_null() && !record[1].is_object()))
      throw std::invalid_argument("Invalid native VRM constraint edit");
    const auto node_id = record[0].get<uint64_t>();
    if (node_id >= nodes.size() || node_id < next)
      throw std::invalid_argument("Native VRM constraint nodes must be unique, ordered original nodes");
    next = size_t(node_id) + 1;
    auto &node = nodes[node_id];
    const auto original = constraint_at(node);
    if ((!original && record[1].is_null()) || (original && *original == record[1]))
      throw std::invalid_argument("Native VRM constraint edit duplicates the source");
    if (record[1].is_null()) {
      auto &extensions = node.at("extensions");
      extensions.erase(extension_name);
      if (extensions.empty()) node.erase("extensions");
    } else {
      node["extensions"][extension_name] = record[1];
    }
  }
  const bool has_constraints = std::ranges::any_of(nodes, [](const auto &node) {return constraint_at(node);});
  auto update_declaration = [&](const char *key, bool add) {
    auto list = source.find(key);
    if (list == source.end()) {
      if (add) source[key] = J::array({extension_name});
      return;
    }
    const auto entry = std::ranges::find(*list, extension_name);
    if (entry == list->end()) {
      if (add) list->push_back(extension_name);
    } else if (!has_constraints) {
      list->erase(entry);
      if (list->empty()) source.erase(key);
    }
  };
  update_declaration("extensionsUsed", has_constraints);
  update_declaration("extensionsRequired", false);
}

std::shared_ptr<const Vrm1ConstraintEdit> prepare(const Model &model, J &source, J changes,
    const std::function<bool()> &cancelled) {
  if (changes.empty()) return {};
  if (!changes.is_array() || changes.size() > model->asset->nodes.size())
    throw std::invalid_argument("VRM constraint edits must address original source nodes");
  write_changes(source, changes, cancelled);
  std::vector<ImportedVrmConstraint> typed;
  validate_vrm1_metadata(source, cancelled, false, &typed);
  const auto size = changes.dump().size();
  if (size > metadata_limit) throw std::length_error("VRM constraint edits exceed metadata budget");
  return std::make_shared<const Vrm1ConstraintEdit>(
      Vrm1ConstraintEdit{model, std::move(typed), std::move(changes), size});
}

J as_extension(const ImportedVrmConstraint &value, const J *original) {
  if (!std::isfinite(value.weight) || value.weight < 0.f || value.weight > 1.f)
    throw std::invalid_argument("Constraint weight must be between zero and one");
  const auto axis = int(value.axis);
  const char *kind = nullptr;
  switch (value.kind) {
    case Kind::Roll:
      if (axis >= 1 && axis <= 3) kind = "roll";
      break;
    case Kind::Aim:
      if (axis && std::abs(axis) <= 3) kind = "aim";
      break;
    case Kind::Rotation:
      if (!axis) kind = "rotation";
      break;
  }
  if (!kind) throw std::invalid_argument("Invalid VRM constraint kind or axis");
  J extension = original ? *original : J{{"specVersion", "1.0"}, {"constraint", J::object()}};
  auto &settings = extension.at("constraint");
  for (const char *previous : {"roll", "aim", "rotation"})
    if (std::string_view(previous) != kind) settings.erase(previous);
  auto &fields = settings[kind];
  fields["source"] = value.source;
  if (!fields.contains("weight") || fields.at("weight").get<float>() != value.weight)
    fields["weight"] = value.weight;
  if (value.kind == Kind::Roll) fields["rollAxis"] = std::string(1, char('X' + axis - 1));
  if (value.kind == Kind::Aim)
    fields["aimAxis"] = std::string(axis < 0 ? "Negative" : "Positive") + char('X' + std::abs(axis) - 1);
  return extension;
}

void check_budget(size_t &total, const Vrm1ConstraintEdit &edit) {
  if (edit.metadata_bytes > metadata_limit - total)
    throw std::length_error("VRM constraint edits exceed the scene metadata budget");
  total += edit.metadata_bytes;
}
}

bool same_vrm1_constraint(const ImportedVrmConstraint &a, const ImportedVrmConstraint &b) {
  return a.destination == b.destination && a.source == b.source && a.kind == b.kind &&
      a.axis == b.axis && a.weight == b.weight;
}

std::span<const ImportedVrmConstraint> effective_vrm1_constraints(const SceneGroup &group,
                                                                const Model &model) {
  if (!group.vrm1_constraints) return model->asset->vrm_constraints;
  if (group.vrm1_constraints->model != model)
    throw std::invalid_argument("VRM constraints belong to a different source instance");
  return group.vrm1_constraints->constraints;
}

void replace_vrm1_constraints(Scene &scene, uint64_t object,
    std::span<const ImportedVrmConstraint> constraints, const std::function<bool()> &cancelled) {
  const auto instance = vrm1_spring_edit_instance(scene, scene.object(object));
  const auto model = instance ? vrm1_source_instance_model(scene, instance) : nullptr;
  if (!model) throw std::invalid_argument("Select an editable original VRM 1.0 mesh");
  const auto &original = model->asset->vrm_constraints;
  std::vector<const ImportedVrmConstraint *> requested(model->asset->nodes.size());
  for (const auto &entry : constraints) {
    check_stop(cancelled);
    if (entry.destination >= requested.size() || requested[entry.destination])
      throw std::invalid_argument("Each original destination can have one VRM constraint");
    requested[entry.destination] = &entry;
  }
  auto &group = scene.group(instance);
  if (std::ranges::equal(constraints, original, same_vrm1_constraint)) {
    check_stop(cancelled);
    group.vrm1_constraints.reset();
    return;
  }
  auto source = read_vrm1_source_json(*model->original_bytes, cancelled);
  auto changes = J::array();
  auto previous = original.begin();
  for (size_t idx = 0; idx < requested.size(); ++idx) {
    check_stop(cancelled);
    const auto *replacement = requested[idx];
    const bool present = previous != original.end() && previous->destination == idx;
    if (replacement && (!present || !same_vrm1_constraint(*replacement, *previous)))
      changes.push_back(J::array({idx, as_extension(*replacement, constraint_at(source.at("nodes").at(idx)))}));
    else if (!replacement && present)
      changes.push_back(J::array({idx, nullptr}));
    if (present) ++previous;
  }
  auto edit = prepare(model, source, std::move(changes), cancelled);
  size_t total = edit ? edit->metadata_bytes : 0;
  for (const auto &other : scene.groups())
    if (other.id != instance && other.vrm1_constraints) check_budget(total, *other.vrm1_constraints);
  check_stop(cancelled);
  group.vrm1_constraints = std::move(edit);
}

void validate_vrm1_constraint_edits(const Scene &scene) {
  size_t bytes = 0;
  for (const auto &group : scene.groups())
    if (const auto &edit = group.vrm1_constraints) {
      if (edit->model != vrm1_source_instance_model(scene, group.id) || edit->changes.empty())
        throw std::invalid_argument("VRM constraint edit lost its original instance authority");
      check_budget(bytes, *edit);
    }
}

void prune_vrm1_constraint_edits(Scene &scene) {
  for (const auto &group : scene.groups())
    if (group.vrm1_constraints && !vrm1_source_instance_model(scene, group.id))
      scene.group(group.id).vrm1_constraints.reset();
}

J encode_vrm1_constraint_edits(const Scene &scene, J payload) {
  auto records = J::array();
  for (const auto &group : scene.groups())
    if (group.vrm1_constraints)
      records.push_back({{"group", group.id}, {"changes", group.vrm1_constraints->changes}});
  if (records.empty()) return payload;
  return {{"format", "dome-sculpt"}, {"version", vrm1_constraint_scene_version},
          {"constraint_edits", std::move(records)}, {"payload", std::move(payload)}};
}

void decode_vrm1_constraint_edits(Scene &scene, const J &records) {
  if (!records.is_array() || records.empty() || records.size() > scene.groups().size())
    throw std::invalid_argument("Scene constraint edits need one record per imported instance");
  std::set<uint64_t> seen;
  size_t bytes = 0;
  auto cancelled = [] { NativeReadScope::check(); return false; };
  for (const auto &record : records) {
    NativeReadScope::check();
    if (!record.is_object() || record.size() != 2 || !record.at("group").is_number_unsigned() ||
        !record.at("changes").is_array() || record.at("changes").empty())
      throw std::invalid_argument("Invalid native VRM constraint edit");
    const auto id = record.at("group").get<uint64_t>();
    const auto model = vrm1_source_instance_model(scene, id);
    if (!seen.insert(id).second || !model || model->asset->avatar_version != ImportedAvatarVersion::Vrm1)
      throw std::invalid_argument("VRM constraint edit needs distinct original VRM 1.0 instances");
    auto source = read_vrm1_source_json(*model->original_bytes, cancelled);
    auto edit = prepare(model, source, record.at("changes"), cancelled);
    check_budget(bytes, *edit);
    scene.group(id).vrm1_constraints = std::move(edit);
  }
}

void overlay_vrm1_constraints(J &source, const Vrm1ConstraintEdit &edit,
                              const std::function<bool()> &cancelled) {
  write_changes(source, edit.changes, cancelled);
}
}
