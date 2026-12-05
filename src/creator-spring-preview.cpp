// SPDX-License-Identifier: GPL-3.0-or-later
#include "creator-spring-preview.hpp"
#include "creator-vrm.hpp"
#include "dome/material-bindings.hpp"
#include "vrm0-spring.hpp"
#include "vrm-spring-data.hpp"

namespace dome::detail {
namespace {
void stop(const std::function<bool()> &cancelled) {
  if (cancelled && cancelled()) throw std::runtime_error("Creator spring preview cancelled");
}

const SourceUvOrigin *creator_origin(const SculptObject &object) {
  if (!object.mesh_active || !object.painted || !object.group || !object.deformation ||
      !object.deformation->skeleton || !object.deformation->skin || !object.material_bindings) return nullptr;
  const auto origin = object.material_bindings->uv_origin.get();
  if (!origin || origin->creator_version != 1 || !origin->deformation || !origin->deformation->skeleton ||
      (origin->creator_kind != "vroid-shape" && origin->creator_kind != "vroid-groom")) return nullptr;
  return origin;
}

uint64_t creator_group(const Scene &scene, const SculptObject &object) {
  const auto path = scene.group_path(object.group);
  const auto group = std::find_if(path.rbegin(), path.rend(), [](const auto &g) { return bool(g.humanoid); });
  return group == path.rend() ? 0 : group->id;
}

bool has_springs(const CreatorAppearance *source) {
  return source && source->asset && source->original_bytes && source->vrm_json &&
      source->asset->vrm_spring_bone && !source->asset->vrm_spring_bone->chains.empty();
}

std::vector<uint8_t> skin_support(const DeformationState &d, const std::function<bool()> &cancelled) {
  std::vector<uint8_t> used(d.skeleton->bones.size());
  size_t visit = 0;
  for (const auto &weights : d.skin->vertices) {
    if ((visit++ & 4095) == 0) stop(cancelled);
    for (const auto &influence : weights) {
      if (influence.weight <= 0) continue;
      for (int j = int(influence.joint); j >= 0 && !used.at(size_t(j)); j = d.skeleton->bones[size_t(j)].parent)
        used[size_t(j)] = 1;
    }
  }
  return used;
}
}

struct CreatorSpringPlan {
  struct Part {
    uint64_t id;
    std::shared_ptr<const SourceUvOrigin> origin;
    std::shared_ptr<const DeformationState> deformation;
    std::vector<uint8_t> support;
  };
  std::shared_ptr<const HumanoidControls> recipe;
  std::vector<Part> parts;
  std::vector<uint32_t> joints;
  SourceRestGraph graph;
  std::shared_ptr<const ImportedVrmSpringBone> springs;
  AffineTransform basis, inverse;
  nlohmann::json skeleton;

