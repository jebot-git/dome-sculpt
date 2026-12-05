// SPDX-License-Identifier: GPL-3.0-or-later
#include "dome/document.hpp"
#include "dome/creation.hpp"
#include "dome/material-bindings.hpp"
#include "dome/native-authoring.hpp"
#include "dome/rig-edit.hpp"
#include "dome/vrm.hpp"
#include "emission-package.hpp"
#include "vrm-derivative-fixture.hpp"
#include "vrm-spring-data.hpp"
#include "vrm-spring-preview.hpp"
#include "vrm0-spring.hpp"
#include "vrm1-spring-edit.hpp"
#include "vrm1-spring-settings.hpp"
#include "vrm1-spring-structure-xr.hpp"
#include "vrm1-view-edit.hpp"
#include <iostream>
#include <numbers>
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

struct SpringController {
  Document &doc;
  SpatialFrame frame;
  explicit SpringController(Document &document) : doc(document) {
    frame.focused = frame.head_valid = true;
    frame.head.position = {0, 1.6f, 0};
    frame.hands[1].tracked.valid = true;
    frame.hands[1].tracked.grip.position = {0, 1.48f, -.5f};
  }
  void send(float x = 0, float y = 0, bool clicked = false) {
    ++frame.sequence;
    frame.time += .05;
    auto &hand = frame.hands[1];
    hand.x = x;
    hand.y = y;
    hand.joystick = clicked;
    doc.submit(frame);
    if (!doc.wait_input()) throw std::runtime_error("Legacy spring controller input timed out");
  }
  void sector(int index) {
    const auto angle = index * std::numbers::pi_v<float> / 6;
    send(std::cos(angle), std::sin(angle));
    send(std::cos(angle), std::sin(angle), true);
    send();
  }
  void open(int index) {
    send(); send(0, 0, true); send(); sector(9); sector(9); sector(index);
  }
};

