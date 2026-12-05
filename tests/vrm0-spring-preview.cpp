// SPDX-License-Identifier: GPL-3.0-or-later
#include "dome/document.hpp"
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
}

int main(int argc, char **argv) try {
  if (argc != 3) return 2;
  const std::filesystem::path out(argv[2]);
  const auto original = bytes(argv[1]);
  const auto centered = exercise(original, out, true);
  const auto world = exercise(original, out, false);
  check(centered != world, "The legacy center follows model translation while world space retains inertia");
  std::ofstream(out / "motion.json") << Json{{"centered", centered}, {"world", world}}.dump(2) << '\n';
} catch (const std::exception &error) {
  std::cerr << "FAIL " << error.what() << '\n';
  return 1;
}
