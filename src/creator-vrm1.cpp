// SPDX-License-Identifier: GPL-3.0-or-later
#include "creator-vrm1.hpp"
#include "dome/import-image.hpp"
#include "dome/material-bindings.hpp"
#include "dome/mtoon.hpp"
#include "gltf-document.hpp"
#include "vrm-meta-edit.hpp"
#include "vrm0-spring.hpp"
#include "vrm1-metadata.hpp"
#include <algorithm>
#include <numbers>
#include <set>

namespace dome::detail {
namespace {
using J = nlohmann::json;
using Stop = std::function<bool()>;
const J empty_array = J::array();

void require(bool valid, std::string_view message) {
  if (!valid) throw std::invalid_argument("Creator VRM 1.0: " + std::string(message));
}
void check(const Stop &cancelled) {
  if (cancelled && cancelled()) throw std::runtime_error("Creator VRM 1.0 export cancelled");
}
const J &items(const J &record, const char *key) {
  auto found = record.find(key);
  return found == record.end() ? empty_array : *found;
}
std::array<float, 3> color(Vec3 value) { return {value.x, value.y, value.z}; }
std::array<float, 3> components(const J &value) {
  return {value.value("x", 0.f), value.value("y", 0.f), value.value("z", 0.f)};
}

void use_extension(J &file, std::string_view name, bool used) {
  auto &names = file.at("extensionsUsed");
  auto found = std::ranges::find_if(names, [&](const J &value) { return value.get_ref<const std::string &>() == name; });
  if (used && found == names.end()) names.push_back(name);
  if (!used && found != names.end()) names.erase(found);
}

ImportedImage emitted_image(const GltfDocument &file, size_t index) {
  const auto &image = file.json.at("images").at(index);
  const auto &view = file.json.at("bufferViews").at(image.at("bufferView").get<size_t>());
  const auto at = view.value("byteOffset", size_t(0)), count = view.at("byteLength").get<size_t>();
  require(at <= file.binary.size() && count <= file.binary.size() - at, "invalid emitted image payload");
  const auto bytes = std::span(file.binary).subspan(at, count);
  return {"", image.at("mimeType").get<std::string>(), {}, {bytes.begin(), bytes.end()}};
}

J convert_meta(const GltfDocument &file, const J &source, const Stop &cancelled) {
  require(source.at("licenseName") == "CC0", "the creator license must be CC0 for this export");
  J meta{{"name", source.at("title")}, {"authors", J::array({source.at("author")})},
         {"licenseUrl", vrm1_public_license_url}, {"otherLicenseUrl", "https://creativecommons.org/publicdomain/zero/1.0/"},
         {"creditNotation", "unnecessary"}, {"allowRedistribution", true}, {"modification", "allowModificationRedistribution"}};
  for (const auto *key : {"version", "contactInformation"})
    if (source.contains(key) && source.at(key) != "") meta[key] = source.at(key);
  if (source.contains("reference") && source.at("reference") != "")
    meta["references"] = J::array({source.at("reference")});
  const auto user = source.value("allowedUserName", "OnlyAuthor");
  meta["avatarPermission"] = user == "Everyone" ? "everyone" :
      user == "ExplicitlyLicensedPerson" ? "onlySeparatelyLicensedPerson" : "onlyAuthor";
  meta["commercialUsage"] = source.value("commercialUssageName", "Disallow") == "Allow" ? "corporation" : "personalNonProfit";
  if (source.contains("violentUssageName"))
    meta["allowExcessivelyViolentUsage"] = source.at("violentUssageName") == "Allow";
  if (source.contains("sexualUssageName"))
    meta["allowExcessivelySexualUsage"] = source.at("sexualUssageName") == "Allow";
  if (source.contains("extras")) meta["extras"] = source.at("extras");
  if (source.contains("otherPermissionUrl") || source.contains("otherLicenseUrl")) {
    require(!meta.contains("extras") || meta.at("extras").is_object(), "legacy custom metadata must be an object");
    J urls = J::object();
    for (const auto *key : {"otherPermissionUrl", "otherLicenseUrl"})
      if (source.contains(key) && source.at(key) != "") urls[key] = source.at(key);
    if (!urls.empty()) {
      require(!meta.contains("extras") || !meta.at("extras").contains("legacyLicenseUrls"),
              "legacy metadata conflicts with the license provenance field");
      meta["extras"]["legacyLicenseUrls"] = std::move(urls);
    }
  }
  if (const auto texture = source.value("texture", -1); texture >= 0) {
    const auto id = file.json.at("textures").at(texture).at("source").get<size_t>();
    check(cancelled);
    const auto dimensions = imported_image_dimensions(emitted_image(file, id), 64 * 1024 * 1024);
    require(dimensions[0] == dimensions[1], "choose a square thumbnail or clear it before exporting");
    meta["thumbnailImage"] = id;
  }
  return meta;
}

J convert_humanoid(const J &source) {
  J result = J::object();
  for (const auto &bone : source.at("humanBones")) {
    auto key = bone.at("bone").get<std::string>();
    for (const auto *side : {"left", "right"}) {
      const auto prefix = std::string(side) + "Thumb";
      if (key == prefix + "Proximal") { key = prefix + "Metacarpal"; break; }
      if (key == prefix + "Intermediate") { key = prefix + "Proximal"; break; }
    }
    require(!result.contains(key), "duplicate humanoid bone");
    result[key] = {{"node", bone.at("node")}};
  }
  return {{"humanBones", std::move(result)}};
}

J texture_info(const MToonTexture &slot, bool &transformed) {
  J info{{"index", slot.index}};
  // Unity's V0 material offsets use a bottom-left UV origin. glTF uses top-left.
  const std::array<float, 2> offset{slot.offset[0], 1 - slot.offset[1] - slot.scale[1]};
  if (offset != std::array{0.f, 0.f} || slot.scale != std::array{1.f, 1.f}) {
    info["extensions"]["KHR_texture_transform"] = {{"offset", offset}, {"scale", slot.scale}};
    transformed = true;
  }
  return info;
}

void convert_materials(GltfDocument &document, const J &legacy, size_t limit, const Stop &cancelled) {
  auto &file = document.json;
  auto &materials = file.at("materials");
  require(materials.size() == legacy.size(), "material membership changed before migration");
  const auto textures = items(file, "textures").size();
  std::map<int, int> mask_textures;
  std::map<size_t, size_t> mask_images;
  const auto linear_mask = [&](int source) {
    if (const auto known = mask_textures.find(source); known != mask_textures.end()) return known->second;
    auto texture = file.at("textures").at(source);
    const auto image_id = texture.at("source").get<size_t>();
    auto image = mask_images.find(image_id);
    if (image == mask_images.end()) {
      auto pixels = decode_import_image(emitted_image(document, image_id), 16 * 1024 * 1024, cancelled);
      std::array<uint8_t, 256> transfer{};
      for (size_t byte = 0; byte < transfer.size(); ++byte)
        transfer[byte] = uint8_t(std::lround(mtoon_srgb_to_linear(float(byte) / 255) * 255));
      for (size_t at = 0; at < pixels.rgba.size(); at += 4) {
        if (!(at & 65535)) check(cancelled);
        const auto value = transfer[pixels.rgba[at]];
        pixels.rgba[at] = pixels.rgba[at + 1] = pixels.rgba[at + 2] = value;
        pixels.rgba[at + 3] = 255;
      }
      const auto png = pixels.png();
      auto &bin = document.binary;
      const auto padded = (png.size() + 3) & ~size_t(3);
      require(bin.size() <= limit && padded <= limit - bin.size(), "linear mask exceeds the output budget");
      const auto view = file.at("bufferViews").size(), index = file.at("images").size();
      file["bufferViews"].push_back({{"buffer", 0}, {"byteOffset", bin.size()}, {"byteLength", png.size()}});
      bin.insert(bin.end(), png.begin(), png.end());
      bin.resize(bin.size() + padded - png.size());
      file["images"].push_back({{"bufferView", view}, {"mimeType", "image/png"}, {"name", "MToon linear mask"}});
      image = mask_images.emplace(image_id, index).first;
    }
    texture["source"] = image->second;
    const auto index = int(file.at("textures").size());
    file["textures"].push_back(std::move(texture));
    mask_textures.emplace(source, index);
    return index;
  };
  bool transformed = false, toon = false;
  for (size_t index = 0; index < materials.size(); ++index) {
    check(cancelled);
    const auto &entry = legacy[index];
    if (entry.at("shader") != "VRM/MToon") {
      require(entry.at("shader") == "VRM_USE_GLTFSHADER" || entry.at("shader") == "UniGLTF/UniUnlit",
              "unmapped creator material shader");
      continue;
    }
    const auto material = MToonMaterial::from_vrm0(entry, textures);
    const auto &p = material.parameters;
    const auto slot = [&](MToonSlot role) -> const MToonTexture & { return material.textures[size_t(role)]; };
    const auto info = [&](MToonSlot role) {
      // All V0 surface roles used the base transform, irrespective of the
      // texture's own inspector transform. Matcap uses a separate projection.
      auto sampling = slot(MToonSlot::Base);
      sampling.index = slot(role).index;
      if (role == MToonSlot::UvMask || role == MToonSlot::OutlineWidth)
        sampling.index = linear_mask(sampling.index);
      return texture_info(sampling, transformed);
    };
    require(p.cull != MToonCull::Front && !p.alpha_to_coverage &&
            slot(MToonSlot::ReceiveShadow).index < 0 && slot(MToonSlot::ShadingGrade).index < 0,
            "legacy culling, alpha coverage or shadow texture needs a dedicated material conversion");
    require(p.outline == MToonOutline::None || p.outline_cull == MToonCull::Front,
            "legacy outline culling has no equivalent MToon 1.0 mode");
    auto &dst = materials[index];
    if (dst.contains("extensions")) dst["extensions"].erase("KHR_materials_unlit");
    dst["alphaMode"] = p.alpha == MToonAlpha::Mask ? "MASK" : p.alpha == MToonAlpha::Blend ? "BLEND" : "OPAQUE";
    if (p.alpha == MToonAlpha::Mask) dst["alphaCutoff"] = p.alpha_cutoff;
    else dst.erase("alphaCutoff");
    dst["doubleSided"] = p.cull == MToonCull::Off;
    const auto shading_max = std::lerp(1.f, p.shift, p.toony);
    auto &e = dst["extensions"]["VRMC_materials_mtoon"];
    e = {{"specVersion", "1.0"}, {"shadeColorFactor", color(p.shade_color)},
         {"shadingShiftFactor", -(shading_max + p.shift) * .5f},
         {"shadingToonyFactor", 1 - (shading_max - p.shift) * .5f},
         {"giEqualizationFactor", 1 - p.indirect_intensity},
         {"parametricRimColorFactor", color(p.rim_color)}, {"parametricRimFresnelPowerFactor", p.rim_power},
         {"parametricRimLiftFactor", p.rim_lift}, {"rimLightingMixFactor", p.rim_mix},
         {"uvAnimationScrollXSpeedFactor", p.scroll[0]}, {"uvAnimationScrollYSpeedFactor", -p.scroll[1]},
         {"uvAnimationRotationSpeedFactor", p.rotation_speed * 2 * std::numbers::pi_v<float>}};
    if (p.alpha == MToonAlpha::Blend) {
      e["transparentWithZWrite"] = p.depth_write;
      const int assumed_queue = p.depth_write ? 2501 : 3000;
      e["renderQueueOffsetNumber"] = p.depth_write ? std::clamp(p.render_queue - assumed_queue, 0, 9)
                                                   : std::clamp(p.render_queue - assumed_queue, -9, 0);
    }
    if (p.outline != MToonOutline::None) {
      const bool world = p.outline == MToonOutline::World;
      e["outlineWidthMode"] = world ? "worldCoordinates" : "screenCoordinates";
      e["outlineWidthFactor"] = p.outline_width * (world ? .01f : .005f);
      e["outlineColorFactor"] = color(p.outline_color);
      e["outlineLightingMixFactor"] = p.legacy_outline_fixed ? 0.f : p.outline_mix;
    }
    for (const auto &[role, key] : {std::pair{MToonSlot::Shade, "shadeMultiplyTexture"},
                                  {MToonSlot::Rim, "rimMultiplyTexture"}, {MToonSlot::OutlineWidth, "outlineWidthMultiplyTexture"},
                                  {MToonSlot::UvMask, "uvAnimationMaskTexture"}})
      if (slot(role).index >= 0) e[key] = info(role);
    if (slot(MToonSlot::Matcap).index >= 0) {
      e["matcapFactor"] = {1, 1, 1};
      e["matcapTexture"] = {{"index", slot(MToonSlot::Matcap).index}};
    }
    auto &core = dst["pbrMetallicRoughness"];
    core["baseColorFactor"] = p.base_color;
    core["metallicFactor"] = 0;
    core["roughnessFactor"] = 1;
    if (slot(MToonSlot::Base).index >= 0)
      core["baseColorTexture"] = info(MToonSlot::Base);
    if (p.normal_enabled && slot(MToonSlot::Normal).index >= 0) {
      dst["normalTexture"] = info(MToonSlot::Normal);
      dst["normalTexture"]["scale"] = p.normal_scale;
    } else dst.erase("normalTexture");
    // Keep the emitted core HDR emissive-factor/strength pair if present.
    if (!dst["extensions"].contains("KHR_materials_emissive_strength")) dst["emissiveFactor"] = color(p.emission);
    if (slot(MToonSlot::Emission).index >= 0)
      dst["emissiveTexture"] = info(MToonSlot::Emission);
    else dst.erase("emissiveTexture");
    (void)MToonMaterial::from_vrm1(dst, items(file, "textures").size());
    toon = true;
  }
  use_extension(file, "VRMC_materials_mtoon", toon);
  if (transformed) use_extension(file, "KHR_texture_transform", true);
  const bool unlit = std::ranges::any_of(materials, [](const J &m) {
    return m.contains("extensions") && m.at("extensions").contains("KHR_materials_unlit");
  });
  use_extension(file, "KHR_materials_unlit", unlit);
}

std::vector<std::vector<size_t>> mesh_nodes(const J &file) {
  std::vector<std::vector<size_t>> result(file.at("meshes").size());
  const auto &nodes = file.at("nodes");
  for (size_t id = 0; id < nodes.size(); ++id)
    if (nodes[id].contains("mesh")) result.at(nodes[id].at("mesh").get<size_t>()).push_back(id);
  return result;
}

J convert_expressions(const J &source, const std::vector<std::vector<size_t>> &nodes, const Stop &cancelled) {
  const std::map<std::string_view, std::string_view> preset_names{
      {"neutral", "neutral"}, {"a", "aa"}, {"i", "ih"}, {"u", "ou"}, {"e", "ee"}, {"o", "oh"},
      {"blink", "blink"}, {"blink_l", "blinkLeft"}, {"blink_r", "blinkRight"},
      {"angry", "angry"}, {"fun", "relaxed"}, {"joy", "happy"}, {"sorrow", "sad"},
      {"surprised", "surprised"}, {"lookup", "lookUp"}, {"lookdown", "lookDown"},
      {"lookleft", "lookLeft"}, {"lookright", "lookRight"}};
  J result = J::object();
  for (const auto &clip : items(source, "blendShapeGroups")) {
    check(cancelled);
    require(items(clip, "materialValues").empty(), "legacy material expressions need an exact MToon 1.0 mapping");
    const auto name = clip.value("name", "");
    auto label = clip.value("presetName", "");
    if (label == "unknown" && name == "Surprised") label = "surprised";
    const auto preset = preset_names.find(label);
    const bool known = preset != preset_names.end();
    const auto key = known ? std::string(preset->second) : name;
    require(!key.empty(), "custom expression needs a name");
    auto &table = result[known ? "preset" : "custom"];
    require(!table.contains(key), "duplicate output expression name");
    J expression{{"isBinary", clip.value("isBinary", false)}};
    J bindings = J::array();
    std::set<std::pair<size_t, size_t>> seen;
    for (const auto &bind : items(clip, "binds")) {
      check(cancelled);
      const auto &instances = nodes.at(bind.at("mesh").get<size_t>());
      require(!instances.empty(), "expression mesh has no emitted node");
      for (const auto node : instances) {
        const auto target = bind.at("index").get<size_t>();
        require(seen.emplace(node, target).second, "duplicate expression target");
        bindings.push_back({{"node", node}, {"index", target}, {"weight", bind.at("weight").get<double>() / 100.}});
      }
    }
    if (!bindings.empty()) expression["morphTargetBinds"] = std::move(bindings);
    table[key] = std::move(expression);
  }
  return result;
}

void convert_view(J &vrm, const J &source, const std::vector<std::vector<size_t>> &nodes) {
  const auto bone = source.value("firstPersonBone", -1);
  require(bone == -1 || vrm.at("humanoid").at("humanBones").at("head").at("node") == bone,
          "the legacy camera anchor must be the humanoid head");
  J annotations = J::array();
  const std::map<std::string_view, std::string_view> visibility{{"Auto", "auto"}, {"Both", "both"},
      {"ThirdPersonOnly", "thirdPersonOnly"}, {"FirstPersonOnly", "firstPersonOnly"}};
  for (const auto &entry : items(source, "meshAnnotations")) {
    const auto &instances = nodes.at(entry.at("mesh").get<size_t>());
    const auto type = visibility.at(entry.at("firstPersonFlag").get<std::string>());
    for (const auto id : instances) annotations.push_back({{"node", id}, {"type", type}});
  }
  if (!annotations.empty()) vrm["firstPerson"] = {{"meshAnnotations", std::move(annotations)}};
  const auto type = source.value("lookAtTypeName", "Bone");
  const bool expression = type == "BlendShape";
  require(type == "Bone" || expression, "unmapped look-at type");
  auto &look = vrm["lookAt"];
  look["type"] = expression ? "expression" : "bone";
  if (source.contains("firstPersonBoneOffset")) {
    auto offset = components(source.at("firstPersonBoneOffset"));
    offset[2] = -offset[2];
    look["offsetFromHeadBone"] = offset;
  }
  for (const auto &[from, to] : {std::pair{"lookAtHorizontalInner", "rangeMapHorizontalInner"},
       {"lookAtHorizontalOuter", "rangeMapHorizontalOuter"}, {"lookAtVerticalDown", "rangeMapVerticalDown"},
       {"lookAtVerticalUp", "rangeMapVerticalUp"}}) {
    if (!source.contains(from)) continue;
    const auto &range = source.at(from);
    const J linear = J::array({0, 0, 0, 1, 1, 1, 1, 0});
    require(!range.contains("curve") || range.at("curve") == linear,
            "a nonlinear legacy gaze curve has no equivalent VRM 1.0 range map");
    look[to] = {{"inputMaxValue", range.value("xRange", 90.)},
                {"outputScale", range.value("yRange", expression ? 1. : 10.)}};
  }
}

AffineTransform local_node(const J &node) {
  if (node.contains("matrix")) return AffineTransform(node.at("matrix").get<std::array<float, 16>>());
  const auto rotation = node.value("rotation", std::array{0.f, 0.f, 0.f, 1.f});
  const auto position = node.value("translation", std::array{0.f, 0.f, 0.f});
  const auto scale = node.value("scale", std::array{1.f, 1.f, 1.f});
  auto matrix = Quat{rotation[3], rotation[0], rotation[1], rotation[2]}.matrix();
  for (size_t axis = 0; axis < 3; ++axis) {
    for (size_t row = 0; row < 3; ++row) matrix[axis * 4 + row] *= scale[axis];
    matrix[12 + axis] = position[axis];
  }
  return AffineTransform(matrix);
}

J convert_springs(J &file, const J &source, const Stop &cancelled) {
  auto &nodes = file.at("nodes");
  std::vector<ImportedNode> topology(nodes.size());
  std::vector<std::optional<AffineTransform>> world(nodes.size());
  for (size_t id = 0; id < nodes.size(); ++id) {
    check(cancelled);
    if (!nodes[id].contains("children")) continue;
    topology[id].children = nodes[id].at("children").get<std::vector<uint32_t>>();
    for (const auto child : topology[id].children) {
      require(topology.at(child).parent == -1, "spring graph has multiple node parents");
      topology[child].parent = int(id);
    }
  }
  const auto world_node = [&](auto &self, size_t id, unsigned depth) -> const AffineTransform & {
    require(depth <= 256, "spring graph ancestry exceeds its budget");
    if (!world[id]) {
      const auto local = local_node(nodes[id]);
      const auto parent = topology[id].parent;
      world[id] = parent < 0 ? local : self(self, size_t(parent), depth + 1) * local;
    }
    return *world[id];
  };
  ImportLimits limits;
  limits.cancelled = cancelled;
  bool overlap = false;
  const auto compiled = compile_vrm0_springs(source, topology, limits, &overlap);
  require(!overlap, "legacy spring groups overlap");
  J colliders = J::array(), groups = J::array(), springs = J::array();
  for (const auto &collider : compiled->colliders) {
    check(cancelled);
    colliders.push_back({{"node", collider.node},
        {"shape", {{"sphere", {{"offset", color(collider.offset)}, {"radius", collider.radius}}}}}});
  }
  std::vector<int> groups_by_source;
  for (const auto &group : compiled->collider_groups) {
    groups_by_source.push_back(group.empty() ? -1 : int(groups.size()));
    if (!group.empty()) groups.push_back({{"name", "Collider group " + std::to_string(groups.size() + 1)}, {"colliders", group}});
  }
  const auto append_tail = [&](uint32_t leaf) {
    check(cancelled);
    const auto &head = world_node(world_node, leaf, 0);
    const auto origin = head.point({});
    const auto parent = topology[leaf].parent;
    auto axis = origin;
    if (parent >= 0) {
      const auto previous = world_node(world_node, size_t(parent), 0).point({});
      for (size_t i = 0; i < axis.size(); ++i) axis[i] -= previous[i];
    }
    const auto length = std::hypot(axis[0], axis[1], axis[2]);
    require(length > 1e-10, "legacy spring leaf has no implicit tip direction");
    for (size_t i = 0; i < axis.size(); ++i) axis[i] = origin[i] + axis[i] * (.07 / length);
    const auto id = nodes.size();
    nodes[leaf]["children"] = J::array({id});
    nodes.push_back({{"name", nodes[leaf].value("name", "Spring") + " tip"},
                     {"translation", head.inverse().point(axis)}});
    return id;
  };
  std::set<uint32_t> simulated;
  for (const auto &chain : compiled->chains)
    for (const auto &segment : chain.segments) simulated.insert(segment.head.node);
  for (const auto &chain : compiled->chains) {
    std::map<uint32_t, const ImportedVrmSpringSegment *> by_head;
    std::set<uint32_t> tails;
    for (const auto &segment : chain.segments) {
      by_head.emplace(segment.head.node, &segment);
      if (segment.tail) tails.insert(*segment.tail);
    }
    if (chain.center)
      for (auto node = int(*chain.center); node >= 0; node = topology[size_t(node)].parent)
        require(!simulated.contains(uint32_t(node)), "a legacy spring center depends on a simulated joint");
    for (const auto &root : chain.segments) {
      if (tails.contains(root.head.node)) continue;
      check(cancelled);
      J joints = J::array();
      const auto *segment = &root;
      while (segment) {
        check(cancelled);
        const auto &head = segment->head;
        // Legacy gravity uses Unity coordinates, then the whole model rotates
        // +Z forward. Collider offsets stay in their original node frames.
        joints.push_back({{"node", head.node}, {"hitRadius", head.hit_radius}, {"stiffness", head.stiffness},
            {"gravityPower", head.gravity_power}, {"dragForce", head.drag},
            {"gravityDir", {-head.gravity.x, head.gravity.y, head.gravity.z}}});
        if (segment->tail) {
          const auto following = by_head.find(*segment->tail);
          require(following != by_head.end(), "spring tail is outside its original group");
          segment = following->second;
        } else {
          joints.push_back({{"node", append_tail(head.node)}});
          segment = nullptr;
        }
      }
      J entry{{"name", nodes[root.head.node].value("name", "Spring")}, {"joints", std::move(joints)}};
      if (chain.center) entry["center"] = *chain.center;
      J references = J::array();
      for (const auto id : chain.collider_groups)
        if (groups_by_source.at(id) >= 0) references.push_back(groups_by_source[id]);
      if (!references.empty()) entry["colliderGroups"] = std::move(references);
      springs.push_back(std::move(entry));
    }
  }
  if (springs.empty() && colliders.empty()) return {};
  J result{{"specVersion", "1.0"}};
  if (!colliders.empty()) result["colliders"] = std::move(colliders);
  if (!groups.empty()) result["colliderGroups"] = std::move(groups);
  if (!springs.empty()) result["springs"] = std::move(springs);
  return result;
}
}

void convert_creator_vrm1(GltfDocument &document, size_t max_output_bytes, const Stop &cancelled) {
  check(cancelled);
  auto &file = document.json;
  auto &extensions = file.at("extensions");
  auto legacy = std::move(extensions.at("VRM"));
  auto &scenes = file.at("scenes");
  require(scenes.size() == 1, "creator export must contain one scene");
  const auto instances = mesh_nodes(file);
  J vrm{{"specVersion", "1.0"}, {"meta", convert_meta(document, legacy.at("meta"), cancelled)},
        {"humanoid", convert_humanoid(legacy.at("humanoid"))}};
  const auto expressions = convert_expressions(legacy.at("blendShapeMaster"), instances, cancelled);
  if (!expressions.empty()) vrm["expressions"] = expressions;
  convert_view(vrm, legacy.at("firstPerson"), instances);
  auto spring = convert_springs(file, legacy.at("secondaryAnimation"), cancelled);
  if (!spring.is_null()) {
    extensions["VRMC_springBone"] = std::move(spring);
    use_extension(file, "VRMC_springBone", true);
  }
  convert_materials(document, legacy.at("materialProperties"), max_output_bytes, cancelled);
  file.at("buffers").at(0)["byteLength"] = document.binary.size();
  auto &roots = scenes[0].at("nodes");
  const auto root = file.at("nodes").size();
  file.at("nodes").push_back({{"name", "VRM 1.0 orientation"}, {"rotation", {0, 1, 0, 0}}, {"children", roots}});
  roots = J::array({root});
  extensions.erase("VRM");
  extensions["VRMC_vrm"] = std::move(vrm);
  use_extension(file, "VRM", false);
  use_extension(file, "VRMC_vrm", true);
  validate_vrm1_metadata(file, cancelled, true);
}
}
