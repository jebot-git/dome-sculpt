// SPDX-License-Identifier: GPL-3.0-or-later
#include "vrm1-spring-structure.hpp"
#include "dome/import.hpp"
#include <algorithm>
#include <nlohmann/json.hpp>
#include <stdexcept>

namespace dome::detail {
namespace {
using Json = nlohmann::json;

// A deleted record maps to nullopt. Preserve order and every surviving reference.
void remap_links(Json &record, const char *key, std::span<const std::optional<size_t>> ids) {
  auto links = record.find(key);
  if (links == record.end()) return;
  Json mapped = Json::array();
  for (const auto &link : *links) {
    const auto index = link.get<size_t>();
    if (index >= ids.size()) throw std::invalid_argument("Spring reference is outside its table");
    if (ids[index]) mapped.push_back(*ids[index]);
  }
  if (mapped.empty()) record.erase(links);
  else *links = std::move(mapped);
}

std::vector<std::optional<size_t>> surviving_indices(const Json &records, const auto &keep) {
  std::vector<std::optional<size_t>> ids(records.size());
  size_t next = 0;
  for (size_t i = 0; i < records.size(); ++i)
    if (keep(i, records[i])) ids[i] = next++;
  return ids;
}

void compact(Json &extension, VrmSpringRecord type, std::span<const std::optional<size_t>> ids) {
  const auto key = vrm_spring_table(type);
  auto records = extension.find(key);
  if (records == extension.end()) return;
  Json remaining = Json::array();
  for (size_t i = 0; i < ids.size(); ++i)
    if (ids[i]) remaining.push_back(std::move((*records)[i]));
  if (remaining.empty()) extension.erase(records);
  else *records = std::move(remaining);
}
}

const char *vrm_spring_table(VrmSpringRecord type) {
  switch (type) {
  case VrmSpringRecord::Chain: return "springs";
  case VrmSpringRecord::Collider: return "colliders";
  case VrmSpringRecord::Group: return "colliderGroups";
  }
  throw std::invalid_argument("Unknown VRM spring table");
}

const Json &vrm_spring_records(const Json &extension, VrmSpringRecord type) {
  static const Json empty = Json::array();
  const auto found = extension.find(vrm_spring_table(type));
  return found == extension.end() ? empty : *found;
}

bool vrm_spring_ancestor(std::span<const ImportedNode> nodes, size_t ancestor, size_t node) {
  if (ancestor >= nodes.size() || node >= nodes.size()) return false;
  for (size_t depth = 0; depth <= 256; ++depth) {
    if (node == ancestor) return true;
    if (nodes[node].parent < 0) return false;
    node = size_t(nodes[node].parent);
    if (node >= nodes.size()) return false;
  }
  return false;
}

Json vrm_spring_joint_path(std::span<const ImportedNode> nodes, size_t head, size_t tail) {
  if (head == tail || !vrm_spring_ancestor(nodes, head, tail))
    throw std::invalid_argument("Choose a tail descended from the head joint");
  Json joints = Json::array();
  for (size_t node = tail;; node = size_t(nodes[node].parent)) {
    joints.push_back({{"node", node}});
    if (node == head) break;
  }
  std::reverse(joints.begin(), joints.end());
  return joints;
}

std::optional<size_t> vrm_spring_joint_slot(std::span<const ImportedNode> nodes,
                                          const Json &chain, size_t node) {
  if (node >= nodes.size()) return {};
  const auto &joints = chain.at("joints");
  for (size_t i = 0; i < joints.size(); ++i) {
    const auto current = joints[i].at("node").get<size_t>();
    if (node == current) return {};
    if (vrm_spring_ancestor(nodes, node, current)) {
      if (i == 0 && chain.contains("center") &&
          !vrm_spring_ancestor(nodes, chain.at("center").get<size_t>(), node)) return {};
      return i;
    }
    if (!vrm_spring_ancestor(nodes, current, node)) return {};
  }
  return joints.size();
}

void erase_vrm_spring_record(Json &extension, VrmSpringRecord type, size_t index) {
  const auto &records = vrm_spring_records(extension, type);
  if (index >= records.size()) throw std::out_of_range("Unknown VRM spring record");
  const auto ids = surviving_indices(records, [index](size_t i, const Json &) { return i != index; });
  compact(extension, type, ids);
  if (type == VrmSpringRecord::Chain) return;

  auto groups = extension.find("colliderGroups");
  auto group_ids = ids;
  if (type == VrmSpringRecord::Collider) {
    if (groups == extension.end()) return;
    for (auto &group : *groups) remap_links(group, "colliders", ids);
    group_ids = surviving_indices(*groups, [](size_t, const Json &group) { return group.contains("colliders"); });
    compact(extension, VrmSpringRecord::Group, group_ids);
  }
  auto chains = extension.find("springs");
  if (chains != extension.end())
    for (auto &chain : *chains) remap_links(chain, "colliderGroups", group_ids);
}
}
