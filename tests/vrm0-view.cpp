// SPDX-License-Identifier: GPL-3.0-or-later
#include "dome/document.hpp"
#include "dome/creation.hpp"
#include "dome/import-image.hpp"
#include "dome/material-bindings.hpp"
#include "dome/native-authoring.hpp"
#include "dome/native-scene-append.hpp"
#include "dome/vrm.hpp"
#include "creator-rig-preview.hpp"
#include "emission-export.hpp"
#include "vrm-derivative-fixture.hpp"
#include "vrm0-curve.hpp"
#include "vrm0-view.hpp"
#include "vrm-meta-edit.hpp"
#include "vrm-meta-xr-fixture.hpp"
#include "vrm1-constraint-preview.hpp"
#include "vrm1-metadata.hpp"
#include "vrm1-view-edit.hpp"
#include "vrm1-view-xr.hpp"

#include <iostream>
#include <numbers>
#include <set>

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

struct LegacyController {
  Document &doc;
  SpatialFrame frame;

  explicit LegacyController(Document &target) : doc(target) {
    frame.focused = frame.head_valid = true;
    frame.head.position = {0,1.6f,0};
    frame.hands[1].tracked.valid = true;
    frame.hands[1].tracked.grip.position = {0,1.48f,-.5f};
  }
  void send(float x = 0, float y = 0, bool clicked = false) {
    ++frame.sequence;
    frame.time += .05;
    auto &hand = frame.hands[1];
    hand.x = x;
    hand.y = y;
    hand.joystick = clicked;
    doc.submit(frame);
    if (!doc.wait_input()) throw std::runtime_error("Legacy view controller timed out");
  }
  void press(int sector) {
    const auto angle = sector * std::numbers::pi_v<float> / 6;
    send(std::cos(angle),std::sin(angle));
    send(std::cos(angle),std::sin(angle),true);
    send();
  }
  void begin() {
    send(); send(0,0,true); send(); press(9); press(9); press(2); press(2);
    check(doc.frame().state->vrm_view_settings && doc.frame().state->vrm_view_settings->legacy(),
          "The real shared OpenXR menu opens a controller draft for legacy VRM");
  }
};

