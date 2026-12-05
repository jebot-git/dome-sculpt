// SPDX-License-Identifier: GPL-3.0-or-later
#include "vrm1-spring-structure.hpp"
#include "dome/import.hpp"
#include "affine-matrix.hpp"
#include "vrm0-spring.hpp"
#include <algorithm>
#include <charconv>
#include <cmath>
#include <nlohmann/json.hpp>
#include <ranges>
#include <stdexcept>

namespace dome::detail {
namespace {
using Json = nlohmann::json;

std::string plain_label(std::string text) {
  for (auto &ch : text)
    if (ch == '\n' || ch == '\r' || ch == '\t') ch = ' ';
  return text;
}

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
  if (mapped == *links) return;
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

void compact(Json &extension, VrmSpringRecord type, std::span<const std::optional<size_t>> ids,
             bool legacy = false) {
  const auto key = vrm_spring_table(type, legacy);
  auto records = extension.find(key);
  if (records == extension.end()) return;
  Json remaining = Json::array();
  for (size_t i = 0; i < ids.size(); ++i)
    if (ids[i]) remaining.push_back(std::move((*records)[i]));
  if (remaining.empty()) extension.erase(records);
  else *records = std::move(remaining);
}
}

Json empty_vrm_spring_structure(const ImportedAsset &asset) {
  if (asset.avatar_version == ImportedAvatarVersion::Vrm0) return Json::object();
  return {{"specVersion", "1.0"}};
}

const char *vrm_spring_table(VrmSpringRecord type, bool legacy) {
  switch (type) {
  case VrmSpringRecord::Chain: return legacy ? "boneGroups" : "springs";
  case VrmSpringRecord::Collider: return "colliders";
  case VrmSpringRecord::Group: return "colliderGroups";
  }
  throw std::invalid_argument("Unknown VRM spring table");
}

const Json &vrm_spring_items(const Json &entry, const char *key) {
  static const Json empty = Json::array();
  const auto found = entry.find(key);
  return found == entry.end() ? empty : *found;
}

const Json &vrm_spring_records(const Json &extension, VrmSpringRecord type, bool legacy) {
  return vrm_spring_items(extension, vrm_spring_table(type, legacy));
}

std::string vrm_spring_node_label(const ImportedAsset &asset, size_t node) {
  const auto &name = asset.nodes.at(node).name;
  return name.empty() ? "Node " + std::to_string(node) : plain_label(name) + " [" + std::to_string(node) + "]";
}
std::string vrm_spring_record_name(const Json &record, bool legacy) {
  const auto name = record.find(legacy ? "comment" : "name");
  return name != record.end() && name->is_string() ? name->get<std::string>() : std::string{};
}
std::string vrm_spring_record_label(const Json &extension, const ImportedAsset &asset, VrmSpringRecord kind, size_t index) {
  const bool legacy = asset.avatar_version == ImportedAvatarVersion::Vrm0;
  const auto &entry = vrm_spring_records(extension, kind, legacy).at(index);
  if (kind == VrmSpringRecord::Collider)
    return "Collider " + std::to_string(index + 1) + " · " + vrm_spring_node_label(asset, entry.at("node").get<size_t>());
  if (legacy && kind == VrmSpringRecord::Group)
    return "Group " + std::to_string(index + 1) + " · " + vrm_spring_node_label(asset, entry.at("node").get<size_t>());
  const auto name = plain_label(vrm_spring_record_name(entry, legacy));
  if (legacy && name.empty()) return "Bone group " + std::to_string(index + 1);
  if (name.empty()) return std::string(kind == VrmSpringRecord::Chain ? "Chain " : "Group ") + std::to_string(index + 1);
  return name + " [" + std::to_string(index + 1) + "]";
}
Json vrm_spring_new_collider(size_t node) {
  return {{"node", node}, {"shape", {{"sphere", {{"offset", {0, 0, 0}}, {"radius", .025}}}}}};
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

std::vector<uint8_t> vrm_spring_occupied(const Json &extension, std::span<const ImportedNode> nodes,
                                        std::optional<size_t> omit, bool reserve_centers) {
  std::vector<uint8_t> used(nodes.size());
  const auto &chains = vrm_spring_records(extension, VrmSpringRecord::Chain);
  for (size_t c = 0; c < chains.size(); ++c) {
    if (omit == c) continue;
    const auto &chain = chains.at(c);
    const auto &joints = chain.at("joints");
    const auto head = joints.front().at("node").get<size_t>();
    auto node = joints.back().at("node").get<size_t>();
    if (!vrm_spring_ancestor(nodes, head, node)) throw std::invalid_argument("Spring nodes must share one source path");
    for (;; node = size_t(nodes[node].parent)) {
      used[node] = true;
      if (node == head) break;
    }
    if (reserve_centers && chain.contains("center")) {
      for (auto center = chain.at("center").get<int>(); center >= 0; center = nodes[size_t(center)].parent)
        used.at(size_t(center)) = true;
    }
  }
  return used;
}

bool vrm_spring_path_free(std::span<const ImportedNode> nodes, std::span<const uint8_t> occupied,
                          size_t head, size_t tail) {
  if (occupied.size() != nodes.size() || !vrm_spring_ancestor(nodes, head, tail)) return false;
  for (size_t node = tail;; node = size_t(nodes[node].parent)) {
    if (occupied[node]) return false;
    if (node == head) return true;
  }
}

bool vrm_spring_center_allowed(std::span<const ImportedNode> nodes, std::span<const uint8_t> occupied,
                               size_t head, size_t center) {
  if (occupied.size() != nodes.size() || !vrm_spring_ancestor(nodes, center, head)) return false;
  for (auto node = int(center); node >= 0; node = nodes[size_t(node)].parent)
    if (occupied[size_t(node)]) return false;
  return true;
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

void erase_vrm_spring_record(Json &extension, VrmSpringRecord type, size_t index, bool legacy) {
  const auto &records = vrm_spring_records(extension, type, legacy);
  if (index >= records.size()) throw std::out_of_range("Unknown VRM spring record");
  const auto ids = surviving_indices(records, [index](size_t i, const Json &) { return i != index; });
  compact(extension, type, ids, legacy);
  if (type == VrmSpringRecord::Chain) return;

  auto groups = extension.find("colliderGroups");
  auto group_ids = ids;
  if (type == VrmSpringRecord::Collider) {
    if (groups == extension.end()) return;
    for (auto &group : *groups) remap_links(group, "colliders", ids);
    group_ids = surviving_indices(*groups, [](size_t, const Json &group) { return group.contains("colliders"); });
    compact(extension, VrmSpringRecord::Group, group_ids);
  }
  auto chains = extension.find(vrm_spring_table(VrmSpringRecord::Chain, legacy));
  if (chains != extension.end())
    for (auto &chain : *chains) remap_links(chain, "colliderGroups", group_ids);
}

std::vector<uint8_t> vrm0_spring_root_candidates(const Json &extension,
                                                std::span<const ImportedNode> nodes) {
  std::vector<uint8_t> occupied(nodes.size()), blocked_subtree(nodes.size());
  for (const auto &group : vrm_spring_records(extension, VrmSpringRecord::Chain, true))
    for (const auto &root : vrm_spring_items(group, "bones"))
      occupied.at(root.get<size_t>()) = true;

  // A legacy root owns every descendant. Preserve imported overlap ordering
  // while preventing new roots from entering or encompassing an existing branch.
  std::vector<size_t> order;
  order.reserve(nodes.size());
  for (size_t i = 0; i < nodes.size(); ++i)
    if (nodes[i].parent < 0) order.push_back(i);
  for (size_t i = 0; i < order.size(); ++i) {
    const auto id = order[i];
    order.insert(order.end(), nodes[id].children.begin(), nodes[id].children.end());
    blocked_subtree[id] = occupied[id] || nodes[id].mesh >= 0 || !gltf_trs_matrix(nodes[id].local);
    if (nodes[id].parent >= 0) occupied[id] |= occupied[size_t(nodes[id].parent)];
  }
  for (const auto id : std::views::reverse(order))
    if (nodes[id].parent >= 0) blocked_subtree[size_t(nodes[id].parent)] |= blocked_subtree[id];
  for (size_t i = 0; i < nodes.size(); ++i)
    occupied[i] = !occupied[i] && !blocked_subtree[i];
  return occupied;
}

Json vrm0_spring_new_sphere() {
  return {{"offset", {{"x", 0}, {"y", 0}, {"z", 0}}}, {"radius", .025}};
}

std::string vrm0_spring_sphere_label(const Json &sphere, size_t index) {
  char radius[32];
  const auto end = std::to_chars(radius, std::end(radius), sphere.value("radius", 0.),
                                 std::chars_format::general, 5).ptr;
  return "Sphere " + std::to_string(index + 1) + " · " + std::string(radius, end) + " m";
}

void set_vrm0_spring_center(Json &group, size_t node, size_t world) {
  if (node != world) group["center"] = node;
  else if (group.contains("center") && group.at("center") != -1) group["center"] = -1;
}

bool valid_vrm_spring_endpoint(const std::array<float, 3> &value) {
  const auto length = std::hypot(value[0], value[1], value[2]);
  return std::isfinite(length) && length >= .000001f && length <= 1000.f;
}

std::array<float, 3> default_vrm_spring_endpoint(const ImportedAsset &asset, const Json &chain) {
  const auto &joints = chain.at("joints");
  const auto &previous = asset.nodes.at(joints[joints.size() - 2].at("node").get<size_t>()).world;
  const auto &terminal = asset.nodes.at(joints.back().at("node").get<size_t>()).world;
  const auto direction = AffineTransform(terminal).inverse().direction({
      terminal[12] - previous[12], terminal[13] - previous[13], terminal[14] - previous[14]});
  const auto length = std::hypot(direction[0], direction[1], direction[2]);
  if (length <= 1e-10) return {0, .07f, 0};
  return {float(direction[0] * .07 / length), float(direction[1] * .07 / length),
          float(direction[2] * .07 / length)};
}

std::array<float, 3> default_vrm0_spring_endpoint(const ImportedAsset &asset, uint32_t leaf) {
  const auto &node = asset.nodes.at(leaf);
  const auto world = AffineTransform(node.world);
  const auto tip = world.point({});
  const auto previous = node.parent < 0 ? AffineVector{} :
      AffineTransform(asset.nodes.at(size_t(node.parent)).world).point({});
  AffineVector direction{tip[0] - previous[0], tip[1] - previous[1], tip[2] - previous[2]};
  const auto length = std::hypot(direction[0], direction[1], direction[2]);
  if (length <= 1e-10) return {0, .07f, 0};
  for (auto &axis : direction) axis *= .07 / length;
  const auto local = world.inverse().direction(direction);
  return {float(local[0]), float(local[1]), float(local[2])};
}

void prune_vrm_spring_endpoints(VrmSpringEndpoints &endpoints, const Json &extension, const ImportedAsset &asset) {
  if (endpoints.empty()) return;
  if (asset.avatar_version == ImportedAvatarVersion::Vrm0) {
    const auto owners = vrm0_spring_leaf_owners(extension, asset.nodes);
    std::erase_if(endpoints, [&](const auto &entry) {
      return entry.first >= owners.size() || owners[entry.first] < 0;
    });
    return;
  }
  const auto &chains = vrm_spring_records(extension, VrmSpringRecord::Chain);
  VrmSpringEndpoints retained;
  for (const auto &chain : chains) {
    const auto node = chain.at("joints").back().at("node").get<uint32_t>();
    if (const auto at = endpoints.find(node); at != endpoints.end())
      retained.insert(*at);
  }
  endpoints = std::move(retained);
}

std::string vrm_spring_endpoint_name(const ImportedAsset &asset, uint32_t parent) {
  return vrm_spring_node_label(asset, parent) + " spring endpoint";
}
}
