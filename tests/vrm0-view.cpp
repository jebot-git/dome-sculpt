// SPDX-License-Identifier: GPL-3.0-or-later
#include "dome/document.hpp"
#include "dome/material-bindings.hpp"
#include "vrm-derivative-fixture.hpp"
#include "vrm0-view.hpp"
#include "vrm1-constraint-preview.hpp"

#include <iostream>
#include <numbers>

namespace {
using namespace dome;
using J = nlohmann::json;
using vrm_derivative_fixture::Source;
constexpr uint32_t face = 0, body = 1, head = 12, left = 13, right = 14;

void check(bool value, const char *description) {
  if (!value) throw std::runtime_error(description);
  std::cout << "PASS " << description << '\n';
}

std::vector<uint8_t> bytes(const std::filesystem::path &path) {
  std::ifstream input(path, std::ios::binary);
  if (!input) throw std::runtime_error("Can't read VRM 0.0 fixture");
  return {std::istreambuf_iterator<char>(input), {}};
}

bool near(double a, double b) { return std::abs(a-b) < .001; }

AffineVector viewer(const detail::SourceRestPose &pose, double yaw, double pitch) {
  constexpr double radians = std::numbers::pi / 180;
  const auto point = AffineTransform(pose.world.at(head)).point({});
  return {point[0] - std::cos(pitch*radians)*std::sin(yaw*radians),
          point[1] - std::sin(pitch*radians),
          point[2] - std::cos(pitch*radians)*std::cos(yaw*radians)};
}

Vec3 xyz(AffineVector p) { return {float(p[0]), float(p[1]), float(p[2])}; }

std::pair<size_t,size_t> corners(const MeshSnapshot &mesh, uint32_t node) {
  size_t shown = 0, total = 0;
  for (const auto &range : mesh.ranges) {
    if (!range.appearance || range.appearance->source_node != int(node)) continue;
    total += range.count;
    if (!range.visible_spans) shown += range.count;
    else for (const auto &span : *range.visible_spans) shown += span.count;
  }
  if (!total) throw std::runtime_error("Missing original mesh node draw ranges");
  return {shown,total};
}

void ready(Document &doc, const char *description) {
  const bool complete = doc.wait_mesh();
  const auto error = doc.frame().state->error;
  if (!error.empty()) throw std::runtime_error(std::string(description) + ": " + error);
  if (!complete) throw std::runtime_error(description);
}

bool positions_match(const MeshSnapshot &a, const MeshSnapshot &b) {
  return std::ranges::equal(a.mesh.positions,b.mesh.positions,
      [](Vec3 p, Vec3 q) { return p.x == q.x && p.y == q.y && p.z == q.z; });
}

void bone_view(Source &source, const std::filesystem::path &out, uint32_t duplicate) {
  const auto &avatar = source.json.at("extensions").at("VRM");
  auto imported = source.import(out / "bone.vrm");
  const auto rig = imported.objects.front();
  imported.scene.select(rig);
  const auto graph = detail::capture_source_rest_graph(imported.scene, rig);
  const auto rest = detail::source_rest_pose(graph);

  auto pose = rest;
  detail::evaluate_vrm0_look_at(graph, pose, avatar, viewer(rest,45,-15), {});
  const auto eye_angles = [&](uint32_t node) {
    const auto delta = (AffineTransform(pose.world.at(node)) * AffineTransform(rest.world.at(node)).inverse()).matrix();
    constexpr double degrees = 180 / std::numbers::pi;
    return std::pair{std::atan2(delta[8],delta[10])*degrees,
                     std::atan2(-delta[9],std::hypot(delta[8],delta[10]))*degrees};
  };
  auto [left_yaw,left_pitch] = eye_angles(left);
  auto [right_yaw,right_pitch] = eye_angles(right);
  check(near(left_yaw,10) && near(right_yaw,4) && near(left_pitch,6) && near(right_pitch,6),
        "Left gaze uses outer Hermite tangents, a distinct inner map and the up range");
  pose = rest;
  detail::evaluate_vrm0_look_at(graph, pose, avatar, viewer(rest,-45,15), {});
  std::tie(left_yaw,left_pitch) = eye_angles(left);
  std::tie(right_yaw,right_pitch) = eye_angles(right);
  check(near(left_yaw,-4) && near(right_yaw,-10) && near(left_pitch,-9) && near(right_pitch,-9),
        "Right gaze reverses the eye maps and uses the down range");

  auto tilted_graph = graph;
  auto tilted = rest;
  const auto rotate = [&](uint32_t node, Quat local_rotation) {
    auto matrix = local_rotation.matrix();
    std::copy(rest.local.at(node).begin()+12,rest.local.at(node).end(),matrix.begin()+12);
    tilted.local.at(node) = matrix;
  };
  constexpr auto half_tilt = std::numbers::pi_v<float> / 12;
  rotate(head,{std::cos(half_tilt),0,std::sin(half_tilt),0});
  rotate(left,{std::cos(half_tilt),0,0,std::sin(half_tilt)});
  detail::evaluate_source_pose_world(graph,tilted,{});
  tilted_graph.rest_local = tilted.local;
  tilted_graph.rest_world = tilted.world;
  constexpr auto yaw_ten_half = std::numbers::pi_v<float> / 36;
  const auto expected = (AffineTransform(tilted.local.at(left)) *
      AffineTransform(Quat{std::cos(yaw_ten_half),0,std::sin(yaw_ten_half),0}.matrix())).matrix();
  const auto check_local = [&](double target_z) {
    auto evaluated = tilted;
    const auto target = AffineTransform(tilted.world.at(head)).point({-1,0,target_z});
    detail::evaluate_vrm0_look_at(tilted_graph,evaluated,avatar,target,{});
    return std::ranges::equal(evaluated.local.at(left),expected,near);
  };
  check(check_local(-1) && check_local(1),
        "A tilted head keeps the original mirrored forward projection and a rotated eye keeps its local gaze axes");

  auto alternate = avatar;
  auto &first = alternate.at("firstPerson");
  first["firstPersonBone"] = left;
  const auto alternate_camera = detail::vrm0_head_camera_frame(graph,rest,alternate);
  check(alternate_camera.origin == AffineTransform(rest.world.at(left)).point({.02,.04,-.09}),
        "A separately assigned first-person node mounts the camera with the legacy local Z convention");
  first["firstPersonBone"] = -1;
  check(detail::vrm0_head_camera_frame(graph,rest,alternate).origin ==
        AffineTransform(rest.world.at(head)).point({.02,.04,-.09}),
        "An unset first-person node falls back to the original humanoid head");
  first.erase("firstPersonBoneOffset");
  first["lookAtTypeName"] = "BlendShape";
  first.erase("lookAtHorizontalOuter");
  pose = rest;
  check(detail::vrm0_head_camera_frame(graph,rest,alternate).origin == AffineTransform(rest.world.at(head)).point({}) &&
        near(detail::evaluate_vrm0_look_at(graph,pose,alternate,viewer(rest,4.5,0),{}).preset.at("lookLeft"),.5),
        "Omitted legacy offset components are zero and omitted range maps use native legacy defaults");

  Document doc;
  doc.replace(std::move(imported.scene));
  ready(doc, "Publish the legacy avatar in the mesh worker");
  check(doc.frame().state->can_preview_vrm_visibility && doc.frame().state->can_preview_vrm_gaze,
        "The existing frontend capability flags admit legacy VRM");
  const auto authored = doc.frame().surface;
  doc.save_async(out / "original.dsculpt").get();
  doc.toggle_vrm_visibility(VrmVisibilityMode::FirstPerson);
  ready(doc, "First-person preview");
  const auto first_view = doc.frame().surface;
  const auto [visible,total] = corners(*first_view,body);
  check(corners(*first_view,face).first == 0 && corners(*first_view,duplicate).first == 0 &&
        visible > 0 && visible < total && first_view->mesh.indices == authored->mesh.indices,
        "Legacy annotations affect both nodes sharing the same mesh and Auto erases only head-weighted body triangles");
  doc.toggle_vrm_visibility(VrmVisibilityMode::ThirdPerson);
  ready(doc, "Third-person preview");
  for (const auto node : {face,body,duplicate}) {
    const auto [shown,count] = corners(*doc.frame().surface,node);
    check(shown == count, "Third person restores the corresponding original source mesh ranges");
  }
  doc.toggle_vrm_visibility(VrmVisibilityMode::HeadCamera);
  ready(doc, "Mounted legacy head camera");
  const auto frame = doc.frame();
  const auto *mounted = frame.head_camera();
  const auto point = AffineTransform(rest.world.at(head)).point({.02,.04,-.09});
  const auto facing = mounted ? ob::rotate(mounted->orientation, ob::Vec3{0,0,-1}) : ob::Vec3{};
  check(mounted && length(xyz(point)-Vec3{mounted->position.x,mounted->position.y,mounted->position.z}) < 1e-5f &&
        near(facing.z,-1) && corners(*frame.surface, duplicate).first == 0 && !doc.object_editable(rig),
        "The worker mounts the legacy camera facing -Z and uses the first-person mask");
  doc.save_async(out / "camera.dsculpt").get();
  check(bytes(out / "camera.dsculpt") == bytes(out / "original.dsculpt"),
        "Save during legacy camera preview writes the exact authored project");
  doc.toggle_vrm_visibility(VrmVisibilityMode::Authored);
  ready(doc, "Restore the authored viewport");
  const auto target = xyz(viewer(rest,45,-15));
  doc.toggle_vrm_gaze(VrmGazeViewer::Desktop, {target.x,target.y,target.z});
  ready(doc, "Legacy bone gaze through the document worker");
  check(doc.frame().state->vrm_gaze && !doc.object_editable(rig) &&
        !positions_match(*doc.frame().surface,*authored),
        "The viewer drives the detached legacy skin and blocks authoring during preview");
  doc.stop_vrm_gaze();
  ready(doc, "Restore the authored bone pose");
  check(doc.object_editable(rig) && positions_match(*doc.frame().surface,*authored),
        "Stopping bone gaze restores exact authored geometry");

  auto scene = doc.copy_scene();
  // Isolate the original camera owner from the overlapping VRoid primitives
  // already exercised by the visibility and source-identity assertions.
  for (const auto &object : scene.objects())
    if (object.appearance && object.id != rig) scene.object(object.id).visible = false;
  Mesh marker;
  marker.positions = {{-.34f,-.21f,0},{.34f,-.21f,0},{.34f,.21f,0},{-.34f,.21f,0}};
  marker.normals.assign(4, {0,0,1});
  marker.uv = {{0,0},{1,0},{1,1},{0,1}};
  marker.indices = {0,1,2,0,2,3};
  auto &target_marker = scene.object(scene.add("Head camera calibration marker", Volume{}));
  target_marker.mesh_active = true;
  target_marker.painted = std::make_shared<PaintedMesh>(std::move(marker),64);
  target_marker.transform.position = {float(point[0]),float(point[1]),float(point[2]-1.65)};
  target_marker.material.unlit = true;
  target_marker.material.color = {1,0,1,1};
  target_marker.material.alpha = Material::AlphaMode::Opaque;
  scene.select(rig);
  scene.save(out / "head-camera-xr.dsculpt");
}

void blend_view(Source &source, const std::filesystem::path &out, uint32_t duplicate) {
  auto &avatar = source.json.at("extensions").at("VRM");
  auto &first = avatar.at("firstPerson");
  first["lookAtTypeName"] = "BlendShape";
  first["lookAtHorizontalOuter"] = {{"xRange",45}, {"yRange",.8}};
  first["lookAtVerticalUp"] = {{"xRange",15}, {"yRange",1}};
  auto &groups = avatar.at("blendShapeMaster").at("blendShapeGroups");
  const auto name = source.json.at("materials").at(0).at("name");
  groups.push_back({{"name","Left"}, {"presetName","lookleft"}, {"binds", {{{"mesh",0},{"index",37},{"weight",60}}}},
                    {"materialValues", {{{"materialName",name},{"propertyName","_Color"},{"targetValue",{.25,.5,.75,1}}},
                                        {{"materialName",name},{"propertyName","_MainTex_ST_S"},{"targetValue",{1.25,8,.25,17}}}}}});
  groups.push_back({{"name","Up"}, {"presetName","lookup"}, {"isBinary",true},
                    {"binds", {{{"mesh",0},{"index",37},{"weight",20}}}},
                    {"materialValues", {{{"materialName",name},{"propertyName","_MainTex_ST_T"},{"targetValue",{9,.75,16,.125}}}}}});
  auto imported = source.import(out / "blend.vrm");
  const auto rig = imported.objects.front();
  imported.scene.select(rig);
  const auto graph = detail::capture_source_rest_graph(imported.scene,rig);
  const auto rest = detail::source_rest_pose(graph);
  const auto instance = vrm_derivative_fixture::root(imported);
  const auto target = xyz(viewer(rest,45,-15));
  const auto posed = detail::vrm1_gaze_preview(imported.scene,instance,target,{});
  check(bool(posed), "Legacy gaze detaches the authenticated mesh instance");
  size_t originals = 0, clones = 0, colors = 0;
  for (const auto &object : posed->objects()) {
    if (!object.appearance) continue;
    const auto node = object.appearance->source_node;
    if (node != int(face) && node != int(duplicate)) continue;
    if (node == int(face)) ++originals;
    else ++clones;
    const auto &before = imported.scene.object(object.id);
    const auto at = std::ranges::find(object.appearance->source_morph_targets,37u);
    const auto index = size_t(at-object.appearance->source_morph_targets.begin());
    check(at != object.appearance->source_morph_targets.end() &&
          near(object.deformation->morph_weights.at(index),.68) &&
          object.painted->mesh_owner() == before.painted->mesh_owner() &&
          object.painted->source_maps() == before.painted->source_maps() &&
          object.painted->revision() == before.painted->revision(),
          "Each sharing primitive composes percent and binary gaze binds without changing paint");
    if (object.appearance->source_material != 0) continue;
    const auto initial = before.material_bindings->material.parameters.base_color[0];
    const auto value = object.material_bindings->material.parameters.base_color[0];
    check(near(value,initial + (.25-initial)*.8), "Legacy MToon source-name color bind applies with the same gaze weight");
    const auto &old_uv = before.material_bindings->material.textures[size_t(MToonSlot::Base)];
    const auto &new_uv = object.material_bindings->material.textures[size_t(MToonSlot::Base)];
    check(near(new_uv.scale[0],1 + .2*old_uv.scale[0]), "Legacy horizontal texture scale is weighted independently");
    check(near(new_uv.offset[0],.2 + .2*old_uv.offset[0]) && near(new_uv.scale[1],.75) && near(new_uv.offset[1],.125),
          "Horizontal and vertical eye texture binds preserve their axes and convert Unity V");
    ++colors;
  }
  check(originals > 1 && originals == clones && colors == 2,
        "The original face and its clone both retain all source primitives and typed materials");
  Document doc;
  doc.replace(std::move(imported.scene));
  ready(doc,"Publish legacy blend-shape fixture");
  doc.save_async(out / "blend-before.dsculpt").get();
  const auto initial = doc.frame().surface;
  doc.toggle_vrm_gaze(VrmGazeViewer::Headset, {target.x,target.y,target.z});
  ready(doc,"Apply viewer-driven blend-shape gaze");
  check(doc.frame().state->vrm_gaze && !positions_match(*doc.frame().surface,*initial),
        "The shared headset viewer publishes the GPU-morphed legacy geometry");
  doc.save_async(out / "blend-preview.dsculpt").get();
  doc.stop_vrm_gaze();
  ready(doc,"Restore the authored blend-shape preview");
  check(bytes(out / "blend-before.dsculpt") == bytes(out / "blend-preview.dsculpt") &&
        positions_match(*doc.frame().surface,*initial),
        "Save and stopping preserve the original expressions, mesh and paint exactly");
}
}