void save_isolated_replay(Scene scene, uint64_t object, const std::filesystem::path &path) {
  // Keep the source graph while removing overlaps from the stereo comparison.
  for (const auto &part : scene.objects())
    if (part.appearance && part.id != object) scene.object(part.id).visible = false;
  scene.save(path);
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

void author_meta(Source &source, const std::filesystem::path &out) {
  auto &original_meta = source.json.at("extensions").at("VRM").at("meta");
  original_meta["texture"] = -1;
  original_meta["extras"] = {{"owner", "Original 日本語"}, {"opaque", {3, 5, 7}}};
  const auto thumb = Image{12, 8, std::vector<uint8_t>(12 * 8 * 4, 201)}.png();
  while (source.bin.size() % 4) source.bin.push_back(0);
  const auto offset = source.bin.size();
  source.bin.insert(source.bin.end(), thumb.begin(), thumb.end());
  const auto view = source.json.at("bufferViews").size();
  source.json.at("bufferViews").push_back({{"buffer", 0}, {"byteOffset", offset}, {"byteLength", thumb.size()}});
  const auto image = source.json.at("images").size();
  source.json.at("images").push_back({{"bufferView", view}, {"mimeType", "image/png"}, {"name", "Legacy publication"}});
  const auto texture = source.json.at("textures").size();
  const auto sampler = source.json.at("samplers").size();
  source.json.at("samplers").push_back({{"wrapS", 33071}, {"wrapT", 33648}});
  source.json.at("textures").push_back({{"source", image}, {"sampler", sampler}});
  const auto source_path = out / "source.vrm";
  auto imported = source.import(source_path);
  const auto object = imported.objects.front();
  imported.scene.select(object);
  const auto instance = detail::vrm_meta_edit_instance(imported.scene, imported.scene.active());
  const auto model = detail::vrm_meta_source_model(imported.scene, instance);
  check(instance && model && *model->asset->vrm_meta == original_meta,
        "VRM0 import retains the exact original license metadata and no-thumbnail sentinel");
  auto view_settings = *model->asset->vrm_view;
  view_settings["firstPerson"]["firstPersonBoneOffset"]["x"] = .015;
  detail::replace_vrm_view(imported.scene, object, view_settings);
  const auto baseline = imported.scene.encode();
  Document doc;
  doc.replace(imported.scene);
  ready(doc, "Publish the legacy metadata fixture");
  const auto clean = [&] { return doc.wait_asset() && doc.wait_mesh() && doc.frame().state->error.empty(); };
  doc.save_async(out / "original.dsculpt").get();
  check(clean() && doc.frame().state->can_edit_vrm_meta && !doc.frame().state->can_edit_vrm_constraints,
        "The universal menu admits legacy metadata while preserving the version-specific constraint gate");
  auto amended = original_meta;
  amended.update(J{{"title", "Polární hvězda 月"}, {"version", "2.1"}, {"author", "Eva Nováková アトリエ"},
      {"contactInformation", "https://example.org/studio"}, {"reference", "Creator credit\nSource notice"},
      {"texture", texture}, {"allowedUserName", "ExplicitlyLicensedPerson"}, {"violentUssageName", "Disallow"},
      {"sexualUssageName", "Disallow"}, {"commercialUssageName", "Allow"}, {"licenseName", "Other"},
      {"otherPermissionUrl", "https://example.org/permissions"}, {"otherLicenseUrl", "https://example.org/license"}});
  const auto apply = [&](J value) {
    doc.edit_scene("Edit legacy metadata", [object, metadata = std::move(value)](Scene &work, const auto &stop) {
      detail::replace_vrm_meta(work, object, metadata, stop);
    }, doc.draft_scene().source);
  };
  apply(amended);
  const auto native_path = out / "edited.dsculpt";
  doc.save_async(native_path).get();
  check(clean(), "Publish the metadata edit before ordered Save");
  const auto accepted = doc.copy_scene();
  const auto archive = accepted.encode();
  check(archive.at("version") == detail::vrm_meta_scene_version && archive.at("payload") == baseline &&
        Scene::load(native_path).encode() == archive && *model->original_bytes == bytes(source_path),
        "Cold Open preserves the variant-aware archive, opaque fields, view edit and original source bytes");
  check(doc.undo() && clean() && doc.copy_scene().encode() == baseline &&
        doc.redo() && clean() && doc.copy_scene().encode() == archive, "Legacy metadata is one exact Undo and Redo step");
  auto old_envelope = archive;
  old_envelope["version"] = detail::vrm1_meta_scene_version;
  bool version_guard = false;
  try { (void)Scene::decode(old_envelope); } catch (const std::invalid_argument &) { version_guard = true; }
  check(version_guard, "A legacy edit cannot masquerade as an older VRM 1.0 metadata envelope");
  auto invalid = amended;
  invalid.erase("otherLicenseUrl");
  apply(std::move(invalid));
  check(doc.wait_asset() && !doc.frame().state->error.empty() && doc.copy_scene().encode() == archive,
        "A missing Other license URL leaves the accepted native project exact");
  const std::array subset_ids{object};
  const auto base_part = detail::emission_export_subset(imported.scene, subset_ids);
  const auto edited_part = detail::emission_export_subset(accepted, subset_ids);
  const auto appended = append_native_scene(base_part, edited_part);
  const auto copied_root = detail::vrm_meta_edit_instance(appended.scene, appended.scene.active());
  check(copied_root && copied_root != instance && !appended.scene.group(instance).vrm_meta &&
        appended.scene.group(copied_root).vrm_meta && appended.scene.group(copied_root).vrm_meta->metadata == amended,
        "Appended avatars sharing the same legacy source keep independent metadata");
  std::vector<uint64_t> ids;
  for (const auto &part : accepted.export_surfaces()) ids.push_back(part.id);
  const auto expected = detail::emission_export_subset(accepted, ids).encode();
  for (const auto mode : {AssetExportFormat::Avatar, AssetExportFormat::EditableAvatar256}) {
    const bool editable = mode == AssetExportFormat::EditableAvatar256;
    const auto path = out / (editable ? "edited-editable.vrm" : "edited.vrm");
    doc.export_asset(path, mode).get();
    const auto exported = bytes(path);
    const Source portable(exported);
    auto emitted_meta = portable.json.at("extensions").at("VRM").at("meta");
    const auto &t = portable.json.at("textures").at(emitted_meta.at("texture").get<size_t>());
    const auto &image = portable.json.at("images").at(t.at("source").get<size_t>());
    const auto &buffer = portable.json.at("bufferViews").at(image.at("bufferView").get<size_t>());
    const auto &sampler = portable.json.at("samplers").at(t.at("sampler").get<size_t>());
    const auto pixels = std::span(portable.bin).subspan(buffer.value("byteOffset", size_t(0)), buffer.at("byteLength").get<size_t>());
    emitted_meta["texture"] = texture;
    check(emitted_meta == amended && sampler.at("wrapS") == 33071 && sampler.at("wrapT") == 33648 &&
          std::ranges::equal(pixels, thumb), "Portable VRM0 preserves legacy metadata and the chosen texture, sampler and image bytes");
    if (editable) {
      const auto native = extract_native_authoring(exported);
      check(native && native->encode() == expected, "Editable VRM0 restores the exact authored legacy subset");
    }
  }
  apply(original_meta);
  check(clean() && doc.copy_scene().encode() == baseline, "Restore Source brings back the original thumbnail sentinel and legacy fields");

  const auto thumbnail_file = out / "external.png";
  const auto imported_png = Image{13, 9, std::vector<uint8_t>(13 * 9 * 4, 183)}.png();
  {
    std::ofstream stream(thumbnail_file, std::ios::binary);
    stream.write(reinterpret_cast<const char *>(imported_png.data()), std::streamsize(imported_png.size()));
  }
  auto uploaded_meta = amended;
  uploaded_meta.erase("texture");
  doc.edit_scene("Import legacy thumbnail", [=](Scene &work, const auto &stop) {
    auto thumbnail = detail::load_vrm_thumbnail(thumbnail_file, stop);
    detail::replace_vrm_meta(work, object, uploaded_meta, stop, std::move(thumbnail));
  }, doc.draft_scene().source);
  const auto uploaded_project = out / "thumbnail.dsculpt";
  doc.save_async(uploaded_project).get();
  check(clean(), "The legacy worker accepts a rectangular standalone PNG");
  std::filesystem::remove(thumbnail_file);
  const auto uploaded = Scene::load(uploaded_project);
  const auto uploaded_archive = uploaded.encode();
  check(uploaded_archive.at("version") == detail::vrm_thumbnail_scene_version &&
        uploaded_archive.at("payload") == baseline && uploaded_archive == doc.copy_scene().encode() &&
        uploaded.group(instance).vrm_meta->thumbnail->bytes == imported_png,
        "Legacy Cold Open retains the archived image independent of the disk file");
  const auto uploaded_subset = detail::emission_export_subset(uploaded, ids).encode();
  for (const auto mode : {AssetExportFormat::Avatar, AssetExportFormat::EditableAvatar256}) {
    const bool editable = mode == AssetExportFormat::EditableAvatar256;
    const auto path = out / (editable ? "thumbnail-editable.vrm" : "thumbnail.vrm");
    doc.export_asset(path, mode).get();
    const auto exported = bytes(path);
    const Source portable(exported);
    auto emitted_meta = portable.json.at("extensions").at("VRM").at("meta");
    const auto &t = portable.json.at("textures").at(emitted_meta.at("texture").get<size_t>());
    const auto &image = portable.json.at("images").at(t.at("source").get<size_t>());
    const auto &buffer = portable.json.at("bufferViews").at(image.at("bufferView").get<size_t>());
    const auto &sampler = portable.json.at("samplers").at(t.at("sampler").get<size_t>());
    const auto pixels = std::span(portable.bin).subspan(buffer.value("byteOffset", size_t(0)), buffer.at("byteLength").get<size_t>());
    emitted_meta.erase("texture");
    check(emitted_meta == uploaded_meta && image.at("mimeType") == "image/png" &&
          sampler.at("wrapS") == 33071 && sampler.at("wrapT") == 33071 && std::ranges::equal(pixels, imported_png),
          "VRM 0.0 export addresses the exact imported PNG through a clamp-sampled texture");
    if (editable) {
      const auto native = extract_native_authoring(exported);
      check(native && native->encode() == uploaded_subset, "Editable VRM 0.0 retains the independent thumbnail owner");
    }
  }
  vrm_meta_fixture::exercise(doc, out / "original.dsculpt", true, check);
}

void author_creator_meta(const std::filesystem::path &out, std::string_view baseline = "vroid-beta-female",
                         bool convert = false) {
  std::filesystem::create_directories(out);
  Scene scene;
  scene.active().visible = false;
  auto controls = humanoid_baseline_defaults(baseline);
  if (baseline == "vroid-beta-male") {
    controls.anime = .25f;
    controls.leg_length = .18f;
  }
  const auto root = append_humanoid(scene, controls, "Legacy avatar", {}, 64);
  const auto object = scene.active().id;
  const auto model = detail::vrm_meta_source_model(scene, root);
  check(model && detail::vrm_meta_edit_instance(scene, scene.active()) == root,
        "A native VRoid creator avatar authenticates model metadata from its grouped parts");
  const auto &source = *model->asset->vrm_meta;
  auto edit = source;
  edit["title"] = "Native creator 夜";
  edit["author"] = "Native author";
  detail::replace_vrm_meta(scene, object, edit);
  const auto original_path = out / "creator.dsculpt";
  scene.save(original_path);
  const auto reopened = Scene::load(original_path);
  check(reopened.encode() == scene.encode() && reopened.group(root).vrm_meta->metadata == edit,
        "Cold Open recovers a creator-owned metadata overlay");
  const auto standard = out / "creator.vrm";
  export_vrm(reopened.export_surfaces(), standard);
  const Source portable(bytes(standard));
  const auto &meta = portable.json.at("extensions").at("VRM").at("meta");
  check(meta.at("title") == edit.at("title") && meta.at("author") == edit.at("author") &&
        meta.at("licenseName") == source.at("licenseName"), "The native avatar's portable VRM carries its edited identity and original license");
  Document doc;
  doc.replace(reopened);
  ready(doc, "Publish the reopened creator avatar for editable export");
  const auto editable = out / "creator-editable.vrm";
  doc.export_asset(editable, AssetExportFormat::EditableAvatar256).get();
  const auto native = extract_native_authoring(bytes(editable));
  std::vector<uint64_t> ids;
  for (const auto &part : reopened.export_surfaces()) ids.push_back(part.id);
  check(native && native->encode() == detail::emission_export_subset(reopened, ids).encode(),
        "Editable VRM0 restores the grouped creator recipe and publication metadata");

  if (!convert) return;
  check(doc.frame().state->can_export_creator_vrm1, "The document admits explicit VRM 1.0 export for a creator avatar");
  const auto modern_path = out / "creator-vrm1.vrm";
  doc.export_asset(modern_path, AssetExportFormat::CreatorVrm1).get();
  const Source modern(bytes(modern_path));
  detail::validate_vrm1_metadata(modern.json, {}, true);
  const auto &modern_vrm = modern.json.at("extensions").at("VRMC_vrm");
  const auto &modern_meta = modern_vrm.at("meta");
  const auto &bones = modern_vrm.at("humanoid").at("humanBones");
  const auto scene_root = modern.json.at("scenes").at(0).at("nodes").at(0).get<size_t>();
  const auto &orientation = modern.json.at("nodes").at(scene_root);
  check(modern.bin.size() >= portable.bin.size() &&
        std::ranges::equal(std::span(modern.bin).first(portable.bin.size()), portable.bin) &&
        orientation.at("rotation") == J::array({0, 1, 0, 0}) &&
        orientation.at("children") == portable.json.at("scenes").at(0).at("nodes") &&
        bones.contains("leftThumbMetacarpal") && bones.contains("leftThumbProximal") &&
        !bones.contains("leftThumbIntermediate"), "VRM 1.0 keeps the geometry bytes and uses a +Z avatar root and modern thumb roles");
  check(modern_meta.at("name") == edit.at("title") && modern_meta.at("authors") == J::array({edit.at("author")}) &&
        modern_meta.at("licenseUrl") == detail::vrm1_public_license_url &&
        modern_meta.at("otherLicenseUrl") == "https://creativecommons.org/publicdomain/zero/1.0/",
        "VRM 1.0 preserves the creator identity and publishes its CC0 license in the modern metadata");
  const auto &extensions = modern.json.at("extensions");
  if (baseline == "vroid-beta-female") {
    const auto &springs = extensions.at("VRMC_springBone").at("springs");
    std::set<size_t> simulated;
    bool disjoint = true;
    for (const auto &spring : springs) for (const auto &joint : spring.at("joints"))
      disjoint &= simulated.insert(joint.at("node").get<size_t>()).second;
    check(disjoint && springs.size() >= 8, "Creator spring migration retains every disjoint chain and its explicit terminal joint");
  }
  check(modern_vrm.at("lookAt").at("type") == "bone" &&
        modern_vrm.at("expressions").at("preset").contains("surprised") &&
        modern.json.at("materials").at(0).at("extensions").contains("VRMC_materials_mtoon") &&
        !extensions.contains("VRM"), "Creator VRM 1.0 includes typed MToon, eye ranges and expressions");
  const auto decoded_texture = [](const Source &file, size_t texture) {
    const auto &image = file.json.at("images").at(file.json.at("textures").at(texture).at("source").get<size_t>());
    const auto &range = file.json.at("bufferViews").at(image.at("bufferView").get<size_t>());
    const auto pixels = std::span(file.bin).subspan(range.value("byteOffset", size_t(0)), range.at("byteLength").get<size_t>());
    return decode_import_image({"", image.at("mimeType").get<std::string>(), {}, {pixels.begin(), pixels.end()}},
                               16 * 1024 * 1024);
  };
  bool outline_mask_checked = false;
  const auto &legacy_materials = portable.json.at("extensions").at("VRM").at("materialProperties");
  for (size_t i = 0; i < legacy_materials.size(); ++i) {
    const auto texture = legacy_materials[i].at("textureProperties").value("_OutlineWidthTexture", -1);
    if (texture < 0) continue;
    const auto &mtoon = modern.json.at("materials").at(i).at("extensions").at("VRMC_materials_mtoon");
    const auto old_mask = decoded_texture(portable, size_t(texture));
    const auto new_mask = decoded_texture(modern, mtoon.at("outlineWidthMultiplyTexture").at("index").get<size_t>());
    bool match = old_mask.width == new_mask.width && old_mask.height == new_mask.height;
    for (size_t pixel = 0; match && pixel < old_mask.rgba.size(); pixel += 4) {
      const auto expected = std::lround(255 * mtoon_srgb_to_linear(old_mask.rgba[pixel] / 255.f));
      match &= new_mask.rgba[pixel + 1] == expected;
    }
    check(match, "The MToon outline mask preserves sampled width in its VRM 1.0 linear green channel");
    outline_mask_checked = true;
  }
  check(outline_mask_checked, "The baseline exercises the nonconstant outline mask");
  const auto modern_editable = out / "creator-editable-vrm1.vrm";
  doc.export_asset(modern_editable, AssetExportFormat::EditableCreatorVrm1).get();
  const auto modern_package = bytes(modern_editable);
  const auto modern_native = extract_native_authoring(modern_package);
  check(modern_native && modern_native->encode() == native->encode() &&
        Source(modern_package).json.at("extensions").contains("VRMC_vrm"),
        "Editable VRM 1.0 restores the exact creator recipe and legacy source bytes");

  if (baseline == "vroid-beta-female") {
    const auto controller_project = out / "controller.dsculpt";
    std::filesystem::copy_file(original_path, controller_project, std::filesystem::copy_options::overwrite_existing);
    doc.open(controller_project);
    ready(doc, "Open the creator project for the controller export");
    LegacyController controls(doc);
    controls.send(); controls.send(0, 0, true); controls.send();
    controls.press(9); controls.press(9); controls.press(2);
    check(doc.frame().state->menu_page == vrm_additional_view_page && doc.frame().state->menu_enabled[4],
          "The controller exposes VRM 1.0 export for the native creator");
    controls.press(4);
    doc.save_async(out / "controller-ordered.dsculpt").get();
    check(bytes(out / "controller-vrm1.vrm") == bytes(modern_path) &&
          Scene::load(out / "controller-ordered.dsculpt").encode() == reopened.encode(),
          "The controller uses the same export transaction and preserves the ordered project Save");

    Document imported;
    imported.import_asset(modern_path, 64);
    ready(imported, "Import the Standard creator VRM 1.0 as an ordinary editable avatar");
    const auto imported_scene = imported.copy_scene();
    const auto id = detail::vrm_meta_edit_instance(imported_scene, imported_scene.active());
    const auto source = detail::vrm_meta_source_model(imported_scene, id);
    check(source && source->asset->avatar_version == ImportedAvatarVersion::Vrm1 &&
          source->asset->vrm_meta && source->asset->vrm_meta->at("name") == edit.at("title"),
          "Standard VRM 1.0 reopens with its own modern source and publication metadata");
  }

  auto restricted = edit;
  restricted["licenseName"] = "Redistribution_Prohibited";
  detail::replace_vrm_meta(scene, object, restricted);
  doc.replace(std::move(scene));
  ready(doc, "Publish the native avatar with an explicitly restricted license");
  bool refused = false;
  const auto original_bytes = bytes(modern_path);
  try { doc.export_asset(modern_path, AssetExportFormat::CreatorVrm1).get(); }
  catch (const std::invalid_argument &error) { refused = std::string_view(error.what()).find("must be CC0") != std::string_view::npos; }
  check(refused && bytes(modern_path) == original_bytes,
        "VRM 1.0 conversion refuses a restricted license and preserves the existing destination");
}

void author_creator_vrm1_meta(const std::filesystem::path &out) {
  std::filesystem::create_directories(out);
  Scene scene;
  scene.active().visible = false;
  const auto group = append_humanoid(scene, HumanoidControls{}, "Creator publication", {}, 64);
  const auto object = scene.active().id;
  const auto model = detail::vrm_meta_source_model(scene, group);
  auto legacy = *model->asset->vrm_meta;
  legacy["title"] = "Legacy publication";
  legacy["author"] = "Legacy author";
  detail::replace_vrm_meta(scene, object, legacy);
  const auto initial = out / "creator.dsculpt";
  scene.save(initial);
  const auto legacy_archive = scene.encode();
  const auto inherited = detail::vrm_meta_editor_source(scene, scene.active(), true);
  check(!inherited.legacy && inherited.initial->at("name") == legacy.at("title") &&
        inherited.initial->at("authors") == J::array({legacy.at("author")}),
        "Creator VRM 1.0 starts with independent modern fields seeded from the legacy publication");

  auto publication = *inherited.initial;
  publication.update(J{{"name", "Modern creator 月"}, {"authors", {"Eva Green", "月子"}},
      {"copyrightInformation", "Original character design"}, {"references", {"https://example.test/credits"}},
      {"thirdPartyLicenses", "CC0 base; independently published outfit"}, {"creditNotation", "required"},
      {"commercialUsage", "personalProfit"}, {"allowRedistribution", false}, {"modification", "allowModification"},
      {"allowPoliticalOrReligiousUsage", true}, {"allowAntisocialOrHateUsage", false},
      {"otherLicenseUrl", "https://example.test/terms"}});
  publication.erase("thumbnailImage");
  const auto path = out / "cover.png";
  const auto cover = Image{19, 19, std::vector<uint8_t>(19 * 19 * 4, 176)}.png();
  {
    std::ofstream file(path, std::ios::binary);
    file.write(reinterpret_cast<const char *>(cover.data()), std::streamsize(cover.size()));
  }
  Document doc;
  doc.open(initial);
  const auto settled = [&] { return doc.wait_asset() && doc.wait_mesh() && doc.frame().state->error.empty(); };
  check(settled() && doc.frame().state->can_edit_creator_vrm1_meta, "The document makes the creator VRM 1.0 publication editor available");
  doc.edit_scene("Edit creator VRM 1.0 metadata", [=](Scene &work, const auto &stop) {
    detail::replace_creator_vrm1_meta(work, object, &publication, stop, detail::load_vrm_thumbnail(path, stop));
  }, doc.draft_scene().source);
  const auto project = out / "publication.dsculpt";
  doc.save_async(project).get();
  check(settled(), "Ordered native Save records the modern publication and imported cover");
  std::filesystem::remove(path);
  const auto cold = Scene::load(project);
  const auto both = cold.encode();
  check(both.at("version") == detail::creator_vrm1_meta_scene_version &&
        cold.group(group).creator_vrm1_meta->metadata == publication &&
        cold.group(group).creator_vrm1_meta->thumbnail->bytes == cover &&
        cold.group(group).vrm_meta->metadata == legacy &&
        *cold.group(group).creator_vrm1_meta->model->asset->vrm_meta == *model->asset->vrm_meta,
        "Cold Open preserves both editions, the imported cover and the immutable creator source");
  check(doc.undo() && settled() && doc.copy_scene().encode() == legacy_archive &&
        doc.redo() && settled() && doc.copy_scene().encode() == both,
        "Authoring the modern publication is one exact Undo and Redo step");
  auto forged = both;
  forged["version"] = detail::vrm_thumbnail_scene_version;
  bool refused = false;
  try { (void)Scene::decode(forged); } catch (const std::invalid_argument &) { refused = true; }
  check(refused, "Earlier native metadata envelopes cannot carry creator publication records");

  const auto v0_path = out / "legacy.vrm";
  doc.export_asset(v0_path, AssetExportFormat::Avatar).get();
  const Source portable_v0(bytes(v0_path));
  check(portable_v0.json.at("extensions").at("VRM").at("meta").at("title") == legacy.at("title"),
        "VRM 0.0 export continues to use the independent legacy publication");
  std::vector<uint64_t> ids;
  for (const auto &part : cold.export_surfaces()) ids.push_back(part.id);
  const auto subset = detail::emission_export_subset(cold, ids).encode();
  for (const auto mode : {AssetExportFormat::CreatorVrm1, AssetExportFormat::EditableCreatorVrm1}) {
    const bool editable = mode == AssetExportFormat::EditableCreatorVrm1;
    const auto target = out / (editable ? "publication-editable.vrm" : "publication.vrm");
    doc.export_asset(target, mode).get();
    const auto packed = bytes(target);
    const Source modern(packed);
    auto emitted = modern.json.at("extensions").at("VRMC_vrm").at("meta");
    const auto &image = modern.json.at("images").at(emitted.at("thumbnailImage").get<size_t>());
    const auto &range = modern.json.at("bufferViews").at(image.at("bufferView").get<size_t>());
    const auto pixels = std::span(modern.bin).subspan(range.value("byteOffset", size_t(0)), range.at("byteLength").get<size_t>());
    emitted.erase("thumbnailImage");
    emitted.erase("extras"); // Legacy publication URL provenance.
    check(emitted == publication && std::ranges::equal(pixels, cover),
          "Creator VRM 1.0 carries the authored references, credits, permissions, and exact cover bytes");
    if (editable) {
      const auto native = extract_native_authoring(packed);
      check(native && native->encode() == subset, "Editable VRM 1.0 restores both publication records");
    }
  }

  LegacyController controller(doc);
  controller.send(); controller.send(0, 0, true); controller.send();
  controller.press(9); controller.press(9); controller.press(2); controller.press(6);
  const auto view = [&] { return doc.frame().state->vrm_metadata; };
  check(view() && view()->creator_vrm1 && view()->initial->at("name") == publication.at("name"),
        "The XR creator menu edits the modern publication instead of the legacy record");
  controller.press(9);
  check(view() && view()->inherits(), "The XR editor can restore inherited legacy defaults");
  controller.press(11);
  check(settled() && doc.copy_scene().encode() == legacy_archive,
        "Applying inherited defaults removes the modern publication and retains legacy edits");
}

void author_creator_view(const std::filesystem::path &out) {
  std::filesystem::create_directories(out);
  Scene scene;
  scene.active().visible = false;
  auto controls = humanoid_baseline_defaults("vroid-beta-female");
  controls.height = 1.82f;
  controls.head_height = .18f;
  const auto group = append_humanoid(scene, controls, "Creator view", {}, 64);
  const auto object = scene.active().id;
  const auto node = uint32_t(scene.active().appearance->source_node);
  const auto asset = scene.active().appearance->asset;
  const auto baseline = scene.encode();
  const auto path = out / "original.dsculpt";
  scene.save(path);
  Document doc;
  doc.open(path);
  ready(doc, "Open the fitted native VRoid creator");
  check(doc.frame().state->can_edit_vrm_view && doc.frame().state->can_preview_vrm_visibility,
        "Native creator admits the shared first-person editor and preview");
  auto view = *asset->vrm_view;
  view["firstPerson"].erase("firstPersonBone");
  view["firstPerson"]["firstPersonBoneOffset"] = {{"x", .021}, {"y", .037}, {"z", .063}};
  view["firstPerson"]["lookAtHorizontalOuter"]["yRange"] = 18.;
  detail::set_vrm_view_visibility(view, *asset, node, detail::Vrm1FirstPerson::ThirdOnly);
  doc.edit_scene("Edit creator view", [=](Scene &work, const auto &stop) {
    detail::replace_vrm_view(work, object, view, stop);
  });
  const auto accepted = out / "authored.dsculpt";
  doc.save_async(accepted).get();
  const auto loaded = Scene::load(accepted);
  check(loaded.group(group).vrm_view && loaded.group(group).vrm_view->settings == view,
        "Ordered Save and cold Open retain the camera and authored mesh policy");
  check(doc.undo() && doc.copy_scene().encode() == baseline && doc.redo() &&
        doc.copy_scene().encode() == loaded.encode(), "Creator authoring is one exact Undo and Redo step");
  doc.toggle_vrm_visibility(VrmVisibilityMode::HeadCamera);
  ready(doc, "Mount the creator camera");
  const auto preview = doc.frame();
  check(preview.head_camera() && corners(*preview.surface, node).first == 0,
        "Mounted creator preview uses the accepted visibility of the selected source mesh");
  const auto camera = *preview.head_camera();
  const auto forward = ob::rotate(camera.orientation,{0,0,-1});
  check(forward.z > .999f, "The creator head camera faces the avatar's positive Z forward direction");
  doc.toggle_vrm_visibility(VrmVisibilityMode::ThirdPerson);
  ready(doc, "Preview the third-person creator surface");
  check(corners(*doc.frame().surface, node).first > 0, "Third-person preview restores the selected mesh");
  doc.toggle_vrm_visibility(VrmVisibilityMode::Authored);
  ready(doc, "Return to the native presentation");

  std::vector<uint64_t> ids;
  for (const auto &part : loaded.export_surfaces()) ids.push_back(part.id);
  const auto subset = detail::emission_export_subset(loaded, ids).encode();
  for (const auto format : {AssetExportFormat::Avatar, AssetExportFormat::CreatorVrm1,
                            AssetExportFormat::EditableCreatorVrm1}) {
    const bool legacy = format == AssetExportFormat::Avatar;
    const bool editable = format == AssetExportFormat::EditableCreatorVrm1;
    const auto target = out / (legacy ? "legacy.vrm" : editable ? "editable.vrm" : "standard.vrm");
    doc.export_asset(target, format).get();
    const auto packed = bytes(target);
    const Source portable(packed);
    const auto &avatar = portable.json.at("extensions").at(legacy ? "VRM" : "VRMC_vrm");
    const auto &annotations = avatar.at("firstPerson").at("meshAnnotations");
    const char *key = legacy ? "firstPersonFlag" : "type";
    const std::string policy = legacy ? "ThirdPersonOnly" : "thirdPersonOnly";
    check(std::ranges::any_of(annotations, [&](const auto &entry) { return entry.at(key) == policy; }),
          "Portable creator export writes the authored first-person mesh annotation");
    if (legacy) continue;
    const auto &look = avatar.at("lookAt");
    const auto head_node = avatar.at("humanoid").at("humanBones").at("head").at("node").get<size_t>();
    ImportLimits limits;
    limits.max_file_bytes = 256 * 1024 * 1024;
    const auto decoded = import_glb(packed, limits);
    const auto point = AffineTransform(decoded.nodes.at(head_node).world).point(
        look.at("offsetFromHeadBone").get<AffineVector>());
    check(near(point[0], camera.position.x) && near(point[1], camera.position.y) &&
          near(point[2], camera.position.z) && look.at("rangeMapHorizontalOuter").at("outputScale") == 18.,
          "Portable VRM 1.0 camera matches the fitted native optical center and authored gaze range");
    if (editable) {
      const auto native = extract_native_authoring(packed);
      check(native && native->encode() == subset, "Editable VRM 1.0 restores the exact creator view edits");
    }
  }
  LegacyController controller(doc);
  controller.begin();
  check(doc.frame().state->vrm_view_settings->camera_nodes &&
        doc.frame().state->vrm_view_settings->initial->at("firstPerson") == view.at("firstPerson"),
        "The XR editor reopens the accepted creator settings and lists source joints as camera anchors");
  controller.press(9);
  controller.press(11);
  check(doc.wait_asset() && doc.copy_scene().encode() == baseline,
        "The XR restore command recovers the original fitted creator project");
  controller.begin();
  const auto press = [&](int sector) { controller.press(sector); };
  press(0); press(7); press(8);
  press(7); press(6); press(5); press(8);
  press(1); press(5); press(8);
  press(3); press(5); press(8);
  press(11);
  doc.save_async(out / "controller-applied.dsculpt").get();
  check(doc.wait_asset() && doc.frame().state->error.empty() && doc.copy_scene().group(group).vrm_view,
        "OpenXR controller authoring saves a creator draft with the shared camera controls");
}

void preview_creator_eyes(const std::filesystem::path &out, bool male) {
  std::filesystem::create_directories(out);
  Scene scene;
  scene.active().visible = false;
  auto controls = humanoid_baseline_defaults(male ? "vroid-beta-male" : "vroid-beta-female");
  controls.height = 1.77f;
  controls.eye_spacing = .22f;
  controls.head_height = -.14f;
  if (male) controls.hair_volume = .22f;
  const auto group = append_humanoid(scene, controls, "Creator gaze", {}, 64);
  const auto object = scene.active().id;
  const auto native_placement = AffineTransform(std::array<double,16>{1.2,0,.1,0, .1,.9,0,0,
      -.2,0,1.1,0, .17,-.24,.3,1});
  if (male) scene.group(group).affine_edit = std::make_shared<const NativeAffineEdit>(native_placement);
  const auto &skeleton = *scene.active().deformation->skeleton;
  const auto &roles = scene.active().deformation->humanoid->joints;
  const auto left_slot = roles.at("leftEye"), right_slot = roles.at("rightEye");
  const auto positions = skeleton.world();
  const auto pivot = positions.at(roles.at("head"));
  const auto rest = skeleton.local_matrices();
  const auto target = [&](double yaw, double pitch) {
    constexpr double rad = std::numbers::pi / 180;
    const auto point = scene.world_matrix(object).point({pivot[12] + std::sin(yaw*rad)*std::cos(pitch*rad),
        pivot[13] + std::sin(pitch*rad), pivot[14] + std::cos(yaw*rad)*std::cos(pitch*rad)});
    return xyz(point);
  };
  auto view = *scene.active().appearance->asset->vrm_view;
  auto &first = view.at("firstPerson");
  first["firstPersonBoneOffset"] = {{"x",.07},{"y",.13},{"z",.19}};
  first["lookAtHorizontalOuter"] = {{"xRange",90},{"yRange",40},{"curve",{0,0,0,0,1,1,2,0}}};
  first["lookAtHorizontalInner"] = {{"xRange",90},{"yRange",8}};
  first["lookAtVerticalUp"] = {{"xRange",30},{"yRange",12}};
  first["lookAtVerticalDown"] = {{"xRange",30},{"yRange",18}};
  detail::replace_vrm_view(scene, object, view);
  const auto accepted = scene.encode();
  const auto project = out / "gaze.dsculpt";
  scene.save(project);
  if (!male) {
    auto viewport = scene.snapshot();
    viewport.group(group).transform.position = {-.18f,-1.40f,-.08f};
    viewport.save(out / "headset.dsculpt");
  }
  check(Scene::load(project).encode()==accepted, "Cold Open retains the fitted creator and exact Hermite settings");
  std::shared_ptr<const detail::CreatorRigPreviewPlan> cache;
  const auto check_angles = [&](const Scene &authored, const Scene &posed,
                                double left_angle, double right_angle, double pitch) {
    std::array<bool,2> driven{};
    for (const auto &part : authored.objects()) {
      const auto &current = posed.object(part.id);
      if (current.deformation == part.deformation) continue;
      check(part.group == group && part.appearance && part.painted == current.painted,
            "Gaze changes a detached source skin without changing its paint owner");
      const auto original = part.deformation->skeleton->local_matrices(part.deformation->pose);
      const auto local = current.deformation->skeleton->local_matrices(current.deformation->pose);
      for (size_t joint = 0; joint < local.size(); ++joint) {
        if (local[joint] == original[joint]) continue;
        if (joint != left_slot && joint != right_slot) throw std::runtime_error("Creator gaze moved a non-eye joint");
        const auto relative = (AffineTransform(local[joint]) * AffineTransform(rest[joint]).inverse()).matrix();
        constexpr double degrees = 180.0 / std::numbers::pi;
        const auto yaw = std::atan2(relative[8],relative[10])*degrees;
        const auto actual_pitch = std::atan2(-relative[9],std::hypot(relative[8],relative[10]))*degrees;
        const bool left_eye = joint == left_slot;
        check(near(yaw,left_eye ? left_angle : right_angle) && near(actual_pitch,pitch),
              "The fitted eye uses the authored inner or outer curve and vertical range");
        driven[!left_eye] = true;
      }
    }
    check(driven[0] && driven[1], "Both creator eyes receive the live gaze pose");
  };
  const auto leftward = detail::vrm1_gaze_preview(scene, group, target(45,15), {}, &cache);
  check(bool(leftward) && bool(cache), "Gaze prepares the authenticated creator rig");
  check_angles(scene, *leftward, 10, 4, -6);
  const auto owner = cache;
  const auto rightward = detail::vrm1_gaze_preview(scene, group, target(-45,-15), {}, &cache);
  check(bool(rightward) && cache==owner, "Moving the viewer reuses the fitted rig cache");
  check_angles(scene, *rightward, -4, -10, 9);
  auto edited = scene.snapshot();
  view["firstPerson"]["lookAtHorizontalOuter"]["yRange"] = 80;
  detail::replace_vrm_view(edited, object, view);
  const auto wider = detail::vrm1_gaze_preview(edited, group, target(45,15), {}, &cache);
  check(bool(wider) && cache!=owner, "A changed gaze authoring record refreshes the cached ranges");
  check_angles(edited, *wider, 20, 4, -6);
  const auto prepared = cache;
  bool stopped = false;
  try { (void)detail::vrm1_gaze_preview(edited, group, target(-45,-15), [] { return true; }, &cache); }
  catch (const std::runtime_error &) { stopped = true; }
  check(stopped && cache==prepared,"Cancellation retains the accepted cached creator rig");
  check(scene.encode()==accepted, "Detached evaluations preserve the accepted scene byte for byte");

  Document doc;
  doc.open(project);
  ready(doc, "Publish the fitted creator viewport");
  check(doc.frame().state->can_preview_vrm_gaze, "The shared View command admits creator bone gaze");
  const auto baseline = doc.frame().surface;
  const auto initial = target(45,15);
  doc.toggle_vrm_gaze(VrmGazeViewer::Desktop, {initial.x,initial.y,initial.z});
  ready(doc, "Publish creator gaze through GPU skin deformation");
  const auto left_frame = doc.frame().surface;
  check(doc.frame().state->vrm_gaze && !positions_match(*baseline,*left_frame),
        "The creator gaze changes the immutable rendered mesh");
  const auto update = target(-45,-15);
  doc.update_vrm_gaze(VrmGazeViewer::Desktop, {update.x,update.y,update.z});
  ready(doc, "Move the creator viewer right and down");
  check(!positions_match(*left_frame,*doc.frame().surface),"Moving the desktop viewer changes the GPU-skinned eyes");
  const auto saved = out / "saved.dsculpt";
  doc.save_async(saved).get();
  doc.stop_vrm_gaze();
  ready(doc, "Restore the authored creator viewport");
  check(positions_match(*baseline,*doc.frame().surface) && bytes(saved)==bytes(project) &&
        doc.copy_scene().encode()==accepted,"Save and Stop preserve the exact authored project and restore the viewport");
}

void author_view(Source &source, const std::filesystem::path &out, uint32_t duplicate) {
  auto &first = source.json.at("extensions").at("VRM").at("firstPerson");
  first["extras"] = {{"owner", "Original camera settings"}};
  first["meshAnnotations"][0]["extras"] = {{"owner", "Shared face mesh"}};
  first["lookAtHorizontalOuter"]["extras"] = {{"owner", "Curve author"}};
  auto imported = source.import(out / "source.vrm");
  const auto selected = std::ranges::find_if(imported.scene.objects(),[&](const auto &o) {
    return o.appearance && o.appearance->source_node == int(duplicate);
  });
  check(selected != imported.scene.objects().end(),"The legacy fixture has a reused mesh on a different node ID");
  const auto object = selected->id;
  imported.scene.select(object);
  const auto instance = detail::vrm_view_edit_instance(imported.scene,imported.scene.active());
  const auto asset = selected->appearance->asset;
  const auto original_settings = *asset->vrm_view;
  check(instance && original_settings.at("firstPerson") == first,
        "Import retains the authenticated legacy view settings on the source instance");
  save_isolated_replay(imported.scene.snapshot(),object,out / "xr-original.dsculpt");
  Document doc;
  doc.replace(std::move(imported.scene));
  ready(doc,"Publish the legacy edit fixture");
  const auto clean = [&] { return doc.wait_asset() && doc.wait_mesh() && doc.frame().state->error.empty(); };
  doc.save_async(out / "original.dsculpt").get();
  check(doc.frame().state->can_edit_vrm_view && !doc.frame().state->can_edit_vrm_constraints,
        "Legacy view authoring is available independently of native VRM 1.0 constraints");

  LegacyController xr(doc);
  const auto press = [&](int sector) { xr.press(sector); };
  const auto stage_controller = [&] {
    press(0);
    const auto view = doc.frame().state->vrm_view_settings;
    check(view->meshes->size() == asset->meshes.size() && view->visibility() == detail::Vrm1FirstPerson::ThirdOnly,
          "The selected clone starts on its shared source mesh policy");
    press(7); press(8);
    press(7); press(6); press(5); press(8);
    press(1); press(5); press(8);
    press(3); press(5); press(8);
  };
  xr.begin(); stage_controller();
  const auto staged = doc.frame().state->vrm_view_settings;
  const auto staged_settings = staged->applied({});
  const auto &staged_first = staged_settings.at("firstPerson");
  check(staged_first.at("firstPersonBone") == left &&
        near(staged_first.at("firstPersonBoneOffset").at("x").get<double>(),.021) &&
        staged_first.at("lookAtHorizontalOuter").at("xRange") == 91 &&
        staged_first.at("lookAtHorizontalOuter").at("curve") == first.at("lookAtHorizontalOuter").at("curve"),
        "Controller changes the camera anchor, offset and range while retaining the original curve");
  press(10);
  doc.save_async(out / "during-draft.dsculpt").get();
  check(doc.frame().state->vrm_view_settings == staged &&
        bytes(out / "original.dsculpt") == bytes(out / "during-draft.dsculpt"),
        "Save during the legacy controller draft preserves the original project and open draft");
  press(8);
  check(!doc.frame().state->vrm_view_settings && !doc.copy_scene().group(instance).vrm_view,
        "Controller Cancel discards the legacy draft");
  xr.begin(); stage_controller(); press(11);
  doc.save_async(out / "controller-applied.dsculpt").get();
  const auto applied = doc.copy_scene();
  save_isolated_replay(applied.snapshot(),object,out / "xr-controller-applied.dsculpt");
  check(clean() && applied.group(instance).vrm_view && applied.group(instance).vrm_view->settings == staged_settings &&
        doc.undo() && clean() && !doc.copy_scene().group(instance).vrm_view &&
        doc.redo() && clean() && doc.copy_scene().group(instance).vrm_view->settings == staged_settings,
        "Controller Apply publishes one exact legacy Undo and Redo step");

  auto edited = staged_settings;
  auto &change = edited.at("firstPerson");
  change["lookAtHorizontalOuter"]["curve"] = {0,0,0,1,1,1,1,0};
  change["lookAtHorizontalOuter"]["yRange"] = 23.0;
  detail::set_vrm_view_visibility(edited,*asset,body,detail::Vrm1FirstPerson::ThirdOnly);
  const auto apply = [&](J value) {
    doc.edit_scene("Edit legacy view settings",[object,value = std::move(value)](Scene &scene,const auto &stop) {
      detail::replace_vrm_view(scene,object,value,stop);
    });
  };
  apply(edited);
  doc.save_async(out / "edited.dsculpt").get();
  check(clean(),"Legacy metadata worker publishes before ordered Save");
  const auto reopened = Scene::load(out / "edited.dsculpt");
  const auto &accepted = reopened.group(instance).vrm_view;
  check(accepted && accepted->settings == edited && bytes(out / "source.vrm") == *accepted->model->original_bytes &&
        accepted->settings.at("firstPerson").at("extras") == first.at("extras"),
        "Cold Open restores the exact authored settings and original imported container");
  auto invalid = edited;
  invalid["firstPerson"]["lookAtHorizontalOuter"]["curve"] = {0,0,1};
  apply(std::move(invalid));
  check(doc.wait_asset() && !doc.frame().state->error.empty() && doc.copy_scene().group(instance).vrm_view->settings == edited,
        "An incomplete curve key cannot change the accepted project");
  doc.replace(reopened);
  ready(doc,"Open the accepted legacy project for preview and export");
  doc.toggle_vrm_visibility(VrmVisibilityMode::HeadCamera);
  ready(doc,"Mount the edited camera");
  const auto posed = detail::source_rest_pose(detail::capture_source_rest_graph(reopened,object));
  const auto offset = change.at("firstPersonBoneOffset");
  const auto anchor = AffineTransform(posed.world.at(left)).point({offset.at("x"),offset.at("y"),-offset.at("z").get<double>()});
  const auto preview = doc.frame();
  const auto *camera = preview.head_camera();
  check(camera && near(camera->position.x,anchor[0]) && near(camera->position.y,anchor[1]) && near(camera->position.z,anchor[2]) &&
        corners(*preview.surface,body).first == 0 && corners(*preview.surface,face).first > 0 && corners(*preview.surface,duplicate).first > 0,
        "Preview uses the accepted legacy camera and mesh policies across both original node instances");
  doc.toggle_vrm_visibility(VrmVisibilityMode::Authored);
  ready(doc,"Return to authored presentation for export");
  std::vector<uint64_t> ids;
  for (const auto &part : reopened.preview_surfaces()) ids.push_back(part.id);
  const auto expected = detail::emission_export_subset(reopened,ids);
  for (const auto format : {AssetExportFormat::Avatar,AssetExportFormat::EditableAvatar256}) {
    const bool editable = format != AssetExportFormat::Avatar;
    const auto target = out / (editable ? "edited-editable.vrm" : "edited.vrm");
    doc.export_asset(target,format).get();
    const auto portable_bytes = bytes(target);
    const Source portable(portable_bytes);
    const auto &json = portable.json;
    const auto &avatar = json.at("extensions").at("VRM");
    const auto &view = avatar.at("firstPerson");
    const auto &annotations = view.at("meshAnnotations");
    check(view.at("lookAtHorizontalOuter") == change.at("lookAtHorizontalOuter") && view.at("extras") == first.at("extras") &&
          json.at("nodes").at(view.at("firstPersonBone").get<size_t>()).at("name") == asset->nodes.at(left).name &&
          std::ranges::count_if(annotations,[](const auto &row) { return row.at("firstPersonFlag") == "FirstPersonOnly"; }) > 1 &&
          std::ranges::any_of(annotations,[](const auto &row) { return row.at("firstPersonFlag") == "ThirdPersonOnly"; }),
          "VRM export remaps the camera and split mesh flags and preserves the authored curves and extension data");
    if (editable) {
      const auto native = extract_native_authoring(portable_bytes);
      check(native && native->encode() == expected.encode(),"Editable VRM 0.0 restores the exact selected native avatar subset");
    }
  }
  apply(original_settings);
  doc.save_async(out / "restored.dsculpt").get();
  check(clean() && !doc.copy_scene().group(instance).vrm_view &&
        bytes(out / "original.dsculpt") == bytes(out / "restored.dsculpt"),
        "Restore original removes the legacy archive envelope and reproduces the original project");
}

void curve_representation() {
  using namespace detail;
  const J raw{0,0,0,0,1,1,2,0};
  Vrm0CurveEdit draft(&raw);
  const auto inserted = draft.insert(&raw,0);
  const auto middle = draft.key(&raw,inserted);
  auto same_shape = inserted == 1 && middle == Vrm0CurveKey{.5,.25,1,1};
  for (int i = 0; i <= 16; ++i) {
    const auto time = double(i)/16;
    const auto left = time <= .5 ? draft.key(&raw,0) : middle;
    const auto right = time <= .5 ? middle : draft.key(&raw,2);
    const auto [value,tangent] = sample_vrm0_curve_segment(left,right,time);
    same_shape &= std::abs(value-time*time) < 1e-12 && std::abs(tangent-2*time) < 1e-12;
  }
  check(same_shape,"Inserting a key splits an existing Hermite segment without changing its values or derivative");
  draft.erase(inserted);
  check(draft.matches_source(&raw) && draft.encode(&raw,{}).dump() == raw.dump(),
        "Deleting the inserted key rejoins the untouched source ranges");
  draft.change(&raw,1,3,.125);
  const auto encoded = draft.encode(&raw,{});
  check(encoded.dump() == "[0,0,0,0,1,1,2,0.125]","Editing one tangent preserves every untouched serialized scalar");
  draft.use_linear();
  check(draft.linear() && !draft.matches_source(&raw) && draft.encode(&raw,{}).is_null() &&
        draft.key(&raw,1) == Vrm0CurveKey{1,1,1,1},"Use linear removes the explicit curve and exposes the default keys");
  draft.change(&raw,1,1,.75);
  check(draft.key(&raw,0) == Vrm0CurveKey{0,0,1,1} && draft.key(&raw,1) == Vrm0CurveKey{1,.75,1,1},
        "Editing the default curve starts from linear even after replacing an authored curve");
  const J empty = J::array();
  Vrm0CurveEdit zero(&empty);
  check(zero.insert(&empty,0) == 0 && zero.key(&empty,0) == Vrm0CurveKey{.5,0,0,0},"The first inserted key keeps an empty curve at zero");
  zero.erase(0);
  check(zero.encode(&empty,{}).is_array() && zero.matches_source(&empty),"An empty curve remains distinct from the linear default");
  const J malformed{0,0,1};
  Vrm0CurveEdit repair(&malformed);
  check(!repair.size() && !repair.matches_source(&malformed) && repair.insert(&malformed,0) == 0 &&
        repair.encode(&malformed,{}).size() == 4,"A malformed legacy range can be repaired from the controller draft");

  auto many = J::array();
  for (size_t i = 0; i < 8192; ++i) for (const auto field : {i, i*2, size_t(0), size_t(0)}) many.push_back(field);
  Vrm0CurveEdit sparse(&many);
  sparse.change(&many,4096,2,.25);
  auto expected = many;
  expected[4096*4+2] = .25;
  bool stopped = false;
  try { sparse.encode(&many,[]{return true;}); }
  catch (const std::runtime_error &) { stopped = true; }
  check(stopped && sparse.encode(&many,{}).dump() == expected.dump(),
        "Large source curves expand on the worker, with exact unchanged spans and cancellation");
}

void author_curves(Source &source, const std::filesystem::path &out) {
  curve_representation();
  constexpr auto outer = "lookAtHorizontalOuter";
  auto &first = source.json.at("extensions").at("VRM").at("firstPerson");
  first[outer]["extras"] = {{"owner", "Original curve author"}};
  auto imported = source.import(out / "source.vrm");
  const auto object = imported.objects.front();
  imported.scene.select(object);
  const auto instance = detail::vrm_view_edit_instance(imported.scene,imported.scene.active());
  const auto original_settings = *imported.scene.active().appearance->asset->vrm_view;
  save_isolated_replay(imported.scene.snapshot(),object,out / "xr-original.dsculpt");
  const auto rest = detail::source_rest_pose(detail::capture_source_rest_graph(imported.scene,object));
  const auto direction = xyz(viewer(rest,45,-15));
  Document doc;
  doc.replace(std::move(imported.scene));
  ready(doc,"Publish the legacy curve fixture");
  const auto clean = [&] { return doc.wait_asset() && doc.wait_mesh() && doc.frame().state->error.empty(); };
  const auto gaze = [&] {
    doc.toggle_vrm_gaze(VrmGazeViewer::Desktop,{direction.x,direction.y,direction.z});
    ready(doc,"Evaluate the accepted gaze curve");
    const auto result = doc.frame().surface;
    doc.stop_vrm_gaze();
    ready(doc,"Return to the authored scene");
    return result;
  };
  const auto original_gaze = gaze();
  doc.save_async(out / "original.dsculpt").get();
  LegacyController xr(doc);
  const auto press = [&](int sector) { xr.press(sector); };
  const auto stage = [&] {
    press(3); press(2);
    const auto base = doc.frame().state->vrm_view_settings;
    check(base && base->page == vrm_view_curve_page && !base->modified() && base->curve_key == 0,
          "The controller opens the original curve without changing the draft");
    press(7); press(3); press(5); press(3); press(5); press(3); press(6); press(5); press(3); press(5);
    press(1); press(7); press(9);
    const auto view = doc.frame().state->vrm_view_settings;
    check(view->curve_edits[1] && !base->curve_edits[1] && view->modified(),
          "Insertion, editing and deletion publish an independent immutable curve draft");
  };
  xr.begin(); stage();
  const auto pending = doc.frame().state->vrm_view_settings;
  const auto expected = pending->applied({});
  const auto &curve = expected.at("firstPerson").at(outer).at("curve");
  check(curve.size() == 12 && near(curve[4],.505) && near(curve[5],.3) && near(curve[6],1.1) && near(curve[7],1.01) &&
        curve[0].is_number_integer() && curve[8].is_number_integer(),
        "All four key components accept coarse and fine controller edits while untouched source keys retain their types");
  press(10);
  doc.save_async(out / "during-draft.dsculpt").get();
  check(doc.frame().state->vrm_view_settings == pending && bytes(out / "during-draft.dsculpt") == bytes(out / "original.dsculpt"),
        "Saving from the curve page leaves the immutable draft open and writes the original project");
  press(8); press(8); press(8);
  check(!doc.frame().state->vrm_view_settings && !doc.copy_scene().group(instance).vrm_view,"Backing out and cancelling preserves the original curve");
  xr.begin(); press(3); press(2); press(7);
  xr.frame.focused = false; xr.send(); xr.frame.focused = true; xr.send();
  check(!doc.frame().state->vrm_view_settings && !doc.copy_scene().group(instance).vrm_view,"Headset focus loss discards the curve edit");
  xr.begin(); stage(); press(8); press(8); press(11);
  doc.save_async(out / "accepted.dsculpt").get();
  check(clean(),"The accepted keys reach the worker before ordered Save");
  const auto applied = doc.copy_scene();
  const auto archived = Scene::load(out / "accepted.dsculpt");
  check(applied.group(instance).vrm_view->settings == expected && archived.group(instance).vrm_view->settings == expected,
        "Cold Open restores the exact authored curve with its source metadata");
  save_isolated_replay(applied.snapshot(),object,out / "xr-accepted.dsculpt");
  check(!positions_match(*original_gaze,*gaze()),"The accepted controller curve changes the GPU-skinned gaze at the same viewer target");
  check(doc.undo() && clean() && !doc.copy_scene().group(instance).vrm_view && doc.redo() && clean() &&
        doc.copy_scene().group(instance).vrm_view->settings == expected,"The controller curve edit is one exact Undo and Redo step");

  const auto expected_subset = detail::emission_export_subset(applied,imported.objects);
  for (const auto format : {AssetExportFormat::Avatar,AssetExportFormat::EditableAvatar256}) {
    const bool editable = format != AssetExportFormat::Avatar;
    const auto path = out / (editable ? "curve-editable.vrm" : "curve.vrm");
    doc.export_asset(path,format).get();
    const auto portable_bytes = bytes(path);
    const Source portable(portable_bytes);
    check(portable.json.at("extensions").at("VRM").at("firstPerson").at(outer) == expected.at("firstPerson").at(outer),
          "VRM export retains the edited range including the keys and opaque metadata");
    if (editable) {
      const auto native = extract_native_authoring(portable_bytes);
      check(native && native->encode() == expected_subset.encode(),"Editable VRM restores the exact curve edit and native mesh subset");
    }
  }
  xr.begin(); press(3); press(3); press(2);
  const auto linear = doc.frame().state->vrm_view_settings;
  check(linear->display()[2].find("Linear default") != std::string::npos &&
        !linear->applied({}).at("firstPerson").at(outer).contains("curve"),"Use linear stages the inherited curve and shows its default keys");
  press(11);
  check(clean() && !doc.copy_scene().group(instance).vrm_view->settings.at("firstPerson").at(outer).contains("curve"),
        "Applying the linear default removes only the curve array");
  xr.begin(); press(9); press(11);
  doc.save_async(out / "restored.dsculpt").get();
  check(clean() && bytes(out / "restored.dsculpt") == bytes(out / "original.dsculpt"),
        "Controller Restore original writes the exact initial project");
}
}

