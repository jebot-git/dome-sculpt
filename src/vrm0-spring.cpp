// SPDX-License-Identifier: GPL-3.0-or-later
#include "vrm0-spring.hpp"
#include "vrm1-spring-structure.hpp"
#include <nlohmann/json.hpp>

namespace dome::detail {
namespace {
Vec3 components(const nlohmann::json &value) {
  return {value.value("x", 0.f), value.value("y", 0.f), value.value("z", 0.f)};
}
bool visit_group(const nlohmann::json &group, size_t group_id,
                 std::span<const ImportedNode> nodes, std::vector<int> &owners,
                 std::vector<uint32_t> &pending, const auto &tick, const auto &visit) {
  const auto &roots = vrm_spring_items(group, "bones");
  for (auto root = roots.rbegin(); root != roots.rend(); ++root)
    pending.push_back(root->get<uint32_t>());
  bool overlaps = false;
  while (!pending.empty()) {
    tick();
    const auto node = pending.back();
    pending.pop_back();
    auto &owner = owners.at(node);
    if (owner >= 0) {
      overlaps |= owner != int(group_id);
      continue;
    }
    owner = int(group_id);
    visit(node);
    const auto &children = nodes[node].children;
    pending.insert(pending.end(), children.rbegin(), children.rend());
  }
  return overlaps;
}
}

std::vector<int> vrm0_spring_leaf_owners(const nlohmann::json &spring, std::span<const ImportedNode> nodes) {
  std::vector<int> owners(nodes.size(), -1);
  std::vector<uint32_t> pending;
  const auto &groups = vrm_spring_items(spring, "boneGroups");
  for (size_t group = 0; group < groups.size(); ++group)
    visit_group(groups[group], group, nodes, owners, pending, [] {}, [](uint32_t) {});
  for (size_t i = 0; i < nodes.size(); ++i)
    if (!nodes[i].children.empty()) owners[i] = -1;
  return owners;
}

std::shared_ptr<const ImportedVrmSpringBone> compile_vrm0_springs(
    nlohmann::json spring, std::span<const ImportedNode> nodes, const ImportLimits &limits,
    bool *overlapping_groups, const VrmSpringEndpoints &endpoints) {
  if (overlapping_groups) *overlapping_groups = false;
  auto result = std::make_shared<ImportedVrmSpringBone>();
  size_t work = 0;
  const auto tick = [&] {
    if (++work > limits.max_metadata_visits)
      throw std::length_error("VRM0 spring metadata work budget exceeded");
    if ((work & 255) == 1 && limits.cancelled && limits.cancelled())
      throw std::runtime_error("VRM0 spring metadata compilation cancelled");
  };
  if (spring.contains("colliderGroups")) {
    for (const auto &group : spring.at("colliderGroups")) {
      tick();
      const auto node = group.at("node").get<uint32_t>();
      std::vector<uint32_t> members;
      for (const auto &sphere : group.at("colliders")) {
        tick();
        Vec3 offset = sphere.contains("offset") ? components(sphere.at("offset")) : Vec3{};
        // Legacy local collider offsets use the Unity Z convention.
        offset.z = -offset.z;
        members.push_back(uint32_t(result->colliders.size()));
        result->colliders.push_back({node, offset, {}, sphere.value("radius", 0.f)});
      }
      result->collider_groups.push_back(std::move(members));
    }
  }
  std::vector<int> owners(nodes.size(), -1);
  std::vector<uint32_t> pending;
  std::map<uint32_t, uint32_t> endpoint_ids;
  uint32_t next = uint32_t(nodes.size());
  for (const auto &[parent, translation] : endpoints) {
    if (parent >= nodes.size() || !nodes[parent].children.empty() || !valid_vrm_spring_endpoint(translation))
      throw std::invalid_argument("A legacy spring endpoint needs an original leaf and a nonzero finite offset");
    endpoint_ids.emplace(parent, next++);
  }
  bool overlaps = false;
  const auto &groups = vrm_spring_items(spring, "boneGroups");
  for (size_t group_id = 0; group_id < groups.size(); ++group_id) {
    tick();
    const auto &record = groups[group_id];
    if (!record.contains("bones") || record["bones"].empty()) continue;
    ImportedVrmSpringChain chain;
    const int center = record.value("center", -1);
    if (center >= 0) chain.center = uint32_t(center);
    if (record.contains("colliderGroups"))
      chain.collider_groups = record.at("colliderGroups").get<std::vector<uint32_t>>();
    ImportedVrmSpringJoint props{};
    props.hit_radius = record.value("hitRadius", 0.f);
    props.stiffness = record.value("stiffiness", 1.f);
    props.gravity_power = record.value("gravityPower", 0.f);
    props.drag = record.value("dragForce", .4f);
    if (record.contains("gravityDir")) props.gravity = components(record.at("gravityDir"));
    overlaps |= visit_group(record, group_id, nodes, owners, pending, tick, [&](uint32_t node) {
      const auto &children = nodes[node].children;
      props.node = node;
      if (const auto end = endpoint_ids.find(node); end != endpoint_ids.end()) {
        chain.segments.push_back({props, end->second});
        // The added leaf uses VRM0's implicit tail, just like a fresh import
        // of the emitted glTF node.
        props.node = end->second;
        chain.segments.push_back({props, std::nullopt});
      } else chain.segments.push_back({props, children.empty() ? std::nullopt : std::optional(children.front())});
    });
    if (!chain.segments.empty()) result->chains.push_back(std::move(chain));
  }
  if (limits.cancelled && limits.cancelled())
    throw std::runtime_error("VRM0 spring metadata compilation cancelled");
  for (const auto &[parent, translation] : endpoints) {
    (void)translation;
    if (owners[parent] < 0) throw std::invalid_argument("A legacy spring endpoint needs a simulated leaf");
  }
  if (overlapping_groups) *overlapping_groups = overlaps;
  result->source = std::make_shared<const nlohmann::json>(std::move(spring));
  return result;
}
}
