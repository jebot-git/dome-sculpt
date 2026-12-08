// SPDX-License-Identifier: GPL-3.0-or-later
#include "vrm1-constraint-preview.hpp"
#include "vrm1-constraint-edit.hpp"
#include "vrm1-spring-edit.hpp"
#include "vrm1-look-at.hpp"
#include "vrm0-view.hpp"
#include "vrm1-metadata.hpp"
#include "vrm1-view-edit.hpp"
#include "creator-rig-preview.hpp"
#include "import-skin.hpp"
#include "source-rigid-pose.hpp"
#include "source-skin-link.hpp"
#include "vrm-spring-data.hpp"
#include "vrm-spring-preview.hpp"
#include <cmath>

namespace dome::detail {
namespace {
void stop(const std::function<bool()> &cancelled) {
  if (cancelled && cancelled()) throw std::runtime_error("VRM node constraint evaluation cancelled");
}

} // namespace

JointTransform vrm1_node_reference(const ImportedNode &node, const RigMatrix &local) {
  if (local == node.local) return imported_node_reference(node);
  ImportedNode evaluated;
  evaluated.local = local;
  evaluated.has_matrix = true;
  if (node.has_matrix || AffineTransform(local).orientation() != AffineTransform(node.local).orientation())
    return imported_node_reference(evaluated);
  // Keep the author's signed TRS axes when a native pose still has the same
  // handedness. A bare matrix decomposition would always put a flip on X.
  const float signs[]{std::copysign(1.f,node.scale[0]),std::copysign(1.f,node.scale[1]),std::copysign(1.f,node.scale[2])};
  for (size_t column = 0; column < 3; ++column)
    for (size_t row = 0; row < 3; ++row) evaluated.local[4 * column + row] *= signs[column];
  auto result = imported_node_reference(evaluated);
  result.scale = {result.scale.x*signs[0],result.scale.y*signs[1],result.scale.z*signs[2]};
  return result;
}

namespace {
Vec3 axis_vector(int axis) {
  const float sign = axis < 0 ? -1.f : 1.f;
  const auto component = std::abs(axis);
  return {component == 1 ? sign : 0, component == 2 ? sign : 0, component == 3 ? sign : 0};
}

Quat shortest_arc(Vec3 from, Vec3 to) {
  const auto crossed = cross(from, to);
  const auto sine = length(crossed);
  const auto cosine = dot(from, to);
  if (sine < 1e-8f) return cosine < 0 ? arcball(from, to) : Quat{};
  const auto half = .5f * std::atan2(sine, cosine);
  const auto axis = crossed * (std::sin(half) / sine);
  return {std::cos(half), axis.x, axis.y, axis.z};
}

Quat weighted_delta(Quat rotation, float weight) {
  rotation = rotation.unit();
  const Vec3 imaginary{rotation.x, rotation.y, rotation.z};
  const auto sine = length(imaginary);
  if (sine == 0 || weight == 0) return {};
  const auto half = weight * std::atan2(sine, std::abs(rotation.w));
  const auto direction = imaginary * (std::copysign(std::sin(half), rotation.w) / sine);
  return {std::cos(half), direction.x, direction.y, direction.z};
}

RigMatrix constrained_local(const RigMatrix &current, const JointTransform &trs, Quat delta,
                            Quat rest, float weight) {
  const auto rotation = (rest * weighted_delta(delta, weight)).unit();
  auto result = rotation.matrix();
  const float scale[]{trs.scale.x, trs.scale.y, trs.scale.z};
  for (size_t column = 0; column < 3; ++column)
    for (size_t row = 0; row < 3; ++row) result[4 * column + row] *= scale[column];
  std::copy(current.begin() + 12, current.end(), result.begin() + 12);
  return result;
}
} // namespace

SourceRestPose evaluate_vrm1_constraint_pose(const SourceRestGraph &graph, SourceRestPose pose,
    std::span<const ImportedVrmConstraint> entries,
    const std::function<bool()> &cancelled) {
  const auto &asset = *graph.model->asset;
  const auto count = asset.nodes.size();
  if (entries.empty()) return pose;
  if (pose.local.size() != count || pose.world.size() != count || graph.parents.size() != count ||
      graph.rest_local.size() != count)
    throw std::invalid_argument("VRM constraints require complete original node poses");
  std::vector<const ImportedVrmConstraint *> constraints(count);
  for (const auto &entry : entries) constraints.at(entry.destination) = &entry;
  enum class State : uint8_t { Pending, Visiting, Unchanged, Changed };
  std::vector<State> local_state(count), world_state(count);
  const AffineTransform identity;

  // An Aim dependency reads source position and destination parent space.
  // A local Roll or Rotation reads just the source's evaluated local rotation.
  // Use separate local and world completion flags so unrelated parent rotations
  // do not manufacture a cycle in a purely local constraint chain.
  auto world = [&](auto &&self, size_t node, size_t depth, bool local_only) -> void {
    stop(cancelled);
    if (depth > 512) throw std::length_error("VRM node constraint pose exceeds hierarchy depth");
    auto &state = (local_only ? local_state : world_state).at(node);
    if (state == State::Changed || state == State::Unchanged) return;
    if (state == State::Visiting) throw std::invalid_argument("VRM node constraint pose has a dependency cycle");
    state = State::Visiting;
    const int parent = graph.parents.at(node);
    if (!local_only) {
      if (parent >= 0) self(self, size_t(parent), depth+1, false);
      self(self, node, depth+1, true);
      if (local_state[node] == State::Changed || (parent >= 0 && world_state[size_t(parent)] == State::Changed)) {
        const auto matrix = AffineTransform(pose.local[node]);
        pose.world[node] = parent < 0 ? pose.local[node] :
            (AffineTransform(pose.world[size_t(parent)]) * matrix).float_matrix();
        state = State::Changed;
        return;
      }
    } else if (const auto *constraint = constraints[node]) {
      using Kind = ImportedVrmConstraint::Kind;
      const auto &raw = asset.nodes[node];
      const auto rest = vrm1_node_reference(raw, graph.rest_local[node]);
      const auto current = vrm1_node_reference(raw, pose.local[node]);
      Quat delta;
      if (constraint->weight > 0) {
        const auto source = constraint->source;
        if (constraint->kind == Kind::Aim) {
          if (parent >= 0) self(self, size_t(parent), depth+1, false);
          self(self, source, depth+1, false);
          const auto parent_world = parent < 0 ? identity : AffineTransform(pose.world[size_t(parent)]);
          const auto &position = pose.world[source];
          const auto local_source = parent_world.inverse().point({position[12], position[13], position[14]});
          const AffineVector target{local_source[0] - current.translation.x,
                                    local_source[1] - current.translation.y,
                                    local_source[2] - current.translation.z};
          const double length = std::hypot(target[0], target[1], target[2]);
          if (length > 1e-12) {
            const Vec3 direction{float(target[0]/length), float(target[1]/length), float(target[2]/length)};
            const auto axis = axis_vector(constraint->axis);
            const auto signed_axis = Vec3{axis.x * std::copysign(1.f,current.scale.x),
                                          axis.y * std::copysign(1.f,current.scale.y),
                                          axis.z * std::copysign(1.f,current.scale.z)};
            delta = shortest_arc(signed_axis, rest.rotation.inverse().rotate(direction));
          }
        } else {
          self(self, source, depth+1, true);
          const auto source_rest = vrm1_node_reference(asset.nodes[source], graph.rest_local[source]).rotation.unit();
          const auto source_current = vrm1_node_reference(asset.nodes[source], pose.local[source]).rotation.unit();
          delta = source_rest.inverse() * source_current;
          if (constraint->kind == Kind::Roll) {
            const auto from_source = rest.rotation.inverse() * source_rest;
            delta = from_source * delta * from_source.inverse();
            const auto axis = axis_vector(constraint->axis);
            delta = shortest_arc(axis, delta.rotate(axis)).inverse() * delta;
          }
        }
      }
      const auto local = constrained_local(pose.local[node], current, delta, rest.rotation, constraint->weight);
      if (local != pose.local[node]) {
        pose.local[node] = local;
        state = State::Changed;
        return;
      }
    }
    state = State::Unchanged;
  };
  for (size_t n = 0; n < count; ++n) world(world, n, 0, false);
  return pose;
}

SourceRestPose evaluate_vrm1_constraint_pose(const SourceRestGraph &graph, SourceRestPose pose,
    const std::function<bool()> &cancelled) {
  return evaluate_vrm1_constraint_pose(graph, std::move(pose), graph.model->asset->vrm_constraints, cancelled);
}

static std::optional<Scene> avatar_pose_preview(const Scene &scene,
    const std::function<bool()> &cancelled, std::span<const uint64_t> objects,
    VrmSpringScenePreview *springs, double seconds, uint64_t spring_instance,
    uint64_t gaze_instance = 0, Vec3 gaze_target = {}) {
  struct Member {
    uint64_t object;
    std::shared_ptr<const SourceNodePlacement> source;
    bool linked_skin;
  };
  std::map<uint64_t, std::vector<Member>> instances;
  const auto constraints = [&](const SourceNodePlacement &source) -> std::span<const ImportedVrmConstraint> {
    const auto group = std::ranges::find(scene.groups(), source.source_instance, &SceneGroup::id);
    if (group == scene.groups().end()) return source.model->asset->vrm_constraints;
    return effective_vrm1_constraints(*group, source.model);
  };
  const auto spring_settings = [&](uint64_t id, const std::shared_ptr<const CreatorSourceModel> &model) {
    if (!springs || (spring_instance && id != spring_instance))
      return std::shared_ptr<const ImportedVrmSpringBone>{};
    const auto group = std::ranges::find(scene.groups(), id, &SceneGroup::id);
    return group == scene.groups().end() ? std::shared_ptr<const ImportedVrmSpringBone>{}
                                         : effective_vrm_springs(*group, model);
  };
  for (const auto &object : scene.objects()) {
    stop(cancelled);
    if (!object.mesh_active || !object.group) continue;
    auto source = source_rig_instance(scene, object);
    const bool linked = object.deformation && !object.deformation->source_skin_joints.empty();
    if (!source && (linked || native_texture_set_accessory(object))) {
      const auto path = scene.group_path(object.group);
      source = linked ? source_skin_link(path, *object.deformation) : source_accessory_attachment(path);
    }
    if (source && (source->source_instance == gaze_instance || !constraints(*source).empty() ||
                   spring_settings(source->source_instance, source->model)))
      instances[source->source_instance].push_back({object.id, std::move(source), linked});
  }

  std::optional<Scene> preview;
  uint64_t expression_object = 0;
  Vrm1ExpressionWeights gaze_weights;
  const auto requested = [&](const Member &member) {
    return objects.empty() ? scene.object(member.object).visible :
        std::ranges::find(objects, member.object) != objects.end();
  };
  for (const auto &[instance, members] : instances) {
    if (std::ranges::none_of(members, requested)) continue;
    const auto &model = members.front().source->model;
    const auto skin = std::ranges::find_if(members, [&](const Member &m) {
      const auto &deformation = scene.object(m.object).deformation;
      return !m.linked_skin && deformation && deformation->skin;
    });
    SourceRestGraph graph;
    if (skin != members.end()) graph = capture_source_rest_graph(scene, skin->object, cancelled);
    else {
      graph.model = model;
      graph.instance = instance;
      for (const auto &node : model->asset->nodes) {
        stop(cancelled);
        graph.parents.push_back(node.parent);
        graph.rest_local.push_back(node.local);
        graph.rest_world.push_back(node.world);
      }
    }
    const auto authored = source_rest_pose(graph, cancelled, SourcePosePolicy::PreviewOneEditedView);
    auto evaluated = evaluate_vrm1_constraint_pose(graph, authored, constraints(*members.front().source), cancelled);
    const auto placement = vrm_model_placement(scene, instance);
    if (const auto spring = spring_settings(instance, model)) {
      const auto count = graph.parents.size();
      const auto &edit = scene.group(instance).vrm_springs;
      if (edit) for (const auto &[parent, translation] : edit->endpoints) {
        stop(cancelled);
        auto local = AffineTransform{}.float_matrix();
        std::ranges::copy(translation, local.begin() + 12);
        graph.parents.push_back(int(parent));
        graph.rest_local.push_back(local);
        graph.rest_world.push_back((AffineTransform(graph.rest_world.at(parent)) * AffineTransform(local)).float_matrix());
        evaluated.local.push_back(local);
        evaluated.world.push_back((AffineTransform(evaluated.world.at(parent)) * AffineTransform(local)).float_matrix());
      }
      evaluated = springs->solvers[instance].step(graph, std::move(evaluated), placement, seconds,
                                                   cancelled, spring.get());
      if (graph.parents.size() != count) {
        graph.parents.resize(count);
        graph.rest_local.resize(count);
        graph.rest_world.resize(count);
        evaluated.local.resize(count);
        evaluated.world.resize(count);
      }
    }
    if (instance == gaze_instance) {
      auto original = read_vrm_source_json(*model->original_bytes, cancelled);
      const auto target = placement.inverse().point({gaze_target.x, gaze_target.y, gaze_target.z});
      const auto &view = effective_vrm_view(scene.group(instance), model);
      bool expression;
      if (model->asset->avatar_version == ImportedAvatarVersion::Vrm0) {
        auto &avatar = original.at("extensions").at("VRM");
        avatar["firstPerson"] = view.at("firstPerson");
        expression = avatar.at("firstPerson").value("lookAtTypeName", "Bone") == "BlendShape";
        gaze_weights = evaluate_vrm0_look_at(graph, evaluated, avatar, target, cancelled);
      } else {
        const auto &avatar = original.at("extensions").at("VRMC_vrm");
        if (!view.contains("lookAt")) throw std::invalid_argument("This VRM avatar has no look-at settings");
        const auto &look = view.at("lookAt");
        expression = look.value("type", "bone") == "expression";
        gaze_weights = evaluate_vrm1_look_at(graph, evaluated, avatar, look, target, cancelled);
      }
      if (expression) {
        const auto owner = std::ranges::find_if(members, [&](const Member &member) {
          return scene.object(member.object).appearance &&
              source_rest_identity(scene, scene.object(member.object));
        });
        if (owner == members.end()) throw std::invalid_argument("Gaze expressions need a live original avatar surface");
        expression_object = owner->object;
      }
    }
    for (const auto &member : members) {
      stop(cancelled);
      if (!requested(member)) continue;
      const auto &[object_id, source, linked] = member;
      const auto &object = scene.object(object_id);
      if (source->model != model) continue;
      if (object.deformation && object.deformation->skin) {
        const auto &d = *object.deformation;
        const auto joints = linked ? std::span(d.source_skin_joints) :
            source_rig_nodes(&d, *source_rig_appearance(object));
        std::shared_ptr<DeformationState> evaluated_deformation;
        for (size_t slot = 0; slot < joints.size(); ++slot) {
          const auto joint = joints[slot];
          if (authored.local.at(joint) == evaluated.local.at(joint)) continue;
          if (!evaluated_deformation) {
            evaluated_deformation = std::make_shared<DeformationState>(d);
            if (evaluated_deformation->pose.empty())
              for (const auto &bone : d.skeleton->bones) evaluated_deformation->pose.push_back(bone.rest);
          }
          evaluated_deformation->pose.at(slot).full_local_matrix = evaluated.local[joint];
        }
        if (evaluated_deformation) {
          if (!preview) preview.emplace(scene);
          preview->object(object_id).deformation = std::move(evaluated_deformation);
        }
      } else {
        const auto node = source->source_node;
        if (authored.world.at(node) == evaluated.world.at(node)) continue;
        const auto parent = scene.parent_matrix(object_id);
        const auto delta = placement * AffineTransform(evaluated.world[node]) *
            AffineTransform(authored.world[node]).inverse() * placement.inverse();
        const auto existing = object.affine_edit ? object.affine_edit->matrix() : AffineTransform{};
        if (!preview) preview.emplace(scene);
        preview->object(object_id).affine_edit = std::make_shared<const NativeAffineEdit>(
            parent.inverse() * delta * parent * existing);
      }
    }
  }
  if (expression_object)
    return preview_vrm_gaze_expressions(preview ? *preview : scene, expression_object, gaze_weights, cancelled);
  return preview;
}

std::optional<Scene> vrm1_constraint_preview(const Scene &scene,
    const std::function<bool()> &cancelled, std::span<const uint64_t> objects) {
  return avatar_pose_preview(scene, cancelled, objects, nullptr, 0, 0);
}

std::optional<Scene> vrm1_gaze_preview(const Scene &scene, uint64_t instance, Vec3 target,
    const std::function<bool()> &cancelled, std::shared_ptr<const CreatorRigPreviewPlan> *cache) {
  const auto group = std::ranges::find(scene.groups(), instance, &SceneGroup::id);
  if (group != scene.groups().end() && group->humanoid) {
    std::shared_ptr<const CreatorRigPreviewPlan> temporary;
    auto other = vrm1_constraint_preview(scene, cancelled);
    auto creator = preview_creator_gaze(other ? *other : scene, instance, target, cache ? *cache : temporary, cancelled);
    return creator ? std::move(creator) : std::move(other);
  }
  return avatar_pose_preview(scene, cancelled, {}, nullptr, 0, 0, instance, target);
}

std::optional<Scene> vrm_spring_preview(const Scene &scene, VrmSpringScenePreview &states,
    double seconds, const std::function<bool()> &cancelled, uint64_t instance) {
  auto working = states;
  auto preview = avatar_pose_preview(scene, cancelled, {}, &working, seconds, instance);
  preview_creator_springs(scene, preview, working, instance, seconds, cancelled);
  stop(cancelled);
  std::swap(states, working);
  return preview;
}

uint64_t vrm_spring_instance(const Scene &scene, const SculptObject &object) {
  const auto identity = source_rest_identity(scene, object);
  if (!object.visible) return 0;
  if (!identity) return creator_spring_instance(scene, object);
  const auto group = std::ranges::find(scene.groups(), identity->source_instance, &SceneGroup::id);
  if (group == scene.groups().end()) return 0;
  const auto spring = effective_vrm_springs(*group, identity->model);
  if (!spring || std::ranges::none_of(spring->chains, [](const auto &chain) {return !chain.segments.empty();}))
    return 0;
  return identity->source_instance;
}
} // namespace dome::detail
