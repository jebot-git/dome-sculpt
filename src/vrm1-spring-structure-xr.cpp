// SPDX-License-Identifier: GPL-3.0-or-later
#include "vrm1-spring-structure-xr.hpp"
#include "dome/import.hpp"
#include "vrm0-spring.hpp"
#include <algorithm>
#include <cstdio>
#include <nlohmann/json.hpp>
#include <numeric>

namespace dome::detail {
namespace {
using Json = nlohmann::json;
using Kind = VrmSpringRecord;
using Op = SpatialCommand;
const char *kind_label(Kind kind) {
  if (kind == Kind::Chain) return "Chains";
  if (kind == Kind::Collider) return "Colliders";
  return "Collider groups";
}
const char *picker_label(SpringPicker picker) {
  switch (picker) {
  case SpringPicker::Head: return "Choose spring head";
  case SpringPicker::Tail: return "Choose spring tail";
  case SpringPicker::NewCollider:
  case SpringPicker::Attachment: return "Choose collider attachment";
  case SpringPicker::FirstMember: return "Choose the first collider";
  case SpringPicker::Center: return "Choose spring center";
  case SpringPicker::Joint: return "Insert a joint";
  case SpringPicker::LegacyRoot: return "Choose a bone root";
  case SpringPicker::LegacyLeaf: return "Choose a spring leaf";
  }
  return "Choose source node";
}
std::string ordinal(size_t index, size_t count) {
  return count ? std::to_string(index + 1) + " / " + std::to_string(count) : "Empty";
}
size_t cycle(size_t index, size_t count, bool next) {
  return (index + (next ? 1 : count - 1)) % count;
}
void append(Json &extension, Kind kind, Json entry, bool legacy) {
  extension[vrm_spring_table(kind, legacy)].push_back(std::move(entry));
}
}

bool VrmSpringStructureView::legacy() const { return asset->avatar_version == ImportedAvatarVersion::Vrm0; }
size_t VrmSpringStructureView::record_count() const { return vrm_spring_records(*draft, kind, legacy()).size(); }
const Json &VrmSpringStructureView::record() const {
  return vrm_spring_records(*draft, kind, legacy()).at(record_index());
}
uint32_t VrmSpringStructureView::terminal() const {
  return record().at("joints").back().at("node").get<uint32_t>();
}
bool VrmSpringStructureView::has_endpoint() const {
  return !legacy() && kind == Kind::Chain && record_count() && endpoints.contains(terminal());
}
Kind VrmSpringStructureView::member_kind() const { return kind == Kind::Chain ? Kind::Group : Kind::Collider; }
const char *VrmSpringStructureView::member_key() const { return kind == Kind::Chain ? "colliderGroups" : "colliders"; }
const char *VrmSpringStructureView::children_key() const {
  if (!legacy()) return "joints";
  return kind == Kind::Chain ? "bones" : "colliders";
}
size_t VrmSpringStructureView::option_count() const {
  if (page == vrm_spring_picker_page) return candidates ? candidates->size() : 0;
  if (page == vrm_spring_joints_page) return vrm_spring_items(record(), children_key()).size();
  if (page == vrm_spring_members_page) return vrm_spring_records(*draft, member_kind()).size();
  return 0;
}
bool VrmSpringStructureView::member_selected() const {
  const auto found = record().find(member_key());
  return found != record().end() && std::ranges::find(*found, Json(option)) != found->end();
}
bool VrmSpringStructureView::enabled(Op command) const {
  if (page == vrm_spring_structure_page) {
    switch (command) {
    case Op::SpringStructurePrevious:
    case Op::SpringStructureNext: return record_count() > 1;
    case Op::SpringStructureChains: return kind != Kind::Chain;
    case Op::SpringStructureColliders: return !legacy() && kind != Kind::Collider;
    case Op::SpringStructureGroups: return kind != Kind::Group;
    case Op::SpringStructureAdd: return legacy() || kind != Kind::Group || !vrm_spring_records(*draft, Kind::Collider).empty();
    case Op::SpringStructureEdit:
    case Op::SpringStructureRemove: return record_count() > 0;
    case Op::SpringStructureLinks: return kind == Kind::Chain && record_count() > 0;
    case Op::SpringStructureCenter: return (kind == Kind::Chain || legacy()) && record_count() > 0;
    case Op::SpringStructureCancel: return true;
    case Op::SpringStructureApply: return changed();
    default: return false;
    }
  }
  switch (command) {
  case Op::SpringStructureBack: return true;
  case Op::SpringStructurePickPrevious:
  case Op::SpringStructurePickNext: return option_count() > 1;
  case Op::SpringStructurePickEarlier: return option > 0;
  case Op::SpringStructurePickLater: return option + 1 < option_count();
  case Op::SpringStructurePickSelect: return page == vrm_spring_picker_page && option_count() > 0;
  case Op::SpringStructureJointInsert: return page == vrm_spring_joints_page;
  case Op::SpringStructureJointRemove: return page == vrm_spring_joints_page && option_count() > (legacy() ? 0u : 2u);
  case Op::SpringEndpointOpen: return page == vrm_spring_joints_page && kind == Kind::Chain && option_count() > 0;
  case Op::SpringEndpointPrevious:
  case Op::SpringEndpointNext:
  case Op::SpringEndpointFine: return page == vrm_spring_endpoint_page;
  case Op::SpringEndpointDecrease: return page == vrm_spring_endpoint_page && endpoint_offset[endpoint_axis] > -1000;
  case Op::SpringEndpointIncrease: return page == vrm_spring_endpoint_page && endpoint_offset[endpoint_axis] < 1000;
  case Op::SpringEndpointRemove: return page == vrm_spring_endpoint_page && endpoints.contains(endpoint_parent);
  case Op::SpringEndpointSet: return page == vrm_spring_endpoint_page && valid_vrm_spring_endpoint(endpoint_offset);
  case Op::SpringStructureMemberToggle:
    return page == vrm_spring_members_page && option_count() > 0 &&
        (kind == Kind::Chain || !member_selected() ||
         std::ranges::any_of(record().at("colliders"), [&](const auto &id) { return id != Json(option); }));
  default: return false;
  }
}

void VrmSpringStructureView::open_picker(SpringPicker mode, int parent) {
  const auto &nodes = asset->nodes;
  auto ids = std::make_shared<std::vector<size_t>>();
  const auto collect_nodes = [&](const auto &predicate) {
    for (size_t i = 0; i < nodes.size(); ++i)
      if (predicate(i)) ids->push_back(i);
  };
  size_t preferred = nodes.size();
  switch (mode) {
  case SpringPicker::LegacyLeaf: {
    const auto owners = vrm0_spring_leaf_owners(*draft, nodes);
    collect_nodes([&](size_t node) { return owners[node] == int(record_index()); });
    break;
  }
  case SpringPicker::LegacyRoot:
  case SpringPicker::Head: {
    if (legacy()) {
      const auto available = vrm0_spring_root_candidates(*draft, nodes);
      collect_nodes([&](size_t node) { return available[node]; });
      break;
    }
    const auto occupied = vrm_spring_occupied(*draft, nodes, {}, true);
    collect_nodes([&](size_t node) {
      return !occupied[node] && std::ranges::any_of(nodes[node].children, [&](auto child) { return !occupied.at(child); });
    });
    break;
  }
  case SpringPicker::Tail: {
    const auto occupied = vrm_spring_occupied(*draft, nodes, {}, true);
    collect_nodes([&](size_t node) {
      return node != pending_head && vrm_spring_path_free(nodes, occupied, pending_head, node);
    });
    break;
  }
  case SpringPicker::Attachment:
    preferred = record().at("node").get<size_t>();
    [[fallthrough]];
  case SpringPicker::NewCollider:
    ids->resize(nodes.size());
    std::iota(ids->begin(), ids->end(), size_t{});
    break;
  case SpringPicker::FirstMember:
    ids->resize(vrm_spring_records(*draft, Kind::Collider).size());
    std::iota(ids->begin(), ids->end(), size_t{});
    break;
  case SpringPicker::Center: {
    ids->push_back(nodes.size()); // World space.
    const auto center = record().value("center", -1);
    if (center >= 0) preferred = size_t(center);
    if (legacy()) {
      collect_nodes([](size_t) { return true; });
      break;
    }
    const auto occupied = vrm_spring_occupied(*draft, nodes, record_index());
    const auto head = record().at("joints").front().at("node").get<size_t>();
    collect_nodes([&](size_t node) { return vrm_spring_center_allowed(nodes, occupied, head, node); });
    break;
  }
  case SpringPicker::Joint: {
    const auto occupied = vrm_spring_occupied(*draft, nodes, record_index(), true);
    const auto &chain = record();
    const auto &joints = chain.at("joints");
    const auto head = joints.front().at("node").get<size_t>();
    const auto tail = joints.back().at("node").get<size_t>();
    collect_nodes([&](size_t node) {
      const auto slot = vrm_spring_joint_slot(nodes, chain, node);
      return slot && vrm_spring_path_free(nodes, occupied,
          *slot == 0 ? node : head, *slot == joints.size() ? node : tail);
    });
    break;
  }
  }
  const auto found = std::ranges::find(*ids, preferred);
  option = found == ids->end() ? 0 : size_t(found - ids->begin());
  candidates = std::move(ids);
  picker = mode;
  picker_parent = parent;
  page = vrm_spring_picker_page;
}

void VrmSpringStructureView::replace(Json result) {
  prune_vrm_spring_endpoints(endpoints, result, *asset);
  draft = result == *original ? original : std::make_shared<const Json>(std::move(result));
}
void VrmSpringStructureView::accept_picker() {
  const auto chosen = candidates->at(option);
  if (picker == SpringPicker::Head && !legacy()) {
    pending_head = chosen;
    open_picker(SpringPicker::Tail, vrm_spring_structure_page);
    return;
  }
  if (picker == SpringPicker::LegacyLeaf) {
    option = 0;
    candidates.reset();
    open_endpoint(uint32_t(chosen));
    return;
  }
  auto result = *draft;
  size_t selected = record_index();
  size_t joint = 0;
  const auto table = vrm_spring_table(kind, legacy());
  switch (picker) {
  case SpringPicker::Head:
    selected = record_count();
    append(result, Kind::Chain, {{"bones", {chosen}}}, true);
    break;
  case SpringPicker::Tail:
    selected = record_count();
    append(result, Kind::Chain, {{"joints", vrm_spring_joint_path(asset->nodes, pending_head, chosen)}}, false);
    break;
  case SpringPicker::NewCollider:
    selected = record_count();
    if (legacy()) append(result, Kind::Group, {{"node", chosen}, {"colliders", {vrm0_spring_new_sphere()}}}, true);
    else append(result, Kind::Collider, vrm_spring_new_collider(chosen), false);
    break;
  case SpringPicker::FirstMember:
    selected = record_count();
    append(result, Kind::Group, {{"colliders", {chosen}}}, false);
    break;
  case SpringPicker::Attachment:
    result.at(table).at(selected)["node"] = chosen;
    break;
  case SpringPicker::Center: {
    auto &chain = result.at(table).at(selected);
    if (legacy()) set_vrm0_spring_center(chain, chosen, asset->nodes.size());
    else if (chosen == asset->nodes.size()) chain.erase("center");
    else chain["center"] = chosen;
    break;
  }
  case SpringPicker::Joint: {
    auto &chain = result.at(table).at(selected);
    const auto slot = vrm_spring_joint_slot(asset->nodes, chain, chosen);
    if (!slot) throw std::invalid_argument("The source joint can no longer be inserted");
    auto &joints = chain.at("joints");
    joints.insert(joints.begin() + std::ptrdiff_t(*slot), Json{{"node", chosen}});
    joint = *slot;
    break;
  }
  case SpringPicker::LegacyRoot: {
    auto &roots = result.at(table).at(selected)["bones"];
    joint = roots.size();
    roots.push_back(chosen);
    break;
  }
  case SpringPicker::LegacyLeaf: break;
  }
  replace(std::move(result));
  records[static_cast<size_t>(kind)] = selected;
  page = picker_parent;
  option = joint;
  candidates.reset();
}

void VrmSpringStructureView::open_endpoint(uint32_t parent) {
  endpoint_parent = parent;
  const auto at = endpoints.find(parent);
  endpoint_offset = at != endpoints.end() ? at->second :
      legacy() ? default_vrm0_spring_endpoint(*asset, parent) : default_vrm_spring_endpoint(*asset, record());
  endpoint_axis = 0;
  endpoint_fine = false;
  page = vrm_spring_endpoint_page;
}

void VrmSpringStructureView::act(Op command) {
  if (!enabled(command)) return;
  notice.clear();
  auto &selected = records[static_cast<size_t>(kind)];
  switch (command) {
  case Op::SpringStructurePrevious:
  case Op::SpringStructureNext:
    selected = cycle(selected, record_count(), command == Op::SpringStructureNext);
    break;
  case Op::SpringStructureChains:
  case Op::SpringStructureColliders:
  case Op::SpringStructureGroups:
    kind = Kind(int(command) - int(Op::SpringStructureChains));
    break;
  case Op::SpringStructureAdd:
    open_picker(kind == Kind::Chain ? SpringPicker::Head :
                (kind == Kind::Collider || legacy()) ? SpringPicker::NewCollider : SpringPicker::FirstMember, page);
    break;
  case Op::SpringStructureEdit:
    if (kind == Kind::Collider) open_picker(SpringPicker::Attachment, page);
    else {
      page = kind == Kind::Chain || legacy() ? vrm_spring_joints_page : vrm_spring_members_page;
      option = 0;
    }
    break;
  case Op::SpringStructureLinks:
    page = vrm_spring_members_page;
    option = 0;
    break;
  case Op::SpringStructureCenter:
    open_picker(kind == Kind::Chain ? SpringPicker::Center : SpringPicker::Attachment, page);
    break;
  case Op::SpringStructureBack:
    if (page == vrm_spring_endpoint_page) page = vrm_spring_joints_page;
    else if (page == vrm_spring_picker_page && picker == SpringPicker::Tail) open_picker(SpringPicker::Head, picker_parent);
    else {
      page = page == vrm_spring_picker_page ? picker_parent : vrm_spring_structure_page;
      option = 0;
      candidates.reset();
    }
    break;
  case Op::SpringStructurePickPrevious:
  case Op::SpringStructurePickNext:
    option = cycle(option, option_count(), command == Op::SpringStructurePickNext);
    break;
  case Op::SpringStructurePickEarlier: option -= std::min(option, size_t(10)); break;
  case Op::SpringStructurePickLater: option = std::min(option + 10, option_count() - 1); break;
  case Op::SpringStructurePickSelect: accept_picker(); break;
  case Op::SpringEndpointOpen:
    if (legacy()) open_picker(SpringPicker::LegacyLeaf, page);
    else open_endpoint(terminal());
    break;
  case Op::SpringEndpointPrevious:
  case Op::SpringEndpointNext:
    endpoint_axis = cycle(endpoint_axis, endpoint_offset.size(), command == Op::SpringEndpointNext);
    break;
  case Op::SpringEndpointDecrease:
  case Op::SpringEndpointIncrease: {
    const auto step = endpoint_fine ? .001f : .01f;
    auto &value = endpoint_offset[endpoint_axis];
    value = std::clamp(value + (command == Op::SpringEndpointIncrease ? step : -step), -1000.f, 1000.f);
    break;
  }
  case Op::SpringEndpointFine: endpoint_fine = !endpoint_fine; break;
  case Op::SpringEndpointRemove:
    endpoints.erase(endpoint_parent);
    page = vrm_spring_joints_page;
    break;
  case Op::SpringEndpointSet:
    endpoints[endpoint_parent] = endpoint_offset;
    page = vrm_spring_joints_page;
    break;
  case Op::SpringStructureJointInsert:
    if (legacy() && kind == Kind::Group) {
      auto result = *draft;
      auto &colliders = result.at("colliderGroups").at(selected).at("colliders");
      option = colliders.size();
      colliders.push_back(vrm0_spring_new_sphere());
      replace(std::move(result));
    } else open_picker(legacy() ? SpringPicker::LegacyRoot : SpringPicker::Joint, page);
    break;
  case Op::SpringStructureJointRemove: {
    auto result = *draft;
    auto &joints = result.at(vrm_spring_table(kind, legacy())).at(selected).at(children_key());
    joints.erase(joints.begin() + std::ptrdiff_t(option));
    option = joints.empty() ? 0 : std::min(option, joints.size() - 1);
    replace(std::move(result));
    break;
  }
  case Op::SpringStructureRemove: {
    auto result = *draft;
    const auto previous_groups = vrm_spring_records(result, Kind::Group).size();
    erase_vrm_spring_record(result, kind, selected, legacy());
    if (kind == Kind::Collider && vrm_spring_records(result, Kind::Group).size() < previous_groups)
      notice = "Removed groups left without colliders";
    replace(std::move(result));
    for (size_t i = 0; i < records.size(); ++i) {
      const auto count = vrm_spring_records(*draft, Kind(i), legacy()).size();
      records[i] = count ? std::min(records[i], count - 1) : 0;
    }
    break;
  }
  case Op::SpringStructureMemberToggle: {
    auto result = *draft;
    auto &entry = result.at(vrm_spring_table(kind, legacy())).at(selected);
    auto &links = entry[member_key()];
    if (member_selected()) {
      const auto end = std::remove(links.begin(), links.end(), Json(option));
      links.erase(end, links.end());
      if (links.empty()) entry.erase(member_key());
    } else links.push_back(option);
    replace(std::move(result));
    break;
  }
  default: break;
  }
}

std::array<std::string, 3> VrmSpringStructureView::display() const {
  if (page == vrm_spring_endpoint_page) {
    char value[48];
    std::snprintf(value, sizeof(value), "Local %c  %.7g m", "XYZ"[endpoint_axis], endpoint_offset[endpoint_axis]);
    return {"Spring endpoint", vrm_spring_node_label(*asset, endpoint_parent), value};
  }
  if (page == vrm_spring_picker_page) {
    const auto count = option_count();
    std::string name = "No eligible choices";
    if (count) {
      const auto id = candidates->at(option);
      if (picker == SpringPicker::FirstMember) name = vrm_spring_record_label(*draft, *asset, Kind::Collider, id);
      else name = id == asset->nodes.size() ? "World space" : vrm_spring_node_label(*asset, id);
      if (picker == SpringPicker::LegacyLeaf && endpoints.contains(uint32_t(id))) name += " · Endpoint";
    }
    return {legacy() && picker == SpringPicker::Head ? "Choose a bone root" : picker_label(picker),
        std::move(name), count ? ordinal(option, count) : std::string{}};
  }
  if (page == vrm_spring_joints_page) {
    const auto &joints = vrm_spring_items(record(), children_key());
    if (legacy()) {
      const auto title = vrm_spring_record_label(*draft, *asset, kind, record_index());
      const bool roots = kind == Kind::Chain;
      if (joints.empty()) return {title, roots ? "Add a root" : "Add a sphere", ""};
      const auto &child = joints.at(option);
      return {title, roots ? vrm_spring_node_label(*asset, child.get<size_t>()) : vrm0_spring_sphere_label(child, option),
          (roots ? "Root · " : "Sphere · ") + ordinal(option, joints.size())};
    }
    return {vrm_spring_record_label(*draft, *asset, kind, record_index()),
        vrm_spring_node_label(*asset, joints.at(option).at("node")), "Joint " + ordinal(option, joints.size())};
  }
  if (page == vrm_spring_members_page) {
    const auto count = option_count();
    return {kind == Kind::Chain ? "Collider groups" : "Group colliders",
        count ? vrm_spring_record_label(*draft, *asset, member_kind(), option) : "No records to link",
        count ? (member_selected() ? "Linked · " : "Available · ") + ordinal(option, count) : std::string{}};
  }
  const auto count = record_count();
  std::string details = changed() ? "Draft edited" : "";
  if (!notice.empty()) details = notice;
  const auto title = legacy() && kind == Kind::Chain ? "Bone groups" : kind_label(kind);
  return {std::string(title) + " · " + ordinal(record_index(), count),
      count ? vrm_spring_record_label(*draft, *asset, kind, record_index()) : "Add a record to start",
      std::move(details)};
}
}
