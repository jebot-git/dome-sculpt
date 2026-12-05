// SPDX-License-Identifier: GPL-3.0-or-later
#include "vrm0-spring.hpp"
#include "vrm-spring-data.hpp"
#include <nlohmann/json.hpp>

namespace dome::detail {
namespace {
Vec3 components(const nlohmann::json &value) {
  return {value.value("x", 0.f), value.value("y", 0.f), value.value("z", 0.f)};
}
}

std::shared_ptr<const ImportedVrmSpringBone> compile_vrm0_springs(
    nlohmann::json spring, std::span<const ImportedNode> nodes, const ImportLimits &limits,
    bool *overlapping_groups) {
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
  bool overlaps = false;
  const auto found_groups = spring.find("boneGroups");
  const size_t group_count = found_groups == spring.end() ? 0 : found_groups->size();
  for (size_t group_id = 0; group_id < group_count; ++group_id) {
    tick();
    const auto &record = found_groups->at(group_id);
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
    const auto &roots = record.at("bones");
    for (auto root = roots.rbegin(); root != roots.rend(); ++root)
      pending.push_back(root->get<uint32_t>());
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
      const auto &children = nodes[node].children;
      props.node = node;
      chain.segments.push_back({props, children.empty() ? std::nullopt : std::optional(children.front())});
      pending.insert(pending.end(), children.rbegin(), children.rend());
    }
    if (!chain.segments.empty()) result->chains.push_back(std::move(chain));
  }
  if (limits.cancelled && limits.cancelled())
    throw std::runtime_error("VRM0 spring metadata compilation cancelled");
  if (overlapping_groups) *overlapping_groups = overlaps;
  result->source = std::make_shared<const nlohmann::json>(std::move(spring));
  return result;
}
}