void exercise_edit(const std::vector<uint8_t> &original, const std::filesystem::path &out) {
  vrm_derivative_fixture::Source source(original);
  auto &spring = source.json.at("extensions").at("VRM").at("secondaryAnimation");
  auto &first_group = spring.at("boneGroups").at(0);
  first_group["stiffiness"] = .23563400819251;
  first_group["gravityPower"] = .62;
  first_group["gravityDir"] = {{"y", -.66}, {"z", .27}, {"extras", {{"artist", "gravity"}}}};
  auto &first_sphere = spring.at("colliderGroups").at(0).at("colliders").at(0);
  first_sphere.at("offset")["z"] = .008;
  first_sphere["extras"] = {{"artist", "collider"}};
  spring["extras"] = {{"artist", "spring physics"}};
  const auto input = out / "source.vrm";
  auto imported = source.import(input);
  const auto object = imported.objects.front();
  imported.scene.select(object);
  const auto instance = vrm_derivative_fixture::root(imported);
  const auto save_isolated = [&](Scene scene, const char *path) {
    for (const auto id : imported.objects)
      if (id != object) scene.object(id).visible = false;
    scene.save(out / path);
  };
  save_isolated(imported.scene.snapshot(), "xr-original.dsculpt");
  Document doc;
  doc.replace(std::move(imported.scene));
  const auto ready = [&] {
    return doc.wait_asset() && doc.wait_mesh() && doc.frame().state->error.empty();
  };
  check(ready() && doc.frame().state->can_edit_vrm_spring_settings && doc.frame().state->can_edit_vrm_spring_structure &&
        !doc.frame().state->can_edit_vrm_constraints && doc.frame().state->can_preview_springs,
        "Imported legacy groups enable settings and preview");
  const auto authored = doc.copy_scene();
  const auto before = authored.encode();
  doc.save_async(out / "original.dsculpt").get();

  const auto &asset = *authored.object(object).appearance->asset;
  const auto catalog = detail::vrm_spring_targets(spring, asset);
  check(catalog.size() >= 3 && catalog[0].chain == 0 && catalog[1].chain == 1 &&
        catalog[2].collider() && !catalog[2].shape_editable(),
        "The original source order exposes two bone groups and individual spheres");
  auto defaults = Json::object();
  const auto fields = detail::vrm_spring_fields(catalog[0], false);
  check(detail::vrm_spring_field_value(defaults, fields[2]) == .4 &&
        detail::vrm_spring_field_value(defaults, fields[5]) == -1,
        "Legacy drag and absent gravity use the solver defaults");
  detail::set_vrm_spring_field(defaults, fields[4], .27);
  check(defaults.at("gravityDir") == Json{{"x", .27}, {"y", -1}},
        "Entering one component of an absent gravity vector preserves its default Y");
  auto partial = first_group;
  detail::set_vrm_spring_field(partial, fields[4], .25);
  check(partial.at("gravityDir").at("extras") == first_group.at("gravityDir").at("extras") &&
        detail::vrm_spring_field_value(first_group, fields[4]) == 0 &&
        partial.at("gravityDir").at("z") == first_group.at("gravityDir").at("z"),
        "Editing a named component preserves other axes and source extensions");

  SpringController xr(doc);
  const auto sector = [&](int index) { xr.sector(index); };
  const auto stage = [&] {
    xr.open(6);
    check(doc.frame().state->vrm_spring_settings && doc.frame().state->menu_index == 8,
          "The OpenXR spring settings page opens with Cancel selected");
    for (const auto index : {3, 5, 1, 1, 2, 2, 5}) sector(index);
    const auto view = doc.frame().state->vrm_spring_settings;
    check(view && view->selection().legacy && view->selection().collider() && view->field == 2 &&
          !doc.frame().state->menu_enabled[7] && view->changes.size() == 2,
          "Controller changes stage group stiffness and sphere offset with shape switching unavailable");
  };
  stage();
  const auto during = out / "during-draft.dsculpt";
  doc.save_async(during).get();
  check(bytes(during) == bytes(out / "original.dsculpt"), "Save during the draft preserves the original project");
  sector(8);
  check(doc.copy_scene().encode() == before && !doc.frame().state->vrm_spring_settings,
        "Cancel closes the draft and keeps the original scene exact");
  stage();
  xr.frame.focused = false;
  xr.send();
  check(doc.copy_scene().encode() == before && !doc.frame().state->vrm_spring_settings,
        "Focus loss discards the legacy draft");
  xr.frame.focused = true;
  stage();
  const auto accepted = doc.frame().state->vrm_spring_settings->applied({});
  sector(11);
  const auto project = out / "accepted.dsculpt";
  doc.save_async(project).get();
  check(ready(), "The asset worker publishes legacy settings before ordered Save");
  const auto authored_edit = doc.copy_scene();
  const auto encoded = authored_edit.encode();
  const auto reopened = Scene::load(project);
  const auto &edit = *reopened.group(instance).vrm_springs;
  const auto expected_stiffness = first_group.at("stiffiness").get<double>() + .1;
  auto expected = spring;
  expected["boneGroups"][0]["stiffiness"] = expected_stiffness;
  expected["colliderGroups"][0]["colliders"][0]["offset"]["z"] = -(-.008 + .005);
  check(accepted == expected && *edit.springs->source == expected && reopened.encode() == encoded &&
        encoded.at("version") == detail::vrm0_spring_scene_version && encoded.at("payload") == before &&
        *edit.model->original_bytes == bytes(input),
        "Cold Open preserves exact untouched metadata and the original source container");
  check(edit.springs->chains.front().segments.front().head.stiffness == float(expected_stiffness) &&
        std::abs(edit.springs->colliders.front().offset.z - (-.003f)) < 1e-8f,
        "The preview compiler consumes authored stiffness and converts the edited Unity offset");
  save_isolated(reopened.snapshot(), "xr-accepted.dsculpt");
  check(doc.undo() && ready() && doc.copy_scene().encode() == before &&
        doc.redo() && ready() && doc.copy_scene().encode() == encoded,
        "One Undo and Redo move between exact accepted projects");

  auto nested = reopened.snapshot();
  auto camera = *asset.vrm_view;
  camera.at("firstPerson")["firstPersonBoneOffset"]["y"] = .031;
  detail::replace_vrm_view(nested, object, camera);
  const auto both = nested.encode();
  check(both.at("payload").at("version") == detail::vrm_view_scene_version &&
        Scene::decode(both).encode() == both &&
        detail::scene_without_vrm_edit_envelopes(both) == before,
        "Legacy spring and camera edits compose around the same original native payload");
  auto wrong_version = encoded;
  wrong_version["version"] = detail::vrm1_spring_scene_version;
  bool rejected = false;
  try { Scene::decode(wrong_version); }
  catch (const std::invalid_argument &) { rejected = true; }
  check(rejected, "A native spring record must match the imported VRM version");

  const auto live = [&](const Scene &scene) {
    detail::VrmSpringScenePreview playback;
    std::optional<Scene> value;
    for (int i = 0; i < 10; ++i)
      value = detail::vrm_spring_preview(scene, playback, dt, {}, instance);
    if (!value) throw std::runtime_error("Legacy spring preview did not publish");
    std::vector<std::vector<RigMatrix>> poses;
    for (const auto id : imported.objects) {
      const auto &deformation = value->object(id).deformation;
      if (deformation && deformation->skeleton)
        poses.push_back(deformation->skeleton->local_matrices(deformation->pose));
    }
    return poses;
  };
  check(live(authored) != live(reopened), "The shared pose preview evaluates the accepted legacy spring settings");

  const auto subset = detail::emission_export_subset(reopened, imported.objects).encode();
  for (const auto format : {AssetExportFormat::Avatar, AssetExportFormat::EditableAvatar256}) {
    const bool editable = format != AssetExportFormat::Avatar;
    const auto path = out / (editable ? "edited-editable.vrm" : "edited-standard.vrm");
    doc.export_asset(path, format).get();
    const auto result = bytes(path);
    const vrm_derivative_fixture::Source portable(result);
    const auto &j = portable.json;
    const auto &vrm = j.at("extensions").at("VRM");
    Vrm0Metadata::parse(vrm, j.at("nodes").size(), j.at("meshes").size(),
                       j.at("textures").size(), j.at("materials").size());
    const auto &values = vrm.at("secondaryAnimation");
    const auto &exported_sphere = values.at("colliderGroups").at(0).at("colliders").at(0);
    check(values.at("boneGroups").at(0).at("stiffiness") == expected_stiffness &&
          std::abs(exported_sphere.at("offset").at("z").get<double>() - .003) < 1e-8 &&
          exported_sphere.at("extras") == first_sphere.at("extras") && values.at("extras") == spring.at("extras"),
          "Portable VRM carries legacy group and sphere settings and opaque metadata");
    if (editable) {
      const auto native = extract_native_authoring(result);
      check(native && native->encode() == subset, "Editable VRM restores the accepted native avatar subset");
    }
  }
  doc.edit_scene("Restore VRM springs", [object](Scene &work, const auto &stop) {
    detail::replace_vrm_springs(work, object, nullptr, stop);
  });
  check(ready() && doc.copy_scene().encode() == before, "Restore original retires the legacy authoring record");
}