int main(int argc, char **argv) try {
  if (argc != 3) throw std::runtime_error("Expected a CC0 VRoid base and an output directory");
  Source source(bytes(argv[1]));
  auto &nodes = source.json.at("nodes");
  const auto duplicate = uint32_t(nodes.size());
  auto clone = nodes.at(face);
  clone["name"] = "Second node sharing the original face mesh";
  nodes.push_back(std::move(clone));
  source.json.at("scenes").at(0).at("nodes").push_back(duplicate);
  auto &first = source.json.at("extensions").at("VRM").at("firstPerson");
  first["firstPersonBoneOffset"] = {{"x",.02},{"y",.04},{"z",.09}};
  first["meshAnnotations"] = {{{"mesh",0},{"firstPersonFlag","ThirdPersonOnly"}}};
  first["lookAtHorizontalInner"] = {{"xRange",90},{"yRange",8}};
  first["lookAtHorizontalOuter"] = {{"xRange",90},{"yRange",40},{"curve",{0,0,0,0,1,1,2,0}}};
  first["lookAtVerticalUp"] = {{"xRange",30},{"yRange",12}};
  first["lookAtVerticalDown"] = {{"xRange",30},{"yRange",18}};
  bone_view(source,argv[2],duplicate);
  blend_view(source,argv[2],duplicate);
  return 0;
} catch (const std::exception &error) {
  std::cerr << error.what() << '\n';
  return 1;
}