  RigMatrix to_source(const RigMatrix &native) const {
    return (inverse * AffineTransform(native) * basis).float_matrix();
  }
  RigMatrix to_native(const RigMatrix &source) const {
    return (basis * AffineTransform(source) * inverse).float_matrix();
  }
};

namespace {
std::shared_ptr<const CreatorSpringPlan> prepare(const SceneGroup &group,
    std::span<const SculptObject *const> parts, const CreatorAppearance &appearance,
    const std::function<bool()> &cancelled) {
  if (!appearance.source_basis_quaternion)
    throw std::invalid_argument("Creator spring preview needs a source basis");
  const auto basis = *appearance.source_basis_quaternion;
  if (basis.w != 0 || basis.x != 0 || std::abs(basis.y) != 1 || basis.z != 0)
    throw std::invalid_argument("Creator spring preview requires the VRoid source basis");

  const creator_detail::CreatorShapeExport shape(*group.humanoid, appearance.original_bytes, cancelled);
  auto plan = std::make_shared<CreatorSpringPlan>();
  plan->recipe = group.humanoid;
  plan->basis = AffineTransform(basis.matrix());
  plan->inverse = plan->basis.inverse();
  plan->joints = shape.joint_nodes();
  plan->skeleton = shape.skeleton().encode();
  const auto recipe = group.humanoid->encode();
  for (const auto *part : parts) {
    stop(cancelled);
    const auto &origin = part->material_bindings->uv_origin;
    const auto &d = part->deformation;
    if (nlohmann::json::parse(origin->creator_parameters) != recipe ||
        origin->deformation->skeleton->encode() != plan->skeleton ||
        d->skeleton->encode() != plan->skeleton)
      throw std::invalid_argument("Creator spring preview requires the saved VRoid rest rig");
    if (origin->creator_kind == "vroid-shape") {
      if (!origin->appearance || origin->appearance->asset != appearance.asset ||
          origin->appearance->original_bytes != appearance.original_bytes ||
          origin->appearance->source_joint_nodes != plan->joints)
        throw std::invalid_argument("Creator spring parts have different source rigs");
    } else if (origin->appearance) {
      throw std::invalid_argument("Creator groom cannot replace an original spring rig");
    }
    plan->parts.push_back({part->id, origin, d, skin_support(*d, cancelled)});
  }

  const auto &asset = *appearance.asset;
  const auto source = nlohmann::json::parse(*appearance.vrm_json);
  auto refit = refit_creator_vrm_metadata(shape, plan->joints, source, asset, cancelled);
  auto &legacy = refit.at("secondaryAnimation");
  validate_vrm0_spring_metadata(legacy, asset.nodes.size(), cancelled);
  ImportLimits limits;
  limits.cancelled = cancelled;
  plan->springs = compile_vrm0_springs(std::move(legacy), asset.nodes, limits);
  if (plan->springs->chains.empty()) throw std::invalid_argument("The creator rig has no spring groups");

  auto &graph = plan->graph;
  graph.model = std::make_shared<const CreatorSourceModel>(appearance);
  graph.instance = group.id;
  for (const auto &node : asset.nodes) {
    graph.parents.push_back(node.parent);
    graph.rest_world.push_back(node.world);
    graph.rest_local.push_back(node.local);
  }
  const auto locals = shape.skeleton().local_matrices();
  const auto worlds = shape.skeleton().world();
  std::vector<uint8_t> shaped(asset.nodes.size());
  for (size_t slot = 0; slot < plan->joints.size(); ++slot) {
    const auto node = plan->joints[slot];
    shaped.at(node) = 1;
    const int parent = shape.skeleton().bones[slot].parent;
    graph.parents[node] = parent < 0 ? -1 : int(plan->joints.at(size_t(parent)));
    graph.rest_local[node] = plan->to_source(locals[slot]);
    graph.rest_world[node] = plan->to_source(worlds[slot]);
  }
  const auto check_node = [&](uint32_t id) {
    if (!shaped.at(id)) throw std::invalid_argument("Creator spring metadata leaves the shaped joint table");
  };
  for (const auto &collider : plan->springs->colliders) check_node(collider.node);
  for (const auto &chain : plan->springs->chains) {
    if (chain.center) check_node(*chain.center);
    for (const auto &segment : chain.segments) {
      check_node(segment.head.node);
      if (segment.tail) check_node(*segment.tail);
    }
  }
  return plan;
}
}

uint64_t creator_spring_instance(const Scene &scene, const SculptObject &object) {
  const auto origin = creator_origin(object);
  if (!origin) return 0;
  const auto group = creator_group(scene, object);
  if (!group || has_springs(origin->appearance.get())) return group;
  if (origin->creator_kind != "vroid-groom") return 0;
  for (const auto &part : scene.objects()) {
    const auto witness = creator_origin(part);
    if (witness && has_springs(witness->appearance.get()) && creator_group(scene, part) == group)
      return group;
  }
  return 0;
}

void preview_creator_springs(const Scene &scene, std::optional<Scene> &preview,
    VrmSpringScenePreview &state, uint64_t instance, double seconds,
    const std::function<bool()> &cancelled) {
  for (const auto &group : scene.groups()) {
    if (!group.humanoid || (instance && group.id != instance)) continue;
    std::vector<const SculptObject *> parts;
    const CreatorAppearance *source = nullptr;
    for (const auto &object : scene.objects()) {
      stop(cancelled);
      const auto origin = creator_origin(object);
      if (!origin || creator_group(scene, object) != group.id) continue;
      parts.push_back(&object);
      if (!source && has_springs(origin->appearance.get())) source = origin->appearance.get();
    }
    if (!source || std::ranges::none_of(parts, [](const auto *part) { return part->visible; })) continue;
    const auto placement = scene.world_matrix(parts.front()->id);
    for (const auto *part : parts)
      if (scene.world_matrix(part->id).matrix() != placement.matrix())
        throw std::invalid_argument("Creator spring parts require one shared placement");
    auto &plan = state.creators[group.id];
    const auto same_part = [](const CreatorSpringPlan::Part &old, const SculptObject *part) {
      return old.id == part->id && old.origin == part->material_bindings->uv_origin;
    };
    if (!plan || plan->recipe != group.humanoid || plan->graph.model->asset != source->asset ||
        !std::ranges::equal(plan->parts, parts, same_part)) {
      plan = prepare(group, parts, *source, cancelled);
      state.solvers.erase(group.id);
    }
    auto graph = plan->graph;
    std::vector<std::vector<RigMatrix>> part_locals;
    part_locals.reserve(parts.size());
    for (size_t i = 0; i < parts.size(); ++i) {
      stop(cancelled);
      const auto &d = parts[i]->deformation;
      if (d != plan->parts[i].deformation && d->skeleton->encode() != plan->skeleton)
        throw std::invalid_argument("Creator spring pose has a different rest rig");
      const auto &locals = part_locals.emplace_back(d->skeleton->local_matrices(d->pose));
      for (size_t slot = 0; slot < plan->joints.size(); ++slot)
        graph.pose_witnesses[plan->joints[slot]].push_back({parts[i]->id, plan->to_source(locals[slot])});
    }
    const auto authored = source_rest_pose(graph, cancelled, SourcePosePolicy::PreviewOneEditedView);
    const auto evaluated = state.solvers[group.id].step(graph, authored,
        plan->inverse * placement * plan->basis, seconds, cancelled, plan->springs.get());
    std::vector<RigMatrix> native;
    native.reserve(plan->joints.size());
    for (const auto joint : plan->joints) native.push_back(plan->to_native(evaluated.local[joint]));
    for (size_t i = 0; i < parts.size(); ++i) {
      stop(cancelled);
      if (!parts[i]->visible) continue;
      const auto &d = parts[i]->deformation;
      const auto &locals = part_locals[i];
      const auto &member = plan->parts[i];
      const auto support = d == member.deformation ? std::span<const uint8_t>(member.support)
                                                    : std::span<const uint8_t>{};
      std::shared_ptr<DeformationState> posed;
      for (size_t slot = 0; slot < native.size(); ++slot) {
        if (locals[slot] == native[slot] || (!support.empty() && !support[slot])) continue;
        if (!posed) {
          posed = std::make_shared<DeformationState>(*d);
          if (posed->pose.empty())
            for (const auto &bone : d->skeleton->bones) posed->pose.push_back(bone.rest);
        }
        posed->pose[slot].full_local_matrix = native[slot];
      }
      if (posed) {
        if (!preview) preview.emplace(scene);
        preview->object(parts[i]->id).deformation = std::move(posed);
      }
    }
  }
}
}
