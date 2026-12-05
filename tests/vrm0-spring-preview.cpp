// SPDX-License-Identifier: GPL-3.0-or-later
#include "dome/document.hpp"
#include "dome/creation.hpp"
#include "dome/material-bindings.hpp"
#include "dome/rig-edit.hpp"
#include "vrm-derivative-fixture.hpp"
#include "vrm-spring-data.hpp"
#include "vrm-spring-preview.hpp"
#include <iostream>
#include <thread>

namespace {
using namespace dome;
using Json = nlohmann::json;
constexpr double dt = 1. / 72;

void check(bool value, const char *description) {
  if (!value) throw std::runtime_error(description);
  std::cout << "PASS " << description << '\n';
}

std::vector<uint8_t> bytes(const std::filesystem::path &path) {
  std::ifstream input(path, std::ios::binary);
  if (!input) throw std::runtime_error("Can't read VRM0 spring fixture");
  return {std::istreambuf_iterator<char>(input), {}};
}

Json exercise(const std::vector<uint8_t> &original, const std::filesystem::path &out,
              bool centered) {
  vrm_derivative_fixture::Source source(original);
  auto &extension = source.json.at("extensions").at("VRM");
  auto &spring = extension.at("secondaryAnimation");
  for (auto &group : spring.at("boneGroups")) {
    group["gravityPower"] = .27;
    group["gravityDir"] = {{"x", .31}, {"y", -.2}, {"z", .14}};
    if (!centered) group["center"] = -1;
  }
  spring.at("colliderGroups").at(0).at("colliders").at(0).at("offset")["z"] = .008;
  auto &raw = source.json.at("nodes");
  const auto branch_head = spring.at("boneGroups").at(1).at("bones").at(0).get<uint32_t>();
  const auto secondary_child = uint32_t(raw.size());
  raw[branch_head].at("children").push_back(secondary_child);
  raw.push_back({{"name", "Legacy second branch tip"}, {"translation", {.023, -.07, .034}}});
  const auto input = out / (centered ? "centered.vrm" : "world.vrm");
  auto imported = source.import(input);
  const auto selected = imported.objects.front();
  imported.scene.select(selected);
  const auto &asset = *imported.scene.object(selected).appearance->asset;
  check(asset.avatar_version == ImportedAvatarVersion::Vrm0 && bool(asset.vrm_spring_bone),
        "Original VRM0 metadata is normalized from the authenticated container");
  const auto &spring_data = *asset.vrm_spring_bone;
  check(spring_data.chains.size() == 2 && spring_data.collider_groups.size() == 2,
        "Both source bone groups retain their distinct collision ownership");
  const auto &chain = spring_data.chains[1];
  const auto branch = std::ranges::find_if(chain.segments,
      [&](const auto &s) { return s.head.node == branch_head; });
  const auto tip = std::ranges::find_if(chain.segments,
      [&](const auto &s) { return s.head.node == secondary_child; });
  check(branch != chain.segments.end() && branch->tail == asset.nodes[branch_head].children.front() &&
        *branch->tail != secondary_child && tip != chain.segments.end() && !tip->tail,
        "Legacy recursion visits both branches, with the original first child and a virtual leaf tail");
  const auto &collider = spring_data.colliders.front();
  const auto &offset = spring.at("colliderGroups").at(0).at("colliders").at(0).at("offset");
  check(collider.offset.x == offset.value("x", 0.f) && collider.offset.y == offset.value("y", 0.f) &&
        collider.offset.z == -offset.value("z", 0.f) && collider.offset.z != 0 &&
        tip->head.gravity.z == .14f && chain.center.has_value() == centered,
        "Unity-local collider Z and world gravity have their separate source conventions");
  const auto graph = detail::capture_source_rest_graph(imported.scene, selected);
  const auto rest = detail::source_rest_pose(graph);
  detail::VrmSpringPreview solver;
  Json poses = Json::array();
  bool leaf_moved = false, secondary_moved = false;
  const auto main_leaf = *branch->tail;
  for (size_t frame = 0; frame < 48; ++frame) {
    const auto x = .021 * std::sin(frame*.15);
    const auto z = .014 * std::sin(frame*.09);
    const auto placement = AffineTransform(std::array<double,16>{1,0,0,0, 0,1,0,0, 0,0,1,0, x,0,z,1});
    const auto posed = solver.step(graph, rest, placement, dt);
    leaf_moved |= posed.local.at(main_leaf) != rest.local.at(main_leaf);
    secondary_moved |= posed.local.at(secondary_child) != rest.local.at(secondary_child);
    Json pose = Json::object();
    for (const auto &g : spring_data.chains)
      for (const auto &s : g.segments) {
        const auto node = s.head.node;
        const auto world = placement * AffineTransform(posed.world.at(node));
        pose[asset.nodes.at(node).name] = world.matrix();
      }
    poses.push_back(std::move(pose));
  }
  check(leaf_moved && secondary_moved, "Both terminal joints rotate using their VRM0 virtual tails");
  if (centered) {
    Document doc;
    doc.replace(std::move(imported.scene));
    check(doc.wait_mesh() && doc.frame().state->can_preview_springs,
          "The raw VRoid-derived legacy avatar is admitted by the shared preview command");
    const auto rest_frame = doc.frame();
    const auto before = doc.copy_scene().encode();
    const auto rest_vrm = out / "export-before.vrm";
    doc.export_asset(rest_vrm, AssetExportFormat::Avatar).get();
    doc.toggle_vrm_springs();
    check(doc.wait_mesh() && doc.frame().state->spring_preview_instance && doc.frame().state->error.empty(),
          "The legacy spring pose reaches the real mesh worker");
    const auto changed = [&] {
      return !std::ranges::equal(rest_frame.surface->mesh.positions, doc.frame().surface->mesh.positions,
                              [](Vec3 a, Vec3 b) {return length(a-b) < 1e-6f;});
    };
    const auto until = std::chrono::steady_clock::now() + std::chrono::seconds(5);
    while (!changed() && std::chrono::steady_clock::now() < until)
      std::this_thread::sleep_for(std::chrono::milliseconds(2));
    check(changed(), "Runtime spring pose changes the hardware-skinned VRoid surface");
    const auto project = out / "legacy.dsculpt";
    doc.save_async(project).get();
    const auto reopened = Scene::load(project);
    check(reopened.encode() == before &&
          *reopened.object(selected).appearance->original_bytes == bytes(input),
          "Saving during playback retains the original VRM bytes and the authored native pose");
    const auto preview_vrm = out / "export-during.vrm";
    doc.export_asset(preview_vrm, AssetExportFormat::Avatar).get();
    check(bytes(rest_vrm) == bytes(preview_vrm) && doc.frame().state->spring_preview_instance,
          "Standard VRM0 export preserves the authored spring data during scheduled playback");
    doc.toggle_vrm_springs();
    check(doc.wait_mesh() && !changed() && doc.copy_scene().encode() == before,
          "Stopping restores the original legacy view and scene");
    doc.replace(reopened);
    doc.toggle_vrm_springs();
    check(doc.wait_mesh() && changed(), "Archive replay rederives a fresh legacy spring simulation");
    doc.toggle_vrm_springs();
  }
  return poses;
}

void exercise_creator(const std::filesystem::path &out) {
  std::filesystem::create_directories(out);
  Scene base;
  base.active().visible = false;
  auto controls = humanoid_preset(HumanoidPreset::Anime);
  controls.height = 1.74f;
  controls.waist_width = .36f;
  controls.leg_length = .24f;
  controls.hair_volume = .25f;
  CanvasTransform placement;
  placement.scale = .83f;
  placement.position = {.11f, -.06f, -.18f};
  placement.orientation = {0, .6f, 0, .8f};
  const auto group = append_humanoid(base, controls, "Shaped spring avatar", placement, 64);
  const auto selected = base.active().id;
  const auto body = std::ranges::find_if(base.objects(), [&](const SculptObject &o) {
    if (o.group != group || !o.appearance || o.appearance->source_node != 1) return false;
    const auto &springs = *o.appearance->asset->vrm_spring_bone;
    const auto &skirt = springs.chains.at(1);
    return std::ranges::any_of(o.deformation->skin->vertices, [&](const auto &weights) {
      return std::ranges::any_of(weights, [&](const auto &weight) {
        return std::ranges::any_of(skirt.segments, [&](const auto &segment) {
          return weight.weight > 0 && o.appearance->source_joint_nodes.at(weight.joint) == segment.head.node;
        });
      });
    });
  });
  check(body != base.objects().end(), "Creator has an original-node body witness");
  const auto body_id = body->id;
  const auto &appearance = *body->appearance;
  const auto hip = body->deformation->humanoid->joints.at("leftUpperLeg");
  const auto &driver = appearance.asset->nodes[appearance.source_joint_nodes[hip]].name;
  check(detail::vrm_spring_instance(base, base.active()) == group,
        "The directly created VRoid avatar offers native spring playback");
  const auto groom = std::ranges::find_if(base.objects(), [&](const SculptObject &o) {
    return o.group == group && !o.appearance && o.deformation;
  });
  check(groom != base.objects().end() && detail::vrm_spring_instance(base, *groom) == group,
        "Selecting generated groom uses the same licensed avatar preview");

  Document doc;
  const auto &physics = *appearance.asset->vrm_spring_bone;
  const auto original_tip = *physics.chains[1].segments.front().tail;
  const auto slots = body->deformation->skeleton->world();
  const auto tip_slot = size_t(std::ranges::find(appearance.source_joint_nodes, original_tip) -
                               appearance.source_joint_nodes.begin());
  const auto parent_slot = size_t(body->deformation->skeleton->bones[hip].parent);
  const auto &hip_world = slots.at(hip);
  const auto &tip_world = slots.at(tip_slot);
  const auto push = AffineTransform(slots.at(parent_slot)).inverse().direction(
      {tip_world[12]-hip_world[12]+.025, tip_world[13]-hip_world[13]+.017, tip_world[14]-hip_world[14]-.02});
  const AffineTransform basis(appearance.source_basis_quaternion->matrix());
  const auto inverse = basis.inverse();
  Json motions = Json::object();
  std::optional<Scene> contact;
  for (const std::string name : {"shaped", "shaped-unit"}) {
    auto variant = base;
    if (name == "shaped-unit") variant.group(group).transform.scale = 1.f;
    doc.replace(variant);
    doc.export_asset(out / (name + ".vrm"), AssetExportFormat::Avatar).get();
    Json poses = Json::array();
    detail::VrmSpringScenePreview playback;
    size_t changed_frames = 0;
    for (size_t frame = 0; frame < 32; ++frame) {
      auto driven = variant;
      RigEdit edit;
      edit.linked_pose = false;
      const auto amount = .5 * (1 - std::cos(frame*.23));
      edit.joint = JointAdjustment{hip, {float(15*std::sin(frame*.24)), 0, float(16*std::sin(frame*.19))},
                                  {float(amount*push[0]), float(amount*push[1]), float(amount*push[2])}};
      edit_rig(driven, body_id, edit);
      const auto &before = *driven.object(body_id).deformation;
      const auto before_local = before.skeleton->local_matrices(before.pose);
      const auto preview = detail::vrm_spring_preview(driven, playback, dt, {}, group);
      const auto &after = *(preview ? preview->object(body_id) : driven.object(body_id)).deformation;
      const auto world = after.skeleton->world(after.pose);
      const auto after_local = after.skeleton->local_matrices(after.pose);
      Json report = Json::object();
      for (const auto &chain : physics.chains)
        for (const auto &segment : chain.segments) {
          const auto node = segment.head.node;
          const auto found = std::ranges::find(appearance.source_joint_nodes, node);
          const auto slot = size_t(found - appearance.source_joint_nodes.begin());
          const auto matrix = inverse * driven.world_matrix(body_id) * AffineTransform(world.at(slot)) * basis;
          report[appearance.asset->nodes[node].name] = matrix.matrix();
        }
      if (after_local != before_local) {
        ++changed_frames;
        if (!contact) {
          detail::VrmSpringScenePreview fresh;
          // A static pose with contact can start motion from a fresh viewport.
          if (const auto trial = detail::vrm_spring_preview(driven, fresh, dt, {}, group);
              trial && trial->object(body_id).deformation != driven.object(body_id).deformation)
            contact = driven;
        }
      }
      poses.push_back({{"driver", (inverse * AffineTransform(before_local[hip]) * basis).matrix()}, {"joints", report}});
    }
    motions[name] = {{"driver", driver}, {"frames", poses}};
    std::cout << name << " driven frames " << changed_frames << '\n';
    check(changed_frames > 20 && contact.has_value(),
          "Articulated legs drive the reshaped skirt with refitted collider contact");
  }
  std::ofstream(out / "creator-motion.json") << motions.dump(2) << '\n';

  auto scene = *contact;
  scene.select(selected);
  doc.replace(scene);
  const auto project = out / "shaped.dsculpt";
  doc.save_async(project).get();
  const auto authored = doc.copy_scene().encode();
  check(doc.wait_mesh(), "Shaped project has an authored worker surface");
  const auto authored_surface = doc.frame().surface;
  doc.toggle_vrm_springs();
  check(doc.wait_mesh() && doc.frame().state->spring_preview_instance == group && doc.frame().state->error.empty(),
        "Native creator springs publish through the selected application's mesh worker");
  const auto differs = [&] {
    return !std::ranges::equal(authored_surface->mesh.positions, doc.frame().surface->mesh.positions,
                              [](Vec3 a, Vec3 b) { return length(a-b) < 1e-6f; });
  };
  check(differs(), "The real GPU viewport shows motion on the reshaped avatar");
  const auto during = out / "during.dsculpt";
  doc.save_async(during).get();
  check(bytes(project) == bytes(during) && Scene::load(during).encode() == authored,
        "Creator spring playback never enters the native project");
  doc.toggle_vrm_springs();
  check(doc.wait_mesh() && !differs() && doc.copy_scene().encode() == authored,
        "Stopping restores the shaped source surface, authored pose and project");
  doc.replace(Scene::load(project));
  doc.toggle_vrm_springs();
  check(doc.wait_mesh() && differs(), "Reopened creator previews reuse the embedded licensed rig and its refit");
  doc.toggle_vrm_springs();
}
}

int main(int argc, char **argv) try {
  if (argc != 3) return 2;
  const std::filesystem::path out(argv[2]);
  if (std::string_view(argv[1]) == "--creator") {
    exercise_creator(out);
    return 0;
  }
  const auto original = bytes(argv[1]);
  const auto centered = exercise(original, out, true);
  const auto world = exercise(original, out, false);
  check(centered != world, "The legacy center follows model translation while world space retains inertia");
  std::ofstream(out / "motion.json") << Json{{"centered", centered}, {"world", world}}.dump(2) << '\n';
} catch (const std::exception &error) {
  std::cerr << "FAIL " << error.what() << '\n';
  return 1;
}
