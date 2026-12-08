// SPDX-License-Identifier: GPL-3.0-or-later
#include "creator-rig-preview.hpp"
#include "creator-vrm.hpp"
#include "dome/material-bindings.hpp"
#include "vrm0-spring.hpp"
#include "vrm0-view.hpp"
#include "vrm-meta-edit.hpp"
#include "vrm-spring-data.hpp"
#include "vrm1-view-edit.hpp"

namespace dome::detail {
namespace {
void stop(const std::function<bool()> &cancelled) {
  if (cancelled && cancelled()) throw std::runtime_error("Creator avatar preview cancelled");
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

bool has_bone_gaze(const SceneGroup &group, const CreatorAppearance &source) {
  if (!source.asset->vrm_view || !source.vrm_json) return false;
  const auto &view = group.vrm_view ? group.vrm_view->settings : *source.asset->vrm_view;
  return view.at("firstPerson").value("lookAtTypeName", "Bone") == "Bone";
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

struct CreatorRigPreviewPlan {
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
  std::shared_ptr<const VrmViewEdit> view;
  nlohmann::json gaze_avatar;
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
std::shared_ptr<const CreatorRigPreviewPlan> prepare(const SceneGroup &group,
    std::span<const SculptObject *const> parts, const CreatorAppearance &appearance,
    const std::function<bool()> &cancelled, bool spring) {
  if (!appearance.source_basis_quaternion)
    throw std::invalid_argument("Creator avatar preview needs a source basis");
  const auto basis = *appearance.source_basis_quaternion;
  if (basis.w != 0 || basis.x != 0 || std::abs(basis.y) != 1 || basis.z != 0)
    throw std::invalid_argument("Creator avatar preview requires the VRoid source basis");

  const creator_detail::CreatorShapeExport shape(*group.humanoid, appearance.original_bytes, cancelled);
  auto plan = std::make_shared<CreatorRigPreviewPlan>();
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
      throw std::invalid_argument("Creator avatar preview requires the saved VRoid rest rig");
    if (origin->creator_kind == "vroid-shape") {
      if (!origin->appearance || origin->appearance->asset != appearance.asset ||
          origin->appearance->original_bytes != appearance.original_bytes ||
          origin->appearance->source_joint_nodes != plan->joints)
        throw std::invalid_argument("Creator avatar parts have different source rigs");
    } else if (origin->appearance) {
      throw std::invalid_argument("Creator groom cannot replace the original avatar rig");
    }
    plan->parts.push_back({part->id, origin, d, skin_support(*d, cancelled)});
  }

  const auto &asset = *appearance.asset;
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
  const auto source = nlohmann::json::parse(*appearance.vrm_json);
  if (!spring) {
    plan->view = group.vrm_view;
    if (plan->view) {
      const auto &owner = plan->view->model;
      if (!owner || owner->asset != appearance.asset || owner->original_bytes != appearance.original_bytes)
        throw std::invalid_argument("Creator gaze settings belong to a different source");
      graph.model = owner;
    }
    const auto &view = effective_vrm_view(group, graph.model);
    plan->gaze_avatar = {{"humanoid", source.at("humanoid")}, {"firstPerson", view.at("firstPerson")}};
    return plan;
  }
  auto refit = refit_creator_vrm_metadata(shape, plan->joints, source, asset, cancelled);
  auto &legacy = refit.at("secondaryAnimation");
  validate_vrm0_spring_metadata(legacy, asset.nodes.size(), cancelled);
  ImportLimits limits;
  limits.cancelled = cancelled;
  plan->springs = compile_vrm0_springs(std::move(legacy), asset.nodes, limits);
  if (plan->springs->chains.empty()) throw std::invalid_argument("The creator rig has no spring groups");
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

bool matches_plan(const std::shared_ptr<const CreatorRigPreviewPlan> &plan, const SceneGroup &group,
                  std::span<const SculptObject *const> parts, const CreatorAppearance &source) {
  return plan && plan->graph.instance == group.id && plan->recipe == group.humanoid &&
      plan->graph.model->asset == source.asset && plan->graph.model->original_bytes == source.original_bytes &&
      std::ranges::equal(plan->parts, parts, [](const auto &old, const auto *part) {
        return old.id == part->id && old.origin == part->material_bindings->uv_origin;
      });
}

std::vector<const SculptObject *> creator_parts(const Scene &scene, uint64_t instance,
    const std::function<bool()> &cancelled) {
  std::vector<const SculptObject *> parts;
  for (const auto &object : scene.objects()) {
    stop(cancelled);
    if (creator_origin(object) && creator_group(scene, object) == instance) parts.push_back(&object);
  }
  return parts;
}

AffineTransform shared_placement(const Scene &scene, std::span<const SculptObject *const> parts) {
  const auto placement = scene.world_matrix(parts.front()->id);
  for (const auto *part : parts)
    if (scene.world_matrix(part->id).matrix() != placement.matrix())
      throw std::invalid_argument("Creator preview parts require one shared placement");
  return placement;
}

template<class Evaluate>
void preview_rig(const Scene &scene, std::optional<Scene> &preview,
    const std::shared_ptr<const CreatorRigPreviewPlan> &plan, std::span<const SculptObject *const> parts,
    const std::function<bool()> &cancelled, bool gaze, const Evaluate &evaluate) {
  auto graph = plan->graph;
  std::vector<std::vector<RigMatrix>> part_locals;
  part_locals.reserve(parts.size());
  for (size_t i = 0; i < parts.size(); ++i) {
    stop(cancelled);
    const auto &d = parts[i]->deformation;
    if (d != plan->parts[i].deformation && d->skeleton->encode() != plan->skeleton)
      throw std::invalid_argument("Creator preview pose has a different rest rig");
    const auto &locals = part_locals.emplace_back(d->skeleton->local_matrices(d->pose));
    for (size_t slot = 0; slot < plan->joints.size(); ++slot)
      graph.pose_witnesses[plan->joints[slot]].push_back({parts[i]->id, plan->to_source(locals[slot])});
  }
  const auto authored = source_rest_pose(graph, cancelled, SourcePosePolicy::PreviewOneEditedView);
  const auto evaluated = evaluate(graph, authored);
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
      if (gaze && authored.local[plan->joints[slot]] == evaluated.local[plan->joints[slot]]) continue;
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
    const auto parts = creator_parts(scene, group.id, cancelled);
    const auto original = std::ranges::find_if(parts, [](const auto *part) {
      return has_springs(part->material_bindings->uv_origin->appearance.get());
    });
    const auto *source = original == parts.end() ? nullptr : (*original)->material_bindings->uv_origin->appearance.get();
    if (!source || std::ranges::none_of(parts, [](const auto *part) { return part->visible; })) continue;
    const auto placement = shared_placement(scene, parts);
    auto &plan = state.creators[group.id];
    if (!matches_plan(plan, group, parts, *source)) {
      plan = prepare(group, parts, *source, cancelled, true);
      state.solvers.erase(group.id);
    }
    preview_rig(scene, preview, plan, parts, cancelled, false, [&](const auto &graph, const auto &authored) {
      return state.solvers[group.id].step(graph, authored,
          plan->inverse * placement * plan->basis, seconds, cancelled, plan->springs.get());
    });
  }
}

bool creator_gaze_available(const Scene &scene, uint64_t instance) {
  const auto *source = vrm_creator_source(scene, instance);
  return source && has_bone_gaze(scene.group(instance), *source);
}

std::optional<Scene> preview_creator_gaze(const Scene &scene, uint64_t instance, Vec3 target,
    std::shared_ptr<const CreatorRigPreviewPlan> &cached, const std::function<bool()> &cancelled) {
  const auto *source = vrm_creator_source(scene, instance);
  if (!source) return {};
  const auto &group = scene.group(instance);
  if (!has_bone_gaze(group, *source)) return {};
  const auto parts = creator_parts(scene, instance, cancelled);
  if (std::ranges::none_of(parts, [](const auto *part) { return part->visible; })) return {};
  const auto placement = shared_placement(scene, parts);
  auto plan = cached;
  if (!matches_plan(plan, group, parts, *source) || plan->view != group.vrm_view || plan->gaze_avatar.is_null())
    plan = prepare(group, parts, *source, cancelled, false);
  const auto native_point = placement.inverse().point({target.x, target.y, target.z});
  const auto model_point = plan->inverse.point(native_point);
  std::optional<Scene> preview;
  preview_rig(scene, preview, plan, parts, cancelled, true, [&](const auto &graph, auto pose) {
    evaluate_vrm0_look_at(graph, pose, plan->gaze_avatar, model_point, cancelled);
    return pose;
  });
  stop(cancelled);
  cached = std::move(plan);
  return preview;
}

}