void exercise_structure(const std::vector<uint8_t> &original, const std::filesystem::path &out) {
  using Kind = detail::VrmSpringRecord;
  vrm_derivative_fixture::Source source(original);
  auto &spring = source.json.at("extensions").at("VRM").at("secondaryAnimation");
  spring["boneGroups"][0]["colliderGroups"] = {0, 1};
  spring["boneGroups"][1]["colliderGroups"] = {1, 2};
  spring["colliderGroups"].push_back({{"node", 12}, {"colliders", {detail::vrm0_spring_new_sphere()}},
                                     {"extras", {{"artist", "original head spheres"}}}});
  const auto sphere_count = spring.at("colliderGroups").at(0).at("colliders").size();
  auto &nodes = source.json.at("nodes");
  const auto root = nodes.size(), child = root + 1, alternate = root + 2;
  nodes.at(2).at("children").push_back(root);
  nodes.at(2).at("children").push_back(alternate);
  nodes.push_back({{"name", "Legacy editable root"}, {"translation", {.02, .10, .03}}, {"children", {child}}});
  nodes.push_back({{"name", "Legacy editable tip"}, {"translation", {0, -.05, 0}}});
  nodes.push_back({{"name", "Legacy alternate root"}, {"translation", {-.03, .14, .06}}});
  const auto source_path = out / "source.vrm";
  auto imported = source.import(source_path);
  const auto object = imported.objects.front();
  const auto instance = vrm_derivative_fixture::root(imported);
  imported.scene.select(object);
  const auto before = imported.scene.encode();
  imported.scene.save(out / "original.dsculpt");
  const auto isolate = [&](Scene scene, const char *path) {
    for (const auto id : imported.objects)
      if (id != object) scene.object(id).visible = false;
    scene.save(out / path);
  };
  isolate(imported.scene.snapshot(), "xr-original.dsculpt");
  Document doc;
  doc.replace(std::move(imported.scene));
  const auto ready = [&] { return doc.wait_asset() && doc.wait_mesh() && doc.frame().state->error.empty(); };
  check(ready() && doc.frame().state->can_edit_vrm_spring_structure && !doc.frame().state->can_edit_vrm_constraints,
        "Legacy structure uses the shared editor and retains legacy node authority");
  const auto asset = doc.copy_scene().object(object).appearance->asset;
  const auto candidates = detail::vrm0_spring_root_candidates(spring, asset->nodes);
  check(candidates.at(root) && candidates.at(child) && candidates.at(alternate) &&
        !candidates.at(7) && !candidates.at(8) && !candidates.at(6) && !candidates.at(0),
        "A new root cannot overlap a legacy branch or add a mesh to recursive playback");
  const auto view = [&] { return doc.frame().state->vrm_spring_structure; };
  SpringController xr(doc);
  const auto press = [&](int sector) { xr.sector(sector); };
  const auto open = [&] {
    xr.open(7);
    check(view() && view()->legacy() && doc.frame().state->menu_index == 8 &&
          !doc.frame().state->menu_enabled[3], "OpenXR opens the legacy structure draft with Cancel selected");
  };

  const auto stage = [&] {
    for (const auto sector : {4, 6, 4, 5, 4, 8, 1, 9, 2, 7, 1, 4, 8}) press(sector);
    check(view() && view()->kind == Kind::Chain && view()->changed(),
          "Controller changes stage sphere creation, group deletion and collider linking");
  };
  open(); stage();
  auto expected = spring;
  expected["colliderGroups"][0]["colliders"].push_back(detail::vrm0_spring_new_sphere());
  expected["colliderGroups"].erase(expected["colliderGroups"].begin() + 1);
  expected["boneGroups"][1]["colliderGroups"] = {1};
  check(*view()->draft == expected &&
        expected["colliderGroups"][0]["colliders"].size() == sphere_count + 1,
        "Removing a group compacts links while preserving surviving sphere records and metadata");
  doc.save_async(out / "during-draft.dsculpt").get();
  check(bytes(out / "during-draft.dsculpt") == bytes(out / "original.dsculpt"),
        "Save during the unaccepted structure draft preserves the original");
  press(8);
  check(!view() && doc.copy_scene().encode() == before, "Cancel discards the structural draft");
  open(); stage();
  press(11);
  doc.save_async(out / "controller-accepted.dsculpt").get();
  check(ready(), "The structure worker publishes before ordered Save");
  auto accepted = Scene::load(out / "controller-accepted.dsculpt");
  const auto controller = accepted.encode();
  check(*accepted.group(instance).vrm_springs->springs->source == expected && doc.copy_scene().encode() == controller,
        "Cold Open restores the exact controller-authored spring graph");
  isolate(accepted.snapshot(), "xr-accepted.dsculpt");

  const auto choose = [&](size_t id) {
    const auto picker = view();
    const auto found = std::ranges::find(*picker->candidates, id);
    if (found == picker->candidates->end()) throw std::runtime_error("Missing native node choice");
    const auto target = size_t(found - picker->candidates->begin());
    while (view()->option > target) press(view()->option - target >= 10 ? 2 : 0);
    while (view()->option < target) press(target - view()->option >= 10 ? 3 : 1);
    press(11);
  };
  open();
  press(5); choose(root);
  check(view()->kind == Kind::Chain && view()->record_index() == 2 &&
        view()->record().at("bones") == Json::array({root}), "A single root creates one legacy bone group");
  press(6); press(4);
  check(std::ranges::find(*view()->candidates, child) == view()->candidates->end(),
        "A root already covers its descendants during insertion");
  choose(alternate);
  press(5);
  check(view()->option_count() == 1, "Removing a selected root retains the other roots");
  press(4); choose(alternate);
  press(8); press(10); choose(12);
  press(4); press(5); choose(12);
  press(10); choose(2);
  press(6); press(5);
  check(view()->option_count() == 0 && view()->changed(),
        "A collider group retains its attachment when its last sphere is removed");
  press(4); press(8);
  press(2); press(7); press(0); press(4); press(8);
  const auto graph = *view()->draft;
  check(graph["boneGroups"][2]["bones"] == Json::array({root, alternate}) &&
        graph["boneGroups"][2]["center"] == 12 && graph["boneGroups"][2]["colliderGroups"] == Json::array({2}) &&
        graph["colliderGroups"][2]["node"] == 2 && graph["colliderGroups"][2]["colliders"].size() == 1,
        "The draft carries new roots, a node center, an attached collider group and a group link");
  press(11);
  doc.save_async(out / "accepted.dsculpt").get();
  check(ready() && doc.frame().state->can_preview_springs &&
        doc.frame().state->can_edit_vrm_spring_settings, "The new topology is available to preview and settings");
  const auto reopened = Scene::load(out / "accepted.dsculpt");
  const auto &edit = *reopened.group(instance).vrm_springs;
  check(*edit.springs->source == graph && *edit.model->original_bytes == bytes(source_path) &&
        edit.springs->chains.size() == 3 && edit.springs->chains.back().segments.size() == 3 &&
        edit.springs->chains.back().segments.front().tail == child,
        "Reopen compiles newly assigned roots, implicit children and virtual leaves");
  check(doc.undo() && ready() && doc.copy_scene().encode() == controller &&
        doc.redo() && ready() && doc.copy_scene().encode() == reopened.encode(),
        "One Undo and Redo move between exact accepted structures");
  const auto subset = detail::emission_export_subset(reopened, imported.objects).encode();
  for (const auto format : {AssetExportFormat::Avatar, AssetExportFormat::EditableAvatar256}) {
    const bool editable = format != AssetExportFormat::Avatar;
    const auto path = out / (editable ? "structure-editable.vrm" : "structure.vrm");
    doc.export_asset(path, format).get();
    const auto result = bytes(path);
    const auto portable = vrm_derivative_fixture::Source(result).json;
    const auto &vrm = portable.at("extensions").at("VRM");
    Vrm0Metadata::parse(vrm, portable.at("nodes").size(), portable.at("meshes").size(),
                       portable.at("textures").size(), portable.at("materials").size());
    const auto &springs = vrm.at("secondaryAnimation");
    const auto &added = springs.at("boneGroups").at(2);
    const auto &portable_nodes = portable.at("nodes");
    check(portable_nodes.at(added.at("bones").at(0).get<size_t>()).at("name") == "Legacy editable root" &&
          portable_nodes.at(added.at("bones").at(1).get<size_t>()).at("name") == "Legacy alternate root" &&
          portable_nodes.at(added.at("center").get<size_t>()).at("name") == "J_Bip_C_Head" &&
          added.at("colliderGroups") == Json::array({2}) &&
          portable_nodes.at(springs.at("colliderGroups").at(2).at("node").get<size_t>()).at("name") == "Root",
          "Both portable graphs remap new bone, center and collider attachments to emitted node IDs");
    if (editable) {
      const auto native = extract_native_authoring(result);
      check(native && native->encode() == subset, "Editable VRM restores the accepted structure");
    }
  }
}