int main(int argc, char **argv) try {
  if (argc == 3 && std::string_view(argv[1]) == "--creator-gaze") {
    const std::filesystem::path out = argv[2];
    preview_creator_eyes(out / "female", false);
    preview_creator_eyes(out / "male", true);
    return 0;
  }
  if (argc == 3 && std::string_view(argv[1]) == "--creator-view") {
    author_creator_view(argv[2]);
    return 0;
  }
  if (argc == 3 && std::string_view(argv[1]) == "--creator-vrm1-metadata") {
    author_creator_vrm1_meta(argv[2]);
    return 0;
  }
  if (argc == 3 && std::string_view(argv[1]) == "--creator-vrm1") {
    const std::filesystem::path out = argv[2];
    author_creator_meta(out / "female", "vroid-beta-female", true);
    author_creator_meta(out / "male", "vroid-beta-male", true);
    return 0;
  }
  const bool authoring = argc == 4 && std::string_view(argv[1]) == "--authoring";
  const bool curves = argc == 4 && std::string_view(argv[1]) == "--curves";
  if (argc == 4 && std::string_view(argv[1]) == "--metadata") {
    Source source(bytes(argv[2]));
    author_meta(source, argv[3]);
    author_creator_meta(argv[3]);
    return 0;
  }
  if (argc != (authoring || curves ? 4 : 3)) throw std::runtime_error("Expected a CC0 VRoid base and an output directory");
  Source source(bytes(argv[authoring || curves ? 2 : 1]));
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
  if (authoring) author_view(source,argv[3],duplicate);
  else if (curves) author_curves(source,argv[3]);
  else {
    bone_view(source,argv[2],duplicate);
    blend_view(source,argv[2],duplicate);
  }
  return 0;
} catch (const std::exception &error) {
  std::cerr << error.what() << '\n';
  return 1;
}