void exercise_endpoint(const std::vector<uint8_t> &original, const std::filesystem::path &out) {
  vrm_derivative_fixture::Source source(original);
  auto &spring = source.json.at("extensions").at("VRM").at("secondaryAnimation");
  auto &group = spring.at("boneGroups").at(0);
  group["gravityPower"] = .57;
  group["gravityDir"] = {{"x", .31}, {"y", -.2}, {"z", .14}};
  group["extras"] = {{"artist", "original leaf group"}};
  const auto left = group.at("bones").at(0).get<uint32_t>();
  const auto right = group.at("bones").at(1).get<uint32_t>();
  auto &nodes = source.json.at("nodes");
  const auto leaf = nodes.at(left).at("children").at(0).get<uint32_t>();
  const auto other_leaf = nodes.at(right).at("children").at(0).get<uint32_t>();
  const auto sibling = nodes.size();
  nodes.at(left).at("children").push_back(sibling);
  nodes.push_back({{"name", "Legacy ordered sibling"}, {"translation", {.023, -.07, .034}}});
  const auto input = out / "source.vrm";
  auto imported = source.import(input);
  const auto body = std::ranges::find_if(imported.objects, [&](uint64_t id) {
    const auto &part = imported.scene.object(id);
    return part.appearance && part.appearance->source_node == 1;
  });
  if (body == imported.objects.end()) throw std::runtime_error("Missing weighted legacy body");
  const auto object = *body;
  imported.scene.select(object);
  const auto instance = vrm_derivative_fixture::root(imported);
  const auto before = imported.scene.encode();
  const auto asset = imported.scene.object(object).appearance->asset;
  const auto isolate = [&](Scene scene, const char *path) {
    for (const auto id : imported.objects)
      if (id != object) scene.object(id).visible = false;
    // Keep an editable source selected and isolate the stereo palette from
    // production avatar fragments. The full body is verified separately.
    scene.group(instance).transform.position.x = 5.f;
    scene.save(out / path);
  };
  isolate(imported.scene.snapshot(), "xr-original.dsculpt");
  Document doc;
  doc.replace(std::move(imported.scene));
  const auto ready = [&] { return doc.wait_asset() && doc.wait_mesh() && doc.frame().state->error.empty(); };
  check(ready() && doc.frame().state->can_edit_vrm_spring_structure && doc.frame().state->can_preview_springs,
        "The original weighted VRoid body enables legacy spring authoring");
  doc.save_async(out / "original.dsculpt").get();
  const auto original_scene = doc.copy_scene();
  const auto original_surface = doc.frame().surface;
  auto overlapping = spring;
  overlapping["boneGroups"][1]["bones"].push_back(leaf);
  const auto owners = detail::vrm0_spring_leaf_owners(overlapping, asset->nodes);
  check(owners.at(leaf) == 0 && owners.at(other_leaf) == 0 && owners.at(sibling) == 0 && owners.at(left) == -1,
        "Only simulated source leaves are eligible and an overlap keeps the first owning group");

  SpringController xr(doc);
  const auto view = [&] { return doc.frame().state->vrm_spring_structure; };
  const auto press = [&](int sector) { xr.sector(sector); };
  const auto open = [&] {
    xr.open(7); press(6); press(6);
    check(view() && view()->picker == detail::SpringPicker::LegacyLeaf &&
          *view()->candidates == std::vector<size_t>{leaf, other_leaf, sibling},
          "The controller leaf picker exposes the selected group's original terminal nodes");
    press(11);
    check(view()->page == vrm_spring_endpoint_page && view()->endpoint_parent == leaf &&
          doc.frame().state->menu_index == 8, "The selected source leaf opens a Cancel-default endpoint editor");
  };
  open();
  const auto suggested = detail::default_vrm0_spring_endpoint(*asset, leaf);
  const auto world = AffineTransform(asset->nodes.at(leaf).world).direction(
      {suggested[0], suggested[1], suggested[2]});
  check(view()->endpoint_offset == suggested &&
        std::abs(std::hypot(world[0], world[1], world[2]) - .07) < 1e-8,
        "The default offset reproduces the legacy seven-centimetre direction in parent-local coordinates");
  const auto stage = [&] { for (const auto sector : {5, 5, 0, 6, 4}) press(sector); };
  stage();
  auto expected = suggested;
  expected[0] += .01f; expected[0] += .01f; expected[2] -= .001f;
  check(view()->endpoint_offset == expected && !view()->changed(),
        "Coarse and fine adjustments stage a parent-local value");
  press(8); press(8); press(8);
  check(!view() && doc.copy_scene().encode() == before, "Backing out preserves the original scene exactly");
  open(); stage(); press(11); press(8);
  doc.save_async(out / "during-draft.dsculpt").get();
  check(view()->endpoints.at(leaf) == expected &&
        bytes(out / "during-draft.dsculpt") == bytes(out / "original.dsculpt"),
        "An ordered Save during the structural draft writes the accepted scene");
  press(11);
  const auto path = out / "accepted.dsculpt";
  doc.save_async(path).get();
  check(ready(), "The worker publishes the endpoint before ordered Save");
  const auto accepted_surface = doc.frame().surface;
  check(original_surface->mesh.indices == accepted_surface->mesh.indices &&
        std::ranges::equal(original_surface->mesh.positions, accepted_surface->mesh.positions,
            [](Vec3 a, Vec3 b) { return a.x == b.x && a.y == b.y && a.z == b.z; }),
        "Authoring an endpoint leaves the complete rest mesh identical");
  const auto authored = doc.copy_scene();
  const auto encoded = authored.encode();
  const auto reopened = Scene::load(path);
  isolate(reopened.snapshot(), "xr-accepted.dsculpt");
  const auto &edit = *reopened.group(instance).vrm_springs;
  check(encoded.at("version") == detail::vrm_spring_endpoint_scene_version && encoded.at("payload") == before &&
        reopened.encode() == encoded && edit.endpoints.at(leaf) == expected &&
        *edit.springs->source == spring && *edit.model->original_bytes == bytes(input),
        "Cold Open preserves the exact legacy metadata, original file, and authored endpoint record");
  const auto &segments = edit.springs->chains.front().segments;
  const auto find = [&](uint32_t node) {
    return std::ranges::find_if(segments, [&](const auto &segment) { return segment.head.node == node; });
  };
  const auto original_head = find(left), terminal = find(leaf), implicit = find(sibling), new_leaf = find(uint32_t(nodes.size()));
  check(original_head != segments.end() && terminal != segments.end() && implicit != segments.end() &&
        new_leaf != segments.end() && original_head->tail == leaf && terminal->tail == nodes.size() &&
        !implicit->tail && !new_leaf->tail && terminal < new_leaf && new_leaf < implicit,
        "Compilation extends the selected leaf and preserves the original sibling and implicit tails");
  check(doc.undo() && ready() && doc.copy_scene().encode() == before &&
        doc.redo() && ready() && doc.copy_scene().encode() == encoded,
        "One Undo and Redo move between exact accepted projects");
  for (const auto invalid : {left, 13u}) {
    auto invalid_record = encoded;
    invalid_record["spring_edits"][0]["endpoints"][0]["parent"] = invalid;
    bool rejected = false;
    try { Scene::decode(invalid_record); }
    catch (const std::invalid_argument &) { rejected = true; }
    check(rejected, "Archive validation rejects a branch parent or a leaf outside the simulation");
  }
  const auto pose = [&](const Scene &scene) {
    detail::VrmSpringScenePreview playback;
    const auto frame = detail::vrm_spring_preview(scene, playback, dt, {}, instance);
    const auto &part = (frame ? *frame : scene).object(object);
    const auto &d = part.deformation;
    return d->skeleton->local_matrices(d->pose);
  };
  const auto &joints = reopened.object(object).appearance->source_joint_nodes;
  const auto weighted = std::ranges::find(joints, leaf);
  check(weighted != joints.end() && pose(reopened).at(weighted - joints.begin()) !=
        pose(original_scene).at(weighted - joints.begin()),
        "The newly authored tip changes the original weighted leaf pose");
  const auto baseline = doc.frame().surface;
  doc.toggle_vrm_springs();
  check(ready() && doc.frame().state->spring_preview_instance == instance &&
        !std::ranges::equal(baseline->mesh.positions, doc.frame().surface->mesh.positions,
            [](Vec3 before, Vec3 after) { return length(before - after) < 1e-6f; }),
        "The extended legacy spring changes the hardware-skinned mesh");
  doc.toggle_vrm_springs();
  check(ready() && doc.copy_scene().encode() == encoded, "Stopping playback restores the accepted project");

  const auto subset = detail::emission_export_subset(reopened, imported.objects).encode();
  for (const auto format : {AssetExportFormat::Avatar, AssetExportFormat::EditableAvatar256}) {
    const bool editable = format != AssetExportFormat::Avatar;
    const auto exported = out / (editable ? "endpoint-editable.vrm" : "endpoint.vrm");
    doc.export_asset(exported, format).get();
    const auto result = bytes(exported);
    const auto portable = vrm_derivative_fixture::Source(result).json;
    const auto &vrm = portable.at("extensions").at("VRM");
    const auto &emitted = portable.at("nodes");
    Vrm0Metadata::parse(vrm, emitted.size(), portable.at("meshes").size(),
                       portable.at("textures").size(), portable.at("materials").size());
    const auto &bones = vrm.at("secondaryAnimation").at("boneGroups").at(0).at("bones");
    const auto &roots = emitted.at(bones.at(0).get<size_t>()).at("children");
    const auto &parent = emitted.at(roots.at(0).get<size_t>());
    const auto &child = emitted.at(parent.at("children").at(0).get<size_t>());
    check(bones.size() == group.at("bones").size() && roots.size() == 2 &&
          parent.at("name") == asset->nodes.at(leaf).name &&
          emitted.at(roots.at(1).get<size_t>()).at("name") == "Legacy ordered sibling" &&
          child.at("translation") == expected && !child.contains("mesh") &&
          vrm.at("secondaryAnimation").at("boneGroups").at(0).at("extras") == group.at("extras"),
          "Portable VRM emits the authored child and keeps the original bone roots and branch order");
    if (editable) {
      const auto native = extract_native_authoring(result);
      check(native && native->encode() == subset, "Editable VRM restores the accepted native endpoint subset");
    }
  }
  open(); press(9); press(8); press(11);
  check(ready() && doc.copy_scene().encode() == before, "Removing the endpoint restores the exact implicit-tail project");
  check(doc.undo() && ready() && doc.copy_scene().encode() == encoded, "Undo restores the authored endpoint exactly");

  doc.edit_scene("Add second endpoint", [object, settings = spring, leaf, other_leaf, expected](Scene &work, const auto &stop) {
    detail::replace_vrm_spring_structure(work, object, settings,
        {{leaf, expected}, {other_leaf, {0, -.09f, 0}}}, stop);
  });
  check(ready() && doc.copy_scene().group(instance).vrm_springs->endpoints.size() == 2,
        "Two original leaves can own independent endpoints");
  xr.open(7); press(6); press(5); press(8); press(11);
  check(ready() && !doc.copy_scene().group(instance).vrm_springs->endpoints.contains(leaf) &&
        doc.copy_scene().group(instance).vrm_springs->endpoints.contains(other_leaf),
        "Removing a root retires only the endpoints in its former branch");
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
  if (argc == 4 && std::string_view(argv[1]) == "--edit") {
    exercise_edit(bytes(argv[2]), argv[3]);
    return 0;
  }
  if (argc == 4 && std::string_view(argv[1]) == "--structure") {
    exercise_structure(bytes(argv[2]), argv[3]);
    return 0;
  }
  if (argc == 4 && std::string_view(argv[1]) == "--endpoint") {
    exercise_endpoint(bytes(argv[2]), argv[3]);
    return 0;
  }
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
