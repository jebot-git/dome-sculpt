// SPDX-License-Identifier: GPL-3.0-or-later
#include "cgltf.h"
#include "polygon-surface-owner.hpp"
#include "dome/document.hpp"
#include "dome/bake-authoring.hpp"
#include "dome/import-authoring.hpp"
#include "dome/rig-edit.hpp"
#include "dome/rig-rest.hpp"
#include "dome/retopo-authoring.hpp"
#include "dome/tangents.hpp"
#include "dome/texture-sets.hpp"
#include "dome/vrm.hpp"
#include "dome/emission-native.hpp"
#include "dome/native-authoring.hpp"
#include "dome/native-scene-append.hpp"
#include "dome/source-placement.hpp"
#include "emission-export.hpp"
#include "native-surface-heat.hpp"
#include "source-rigid-pose.hpp"
#include "source-skin-link.hpp"
#include "dome/polygon-authoring.hpp"
#include "vrm1-metadata.hpp"
#include "vrm-meta-edit.hpp"
#include "vrm-meta-xr-fixture.hpp"
#include "vrm1-spring-edit.hpp"
#include "vrm1-spring-structure.hpp"
#include "vrm1-spring-structure-xr.hpp"
#include "vrm1-spring-settings.hpp"
#include "source-rest-graph.hpp"
#include "vrm1-constraint-preview.hpp"
#include "vrm1-constraint-edit.hpp"
#include "vrm1-constraint-xr.hpp"
#include "vrm1-view-edit.hpp"
#include "vrm1-view-xr.hpp"
#include "vrm1-look-at.hpp"
#include "vrm-spring-preview.hpp"
#include "vrm-spring-data.hpp"
#include "source-skin-world.hpp"
#include "native-paint-sampling.hpp"
#include <fstream>
#include <iostream>
#include <numbers>
#include <thread>
#define main matcap_fixture_main
#include "vrm-matcap-import.cpp"
#undef main
namespace {
using J = nlohmann::json;
std::vector<uint8_t> bytes(const std::filesystem::path &p) {
  std::ifstream f(p, std::ios::binary);
  return {std::istreambuf_iterator<char>(f), {}};
}
J json(const std::filesystem::path &p) {
  auto b = bytes(p);
  auto count = uint32_t(b.at(12)) | uint32_t(b.at(13)) << 8 |
               uint32_t(b.at(14)) << 16 | uint32_t(b.at(15)) << 24;
  return J::parse(b.begin() + 20, b.begin() + 20 + count);
}
import_fixture::Fixture metadata_source() {
  auto f = source(false);
  f.j["meshes"][0]["extras"]["authorOpaque"] = {
      {"text", "Original mesh 日本語"}, {"values", {1, 3, 7}}};
  f.j["meshes"][0]["primitives"][0]["extras"] = {
      {"authorOpaque", {{"flag", true}, {"value", .125f}}}};
  import_fixture::Fixture original;
  for (const char *uv : {"TEXCOORD_0", "TEXCOORD_1"})
    f.j["meshes"][0]["primitives"][0]["attributes"][uv] =
        original.j["meshes"][0]["primitives"][0]["attributes"][uv];
  f.j["materials"][0]["pbrMetallicRoughness"]["baseColorTexture"] = {
      {"index", 0},
      {"extensions",
       {{"KHR_texture_transform",
         {{"offset", {.07f, -.11f}},
          {"rotation", .19f},
          {"scale", {.8f, 1.2f}},
          {"texCoord", 1}}}}}};
  f.j["materials"][0]["extensions"]["VRMC_materials_mtoon"]
     ["shadeMultiplyTexture"] = {{"index", 0}, {"texCoord", 1}};
  f.j["extensionsUsed"].push_back("KHR_texture_transform");
  auto &vrm = f.j["extensions"]["VRMC_vrm"];
  vrm["firstPerson"]["meshAnnotations"] = {
      {{"node", 1}, {"type", "both"}},
      {{"node", 2}, {"type", "thirdPersonOnly"}}};
  vrm["meta"]["thumbnailImage"] = 0;
  vrm["lookAt"] = {{"type", "expression"},
                   {"offsetFromHeadBone", {.01f, .02f, -.03f}},
                   {"rangeMapHorizontalInner",
                    {{"inputMaxValue", 90}, {"outputScale", .7f}}}};
  vrm["expressions"]["preset"]["happy"] = {
      {"isBinary", true},
      {"overrideBlink", "blend"},
      {"morphTargetBinds", {{{"node", 1}, {"index", 0}, {"weight", .35f}}}},
      {"materialColorBinds",
       {{{"material", 0},
         {"type", "color"},
         {"targetValue", {.4f, .5f, .6f, .7f}}}}},
      {"textureTransformBinds",
       {{{"material", 0}, {"scale", {.7f, .9f}}, {"offset", {.2f, -.1f}}}}}};
  const auto head = vrm["humanoid"]["humanBones"]["head"]["node"].get<size_t>();
  const auto root = f.j["nodes"].size();
  // Authored, genuinely weighted skins with different mesh bind spaces. The
  // third part below is genuinely rigid, attached to that same weighted head.
  while (f.bin.size() % 4)
    f.bin.push_back(0);
  auto start = f.bin.size();
  for (size_t v = 0; v < 4; ++v)
    for (size_t k = 0; k < 4; ++k) {
      f.bin.push_back(0);
      f.bin.push_back(0);
    }
  const auto view = f.j["bufferViews"].size();
  f.j["bufferViews"].push_back({{"buffer", 0},
                                {"byteOffset", start},
                                {"byteLength", f.bin.size() - start}});
  const auto joints = f.j["accessors"].size();
  f.j["accessors"].push_back({{"bufferView", view},
                              {"componentType", 5123},
                              {"count", 4},
                              {"type", "VEC4"}});
  auto weights =
      f.values({1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0}, 4, "VEC4");
  f.j["meshes"][0]["primitives"][0]["attributes"]["JOINTS_0"] = joints;
  f.j["meshes"][0]["primitives"][0]["attributes"]["WEIGHTS_0"] = weights;
  auto one =
      f.values({1.2f, 0, 0, 0, 0, 1.2f, 0, 0, 0, 0, 1.2f, 0, .2f, -.3f, 0, 1},
               16, "MAT4");
  auto two = f.values({1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, -.3f, -.3f, -.2f, 1},
                      16, "MAT4");
  f.j["skins"] = {{{"name", "First exact head bind"},
                   {"joints", {head}},
                   {"inverseBindMatrices", one}},
                  {{"name", "Second exact head bind"},
                   {"joints", {head}},
                   {"inverseBindMatrices", two}}};
  f.j["nodes"][1]["skin"] = 0;
  f.j["nodes"][2]["skin"] = 1;
  f.j["nodes"][head]["children"].push_back(root);
  f.j["nodes"].push_back({{"name", "Actual spring root"},
                          {"translation", {0, .03f, 0}},
                          {"children", {root + 1}}});
  f.j["nodes"].push_back(
      {{"name", "Actual spring tail"}, {"translation", {0, .04f, 0}}});
  f.j["extensions"]["VRMC_springBone"] = {
      {"specVersion", "1.0"},
      {"colliders",
       {{{"node", head},
         {"shape",
          {{"sphere", {{"offset", {.01f, .02f, .03f}}, {"radius", .015f}}}}}}}},
      {"colliderGroups", {{{"name", "Actual collider"}, {"colliders", {0}}}}},
      {"springs",
       {{{"name", "Explicit ordered spring"},
         {"joints",
          {{{"node", root},
            {"stiffness", .4f},
            {"gravityDir", {.2f, -.9f, .1f}}},
           {{"node", root + 1}, {"dragForce", .3f}}}},
         {"center", head},
         {"colliderGroups", {0}}}}}};
  for (const char *kind : {"roll", "aim", "rotation"}) {
    auto id = f.j["nodes"].size();
    J constraint = {{"source", head}, {"weight", .7f}};
    if (std::string_view(kind) == "roll")
      constraint["rollAxis"] = "Y";
    if (std::string_view(kind) == "aim")
      constraint["aimAxis"] = "PositiveZ";
    f.j["nodes"][0]["children"].push_back(id);
    f.j["nodes"].push_back(
        {{"name", std::string("Actual ") + kind + " constraint"},
         {"extensions",
          {{"VRMC_node_constraint",
            {{"specVersion", "1.0"}, {"constraint", {{kind, constraint}}}}}}}});
  }
  const auto accessory = f.j["nodes"].size();
  f.j["nodes"][head]["children"].push_back(accessory);
  f.j["nodes"].push_back({{"name", "Genuine rigid head accessory"},
                          {"mesh", 0},
                          {"translation", {.1f, .2f, -.1f}},
                          {"weights", {.6f}}});
  // A real unweighted source-joint chain exceeds the editable-group cap, while
  // remaining within the unchanged rig/node quotas. Every original node and
  // authored IBM stays in source authority; only mesh-ancestor placement groups
  // are needed to present the three actual surfaces.
  const auto hair = f.j["nodes"].size();
  for (size_t i = 0; i < 130; ++i) {
    auto n = f.j["nodes"].size();
    auto parent = i ? n - 1 : head;
    f.j["nodes"][parent]["children"].push_back(n);
    f.j["nodes"].push_back(
        {{"name", "Original unweighted hair joint " + std::to_string(i)},
         {"translation", {0, .001f, 0}}});
  }
  for (size_t skin = 0; skin < 2; ++skin) {
    while (f.bin.size() % 4)
      f.bin.push_back(0);
    auto offset = f.bin.size();
    for (size_t joint = 0; joint <= 130; ++joint) {
      std::array<float, 16> matrix{1, 0, 0, 0, 0, 1, 0, 0,
                                   0, 0, 1, 0, 0, 0, 0, 1};
      if (!joint) {
        if (skin == 0) {
          matrix[0] = matrix[5] = matrix[10] = 1.2f;
          matrix[12] = .2f;
          matrix[13] = -.3f;
        } else {
          matrix[12] = -.3f;
          matrix[13] = -.3f;
          matrix[14] = -.2f;
        }
      }
      for (float value : matrix)
        import_fixture::word(f.bin, std::bit_cast<uint32_t>(value));
      if (joint)
        f.j["skins"][skin]["joints"].push_back(hair + joint - 1);
    }
    auto view = f.j["bufferViews"].size();
    f.j["bufferViews"].push_back({{"buffer", 0},
                                  {"byteOffset", offset},
                                  {"byteLength", f.bin.size() - offset}});
    auto accessor = f.j["accessors"].size();
    f.j["accessors"].push_back({{"bufferView", view},
                                {"componentType", 5126},
                                {"count", 131},
                                {"type", "MAT4"}});
    f.j["skins"][skin]["inverseBindMatrices"] = accessor;
  }
  for (auto &node : f.j["nodes"])
    if (node.value("name", std::string{}) == "Actual rotation constraint")
      node["extensions"]["VRMC_node_constraint"]["constraint"]["rotation"]
          ["source"] = hair + 129;
  f.j["extensionsUsed"].push_back("VRMC_springBone");
  f.j["extensionsUsed"].push_back("VRMC_node_constraint");
  return f;
}
void independent(const Scene &scene, const std::filesystem::path &output,
                 double model_scale = 1) {
  cgltf_options options{};
  cgltf_data *raw = nullptr;
  check(cgltf_parse_file(&options, output.c_str(), &raw) ==
            cgltf_result_success,
        "Independent cgltf consumer parses actual source-version V1 output");
  std::unique_ptr<cgltf_data, decltype(&cgltf_free)> owner(raw, cgltf_free);
  check(cgltf_load_buffers(&options, raw, output.c_str()) ==
                cgltf_result_success &&
            cgltf_validate(raw) == cgltf_result_success,
        "Independent output accessors, index tables and buffers are valid");
  auto surfaces = scene.preview_surfaces();
  size_t parts = 0, corners = 0;
  float error = 0;
  const auto original_bytes = surfaces.front().appearance->original_bytes;
  cgltf_data *original = nullptr;
  check(cgltf_parse(&options, original_bytes->data(), original_bytes->size(),
                    &original) == cgltf_result_success,
        "Independent reader captures the same immutable original GLB bytes");
  std::unique_ptr<cgltf_data, decltype(&cgltf_free)> original_owner(original,
                                                                    cgltf_free);
  check(
      cgltf_load_buffers(&options, original, nullptr) == cgltf_result_success,
      "Independent original accessor buffers load without filesystem re-read");
  for (size_t n = 0; n < raw->nodes_count; ++n) {
    const auto &node = raw->nodes[n];
    if (!node.mesh)
      continue;
    const auto mesh = size_t(node.mesh - raw->meshes);
    check(mesh < surfaces.size(),
          "Every emitted current primitive has one native surface witness");
    const auto &surface = surfaces[mesh];
    auto expected = surface.preview_mesh();
    auto world = surface.world_matrix();
    check(bool(node.skin) ==
              bool(surface.deformation && surface.deformation->skin),
          "Real source skins and genuine rigid parts retain their respective "
          "ownership without dummy skins");
    std::array<float, 16> node_world;
    cgltf_node_transform_world(&node, node_world.data());
    const auto &primitive = node.mesh->primitives[0];
    auto attribute = [](const cgltf_attribute *attrs, size_t count,
                        cgltf_attribute_type type,
                        int set = 0) -> const cgltf_accessor * {
      for (size_t i = 0; i < count; ++i)
        if (attrs[i].type == type && attrs[i].index == set)
          return attrs[i].data;
      return nullptr;
    };
    const auto *position =
        attribute(primitive.attributes, primitive.attributes_count,
                  cgltf_attribute_type_position);
    check(position, "Emitted surface has actual POSITION accessor");
    auto count = primitive.indices ? primitive.indices->count : position->count;
    check(
        count == expected.indices.size(),
        "Every ordered current triangle corner survives source graph emission");
    const auto &appearance = *surface.appearance;
    check(appearance.source_mesh >= 0 && appearance.source_primitive >= 0 &&
              size_t(appearance.source_mesh) < original->meshes_count &&
              size_t(appearance.source_primitive) < original->meshes[appearance.source_mesh].primitives_count,
          "Original mesh/primitive identities authorize the independent sampling oracle");
    const auto &original_primitive = original->meshes[appearance.source_mesh].primitives[appearance.source_primitive];
    for (int set = 0; set < 8; ++set) {
      const auto *before_uv = attribute(original_primitive.attributes, original_primitive.attributes_count, cgltf_attribute_type_texcoord, set);
      if (!before_uv) continue;
      const auto *current_uv = attribute(primitive.attributes, primitive.attributes_count, cgltf_attribute_type_texcoord, set);
      check(current_uv != nullptr, "Every real authored UV set remains an emitted accessor");
      const auto original_count = original_primitive.indices ? original_primitive.indices->count : before_uv->count;
      check(original_count == count, "Original ordered source corners match the actual emitted sampling domain");
      for (size_t corner = 0; corner < count; ++corner) {
        const auto old_vertex = original_primitive.indices ? cgltf_accessor_read_index(original_primitive.indices, corner) : corner;
        const auto new_vertex = primitive.indices ? cgltf_accessor_read_index(primitive.indices, corner) : corner;
        float before_value[2], current_value[2];
        check(cgltf_accessor_read_float(before_uv, old_vertex, before_value, 2) &&
                  cgltf_accessor_read_float(current_uv, new_vertex, current_value, 2) &&
                  std::bit_cast<uint32_t>(before_value[0]) == std::bit_cast<uint32_t>(current_value[0]) &&
                  std::bit_cast<uint32_t>(before_value[1]) == std::bit_cast<uint32_t>(current_value[1]),
              "Independent source UV float bits remain exact at every ordered emitted corner");
      }
    }
    auto point = [](const std::array<float, 16> &m, Vec3 p) {
      return Vec3{m[0] * p.x + m[4] * p.y + m[8] * p.z + m[12],
                  m[1] * p.x + m[5] * p.y + m[9] * p.z + m[13],
                  m[2] * p.x + m[6] * p.y + m[10] * p.z + m[14]};
    };
    std::vector<std::array<float, 16>> skin;
    if (node.skin)
      for (size_t j = 0; j < node.skin->joints_count; ++j) {
        std::array<float, 16> w,
            b{1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1}, product{};
        cgltf_node_transform_world(node.skin->joints[j], w.data());
        if (node.skin->inverse_bind_matrices)
          check(cgltf_accessor_read_float(node.skin->inverse_bind_matrices, j,
                                          b.data(), 16),
                "Independent authored per-skin inverse bind decodes");
        for (size_t c = 0; c < 4; ++c)
          for (size_t r = 0; r < 4; ++r)
            for (size_t k = 0; k < 4; ++k)
              product[c * 4 + r] += w[k * 4 + r] * b[c * 4 + k];
        skin.push_back(product);
      }
    if (node.skin) {
      const auto &a = *surface.appearance;
      const auto *before = original->nodes[size_t(a.source_node)].skin;
      check(before && a.source_joint_nodes.size() == node.skin->joints_count,
            "Skin/joint correspondence uses authenticated original node IDs, "
            "not names");
      const auto fitted_binds = surface.rig_source ? surface.deformation->skeleton->inverse_bind() :
          std::vector<RigMatrix>{};
      for (size_t j = 0; j < a.source_joint_nodes.size(); ++j) {
        std::array<float, 16> wanted{1, 0, 0, 0, 0, 1, 0, 0,
                                     0, 0, 1, 0, 0, 0, 0, 1},
            actual{};
        if (!fitted_binds.empty()) {
          wanted = fitted_binds.at(j);
        } else {
          for (size_t old = 0; old < before->joints_count; ++old)
            if (before->joints[old] == original->nodes + a.source_joint_nodes[j] && before->inverse_bind_matrices)
              check(cgltf_accessor_read_float(before->inverse_bind_matrices, old, wanted.data(), 16),
                    "Original authored IBM accessor independently decodes");
        }
        check(cgltf_accessor_read_float(node.skin->inverse_bind_matrices, j,
                                        actual.data(), 16),
              "Current bone-aligned IBM accessor independently decodes");
        if (model_scale != 1)
          for (size_t axis = 0; axis < 3; ++axis)
            wanted[12 + axis] = float(wanted[12 + axis] * model_scale);
        check(std::equal(actual.begin(), actual.end(), wanted.begin(),
                         [](float x, float y) {
                           return std::bit_cast<uint32_t>(x) ==
                                  std::bit_cast<uint32_t>(y);
                         }),
              "Each skin retains its current inverse binds in the emitted model units");
      }
    }
    for (size_t c = 0; c < count; ++c) {
      auto v = primitive.indices
                   ? cgltf_accessor_read_index(primitive.indices, c)
                   : c;
      float components[3];
      check(cgltf_accessor_read_float(position, v, components, 3),
            "Independent current POSITION accessor decodes");
      for (size_t t = 0; t < primitive.targets_count; ++t) {
        float weight = node.weights_count         ? node.weights[t]
                       : node.mesh->weights_count ? node.mesh->weights[t]
                                                  : 0;
        auto delta = attribute(primitive.targets[t].attributes,
                               primitive.targets[t].attributes_count,
                               cgltf_attribute_type_position);
        if (delta) {
          float d[3];
          check(cgltf_accessor_read_float(delta, v, d, 3),
                "Independent POSITION target accessor decodes");
          for (size_t k = 0; k < 3; ++k)
            components[k] += weight * d[k];
        }
      }
      Vec3 p{components[0], components[1], components[2]}, actual{};
      if (node.skin)
        for (int set = 0;; ++set) {
          auto joints =
              attribute(primitive.attributes, primitive.attributes_count,
                        cgltf_attribute_type_joints, set);
          if (!joints)
            break;
          auto weights =
              attribute(primitive.attributes, primitive.attributes_count,
                        cgltf_attribute_type_weights, set);
          float js[4], ws[4];
          check(weights && cgltf_accessor_read_float(joints, v, js, 4) &&
                    cgltf_accessor_read_float(weights, v, ws, 4),
                "Independent original joint slots and real nonzero influences "
                "decode");
          for (size_t k = 0; k < 4; ++k)
            if (ws[k] != 0)
              actual += point(skin.at(size_t(js[k])), p) * ws[k];
        }
      else
        actual = point(node_world, p);
      auto native = expected.positions[expected.indices[c]];
      auto wanted = world.point({native.x, native.y, native.z});
      error = std::max(error,
                       length(actual - Vec3{float(wanted[0]), float(wanted[1]),
                                            float(wanted[2])}));
      ++corners;
    }
    ++parts;
  }
  check(parts == surfaces.size() && error < 2e-6f,
        "Independent posed skin/rigid world corners match actual native "
        "geometry within two micrometres");
  std::cout << "VRM1 independent corners=" << corners << " maxerror=" << error
            << '\n';
  auto emitted = json(output);
  check(emitted["extensions"]["VRMC_vrm"]["specVersion"] == "1.0" &&
            !emitted["extensions"].contains("VRM"),
        "Output preserves actual VRM1 version without legacy relabel");
}

void spring_preview(const std::filesystem::path &out) {
  std::filesystem::create_directories(out);
  constexpr double step = 1. / 72;
  constexpr size_t frames = 48;
  J results = J::object();
  for (const std::string mode : {"free", "sphere", "capsule", "skip", "world"}) {
    auto fixture = metadata_source();
    auto &nodes = fixture.j.at("nodes");
    const auto find_node = [&](const char *name) {
      const auto found = std::ranges::find_if(nodes, [&](const J &node) { return node.value("name", "") == name; });
      if (found == nodes.end()) throw std::logic_error(std::string("Missing fixture node ") + name);
      return uint32_t(found - nodes.begin());
    };
    const auto head = uint32_t(fixture.j.at("extensions").at("VRMC_vrm").at("humanoid")
        .at("humanBones").at("head").at("node"));
    const auto root = find_node("Actual spring root");
    const auto tail = find_node("Actual spring tail");
    const auto accessory = find_node("Genuine rigid head accessory");
    std::erase(nodes[head].at("children").get_ref<J::array_t &>(), J(accessory));
    if (mode == "skip") {
      nodes[root]["children"] = {nodes.size(), accessory};
      nodes.push_back({{"name", "Unsimulated intermediate"}, {"translation", {0, .014, 0}},
                       {"children", {tail}}});
      nodes[tail]["translation"] = {0, .026, 0};
    } else {
      nodes[root]["children"].push_back(accessory);
    }
    const auto bind = fixture.values({1,0,0,0, 0,1,0,0, 0,0,1,0, 0,0,0,1,
                                      1,0,0,0, 0,1,0,0, 0,0,1,0, 0,0,0,1}, 16, "MAT4");
    for (auto &skin : fixture.j.at("skins")) {
      skin["joints"] = {head, root};
      skin["inverseBindMatrices"] = bind;
    }
    const auto joint_accessor = fixture.j.at("meshes").at(0).at("primitives").at(0).at("attributes").at("JOINTS_0").get<size_t>();
    const auto joint_buffer = fixture.j.at("accessors").at(joint_accessor).at("bufferView").get<size_t>();
    const auto joint_offset = fixture.j.at("bufferViews").at(joint_buffer).at("byteOffset").get<size_t>();
    for (size_t v = 0; v < 4; ++v) fixture.bin.at(joint_offset + 8*v) = 1;
    auto &spring = fixture.j.at("extensions").at("VRMC_springBone");
    auto &chain = spring.at("springs").at(0);
    chain.at("joints") = {{{"node",root}, {"gravityPower",.23}, {"gravityDir",{1,0,0}},
                           {"dragForce",.5}, {"hitRadius",.003}},
                          {{"node",tail}}};
    if (mode == "sphere" || mode == "capsule") {
      J shape = {{"offset", {.012, .07, .003}}, {"radius", .009}};
      if (mode == "capsule") shape["tail"] = {.012, .07, -.011};
      spring.at("colliders").at(0).at("shape") = {{mode, std::move(shape)}};
    } else {
      chain.erase("colliderGroups");
    }
    if (mode == "world") chain.erase("center");
    const auto input = out / (mode + ".vrm");
    fixture.save(input);

    Document doc;
    ImportSettings settings;
    settings.paint_resolution = 64;
    doc.import_asset(input, settings);
    check(doc.wait_asset() && doc.wait_mesh() && doc.frame().state->error.empty(),
          (mode + " spring metadata imports through Document").c_str());
    const auto authored = doc.copy_scene();
    const auto untouched = authored.encode();
    const auto rig = std::ranges::find_if(authored.objects(), [](const SculptObject &o) {
      return o.appearance && o.deformation && o.deformation->skin;
    });
    check(rig != authored.objects().end(), "Original weighted spring palette is present");
    const auto graph = detail::capture_source_rest_graph(authored, rig->id);
    const auto &typed = *graph.model->asset->vrm_spring_bone;
    const auto &chain_data = typed.chains.at(0);
    const auto &segment = chain_data.segments.at(0);
    const auto &joint = segment.head;
    check(joint.stiffness == 1 && joint.drag == .5f && chain_data.segments.size() == 1 &&
          segment.tail == tail && joint.node == root && chain_data.center.has_value() == (mode != "world"),
          "Spring settings use the VRM 1.0 schema defaults and original node IDs");
    const auto initial = detail::source_rest_pose(graph);
    const auto node_origin = [](const detail::SourceRestPose &p, size_t n) {
      const auto &row = p.world.at(n);
      return Vec3{row[12], row[13], row[14]};
    };
    detail::VrmSpringPreview solver, scaled, clean;
    const auto scale = AffineTransform(std::array<double,16>{1.75,0,0,0, 0,1.75,0,0, 0,0,1.75,0, .24,-.19,.31,1});
    double length_error = 0, scale_error = 0;
    J motion = J::array();
    for (size_t i = 0; i < frames; ++i) {
      auto pose = initial;
      const auto constraints = detail::evaluate_vrm1_constraint_pose(graph, pose, {});
      AffineTransform placement;
      if (i > 0) {
        const auto x = .02 * std::sin(i*.18);
        placement = AffineTransform(std::array<double,16>{1,0,0,0, 0,1,0,0, 0,0,1,0, x,0,0,1});
      }
      if (i == 9) {
        bool stopped = false;
        size_t calls = 0;
        try { solver.step(graph, constraints, placement, step, [&]{ return ++calls > 2; }); }
        catch (const std::runtime_error &) { stopped = true; }
        check(stopped, "Cancelling spring evaluation after starting does not publish history");
      }
      const auto evaluated = solver.step(graph, constraints, placement, step);
      const auto comparison = clean.step(graph, constraints, placement, step);
      if (i == 9) check(evaluated.local == comparison.local && evaluated.world == comparison.world,
                        "A cancelled step retries bit for bit");
      const auto uniform = scaled.step(graph, constraints, scale*placement, step);
      const auto pos = node_origin(evaluated, tail);
      const auto rest = node_origin(evaluated, root);
      length_error = std::max(length_error, double(std::abs(length(pos-rest)-.04f)));
      scale_error = std::max(scale_error, double(length(pos-node_origin(uniform,tail))));
      motion.push_back({pos.x + placement.matrix()[12], pos.y, pos.z});
    }
    check(length_error < 2e-6 && scale_error < 2e-6, "Spring length and positive uniform scale are preserved");
    check(motion.front() != motion.back(), "The original tail follows its simulated trajectory");
    if (mode == "free") {
      detail::VrmSpringScenePreview playback;
      const auto frame = detail::vrm_spring_preview(authored, playback, step);
      check(frame && frame->object(rig->id).deformation != rig->deformation,
            "The spring rotation reaches the detached original skin palette");
      const auto rigid = std::ranges::find_if(authored.objects(), [&](const SculptObject &o) {
        const auto identity = detail::source_rig_instance(authored, o);
        return identity && identity->source_node == accessory;
      });
      check(rigid != authored.objects().end() && frame->world_matrix(rigid->id).matrix() != authored.world_matrix(rigid->id).matrix(),
            "The same spring pose moves the captured rigid attachment");
      doc.select_object(rig->id);
      check(doc.wait_mesh() && doc.frame().state->can_preview_springs,
            "The selected avatar enables the shared VRM spring preview command");
      const auto baseline = doc.frame();
      const auto selected_scene = doc.copy_scene().encode();
      doc.toggle_vrm_springs();
      check(doc.wait_mesh() && doc.frame().state->spring_preview_instance && !doc.object_editable(rig->id),
            "Play publishes a detached GPU surface while preserving authored edit ownership");
      const auto first = doc.frame().surface;
      const auto differs = [](const Mesh &a, const Mesh &b) {
        return !std::ranges::equal(a.positions, b.positions, [](Vec3 x, Vec3 y) { return length(x-y) < 1e-6f; });
      };
      const auto until = std::chrono::steady_clock::now() + std::chrono::seconds(5);
      while (!differs(first->mesh, doc.frame().surface->mesh) && std::chrono::steady_clock::now() < until)
        std::this_thread::sleep_for(std::chrono::milliseconds(2));
      check(differs(baseline.surface->mesh, first->mesh) && differs(first->mesh, doc.frame().surface->mesh),
            "The mesh worker publishes multiple different hardware-skinned preview frames");
      const auto saved = out / "rest.dsculpt";
      doc.save_async(saved).get();
      const auto reopened = Scene::load(saved);
      check(reopened.encode() == selected_scene && authored.encode() == untouched,
            "Spring tail history leaves the authored source and ordered Save exact");
      doc.toggle_vrm_springs();
      check(doc.wait_mesh() && !doc.frame().state->spring_preview_instance && doc.object_editable(rig->id) &&
            !differs(baseline.surface->mesh, doc.frame().surface->mesh) && doc.copy_scene().encode() == selected_scene,
            "Stop restores the authored view and edit ownership without a history entry");
      detail::VrmSpringScenePreview fresh;
      const auto replay = detail::vrm_spring_preview(reopened, fresh, step);
      check(replay && frame->world_matrix(rigid->id).matrix() == replay->world_matrix(rigid->id).matrix(),
            "Reopening rederives spring settings and gives a fresh identical preview");
      SpatialFrame input;
      input.focused = input.head_valid = true;
      input.head.position = {0, 1.6f, 0};
      auto &hand = input.hands[1];
      hand.tracked.valid = true;
      hand.tracked.grip.position = {0, 1.48f, -.5f};
      const auto send = [&](float x = 0, float y = 0, bool press = false) {
        ++input.sequence;
        input.time += .05;
        hand.x = x;
        hand.y = y;
        hand.joystick = press;
        doc.submit(input);
        if (!doc.wait_input()) throw std::runtime_error("Spring controller endpoint timeout");
      };
      const auto sector = [&](int index) {
        const auto angle = index * std::numbers::pi_v<float> / 6;
        send(std::cos(angle), std::sin(angle));
        send(std::cos(angle), std::sin(angle), true);
        send();
      };
      send(); send(0, 0, true); send(); sector(9); sector(9);
      check(doc.frame().state->menu_page == 26 && doc.frame().state->menu_enabled[5],
            "The controller Material View offers VRM spring playback");
      sector(5);
      check(doc.wait_mesh() && doc.frame().state->spring_preview_instance,
            "The spatial palette starts the same native playback");
      send(0, 0, true); send(); sector(9); sector(9);
      sector(5);
      check(doc.wait_mesh() && !doc.frame().state->spring_preview_instance,
            "The same spatial toggle restores the authored view");
    }
    results[mode] = motion;
  }
  check(results["sphere"].front() != results["free"].front() &&
        results["capsule"].front() != results["sphere"].front(), "Both collider shapes change the preview trajectory");
  check(results["world"] != results["free"], "The optional center changes the inertia under model translation");
  std::ofstream(out / "spring-motion.json") << results.dump(2) << '\n';
}

void spring_edit(const std::filesystem::path &out) {
  std::filesystem::create_directories(out);
  auto fixture = metadata_source();
  auto &extension = fixture.j.at("extensions").at("VRMC_springBone");
  auto &source_joint = extension.at("springs").at(0).at("joints").at(0);
  const auto root = source_joint.at("node");
  source_joint.erase("stiffness");
  extension["extras"] = {{"authoredHint", "Keep original metadata"}};
  for (auto &skin : fixture.j.at("skins")) skin.at("joints").at(0) = root;
  const auto input = out / "source.vrm";
  fixture.save(input);
  Document doc;
  ImportSettings settings;
  settings.paint_resolution = 64;
  doc.import_asset(input, settings);
  check(doc.wait_asset() && doc.wait_mesh() && doc.frame().state->error.empty() &&
        doc.frame().state->can_edit_vrm_spring_settings, "The imported VRM enables the spring editor");
  const auto imported = doc.copy_scene();
  const auto rig = std::ranges::find_if(imported.objects(), [](const SculptObject &part) {
    return part.deformation && part.deformation->skin && part.deformation->skeleton;
  });
  check(rig != imported.objects().end(), "The spring fixture has an actual skinned object");
  doc.select_object(rig->id);
  check(doc.wait_mesh(), "The spring fixture selects its weighted mesh");
  const auto draft = doc.draft_scene();
  const auto object = draft.source.object;
  const auto instance = detail::vrm1_spring_edit_instance(draft.scene, draft.scene.active());
  const auto original = draft.scene.encode();
  const auto original_file = out / "original.dsculpt";
  doc.save_async(original_file).get();
  check(instance != 0 && !draft.scene.group(instance).vrm_springs &&
        Scene::load(original_file).encode() == original, "Exportable original settings need no authoring envelope");
  auto edited = extension;
  auto &chain = edited.at("springs").at(0);
  auto &joint = chain.at("joints").at(0);
  joint["gravityPower"] = .27;
  joint["gravityDir"] = {1, 0, 0};
  joint["dragForce"] = .71;
  joint["hitRadius"] = .008;
  edited.at("colliders").at(0).at("shape") = {{"capsule",
      {{"offset", {-.11, .13, 0}}, {"tail", {-.11, .20, 0}}, {"radius", .024}}}};
  auto apply = [&](const J &patch, const AssetSource &source) {
    doc.edit_scene("Edit VRM springs", [object, patch](Scene &work, const auto &stop) {
      detail::replace_vrm_springs(work, object, patch, stop);
    }, source);
  };
  apply(edited, draft.source);
  const auto output = out / "edited.dsculpt";
  doc.save_async(output).get();
  check(doc.wait_asset() && doc.wait_mesh() && doc.frame().state->error.empty(),
        "The background spring edit publishes before the queued Save");
  const auto authored = doc.copy_scene();
  const auto state = authored.encode();
  const auto &owner = authored.group(instance).vrm_springs;
  check(owner && owner->springs->source && *owner->springs->source == edited &&
        *owner->model->asset->vrm_spring_bone->source == extension &&
        *owner->model->original_bytes == bytes(input), "Authored settings retain original source bytes and exact source metadata");
  check(state.at("payload") == original && Scene::load(output).encode() == state,
        "The native project changes only its VRM spring settings and reopens exactly");
  const auto reopened = Scene::load(output);
  auto broken = state;
  broken.at("spring_edits").push_back(state.at("spring_edits").at(0));
  bool duplicate = false;
  try { Scene::decode(broken); }
  catch (const std::invalid_argument &) { duplicate = true; }
  check(duplicate, "Native loading rejects duplicate spring instance ownership");
  auto appended = append_native_scene(draft.scene, reopened);
  const auto appended_id = appended.scene.active().id;
  const auto appended_root = detail::vrm1_spring_edit_instance(appended.scene, appended.scene.active());
  check(appended_id != object && appended_root && appended_root != instance &&
        !appended.scene.group(instance).vrm_springs &&
        *appended.scene.group(appended_root).vrm_springs->springs->source == edited &&
        Scene::decode(appended.scene.encode()).encode() == appended.scene.encode(),
        "Appending a native scene isolates per-instance edits and retains both namespaces");
  auto removed = authored;
  std::vector<uint64_t> children;
  for (const auto &group : removed.groups())
    if (group.parent == instance) children.push_back(group.id);
  for (const auto id : children) removed.erase_group(id);
  check(!children.empty() && !removed.group(instance).vrm_springs, "Removing the last original child clears the orphan settings");
  removed.validate();

  detail::VrmSpringScenePreview old_preview, new_preview, open_preview;
  const auto old_pose = detail::vrm_spring_preview(draft.scene, old_preview, 1. / 72);
  const auto new_pose = detail::vrm_spring_preview(authored, new_preview, 1. / 72);
  const auto open_pose = detail::vrm_spring_preview(reopened, open_preview, 1. / 72);
  const auto world = [](const Scene &scene, uint64_t id) {
    const auto &deformation = *scene.object(id).deformation;
    return deformation.skeleton->world(deformation.pose);
  };
  check(new_pose && open_pose && world(*new_pose, object) != world(old_pose ? *old_pose : draft.scene, object) &&
        world(*new_pose, object) == world(*open_pose, object),
        "The edited forces reach the original skin and reopen with the same first frame");
  const auto rest = doc.frame().surface;
  doc.toggle_vrm_springs();
  check(doc.wait_mesh() && doc.frame().state->spring_preview_instance &&
        !doc.frame().state->can_edit_vrm_spring_settings &&
        !std::ranges::equal(doc.frame().surface->mesh.positions, rest->mesh.positions,
            [](Vec3 a, Vec3 b) { return length(a - b) < 1e-6f; }),
        "Shared playback uses the edited GPU skin and temporarily disables the editor");
  doc.save_async(out / "during.dsculpt").get();
  doc.toggle_vrm_springs();
  check(doc.wait_mesh() && doc.frame().state->can_edit_vrm_spring_settings &&
        bytes(out / "during.dsculpt") == bytes(output), "Preview preserves the edited project byte for byte");

  std::vector<uint64_t> exported_ids;
  for (const auto &part : authored.preview_surfaces()) exported_ids.push_back(part.id);
  const auto exported = detail::emission_export_subset(authored, exported_ids).encode();
  for (const auto format : {AssetExportFormat::Avatar, AssetExportFormat::EditableAvatar256}) {
    const bool editable = format != AssetExportFormat::Avatar;
    const auto target = out / (editable ? "edited-editable.vrm" : "edited.vrm");
    doc.export_asset(target, format).get();
    const auto emitted = json(target);
    detail::validate_vrm1_metadata(emitted, {}, true);
    const auto &spring = emitted.at("extensions").at("VRMC_springBone");
    const auto &capsule = spring.at("colliders").at(0).at("shape").at("capsule");
    const auto &output_joint = spring.at("springs").at(0).at("joints").at(0);
    const auto matches = [](const J &a, const J &b, const char *key) {
      return std::abs(a.at(key).get<double>() - b.at(key).get<double>()) < 1e-7;
    };
    check(matches(output_joint, joint, "gravityPower") && matches(output_joint, joint, "dragForce") &&
          matches(output_joint, joint, "hitRadius") && output_joint.at("gravityDir") == joint.at("gravityDir") &&
          matches(capsule, edited.at("colliders").at(0).at("shape").at("capsule"), "radius") &&
          capsule.at("tail") == edited.at("colliders").at(0).at("shape").at("capsule").at("tail") &&
          spring.at("extras") == edited.at("extras"), "Portable VRM carries the edited capsule, forces and retained extras");
    if (editable) {
      const auto native = extract_native_authoring(bytes(target));
      check(native && native->encode() == exported, "Editable VRM restores the exact authored avatar subset");
    }
  }
  bool stale = false;
  try { apply(edited, draft.source); }
  catch (const std::logic_error &) { stale = true; }
  check(stale && doc.copy_scene().encode() == state, "A stale editor cannot replace newer authored settings");
  check(doc.undo() && doc.copy_scene().encode() == original && doc.redo() && doc.copy_scene().encode() == state,
        "The edit is one exact Undo and Redo step");
  auto invalid = edited;
  invalid.at("springs").at(0).at("joints").at(0)["dragForce"] = 1.25;
  apply(invalid, doc.draft_scene().source);
  check(doc.wait_asset() && !doc.frame().state->error.empty() && doc.copy_scene().encode() == state,
        "An invalid worker edit leaves the accepted settings intact");
  auto cancelled = doc.copy_scene();
  bool stopped = false;
  try { detail::replace_vrm_springs(cancelled, object, invalid, [] { return true; }); }
  catch (const std::runtime_error &) { stopped = true; }
  check(stopped && cancelled.encode() == state, "Cancellation never publishes partial settings");
  apply(nullptr, doc.draft_scene().source);
  check(doc.wait_asset() && doc.frame().state->error.empty() && doc.copy_scene().encode() == original &&
        doc.undo() && doc.copy_scene().encode() == state, "Restore original returns to the legacy archive and supports Undo");
}

struct VrmXrInput {
  explicit VrmXrInput(Document &target) : doc(target) {
    frame.focused = frame.head_valid = true;
    frame.head.position = {0, 1.6f, 0};
    hand().tracked.valid = true;
    hand().tracked.grip.position = {0, 1.48f, -.5f};
  }
  SpatialHand &hand() { return frame.hands[1]; }
  void send(float x = 0, float y = 0, bool press = false, bool undo = false) {
    ++frame.sequence;
    frame.time += .05;
    hand().x = x;
    hand().y = y;
    hand().joystick = press;
    hand().undo = undo;
    doc.submit(frame);
    if (!doc.wait_input()) throw std::runtime_error("XR avatar authoring input timed out");
  }
  void sector(int index, bool undo = false) {
    const auto angle = index * std::numbers::pi_v<float> / 6;
    send(std::cos(angle), std::sin(angle));
    send(std::cos(angle), std::sin(angle), true, undo);
    send();
  }
  void open_view() {
    send(); send(0, 0, true); send(); sector(9); sector(9);
  }
  Document &doc;
  SpatialFrame frame;
};

void spring_endpoint(const std::filesystem::path &out) {
  std::filesystem::create_directories(out);
  auto fixture = metadata_source();
  auto &extension = fixture.j.at("extensions").at("VRMC_springBone");
  auto &chain = extension.at("springs").at(0);
  auto &joints = chain.at("joints");
  const auto terminal = joints.back().at("node").get<uint32_t>();
  const auto original_nodes = fixture.j.at("nodes").size();
  for (auto &skin : fixture.j.at("skins")) skin.at("joints").at(0) = terminal;
  chain.erase("colliderGroups");
  joints.front()["gravityPower"] = 0;
  joints.back()["gravityPower"] = .57;
  joints.back()["gravityDir"] = {1, 0, 0};
  joints.back()["extras"] = {{"artist", "tail parameters"}};
  const auto input = out / "source.vrm";
  fixture.save(input);
  Document doc;
  ImportSettings settings;
  settings.paint_resolution = 64;
  doc.import_asset(input, settings);
  const auto ready = [&] { return doc.wait_asset() && doc.wait_mesh() && doc.frame().state->error.empty(); };
  check(ready(), "Import the weighted terminal-joint fixture");
  const auto imported = doc.copy_scene();
  const auto rig = std::ranges::find_if(imported.objects(), [](const auto &part) {
    return part.appearance && part.deformation && part.deformation->skin;
  });
  if (rig == imported.objects().end()) throw std::runtime_error("Missing weighted fixture part");
  doc.select_object(rig->id);
  check(ready(), "Select the weighted source surface");
  const auto scene = doc.copy_scene();
  const auto object = scene.active().id;
  const auto instance = detail::vrm1_spring_edit_instance(scene, scene.active());
  const auto &asset = *scene.active().appearance->asset;
  const auto base = scene.encode();
  const auto xr_input = out / "xr-original.dsculpt";
  doc.save_async(xr_input).get();
  check(instance && doc.frame().state->can_edit_vrm_spring_structure && asset.nodes.size() == original_nodes,
        "The original source keeps its own node table");
  VrmXrInput xr(doc);
  const auto view = [&] { return doc.frame().state->vrm_spring_structure; };
  const auto open = [&] { xr.open_view(); xr.sector(7); xr.sector(6); xr.sector(6); };
  const auto stage = [&] {
    check(view() && view()->page == vrm_spring_endpoint_page && doc.frame().state->menu_index == 8,
          "The terminal endpoint editor opens with Back selected");
    xr.sector(5); xr.sector(1); xr.sector(6); xr.sector(5);
  };
  open(); stage();
  const auto offset = view()->endpoint_offset;
  check(std::abs(offset[0] - .01f) < 1e-8f && std::abs(offset[1] - .071f) < 1e-7f &&
        offset[2] == 0 && !view()->changed(), "Coarse and fine adjustments stage a parent-local offset");
  xr.sector(8); xr.sector(8); xr.sector(8);
  check(!view() && doc.copy_scene().encode() == base, "Backing out discards an unaccepted endpoint");
  open(); stage();
  xr.sector(11); xr.sector(8);
  doc.save_async(out / "during-draft.dsculpt").get();
  check(view()->endpoints.at(terminal) == offset && bytes(out / "during-draft.dsculpt") == bytes(xr_input),
        "Save while the endpoint is staged leaves the accepted project exact");
  xr.sector(11);
  const auto accepted_path = out / "xr-accepted.dsculpt";
  doc.save_async(accepted_path).get();
  check(ready(), "Endpoint and spring graph publish in one worker transaction");
  const auto authored = doc.copy_scene();
  const auto accepted = authored.encode();
  const auto reopened = Scene::load(accepted_path);
  const auto &owner = *reopened.group(instance).vrm_springs;
  check(accepted.at("version") == detail::vrm_spring_endpoint_scene_version &&
        accepted.at("payload") == base && reopened.encode() == accepted &&
        owner.endpoints.at(terminal) == offset && *owner.springs->source == extension &&
        *owner.model->original_bytes == bytes(input),
        "Cold Open preserves endpoint ownership, original node IDs, settings and source bytes");
  const auto &segments = owner.springs->chains.front().segments;
  check(segments.size() == 2 && segments.back().head.node == terminal &&
        segments.back().tail == original_nodes, "The original terminal joint acquires a genuine final segment");
  check(doc.undo() && ready() && doc.copy_scene().encode() == base &&
        doc.redo() && ready() && doc.copy_scene().encode() == accepted,
        "One Undo and Redo move between exact accepted projects");
  auto malformed = accepted;
  malformed["spring_edits"][0]["endpoints"][0]["translation"] = {0, 0, 0};
  bool rejected = false;
  try { Scene::decode(malformed); }
  catch (const std::invalid_argument &) { rejected = true; }
  check(rejected, "Zero-length native endpoints are rejected");
  malformed = accepted;
  malformed["spring_edits"][0]["extension"]["springs"][0]["joints"][0]["node"] = original_nodes;
  rejected = false;
  try { Scene::decode(malformed); }
  catch (const std::invalid_argument &) { rejected = true; }
  check(rejected, "Original joint records cannot impersonate an authored endpoint ID");

  const auto pose = [&](const Scene &input_scene) {
    detail::VrmSpringScenePreview playback;
    const auto frame = detail::vrm_spring_preview(input_scene, playback, 1. / 72, {}, instance);
    const auto &d = (frame ? *frame : input_scene).object(object).deformation;
    return d->skeleton->local_matrices(d->pose);
  };
  const auto &ids = reopened.object(object).appearance->source_joint_nodes;
  const auto found = std::ranges::find(ids, terminal);
  check(found != ids.end() && pose(scene).at(found - ids.begin()) != pose(reopened).at(found - ids.begin()),
        "The endpoint drives the originally weighted terminal bone in detached preview");
  const auto baseline = doc.frame().surface;
  doc.toggle_vrm_springs();
  check(ready() && doc.frame().state->spring_preview_instance == instance &&
        !std::ranges::equal(baseline->mesh.positions, doc.frame().surface->mesh.positions,
            [](Vec3 before, Vec3 after) { return length(before - after) < 1e-6f; }),
        "The endpoint publishes visible motion through the hardware-skinned mesh worker");
  doc.toggle_vrm_springs();
  check(ready() && doc.copy_scene().encode() == accepted, "Stopping playback restores the accepted authoring scene");

  xr.open_view(); xr.sector(6); xr.sector(1);
  const auto settings_view = doc.frame().state->vrm_spring_settings;
  check(settings_view && settings_view->selection().chain == 0 && settings_view->selection().index == 1,
        "Spring settings expose the newly simulated original joint");
  xr.sector(5); xr.sector(11);
  check(ready(), "The settings worker retains the authored endpoint while changing its joint parameters");
  const auto tuned = doc.copy_scene();
  check(tuned.group(instance).vrm_springs->endpoints == owner.endpoints &&
        tuned.group(instance).vrm_springs->springs->chains.front().segments.back().head.hit_radius == .005f,
        "The new terminal segment uses its edited hit radius");
  std::vector<uint64_t> surfaces;
  for (const auto &part : tuned.preview_surfaces()) surfaces.push_back(part.id);
  const auto subset = detail::emission_export_subset(tuned, surfaces).encode();
  for (const auto format : {AssetExportFormat::Avatar, AssetExportFormat::EditableAvatar256}) {
    const bool editable = format != AssetExportFormat::Avatar;
    const auto path = out / (editable ? "endpoint-editable.vrm" : "endpoint.vrm");
    doc.export_asset(path, format).get();
    const auto exported = json(path);
    detail::validate_vrm1_metadata(exported, {}, true);
    const auto &portable = exported.at("extensions").at("VRMC_springBone").at("springs").at(0).at("joints");
    const auto child = portable.back().at("node");
    const auto &nodes = exported.at("nodes");
    const auto &parent = nodes.at(portable.at(1).at("node").get<size_t>());
    check(portable.size() == 3 && parent.at("name") == "Actual spring tail" &&
          parent.at("children") == J::array({child}) &&
          nodes.at(child.get<size_t>()).at("translation") == offset &&
          !nodes.at(child.get<size_t>()).contains("mesh") &&
          portable.at(1).at("extras") == joints.back().at("extras"),
          "Portable VRM emits the authored endpoint as an unskinned child and retains joint metadata");
    if (editable) {
      const auto native = extract_native_authoring(bytes(path));
      check(native && native->encode() == subset, "Editable VRM restores the accepted endpoint subset");
    }
  }
  auto scaled = tuned.snapshot();
  scaled.group(instance).transform.scale = 1.5f;
  doc.replace(std::move(scaled));
  check(ready(), "Publish a uniformly enlarged avatar for export");
  const auto scaled_path = out / "endpoint-scaled.vrm";
  doc.export_asset(scaled_path, AssetExportFormat::Avatar).get();
  const auto portable = json(scaled_path);
  const auto &scaled_joints = portable.at("extensions").at("VRMC_springBone").at("springs").at(0).at("joints");
  const auto scaled_offset = portable.at("nodes").at(scaled_joints.back().at("node").get<size_t>())
      .at("translation").get<std::array<float, 3>>();
  check(std::abs(scaled_offset[0] - offset[0] * 1.5f) < 1e-8f &&
        std::abs(scaled_offset[1] - offset[1] * 1.5f) < 1e-8f && scaled_offset[2] == 0,
        "Changing portable model units scales the authored endpoint translation");
  doc.replace(tuned.snapshot());
  check(ready(), "Return to the authored scene before removing the endpoint");
  open(); xr.sector(9); xr.sector(8); xr.sector(11);
  check(ready() && doc.copy_scene().group(instance).vrm_springs->endpoints.empty(),
        "Removing an endpoint keeps the accepted spring settings");
}

void spring_xr_settings(const std::filesystem::path &input, const std::filesystem::path &out) {
  std::filesystem::create_directories(out);
  Document doc;
  doc.open(input);
  check(doc.wait_mesh() && doc.frame().state->error.empty(), "Open the imported original avatar for XR spring settings");
  const auto scene = doc.copy_scene();
  const auto original = scene.encode();
  const auto instance = detail::vrm1_spring_edit_instance(scene, scene.active());
  check(instance && doc.frame().state->can_edit_vrm_spring_settings, "The selected source exposes existing spring settings");
  VrmXrInput xr(doc);
  auto &hand = xr.hand();
  auto &frame = xr.frame;
  const auto send = [&] { xr.send(); };
  const auto sector = [&](int index, bool undo = false) { xr.sector(index, undo); };
  const auto open = [&] {
    xr.open_view();
    check(doc.frame().state->menu_page == 26 && doc.frame().state->menu_enabled[6],
          "The Material View palette enables the spatial spring settings");
    sector(6);
    const auto state = doc.frame().state;
    check(state->vrm_spring_settings && state->menu_page == vrm_spring_settings_page &&
          state->menu_index == 8 && !state->menu_enabled[11] && !state->can_preview_springs,
          "The controller opens a Cancel-default draft on the current source");
  };
  open();
  const auto baseline_view = doc.frame().state->vrm_spring_settings;
  sector(3); sector(3); sector(5);
  const auto adjusted = doc.frame().state->vrm_spring_settings;
  check(adjusted->field == 2 && std::abs(adjusted->value(2) - .55) < 1e-10 &&
        baseline_view->field == 0 && baseline_view->changes.empty() && doc.copy_scene().encode() == original,
        "Thumbstick adjustment publishes a new immutable view and leaves the authored scene exact");
  doc.save_async(out / "during-draft.dsculpt").get();
  check(bytes(input) == bytes(out / "during-draft.dsculpt") && doc.frame().state->vrm_spring_settings == adjusted,
        "Save during unaccepted XR editing keeps the original bytes and the live draft");
  sector(8, true);
  check(!doc.frame().state->vrm_spring_settings && !doc.frame().state->menu && doc.copy_scene().encode() == original,
        "Cancel consumes simultaneous physical Undo and discards the whole draft");

  open();
  sector(5);
  hand.tracked.valid = false;
  send();
  check(!doc.frame().state->vrm_spring_settings && doc.copy_scene().encode() == original,
        "Losing the owning controller retires its unaccepted draft");
  hand.tracked.valid = true;
  send();
  open();
  sector(5);
  frame.focused = false;
  send();
  check(!doc.frame().state->vrm_spring_settings && doc.copy_scene().encode() == original,
        "XR focus loss retires its unaccepted draft");
  frame.focused = true;
  send();
  open();
  sector(5);
  const auto other = std::ranges::find_if(scene.objects(), [&](const SculptObject &object) {
    return object.id != scene.active().id && object.visible;
  });
  check(other != scene.objects().end(), "The avatar fixture can change its selected source object");
  doc.select_object(other->id);
  check(!doc.frame().state->vrm_spring_settings, "Changing selection discards a draft owned by the previous source");
  doc.select_object(scene.active().id);
  check(doc.wait_mesh() && doc.copy_scene().encode() == original, "Changing source does not apply the draft");
  open();
  sector(1); sector(7); sector(7);
  check(doc.frame().state->vrm_spring_settings->changes.empty() && !doc.frame().state->menu_enabled[11],
        "Toggling back to the original collider shape leaves no history to apply");
  sector(0); sector(3); sector(3); sector(5); sector(6); sector(5);
  auto view = doc.frame().state->vrm_spring_settings;
  check(view->fine && std::abs(view->value(2) - .555) < 1e-10,
        "Fine mode uses the smaller increment and preserves the earlier coarse step");
  sector(1); sector(7); sector(2); sector(2); sector(5);
  view = doc.frame().state->vrm_spring_settings;
  check(view->capsule() && view->field == 5 && view->catalog->size() == 2 && view->changes.size() == 2,
        "Switching targets retains the joint edit and makes capsule tail settings available");
  const auto before_revert = view->value(5);
  sector(9);
  view = doc.frame().state->vrm_spring_settings;
  check(!view->capsule() && view->field == 3 && view->changes.size() == 1,
        "Reverting one target leaves the other staged edit and a valid current field");
  sector(7); sector(3); sector(3); sector(5);
  check(std::abs(doc.frame().state->vrm_spring_settings->value(5) - before_revert) < 1e-10,
        "Restaging the capsule tail gives the same fine adjustment");
  sector(11, true);
  const auto accepted = out / "xr-settings.dsculpt";
  doc.save_async(accepted).get();
  check(doc.wait_asset() && doc.wait_mesh() && doc.frame().state->error.empty() && !doc.frame().state->vrm_spring_settings,
        "Apply queues one native asset edit ahead of ordered Save and leaves the controller panel");
  const auto current = doc.copy_scene();
  const auto encoded = current.encode();
  const auto &metadata = *current.group(instance).vrm_springs->springs->source;
  const auto &joint = metadata.at("springs").at(0).at("joints").at(0);
  const auto &shape = metadata.at("colliders").at(0).at("shape");
  check(encoded.at("payload") == original && Scene::load(accepted).encode() == encoded &&
        std::abs(joint.at("dragForce").get<double>() - .555) < 1e-10 && !joint.contains("stiffness") &&
        shape.contains("capsule") && std::abs(shape.at("capsule").at("tail").at(1).get<double>() - before_revert) < 1e-10,
        "Accepted XR settings persist without rewriting unrelated source fields or omitted defaults");
  check(doc.undo() && doc.copy_scene().encode() == original && doc.redo() && doc.copy_scene().encode() == encoded,
        "One Undo and Redo move between the exact original and XR-authored projects");
  std::vector<uint64_t> ids;
  for (const auto &part : current.preview_surfaces()) ids.push_back(part.id);
  const auto exported = detail::emission_export_subset(current, ids).encode();
  for (const auto format : {AssetExportFormat::Avatar, AssetExportFormat::EditableAvatar256}) {
    const bool editable = format != AssetExportFormat::Avatar;
    const auto path = out / (editable ? "xr-settings-editable.vrm" : "xr-settings.vrm");
    doc.export_asset(path, format).get();
    const auto portable = json(path);
    detail::validate_vrm1_metadata(portable, {}, true);
    const auto &spring = portable.at("extensions").at("VRMC_springBone");
    check(std::abs(spring.at("springs").at(0).at("joints").at(0).at("dragForce").get<double>() - .555) < 1e-10 &&
          spring.at("colliders").at(0).at("shape").contains("capsule"), "Portable VRM carries the actual XR-authored settings");
    if (editable) {
      const auto native = extract_native_authoring(bytes(path));
      check(native && native->encode() == exported, "Editable VRM restores the exact XR-authored avatar subset");
    }
  }
}

void spring_xr_structure(const std::filesystem::path &input, const std::filesystem::path &out) {
  std::filesystem::create_directories(out);
  Document doc;
  doc.open(input);
  check(doc.wait_mesh() && doc.frame().state->error.empty(), "Open the source avatar without authored spring bones");
  const auto original = doc.copy_scene().encode();
  const auto source = doc.copy_scene();
  const auto instance = detail::vrm1_spring_edit_instance(source, source.active());
  check(instance && doc.frame().state->can_edit_vrm_spring_structure && !doc.frame().state->can_edit_vrm_spring_settings,
        "The untouched original enables structure authoring in XR");
  VrmXrInput xr(doc);
  const auto sector = [&](int selected, bool undo = false) { xr.sector(selected, undo); };
  const auto view = [&] { return doc.frame().state->vrm_spring_structure; };
  const auto open = [&] {
    xr.open_view();
    check(doc.frame().state->menu_page == 26 && doc.frame().state->menu_enabled[7],
          "The Material View palette exposes spring structure");
    sector(7);
    check(view() && view()->page == vrm_spring_structure_page && doc.frame().state->menu_index == 8 &&
          !doc.frame().state->menu_enabled[11], "Structure opens with Cancel highlighted and Apply disabled");
  };
  const auto find_node = [&](const char *name) {
    const auto &nodes = view()->asset->nodes;
    auto found = std::ranges::find(nodes, name, &ImportedNode::name);
    if (found == nodes.end()) throw std::invalid_argument("Missing original structure test node");
    return size_t(found - nodes.begin());
  };
  const auto select = [&](size_t id) {
    const auto before = view();
    const auto &ids = *before->candidates;
    const auto found = std::ranges::find(ids, id);
    if (found == ids.end()) throw std::invalid_argument("Source choice is outside the actual controller catalog");
    const size_t wanted = found - ids.begin();
    while (view()->option + 10 <= wanted) sector(3);
    while (view()->option >= wanted + 10) sector(2);
    while (view()->option < wanted) sector(1);
    while (view()->option > wanted) sector(0);
    sector(11);
  };
  using Record = detail::VrmSpringRecord;
  open();
  const auto head = find_node("Actual spring root"), tail = find_node("Actual spring tail");
  const auto middle = find_node("Actual spring intermediate"), center = find_node("head");
  const auto &nodes = view()->asset->nodes;
  const auto expected_path = detail::vrm_spring_joint_path(nodes, head, tail);
  auto build_chain = [&] { sector(5); select(head); select(tail); };
  const auto unchanged = view();
  build_chain();
  check(view()->changed() && !unchanged->changed() && view()->record().at("joints") == expected_path &&
        doc.copy_scene().encode() == original, "The controller builds the original joint path in a detached immutable draft");
  sector(8, true);
  check(!view() && doc.copy_scene().encode() == original, "Cancel consumes simultaneous Undo and preserves the exact source");
  open();
  build_chain();
  xr.frame.focused = false;
  xr.send();
  check(!view() && doc.copy_scene().encode() == original, "Focus loss discards a staged structure");
  xr.frame.focused = true;
  xr.send();
  open();
  build_chain();
  sector(6); sector(1); sector(5);
  check(view()->page == vrm_spring_joints_page && view()->record().at("joints").size() == 2,
        "The joint page removes an intermediate while keeping both endpoints");
  sector(4); select(middle);
  check(view()->option == 1 && view()->record().at("joints") == expected_path,
        "A subsequent insertion restores the same original node and order");
  sector(8); sector(10); select(center);
  check(view()->record().at("center") == center, "The picker binds the original ancestor as the spring center");

  sector(3); sector(5); select(middle);
  sector(6); select(center);
  check(view()->record().at("node") == center && view()->record().at("shape").contains("sphere"),
        "Create and reattach a collider while preserving its original shape settings");
  sector(4); sector(5); select(0);
  sector(6);
  check(view()->member_selected() && !doc.frame().state->menu_enabled[4],
        "The group member page keeps the last required collider");
  auto duplicate = *view();
  auto duplicated_links = *duplicate.draft;
  duplicated_links.at("colliderGroups").at(0).at("colliders").push_back(0);
  duplicate.draft = std::make_shared<const J>(std::move(duplicated_links));
  check(!duplicate.enabled(SpatialCommand::SpringStructureMemberToggle),
        "A repeated source link still counts as a single required collider");
  sector(8); sector(3); sector(5); select(tail);
  sector(4); sector(6); sector(1); sector(4);
  check(view()->record().at("colliders") == J::array({0, 1}), "The controller adds a second collider to the group");
  sector(4); sector(8);
  check(view()->record().at("colliders") == J::array({0}), "The controller unlinks one collider without changing the other");
  sector(2); sector(7); sector(4); sector(8);
  check(view()->record().at("colliderGroups") == J::array({0}), "The new chain links to the staged collider group");
  const auto staged = *view()->draft;
  doc.save_async(out / "during-draft.dsculpt").get();
  check(bytes(input) == bytes(out / "during-draft.dsculpt") && view() && *view()->draft == staged,
        "Saving during XR authoring preserves the exact original project and live structure draft");
  sector(11, true);
  const auto path = out / "xr-structure.dsculpt";
  doc.save_async(path).get();
  const bool ready = doc.wait_asset() && doc.wait_mesh();
  if (!doc.frame().state->error.empty()) std::cerr << doc.frame().state->error << '\n';
  check(ready && doc.frame().state->error.empty() && !view() &&
        doc.frame().state->can_preview_springs && doc.frame().state->can_edit_vrm_spring_settings,
        "Apply publishes one worker edit before Save and opens the result to playback and tuning");
  const auto authored = doc.copy_scene();
  const auto &owner = authored.group(instance).vrm_springs;
  const auto encoded = authored.encode();
  check(owner && *owner->springs->source == staged && encoded.at("payload") == original &&
        Scene::load(path).encode() == encoded, "The authored graph reopens exactly over the original native model");
  check(doc.undo() && doc.copy_scene().encode() == original && doc.redo() && doc.copy_scene().encode() == encoded,
        "One Undo and Redo move between the exact original and headset-authored projects");

  open();
  sector(3); sector(9); sector(2);
  check(view()->changed() && !view()->record().contains("colliderGroups") &&
        detail::vrm_spring_records(*view()->draft, Record::Group).empty(),
        "Deleting the only linked collider clears the empty group and the chain reference");
  sector(8);
  check(!view() && doc.copy_scene().encode() == encoded, "Cancelling deletion preserves the already-authored graph");

  std::vector<uint64_t> ids;
  for (const auto &part : authored.preview_surfaces()) ids.push_back(part.id);
  const auto exact = detail::emission_export_subset(authored, ids).encode();
  for (const auto format : {AssetExportFormat::Avatar, AssetExportFormat::EditableAvatar256}) {
    const bool editable = format != AssetExportFormat::Avatar;
    const auto output = out / (editable ? "xr-structure-editable.vrm" : "xr-structure.vrm");
    doc.export_asset(output, format).get();
    const auto emitted = json(output);
    detail::validate_vrm1_metadata(emitted, {}, true);
    const auto &spring = emitted.at("extensions").at("VRMC_springBone");
    const auto &chain = spring.at("springs").at(0);
    check(chain.at("center") == spring.at("colliders").at(0).at("node") &&
          chain.at("joints").size() == 3 && chain.at("colliderGroups") == J::array({0}),
          "Portable output keeps the XR-authored joint path, center and collider association");
    if (editable) {
      const auto native = extract_native_authoring(bytes(output));
      check(native && native->encode() == exact, "Editable VRM restores the exact XR-authored avatar subset");
    }
  }
}

void verify_spatial_spring_structure(const std::filesystem::path &input, const std::filesystem::path &output) {
  const auto original = Scene::load(input);
  const auto actual = Scene::load(output).encode();
  const auto &records = actual.at("spring_edits");
  check(actual.at("payload") == original.encode() && records.size() == 1,
        "The actual OpenXR transaction preserves all original authoring data under one spring edit");
  const auto source = detail::source_rest_identity(original, original.active());
  const auto &extension = records.at(0).at("extension");
  const auto &chains = extension.at("springs");
  const auto &colliders = extension.at("colliders");
  const auto &groups = extension.at("colliderGroups");
  check(chains.size() == 1 && colliders.size() == 1 && groups.size() == 1,
        "The headset builds one original-node chain, collider and group in the selected instance");
  const auto &chain = chains.at(0);
  const auto &joints = chain.at("joints");
  const auto &nodes = source->model->asset->nodes;
  check(joints.size() == 3 && nodes.at(joints.at(0).at("node").get<size_t>()).name == "Actual spring root" &&
        nodes.at(joints.at(1).at("node").get<size_t>()).name == "Actual spring intermediate" &&
        nodes.at(joints.at(2).at("node").get<size_t>()).name == "Actual spring tail" &&
        chain.at("center") == 0 && colliders.at(0).at("node") == 0 &&
        groups.at(0).at("colliders") == J::array({0}) && chain.at("colliderGroups") == J::array({0}),
        "The saved graph keeps the selected source joints, center, attachment, and group membership");
}

void verify_spatial_spring_settings(const std::filesystem::path &input, const std::filesystem::path &output) {
  const auto original = Scene::load(input).encode();
  const auto actual = Scene::load(output).encode();
  const auto &records = actual.at("spring_edits");
  check(actual.at("payload") == original && records.size() == 1,
        "The OpenXR loader preserves all original authoring data under one spring edit");
  const auto &extension = records.at(0).at("extension");
  const auto &joint = extension.at("springs").at(0).at("joints").at(0);
  const auto &shape = extension.at("colliders").at(0).at("shape");
  check(std::abs(joint.at("dragForce").get<double>() - .555) < 1e-10 && !joint.contains("stiffness") &&
        shape.contains("capsule") && !shape.contains("sphere"),
        "The actual XR controller commits the coarse and fine drag increments and collider shape");
}

void spring_structure(const std::filesystem::path &out) {
  std::filesystem::create_directories(out);
  auto fixture = metadata_source();
  const auto original_settings = fixture.j.at("extensions").at("VRMC_springBone");
  const auto &prior_chain = original_settings.at("springs").at(0);
  const auto head = prior_chain.at("center").get<size_t>();
  const auto root = prior_chain.at("joints").at(0).at("node").get<size_t>();
  const auto tail = prior_chain.at("joints").at(1).at("node").get<size_t>();
  auto &nodes = fixture.j.at("nodes");
  const auto middle = nodes.size();
  const auto hair = size_t(std::ranges::find_if(nodes, [](const J &node) {
    return node.value("name", "") == "Original unweighted hair joint 0";
  }) - nodes.begin());
  nodes.at(root).at("children") = {middle};
  nodes.at(tail)["translation"] = {0, .026, 0};
  nodes.push_back({{"name", "Actual spring intermediate"}, {"translation", {0, .014, 0}}, {"children", {tail}}});
  fixture.j.at("extensions").erase("VRMC_springBone");
  std::erase(fixture.j.at("extensionsUsed").get_ref<J::array_t &>(), J("VRMC_springBone"));
  for (auto &skin : fixture.j.at("skins")) skin.at("joints").at(0) = root;
  const auto input = out / "source.vrm";
  fixture.save(input);

  Document doc;
  ImportSettings settings;
  settings.paint_resolution = 64;
  doc.import_asset(input, settings);
  check(doc.wait_asset() && doc.wait_mesh() && doc.frame().state->error.empty(), "Import an avatar without a spring extension");
  const auto imported = doc.copy_scene();
  const auto rig = std::ranges::find_if(imported.objects(), [](const SculptObject &part) {
    return part.deformation && part.deformation->skin;
  });
  check(rig != imported.objects().end(), "The source fixture supplies an original weighted target");
  doc.select_object(rig->id);
  check(doc.wait_mesh() && doc.frame().state->can_edit_vrm_spring_structure &&
        !doc.frame().state->can_edit_vrm_spring_settings && !doc.frame().state->can_preview_springs,
        "The untouched avatar enables structure authoring and has no simulation");
  const auto draft = doc.draft_scene();
  const auto object = draft.source.object;
  const auto instance = detail::vrm1_spring_edit_instance(draft.scene, draft.scene.active());
  const auto source = detail::source_rest_identity(draft.scene, draft.scene.active());
  check(instance && source && !source->model->asset->vrm_spring_bone, "No inferred source spring data substitutes for a new edit");
  const auto original = draft.scene.encode();
  doc.save_async(out / "original.dsculpt").get();

  const auto &source_nodes = source->model->asset->nodes;
  const auto path = detail::vrm_spring_joint_path(source_nodes, root, tail);
  check(path == J::array({{{"node", root}}, {{"node", middle}}, {{"node", tail}}}),
        "Head and tail selection follows the genuine original parent chain in order");
  auto chain = J{{"name", "Native hair chain"}, {"joints", {path.at(0), path.at(2)}}, {"center", head},
                 {"colliderGroups", {2, 0, 1}}};
  const auto slot = detail::vrm_spring_joint_slot(source_nodes, chain, middle);
  check(slot == 1 && !detail::vrm_spring_joint_slot(source_nodes, chain, root) &&
        !detail::vrm_spring_joint_slot(source_nodes, chain, hair), "Joint insertion preserves ordering and rejects duplicate or branched nodes");
  chain.at("joints").insert(chain.at("joints").begin() + std::ptrdiff_t(*slot), path.at(1));
  chain.at("joints").at(0)["gravityPower"] = .19;
  chain.at("joints").at(0)["gravityDir"] = {1, 0, 0};
  chain.at("joints").at(1)["extras"] = {{"authoredHint", "Keep this joint"}};
  auto collider = [](size_t node, double radius) -> J {
    return {{"node", node}, {"shape", {{"sphere", {{"offset", {-.11, .13, 0}}, {"radius", radius}}}}}};
  };
  using Record = detail::VrmSpringRecord;
  auto extension = J{{"specVersion", "1.0"}, {"colliders", {collider(head, .03), collider(root, .018), collider(tail, .011)}},
                     {"colliderGroups", {{{"colliders", {0}}}, {{"colliders", {0, 2}}}, {{"name", "Retained group"}, {"colliders", {1}}}}},
                     {"springs", {chain, {{"joints", detail::vrm_spring_joint_path(source_nodes, hair, hair + 1)}, {"colliderGroups", {1}}}}}};
  detail::erase_vrm_spring_record(extension, Record::Collider, 0);
  check(extension.at("colliders").size() == 2 && extension.at("colliderGroups").size() == 2 &&
        extension.at("colliderGroups").at(0).at("colliders") == J::array({1}) &&
        extension.at("colliderGroups").at(1).at("colliders") == J::array({0}) &&
        extension.at("springs").at(0).at("colliderGroups") == J::array({1, 0}) &&
        extension.at("springs").at(1).at("colliderGroups") == J::array({0}),
        "Collider deletion removes the empty group and remaps surviving references in order");
  detail::erase_vrm_spring_record(extension, Record::Group, 0);
  check(extension.at("colliderGroups").size() == 1 && extension.at("springs").at(0).at("colliderGroups") == J::array({0}) &&
        !extension.at("springs").at(1).contains("colliderGroups") && extension.at("springs").at(0).at("joints").at(1) == chain.at("joints").at(1),
        "Deleting a group clears only its bindings and leaves surviving joint data exact");

  auto apply = [&](const J &settings) {
    doc.edit_scene("Build spring structure", [object, settings](Scene &work, const auto &stop) {
      detail::replace_vrm_springs(work, object, settings, stop);
    }, doc.draft_scene().source);
  };
  apply(extension);
  const auto edited_file = out / "authored.dsculpt";
  doc.save_async(edited_file).get();
  check(doc.wait_asset() && doc.wait_mesh() && doc.frame().state->error.empty() &&
        doc.frame().state->can_edit_vrm_spring_structure && doc.frame().state->can_edit_vrm_spring_settings &&
        doc.frame().state->can_preview_springs, "The accepted graph publishes before Save and enables playback and tuning");
  const auto authored = doc.copy_scene();
  const auto encoded = authored.encode();
  const auto &edit = authored.group(instance).vrm_springs;
  check(encoded.at("payload") == original && Scene::load(edited_file).encode() == encoded &&
        edit && *edit->springs->source == extension && *edit->model->original_bytes == bytes(input),
        "A new spring graph preserves the original source and authored scene through reopen");
  const auto rest = doc.frame().surface;
  doc.toggle_vrm_springs();
  check(doc.wait_mesh() && doc.frame().state->spring_preview_instance && !doc.frame().state->can_edit_vrm_spring_structure &&
        !std::ranges::equal(doc.frame().surface->mesh.positions, rest->mesh.positions,
                            [](Vec3 a, Vec3 b) { return length(a - b) < 1e-6f; }),
        "A newly authored chain drives the original mesh on the selected GPU");
  doc.toggle_vrm_springs();
  check(doc.wait_mesh() && doc.frame().state->can_edit_vrm_spring_structure, "Stopping preview restores structure editing");

  std::vector<uint64_t> ids;
  for (const auto &part : authored.preview_surfaces()) ids.push_back(part.id);
  const auto owner = detail::emission_export_subset(authored, ids).encode();
  for (const auto format : {AssetExportFormat::Avatar, AssetExportFormat::EditableAvatar256}) {
    const bool editable = format != AssetExportFormat::Avatar;
    const auto output = out / (editable ? "authored-editable.vrm" : "authored.vrm");
    doc.export_asset(output, format).get();
    const auto emitted = json(output);
    detail::validate_vrm1_metadata(emitted, {}, true);
    const auto &spring = emitted.at("extensions").at("VRMC_springBone");
    const auto &emitted_chain = spring.at("springs").at(0);
    const auto &emitted_nodes = emitted.at("nodes");
    check(std::ranges::count(emitted.at("extensionsUsed"), J("VRMC_springBone")) == 1 &&
          emitted_chain.at("joints").size() == 3 &&
          emitted_nodes.at(emitted_chain.at("joints").at(1).at("node").get<size_t>()).at("name") == "Actual spring intermediate" &&
          spring.at("colliderGroups").at(0).at("colliders") == J::array({0}) &&
          spring.at("colliders").at(0).at("node") == emitted_chain.at("joints").at(0).at("node"),
          "Portable output adds the versioned extension and rebinds the newly authored references");
    if (editable) {
      const auto native = extract_native_authoring(bytes(output));
      check(native && native->encode() == owner, "Editable VRM restores the exact newly authored avatar subset");
    }
  }
  while (!detail::vrm_spring_records(extension, Record::Chain).empty()) detail::erase_vrm_spring_record(extension, Record::Chain, 0);
  while (!detail::vrm_spring_records(extension, Record::Collider).empty()) detail::erase_vrm_spring_record(extension, Record::Collider, 0);
  check(extension == J{{"specVersion", "1.0"}}, "Removing the last records omits all empty optional tables");
  apply(extension);
  check(doc.wait_asset() && doc.frame().state->error.empty() && doc.copy_scene().encode() == original &&
        !doc.frame().state->can_preview_springs && doc.undo() && doc.copy_scene().encode() == encoded,
        "Removing the whole added graph recovers the original scene and can be undone");
}

void physics_scale_export(const std::filesystem::path &out) {
  std::filesystem::create_directories(out);
  auto fixture = metadata_source();
  auto &spring = fixture.j.at("extensions").at("VRMC_springBone");
  auto &colliders = spring.at("colliders");
  const auto head = colliders.at(0).at("node");
  colliders.push_back({{"node", head}, {"shape", {{"capsule",
      {{"offset", {.03, -.02, .08}}, {"tail", {-.04, .07, .12}}, {"radius", .023}}}}}});
  spring.at("colliderGroups").at(0).at("colliders").push_back(1);
  auto &joints = spring.at("springs").at(0).at("joints");
  auto &active = joints.at(0);
  active.erase("stiffness");
  active["hitRadius"] = .013;
  active["gravityPower"] = .31;
  const auto input = out / "spring-source.vrm";
  fixture.save(input);
  Document doc;
  ImportSettings settings;
  settings.paint_resolution = 64;
  doc.import_asset(input, settings);
  check(doc.wait_asset() && doc.frame().state->error.empty(), "Document imports the spring avatar");
  const auto before = doc.copy_scene().encode();
  const auto scene = doc.copy_scene();
  const auto identity = detail::source_rig_instance(scene, scene.active());
  check(bool(identity), "Resizing targets the original avatar instance");
  const auto instance = identity->source_instance;
  auto scaled_number = [](const J &actual, const J &original, double scale) {
    return std::abs(actual.get<double>() - original.get<double>() * scale) < 1e-7;
  };
  auto scaled_vector = [&](const J &actual, const J &original, double scale) {
    return actual.size() == 3 && original.size() == 3 &&
        scaled_number(actual.at(0), original.at(0), scale) &&
        scaled_number(actual.at(1), original.at(1), scale) &&
        scaled_number(actual.at(2), original.at(2), scale);
  };
  for (const float scale : {1.f, .625f, 1.75f}) {
    doc.edit_scene("Resize original avatar", [instance, scale](Scene &work, const std::function<bool()> &) {
      auto &placement = work.group(instance).transform;
      placement.scale = scale;
      placement.position = {.23f, -.19f, .11f};
      placement.orientation = {0, 0, .6f, .8f};
    });
    const auto path = out / (scale == 1 ? "reference" : scale < 1 ? "smaller" : "larger");
    doc.save_async(path.string() + ".dsculpt").get();
    check(doc.wait_asset() && doc.frame().state->error.empty(), "Avatar placement publishes before ordered Save");
    const auto resized = doc.copy_scene();
    const auto saved = resized.encode();
    check(Scene::load(path.string() + ".dsculpt").encode() == saved && saved != before,
          "Ordered Save retains the scaled native scene before export");
    if (scale == 1) {
      doc.export_asset(path.string() + ".vrm", AssetExportFormat::Avatar).get();
      check(doc.undo() && doc.copy_scene().encode() == before, "Rigidly placed reference restores exactly");
      continue;
    }
    const auto selected = resized.preview_surfaces();
    std::vector<uint64_t> ids;
    for (const auto &part : selected) ids.push_back(part.id);
    const auto portable_owner = detail::emission_export_subset(resized, ids).encode();
    for (const auto format : {AssetExportFormat::Avatar, AssetExportFormat::EditableAvatar256}) {
      const bool editable = format != AssetExportFormat::Avatar;
      const auto target = path.string() + (editable ? "-editable.vrm" : ".vrm");
      doc.export_asset(target, format).get();
      independent(resized, target, scale);
      const auto emitted = json(target);
      detail::validate_vrm1_metadata(emitted, {}, true);
      const auto &extensions = emitted.at("extensions");
      const auto &current = extensions.at("VRMC_springBone");
      const auto &seen_sphere = current.at("colliders").at(0).at("shape").at("sphere");
      const auto &seen_capsule = current.at("colliders").at(1).at("shape").at("capsule");
      const auto &source_sphere = colliders.at(0).at("shape").at("sphere");
      const auto &source_capsule = colliders.at(1).at("shape").at("capsule");
      check(scaled_vector(seen_sphere.at("offset"), source_sphere.at("offset"), scale) &&
                scaled_number(seen_sphere.at("radius"), source_sphere.at("radius"), scale) &&
                scaled_vector(seen_capsule.at("offset"), source_capsule.at("offset"), scale) &&
                scaled_vector(seen_capsule.at("tail"), source_capsule.at("tail"), scale) &&
                scaled_number(seen_capsule.at("radius"), source_capsule.at("radius"), scale),
            "Sphere and capsule lengths use the new model units");
      const auto &chain = current.at("springs").at(0);
      const auto &first = chain.at("joints").at(0);
      const auto &last = chain.at("joints").at(1);
      check(scaled_number(first.at("stiffness"), 1., scale) &&
                scaled_number(first.at("gravityPower"), active.at("gravityPower"), scale) &&
                scaled_number(first.at("hitRadius"), active.at("hitRadius"), scale) &&
                first.at("gravityDir") == active.at("gravityDir") &&
                last.at("dragForce") == joints.at(1).at("dragForce") && !last.contains("stiffness"),
            "Active spring forces and default stiffness scale while direction and drag retain their units");
      const auto &vrm = extensions.at("VRMC_vrm");
      const auto &look = vrm.at("lookAt");
      const auto &old_look = fixture.j.at("extensions").at("VRMC_vrm").at("lookAt");
      const auto new_head = vrm.at("humanoid").at("humanBones").at("head").at("node");
      check(scaled_vector(look.at("offsetFromHeadBone"), old_look.at("offsetFromHeadBone"), scale) &&
                look.at("rangeMapHorizontalInner") == old_look.at("rangeMapHorizontalInner") &&
                chain.at("center") == new_head && current.at("colliders").at(1).at("node") == new_head,
            "Look-at lengths, angular ranges and spring node identities survive conversion");
      if (editable) {
        const auto restored = extract_native_authoring(bytes(target));
        check(restored && restored->encode() == portable_owner,
              "Editable VRM restores the exact authored group and original physics");
      }
    }
    check(doc.copy_scene().encode() == saved && doc.undo() && doc.copy_scene().encode() == before,
          "Both exports leave the authored scene exact and Undo restores its placement");
  }
  auto unsupported = doc.copy_scene();
  unsupported.group(instance).affine_edit = std::make_shared<const NativeAffineEdit>(
      AffineTransform(std::array<double, 16>{1,0,0,0, 0,2,0,0, 0,0,1,0, 0,0,0,1}));
  const auto output = out / "larger.vrm";
  const auto previous = bytes(output);
  bool refused = false;
  try { export_vrm(unsupported.preview_surfaces(), output); }
  catch (const std::invalid_argument &error) {
    refused = std::string_view(error.what()).find("uniform positive scale") != std::string_view::npos;
  }
  check(refused && bytes(output) == previous, "Nonuniform placement preserves the previous portable file");
}

void physics_rest_export(const std::filesystem::path &out) {
  std::filesystem::create_directories(out);
  auto fixture = metadata_source();
  fixture.j.at("extensions").at("VRMC_vrm").at("lookAt").erase("offsetFromHeadBone");
  auto &spring = fixture.j.at("extensions").at("VRMC_springBone");
  auto &chain = spring.at("springs").at(0);
  auto &joints = chain.at("joints");
  const auto root = joints.at(0).at("node").get<uint32_t>();
  const auto terminal = joints.at(1).at("node").get<uint32_t>();
  const auto center = chain.at("center").get<uint32_t>();
  for (auto &skin : fixture.j.at("skins")) skin.at("joints").at(0) = terminal;
  const auto &nodes = fixture.j.at("nodes");
  const auto named = [](const J &table, std::string_view name) {
    const auto found = std::ranges::find_if(table, [name](const J &node) { return node.value("name", "") == name; });
    if (found == table.end()) throw std::runtime_error("Missing named physics fixture node");
    return size_t(found - table.begin());
  };
  const auto driven = named(nodes, "Actual rotation constraint");
  const auto new_parent = named(nodes, "Original unweighted hair joint 0");
  const J capsule = {{"offset", {.08, .02, .09}}, {"tail", {.08, .13, .09}}, {"radius", .023}};
  spring.at("colliders").push_back({{"node", new_parent}, {"shape", {{"capsule", capsule}}}});
  spring.at("colliderGroups").at(0).at("colliders").push_back(1);
  joints.at(0)["gravityPower"] = .65;
  joints.at(1)["gravityPower"] = .48;
  fixture.j["nodes"][driven]["extensions"]["VRMC_node_constraint"]["constraint"]["rotation"]["source"] = root;
  fixture.j["nodes"][root]["extras"] = {{"artist", "swing pivot"}};
  const auto input = out / "source.vrm";
  fixture.save(input);
  Document doc;
  ImportSettings settings;
  settings.paint_resolution = 64;
  doc.import_asset(input, settings);
  const auto ready = [&] { return doc.wait_asset() && doc.wait_mesh() && doc.frame().state->error.empty(); };
  check(ready(), "Document imports the weighted physics rest fixture");
  const auto baseline = doc.copy_scene();
  const auto receiver = std::ranges::find_if(baseline.objects(), [](const auto &part) {
    return part.appearance && part.deformation && part.deformation->skin;
  });
  if (receiver == baseline.objects().end()) throw std::runtime_error("Missing physics rest skin");
  const auto object = receiver->id;
  const auto instance = detail::vrm1_spring_edit_instance(baseline, *receiver);
  const auto slot = [&](size_t source) {
    const auto &ids = receiver->appearance->source_joint_nodes;
    const auto found = std::ranges::find(ids, source);
    if (found == ids.end()) throw std::runtime_error("Missing native rest joint slot");
    return uint32_t(found - ids.begin());
  };
  doc.select_object(object);
  check(ready() && instance, "The weighted physics source can be selected");
  const std::array<float, 3> offset{.025f, .061f, -.012f};
  doc.edit_scene("Add spring endpoint", [=](Scene &work, const auto &cancelled) {
    detail::replace_vrm_spring_structure(work, object, spring, {{terminal, offset}}, cancelled);
  });
  check(ready(), "Native worker attaches an endpoint to the weighted terminal joint");
  const auto before = doc.copy_scene();
  const auto original = detail::capture_source_rest_graph(before, object);
  const auto terminal_world = (before.world_matrix(object) *
      AffineTransform(receiver->deformation->skeleton->world().at(slot(terminal)))).point({});
  const std::array edits{
      RigRestJointEdit{.joint = slot(new_parent), .world_rotation_delta = Quat{.98f, 0, .2f, 0}.unit()},
      RigRestJointEdit{.joint = slot(root), .parent = int(slot(new_parent)),
          .world_rotation_delta = Quat{.96f, 0, 0, .28f}},
      RigRestJointEdit{.joint = slot(terminal), .world_position =
          Vec3{float(terminal_world[0] + .013), float(terminal_world[1] + .057), float(terminal_world[2] - .02)}}};
  doc.edit_scene("Fit spring rest", [=](Scene &work, const auto &cancelled) {
    if (!author_rig_rest(work, object, edits, {}, cancelled)) throw std::runtime_error("Missing rest edit");
  });
  const auto native_path = out / "fitted.dsculpt";
  doc.save_async(native_path).get();
  check(ready(), "Native rest edit, reparent and ordered Save finish");
  const auto fitted = doc.copy_scene();
  const auto rest = detail::capture_source_rest_graph(fitted, object);
  check(rest.parents.at(root) == int(new_parent) && rest.rest_world.at(root) != original.rest_world.at(root) &&
        rest.rest_world.at(terminal) != original.rest_world.at(terminal) &&
        fitted.group(instance).vrm_springs->endpoints.at(terminal) == offset &&
        Scene::load(native_path).encode() == fitted.encode(), "Reopening preserves the edited joint, parent and endpoint");
  const auto close = [](const auto &a, const auto &b) {
    return std::ranges::equal(a, b, [](double x, double y) { return std::abs(x - y) < 2e-6; });
  };
  const auto near_distance = [](const AffineVector &a, const AffineVector &b) {
    return std::hypot(a[0] - b[0], a[1] - b[1], a[2] - b[2]);
  };
  const auto spring_head = AffineTransform(rest.rest_world.at(root));
  const auto spring_tail = AffineTransform(rest.rest_world.at(terminal));
  const auto capsule_frame = AffineTransform(rest.rest_world.at(new_parent));
  const auto length = near_distance(spring_head.point({}), spring_tail.point({}));
  check(length > .09, "The fitted first segment takes its length from the new rest graph");
  std::vector<uint64_t> surfaces;
  for (const auto &part : fitted.preview_surfaces()) surfaces.push_back(part.id);
  const auto subset = detail::emission_export_subset(fitted, surfaces).encode();
  for (const auto format : {AssetExportFormat::Avatar, AssetExportFormat::EditableAvatar256}) {
    const bool editable = format != AssetExportFormat::Avatar;
    const auto output = out / (editable ? "fitted-editable.vrm" : "fitted.vrm");
    doc.export_asset(output, format).get();
    independent(fitted, output);
    const auto exported = json(output);
    const auto &table = exported.at("nodes");
    const auto &look = exported.at("extensions").at("VRMC_vrm").at("lookAt");
    check(close(look.at("offsetFromHeadBone").get<AffineVector>(), detail::vrm1_default_head_offset),
          "A fitted avatar retains the native gaze origin when the source omits an explicit offset");
    const auto &settings = exported.at("extensions").at("VRMC_springBone");
    const auto &link = settings.at("springs").at(0);
    const auto &emitted = link.at("joints");
    const auto head_id = emitted.at(0).at("node").get<size_t>();
    const auto tail_id = emitted.at(1).at("node").get<size_t>();
    const auto endpoint_id = emitted.at(2).at("node").get<size_t>();
    const auto parent_id = named(table, "Original unweighted hair joint 0");
    const auto &collider = settings.at("colliders").at(1);
    const auto &attachment = table.at(head_id);
    const auto &constraint = table.at(named(table, "Actual rotation constraint")).at("extensions")
        .at("VRMC_node_constraint").at("constraint").at("rotation");
    const auto &expected_constraint = nodes.at(driven).at("extensions").at("VRMC_node_constraint")
        .at("constraint").at("rotation");
    check(attachment.contains("rotation") && !attachment.contains("matrix") &&
          attachment.at("extras") == nodes.at(root).at("extras") && constraint.at("source") == head_id &&
          constraint.at("weight") == expected_constraint.at("weight") && link.at("center") == named(table, nodes.at(center).at("name").get<std::string>()) &&
          collider.at("node") == parent_id && collider.at("shape").at("capsule") == capsule &&
          emitted.at(1).at("gravityPower") == joints.at(1).at("gravityPower") && table.at(endpoint_id).at("translation") == offset,
          "Portable TRS preserves extension sources, local collider geometry and endpoint settings");
    cgltf_options parse{};
    cgltf_data *raw = nullptr;
    check(cgltf_parse_file(&parse, output.c_str(), &raw) == cgltf_result_success, "Read portable physics transforms");
    std::unique_ptr<cgltf_data, decltype(&cgltf_free)> portable(raw, cgltf_free);
    const auto world = [&](size_t id) {
      RigMatrix matrix;
      cgltf_node_transform_world(&raw->nodes[id], matrix.data());
      return AffineTransform(matrix);
    };
    const auto point = capsule.at("tail").get<AffineVector>();
    check(raw->nodes[head_id].parent == &raw->nodes[parent_id] &&
          raw->nodes[endpoint_id].parent == &raw->nodes[tail_id] &&
          close(world(head_id).matrix(), spring_head.matrix()) && close(world(tail_id).matrix(), spring_tail.matrix()) &&
          close(world(endpoint_id).point({}), spring_tail.point({offset[0], offset[1], offset[2]})) &&
          close(world(parent_id).point(point), capsule_frame.point(point)), "Independent glTF traversal matches the fitted native physics frames");
    if (editable) {
      const auto restored = extract_native_authoring(bytes(output));
      check(restored && restored->encode() == subset, "Editable VRM restores the exact accepted project subset");
    }
  }
  const auto output = out / "fitted.vrm";
  const auto previous = bytes(output);
  const auto refuse = [&](const Scene &scene, std::string_view message) {
    try { export_vrm(scene.export_surfaces(), output); }
    catch (const std::invalid_argument &error) {
      check(std::string_view(error.what()).find(message) != std::string_view::npos && bytes(output) == previous,
            "Unsupported fitted physics leaves the existing file intact");
      return;
    }
    throw std::runtime_error("Unsupported fitted physics exported unexpectedly");
  };
  auto posed = fitted.snapshot();
  RigEdit pose;
  pose.joint = JointAdjustment{slot(root), {0, 0, 15}, {}};
  edit_rig(posed, object, pose);
  refuse(posed, "Reset Pose");
  auto invalid = fitted.snapshot();
  const RigRestJointEdit outside{.joint = slot(terminal), .parent = int(slot(center))};
  check(author_rig_rest(invalid, object, {&outside, 1}), "Native rig authoring can remove an authored joint from its spring branch");
  refuse(invalid, "spring order must follow genuine source ancestry");
  check(doc.copy_scene().encode() == fitted.encode() && doc.undo() && ready() && doc.copy_scene().encode() == before.encode(),
        "Both exports preserve accepted document state and one Undo restores the previous graph");
}

void constraint_preview(const std::filesystem::path &out) {
  std::filesystem::create_directories(out);
  auto fixture = metadata_source();
  auto &raw = fixture.j.at("nodes");
  const auto find_node = [&](const char *name) {
    auto found = std::ranges::find_if(raw, [name](const J &node) { return node.value("name", "") == name; });
    if (found == raw.end()) throw std::runtime_error("Missing constraint fixture node");
    return uint32_t(found - raw.begin());
  };
  const auto roll = find_node("Actual roll constraint");
  const auto aim = find_node("Actual aim constraint");
  const auto rotation = find_node("Actual rotation constraint");
  const auto accessory = find_node("Genuine rigid head accessory");
  auto &root = fixture.j.at("extensions");
  const auto &human = root.at("VRMC_vrm").at("humanoid").at("humanBones");
  const auto head = human.at("head").at("node").get<uint32_t>();
  root.erase("VRMC_springBone");
  std::erase(fixture.j.at("extensionsUsed").get_ref<J::array_t &>(), J("VRMC_springBone"));
  const auto target = raw.size();
  raw.push_back({{"name", "Actual constraint aim target"}, {"translation", {.24, .18, .35}}});
  raw[roll]["children"] = {accessory, target};
  std::erase(raw[head].at("children").get_ref<J::array_t &>(), J(accessory));
  const auto set_constraint = [&](size_t node, const char *kind, J record) {
    raw[node]["extensions"]["VRMC_node_constraint"]["constraint"] = {{kind, std::move(record)}};
  };
  set_constraint(rotation, "rotation", {{"source", head}, {"weight", .7}});
  set_constraint(roll, "roll", {{"source", rotation}, {"rollAxis", "Y"}, {"weight", .7}});
  set_constraint(aim, "aim", {{"source", target}, {"aimAxis", "NegativeZ"}});
  const auto bind = fixture.values({1,0,0,0, 0,1,0,0, 0,0,1,0, 0,0,0,1,
                                    1,0,0,0, 0,1,0,0, 0,0,1,0, 0,0,0,1,
                                    1,0,0,0, 0,1,0,0, 0,0,1,0, 0,0,0,1,
                                    1,0,0,0, 0,1,0,0, 0,0,1,0, 0,0,0,1}, 16, "MAT4");
  for (auto &skin : fixture.j.at("skins")) {
    skin["joints"] = {head, roll, aim, rotation};
    skin["inverseBindMatrices"] = bind;
  }
  const auto joints = fixture.j.at("meshes").at(0).at("primitives").at(0).at("attributes").at("JOINTS_0").get<size_t>();
  const auto view = fixture.j.at("accessors").at(joints).at("bufferView").get<size_t>();
  const auto offset = fixture.j.at("bufferViews").at(view).at("byteOffset").get<size_t>();
  for (size_t vertex = 0; vertex < 4; ++vertex) fixture.bin.at(offset + vertex * 8) = uint8_t(vertex);
  const auto input = out / "constraints.vrm";
  fixture.save(input);

  Document document;
  ImportSettings settings;
  settings.paint_resolution = 64;
  settings.prepare_texture_atlas = true;
  document.import_asset(input, settings);
  const auto ready = [&] { return document.wait_asset() && document.wait_mesh() && document.frame().state->error.empty(); };
  check(ready(), "Document draws the imported constraint graph");
  const auto initial = document.copy_scene();
  auto rig = std::ranges::find_if(initial.objects(), [](const SculptObject &o) {
    return o.appearance && o.deformation && o.deformation->skin;
  });
  check(rig != initial.objects().end() && rig->appearance->asset->vrm_constraints.size() == 3,
        "Immutable import authenticates three typed original-node constraints");
  const auto selected = rig->id;
  const auto mesh_before = document.frame().surface;
  document.select_object(selected);
  check(ready(), "Selecting the original rig keeps its constrained preview");
  const auto before = document.copy_scene().encode();
  document.copy_scene().save(out / "rest.dsculpt");
  document.edit_scene("Rotate constraint driver", [selected](Scene &scene, const std::function<bool()> &cancelled) {
    RigEdit edit;
    const auto joint = scene.object(selected).deformation->humanoid->joints.at("head");
    edit.joint = JointAdjustment{joint, {0, 60, 0}, {}};
    edit_rig(scene, selected, edit, cancelled);
  });
  const auto native = out / "posed.dsculpt";
  document.save_async(native).get();
  check(ready(), "Linked authored rotation reaches a fresh constrained mesh and ordered Save");
  const auto authored = document.copy_scene();
  const auto graph = detail::capture_source_rest_graph(authored, selected);
  const auto authored_pose = detail::source_rest_pose(graph);
  const auto evaluated = detail::evaluate_vrm1_constraint_pose(graph, authored_pose, {});
  const auto direction = [&](size_t node, Vec3 axis) {
    const auto point = AffineTransform(evaluated.local.at(node)).direction({axis.x,axis.y,axis.z});
    return normalized(Vec3{float(point[0]),float(point[1]),float(point[2])});
  };
  const auto y_rotated_x = [](float angle) { return Vec3{std::cos(angle), 0, -std::sin(angle)}; };
  check(length(direction(rotation,{1,0,0}) - y_rotated_x(.7f*60*std::numbers::pi_v<float>/180)) < 2e-6f &&
        length(direction(roll,{1,0,0}) - y_rotated_x(.49f*60*std::numbers::pi_v<float>/180)) < 2e-6f &&
        length(direction(roll,{0,1,0}) - Vec3{0,1,0}) < 2e-6f,
        "A forward-referenced roll consumes weighted rotation and transfers only its authored axis");
  const auto &aim_world = evaluated.world.at(aim);
  const auto &goal_world = evaluated.world.at(target);
  const Vec3 toward{goal_world[12]-aim_world[12],goal_world[13]-aim_world[13],goal_world[14]-aim_world[14]};
  const auto aim_direction = normalized(Vec3{-aim_world[8],-aim_world[9],-aim_world[10]});
  check(length(aim_direction - normalized(toward)) < 2e-6f,
        "Negative Z aims toward the real target through its evaluated parent");
  check(authored_pose.local[aim] == graph.rest_local[aim] && authored_pose.local[roll] == graph.rest_local[roll] &&
        authored_pose.local[rotation] == graph.rest_local[rotation] && Scene::load(native).encode() == authored.encode(),
        "The evaluated rotations stay out of the authored pose and native file");
  const auto mesh = document.frame().surface;
  const auto same_positions = [](const Mesh &a, const Mesh &b) {
    return std::ranges::equal(a.positions, b.positions, [](Vec3 x, Vec3 y) {
      return x.x == y.x && x.y == y.y && x.z == y.z;
    });
  };
  check(!same_positions(mesh->mesh, mesh_before->mesh) && mesh->picking && mesh->ranges.size() == 3,
        "GPU-skinned and rigid constraint geometry reaches the shared viewport and picking snapshot");
  const auto preview = detail::vrm1_constraint_preview(authored, {});
  check(bool(preview), "The detached preview carries original skin and rigid placement overrides");
  const auto surfaces = preview->preview_surfaces();
  for (const auto &surface : surfaces) {
    const auto range = std::ranges::find(mesh->ranges, surface.id, &SurfaceRange::object);
    check(range != mesh->ranges.end(), "Each original surface has its published range");
    const auto expected = surface.preview_mesh();
    const auto world = surface.world_matrix();
    const auto position = expected.positions.at(expected.indices.front());
    const auto normal = expected.normals.at(expected.indices.front());
    const auto wanted = world.point({position.x,position.y,position.z});
    const auto n = world.normal({normal.x,normal.y,normal.z});
    const auto actual = mesh->mesh.indices.at(range->first);
    check(length(mesh->mesh.positions.at(actual) - Vec3{float(wanted[0]),float(wanted[1]),float(wanted[2])}) < 2e-6f &&
          length(mesh->mesh.normals.at(actual) - normalized(Vec3{float(n[0]),float(n[1]),float(n[2])})) < 2e-6f,
          "Published positions and normals use the same constrained pose");
  }
  const auto driver = authored.object(selected).deformation->humanoid->joints.at("head");
  const auto skin = detail::source_skin_world_positions(authored, authored.object(selected), AffineTransform{});
  const auto driven = detail::source_skin_world_positions(*preview, preview->object(selected), AffineTransform{});
  check(skin && driven && skin->size() == driven->size(), "Both poses retain the same skin vertices");
  std::optional<size_t> stroke_vertex;
  for (size_t i = 0; i < skin->size() && !stroke_vertex; ++i)
    if (std::ranges::all_of(*skin, [&](Vec3 p) { return length(p - driven->at(i)) > .015f; }))
      stroke_vertex = i;
  check(stroke_vertex.has_value(), "The posed brush witness lies outside the authored skin contact radius");
  auto weighted_scene = authored.snapshot();
  WeightToolSettings weight;
  weight.linked = false;
  weight.mode = WeightBrushMode::Replace;
  weight.value = 1;
  weight.strength = 1;
  const auto sample = driven->at(*stroke_vertex);
  WeightBrush brush{sample, sample, .009f, 1, 1, 1, driver, weight.mode};
  const auto result = paint_scene_weights(weighted_scene, selected, std::span(&brush, 1), weight);
  const auto &new_skin = weighted_scene.object(selected).deformation->skin->vertices.at(*stroke_vertex);
  check(result.changed == 1 && new_skin.size() == 1 && new_skin[0].joint == driver &&
        weighted_scene.object(selected).deformation->skeleton->local_matrices(weighted_scene.object(selected).deformation->pose) ==
            authored.object(selected).deformation->skeleton->local_matrices(authored.object(selected).deformation->pose),
        "GPU brush contact uses constraint-driven vertices and saves only the weights");
  std::ofstream(out / "pose-world.json") << J{{"head", authored_pose.local.at(head)},
      {"roll",evaluated.world.at(roll)}, {"aim",evaluated.world.at(aim)},
      {"rotation",evaluated.world.at(rotation)}, {"target",evaluated.world.at(target)},
      {"accessory",evaluated.world.at(accessory)}};
  check(document.undo() && ready() && document.copy_scene().encode() == before &&
        same_positions(document.frame().surface->mesh, mesh_before->mesh),
        "One Undo restores the authored rig and its previous evaluated geometry exactly");
  document.replace(Scene::load(native));
  check(ready() && document.copy_scene().encode() == authored.encode() &&
        same_positions(document.frame().surface->mesh, mesh->mesh),
        "Cold Open reauthenticates and evaluates the original constraints exactly");

  const auto rigid = std::ranges::find_if(authored.objects(), [accessory](const SculptObject &o) {
    return o.appearance && o.appearance->source_node == int(accessory);
  });
  check(rigid != authored.objects().end(), "Rigid painting uses the constrained attachment");
  document.select_object(rigid->id);
  check(ready(), "The evaluated rigid attachment is ready for painting");
  const auto paint_before = document.copy_scene().encode();
  const auto range = std::ranges::find(mesh->ranges, rigid->id, &SurfaceRange::object);
  const auto &positions = mesh->mesh.positions;
  const auto a = positions.at(mesh->mesh.indices.at(range->first));
  const auto b = positions.at(mesh->mesh.indices.at(range->first + 1));
  const auto c = positions.at(mesh->mesh.indices.at(range->first + 2));
  const auto centre = (a + b + c) / 3;
  const auto normal = normalized(cross(b-a,c-a));
  PaintSettings paint;
  paint.color = {1,0,.8f,1};
  paint.front_only = false;
  document.paint_settings(paint);
  NativeStrokeSample ray;
  ray.origin = centre + normal * .15f;
  ray.direction = normal * -1;
  ray.brush.radius = .025f;
  ray.brush.strength = 1;
  if (!document.begin_native_stroke()) throw std::runtime_error(document.frame().state->message);
  check(document.sample_native_stroke(ray),
        "The native brush admits the displayed attachment ray");
  document.end_native_stroke();
  check(document.wait_native_stroke() && ready() && document.copy_scene().encode() != paint_before &&
        document.undo() && ready() && document.copy_scene().encode() == paint_before,
        "Painting the evaluated attachment updates its source UV field with exact Undo");

  auto local = Scene::decode(before);
  RigEdit local_edit;
  local_edit.linked_pose = false;
  local_edit.joint = JointAdjustment{rig->deformation->humanoid->joints.at("head"), {0, 60, 0}, {}};
  edit_rig(local, selected, local_edit);
  const auto locally_authored = local.encode();
  const auto local_view = detail::vrm1_constraint_preview(local, {});
  check(local_view && local.encode() == locally_authored &&
        std::ranges::count_if(local.objects(), [](const SculptObject &o) {
          return o.deformation && o.deformation->skin && !o.deformation->pose.empty();
        }) == 1,
        "A single edited source view can drive shared preview without rewriting another skin's authored pose");
  document.replace(std::move(local));
  check(ready() && document.copy_scene().encode() == locally_authored,
        "An existing locally posed project retains a live constraint viewport");
}

void constraint_edit(const std::filesystem::path &input, const std::filesystem::path &out) {
  std::filesystem::create_directories(out);
  using Kind = ImportedVrmConstraint::Kind;
  Document doc;
  doc.replace(Scene::load(input));
  const auto ready = [&] { return doc.wait_asset() && doc.wait_mesh() && doc.frame().state->error.empty(); };
  check(ready(), "Open the original VRM 1.0 constraint project");
  const auto initial = doc.draft_scene();
  const auto object = initial.source.object;
  const auto instance = detail::vrm1_spring_edit_instance(initial.scene, initial.scene.active());
  const auto model = detail::vrm_source_instance_model(initial.scene, instance);
  check(model && model->asset->vrm_constraints.size() == 3, "The selected avatar has three original constraints");
  const auto base = initial.scene.encode();
  const auto before_mesh = doc.frame().surface;
  const auto &original = model->asset->vrm_constraints;
  const auto accessory = std::ranges::find(model->asset->nodes, "Genuine rigid head accessory", &ImportedNode::name);
  check(accessory != model->asset->nodes.end(), "A rigid source destination is available for a new constraint");
  auto requested = original;
  auto &aim = *std::ranges::find(requested, Kind::Aim, &ImportedVrmConstraint::kind);
  aim.axis = -aim.axis;
  aim.weight = .25f;
  const auto &rotation = *std::ranges::find(requested, Kind::Rotation, &ImportedVrmConstraint::kind);
  requested.push_back({uint32_t(accessory - model->asset->nodes.begin()), rotation.source, Kind::Rotation, 0, .5f});
  std::ranges::sort(requested, {}, &ImportedVrmConstraint::destination);
  const auto apply = [&](std::vector<ImportedVrmConstraint> entries, AssetSource source = {}) {
    doc.edit_scene("Edit VRM node constraints", [object, entries = std::move(entries)](Scene &scene, const auto &stop) {
      detail::replace_vrm1_constraints(scene, object, entries, stop);
    }, source);
  };
  apply(requested, initial.source);
  const auto path = out / "authored.dsculpt";
  doc.save_async(path).get();
  check(ready(), "The constraint worker publishes before ordered Save");
  const auto authored = doc.copy_scene();
  const auto saved = authored.encode();
  const auto &owner = authored.group(instance).vrm1_constraints;
  check(owner && owner->model == model && owner->changes.size() == 2 &&
        std::ranges::equal(owner->constraints, requested, detail::same_vrm1_constraint) &&
        saved.at("payload") == base && Scene::load(path).encode() == saved,
        "Only the effective constraints change and the native project reopens exactly");
  check(!std::ranges::equal(before_mesh->mesh.positions, doc.frame().surface->mesh.positions,
            [](Vec3 a, Vec3 b) { return length(a - b) < 1e-6f; }),
        "Edited aim and rigid attachment reach the published preview");
  check(doc.undo() && ready() && doc.copy_scene().encode() == base &&
        doc.redo() && ready() && doc.copy_scene().encode() == saved,
        "One Undo and Redo move between exact accepted constraints");
  bool stale = false;
  try { apply({}, initial.source); }
  catch (const std::logic_error &) { stale = true; }
  auto cycle = requested;
  cycle.front().source = cycle.back().destination;
  cycle.back().source = cycle.front().destination;
  apply(std::move(cycle));
  check(stale && doc.wait_asset() && !doc.frame().state->error.empty() && doc.copy_scene().encode() == saved,
        "Stale and cyclic changes are refused without losing the accepted project");

  auto combined = authored.snapshot();
  const auto collider_node = requested.back().source;
  detail::replace_vrm_springs(combined, object, {{"specVersion", "1.0"},
      {"colliders", {detail::vrm_spring_new_collider(collider_node)}}});
  const auto combined_state = combined.encode();
  check(combined_state.at("payload").at("spring_edits").size() == 1 &&
        Scene::decode(combined_state).encode() == combined_state,
        "Constraint and spring edits coexist in exact nested native archives");
  auto duplicate = combined_state;
  duplicate.at("constraint_edits").push_back(duplicate.at("constraint_edits").front());
  bool rejected = false;
  try { Scene::decode(duplicate); }
  catch (const std::invalid_argument &) { rejected = true; }
  check(rejected, "A native archive cannot assign multiple edits to the same instance");
  const auto appended = append_native_scene(initial.scene, combined);
  const auto appended_instance = detail::vrm1_spring_edit_instance(appended.scene, appended.scene.active());
  check(appended_instance && appended_instance != instance && !appended.scene.group(instance).vrm1_constraints &&
        appended.scene.group(appended_instance).vrm1_constraints &&
        Scene::decode(appended.scene.encode()).encode() == appended.scene.encode(),
        "Native append keeps constraints confined to the remapped avatar instance");

  doc.replace(std::move(combined));
  check(ready(), "Reopen the combined spring and constraint project");
  std::vector<uint64_t> exported_ids;
  for (const auto &part : doc.copy_scene().preview_surfaces()) exported_ids.push_back(part.id);
  const auto exported = detail::emission_export_subset(doc.copy_scene(), exported_ids).encode();
  for (const auto format : {AssetExportFormat::Avatar, AssetExportFormat::EditableAvatar256}) {
    const bool editable = format != AssetExportFormat::Avatar;
    const auto target = out / (editable ? "authored-editable.vrm" : "authored.vrm");
    doc.export_asset(target, format).get();
    const auto emitted = json(target);
    std::vector<ImportedVrmConstraint> compiled;
    detail::validate_vrm1_metadata(emitted, {}, true, &compiled);
    const auto &nodes = emitted.at("nodes");
    check(compiled.size() == requested.size() && emitted.at("extensions").contains("VRMC_springBone") &&
        std::ranges::all_of(requested, [&](const auto &request) {
          return std::ranges::any_of(compiled, [&](const auto &entry) {
            return nodes.at(entry.destination).at("name") == model->asset->nodes.at(request.destination).name &&
                nodes.at(entry.source).at("name") == model->asset->nodes.at(request.source).name &&
                request.kind == entry.kind && request.axis == entry.axis && request.weight == entry.weight;
          });
        }), "VRM export remaps authored constraints onto original destination and source nodes");
    if (editable) {
      const auto native = extract_native_authoring(bytes(target));
      check(native && native->encode() == exported, "Editable VRM reopens the exact spring and constraint subset");
    }
  }
  apply({});
  check(ready() && !detail::vrm1_constraint_preview(doc.copy_scene(), {}),
        "Removing all constraints disables their viewport effects");
  const auto deleted_path = out / "removed.vrm";
  doc.export_asset(deleted_path, AssetExportFormat::Avatar).get();
  const auto deleted = json(deleted_path);
  const auto &used = deleted.at("extensionsUsed");
  check(std::ranges::find(used, "VRMC_node_constraint") == used.end() &&
        deleted.at("extensions").contains("VRMC_springBone"),
        "Removing all constraints clears the portable declaration and keeps authored springs");
  apply(original);
  check(ready() && doc.copy_scene().encode() == combined_state.at("payload"),
        "Restore original removes only the constraint edit envelope");
}

void constraint_xr_edit(const std::filesystem::path &input, const std::filesystem::path &out) {
  std::filesystem::create_directories(out);
  using Kind = ImportedVrmConstraint::Kind;
  Document doc;
  doc.open(input);
  const auto ready = [&] { return doc.wait_asset() && doc.wait_mesh() && doc.frame().state->error.empty(); };
  check(ready(), "Open the original avatar for spatial constraint authoring");
  const auto original = doc.copy_scene();
  const auto state = original.encode();
  const auto instance = detail::vrm1_spring_edit_instance(original, original.active());
  VrmXrInput xr(doc);
  const auto press = [&](int sector, bool undo = false) { xr.sector(sector, undo); };
  const auto view = [&] { return doc.frame().state->vrm_constraints; };
  const auto open = [&] {
    xr.open_view();
    check(doc.frame().state->menu_page == 26 && doc.frame().state->menu_enabled[9],
          "Material View exposes VRM node constraints");
    press(9);
    check(view() && view()->page == vrm_constraint_page && doc.frame().state->menu_index == 8 &&
          !doc.frame().state->menu_enabled[11], "The constraint draft opens with Cancel highlighted and Apply disabled");
  };
  const auto node = [&](const char *name) {
    const auto &nodes = view()->asset->nodes;
    const auto entry = std::ranges::find(nodes, name, &ImportedNode::name);
    if (entry == nodes.end()) throw std::logic_error(std::string("Missing fixture node ") + name);
    return uint32_t(entry - nodes.begin());
  };
  const auto pick = [&](uint32_t id) {
    const auto before = view();
    const auto found = std::ranges::find(*before->candidates, id);
    if (found == before->candidates->end()) throw std::logic_error("Fixture node unavailable in picker");
    const auto index = size_t(found - before->candidates->begin());
    while (view()->option + 10 <= index) press(3);
    while (view()->option >= index + 10) press(2);
    while (view()->option < index) press(1);
    while (view()->option > index) press(0);
    press(11);
  };
  const auto add = [&] {
    const auto destination = node("Genuine rigid head accessory");
    press(2);
    const auto catalog = view();
    pick(destination);
    check(catalog->picker == detail::ConstraintPicker::Destination &&
          view()->picker == detail::ConstraintPicker::NewSource &&
          std::ranges::find(*view()->candidates, destination) == view()->candidates->end(),
          "A stable original destination leads to a source picker that excludes itself");
    press(8);
    check(view()->picker == detail::ConstraintPicker::Destination && (*view()->candidates)[view()->option] == destination,
          "Back from the source picker retains the destination choice without inserting a record");
    press(11);
    pick(node("head"));
    check(view()->current()->destination == destination && view()->current()->kind == Kind::Rotation &&
          catalog->draft->size() == 3 && view()->draft->size() == 4,
          "Adding the pair stages one typed record and leaves published drafts immutable");
  };
  open();
  add();
  const auto staged = view();
  doc.save_async(out / "during-draft.dsculpt").get();
  check(bytes(input) == bytes(out / "during-draft.dsculpt") && view() == staged,
        "Save writes the exact accepted project and leaves the constraint draft open");
  press(8, true);
  check(!view() && doc.copy_scene().encode() == state, "Cancel consumes the simultaneous physical Undo");
  open();
  add();
  xr.frame.focused = false;
  xr.send();
  xr.frame.focused = true;
  xr.send();
  check(!view() && doc.copy_scene().encode() == state, "Headset focus loss discards the detached draft");
  open();
  xr.hand().tracked.valid = false;
  xr.send();
  xr.hand().tracked.valid = true;
  xr.send();
  check(!view(), "Loss of the owning controller closes the editor");
  open();
  add();
  const auto head = node("head");
  press(3);
  pick(node("Actual constraint aim target"));
  check(view()->current()->source != head, "An existing constraint can rebind its original source");
  press(5); press(7); press(1); press(4); press(6); press(4);
  const auto entry = *view()->current();
  check(entry.kind == Kind::Aim && entry.axis == -1 && std::abs(entry.weight - .945f) < 1e-6f &&
        view()->fine, "Axis and coarse/fine weight steps update the chosen typed constraint");
  press(8); press(11, true);
  const auto path = out / "xr-constraints.dsculpt";
  doc.save_async(path).get();
  const auto accepted = doc.copy_scene();
  const auto encoded = accepted.encode();
  check(ready() && !view() && encoded.at("payload") == state && Scene::load(path).encode() == encoded &&
        accepted.group(instance).vrm1_constraints->constraints.size() == 4,
        "Apply commits before ordered Save with the original project and original graph intact");
  check(doc.undo() && ready() && doc.copy_scene().encode() == state &&
        doc.redo() && ready() && doc.copy_scene().encode() == encoded, "The XR edit is one exact Undo and Redo step");
  std::vector<uint64_t> ids;
  for (const auto &part : accepted.preview_surfaces()) ids.push_back(part.id);
  const auto subset = detail::emission_export_subset(accepted, ids).encode();
  for (const auto format : {AssetExportFormat::Avatar, AssetExportFormat::EditableAvatar256}) {
    const bool editable = format != AssetExportFormat::Avatar;
    const auto target = out / (editable ? "xr-constraints-editable.vrm" : "xr-constraints.vrm");
    doc.export_asset(target, format).get();
    const auto portable = json(target);
    std::vector<ImportedVrmConstraint> entries;
    detail::validate_vrm1_metadata(portable, {}, true, &entries);
    const auto &nodes = portable.at("nodes");
    check(entries.size() == 4 && std::ranges::any_of(entries, [&](const auto &item) {
      return nodes.at(item.destination).at("name") == "Genuine rigid head accessory" &&
          nodes.at(item.source).at("name") == "Actual constraint aim target" &&
          item.kind == entry.kind && item.axis == entry.axis && item.weight == entry.weight;
    }), "Both VRM exporters carry the XR-authored constraint and node identities");
    if (editable) {
      const auto native = extract_native_authoring(bytes(target));
      check(native && native->encode() == subset, "Editable VRM reopens the exact XR-authored subset");
    }
  }
  open();
  press(0); press(9);
  check(view()->draft->size() == 3 && view()->changed(), "Remove stages the selected accepted constraint");
  press(8);
  open();
  press(10); press(11);
  check(ready() && doc.copy_scene().encode() == state, "Restore original commits the exact imported graph");
  open();
  press(0);
  check(view()->current()->kind == Kind::Rotation, "The existing rotation record can be selected");
  press(3);
  pick(node("Actual roll constraint"));
  press(11);
  check(doc.wait_asset() && !doc.frame().state->error.empty() && doc.copy_scene().encode() == state,
        "The XR worker rejects a cyclic graph without changing the native project");
}

void verify_spatial_constraint(const std::filesystem::path &input, const std::filesystem::path &output) {
  const auto base = Scene::load(input).encode();
  const auto actual = Scene::load(output);
  const auto id = detail::vrm1_spring_edit_instance(actual, actual.active());
  const auto &owner = actual.group(id).vrm1_constraints;
  check(actual.encode().at("payload") == base && owner && owner->changes.size() == 1,
        "The OpenXR loader saves one authored constraint over the exact original");
  const auto &entry = owner->constraints.back();
  check(owner->constraints.size() == 4 && owner->model->asset->nodes.at(entry.destination).name ==
        "Genuine rigid head accessory" && entry.source == 0 &&
        entry.kind == ImportedVrmConstraint::Kind::Rotation && entry.axis == 0 &&
        std::abs(entry.weight - .945f) < 1e-6f, "The saved constraint matches both controller weight steps and source nodes");
}

void metadata_edit(const std::filesystem::path &out) {
  std::filesystem::create_directories(out);
  auto fixture = metadata_source();
  auto &original_meta = fixture.j.at("extensions").at("VRMC_vrm").at("meta");
  original_meta["extras"] = {{"owner", "Original 日本語"}, {"opaque", {1, 2, 3}}};
  const auto add_image = [&](uint32_t width, uint32_t height, const char *name) {
    const auto png = Image{width, height, std::vector<uint8_t>(size_t(width) * height * 4, 192)}.png();
    while (fixture.bin.size() % 4) fixture.bin.push_back(0);
    const auto view = fixture.j.at("bufferViews").size();
    fixture.j.at("bufferViews").push_back({{"buffer", 0}, {"byteOffset", fixture.bin.size()}, {"byteLength", png.size()}});
    fixture.bin.insert(fixture.bin.end(), png.begin(), png.end());
    const auto id = fixture.j.at("images").size();
    fixture.j.at("images").push_back({{"name", name}, {"mimeType", "image/png"}, {"bufferView", view}});
    return id;
  };
  const auto square = add_image(8, 8, "Publication thumbnail");
  const auto rectangle = add_image(8, 4, "Rectangular reference");
  const auto input = out / "source.vrm";
  fixture.save(input);
  Document doc;
  ImportSettings settings;
  settings.paint_resolution = 64;
  doc.import_asset(input, settings);
  const auto ready = [&] { return doc.wait_asset() && doc.wait_mesh() && doc.frame().state->error.empty(); };
  check(ready(), "Import the original editable VRM 1.0 instance");
  const auto imported = doc.copy_scene();
  const auto object = imported.active().id;
  const auto instance = detail::vrm1_spring_edit_instance(imported, imported.active());
  const auto model = detail::vrm_source_instance_model(imported, instance);
  check(model && model->asset->vrm_meta && *model->asset->vrm_meta == original_meta,
        "Capture the exact original meta with its source model");
  auto view = *model->asset->vrm_view;
  view["lookAt"]["offsetFromHeadBone"] = {.02, .07, .01};
  doc.edit_scene("View settings", [=](Scene &work, const auto &stop) { detail::replace_vrm_view(work, object, view, stop); });
  doc.save_async(out / "original.dsculpt").get();
  check(ready(), "Prepare an existing view edit independently of the metadata editor");
  const auto before = doc.copy_scene();
  const auto baseline = before.encode();
  auto amended = original_meta;
  amended.update(J{{"name", "Měsíční ateliér 月"}, {"version", "2.1"},
      {"authors", {"Eva Nováková", "アバター制作"}}, {"copyrightInformation", "Copyright 2026 Atelier"},
      {"contactInformation", "https://example.org/studio"}, {"references", {"https://example.org/base", "Reference 日本語"}},
      {"thirdPartyLicenses", "First notice\nSecond notice"}, {"licenseUrl", detail::vrm1_public_license_url},
      {"otherLicenseUrl", "https://example.org/terms"}, {"thumbnailImage", square},
      {"avatarPermission", "onlySeparatelyLicensedPerson"}, {"commercialUsage", "personalProfit"},
      {"creditNotation", "required"}, {"modification", "allowModification"}, {"allowRedistribution", true},
      {"allowExcessivelyViolentUsage", false}, {"allowExcessivelySexualUsage", false},
      {"allowPoliticalOrReligiousUsage", true}, {"allowAntisocialOrHateUsage", false}});
  const auto apply = [&](J value, std::filesystem::path thumbnail_file = {}) {
    doc.edit_scene("Edit VRM metadata", [object, edit = std::move(value), thumbnail_file](Scene &work, const auto &stop) {
      auto thumbnail = thumbnail_file.empty() ? nullptr : detail::load_vrm_thumbnail(thumbnail_file, stop);
      detail::replace_vrm_meta(work, object, edit, stop, std::move(thumbnail));
    }, doc.draft_scene().source);
  };
  apply(amended);
  const auto native_after = out / "edited.dsculpt";
  doc.save_async(native_after).get();
  check(ready(), "One worker transaction accepts metadata before ordered Save");
  const auto accepted = doc.copy_scene();
  const auto archive = accepted.encode();
  check(archive.at("version") == detail::vrm1_meta_scene_version && archive.at("payload") == baseline &&
        Scene::load(native_after).encode() == archive, "The metadata envelope preserves view settings through cold Open");
  check(accepted.group(instance).vrm_meta->metadata == amended && *model->asset->vrm_meta == original_meta &&
        *model->original_bytes == bytes(input), "Accepted metadata and immutable source attribution are retained separately");
  check(doc.undo() && ready() && doc.copy_scene().encode() == baseline &&
        doc.redo() && ready() && doc.copy_scene().encode() == archive, "The complete set is one exact Undo and Redo step");
  const J invalid_fields = {{"authors",J::array()}, {"commercialUsage","unknown"},
      {"extras",J{{"owner","replaced"}}}, {"thumbnailImage",rectangle}};
  for (const auto &[field,value] : invalid_fields.items()) {
    auto invalid = amended;
    invalid[field] = value;
    apply(std::move(invalid));
    check(doc.wait_asset() && !doc.frame().state->error.empty() && doc.copy_scene().encode() == archive,
          "Invalid values do not replace accepted metadata or alter history");
  }
  auto invalid_archive = archive;
  invalid_archive.at("meta_edits").push_back(archive.at("meta_edits").at(0));
  bool refused = false;
  try { (void)Scene::decode(invalid_archive); } catch (const std::invalid_argument &) { refused = true; }
  check(refused, "The native reader rejects duplicate metadata ownership");
  const auto combined = append_native_scene(before, accepted);
  const auto attached_root = detail::vrm1_spring_edit_instance(combined.scene, combined.scene.active());
  check(attached_root && attached_root != instance && !combined.scene.group(instance).vrm_meta &&
        combined.scene.group(attached_root).vrm_meta->metadata == amended,
        "Appended avatars with the same model bytes keep distinct metadata authority");

  std::vector<uint64_t> ids;
  for (const auto &part : accepted.export_surfaces()) ids.push_back(part.id);
  const auto subset = detail::emission_export_subset(accepted, ids).encode();
  for (const auto mode : {AssetExportFormat::Avatar, AssetExportFormat::EditableAvatar256}) {
    const auto editable = mode == AssetExportFormat::EditableAvatar256;
    const auto target = out / (editable ? "edited-editable.vrm" : "edited.vrm");
    doc.export_asset(target, mode).get();
    const auto exported = json(target);
    const auto &vrm = exported.at("extensions").at("VRMC_vrm");
    auto meta = vrm.at("meta");
    const auto &image = exported.at("images").at(meta.at("thumbnailImage").get<size_t>());
    const auto &buffer = exported.at("bufferViews").at(image.at("bufferView").get<size_t>());
    const auto packed = bytes(target);
    const size_t bin = 28 + (uint32_t(packed.at(12)) | uint32_t(packed.at(13)) << 8 |
                             uint32_t(packed.at(14)) << 16 | uint32_t(packed.at(15)) << 24);
    const auto start = bin + buffer.value("byteOffset", size_t(0));
    const auto image_bytes = std::span(packed).subspan(start, buffer.at("byteLength").get<size_t>());
    meta["thumbnailImage"] = square;
    check(meta == amended && vrm.at("lookAt") == view.at("lookAt") &&
          std::ranges::equal(image_bytes, model->asset->images.at(square).bytes),
          "Both exports retain authored fields, unknown extras and the exact selected thumbnail bytes");
    if (editable) {
      const auto native = extract_native_authoring(packed);
      check(native && native->encode() == subset, "Editable VRM restores accepted metadata and the original source");
    }
  }
  apply(original_meta);
  check(ready() && doc.copy_scene().encode() == baseline,
        "Restoring original metadata removes the overlay and keeps other avatar edits");

  auto uploaded_meta = amended;
  uploaded_meta.erase("thumbnailImage");
  const auto thumbnail_file = out / "external.png";
  auto png = Image{11, 6, std::vector<uint8_t>(11 * 6 * 4, 195)}.png();
  const auto write_thumbnail = [&] {
    std::ofstream output(thumbnail_file, std::ios::binary);
    output.write(reinterpret_cast<const char *>(png.data()), std::streamsize(png.size()));
  };
  write_thumbnail();
  apply(uploaded_meta, thumbnail_file);
  check(doc.wait_asset() && doc.frame().state->error.find("must be square") != std::string::npos &&
        doc.copy_scene().encode() == baseline, "A rectangular standalone thumbnail leaves VRM 1.0 metadata untouched");
  png.resize(16);
  write_thumbnail();
  apply(uploaded_meta, thumbnail_file);
  check(doc.wait_asset() && !doc.frame().state->error.empty() && doc.copy_scene().encode() == baseline,
        "A truncated standalone image leaves VRM 1.0 metadata untouched");
  png = Image{11, 11, std::vector<uint8_t>(11 * 11 * 4, 195)}.png();
  write_thumbnail();
  apply(uploaded_meta, thumbnail_file);
  const auto uploaded_project = out / "thumbnail.dsculpt";
  doc.save_async(uploaded_project).get();
  check(ready(), "Import a square PNG through the metadata worker before ordered Save");
  std::filesystem::remove(thumbnail_file);
  const auto uploaded = Scene::load(uploaded_project);
  const auto uploaded_archive = uploaded.encode();
  check(uploaded_archive.at("version") == detail::vrm_thumbnail_scene_version &&
        uploaded_archive.at("payload") == baseline && uploaded_archive == doc.copy_scene().encode() &&
        uploaded.group(instance).vrm_meta->thumbnail->bytes == png &&
        uploaded.group(instance).vrm_meta->metadata == uploaded_meta,
        "Cold Open preserves the thumbnail bytes after removal of the external file");
  check(doc.undo() && ready() && doc.copy_scene().encode() == baseline &&
        doc.redo() && ready() && doc.copy_scene().encode() == uploaded_archive,
        "Thumbnail import and field edits share one exact Undo and Redo step");
  const auto attached = append_native_scene(accepted, uploaded);
  const auto attached_id = detail::vrm_meta_edit_instance(attached.scene, attached.scene.active());
  check(attached_id && attached_id != instance && !attached.scene.group(instance).vrm_meta->thumbnail &&
        attached.scene.group(attached_id).vrm_meta->thumbnail->bytes == png &&
        Scene::decode(attached.scene.encode()).encode() == attached.scene.encode(),
        "A mixed metadata archive keeps imported and original thumbnails on their own avatar instances");
  auto invalid_thumbnail = uploaded_archive;
  invalid_thumbnail.at("meta_edits").at(0).at("metadata")["thumbnailImage"] = square;
  refused = false;
  try { (void)Scene::decode(invalid_thumbnail); } catch (const std::invalid_argument &) { refused = true; }
  check(refused, "A native thumbnail cannot override an indexed source thumbnail in the same record");
  const auto uploaded_subset = detail::emission_export_subset(uploaded, ids).encode();
  for (const auto mode : {AssetExportFormat::Avatar, AssetExportFormat::EditableAvatar256}) {
    const bool editable = mode == AssetExportFormat::EditableAvatar256;
    const auto target = out / (editable ? "thumbnail-editable.vrm" : "thumbnail.vrm");
    doc.export_asset(target, mode).get();
    const auto exported = json(target);
    detail::validate_vrm1_metadata(exported, {}, true);
    auto meta = exported.at("extensions").at("VRMC_vrm").at("meta");
    const auto &image = exported.at("images").at(meta.at("thumbnailImage").get<size_t>());
    const auto &buffer = exported.at("bufferViews").at(image.at("bufferView").get<size_t>());
    const auto packed = bytes(target);
    const size_t bin = 28 + (uint32_t(packed.at(12)) | uint32_t(packed.at(13)) << 8 |
                             uint32_t(packed.at(14)) << 16 | uint32_t(packed.at(15)) << 24);
    const auto pixels = std::span(packed).subspan(bin + buffer.value("byteOffset", size_t(0)),
                                                 buffer.at("byteLength").get<size_t>());
    meta.erase("thumbnailImage");
    check(meta == uploaded_meta && image.at("mimeType") == "image/png" && std::ranges::equal(pixels, png),
          "VRM 1.0 export uses the exact imported PNG through its emitted image index");
    if (editable) {
      const auto native = extract_native_authoring(packed);
      check(native && native->encode() == uploaded_subset, "Editable VRM 1.0 retains the independent thumbnail owner");
    }
  }
  apply(amended);
  check(ready() && doc.copy_scene().encode() == archive, "Selecting an original image replaces the imported thumbnail");
  vrm_meta_fixture::exercise(doc, out / "original.dsculpt", false, check);
}

void view_edit(const std::filesystem::path &out) {
  std::filesystem::create_directories(out);
  using Visibility = detail::Vrm1FirstPerson;
  auto fixture = metadata_source();
  auto &avatar = fixture.j.at("extensions").at("VRMC_vrm");
  avatar["firstPerson"]["extras"] = {{"camera", "Original camera policy"}};
  avatar["firstPerson"]["meshAnnotations"][0]["extras"] = {{"part", "Original body"}};
  avatar["lookAt"]["rangeMapHorizontalOuter"] = {{"inputMaxValue", 65}, {"outputScale", -.25},
      {"extras", {{"witness", true}}}};
  avatar["lookAt"]["extras"] = {{"eyes", "Original gaze settings"}};
  const auto original_path = out / "source.vrm";
  fixture.save(original_path);
  Document doc;
  ImportSettings settings;
  settings.paint_resolution = 64;
  doc.import_asset(original_path, settings);
  const auto ready = [&] { return doc.wait_asset() && doc.wait_mesh() && doc.frame().state->error.empty(); };
  check(ready(), "Import admits a signed VRM look-at output scale");
  const auto draft = doc.draft_scene();
  const auto object = draft.source.object;
  const auto instance = detail::vrm1_spring_edit_instance(draft.scene, draft.scene.active());
  const auto model = detail::vrm_source_instance_model(draft.scene, instance);
  check(model && model->asset->vrm_view &&
        *model->asset->vrm_view == J{{"firstPerson", avatar.at("firstPerson")}, {"lookAt", avatar.at("lookAt")}},
        "Import authenticates original first-person and look-at data without rewriting fields");
  const auto baseline = *model->asset->vrm_view;
  auto changed = baseline;
  const auto accessory = std::ranges::find(model->asset->nodes, "Genuine rigid head accessory", &ImportedNode::name);
  check(accessory != model->asset->nodes.end(), "An independent original mesh can receive its own annotation");
  const auto accessory_id = uint32_t(accessory - model->asset->nodes.begin());
  detail::set_vrm1_first_person(changed, 1, Visibility::ThirdOnly);
  detail::set_vrm1_first_person(changed, 2, Visibility::Inherit);
  detail::set_vrm1_first_person(changed, accessory_id, Visibility::FirstOnly);
  auto &look = changed.at("lookAt");
  look["type"] = "bone";
  look["offsetFromHeadBone"] = {.015, -.025, .04};
  look["rangeMapHorizontalOuter"]["inputMaxValue"] = 110;
  look["rangeMapHorizontalOuter"]["outputScale"] = -.375;
  look["rangeMapVerticalUp"] = {{"inputMaxValue", 0}, {"outputScale", 12}};
  check(detail::vrm1_first_person(changed, 1) == Visibility::ThirdOnly &&
        detail::vrm1_first_person(changed, 2) == Visibility::Inherit &&
        detail::vrm1_first_person(changed, accessory_id) == Visibility::FirstOnly &&
        changed.at("firstPerson").at("meshAnnotations")[0].at("extras") ==
            baseline.at("firstPerson").at("meshAnnotations")[0].at("extras"),
        "Set and inheritance operations preserve the exact other annotation data");

  const auto original = draft.scene.encode();
  draft.scene.save(out / "original.dsculpt");
  const auto apply = [&](J value, AssetSource expected = {}) {
    doc.edit_scene("Edit VRM view settings", [object, value = std::move(value)](Scene &scene, const auto &stop) {
      detail::replace_vrm_view(scene, object, value, stop);
    }, expected);
  };
  apply(changed, draft.source);
  const auto accepted = out / "edited.dsculpt";
  doc.save_async(accepted).get();
  check(ready(), "The view worker publishes before ordered Save");
  const auto edited = doc.copy_scene();
  const auto saved = edited.encode();
  const auto &edit = edited.group(instance).vrm_view;
  check(edit && edit->settings == changed && *edit->model->original_bytes == bytes(original_path) &&
        saved.at("payload") == original && Scene::load(accepted).encode() == saved,
        "Native Save and cold Open preserve the original source and exact edited metadata");
  check(doc.undo() && ready() && doc.copy_scene().encode() == original &&
        doc.redo() && ready() && doc.copy_scene().encode() == saved,
        "The first-person and look-at edit is one exact Undo and Redo step");
  auto invalid = changed;
  invalid.at("lookAt").at("rangeMapHorizontalOuter")["inputMaxValue"] = 181;
  apply(invalid);
  check(doc.wait_asset() && !doc.frame().state->error.empty() && doc.copy_scene().encode() == saved,
        "Out-of-schema input angles are rejected without changing the saved project");
  auto invalid_annotation = changed;
  invalid_annotation.at("firstPerson").at("meshAnnotations")[0]["node"] = 0;
  apply(invalid_annotation);
  check(doc.wait_asset() && !doc.frame().state->error.empty() && doc.copy_scene().encode() == saved,
        "A first-person annotation cannot target a source node with no mesh");

  auto triple = edited.snapshot();
  auto springs = *model->asset->vrm_spring_bone->source;
  springs.at("springs").at(0).at("joints").at(0)["dragForce"] = .125;
  detail::replace_vrm_springs(triple, object, springs);
  auto constraints = model->asset->vrm_constraints;
  constraints.front().weight = .125;
  detail::replace_vrm1_constraints(triple, object, constraints);
  const auto combined = triple.encode();
  check(combined.at("payload").contains("constraint_edits") &&
        combined.at("payload").at("payload").contains("spring_edits") &&
        Scene::decode(combined).encode() == combined,
        "The native archive can store all three avatar metadata editors together");
  const auto appended = append_native_scene(draft.scene, triple);
  const auto appended_instance = detail::vrm1_spring_edit_instance(appended.scene, appended.scene.active());
  check(appended_instance && appended_instance != instance && !appended.scene.group(instance).vrm_view &&
        appended.scene.group(appended_instance).vrm_view->settings == changed &&
        Scene::decode(appended.scene.encode()).encode() == appended.scene.encode(),
        "Append remaps the owning avatar instance without transferring its settings to another instance");
  auto duplicate = combined;
  duplicate.at("view_edits").push_back(duplicate.at("view_edits").front());
  bool rejected = false;
  try { Scene::decode(duplicate); }
  catch (const std::invalid_argument &) { rejected = true; }
  check(rejected, "The native archive rejects duplicate view edit ownership");

  doc.replace(std::move(triple));
  check(ready(), "Reopen the combined avatar physics and view metadata");
  std::vector<uint64_t> ids;
  for (const auto &part : doc.copy_scene().preview_surfaces()) ids.push_back(part.id);
  const auto subset = detail::emission_export_subset(doc.copy_scene(), ids).encode();
  for (const auto format : {AssetExportFormat::Avatar, AssetExportFormat::EditableAvatar256}) {
    const bool editable = format != AssetExportFormat::Avatar;
    const auto target = out / (editable ? "edited-editable.vrm" : "edited.vrm");
    doc.export_asset(target, format).get();
    const auto portable = json(target);
    detail::validate_vrm1_metadata(portable, {}, true);
    const auto &vrm = portable.at("extensions").at("VRMC_vrm");
    const auto &annotations = vrm.at("firstPerson").at("meshAnnotations");
    check(vrm.at("lookAt") == look && annotations.size() == 2 &&
          annotations[0].at("type") == "thirdPersonOnly" && annotations[1].at("type") == "firstPersonOnly" &&
          annotations[0].at("extras") == changed.at("firstPerson").at("meshAnnotations")[0].at("extras") &&
          std::ranges::all_of(annotations, [&](const auto &row) {
            return portable.at("nodes").at(row.at("node").template get<size_t>()).contains("mesh");
          }), "Portable VRM applies look-at ranges and remaps first-person flags onto actual emitted meshes");
    if (editable) {
      const auto native = extract_native_authoring(bytes(target));
      check(native && native->encode() == subset, "Editable VRM reopens the exact authored avatar subset");
    }
  }
  apply(J::object());
  check(ready(), "Clear both optional view records explicitly");
  const auto omitted = out / "omitted.vrm";
  doc.export_asset(omitted, AssetExportFormat::Avatar).get();
  const auto portable = json(omitted).at("extensions").at("VRMC_vrm");
  check(!portable.contains("firstPerson") && !portable.contains("lookAt"),
        "A portable avatar can fall back to consumer defaults for both settings");
  apply(baseline);
  check(ready() && doc.copy_scene().encode() == combined.at("payload"),
        "Restore original removes only the view editor envelope");
}

void view_xr_edit(const std::filesystem::path &input, const std::filesystem::path &out) {
  std::filesystem::create_directories(out);
  using Visibility = detail::Vrm1FirstPerson;
  auto scene = Scene::load(input);
  const auto body = std::ranges::find_if(scene.objects(), [](const SculptObject &object) {
    return object.appearance && object.appearance->source_node == 1;
  });
  check(body != scene.objects().end(), "The XR fixture has an original body mesh node");
  scene.select(body->id);
  const auto original_path = out / "original.dsculpt";
  scene.save(original_path);
  const auto baseline = scene.encode();
  const auto instance = detail::vrm1_spring_edit_instance(scene, scene.active());
  const auto model = detail::vrm_source_instance_model(scene, instance);
  const auto &original_view = *model->asset->vrm_view;
  Document doc;
  doc.open(original_path);
  const auto ready = [&] { return doc.wait_asset() && doc.wait_mesh() && doc.frame().state->error.empty(); };
  check(ready(), "Cold Open preserves the XR source identity and authored settings");
  VrmXrInput xr(doc);
  const auto view = [&] { return doc.frame().state->vrm_view_settings; };
  const auto press = [&](int sector, bool undo = false) { xr.sector(sector, undo); };
  const auto open = [&](bool clean = true) {
    xr.open_view(); press(2);
    check(doc.frame().state->menu_page == vrm_additional_view_page && doc.frame().state->menu_enabled[2],
          "The XR View options open the avatar's first-person and look-at editor");
    press(2);
    check(view() && view()->page == vrm_view_settings_page && doc.frame().state->menu_index == 8 &&
          (!clean || !doc.frame().state->menu_enabled[11]),
          "The controller owns an immutable draft with Cancel highlighted and Apply disabled until edited");
  };
  const auto edit = [&] {
    press(0);
    const auto mesh_start = view();
    check(mesh_start->page == vrm_view_mesh_page && mesh_start->meshes->at(mesh_start->mesh) == 1 &&
          mesh_start->visibility() == Visibility::Both,
          "The mesh page starts at the selected original node and shows its current flag");
    press(7); press(1); press(4); press(8);
    check(mesh_start->visibility() == Visibility::Both && view()->visibility_edits.at(1) == Visibility::FirstOnly &&
          view()->visibility_edits.at(2) == Visibility::Inherit,
          "Two mesh policies are staged independently without rewriting a published draft");
    press(6); press(6);
    press(1); press(5); press(1); press(6); press(4); press(8);
    press(3); press(5); press(1); press(4); press(8);
  };
  open();
  edit();
  const auto staged = view();
  check(staged->look.type == detail::VrmLookAtSettings::Type::Bone && staged->fine &&
        std::abs(staged->look.offset->at(0)-.02) < 1e-8 && std::abs(staged->look.offset->at(1)-.019) < 1e-8 &&
        staged->look.ranges[1].input == 66 && std::abs(*staged->look.ranges[1].output+.35) < 1e-8,
        "The draft changes type, two offset axes and signed horizontal limits with coarse and fine steps");
  press(10);
  doc.save_async(out / "during-draft.dsculpt").get();
  check(bytes(original_path) == bytes(out / "during-draft.dsculpt") && view() == staged,
        "The controller Save writes the accepted scene and leaves the draft open");
  press(8, true);
  check(!view() && doc.copy_scene().encode() == baseline, "Cancel consumes the simultaneous controller Undo");

  open(); press(7);
  xr.frame.focused = false; xr.send();
  xr.frame.focused = true; xr.send();
  check(!view() && doc.copy_scene().encode() == baseline, "Headset focus loss discards the edited look-at record");
  open(); press(7);
  xr.hand().tracked.valid = false; xr.send();
  xr.hand().tracked.valid = true; xr.send();
  check(!view() && doc.copy_scene().encode() == baseline, "Loss of the owning controller discards the draft");
  open(); press(7);
  auto other = std::ranges::find_if(scene.objects(), [](const SculptObject &object) {
    return object.appearance && object.appearance->source_node == 2;
  });
  check(other != scene.objects().end(), "Find a different original source mesh");
  doc.select_object(other->id);
  check(ready() && !view() && !doc.copy_scene().group(instance).vrm_view,
        "Changing source selection discards the draft without changing avatar settings");
  doc.select_object(body->id);
  check(ready(), "Return to the original body");

  open(); edit(); press(11, true);
  const auto accepted_path = out / "accepted.dsculpt";
  doc.save_async(accepted_path).get();
  check(ready() && !view(), "Apply closes the draft and completes before ordered Save");
  const auto accepted = doc.copy_scene();
  const auto encoded = accepted.encode();
  const auto &settings = accepted.group(instance).vrm_view->settings;
  check(settings == staged->applied({}) && encoded.at("payload") == baseline &&
        Scene::load(accepted_path).encode() == encoded &&
        settings.at("firstPerson").at("extras") == original_view.at("firstPerson").at("extras") &&
        settings.at("firstPerson").at("meshAnnotations").at(0).at("extras") ==
            original_view.at("firstPerson").at("meshAnnotations").at(0).at("extras") &&
        settings.at("lookAt").at("rangeMapHorizontalOuter").at("extras") ==
            original_view.at("lookAt").at("rangeMapHorizontalOuter").at("extras"),
        "The accepted scene preserves original geometry, paint, source payload and opaque view metadata");
  check(doc.undo() && ready() && doc.copy_scene().encode() == baseline &&
        doc.redo() && ready() && doc.copy_scene().encode() == encoded, "The XR edit is one exact Undo and Redo step");
  std::vector<uint64_t> ids;
  for (const auto &part : accepted.preview_surfaces()) ids.push_back(part.id);
  const auto subset = detail::emission_export_subset(accepted, ids).encode();
  for (const auto format : {AssetExportFormat::Avatar, AssetExportFormat::EditableAvatar256}) {
    const bool editable = format != AssetExportFormat::Avatar;
    const auto target = out / (editable ? "xr-view-editable.vrm" : "xr-view.vrm");
    doc.export_asset(target, format).get();
    const auto portable = json(target);
    detail::validate_vrm1_metadata(portable, {}, true);
    const auto &vrm = portable.at("extensions").at("VRMC_vrm");
    const auto &annotations = vrm.at("firstPerson").at("meshAnnotations");
    check(vrm.at("lookAt") == settings.at("lookAt") && annotations.size() == 1 &&
          annotations.at(0).at("type") == "firstPersonOnly" &&
          portable.at("nodes").at(annotations.at(0).at("node").get<size_t>()).contains("mesh"),
          "The portable VRM remaps the XR visibility flag and writes the edited look-at settings");
    if (editable) {
      const auto native = extract_native_authoring(bytes(target));
      check(native && native->encode() == subset, "Editable VRM reopens the exact XR-authored subset");
    }
  }

  open(); press(7); press(11);
  check(ready() && !doc.copy_scene().group(instance).vrm_view->settings.contains("lookAt"),
        "The controller can remove an optional look-at record");
  open(); press(7);
  press(1); press(5); press(8);
  press(2); press(5); press(1); press(4); press(7); press(8);
  press(4); press(5); press(8);
  press(5); press(1); press(4); press(8);
  press(11);
  check(ready(), "From absent look-at, the XR editor can author all remaining range maps");
  const auto rebuilt = doc.copy_scene().group(instance).vrm_view->settings.at("lookAt");
  check(rebuilt.at("offsetFromHeadBone") == J::array({.01, .06, 0}) &&
        rebuilt.at("rangeMapHorizontalInner") == J{{"inputMaxValue", 95}} &&
        rebuilt.at("rangeMapVerticalUp") == J{{"inputMaxValue", 95}} &&
        rebuilt.at("rangeMapVerticalDown") == J{{"outputScale", 9}},
        "New numeric fields inherit VRM defaults and can individually return to default");
  open(); press(9); press(11);
  check(ready() && !doc.copy_scene().group(instance).vrm_view && doc.copy_scene().encode() == baseline,
        "Restore original removes the edit and recovers the exact imported view settings");
}

void visibility_preview(const std::filesystem::path &out) {
  std::filesystem::create_directories(out);
  auto fixture = metadata_source();
  auto &avatar = fixture.j.at("extensions").at("VRMC_vrm");
  const auto &nodes = fixture.j.at("nodes");
  const auto find_node = [&](const char *name) {
    const auto node = std::ranges::find_if(nodes, [&](const J &n) { return n.value("name", "") == name; });
    if (node == nodes.end()) throw std::logic_error(std::string("Missing fixture source node: ") + name);
    return uint32_t(node - nodes.begin());
  };
  const auto &bones = avatar.at("humanoid").at("humanBones");
  const auto head = bones.at("head").at("node").get<uint32_t>();
  const auto hips = bones.at("hips").at("node").get<uint32_t>();
  const auto child = find_node("Actual spring root");
  const auto accessory = find_node("Genuine rigid head accessory");
  const auto bind = fixture.values({1,0,0,0, 0,1,0,0, 0,0,1,0, 0,0,0,1,
                                    1,0,0,0, 0,1,0,0, 0,0,1,0, 0,0,0,1,
                                    1,0,0,0, 0,1,0,0, 0,0,1,0, 0,0,0,1}, 16, "MAT4");
  for (auto &skin : fixture.j.at("skins")) {
    skin["joints"] = {hips, head, child};
    skin["inverseBindMatrices"] = bind;
  }
  const auto joints = fixture.j.at("meshes").at(0).at("primitives").at(0).at("attributes").at("JOINTS_0").get<size_t>();
  const auto buffer = fixture.j.at("accessors").at(joints).at("bufferView").get<size_t>();
  const auto start = fixture.j.at("bufferViews").at(buffer).at("byteOffset").get<size_t>();
  for (size_t vertex = 0; vertex < 4; ++vertex)
    fixture.bin.at(start + vertex * 8) = vertex == 1 ? 2 : 0;
  avatar["firstPerson"]["meshAnnotations"] = {
      {{"node", 2}, {"type", "firstPersonOnly"}},
      {{"node", accessory}, {"type", "thirdPersonOnly"}}};
  const auto input = out / "source.vrm";
  fixture.save(input);
  Document doc;
  ImportSettings settings;
  settings.paint_resolution = 64;
  doc.import_asset(input, settings);
  const auto ready = [&] { return doc.wait_asset() && doc.wait_mesh() && doc.frame().state->error.empty(); };
  check(ready(), "Import the first-person visibility fixture");
  const auto baseline = doc.copy_scene();
  const auto object_id = [&](uint32_t node) {
    const auto object = std::ranges::find_if(baseline.objects(), [&](const SculptObject &part) {
      return part.appearance && part.appearance->source_node == int(node);
    });
    if (object == baseline.objects().end()) throw std::logic_error("Fixture lost an original draw range");
    return object->id;
  };
  const auto automatic = object_id(1), first_only = object_id(2), third_only = object_id(accessory);
  doc.select_object(automatic);
  check(ready() && doc.frame().state->can_preview_vrm_visibility, "Select an original avatar for either visibility mode");
  const auto original_path = out / "original.dsculpt";
  doc.save_async(original_path).get();
  const auto authored = doc.frame().surface;
  const auto original = doc.copy_scene().encode();
  const auto range = [](const MeshSnapshot &mesh, uint64_t id) -> const SurfaceRange & {
    const auto it = std::ranges::find(mesh.ranges, id, &SurfaceRange::object);
    if (it == mesh.ranges.end()) throw std::logic_error("The original avatar range was discarded");
    return *it;
  };
  const auto visible = [&](const MeshSnapshot &mesh, uint64_t id) {
    const auto &r = range(mesh, id);
    if (!r.visible_spans) return r.count;
    size_t result = 0;
    for (const auto &span : *r.visible_spans) result += span.count;
    return result;
  };
  doc.toggle_vrm_visibility(VrmVisibilityMode::FirstPerson);
  check(ready(), "The detached first-person preview completes");
  const auto first = doc.frame().surface;
  check(first->mesh.indices == authored->mesh.indices && first->geometry_identity == authored->geometry_identity &&
        !first->picking && !doc.object_editable(automatic),
        "Preview reuses the authenticated packed mesh and protects authoring");
  check(visible(*first, automatic) == 3 && visible(*first, first_only) == range(*first, first_only).count &&
        visible(*first, third_only) == 0,
        "First person hides head-descendant weighted triangles and the third-person-only mesh");
  const auto &span = range(*first, automatic).visible_spans->front();
  check(span.count == 3 && span.first != range(*first, automatic).first,
        "The body triangle follows the hidden triangle and keeps its original packed corner positions");
  doc.save_async(out / "preview.dsculpt").get();
  check(bytes(original_path) == bytes(out / "preview.dsculpt") && doc.copy_scene().encode() == original,
        "Save during visibility preview writes the exact authored project");
  doc.toggle_vrm_visibility(VrmVisibilityMode::ThirdPerson);
  check(ready(), "Switch directly to the third-person policy");
  const auto third = doc.frame().surface;
  check(visible(*third, first_only) == 0 && visible(*third, automatic) == range(*third, automatic).count &&
        visible(*third, third_only) == range(*third, third_only).count,
        "Third person omits the first-person-only mesh and includes all automatic triangles");
  doc.toggle_vrm_visibility(VrmVisibilityMode::Authored);
  check(ready() && doc.object_editable(automatic) && doc.frame().surface->picking &&
        !range(*doc.frame().surface, automatic).visible_spans && doc.copy_scene().encode() == original,
        "Stopping preview restores original draw and query authority without adding history");
  VrmXrInput xr(doc);
  xr.open_view(); xr.sector(10);
  check(ready() && doc.frame().state->vrm_visibility == VrmVisibilityMode::FirstPerson &&
        visible(*doc.frame().surface, automatic) == 3, "The OpenXR Material View sector uses the same visibility partition");
  xr.open_view(); xr.sector(11);
  check(ready() && doc.frame().state->vrm_visibility == VrmVisibilityMode::ThirdPerson &&
        visible(*doc.frame().surface, first_only) == 0, "The OpenXR third-person sector applies the same authored flags");
  xr.open_view(); xr.sector(11);
  check(ready() && doc.frame().state->vrm_visibility == VrmVisibilityMode::Authored,
        "Selecting the active OpenXR mode again restores the authored view");
  auto revised = doc.copy_scene();
  const auto instance = detail::vrm1_spring_edit_instance(revised, revised.object(automatic));
  const auto model = detail::vrm_source_instance_model(revised, instance);
  auto view = detail::effective_vrm_view(revised.group(instance), model);
  detail::set_vrm1_first_person(view, 1, detail::Vrm1FirstPerson::ThirdOnly);
  detail::replace_vrm_view(revised, automatic, view);
  const auto appended = append_native_scene(doc.copy_scene(), revised);
  const auto edited_body = appended.scene.active().id;
  doc.replace(appended.scene);
  check(ready() && edited_body != automatic, "An appended avatar has separate authoring and preview authority");
  doc.toggle_vrm_visibility(VrmVisibilityMode::FirstPerson);
  check(ready() && visible(*doc.frame().surface, edited_body) == 0 &&
        visible(*doc.frame().surface, automatic) == range(*doc.frame().surface, automatic).count,
        "Preview applies accepted visibility edits only to the selected avatar instance");
  doc.select_object(automatic);
  check(ready() && doc.frame().state->vrm_visibility == VrmVisibilityMode::Authored,
        "Selecting a different avatar retires the previous visibility policy");
}

void head_camera(const std::filesystem::path &out) {
  std::filesystem::create_directories(out);
  auto fixture = metadata_source();
  auto &avatar = fixture.j.at("extensions").at("VRMC_vrm");
  const auto &bones = avatar.at("humanoid").at("humanBones");
  const auto head = bones.at("head").at("node").get<uint32_t>();
  const auto hips = bones.at("hips").at("node").get<uint32_t>();
  const double rest_angle = std::numbers::pi / 12;
  fixture.j.at("nodes").at(head)["rotation"] = {0, std::sin(rest_angle), 0, std::cos(rest_angle)};
  const auto original_vrm = out / "source.vrm";
  fixture.save(original_vrm);
  Document doc;
  ImportSettings settings;
  settings.paint_resolution = 64;
  doc.import_asset(original_vrm, settings);
  const auto ready = [&] { return doc.wait_asset() && doc.wait_mesh() && doc.frame().state->error.empty(); };
  check(ready(), "Import an avatar with a rotated head bind and authored offset");
  auto original = doc.copy_scene();
  const auto skin = std::ranges::find_if(original.objects(), [](const SculptObject &object) {
    const auto &rig = object.deformation;
    return rig && rig->skin && rig->humanoid && rig->humanoid->joints.contains("head");
  });
  check(skin != original.objects().end(), "The source fixture supplies an editable skinned head");
  const auto rig = skin->id;
  const auto joint = skin->deformation->humanoid->joints.at("head");
  const auto instance = detail::vrm1_spring_edit_instance(original, *skin);
  const auto model = detail::vrm_source_instance_model(original, instance);
  check(bool(model), "The head camera is anchored to the original avatar instance");
  doc.select_object(rig);
  check(ready(), "Select the fixture's skinned avatar surface");
  const auto &offset = avatar.at("lookAt").at("offsetFromHeadBone");
  const AffineTransform head_rest(model->asset->nodes.at(head).world);
  const auto baseline_point = head_rest.point(offset.get<AffineVector>());
  const auto close = [](ob::Vec3 p, AffineVector q, double delta = 2e-6) {
    return std::abs(p.x-q[0]) < delta && std::abs(p.y-q[1]) < delta && std::abs(p.z-q[2]) < delta;
  };
  const auto forward = [](const CanvasTransform &camera) {
    return ob::rotate(camera.orientation, {0,0,-1});
  };
  doc.toggle_vrm_visibility(VrmVisibilityMode::HeadCamera);
  check(ready() && doc.frame().head_camera(), "Head-camera mode publishes a read-only immutable camera");
  const auto mounted = doc.frame();
  const auto authored_camera = *mounted.head_camera();
  check(close(authored_camera.position, baseline_point) && close(forward(authored_camera), {0,0,1}),
        "Rotated head bind transforms the local offset and cancels rest orientation along VRM +Z");
  check(!doc.object_editable(rig) && !mounted.surface->picking,
        "Mounted camera uses first-person visibility and protects the authored project");
  doc.toggle_vrm_visibility(VrmVisibilityMode::Authored);
  check(ready() && !doc.frame().head_camera() && doc.object_editable(rig),
        "Closing head camera restores authoring and rejects the previous camera snapshot");
  auto fixture_scene = doc.copy_scene();
  Mesh marker;
  marker.positions = {{-.34f,-.21f,0},{.34f,-.21f,0},{.34f,.21f,0},{-.34f,.21f,0}};
  marker.normals.assign(4, {0,0,-1});
  marker.uv = {{0,0},{1,0},{1,1},{0,1}};
  marker.indices = {0,2,1,0,3,2};
  auto &target = fixture_scene.object(fixture_scene.add("Head camera calibration marker", Volume{}));
  target.mesh_active = true;
  target.painted = std::make_shared<PaintedMesh>(std::move(marker), 64);
  target.transform.position = {float(baseline_point[0]), float(baseline_point[1]), float(baseline_point[2] + 1.65)};
  target.material.unlit = true;
  target.material.color = {1,0,1,1};
  target.material.alpha = Material::AlphaMode::Opaque;
  fixture_scene.select(rig);
  const auto fixture_path = out / "original.dsculpt";
  fixture_scene.save(fixture_path);
  doc.replace(fixture_scene);
  check(ready(), "The camera fixture reopens with an independent forward marker");
  VrmXrInput xr(doc);
  xr.open_view(); xr.sector(4);
  check(ready() && doc.frame().head_camera() && close(doc.frame().head_camera()->position, baseline_point),
        "The OpenXR Material View command uses the same authored camera");
  xr.send(0, 0, true); xr.send(); xr.sector(8); xr.sector(9); xr.sector(9);
  check(doc.frame().state->menu_page == 20 && !doc.frame().state->menu_enabled[7],
        "Holding cannot recenter the authored object while its camera is mounted");
  xr.sector(7);
  doc.cancel_spatial_menu();
  doc.save_async(out / "mounted.dsculpt").get();
  check(bytes(fixture_path) == bytes(out / "mounted.dsculpt"),
        "Saving under the mounted camera writes the exact original project");
  xr.open_view(); xr.sector(4);
  check(ready() && !doc.frame().head_camera(), "The controller restores the authored view");

  const ob::Vec3 translation{.21f,.31f,-.15f};
  constexpr float scale = 1.2f;
  const auto world_point = [&](AffineVector offset_in_rest_head) {
    const auto model_point = head_rest.point(offset_in_rest_head);
    return AffineVector{translation.x + scale*model_point[0], translation.y + scale*model_point[1],
                        translation.z + scale*model_point[2]};
  };
  const auto posed_source = doc.draft_scene();
  doc.edit_scene("Camera calibration pose", [rig, joint, instance, translation, scale](Scene &work, const auto &stop) {
    RigEdit edit;
    edit.joint = JointAdjustment{joint, {0,45,0}, {}};
    edit_rig(work, rig, edit, stop);
    auto &placement = work.group(instance).transform;
    placement.position = translation;
    placement.scale = scale;
  }, posed_source.source);
  check(ready(), "An authored head pose and scaled avatar placement reach the worker");
  doc.toggle_vrm_visibility(VrmVisibilityMode::HeadCamera);
  check(ready() && doc.frame().head_camera() &&
        close(forward(*doc.frame().head_camera()), {std::sqrt(.5),0,std::sqrt(.5)}, 3e-5),
        "Head mount follows the authored pose after cancelling its rotated rest axis");
  auto [offset_x, offset_y, offset_z] = offset.get<AffineVector>();
  const double diagonal = std::sqrt(.5);
  const auto posed_point = world_point({diagonal*(offset_x+offset_z), offset_y, diagonal*(offset_z-offset_x)});
  check(close(doc.frame().head_camera()->position, posed_point, 3e-5),
        "Head mount transforms the rotated offset through avatar translation and scale");
  const auto authored_pose = doc.copy_scene().encode();
  xr.send(0, 0, false, true); xr.send();
  check(!doc.undo() && ready() && doc.frame().head_camera() && doc.copy_scene().encode() == authored_pose,
        "Direct and controller Undo preserve the authored pose while the camera is mounted");
  xr.open_view(); xr.sector(4, true);
  check(ready() && !doc.frame().head_camera() && doc.copy_scene().encode() == authored_pose,
        "Leaving head camera consumes a simultaneous Undo and restores editing");
  doc.edit_scene("Author constrained head camera", [rig, instance, head, hips](Scene &work, const auto &stop) {
    const auto model = detail::vrm_source_instance_model(work, instance);
    auto settings = detail::effective_vrm_view(work.group(instance), model);
    settings["lookAt"]["offsetFromHeadBone"] = {.12,.02,-.03};
    detail::replace_vrm_view(work, rig, settings, stop);
    auto constraints = model->asset->vrm_constraints;
    constraints.push_back({head,hips,ImportedVrmConstraint::Kind::Rotation});
    detail::replace_vrm1_constraints(work, rig, constraints, stop);
  }, doc.draft_scene().source);
  check(ready(), "Accepted constraint and offset edits publish before rereading the camera");
  doc.toggle_vrm_visibility(VrmVisibilityMode::HeadCamera);
  check(ready() && doc.frame().head_camera() &&
        close(forward(*doc.frame().head_camera()), {0,0,1}, 3e-5) &&
        close(doc.frame().head_camera()->position, world_point({.12,.02,-.03}), 3e-5),
        "Head mount follows the evaluated constraint and the accepted offset");
  auto authored_frame = doc.frame();
  doc.toggle_vrm_visibility(VrmVisibilityMode::Authored);
  check(ready() && !doc.frame().head_camera() && authored_frame.head_camera(),
        "An old immutable frame keeps its camera while the current authoring view retires it");
  const auto &p = authored_camera.position;
  const auto f = forward(authored_camera);
  std::ofstream(out / "rest-camera.json") << J{{"position", {p.x,p.y,p.z}}, {"forward", {f.x,f.y,f.z}}};
}

void fitted_gaze_export(Document &doc, const J &original_avatar, const std::filesystem::path &out) {
  std::filesystem::create_directories(out);
  const auto ready = [&] { return doc.wait_asset() && doc.wait_mesh() && doc.frame().state->error.empty(); };
  const auto initial = doc.copy_scene();
  const auto skin = std::ranges::find_if(initial.objects(), [](const SculptObject &o) {
    return o.appearance && o.deformation && o.deformation->skin;
  });
  if (skin == initial.objects().end()) throw std::runtime_error("Missing fitted gaze source skin");
  const auto rig = skin->id;
  doc.select_object(rig);
  check(ready(), "Select the fitted gaze source skin");
  const auto before = doc.copy_scene();
  const auto &bones = original_avatar.at("humanoid").at("humanBones");
  const auto &look = original_avatar.at("lookAt");
  const bool bone = look.at("type") == "bone";
  const auto node = [&](const char *role) { return bones.at(role).at("node").get<uint32_t>(); };
  const auto slot = [&](uint32_t source) {
    const auto &nodes = skin->appearance->source_joint_nodes;
    const auto it = std::ranges::find(nodes, source);
    if (it == nodes.end()) throw std::runtime_error("Missing fitted gaze joint");
    return uint32_t(it - nodes.begin());
  };
  const auto head = node("head");
  const auto old_graph = detail::capture_source_rest_graph(before, rig);
  const auto old_offset = look.at("offsetFromHeadBone").get<AffineVector>();
  const auto original_origin = AffineTransform(old_graph.rest_world.at(head)).point(old_offset);
  const auto head_point = (before.world_matrix(rig) *
      AffineTransform(skin->deformation->skeleton->world().at(slot(head)))).point({});
  std::vector<RigRestJointEdit> fit{{.joint = slot(head),
      .world_position = Vec3{float(head_point[0] + .033), float(head_point[1] - .027), float(head_point[2] + .041)},
      .world_rotation_delta = Quat{.9f, .15f, -.3f, .2f}.unit()}};
  if (bone) fit.push_back({.joint = slot(node("leftEye")), .world_rotation_delta = Quat{.98f, 0, .2f, 0}.unit()});
  doc.edit_scene("Fit gaze reference", [rig, fit](Scene &work, const auto &cancelled) {
    if (!author_rig_rest(work, rig, fit, {}, cancelled)) throw std::runtime_error("Gaze rest fit made no edit");
  }, doc.draft_scene().source);
  const auto native_path = out / "fitted.dsculpt";
  doc.save_async(native_path).get();
  check(ready(), "Fit gaze position and axes through the native worker and ordered Save");
  const auto fitted = doc.copy_scene();
  const auto graph = detail::capture_source_rest_graph(fitted, rig);
  const auto rest = AffineTransform(graph.rest_world.at(head));
  const auto neutral = detail::source_rest_pose(graph);
  check(graph.rest_world.at(head) != old_graph.rest_world.at(head) && neutral.local == graph.rest_local &&
        Scene::load(native_path).encode() == fitted.encode(), "The fitted neutral source and original view data survive Cold Open");
  const auto close = [](const auto &a, const auto &b) {
    return std::ranges::equal(a,b,[](double x, double y) { return std::abs(x-y) < 2e-6; });
  };
  doc.toggle_vrm_visibility(VrmVisibilityMode::HeadCamera);
  check(ready() && doc.frame().head_camera(), "Mount the native camera on the fitted head");
  const auto camera = *doc.frame().head_camera();
  const auto forward = ob::rotate(camera.orientation,{0,0,-1});
  check(close(AffineVector{camera.position.x,camera.position.y,camera.position.z}, original_origin) &&
        close(AffineVector{forward.x,forward.y,forward.z}, AffineVector{0,0,1}),
        "The fitted camera keeps its optical center and neutral model-forward axis");
  doc.toggle_vrm_visibility(VrmVisibilityMode::Authored);
  check(ready(), "Return to the fitted authoring view");
  const auto target = AffineVector{original_origin[0] + .5, original_origin[1], original_origin[2] + std::sqrt(.75)};
  auto visible = neutral;
  const auto weights = detail::evaluate_vrm1_look_at(graph, visible, original_avatar, look, target, {});
  if (bone) {
    const auto yaw = [&](const char *role) {
      const auto eye = node(role);
      const auto delta = (AffineTransform(visible.world[eye]) * AffineTransform(neutral.world[eye]).inverse()).matrix();
      return std::atan2(delta[8],delta[10])*180/std::numbers::pi;
    };
    check(std::abs(yaw("leftEye")-60) < .001 && std::abs(yaw("rightEye")-40./3) < .001,
          "A fitted head and eye retain their asymmetric gaze ranges in native preview");
  } else {
    check(std::abs(weights.preset.at("lookLeft")-.8f) < 1e-6f,
          "The fitted gaze origin drives the same directional morph weight");
  }
  std::vector<uint64_t> ids;
  for (const auto &part : fitted.export_surfaces()) ids.push_back(part.id);
  const auto native_subset = detail::emission_export_subset(fitted, ids).encode();
  for (const auto mode : {AssetExportFormat::Avatar,AssetExportFormat::EditableAvatar256}) {
    const bool editable = mode == AssetExportFormat::EditableAvatar256;
    const auto file = out / (editable ? "fitted-editable.vrm" : "fitted.vrm");
    doc.export_asset(file, mode).get();
    independent(fitted, file);
    const auto emitted = json(file);
    const auto &avatar = emitted.at("extensions").at("VRMC_vrm");
    const auto &new_look = avatar.at("lookAt");
    const auto new_head = avatar.at("humanoid").at("humanBones").at("head").at("node").get<size_t>();
    const auto offset = new_look.at("offsetFromHeadBone").get<AffineVector>();
    auto other_settings = new_look;
    other_settings["offsetFromHeadBone"] = old_offset;
    check(emitted.at("nodes").at(new_head).contains("rotation") && other_settings == look &&
          !close(offset,old_offset) && close(rest.point(offset),original_origin),
          "Portable TRS and head-local offset preserve the optical center and exact gaze settings");
    if (editable) {
      const auto recovered = extract_native_authoring(bytes(file));
      check(recovered && recovered->encode() == native_subset,
            "Editable VRM maintains the original head metadata and fitted native project");
    }
  }
  std::ofstream(out / "origin.json") << J{{"world",original_origin},{"mode",look.at("type")}}.dump();
  if (bone) {
    auto separate_pose = fitted.snapshot();
    RigEdit edit;
    edit.joint = JointAdjustment{slot(node("leftEye")),{0,11,0},{}};
    edit_rig(separate_pose,rig,edit);
    const auto file = out / "fitted.vrm";
    const auto saved = bytes(file);
    bool refused = false;
    try { export_vrm(separate_pose.export_surfaces(),file); }
    catch (const std::invalid_argument &error) {
      refused = std::string_view(error.what()).find("fitted look-at axes have a separate pose") != std::string_view::npos;
    }
    check(refused && bytes(file) == saved, "A separately posed fitted eye preserves the existing portable file");
  }
  check(doc.copy_scene().encode() == fitted.encode() && doc.undo() && ready() && doc.copy_scene().encode() == before.encode(),
        "Preview and both exports preserve the fitted project and Undo restores the original rig");
}

void gaze_preview(const std::filesystem::path &out) {
  std::filesystem::create_directories(out);
  check(spatial_action(vrm_additional_view_page,0) == SpatialCommand::PreviewVrmGaze &&
        spatial_action(vrm_additional_view_page,1) == SpatialCommand::PreviewToon &&
        !spatial_action(spatial_page_count,0), "Gaze and Toon use distinct actions in the extended view menu");
  auto fixture = metadata_source();
  auto &avatar = fixture.j.at("extensions").at("VRMC_vrm");
  auto &bones = avatar.at("humanoid").at("humanBones");
  const auto head = bones.at("head").at("node").get<uint32_t>();
  const auto eye_mesh = fixture.j.at("meshes").size();
  const auto eye_material = fixture.j.at("materials").size();
  const auto positions = fixture.values({-.035f,-.025f,.3f, .035f,-.025f,.3f, .035f,.025f,.3f, -.035f,.025f,.3f},
                                        3, "VEC3");
  fixture.j["accessors"][positions]["min"] = {-.035f,-.025f,.3f};
  fixture.j["accessors"][positions]["max"] = {.035f,.025f,.3f};
  const auto indices = fixture.j.at("meshes").at(0).at("primitives").at(0).at("indices");
  fixture.j["extensionsUsed"].push_back("KHR_materials_unlit");
  fixture.j["materials"].push_back({{"pbrMetallicRoughness", {{"baseColorFactor", {1,0,1,1}}}},
                                     {"doubleSided", true}, {"extensions", {{"KHR_materials_unlit", J::object()}}}});
  fixture.j["meshes"].push_back({{"primitives", {{{"attributes", {{"POSITION", positions}}},
                                                   {"indices", indices}, {"material", eye_material}}}}});
  const auto left = fixture.j.at("nodes").size();
  for (const auto [role, x] : {std::pair{"leftEye", .10f}, std::pair{"rightEye", -.10f}}) {
    const auto node = fixture.j.at("nodes").size();
    fixture.j["nodes"][head]["children"].push_back(node);
    fixture.j["nodes"].push_back({{"name", role}, {"translation", {x,.04f,.04f}}, {"mesh", eye_mesh}});
    bones[role] = {{"node", node}};
  }
  const auto right = left + 1;
  const auto rotation = std::numbers::pi / 12;
  fixture.j.at("nodes").at(head)["rotation"] = {0, std::sin(rotation), 0, std::cos(rotation)};
  auto &look = avatar.at("lookAt");
  look = {{"type","bone"}, {"offsetFromHeadBone", {.02,.06,-.03}},
          {"rangeMapHorizontalInner", {{"inputMaxValue",45},{"outputScale",20}}},
          {"rangeMapHorizontalOuter", {{"inputMaxValue",30},{"outputScale",60}}},
          {"rangeMapVerticalUp", {{"inputMaxValue",30},{"outputScale",12}}},
          {"rangeMapVerticalDown", {{"inputMaxValue",20},{"outputScale",24}}}};
  const auto path = out / "bone.vrm";
  fixture.save(path);
  Document doc;
  ImportSettings settings;
  settings.paint_resolution = 64;
  doc.import_asset(path, settings);
  auto ready = [&] { return doc.wait_asset() && doc.wait_mesh() && doc.frame().state->error.empty(); };
  check(ready(), "Import the source avatar with two original eye attachments");
  auto original = doc.copy_scene();
  const auto skin = std::ranges::find_if(original.objects(), [](const SculptObject &o) {
    return o.deformation && o.deformation->skin;
  });
  check(skin != original.objects().end(), "The gaze fixture supplies an original skin");
  const auto rig = skin->id;
  doc.select_object(rig);
  check(ready(), "Select the original avatar as the gaze owner");
  const auto graph = detail::capture_source_rest_graph(original, rig);
  const auto authored = detail::source_rest_pose(graph);
  const auto frame = detail::vrm1_look_at_frame(graph, authored, head, head, look);
  const auto target = [&](double yaw, double pitch) {
    const double y = yaw * std::numbers::pi / 180;
    const double p = pitch * std::numbers::pi / 180;
    return AffineVector{frame.origin[0]+std::cos(p)*std::sin(y), frame.origin[1]-std::sin(p),
                        frame.origin[2]+std::cos(p)*std::cos(y)};
  };
  const auto angles = [](const RigMatrix &matrix) {
    const double degrees = 180.0 / std::numbers::pi;
    return AffineVector{std::atan2(double(matrix[8]), double(matrix[10]))*degrees,
                         std::atan2(-double(matrix[9]), std::hypot(double(matrix[8]),double(matrix[10])))*degrees,0};
  };
  const auto near = [](double a, double b) { return std::abs(a-b) < .001; };
  const auto solves = [&] (double yaw, double pitch, double want_left, double want_right, double want_pitch,
                           const J &ranges) {
    auto solved = authored;
    detail::evaluate_vrm1_look_at(graph, solved, avatar, ranges, target(yaw,pitch), {});
    const auto measured = [&](size_t eye) {
      return angles((AffineTransform(solved.world[eye]) * AffineTransform(authored.world[eye]).inverse()).float_matrix());
    };
    const auto l = measured(left), r = measured(right);
    return near(l[0], want_left) && near(r[0], want_right) &&
           near(l[1], want_pitch) && near(r[1], want_pitch);
  };
  check(solves(30,-15,60,40./3,-6,look) && solves(-30,10,-40./3,-60,12,look),
        "Left and right apply different inner and outer maps and choose the correct vertical map");
  auto zero = look;
  zero["rangeMapHorizontalOuter"] = {{"inputMaxValue",0},{"outputScale",-22}};
  check(solves(1,0,-22,20./45,0,zero) && solves(0,0,0,0,0,zero),
        "Zero input limits saturate nonzero angles and signed output inverts motion");

  const auto original_path = out / "original.dsculpt";
  doc.save_async(original_path).get();
  const auto baseline = doc.frame();
  const auto to_viewer = [](AffineVector p) { return ob::Vec3{float(p[0]),float(p[1]),float(p[2])}; };
  auto viewport = doc.copy_scene();
  const auto instance = detail::vrm1_spring_edit_instance(viewport, viewport.object(rig));
  viewport.group(instance).transform.position = {-.26f,-.21f,-.08f};
  viewport.save(out / "viewport.dsculpt");
  Document reopened;
  reopened.open(out / "viewport.dsculpt");
  check(reopened.wait_mesh(), "A cold Open restores the gaze test avatar");
  const auto rest_view = reopened.frame().surface;
  reopened.toggle_vrm_gaze(VrmGazeViewer::Desktop, {0,.12f,.85f});
  check(reopened.wait_mesh() && reopened.frame().state->error.empty() && reopened.frame().state->vrm_gaze,
        "The reopened avatar accepts the compositor viewer");
  const auto eye_point = [&](const MeshSnapshot &surface) {
    const auto at = std::ranges::find_if(surface.ranges, [left](const SurfaceRange &range) {
      return range.appearance && range.appearance->source_node == int(left);
    });
    if (at == surface.ranges.end()) throw std::runtime_error("Missing optical witness in the viewport");
    return surface.mesh.positions.at(surface.mesh.indices.at(at->first));
  };
  const auto before_eye = eye_point(*rest_view);
  const auto after_eye = eye_point(*reopened.frame().surface);
  check(length(after_eye - before_eye) > .005f, "The cold-open preview moves the visible original eye attachment");
  doc.toggle_vrm_gaze(VrmGazeViewer::Desktop, to_viewer(target(30,-15)));
  check(ready() && doc.frame().state->vrm_gaze && !doc.frame().surface->picking &&
        !doc.object_editable(rig) && !doc.undo(), "The shared worker publishes a read-only gaze preview");
  const auto left_view = doc.frame().surface;
  doc.update_vrm_gaze(VrmGazeViewer::Headset, to_viewer(target(-30,10)));
  check(doc.frame().surface == left_view, "The inactive frontend cannot move the gaze target");
  doc.update_vrm_gaze(VrmGazeViewer::Desktop, to_viewer(target(-30,10)));
  check(ready() && doc.frame().surface != left_view && doc.frame().surface->geometry_identity != left_view->geometry_identity,
        "Changing the viewer produces newly evaluated eye attachment geometry");
  doc.save_async(out / "viewer.dsculpt").get();
  check(bytes(original_path) == bytes(out / "viewer.dsculpt"), "Saving during gaze writes only the authored scene");
  doc.stop_vrm_gaze();
  check(ready() && !doc.frame().state->vrm_gaze && doc.object_editable(rig) &&
        doc.frame().surface->mesh.positions.size() == baseline.surface->mesh.positions.size(),
        "Closing gaze restores the authored view and editing");
  const auto positions_match = [](const auto &a, const auto &b) {
    return std::ranges::equal(a,b,[](Vec3 p, Vec3 q) { return p.x==q.x && p.y==q.y && p.z==q.z; });
  };
  check(positions_match(doc.frame().surface->mesh.positions, baseline.surface->mesh.positions),
        "Gaze cancellation restores the exact authored vertex positions");
  VrmXrInput xr(doc);
  xr.open_view(); xr.sector(2); xr.sector(0);
  check(ready() && doc.frame().state->vrm_gaze && doc.frame().state->vrm_gaze->viewer == VrmGazeViewer::Headset,
        "The XR menu starts gaze with a tracked viewer");
  xr.frame.head.position.x += .3f;
  const auto before_motion = doc.frame().state->vrm_gaze->target;
  xr.send();
  check(ready() && doc.frame().state->vrm_gaze->target.x > before_motion.x + .29f,
        "The controller workflow follows headset motion in scene space");
  doc.finish_spatial();
  check(ready() && !doc.frame().state->vrm_gaze, "Ending XR retires its gaze and restores authoring");

  look["type"] = "expression";
  look["rangeMapHorizontalOuter"] = {{"inputMaxValue",30},{"outputScale",.8}};
  look["rangeMapVerticalUp"] = {{"inputMaxValue",30},{"outputScale",.5}};
  auto &presets = avatar["expressions"]["preset"];
  presets["lookLeft"] = {{"morphTargetBinds", {{{"node",2},{"index",0},{"weight",.75}}}}};
  presets["lookUp"] = {{"morphTargetBinds", {{{"node",2},{"index",0},{"weight",.4}}}}};
  const auto expression_path = out / "expression.vrm";
  fixture.save(expression_path);
  Document expression;
  expression.import_asset(expression_path, settings);
  check(expression.wait_asset() && expression.wait_mesh() && expression.frame().state->error.empty(),
        "Import an avatar with real directional gaze expression binds");
  const auto expression_scene = expression.copy_scene();
  const auto expression_instance = detail::vrm1_spring_edit_instance(expression_scene, expression_scene.active());
  const auto expression_target = target(30,-15);
  const auto posed = detail::vrm1_gaze_preview(expression_scene, expression_instance,
      {float(expression_target[0]), float(expression_target[1]), float(expression_target[2])}, {});
  check(bool(posed), "Expression gaze draws from the authenticated source instance");
  const auto surface = std::ranges::find_if(posed->objects(), [](const SculptObject &object) {
    return object.appearance && object.appearance->source_node == 2;
  });
  check(surface != posed->objects().end() && surface->deformation && near(surface->deformation->morph_weights.at(0), .7),
        "Horizontal and vertical gaze expression weights compose on the original morph target");
  const auto unrelated = std::ranges::find_if(posed->objects(), [](const SculptObject &object) {
    return object.appearance && object.appearance->source_node == 1;
  });
  check(unrelated != posed->objects().end() && unrelated->deformation->morph_weights ==
        expression_scene.object(unrelated->id).deformation->morph_weights,
        "The gaze expression evaluator leaves unrelated morph weights alone");
  fitted_gaze_export(expression, avatar, out / "fitted-expression");

  look["type"] = "bone";
  look["rangeMapHorizontalOuter"]["outputScale"] = 60;
  const auto bind = fixture.values({1,0,0,0, 0,1,0,0, 0,0,1,0, 0,0,0,1,
                                    1,0,0,0, 0,1,0,0, 0,0,1,0, 0,0,0,1,
                                    1,0,0,0, 0,1,0,0, 0,0,1,0, 0,0,0,1}, 16, "MAT4");
  for (auto &source_skin : fixture.j.at("skins")) {
    source_skin["joints"] = {head, left, right};
    source_skin["inverseBindMatrices"] = bind;
  }
  const auto joint_index = fixture.j.at("meshes").at(0).at("primitives").at(0).at("attributes").at("JOINTS_0").get<size_t>();
  const auto joint_view = fixture.j.at("accessors").at(joint_index).at("bufferView").get<size_t>();
  const auto joint_start = fixture.j.at("bufferViews").at(joint_view).at("byteOffset").get<size_t>();
  fixture.bin.at(joint_start) = 1;
  fixture.bin.at(joint_start + 8) = 2;
  for (auto &source_node : fixture.j.at("nodes")) {
    if (!source_node.contains("extensions")) continue;
    source_node.at("extensions").erase("VRMC_node_constraint");
    if (source_node.at("extensions").empty()) source_node.erase("extensions");
  }
  auto &tags = fixture.j.at("extensionsUsed");
  tags.erase(std::ranges::find(tags,"VRMC_node_constraint"));
  const auto skin_path = out / "skinned.vrm";
  fixture.save(skin_path);
  Document skinned;
  skinned.import_asset(skin_path, settings);
  check(skinned.wait_asset() && skinned.wait_mesh() && skinned.frame().state->error.empty(),
        "Import a source mesh with vertices directly influenced by both eye bones");
  const auto canvas = skinned.frame().surface;
  skinned.toggle_vrm_gaze(VrmGazeViewer::Desktop, to_viewer(target(30,0)));
  const auto ready_skin = [&] { return skinned.wait_mesh() && skinned.frame().state->error.empty(); };
  check(ready_skin() && skinned.frame().state->vrm_gaze, "The gaze preview applies to the actual imported skin");
  const auto find_skin = [](const MeshSnapshot &snapshot) {
    const auto at = std::ranges::find_if(snapshot.ranges, [](const SurfaceRange &range) {
      return range.appearance && range.appearance->source_node == 1;
    });
    if (at == snapshot.ranges.end()) throw std::runtime_error("Missing weighted eye mesh range");
    const auto vertex = std::next(snapshot.mesh.indices.begin(), at->first);
    return snapshot.mesh.positions.at(*vertex);
  };
  check(length(find_skin(*canvas) - find_skin(*skinned.frame().surface)) > .01f,
        "The hardware skin path moves vertices carrying original eye influences");
  skinned.stop_vrm_gaze();
  check(ready_skin(), "Stop skin gaze before fitting the authoring rig");
  fitted_gaze_export(skinned, avatar, out / "fitted-bone");
}

void constraint_projection(const std::filesystem::path &input, const std::filesystem::path &out) {
  std::filesystem::create_directories(out);
  auto scene = Scene::load(input);
  const auto skin = std::ranges::find_if(scene.objects(), [](const SculptObject &o) {
    return o.appearance && o.deformation && o.deformation->skin;
  });
  const auto rigid = std::ranges::find_if(scene.objects(), [](const SculptObject &o) {
    return o.appearance && (!o.deformation || !o.deformation->skin);
  });
  check(skin != scene.objects().end() && rigid != scene.objects().end(),
        "Projection fixture has original skinned and rigid constraint owners");
  const auto skinned = skin->id, attached = rigid->id;
  // Keep the projection fixture's authored normals planar so it tests contact
  // with the driven surface independently of the portable MToon angle bound.
  const auto driver = std::ranges::find_if(skin->appearance->source_joint_nodes, [&](uint32_t node) {
    return skin->appearance->asset->nodes.at(node).name == "Actual roll constraint";
  });
  check(driver != skin->appearance->source_joint_nodes.end(), "The guide retains its original roll joint identity");
  auto skin_pose = *skin->deformation;
  const auto slot = uint32_t(driver - skin->appearance->source_joint_nodes.begin());
  for (auto &row : skin_pose.skin->vertices) row = {{slot, 1}};
  std::ranges::fill(skin_pose.morph_weights, 0.f);
  scene.set_deformation(skinned, std::move(skin_pose));
  auto rigid_pose = *rigid->deformation;
  std::ranges::fill(rigid_pose.morph_weights, 0.f);
  scene.set_deformation(attached, std::move(rigid_pose));
  scene.save(out / "projection-source.dsculpt");
  const auto view = detail::vrm1_constraint_preview(scene, {});
  check(bool(view), "The authored fixture evaluates driven source surfaces");

  const auto world_mesh = [](const Scene &owner, uint64_t id) {
    const auto &object = owner.object(id);
    auto mesh = detail::native_paint_pose(object);
    const auto frame = detail::placement_frame(owner, id);
    detail::place_mesh(mesh, frame, {});
    if (auto positions = detail::source_skin_world_positions(owner, object, AffineTransform{}))
      mesh.positions = std::move(*positions);
    return mesh;
  };
  const auto inset_triangle = [&](uint64_t id) {
    const auto displayed = world_mesh(*view, id);
    const SurfaceQuery authored(world_mesh(scene, id));
    double separation = 0;
    Mesh patch;
    for (size_t corner = 0; corner < displayed.indices.size(); corner += 3) {
      const auto a = displayed.positions.at(displayed.indices[corner]);
      const auto b = displayed.positions.at(displayed.indices[corner + 1]);
      const auto c = displayed.positions.at(displayed.indices[corner + 2]);
      for (const auto focus : {a,b,c}) {
        const auto centre = (a+b+c)*.18f + focus*.46f;
        const auto closest = authored.nearest_result(centre, {});
        if (!closest || closest->squared_distance <= separation) continue;
        separation = closest->squared_distance;
        patch.positions = {centre*.82f+a*.18f, centre*.82f+b*.18f, centre*.82f+c*.18f};
        patch.normals.assign(3, normalized(cross(b-a,c-a)));
      }
    }
    patch.uv = {{.13f,.13f},{.87f,.13f},{.13f,.87f}};
    patch.indices = {0,1,2};
    check(separation > .012*.012, "The chosen visible surface is separated from its authored pose");
    for (auto point : patch.positions) {
      const auto nearest = authored.nearest_result(point, {});
      check(nearest && nearest->squared_distance > .005*.005,
            "Every projected corner lies outside the authored surface search radius");
    }
    return patch;
  };

  const auto skin_patch = inset_triangle(skinned);
  const auto rigid_patch = inset_triangle(attached);
  const auto compare_source = [](const Scene &before, const Scene &after, uint64_t id) {
    const auto &source = before.object(id), &retained = after.object(id);
    return source.painted->encode() == retained.painted->encode() &&
        source.deformation == retained.deformation && source.appearance == retained.appearance &&
        source.material_bindings == retained.material_bindings &&
        before.world_matrix(id).matrix() == after.world_matrix(id).matrix();
  };

  for (const auto id : {skinned, attached}) {
    auto retopo = scene.snapshot();
    retopo.select(id);
    const auto &patch = id == skinned ? skin_patch : rigid_patch;
    Document doc;
    doc.replace(retopo);
    const auto before = doc.copy_scene();
    doc.retopology_distance(3);
    doc.begin_retopology();
    check(doc.wait_retopology() && doc.frame().state->retopology->source,
          "Retopology builds a guide from the evaluated pose");
    for (const auto point : patch.positions) {
      check(doc.begin_desktop(), "The native retopology point gesture opens");
      Brush brush;
      brush.from = brush.to = point + patch.normals.front()*.001f;
      brush.radius = .01f;
      doc.stamp_desktop(brush);
      doc.end_desktop();
      check(doc.wait_retopology() && doc.frame().state->retopology->error.empty(),
            "The GPU projects the point within the 3 mm guide radius");
    }
    doc.edit_retopology(RetopoAction::Face);
    check(doc.wait_retopology() && doc.frame().state->retopology->topology->faces().size() == 1,
          "The projected points make a native patch face");
    doc.end_retopology(true);
    const auto path = out / (id == skinned ? "retopo-skinned.dsculpt" : "retopo-rigid.dsculpt");
    doc.save_async(path).get();
    check(doc.wait_asset() && doc.wait_mesh() && doc.frame().state->error.empty(),
          "Apply and ordered Save finish GPU reprojection from the evaluated guide");
    const auto applied = doc.copy_scene();
    check(compare_source(before, applied, id) && !applied.object(id).visible &&
          applied.active().retopology && applied.active().retopology->source == id &&
          applied.active().painted && applied.active().material_bindings &&
          Scene::load(path).encode() == applied.encode(),
          "The static patch retains its material and original authored guide");
    const auto guide = SurfaceQuery(world_mesh(*view,id));
    for (auto p : applied.active().painted->mesh().positions)
      check(guide.nearest_result(p,{})->squared_distance < 1e-10,
            "Published corners lie on the evaluated guide surface");
    doc.begin_retopology();
    check(doc.wait_retopology() && doc.frame().state->retopology->error.empty(),
          "Reopening the patch uses the hidden constrained guide");
    const auto reopened = doc.frame().state->retopology->source;
    check(reopened && reopened->nearest_result(patch.positions.front(),{})->squared_distance < 1e-10,
          "The hidden guide keeps its evaluated pose in the second workspace");
    doc.end_retopology(false);
    check(doc.undo() && doc.copy_scene().encode() == before.encode(),
          "One Undo restores the original retopology scene");
  }

  const auto add_target = [](Scene &owner, const char *name, Mesh mesh, float offset) {
    for (size_t i = 0; i < mesh.positions.size(); ++i) mesh.positions[i] += mesh.normals[i]*offset;
    const auto id = owner.add(name, Volume{});
    auto &object = owner.object(id);
    object.mesh_active = true;
    object.painted = std::make_shared<PaintedMesh>(std::move(mesh), 64);
    return id;
  };
  const auto bake_settings = [] {
    ObjectBakeSettings settings;
    settings.front_mm = settings.back_mm = 3;
    settings.ao_samples = 0;
    settings.padding = 2;
    return settings;
  };
  for (const auto id : {attached, skinned}) {
    auto baking = scene.snapshot();
    baking.object(id).visible = false;
    const auto target = add_target(baking,"Constrained Bake receiver",id == attached ? rigid_patch : skin_patch,.001f);
    auto settings = bake_settings();
    settings.prepare_colors = true;
    const auto before = baking.encode();
    Document doc;
    doc.replace(baking);
    doc.bake_from_object(id,settings);
    const auto path = out / (id == attached ? "bake-rigid.dsculpt" : "bake-skinned.dsculpt");
    doc.save_async(path).get();
    check(doc.wait_asset() && doc.wait_mesh() && doc.frame().state->error.empty(),
          "GPU Bake projects onto the posed hidden donor inside the narrow ray bounds");
    const auto baked = doc.copy_scene();
    const auto &surface = baked.object(target);
    check(surface.painted->baked() && surface.bake_recipe && surface.bake_recipe->source.object == id &&
          compare_source(baking,baked,id) && Scene::load(path).encode() == baked.encode(),
          "Bake keeps the original source and saves a re-usable authored recipe");
    check(doc.undo() && doc.copy_scene().encode() == before,"Bake is one reversible publication");
  }

  for (const auto id : {attached, skinned}) {
    auto recipient = scene.snapshot();
    const auto donor = add_target(recipient,"Constraint-aligned Bake donor",world_mesh(*view,id),.001f);
    recipient.select(id);
    auto settings = bake_settings();
    settings.prepare_colors = true;
    settings.corresponding_topology = true;
    const auto result = bake_object(recipient,donor,settings);
    const auto &target = recipient.object(id);
    check(result.projected > 0 && target.painted->baked() && target.bake_recipe &&
          target.deformation == scene.object(id).deformation &&
          recipient.world_matrix(id).matrix() == scene.world_matrix(id).matrix(),
          "Matching-topology Bake resolves the displayed recipient and keeps authored rig and placement");
    recipient.save(out / (id == attached ? "receiver-rigid.dsculpt" : "receiver-skinned.dsculpt"));
  }

  // Use the entire rigid mesh as the explicit cage. Ordered original corner
  // identities are preserved on the parallel test donor and recipient.
  auto caged = scene.snapshot();
  caged.object(attached).visible = false;
  auto projected = world_mesh(*view, attached);
  projected.normals.assign(projected.positions.size(),rigid_patch.normals.front());
  const auto donor = add_target(caged,"Between target and constrained cage",projected,-.001f);
  const auto target = add_target(caged,"Caged constraint receiver",projected,-.002f);
  auto settings = bake_settings();
  settings.cage_object = attached;
  const auto before_cancel = caged.encode();
  bool cancelled = false, rejected = false;
  try {
    bake_object(caged,donor,settings,[&] { return cancelled; },[&](float progress) { cancelled = progress > .5f; });
  } catch (const std::runtime_error &) {
    rejected = cancelled;
  }
  check(rejected && before_cancel == caged.encode(),
        "Cancellation during constrained cage Bake keeps all authored objects and fields exact");
  const auto report = bake_object(caged,donor,settings);
  check(report.projected > 0 && caged.object(target).bake_recipe->cage->object == attached &&
        compare_source(scene,caged,attached),
        "The hidden constrained cage projects its evaluated vertices and retains original identity");
  caged.save(out / "caged.dsculpt");
}
void spatial_bone_accessory(const std::filesystem::path &out, const Scene &original,
                            const std::filesystem::path &source, uint64_t accessory) {
  using namespace dome;
  check(spatial_action(avatar_attachment_page, 2) == SpatialCommand::AttachPreviousBone &&
        spatial_action(avatar_attachment_page, 8) == SpatialCommand::AttachBoneCancel &&
        spatial_action(avatar_attachment_page, 10) == SpatialCommand::AttachBoneApply &&
        !spatial_action(spatial_page_count, 0), "Attachment owns distinct commands and keeps the radial page boundary");
  ImportAuthoringOptions options;
  options.paint_resolution = 64;
  auto second = prepare_authoring_import(original, source, options);
  auto &scene = second.scene;
  const auto rig = second.objects.front();
  const auto identity = detail::source_rig_instance(scene, scene.object(rig));
  if (!identity) throw std::runtime_error("Missing second imported rig identity");
  scene.group(identity->source_instance).name = "Second imported avatar";
  scene.group(identity->source_instance).transform.position.x = .22f;
  scene.select(accessory);

  Document doc;
  doc.replace(scene);
  doc.begin_spatial();
  doc.save_async(out / "xr-before-attach.dsculpt").get();
  const auto before = scene.encode();
  SpatialFrame frame;
  frame.focused = frame.head_valid = true;
  frame.head.position = {0, 1.6f, 0};
  for (size_t i = 0; i < 2; ++i) {
    auto &hand = frame.hands[i];
    hand.tracked.valid = hand.tracked.aimValid = true;
    hand.tracked.grip.position = hand.tracked.aim.position = {i ? 0.f : -.3f, 1.48f, -.52f};
  }
  auto submit = [&] {
    ++frame.sequence;
    frame.time += .02;
    doc.submit(frame);
    if (!doc.wait_input()) throw std::runtime_error("Controller attachment input did not drain");
  };
  auto click = [&](int sector, float trigger = 0) {
    auto &hand = frame.hands[1];
    const auto angle = float(sector) * 3.14159265358979323846f / 6;
    hand.x = sector < 0 ? 0 : std::cos(angle);
    hand.y = sector < 0 ? 0 : std::sin(angle);
    hand.joystick = false;
    hand.tracked.trigger = 0;
    submit();
    hand.joystick = true;
    hand.tracked.trigger = trigger;
    submit();
    hand.joystick = false;
    hand.x = hand.y = 0;
    submit();
  };
  auto open = [&] {
    click(-1);
    click(8);
    click(10);
    click(5);
    if (doc.frame().state->menu_page != 11 || !doc.frame().state->menu_enabled[0])
      throw std::runtime_error("The VR Rig page did not expose attachment for the selected accessory");
    click(0);
    const auto state = doc.frame().state;
    if (!state->avatar_attachment || state->menu_page != avatar_attachment_page || state->menu_index != 8 ||
        state->avatar_attachment->owner != 2 || state->avatar_attachment->rigs->size() != 2)
      throw std::runtime_error("The controller did not open its owned two-avatar picker");
  };
  submit();
  open();
  click(1);
  click(3);
  auto state = doc.frame().state;
  check(state->avatar_attachment && state->avatar_attachment->avatar == 1 && state->avatar_attachment->bone == 1 &&
        state->avatar_attachment->rigs->at(1).object == rig && doc.copy_scene().encode() == before,
        "Controller cycles exact avatar instances and joints without editing the scene");
  frame.hands[0].undo = true;
  frame.hands[0].joystick = true;
  submit();
  frame.hands[0].joystick = false;
  check(doc.frame().state->avatar_attachment->bone == 1 && doc.copy_scene().encode() == before,
        "The other controller cannot change the picker or trigger document history");
  click(8, .9f);
  check(!doc.frame().state->avatar_attachment && !doc.frame().state->menu &&
        !doc.frame().state->native_pending && doc.copy_scene().encode() == before,
        "Explicit Cancel and a carried trigger leave attachment and paint unchanged");
  frame.hands[0].undo = false;
  frame.hands[1].tracked.trigger = 0;

  open();
  frame.hands[1].tracked.valid = false;
  submit();
  check(!doc.frame().state->avatar_attachment && doc.copy_scene().encode() == before,
        "Loss of the owning controller retires its uncommitted choice");
  frame.hands[1].tracked.valid = true;
  open();
  frame.focused = false;
  submit();
  check(!doc.frame().state->avatar_attachment && doc.copy_scene().encode() == before,
        "OpenXR focus loss cancels the picker without queuing attachment work");
  frame.focused = true;
  open();
  doc.select_object(rig);
  check(!doc.frame().state->avatar_attachment && !doc.frame().state->menu,
        "A different selected object retires stale attachment authority");
  doc.select_object(accessory);

  open();
  click(1);
  click(3);
  click(10, .9f);
  const auto saved = out / "xr-attached.dsculpt";
  doc.save_async(saved).get();
  auto expected = scene.snapshot();
  detail::attach_source_accessory(expected, accessory, rig, 1, {});
  check(doc.wait_asset() && !doc.frame().state->avatar_attachment && doc.frame().state->error.empty() &&
        !doc.frame().state->native_pending && doc.copy_scene().encode() == expected.encode() &&
        Scene::load(saved).encode() == expected.encode(),
        "Controller Apply and ordered Save match the shared worker without a carried paint press");
  const auto target = out / "xr-attachment-editable.vrm";
  doc.export_asset(target, AssetExportFormat::EditableAvatar512).get();
  auto ids = second.objects;
  ids.push_back(accessory);
  const auto native = extract_native_authoring(bytes(target));
  check(native && native->encode() == detail::emission_export_subset(expected, ids).encode(),
        "Export from the newly attached selection includes the chosen avatar instance only");
  check(doc.undo() && doc.copy_scene().encode() == before && doc.redo() &&
        doc.copy_scene().encode() == expected.encode(), "Controller attachment publishes one complete Undo and Redo");
  doc.finish_spatial();
}

void shape_texture_accessory(const std::filesystem::path &out, dome::Scene scene,
                             uint64_t accessory, uint64_t rig, uint32_t head) {
  using namespace dome;
  check(edit_texture_set(scene, accessory, 1, [](PaintedMesh &paint, Material &) {
    BakedTextures baked;
    const auto size = paint.resolution();
    const auto map = [size](std::array<uint8_t, 4> color) {
      Image image{size, size, std::vector<uint8_t>(size_t(size) * size * 4)};
      for (size_t p = 0; p < image.rgba.size(); p += 4)
        std::copy(color.begin(), color.end(), image.rgba.begin() + p);
      return image;
    };
    baked.maps.color = map({64, 96, 128, 255});
    baked.maps.metal_rough = map({255, 128, 0, 255});
    baked.maps.emission = map({0, 0, 0, 255});
    baked.maps.normal = map({149, 132, 252, 255});
    baked.coverage.assign(size_t(size) * size, 255);
    paint.install_bake(std::move(baked));
    Brush brush;
    brush.from = brush.to = {-.045f, .04f, 0};
    brush.normal = {0, 0, 1};
    brush.radius = .05f;
    PaintSettings ink;
    ink.color = {.8f, .4f, .2f, 1};
    ink.front_only = false;
    paint.begin_stroke();
    paint.stamp(brush, ink);
    return paint.end_stroke();
  }), "The secondary shape field has its own normal Bake and writable paint");
  Scene initial = scene.snapshot();
  auto paint_exact = [&](const Scene &after) {
    for (TextureSetId set : {0u, 1u}) {
      const auto before = texture_set_view(initial.object(accessory), set);
      const auto current = texture_set_view(after.object(accessory), set);
      if (before.domain != current.domain || before.painted->mesh_owner() != current.painted->mesh_owner() ||
          before.painted->baked() != current.painted->baked() ||
          before.painted->active_layer() != current.painted->active_layer())
        return false;
      const auto same_layer = [](const PaintLayer &a, const PaintLayer &b) {
        return a.id == b.id && a.name == b.name && a.visible == b.visible && a.opacity == b.opacity &&
               a.tiles == b.tiles && a.pbr_tiles == b.pbr_tiles && a.emission_tiles == b.emission_tiles;
      };
      if (!std::ranges::equal(before.painted->layers(), current.painted->layers(), same_layer))
        return false;
    }
    return true;
  };

  Document doc;
  auto settle = [&] {
    if (!doc.wait_native_stroke() || !doc.wait_asset() || !doc.wait_mesh() || !doc.frame().state->error.empty())
      throw std::runtime_error("Texture-set shapekey did not settle: " + doc.frame().state->error);
  };
  doc.replace(scene);
  settle();
  doc.save_async(out / "shape-before.dsculpt").get();
  doc.author_shape({}, doc.draft_scene().source);
  doc.save_async(out / "shape-created.dsculpt").get();
  settle();
  const auto before = doc.copy_scene().encode();
  auto old_archive = before;
  for (auto &object : old_archive.at("objects")) object.erase("rig_source");
  check(before.at("polygon_sources").at("version") == 8 && Scene::decode(old_archive).encode() == before,
        "Legacy texture-only history without nullable live rig fields reopens and normalizes on Save");
  old_archive.at("objects").at(0)["rig_source"] = nullptr;
  bool incomplete = false;
  try { (void)Scene::decode(old_archive); } catch (const std::invalid_argument &) { incomplete = true; }
  check(incomplete, "Partial rig-field omission is refused in the Scene40 archive");
  doc.configure_shape_sculpt(true);
  settle();
  const auto world = scene.world_matrix(accessory);
  const auto point = world.point({-.09, .09, .75});
  NativeStrokeSample ray;
  ray.origin = {float(point[0]), float(point[1]), float(point[2])};
  ray.direction = {0, 0, -1};
  ray.brush.radius = .06f;
  check(doc.begin_native_stroke() && doc.sample_native_stroke(ray),
        "Desktop shapekey sculpt admits a ray on the inactive secondary paint field");
  const auto preview_deadline = std::chrono::steady_clock::now() + std::chrono::seconds(10);
  while (doc.frame().state->native_samples == 0 && doc.frame().state->error.empty() &&
         std::chrono::steady_clock::now() < preview_deadline) {
    std::this_thread::sleep_for(std::chrono::milliseconds(40));
    if (!doc.sample_native_stroke(ray)) break;
  }
  check(doc.frame().state->native_samples > 0 && doc.wait_mesh() &&
        doc.frame().surface->native_samples > 0 && doc.copy_scene().encode() == before,
        "Live partitioned preview rebuilds the material-aware query without publishing the draft into history");
  doc.end_native_stroke();
  doc.save_async(out / "shape-sculpted.dsculpt").get();
  settle();
  const auto accepted = doc.copy_scene();
  const auto &delta = accepted.object(accessory).deformation->morphs->targets.at(0).delta;
  check(delta.at(3).z > .002f && delta.at(0).z == 0 && paint_exact(accepted) &&
        accepted.object(accessory).deformation->morph_weights.empty(),
        "A ray on the inactive material shapes its actual corner with exact native paint and saved weights");
  check(Scene::load(out / "shape-sculpted.dsculpt").encode() == accepted.encode() &&
        doc.undo() && doc.copy_scene().encode() == before && doc.redo() && doc.copy_scene().encode() == accepted.encode(),
        "Ordered Save, reopen, Undo and Redo preserve the whole partitioned sculpt transaction");
  settle();
  check(doc.begin_native_stroke() && doc.sample_native_stroke(ray), "The accepted texture-set shape can be edited again");
  doc.end_native_stroke(false);
  settle();
  check(doc.copy_scene().encode() == accepted.encode(), "Cancelled sculpt preserves the exact accessory project");

  doc.configure(Tool::Clay, .07f);
  SpatialFrame input;
  input.focused = input.head_valid = true;
  input.head.position = {0, 1.6f, 0};
  auto &hand = input.hands[1].tracked;
  hand.valid = hand.aimValid = true;
  const auto submit = [&](float pressure) {
    const auto canvas = doc.frame().state->canvas;
    hand.grip.position = hand.aim.position = ob::transform(canvas, {ray.origin.x, ray.origin.y, ray.origin.z});
    hand.grip.orientation = hand.aim.orientation = canvas.orientation;
    hand.trigger = pressure;
    ++input.sequence;
    input.time += .05;
    doc.submit(input);
    if (!doc.wait_input()) throw std::runtime_error("Texture-set shape controller did not settle");
  };
  submit(0);
  submit(.85f);
  submit(0);
  settle();
  const auto controller = doc.copy_scene();
  check(controller.object(accessory).deformation->morphs->targets[0].delta[3].z > delta[3].z && paint_exact(controller),
        "Controller pressure sculpts the same mesh across paint partitions");
  submit(.8f);
  input.focused = false;
  submit(.8f);
  settle();
  check(doc.copy_scene().encode() == controller.encode(), "XR focus loss rolls back the entire active shape gesture");
  doc.configure_shape_sculpt(false);
  settle();

  auto current = controller.snapshot();
  RigEdit pose;
  pose.joint = JointAdjustment{head, {0, 4, 8}, {}};
  edit_rig(current, rig, pose);
  RigEdit slider;
  slider.morph = MorphWeightEdit{0, .75f};
  edit_rig(current, accessory, slider);
  const auto &object = current.object(accessory);
  const auto &rest = object.painted->mesh();
  const auto &morphs = *object.deformation->morphs;
  const auto shaped = morphs.evaluate(rest, std::array{1.f});
  const auto tangents = tangent_corners(shaped);
  const auto rest_tangents = tangent_corners(rest);
  check(length(shaped.normals[3] - rest.normals[3]) > .001f &&
        std::abs(tangents[5][2] - rest_tangents[5][2]) > .001f,
        "The sculpt fixture exercises changed native normals and baked-normal tangents");
  check(current.world_matrix(accessory).matrix() != world.matrix() && paint_exact(current),
        "The reshaped accessory still follows the original joint with exact paint and Bake");
  auto mirrored = current.snapshot();
  ShapeKeyEdit mirror;
  mirror.action = ShapeKeyAction::Mirror;
  mirror.mirror_frames = ShapeKeyMirrorFrames::VertexPositions;
  const auto reflected = author_shapekey(mirrored, accessory, mirror);
  check(reflected.changed && reflected.target == 1 && paint_exact(mirrored) &&
        mirrored.object(accessory).deformation->morphs->targets[1].delta[2].z == morphs.targets[0].delta[3].z,
        "Mirroring the sculpted target preserves both paint fields and creates its real geometric counterpart");
  doc.replace(current);
  settle();
  doc.save_async(out / "shape-ready-to-export.dsculpt").get();
  for (const auto format : {AssetExportFormat::Avatar, AssetExportFormat::EditableAvatar512}) {
    const bool editable = format == AssetExportFormat::EditableAvatar512;
    const auto path = out / (editable ? "shape-accessory-editable.vrm" : "shape-accessory.vrm");
    doc.export_asset(path, format).get();
    const auto payload = json(path);
    const auto bone = payload.at("extensions").at("VRMC_vrm").at("humanoid").at("humanBones").at("head").at("node").get<size_t>();
    cgltf_options options{};
    cgltf_data *raw = nullptr;
    check(cgltf_parse_file(&options, path.c_str(), &raw) == cgltf_result_success,
          "The independent reader opens the authored morph in exported VRM1");
    const auto reader = std::unique_ptr<cgltf_data, decltype(&cgltf_free)>(raw, cgltf_free);
    check(cgltf_load_buffers(&options, raw, path.c_str()) == cgltf_result_success && cgltf_validate(raw) == cgltf_result_success,
          "The authored VRM morph frames and material resources pass independent glTF validation");
    const auto *leaf = std::find_if(raw->nodes, raw->nodes + raw->nodes_count, [](const auto &node) {
      return node.mesh && node.name && std::string_view(node.name) == "Native head light";
    });
    bool attached = false;
    if (leaf != raw->nodes + raw->nodes_count)
      for (auto parent = leaf->parent; parent; parent = parent->parent) attached |= parent == raw->nodes + bone;
    check(attached && !leaf->skin &&
          leaf->mesh->primitives_count == 2 && leaf->mesh->weights_count == 1 && leaf->mesh->weights[0] == .75f,
          "One unskinned shape mesh with both fields and the saved weight remains attached to the real bone");
    auto attribute = [](const cgltf_morph_target &target, cgltf_attribute_type type) {
      const auto it = std::find_if(target.attributes, target.attributes + target.attributes_count,
                                   [=](const auto &value) { return value.type == type; });
      if (it == target.attributes + target.attributes_count) throw std::runtime_error("Missing authored morph attribute");
      return it->data;
    };
    auto vector = [](const cgltf_accessor *accessor, size_t vertex) -> Vec3 {
      std::array<float, 4> values{};
      if (!accessor || !cgltf_accessor_read_float(accessor, vertex, values.data(), values.size()))
        throw std::runtime_error("Unable to independently read morph vertex accessor");
      return {values[0], values[1], values[2]};
    };
    for (size_t part = 0; part < 2; ++part) {
      const auto &primitive = leaf->mesh->primitives[part];
      if (primitive.indices->count != 3 || primitive.targets_count != 1) throw std::runtime_error("Wrong shape material partition");
      const auto &target = primitive.targets[0];
      for (size_t c = 0; c < 3; ++c) {
        const auto corner = part * 3 + c;
        const auto original = rest.indices[corner];
        const auto vertex = cgltf_accessor_read_index(primitive.indices, c);
        const auto position = vector(cgltf_find_accessor(&primitive, cgltf_attribute_type_position, 0), vertex) +
            vector(attribute(target, cgltf_attribute_type_position), vertex);
        const auto normal = vector(cgltf_find_accessor(&primitive, cgltf_attribute_type_normal, 0), vertex) +
            vector(attribute(target, cgltf_attribute_type_normal), vertex);
        check(length(position - shaped.positions[original]) < 1e-6f && length(normal - shaped.normals[original]) < 1e-6f,
              "Portable position and derived normal match the exact native weight-one corner");
        if (part == 1) {
          const auto tangent = vector(cgltf_find_accessor(&primitive, cgltf_attribute_type_tangent, 0), vertex) +
              vector(attribute(target, cgltf_attribute_type_tangent), vertex);
          const auto &value = tangents[corner];
          check(length(tangent - Vec3{value[0], value[1], value[2]}) < 1e-6f,
                "Normal-mapped corner preserves the native morph tangent in the actual exported buffer");
        }
      }
    }
    const auto restored = editable ? extract_native_authoring(bytes(path)) : extract_native_emission(bytes(path));
    check(restored && restored->encode() == current.encode(), "The portable result restores the exact attached native shape, field layers and original avatar");
  }
}

void surface_heat_texture_accessory(const std::filesystem::path &out, Scene scene, uint64_t accessory, uint64_t rig) {
  for (TextureSetId set : {0u, 1u}) {
    check(edit_texture_set(scene, accessory, set, [set](PaintedMesh &paint, Material &) {
      paint.add_layer(set ? "Secondary finish" : "Primary finish");
      const auto &mesh = paint.mesh();
      const auto first = set * 3;
      Brush brush;
      brush.from = brush.to = (mesh.positions[mesh.indices[first]] +
          mesh.positions[mesh.indices[first + 1]] + mesh.positions[mesh.indices[first + 2]]) / 3.f;
      brush.normal = {0, 0, 1};
      brush.radius = .035f;
      brush.strength = .8f;
      PaintSettings ink;
      ink.color = set ? std::array{.21f, .6f, .9f, .8f} : std::array{.8f, .22f, .36f, .75f};
      paint.begin_stroke();
      paint.stamp(brush, ink);
      return paint.end_stroke();
    }), "Each material partition receives an actual editable paint layer");
  }
  const auto donor = scene.add("Hidden Surface Heat bake donor", Volume{});
  auto &source = scene.object(donor);
  source.visible = false;
  source.locked = true;
  source.mesh_active = true;
  source.transform = scene.object(accessory).transform;
  source.material.emissive = {3.f, .7f, .25f};
  auto donor_mesh = scene.object(accessory).painted->mesh();
  for (auto &p : donor_mesh.positions) p.z += .007f;
  for (auto &n : donor_mesh.normals) n = normalized(Vec3{.15f, .2f, 1.f});
  source.painted = std::make_shared<PaintedMesh>(std::move(donor_mesh), 64);
  scene.select(accessory);
  select_texture_set(scene, accessory, 1);

  Document doc;
  auto settled = [&] {
    if (!doc.wait_asset() || !doc.wait_mesh() || !doc.frame().state->error.empty())
      throw std::runtime_error("Surface Heat workflow did not settle: " + doc.frame().state->error);
  };
  doc.replace(scene);
  settled();
  detail::NativeSurfaceHeatOptions bounds;
  const auto input_budget = bounds.maximum_total - bounds.maximum_workspace;
  const auto unbaked = detail::native_weight_retention(scene, input_budget);
  ObjectBakeSettings bake;
  bake.ao_samples = 2;
  bake.allow_backfaces = true;
  bake.corresponding_topology = true;
  doc.bake_from_object(donor, bake);
  settled();
  scene = doc.copy_scene();
  select_texture_set(scene, accessory, 0);
  doc.replace(scene);
  settled();
  const auto before = scene.encode();
  const auto collection = scene.object(accessory).texture_sets;
  const auto field = texture_set_view(scene.object(accessory), 1);
  check(field.bake_recipe && field.painted->has_paint_data() && field.painted->baked() &&
        field.painted->baked()->emission_field && !field.painted->baked()->maps.normal.rgba.empty(),
        "Surface Heat input has a real non-primary layered normal and physical emission Bake");
  doc.save_async(out / "heat-before.dsculpt").get();

  const std::array selected{accessory};
  const auto retained = detail::native_weight_retention(scene, input_budget);
  check(retained.bytes >= unbaked.bytes + field.painted->baked()->emission_field->storage_bytes() +
        field.painted->baked()->maps.normal.rgba.size(),
        "Native owning admission includes the secondary FLOAT field");
  auto limited = bounds;
  limited.maximum_total = limited.maximum_workspace + retained.bytes - 1;
  bool refused = false;
  try { detail::capture_native_surface_heat(scene, selected, rig, limited); }
  catch (const std::length_error &) { refused = true; }
  check(refused && scene.encode() == before, "One byte below the retained budget refuses before staging");

  const auto request = detail::capture_native_surface_heat(scene, selected, rig, bounds);
  auto stale = scene.snapshot();
  edit_texture_set(stale, accessory, 1, [](PaintedMesh &paint, Material &) {
    paint.layer_properties("Secondary finish", true, .5f);
    return true;
  });
  check(!request.matches(stale), "The captured lease detects edits to an inactive paint owner");
  auto prepared = detail::prepare_native_surface_heat(request);
  const auto stale_before = stale.encode();
  refused = false;
  try { detail::adopt_native_surface_heat(stale, request, std::move(prepared)); }
  catch (const std::runtime_error &) { refused = true; }
  check(refused && stale.encode() == stale_before, "A stale worker cannot overwrite a newer texture-set edit");
  auto cancelled = scene;
  refused = false;
  try { detail::adopt_native_surface_heat(cancelled, request, std::move(prepared), [] { return true; }); }
  catch (const std::runtime_error &) { refused = true; }
  check(refused && cancelled.encode() == before, "Cancellation during linked bind publication preserves the whole project");

  SkinAuthoringOptions options;
  options.reference = rig;
  options.mode = SkinAuthoringMode::SurfaceHeat;
  {
    auto accessory_first = scene.snapshot();
    auto reference = *accessory_first.object(rig).deformation;
    reference.skin.reset();
    accessory_first.set_deformation(rig, std::move(reference));
    auto reference_first = accessory_first.snapshot();
    const std::array first{accessory, rig};
    const std::array second{rig, accessory};
    check(author_surface_heat_skin(accessory_first, first, options, {}) &&
          author_surface_heat_skin(reference_first, second, options, {}) &&
          accessory_first.object(rig).deformation->skin &&
          accessory_first.object(accessory).deformation->source_skin_joints == scene.object(rig).appearance->source_joint_nodes &&
          accessory_first.encode() == reference_first.encode(),
          "One Surface Heat bind can create the VRM reference skin and its native link in either selection order");
  }
  doc.bind_skin(options, doc.draft_scene().source);
  auto saved = out / "heat-bound.dsculpt";
  doc.save_async(saved).get();
  settled();
  const auto bound = doc.copy_scene();
  const auto &current = bound.object(accessory);
  const auto &native = *current.deformation;
  const auto other = texture_set_view(current, 1);
  check(native.skin && native.source_skin_joints == scene.object(rig).appearance->source_joint_nodes &&
        native.morphs->encode() == scene.object(accessory).deformation->morphs->encode() &&
        current.texture_sets == collection && other.painted == field.painted &&
        other.painted->baked() == field.painted->baked() && other.bake_recipe == field.bake_recipe,
        "Surface Heat publishes one skin link while preserving the complete paint and morph owners");
  check(Scene::load(saved).encode() == bound.encode() && doc.undo() && doc.copy_scene().encode() == before &&
        doc.redo() && doc.copy_scene().encode() == bound.encode(),
        "Ordered Save and UndoRedo preserve both texture-set and surface-weight authority");
  settled();
  const auto portable = out / "heat-bound-editable.vrm";
  doc.export_asset(portable, AssetExportFormat::EditableAvatar512).get();
  auto replay = extract_native_authoring(bytes(portable));
  check(replay && replay->active().id == accessory &&
        replay->active().deformation->encode(replay->active().painted->mesh()) == native.encode(current.painted->mesh()) &&
        texture_set_view(replay->active(), 1).painted->baked()->emission_field->encode() ==
          field.painted->baked()->emission_field->encode(),
        "Editable VRM retains the solved weights and physical emission Bake");

  const auto &first_row = native.skin->vertices.front();
  uint32_t unused_joint = 0;
  while (std::ranges::any_of(first_row,[&](const auto &influence){return influence.joint == unused_joint;}))
    ++unused_joint;
  WeightToolSettings weight_tool;
  weight_tool.enabled = true;
  weight_tool.linked = false;
  doc.weight_settings(weight_tool, unused_joint);
  settled();
  check(doc.begin_desktop(), "The baked and Surface Heat-bound accessory admits an isolated weight brush");
  const auto vertex = native.preview(current.painted->mesh()).positions.front();
  const auto p = bound.world_matrix(accessory).point({vertex.x,vertex.y,vertex.z});
  Brush stamp;
  stamp.from = stamp.to = {float(p[0]),float(p[1]),float(p[2])};
  stamp.radius = .04f;
  doc.stamp_desktop(stamp);
  doc.end_desktop();
  settled();
  const auto edited = doc.copy_scene();
  const auto edited_field = texture_set_view(edited.object(accessory), 1);
  check(edited.object(accessory).deformation->skin->vertices.front() != first_row &&
        edited_field.painted == field.painted && edited_field.bake_recipe == field.bake_recipe &&
        edited.object(rig).deformation == bound.object(rig).deformation,
        "A baked multi-material accessory retains its editable layers and exact Bake while its isolated weights change");
  const auto weighted_portable = out / "heat-weight-painted-editable.vrm";
  doc.export_asset(weighted_portable, AssetExportFormat::EditableAvatar512).get();
  auto weighted_replay = extract_native_authoring(bytes(weighted_portable));
  check(weighted_replay && weighted_replay->active().deformation->skin->vertices ==
          edited.object(accessory).deformation->skin->vertices &&
        texture_set_view(weighted_replay->active(), 1).painted->baked()->emission_field->encode() ==
          field.painted->baked()->emission_field->encode(),
        "Editable VRM replays the painted weights and baked FLOAT emission together");
}

std::filesystem::path linked_skin_fixture(const std::filesystem::path &out) {
  auto fixture = metadata_source();
  auto &used = fixture.j["extensionsUsed"].get_ref<J::array_t &>();
  for (const auto *extension : {"VRMC_springBone", "VRMC_node_constraint"}) std::erase(used, J(extension));
  fixture.j["extensions"].erase("VRMC_springBone");
  for (auto &node : fixture.j["nodes"]) node.erase("extensions");
  const auto &roles = fixture.j["extensions"]["VRMC_vrm"]["humanoid"]["humanBones"];
  const auto hips = roles.at("hips").at("node");
  auto &primitive = fixture.j["meshes"][0]["primitives"][0]["attributes"];
  const auto joint_view = fixture.j["accessors"][primitive.at("JOINTS_0").get<size_t>()]["bufferView"].get<size_t>();
  const auto offset = fixture.j["bufferViews"][joint_view]["byteOffset"].get<size_t>();
  for (size_t v = 0; v < 4; ++v) fixture.bin[offset + v * 8 + 2] = 1;
  primitive["WEIGHTS_0"] = fixture.values({.75f,.25f,0,0, .60f,.40f,0,0, .35f,.65f,0,0, .8f,.2f,0,0}, 4, "VEC4");
  for (auto &skin : fixture.j["skins"])
    skin["joints"][1] = hips;
  const auto source_path = out / "skinned-source.vrm";
  fixture.save(source_path);
  return source_path;
}

void linked_material_repack(const std::filesystem::path &out) {
  std::filesystem::create_directories(out);
  Scene scene;
  const auto id=scene.active().id;
  scene.active().name="Repacked native collar";
  Mesh rest;
  rest.positions={{.24f,.13f,.043f},{.66f,.13f,.043f},{.66f,.46f,.043f},{.24f,.46f,.043f},
                  {.24f,.13f,.055f},{.66f,.13f,.055f},{.66f,.46f,.055f}};
  rest.normals.assign(7,{0,0,1});
  rest.uv={{.12f,.12f},{.88f,.12f},{.88f,.88f},{.12f,.88f},{.12f,.12f},{.88f,.12f},{.88f,.88f}};
  rest.indices={0,1,2,0,2,3,4,5,6};
  std::array<TextureSetInitialField,2> fields;
  for(auto &field:fields)field.resolution=64;
  fields[1].material.name="Collar trim";
  initialize_texture_sets(scene,id,rest,fields,std::array<TextureSetId,3>{0,0,1});
  check(edit_texture_set(scene,id,1,[](PaintedMesh &paint,Material &){
    paint.add_layer("Original ink");
    PaintSettings ink;ink.front_only=false;ink.color={.05f,.7f,.3f,1};
    Brush brush;brush.from=brush.to={.52f,.22f,.055f};brush.normal={0,0,1};
    brush.radius=.09f;brush.strength=1;
    paint.begin_stroke();paint.stamp(brush,ink);
    return paint.end_stroke();
  }),"The retained material starts with actual editable paint");
  DeformationState shape(rest);
  shape.morphs=MorphSet(rest);
  auto target=rest.positions;target[2].z+=.035f;
  shape.morphs->set_target(rest,"Flare",target);
  shape.morph_weights={.45f};
  scene.set_deformation(id,std::move(shape));
  ImportAuthoringOptions options;options.paint_resolution=64;
  auto imported=prepare_authoring_import(scene,linked_skin_fixture(out),options);
  scene=std::move(imported.scene);scene.select(id);
  const auto rig=imported.objects.front();
  const auto head=scene.object(rig).deformation->humanoid->joints.at("head");
  SkinAuthoringOptions bind;bind.mode=SkinAuthoringMode::Transfer;bind.reference=rig;bind.transfer_distance=2;
  check(author_skin(scene,id,bind),"The material model binds to the imported original joints");
  RigEdit pose;pose.joint=JointAdjustment{head,{5,12,9},{.006f,.004f,.01f}};
  edit_rig(scene,rig,pose);
  const auto before=scene.encode();
  const auto old=scene.active().deformation;
  const auto link=detail::source_skin_link(scene.group_path(scene.active().group),*old);
  const auto world=scene.world_matrix(id);
  const auto old_preview=old->preview(rest);
  auto stale=scene.snapshot();
  auto unsynchronised=*old;
  if(unsynchronised.pose.empty())
    for(const auto &bone:unsynchronised.skeleton->bones)unsynchronised.pose.push_back(bone.rest);
  unsynchronised.pose[head].translation.x+=.1f;
  unsynchronised.pose[head].full_local_matrix.reset();
  stale.set_deformation(id,std::move(unsynchronised));
  const auto before_refusal=stale.encode();
  bool refused=false;
  try { assign_texture_set_faces(stale,id,1,std::array<uint64_t,1>{1}); }
  catch(const std::invalid_argument &e){refused=std::string_view(e.what()).find("linked original skin")!=std::string_view::npos;}
  check(refused&&stale.encode()==before_refusal,"An unsynchronised rig refuses the repack before changing any project state");
  Document document;
  const auto settle=[&]{
    if(!document.wait_asset()||!document.wait_mesh()||!document.frame().state->error.empty())
      throw std::runtime_error("Linked material repack did not settle: "+document.frame().state->error);
  };
  document.replace(scene);settle();
  document.save_async(out/"linked-before.dsculpt").get();
  document.edit_texture_set({.action=TextureSetAction::AssignFaces,.set=1,.faces={1}});
  document.save_async(out/"repacked.dsculpt").get();settle();
  const auto repacked=document.copy_scene();
  const auto &active=repacked.active();
  const auto &mesh=active.painted->mesh();
  const auto &model=*active.deformation;
  const auto &archive=repacked.objects().back();
  check(active.texture_sets->triangle_sets()[0]==1&&active.texture_sets->triangle_sets()[1]==0&&
        active.texture_sets->triangle_sets()[2]==1&&texture_set_view(active,1).painted->has_paint_data(),
        "Conflicting material membership is repacked with the retained pigment and another material range");
  check(mesh.positions.size()>rest.positions.size()&&model.morph_normal_origins.size()==mesh.positions.size()&&
        repacked.world_matrix(id).matrix()==world.matrix()&&
        detail::source_skin_link(repacked.group_path(active.group),model)==link&&
        model.source_skin_joints==old->source_skin_joints&&model.skeleton->encode()==old->skeleton->encode(),
        "Packed UV vertices retain the real linked joint slots and exact bind");
  const auto new_preview=model.preview(mesh);
  for(size_t corner=0;corner<mesh.indices.size();++corner){
    const auto now=mesh.indices[corner],original=rest.indices[corner];
    check(model.skin->vertices[now]==old->skin->vertices[original]&&
          length(new_preview.positions[now]-old_preview.positions[original])<1e-6f&&
          length(new_preview.normals[now]-old_preview.normals[original])<1e-6f,
          "Every UV copy retains the posed surface and continuous morph normals");
  }
  check(archive.locked&&!archive.visible&&archive.rig_source&&archive.rig_source->deformation==old&&
        archive.deformation->source_skin_joints.empty()&&archive.painted->mesh().uv==rest.uv,
        "The hidden archive retains the exact original linked state as a detached posed snapshot");
  check(Scene::load(out/"repacked.dsculpt").encode()==repacked.encode()&&
        document.undo()&&document.copy_scene().encode()==before&&
        document.redo()&&document.copy_scene().encode()==repacked.encode(),
        "The worker records the repack, archive and bind as one exact edit and ordered Save");
  auto posed=Scene::load(out/"repacked.dsculpt");
  const auto archive_pose=posed.object(archive.id).deformation;
  pose.joint=JointAdjustment{head,{0,-11,3},{-.005f,.006f,0}};
  edit_rig(posed,rig,pose);
  detail::authenticate_native_source_skin(posed,posed.object(id),{});
  const auto follow=posed.object(id).deformation->preview(mesh);
  check(posed.object(archive.id).deformation==archive_pose&&
        length(follow.positions[2]-new_preview.positions[2])>.002f,
        "The repacked mesh follows the original rig after reopening and the historical pose stays fixed");
  auto fitted=posed.snapshot();
  const auto pivot=(fitted.world_matrix(rig)*AffineTransform(fitted.object(rig).deformation->skeleton->world().at(head))).point({0,0,0});
  RigRestJointEdit rest_edit;
  rest_edit.joint=head;
  rest_edit.world_position=Vec3{float(pivot[0]+.008),float(pivot[1]-.003),float(pivot[2])};
  check(author_rig_rest(fitted,id,{&rest_edit,1})&&fitted.active().texture_sets==posed.active().texture_sets&&
        fitted.object(archive.id).deformation==archive_pose,
        "Original rig rest fitting updates the repacked mesh without invalidating the archived atlas or changing paint");
  detail::authenticate_native_source_skin(fitted,fitted.active(),{});
  auto restored=posed.snapshot();
  restored.object(archive.id).locked=false;restored.object(archive.id).visible=true;
  restored.select(archive.id);
  restore_rig_source(restored,archive.id,false);
  detail::authenticate_native_source_skin(restored,restored.active(),{});
  check(restored.active().deformation->source_skin_joints==model.source_skin_joints&&
        restored.active().painted->mesh().uv==rest.uv,
        "Explicit Rig Restore reconnects the original atlas to the current source pose");
  document.replace(posed);settle();
  for(const auto &[name,format]:{
      std::pair{"repacked.glb",AssetExportFormat::Glb},
      std::pair{"repacked-editable.glb",AssetExportFormat::EditableGlb256},
      std::pair{"repacked.vrm",AssetExportFormat::Avatar},
      std::pair{"repacked-editable.vrm",AssetExportFormat::EditableAvatar512}}){
    const auto path=out/name;
    document.export_asset(path,format).get();
    cgltf_options read{};cgltf_data *raw=nullptr;
    check(cgltf_parse_file(&read,path.c_str(),&raw)==cgltf_result_success,
          "Independent consumer opens the linked material package");
    const auto owned=std::unique_ptr<cgltf_data,decltype(&cgltf_free)>(raw,cgltf_free);
    check(cgltf_load_buffers(&read,raw,path.c_str())==cgltf_result_success&&cgltf_validate(raw)==cgltf_result_success,
          "Independent consumer validates the real skin and packed buffers");
    const auto leaf=std::find_if(raw->nodes,raw->nodes+raw->nodes_count,[](const auto &node){
      return node.mesh&&node.mesh->name&&std::string_view(node.mesh->name)=="Repacked native collar";
    });
    check(leaf!=raw->nodes+raw->nodes_count&&leaf->skin&&leaf->skin->inverse_bind_matrices&&
          (leaf->weights_count||leaf->mesh->weights_count)&&leaf->mesh->primitives_count==2&&
          leaf->mesh->primitives[0].targets_count==1&&leaf->mesh->primitives[1].targets_count==1,
          "Both exported ranges use the actual linked skin and live morph target");
    std::vector<AffineTransform> joints;
    for(size_t slot=0;slot<leaf->skin->joints_count;++slot){
      RigMatrix bind_matrix{},joint_world{};
      cgltf_node_transform_world(leaf->skin->joints[slot],joint_world.data());
      check(cgltf_accessor_read_float(leaf->skin->inverse_bind_matrices,slot,bind_matrix.data(),16),
            "The independent consumer reads the actual linked inverse binds");
      joints.push_back(AffineTransform(joint_world)*AffineTransform(bind_matrix));
    }
    size_t corners=0;
    const auto morph_weight=leaf->weights_count?leaf->weights[0]:leaf->mesh->weights[0];
    for(size_t part=0;part<leaf->mesh->primitives_count;++part){
      const auto &primitive=leaf->mesh->primitives[part];
      const auto positions=cgltf_find_accessor(&primitive,cgltf_attribute_type_position,0);
      const auto joint_slots=cgltf_find_accessor(&primitive,cgltf_attribute_type_joints,0);
      const auto weights=cgltf_find_accessor(&primitive,cgltf_attribute_type_weights,0);
      const auto &morph=primitive.targets[0];
      const auto direction=std::find_if(morph.attributes,morph.attributes+morph.attributes_count,
          [](const auto &attribute){return attribute.type==cgltf_attribute_type_position;});
      check(positions&&joint_slots&&weights&&direction!=morph.attributes+morph.attributes_count,
            "Both packed primitives expose position, weight and morph attributes");
      for(size_t corner=0;corner<primitive.indices->count;++corner){
        const auto vertex=cgltf_accessor_read_index(primitive.indices,corner);
        std::array<float,3> point{},delta{};
        std::array<cgltf_uint,4> slots{};
        std::array<float,4> influence{};
        check(cgltf_accessor_read_float(positions,vertex,point.data(),3)&&
              cgltf_accessor_read_float(direction->data,vertex,delta.data(),3)&&
              cgltf_accessor_read_uint(joint_slots,vertex,slots.data(),4)&&
              cgltf_accessor_read_float(weights,vertex,influence.data(),4),"The independent consumer reads a packed corner");
        AffineVector deformed{};
        for(size_t slot=0;slot<slots.size();++slot){
          if(!influence[slot])continue;
          const auto moved=joints.at(slots[slot]).point({point[0]+delta[0]*morph_weight,
              point[1]+delta[1]*morph_weight,point[2]+delta[2]*morph_weight});
          for(size_t axis=0;axis<3;++axis)deformed[axis]+=moved[axis]*influence[slot];
        }
        check(std::ranges::any_of(follow.positions,[&](Vec3 native){
          const auto expected=world.point({native.x,native.y,native.z});
          return std::hypot(expected[0]-deformed[0],expected[1]-deformed[1],expected[2]-deformed[2])<4e-5;
        }),"The exported morph and weighted joint matrices reproduce the native posed corner");
        ++corners;
      }
    }
    check(corners==mesh.indices.size(),"Both exported primitives preserve all nine material corners");
  }
}

void linked_retopology(const std::filesystem::path &out) {
  std::filesystem::create_directories(out);
  Scene scene;
  const auto donor = scene.active().id;
  Mesh mesh;
  mesh.positions = {{.21f,.10f,.041f},{.69f,.10f,.041f},{.69f,.50f,.041f},{.21f,.50f,.041f}};
  mesh.normals.assign(4,{0,0,1});
  mesh.uv = {{0,0},{1,0},{1,1},{0,1}};
  mesh.indices = {0,1,2,0,2,3};
  scene.active().name = "Linked collar";
  scene.active().mesh_active = true;
  scene.active().painted = std::make_shared<PaintedMesh>(mesh,64);
  RetopoMesh patch;
  const auto a = patch.add_vertex({{.25f,.14f,.018f}});
  const auto b = patch.add_vertex({{.65f,.14f,.018f}});
  const auto c = patch.add_vertex({{.65f,.46f,.018f}});
  const auto d = patch.add_vertex({{.25f,.46f,.018f}});
  patch.add_face(std::array{a,b,c});
  patch.add_face(std::array{a,c,d});
  const auto original = publish_retopology(scene, patch, donor, {});
  const auto second = create_texture_set(scene,original,std::array<uint64_t,1>{2},"Cool trim",64);
  auto pigment = [&](TextureSetId slot,std::array<float,4> rgba) {
    check(edit_texture_set(scene,original,slot,[&](PaintedMesh &paint,Material &) {
      paint.add_layer(slot ? "Cool pigment" : "Warm pigment");
      PaintSettings settings;
      settings.color = rgba;
      settings.front_only = false;
      Brush brush;
      brush.from = brush.to = {.45f,.30f,.018f};
      brush.radius = .29f;
      brush.normal = {0,0,1};
      brush.strength = 1;
      paint.begin_stroke();
      paint.stamp(brush,settings);
      return paint.end_stroke();
    }),"Each material has its own edited pigment layer");
  };
  pigment(0,{.85f,.13f,.02f,1});
  pigment(second,{.02f,.13f,.85f,1});
  ImportAuthoringOptions options;
  options.paint_resolution = 64;
  const auto imported = prepare_authoring_import(scene,linked_skin_fixture(out),options);
  scene = imported.scene;
  const auto rig = imported.objects.front();
  scene.select(original);
  const auto identity = detail::source_rig_instance(scene,scene.object(rig));
  scene.group(identity->source_instance).affine_edit = std::make_shared<const NativeAffineEdit>(
      AffineTransform(std::array<double,16>{1.12,.06,0,0,.08,.92,0,0,0,0,1.04,0,.03,-.02,.01,1}));

  Document document;
  auto settled = [&] {
    if (!document.wait_asset() || !document.wait_mesh() || !document.frame().state->error.empty())
      throw std::runtime_error("Linked retopology worker: " + document.frame().state->error);
  };
  auto drafted = [&] {
    if (!document.wait_retopology() || !document.frame().state->retopology ||
        !document.frame().state->retopology->error.empty())
      throw std::runtime_error("Linked retopology draft: " + document.frame().state->error);
  };
  document.replace(scene);
  settled();
  ObjectBakeSettings bake;
  bake.front_mm = bake.back_mm = 65;
  bake.ao_samples = 2;
  bake.allow_backfaces = true;
  document.bake_from_object(donor,bake);
  settled();
  SkinAuthoringOptions bind;
  bind.mode = SkinAuthoringMode::Transfer;
  bind.reference = rig;
  bind.transfer_distance = .5f;
  document.bind_skin(bind,document.draft_scene().source);
  settled();
  auto before_keys = document.copy_scene();
  const auto &old_model = *before_keys.active().deformation;
  check(detail::source_skin_link(before_keys.group_path(before_keys.active().group),old_model)==identity &&
        texture_set_view(before_keys.active(),second).painted->baked(),
        "A real Bake and bind give the retopology accessory its original imported joint link");
  ShapeKeyEdit key;
  key.name = "Collar lift";
  document.author_shape(key);
  settled();
  key.action = ShapeKeyAction::Replace;
  key.target = 0;
  key.positions = before_keys.active().painted->mesh().positions;
  for (auto &position : key.positions) position.z += position.x * .03f;
  document.author_shape(key);
  settled();
  document.edit_scene("Set collar morph", [](Scene &model, const auto &) {
    auto deformation = *model.active().deformation;
    deformation.morph_weights = {.35f};
    model.set_deformation(model.active().id,std::move(deformation));
  });
  settled();
  const auto input = document.copy_scene();
  document.save_async(out/"linked-before.dsculpt").get();
  document.begin_retopology();
  drafted();
  document.edit_retopology(RetopoAction::MoveMode);
  drafted();
  const auto draft = document.frame().state->retopology;
  const auto initial = draft->topology->vertices().at(b).position;
  const auto world = ob::transform(draft->transform,ob::Vec3{initial.x,initial.y,initial.z});
  const Vec3 here{world.x,world.y,world.z};
  Brush stroke;
  stroke.from = stroke.to = here;
  check(document.begin_desktop(),"Actual desktop retopology accepts Move on the linked patch");
  document.stamp_desktop(stroke);
  drafted();
  stroke.to += Vec3{-.032f,.012f,0};
  document.stamp_desktop(stroke);
  document.end_desktop();
  drafted();
  check(length(document.frame().state->retopology->topology->vertices().at(b).position-initial)>.02f,
        "The controller-shared worker changed the actual retopology draft");
  document.end_retopology(true);
  document.save_async(out/"linked-reapplied.dsculpt").get();
  settled();
  const auto applied = document.copy_scene();
  const auto &current = applied.active();
  const auto id = current.id;
  const auto &deformation = *current.deformation;
  check(id!=original && current.group==input.active().group && !applied.object(original).visible &&
        applied.object(rig).visible && deformation.source_skin_joints==old_model.source_skin_joints &&
        detail::source_skin_link(applied.group_path(current.group),deformation)==identity,
        "Reapply preserves the original source instance and actual joints in its affine hierarchy");
  check(current.texture_sets->triangle_sets()[0]==0 && current.texture_sets->triangle_sets()[1]==second &&
        current.texture_sets->active()==second && current.texture_sets->at(second).name=="Cool trim" &&
        current.shape_source && current.rig_source && current.shape_source->rig_source==current.rig_source,
        "Reapply retains exact material-slot IDs, active material and both Restore checkpoints");
  for (const auto slot : std::array<TextureSetId,2>{0,second}) {
    const auto field = texture_set_view(current,slot);
    const auto &layers = field.painted->layers();
    check(layers.back().name==(slot ? "Cool pigment" : "Warm pigment") &&
          std::ranges::any_of(layers.back().tiles,[&](const auto &tile) {
            return tile && std::ranges::any_of(tile->pixels,[&](const auto &p) {
              return p.data[9]>128&&p.data[slot?2:0]>200&&p.data[slot?0:2]<100;
            });
          }),"Each replacement material samples its own authored pigment");
  }
  const auto field = texture_set_view(current,second);
  check(field.painted->resolution()==64 && field.painted->baked() && field.bake_recipe &&
        std::ranges::any_of(field.painted->baked()->coverage,[](uint8_t value){return value>128;}),
        "Independent field resolution, Bake and source recipe survive the new atlas");
  check(Scene::load(out/"linked-reapplied.dsculpt").encode()==applied.encode() && document.undo() &&
        document.copy_scene().encode()==input.encode() && document.redo() && document.copy_scene().encode()==applied.encode(),
        "Apply and both retained fields survive immediate ordered Save, cold Open and exact Undo/Redo");
  settled();
  const auto head = applied.object(rig).deformation->humanoid->joints.at("head");
  RigEdit pose;
  pose.linked_pose = true;
  pose.joint = JointAdjustment{head,{0,11,5},{.005f,0,.01f}};
  document.edit_scene("Pose original linked joint",[=](Scene &model,const auto &cancelled) {
    edit_rig(model,id,pose,cancelled);
  });
  settled();
  auto posed = document.copy_scene();
  const auto &dep = *posed.active().deformation;
  const auto &original_rig = *posed.object(rig).deformation;
  check(dep.skeleton->local_matrices(dep.pose)==original_rig.skeleton->local_matrices(original_rig.pose) &&
        dep.morph_weights==std::vector{.35f} && posed.object(rig).deformation!=applied.object(rig).deformation,
        "The reprojected accessory follows a real original-joint pose and keeps its independent morph");
  document.save_async(out/"linked-posed.dsculpt").get();
  for (auto format : {AssetExportFormat::Avatar, AssetExportFormat::EditableAvatar512}) {
    const bool editable = format!=AssetExportFormat::Avatar;
    const auto file = out/(editable?"linked-editable.vrm":"linked-standard.vrm");
    document.export_asset(file,format).get();
    cgltf_options reader_options{};
    cgltf_data *parsed = nullptr;
    check(cgltf_parse_file(&reader_options,file.c_str(),&parsed)==cgltf_result_success,
          "Independent cgltf reads the reprojected accessory export");
    const auto gltf = std::unique_ptr<cgltf_data,decltype(&cgltf_free)>(parsed,cgltf_free);
    check(cgltf_load_buffers(&reader_options,parsed,file.c_str())==cgltf_result_success &&
          cgltf_validate(parsed)==cgltf_result_success,
          "Independent cgltf validates both material primitives and their shared skin");
    const auto payload = json(file);
    const auto &nodes = payload.at("nodes");
    const auto name = posed.active().name+" surface";
    const auto leaf = std::ranges::find_if(nodes,[&](const J &node){return node.value("name",std::string{})==name&&node.contains("mesh");});
    const auto shared_head = payload.at("extensions").at("VRMC_vrm").at("humanoid").at("humanBones").at("head").at("node");
    check(leaf!=nodes.end() && payload.at("skins").at(leaf->at("skin").get<size_t>()).at("joints").at(head)==shared_head &&
          payload.at("meshes").at(leaf->at("mesh").get<size_t>()).at("primitives").size()==2,
          "Portable VRM places both replacement materials on the original humanoid joints");
    if (editable) {
      const auto replay = extract_native_authoring(bytes(file));
      auto expected = posed.snapshot();
      expected.erase(original);
      check(replay && replay->encode()==expected.encode() && !replay->object(donor).visible &&
            field.bake_recipe->source.object==donor,
            "Editable VRM preserves the authored patch and hidden guide without an outside object");
      RetopoWorkspace workspace(*replay);
      check(workspace.view().source && workspace.view().topology->faces().size()==patch.faces().size(),
            "The recovered editable package can open retopology against its genuine guide");
    }
  }
  key.action = ShapeKeyAction::Restore;
  document.author_shape(key);
  document.save_async(out/"linked-shape-restored.dsculpt").get();
  settled();
  auto restored = document.copy_scene();
  const auto &restored_model = *restored.active().deformation;
  check(!restored_model.morphs && restored_model.source_skin_joints==dep.source_skin_joints &&
        restored_model.skeleton->local_matrices(restored_model.pose)==original_rig.skeleton->local_matrices(original_rig.pose) &&
        restored.active().retopology->topology.encode()==current.retopology->topology.encode(),
        "Shape Restore keeps changed retopology and historical weights with the live original pose");
  restore_rig_source(restored,id,false);
  check(!restored.active().deformation && restored.active().texture_sets &&
        restored.active().retopology->topology.encode()==current.retopology->topology.encode(),
        "Rig Restore recovers the unbound replacement and its original painted fields");
}

void skinned_texture_accessory(const std::filesystem::path &out, Scene initial) {
  const auto accessory = initial.active().id;
  initial.active().name = "Native skinned collar";
  initial.active().transform.position = {.48f, .10f, -.045f};
  initial.active().transform.scale = .86f;
  ShapeKeyEdit key;
  key.name = "Flare";
  author_shapekey(initial, accessory, key);
  key.action = ShapeKeyAction::Replace;
  key.positions = initial.active().painted->mesh().positions;
  key.positions[2].z += .04f;
  author_shapekey(initial, accessory, key);
  const auto paint = initial.active().texture_sets;
  const auto source_path = linked_skin_fixture(out);
  ImportAuthoringOptions options;
  options.paint_resolution = 64;
  const auto imported = prepare_authoring_import(initial, source_path, options);
  auto scene = imported.scene.snapshot();
  scene.select(accessory);
  const auto rig = imported.objects.front();
  const auto head = scene.object(rig).deformation->humanoid->joints.at("head");
  const auto original_world = scene.world_matrix(accessory);
  const auto before = scene.encode();

  Document doc;
  auto settle = [&] {
    if (!doc.wait_asset() || !doc.wait_mesh() || !doc.frame().state->error.empty())
      throw std::runtime_error("Native skin link did not settle: " + doc.frame().state->error);
  };
  doc.replace(scene);
  settle();
  doc.save_async(out / "skin-before.dsculpt").get();
  SkinAuthoringOptions bind;
  bind.mode = SkinAuthoringMode::Transfer;
  bind.reference = rig;
  doc.bind_skin(bind, doc.draft_scene().source);
  const auto saved = out / "skin-bound.dsculpt";
  doc.save_async(saved).get();
  settle();
  const auto bound = doc.copy_scene();
  const auto &collar = bound.object(accessory);
  const auto &deformation = *collar.deformation;
  const auto link = detail::source_skin_link(bound.group_path(collar.group), deformation);
  const auto &reference = bound.object(rig);
  check(link && link == detail::source_rig_instance(bound, reference) &&
        deformation.source_skin_joints == reference.appearance->source_joint_nodes &&
        std::ranges::all_of(deformation.skin->vertices, [](const auto &row) { return row.size() == 2; }),
        "Weight transfer creates a durable link to the actual instance and retains both genuine joint influences");
  double placement_error = 0;
  for (size_t i = 0; i < 16; ++i)
    placement_error = std::max(placement_error, std::abs(original_world.matrix()[i] - bound.world_matrix(accessory).matrix()[i]));
  check(placement_error < 1e-9 && collar.texture_sets == paint &&
        deformation.morphs->encode() == scene.object(accessory).deformation->morphs->encode(),
        "Linking preserves world placement, native material ownership and existing shapekeys");
  check(Scene::load(saved).encode() == bound.encode() && doc.undo() && doc.copy_scene().encode() == before &&
        doc.redo() && doc.copy_scene().encode() == bound.encode(),
        "The linked bind is one undoable asset operation and the ordered Save restores its exact source authority");
  {
    // An independent donor can change weights without acquiring ownership of
    // a garment already linked to the original imported avatar instance.
    auto transferred=bound.snapshot();
    const auto donor=transferred.add("Independent garment weight donor",Volume{});
    auto &donor_object=transferred.object(donor);
    donor_object.painted=std::make_shared<PaintedMesh>(collar.painted->mesh(),64);
    donor_object.mesh_active=true;
    donor_object.affine_edit=std::make_shared<const NativeAffineEdit>(bound.world_matrix(accessory));
    auto donor_shape=deformation;
    donor_shape.source_skin_instance=0;
    donor_shape.source_skin_node=0;
    donor_shape.source_skin_joints.clear();
    for(auto &row:donor_shape.skin->vertices)row={{head,1.f}};
    transferred.set_deformation(donor,donor_shape);
    auto options=bind;
    options.reference=donor;
    check(author_skin(transferred,accessory,options),"An independent donor transfers onto the existing linked garment");
    const auto &updated=transferred.object(accessory);
    auto original_state=*updated.deformation;
    original_state.skin=deformation.skin;
    const auto &mesh=collar.painted->mesh();
    check(updated.group==collar.group&&updated.affine_edit==collar.affine_edit&&
          updated.texture_sets==paint&&updated.deformation->skin->vertices==donor_shape.skin->vertices&&
          original_state.encode(mesh)==deformation.encode(mesh)&&
          Scene::decode(transferred.encode()).encode()==transferred.encode(),
          "Foreign transfer keeps the original avatar link, bind matrices, paint, morph and pose on native reopen");
  }
  auto appended = append_native_scene(bound, bound);
  const auto copied = appended.scene.active().id;
  const auto &appended_skin = *appended.scene.active().deformation;
  check(appended_skin.source_skin_instance != deformation.source_skin_instance &&
        appended_skin.source_skin_joints == deformation.source_skin_joints &&
        Scene::decode(appended.scene.encode()).encode() == appended.scene.encode(),
        "Appending the native package namespaces the imported avatar instance and retains joint and paint authority");
  appended.scene.object(copied).group = collar.group;
  bool cross_instance = false;
  try { appended.scene.validate(false); } catch (const std::invalid_argument &) { cross_instance = true; }
  check(cross_instance, "Moving a linked skin to another instance of the same file cannot transfer its rig authority");
  auto restored_accessory = bound.snapshot();
  restore_rig_source(restored_accessory, accessory, false);
  check(restored_accessory.object(accessory).deformation->encode(restored_accessory.object(accessory).painted->mesh()) ==
        scene.object(accessory).deformation->encode(scene.object(accessory).painted->mesh()) &&
        restored_accessory.object(accessory).texture_sets == paint,
        "Restoring the accessory's original source removes its skin link and keeps its native shape and paint");
  auto automatic = scene.snapshot();
  auto automatic_options = bind;
  automatic_options.mode = SkinAuthoringMode::Automatic;
  automatic_options.seed_distance = 6;
  check(author_skin(automatic, accessory, automatic_options) &&
        automatic.object(accessory).deformation->source_skin_joints == deformation.source_skin_joints &&
        automatic.object(accessory).texture_sets == paint,
        "The automatic bind route adopts the same original joint identities and native paint");
  settle();
  auto linked_ids = rig_rest_linked_objects(bound, rig);
  check(std::ranges::find(linked_ids, accessory) != linked_ids.end() && linked_ids == rig_rest_linked_objects(bound, accessory),
        "Original-rig fitting captures the same exact recipients from both the avatar and its linked accessory");
  RigEdit edit;
  edit.joint = JointAdjustment{head, {0, 22, 4}, {.02f, -.01f, .04f}};
  edit.morph = MorphWeightEdit{0, .6f};
  doc.edit_scene("Pose the linked garment", [accessory, edit](Scene &value, const auto &cancelled) {
    edit_rig(value, accessory, edit, cancelled);
  }, doc.draft_scene().source);
  settle();
  const auto posed = doc.copy_scene();
  const auto &current = *posed.object(accessory).deformation;
  check(current.skeleton->local_matrices(current.pose) ==
        posed.object(rig).deformation->skeleton->local_matrices(posed.object(rig).deformation->pose) &&
        current.morph_weights == std::vector{.6f},
        "Pose from the linked accessory updates the original avatar and keeps morph edits on the selected mesh");
  auto locked = bound.snapshot();
  locked.object(accessory).locked = true;
  const auto locked_before = locked.encode();
  auto joint = edit;
  joint.morph.reset();
  bool refused = false;
  try { edit_rig(locked, rig, joint); } catch (const std::invalid_argument &) { refused = true; }
  check(refused && locked.encode() == locked_before, "A locked native skin refuses the complete linked pose transaction");
  joint.linked_pose = false;
  auto unlinked = bound.snapshot();
  refused = false;
  try { edit_rig(unlinked, rig, joint); } catch (const std::invalid_argument &) { refused = true; }
  check(refused && unlinked.encode() == bound.encode(), "Per-part pose edits cannot leave an attached native skin behind");

  auto fitted = posed.snapshot();
  const auto &current_mesh = posed.object(accessory).painted->mesh();
  const auto expected = current.preview(current_mesh);
  const auto head_world = fitted.world_matrix(rig) * AffineTransform(fitted.object(rig).deformation->skeleton->world().at(head));
  const auto pivot = head_world.point({0, 0, 0});
  RigRestJointEdit rest;
  rest.joint = head;
  rest.world_position = Vec3{float(pivot[0] + .008), float(pivot[1] - .003), float(pivot[2])};
  check(author_rig_rest(fitted, accessory, {&rest, 1}) && fitted.object(accessory).texture_sets == paint,
        "A current rest edit from the linked accessory fits the original avatar and retains native paint");
  const auto fitted_preview = fitted.object(accessory).deformation->preview(current_mesh);
  bool matches = expected.positions.size() == fitted_preview.positions.size();
  for (size_t i = 0; i < expected.positions.size(); ++i)
    matches &= length(expected.positions[i] - fitted_preview.positions[i]) < 2e-5f;
  check(matches, "Original rest fitting transports the accessory bind without moving its evaluated surface");
  auto restored_avatar = fitted.snapshot();
  restore_rig_source(restored_avatar, rig, true);
  const auto &restored_skin = *restored_avatar.object(accessory).deformation;
  check(restored_skin.source_skin_joints == deformation.source_skin_joints &&
        restored_skin.skeleton->encode() == deformation.skeleton->encode() &&
        restored_skin.morph_weights == current.morph_weights,
        "Restoring the avatar's first rig transports the linked skin and preserves its authored morph weight");

  const auto posed_file = out / "skin-ready-to-export.dsculpt";
  doc.save_async(posed_file).get();
  auto verify = [&](const Scene &state, const std::filesystem::path &path) {
    const auto &native = *state.object(accessory).deformation;
    const auto local = native.preview(current_mesh);
    const auto model = state.world_matrix(accessory);
    cgltf_options opts{};
    cgltf_data *raw = nullptr;
    check(cgltf_parse_file(&opts, path.c_str(), &raw) == cgltf_result_success, "Independent cgltf opens the exported skinned accessory");
    const auto reader = std::unique_ptr<cgltf_data, decltype(&cgltf_free)>(raw, cgltf_free);
    check(cgltf_load_buffers(&opts, raw, path.c_str()) == cgltf_result_success && cgltf_validate(raw) == cgltf_result_success,
          "Independent cgltf validates the shared rig and material resources");
    const auto *leaf = std::find_if(raw->nodes, raw->nodes + raw->nodes_count, [](const auto &node) {
      return node.mesh && node.name && std::string_view(node.name) == "Native skinned collar surface";
    });
    const auto payload = json(path);
    const auto &avatar = payload.at("extensions").at("VRMC_vrm");
    const auto shared_head = avatar.at("humanoid").at("humanBones").at("head").at("node").get<size_t>();
    check(leaf != raw->nodes + raw->nodes_count && leaf->skin && leaf->mesh->primitives_count == 2 &&
          leaf->skin->joints[head] == raw->nodes + shared_head && leaf->mesh->weights_count == 1 &&
          leaf->mesh->weights[0] == .6f, "Both primitives share one real skin and the original humanoid head node");
    const auto &expressions = avatar.at("expressions").at("preset").at("happy");
    check(std::ranges::none_of(expressions.at("morphTargetBinds"), [&](const auto &bind) {
      return bind.at("node") == size_t(leaf - raw->nodes);
    }), "Native accessory morphs retain their own identity separate from original expression binds");
    for (size_t part = 0; part < leaf->mesh->primitives_count; ++part) {
      const auto &primitive = leaf->mesh->primitives[part];
      const auto joints = cgltf_find_accessor(&primitive, cgltf_attribute_type_joints, 0);
      const auto weights = cgltf_find_accessor(&primitive, cgltf_attribute_type_weights, 0);
      const auto positions = cgltf_find_accessor(&primitive, cgltf_attribute_type_position, 0);
      check(joints && weights && positions && primitive.targets_count == 1, "Every material receives its real weight and morph accessors");
      const auto *attributes = primitive.targets[0].attributes;
      const auto *attributes_end = attributes + primitive.targets[0].attributes_count;
      const auto *position_delta = std::find_if(attributes, attributes_end,
          [](const auto &attribute) { return attribute.type == cgltf_attribute_type_position; });
      if (position_delta == attributes_end || !position_delta->data)
        throw std::runtime_error("Missing portable morph position accessor");
      const auto *morph = position_delta->data;
      for (size_t corner = 0; corner < primitive.indices->count; ++corner) {
        const auto vertex = cgltf_accessor_read_index(primitive.indices, corner);
        std::array<float, 3> p{}, delta{};
        std::array<cgltf_uint, 4> slots{};
        std::array<float, 4> influence{};
        check(cgltf_accessor_read_float(positions, vertex, p.data(), p.size()) &&
              cgltf_accessor_read_float(morph, vertex, delta.data(), delta.size()) &&
              cgltf_accessor_read_uint(joints, vertex, slots.data(), slots.size()) &&
              cgltf_accessor_read_float(weights, vertex, influence.data(), influence.size()), "Independent reader reads actual portable skin and morph attributes");
        std::array<double, 3> sum{};
        for (size_t n = 0; n < slots.size(); ++n) {
          if (!influence[n]) continue;
          RigMatrix joint_world, inverse_bind;
          cgltf_node_transform_world(leaf->skin->joints[slots[n]], joint_world.data());
          if (!cgltf_accessor_read_float(leaf->skin->inverse_bind_matrices, slots[n], inverse_bind.data(), inverse_bind.size()))
            throw std::runtime_error("Invalid portable inverse bind accessor");
          const auto value = (AffineTransform(joint_world) * AffineTransform(inverse_bind)).point(
              {p[0] + .6f * delta[0], p[1] + .6f * delta[1], p[2] + .6f * delta[2]});
          for (size_t axis = 0; axis < 3; ++axis) sum[axis] += value[axis] * influence[n];
        }
        const auto native_position = local.positions.at(current_mesh.indices.at(part * 3 + corner));
        const auto world = model.point({native_position.x, native_position.y, native_position.z});
        check(std::hypot(sum[0] - world[0], sum[1] - world[1], sum[2] - world[2]) < 2e-5,
              "Actual portable joint/IBM/weight/morph evaluation agrees with the posed native vertex");
      }
    }
  };
  for (const auto &[stage, state] : std::array<std::pair<const char *, const Scene *>, 2>{{{"pose", &posed}, {"rest", &fitted}}}) {
    doc.replace(*state);
    settle();
    for (const auto format : {AssetExportFormat::Avatar, AssetExportFormat::EditableAvatar512}) {
      const bool editable = format != AssetExportFormat::Avatar;
      const auto path = out / (std::string("skin-") + stage + (editable ? "-editable.vrm" : ".vrm"));
      doc.export_asset(path, format).get();
      verify(*state, path);
      const auto restored = editable ? extract_native_authoring(bytes(path)) : extract_native_emission(bytes(path));
      check(restored && restored->encode() == state->encode(), "Both VRM modes restore the exact linked native authoring state");
    }
  }

  auto foreign = posed.snapshot();
  auto invalid = std::make_shared<DeformationState>(*foreign.object(accessory).deformation);
  std::swap(invalid->source_skin_joints.front(), invalid->source_skin_joints.back());
  foreign.object(accessory).deformation = invalid;
  doc.replace(foreign);
  const auto existing = out / "skin-pose-editable.vrm";
  const auto durable = bytes(existing);
  refused = false;
  try { doc.export_asset(existing, AssetExportFormat::EditableAvatar512).get(); } catch (const std::invalid_argument &) { refused = true; }
  check(refused && bytes(existing) == durable, "Forged source joint slots refuse to replace a durable avatar export");

  const auto recipients = weight_objects(posed, accessory, true);
  check(std::ranges::find(recipients, rig) != recipients.end() &&
        weight_joint_slot(posed.object(accessory),posed.object(rig),head) == head,
        "Weight painting resolves the native accessory and original skin by the shared source joint");
  const auto repeated_avatar = append_native_scene(posed, posed);
  check(weight_objects(repeated_avatar.scene,accessory,true) == recipients,
        "Linked weight painting excludes another instance of the same original file");
  const auto corner = expected.positions.front();
  const auto brush_center = posed.world_matrix(accessory).point({corner.x,corner.y,corner.z});
  Brush weight;
  weight.from = weight.to = {float(brush_center[0]),float(brush_center[1]),float(brush_center[2])};
  weight.radius = .045f;
  WeightToolSettings weight_settings;
  weight_settings.enabled = true;
  weight_settings.mode = WeightBrushMode::Replace;
  weight_settings.value = .15f;
  weight_settings.strength = .5f;
  doc.replace(posed);
  settle();
  doc.weight_settings(weight_settings,head);
  settle();
  check(doc.frame().state->can_paint_weights && doc.begin_desktop(),
        "The normal desktop brush acquires the actual affine-linked accessory");
  doc.stamp_desktop(weight);
  doc.end_desktop();
  const auto weights_path = out / "skin-weight-painted.dsculpt";
  doc.save_async(weights_path).get();
  settle();
  const auto weighted = doc.copy_scene();
  const auto &painted_accessory = weighted.object(accessory);
  check(painted_accessory.deformation->skin->vertices != current.skin->vertices &&
        painted_accessory.deformation->source_skin_joints == current.source_skin_joints &&
        painted_accessory.texture_sets == paint && Scene::load(weights_path).encode() == weighted.encode(),
        "Weight painting persists edited accessory influences with the original joint link and paint intact");
  const auto weight_export = out / "skin-weight-painted-editable.vrm";
  doc.export_asset(weight_export,AssetExportFormat::EditableAvatar512).get();
  verify(weighted, weight_export);
  const auto replay = extract_native_authoring(bytes(weight_export));
  check(replay && replay->encode() == weighted.encode(),
        "Editable VRM retains the weight gesture and the linked accessory's exact authored state");
  surface_heat_texture_accessory(out, scene, accessory, rig);
}
void retained_skinned_accessory(const std::filesystem::path &out) {
  std::filesystem::create_directories(out);
  Scene scene;
  const auto accessory = scene.active().id;
  auto &object = scene.active();
  object.name = "Retained skinned collar";
  object.mesh_active = true;
  Mesh mesh;
  mesh.positions = {{-.33f,.08f,0},{.32f,.08f,0},{.32f,.55f,0},{-.33f,.55f,0}};
  mesh.normals.assign(4,{0,0,1});
  mesh.uv = {{.13f,.13f},{.87f,.13f},{.87f,.87f},{.13f,.87f}};
  mesh.indices = {0,1,2,0,2,3};
  object.painted=std::make_shared<PaintedMesh>(mesh,64);
  PaintSettings paint;
  paint.channel=PaintChannel::Emission;
  paint.emission_units=PaintEmissionUnits::Physical;
  paint.emission={2,.15f,.25f};
  paint.front_only=false;
  Brush brush;
  brush.from=brush.to={0,.30f,0};
  brush.normal={0,0,1};
  brush.radius=2;
  brush.strength=1;
  object.painted->begin_stroke();
  object.painted->stamp(brush,paint);
  check(object.painted->end_stroke(),"Retained accessory starts from a genuine FLOAT paint layer");
  const auto original=scene.snapshot();
  const auto capture=detail::PolygonSurfaceOwner::capture(original,accessory);
  PolygonWorkspace polygon(*capture->trace().original());
  polygon.mode(PolygonSelectionMode::Vertex);
  polygon.select(polygon.view().topology->vertices().front().id);
  polygon.begin_move();polygon.move_to({0,0,.018f});polygon.end_move(true);
  check(detail::adopt_polygon_surface_edit(scene,accessory,polygon.view(),original),
        "Actual polygon authoring captures the accessory's original editable source");
  const auto face=scene.active().polygon->topology.faces().front().id;
  create_texture_set(scene,accessory,std::array<uint64_t,1>{face},"Retained second slot",64);
  const auto source=scene.active().texture_sets;
  auto fixture=metadata_source();
  const auto input=out/"original.vrm";
  fixture.save(input);
  ImportAuthoringOptions options;options.paint_resolution=64;
  const auto imported=prepare_authoring_import(scene,input,options);
  auto staged=imported.scene.snapshot();
  staged.select(accessory);
  SkinAuthoringOptions bind;bind.mode=SkinAuthoringMode::Transfer;bind.reference=imported.objects.front();
  bind.transfer_distance=4;
  Document document;
  const auto settle=[&] {
    if(!document.wait_asset()||!document.wait_mesh()||!document.frame().state->error.empty())
      throw std::runtime_error("Retained linked collar failed: "+document.frame().state->error);
  };
  document.replace(staged);settle();
  document.bind_skin(bind);
  document.save_async(out/"linked.dsculpt").get();settle();
  const auto linked=document.copy_scene();
  const auto &collar=linked.object(accessory);
  const auto link=detail::source_skin_link(linked.group_path(collar.group),*collar.deformation);
  check(link&&link==detail::source_rig_instance(linked,linked.object(bind.reference))&&
        collar.texture_sets==source&&Scene::load(out/"linked.dsculpt").encode()==linked.encode(),
        "Linked retained skin preserves the true source joint table, both original material owners and cold replay");
  for(const auto &[name,format]:{
      std::pair{"retained-standard.vrm",AssetExportFormat::Avatar},
      std::pair{"retained-editable.vrm",AssetExportFormat::EditableAvatar512}}) {
    const auto path=out/name;
    document.export_asset(path,format).get();
    cgltf_options read{};
    cgltf_data *data=nullptr;
    check(cgltf_parse_file(&read,path.c_str(),&data)==cgltf_result_success,"Independent glTF reader opens the retained VRM accessory");
    const auto owned=std::unique_ptr<cgltf_data,decltype(&cgltf_free)>(data,cgltf_free);
    check(cgltf_load_buffers(&read,data,path.c_str())==cgltf_result_success&&cgltf_validate(data)==cgltf_result_success,
          "Independent glTF reader validates the linked VRM avatar");
    const auto *leaf=std::find_if(data->nodes,data->nodes+data->nodes_count,[](const auto &node){
      return node.mesh&&node.name&&std::string_view(node.name)=="Retained skinned collar surface";
    });
    check(leaf!=data->nodes+data->nodes_count&&leaf->skin&&leaf->mesh->primitives_count==2&&
          leaf->skin->joints_count==collar.deformation->source_skin_joints.size(),
          "Both retained material primitives share the original avatar's emitted joint table");
    const auto restored=format==AssetExportFormat::Avatar?extract_native_emission(bytes(path)):extract_native_authoring(bytes(path));
    check(restored&&restored->encode()==linked.encode(),"Retained VRM restores the exact source and skin history");
  }
}

void bone_accessory(const std::filesystem::path &out) {
  using namespace dome;
  std::filesystem::create_directories(out);
  auto fixture = metadata_source();
  for (auto &node : fixture.j["nodes"]) {
    if (!node.contains("extensions")) continue;
    node["extensions"].erase("VRMC_node_constraint");
    if (node["extensions"].empty()) node.erase("extensions");
  }
  auto &used = fixture.j["extensionsUsed"].get_ref<J::array_t &>();
  std::erase(used, J("VRMC_node_constraint"));
  const auto source_path = out / "bone-source.vrm";
  fixture.save(source_path);

  Scene initial;
  const auto accessory = initial.active().id;
  initial.active().name = "Native head light";
  initial.active().transform.position = {.13f, .14f, -.12f};
  Mesh mesh;
  mesh.positions = {{-.1f, -.1f, 0}, {.1f, -.1f, 0}, {.1f, .1f, 0}, {-.1f, .1f, 0}};
  mesh.normals.assign(4, {0, 0, 1});
  mesh.uv = {{{.1f, .1f}}, {{.9f, .1f}}, {{.9f, .9f}}, {{.1f, .9f}}};
  mesh.indices = {0, 1, 2, 0, 2, 3};
  std::array<TextureSetInitialField, 2> fields;
  fields[0].resolution = fields[1].resolution = 64;
  fields[0].material.color = {.4f, .3f, .2f, 1};
  fields[1].material.emissive = {1.5f, .5f, .125f};
  initialize_texture_sets(initial, accessory, mesh, fields, std::array<TextureSetId, 2>{0, 1});

  ImportAuthoringOptions settings;
  settings.paint_resolution = 64;
  auto imported = prepare_authoring_import(initial, source_path, settings);
  auto &scene = imported.scene;
  const auto rig = imported.objects.front();
  const auto head = scene.object(rig).deformation->humanoid->joints.at("head");
  const auto original_world = scene.world_matrix(accessory);
  scene.select(accessory);
  Document doc;
  doc.replace(scene);
  doc.save_async(out / "pre-attach.dsculpt").get();
  doc.attach_avatar_accessory(rig, 0, doc.draft_scene().source);
  doc.save_async(out / "default-bone.dsculpt").get();
  check(doc.wait_asset() && doc.frame().state->error.empty() && doc.undo() &&
        doc.copy_scene().encode() == scene.encode(), "Default bone attachment and ordered Save have one exact Undo");
  check(doc.wait_mesh() && doc.frame().state->can_attach_avatar_accessory,
        "Document enables the attachment tool for a selected native mesh beside a real avatar");
  doc.attach_avatar_accessory(rig, head, doc.draft_scene().source);
  const auto attached_path = out / "head-attached.dsculpt";
  doc.save_async(attached_path).get();
  check(doc.wait_asset() && doc.frame().state->error.empty(), "Real attachment worker completes before ordered Save");
  const auto attached = doc.copy_scene();
  const auto endpoint = detail::source_accessory_attachment(attached.group_path(attached.object(accessory).group));
  const auto near = [](const auto &a, const auto &b) {
    for (size_t i = 0; i < a.size(); ++i) if (std::abs(a[i] - b[i]) > 4e-6) return false;
    return true;
  };
  check(endpoint && endpoint->source_node == scene.object(rig).appearance->source_joint_nodes[head] &&
        near(original_world.matrix(), attached.world_matrix(accessory).matrix()) &&
        Scene::load(attached_path).encode() == attached.encode(),
        "Attachment preserves exact native records and current placement under the real head bone");
  check(doc.undo() && doc.copy_scene().encode() == scene.encode() && doc.redo() &&
        doc.copy_scene().encode() == attached.encode(), "Attachment is a single exact native Undo and Redo");
  doc.attach_avatar_accessory(rig, head, doc.draft_scene().source);
  check(doc.wait_asset() && doc.copy_scene().encode() == attached.encode() && doc.undo() &&
        doc.copy_scene().encode() == scene.encode() && doc.redo(), "Reattaching to the same bone adds no history entry");
  auto other_bone = scene.snapshot();
  const auto hand = scene.object(rig).deformation->humanoid->joints.at("rightHand");
  detail::attach_source_accessory(other_bone, accessory, rig, hand, {});
  const auto hand_endpoint = detail::source_accessory_attachment(other_bone.group_path(other_bone.object(accessory).group));
  check(hand_endpoint && hand_endpoint->source_node == scene.object(rig).appearance->source_joint_nodes[hand] &&
        other_bone.groups().size() > scene.groups().size() && near(original_world.matrix(), other_bone.world_matrix(accessory).matrix()),
        "A non-rendered source joint gains its actual missing placement chain without moving the accessory");

  RigEdit pose;
  pose.joint = JointAdjustment{head, {0, 15, 8}, {.02f, 0, -.01f}};
  doc.select_object(rig);
  doc.edit_scene("Edit rig and shapekeys", [rig, pose](Scene &value, const auto &cancelled) {
    edit_rig(value, rig, pose, cancelled);
  }, doc.draft_scene().source);
  check(doc.wait_asset() && doc.frame().state->error.empty(), "Native rig editor worker publishes the linked pose");
  doc.select_object(accessory);
  const auto posed = doc.copy_scene();
  auto bone_world = [&](const Scene &state) {
    const auto &deformation = *state.object(rig).deformation;
    return state.world_matrix(rig) * AffineTransform(deformation.skeleton->world(deformation.pose).at(head));
  };
  const auto predicted = bone_world(posed) * bone_world(attached).inverse() * attached.world_matrix(accessory);
  check(!near(original_world.matrix(), predicted.matrix()) && near(predicted.matrix(), posed.world_matrix(accessory).matrix()),
        "Linked joints move the painted rigid accessory using the actual posed bone transform");
  check(posed.encode().at("texture_set_geometry") == attached.encode().at("texture_set_geometry") &&
        posed.object(accessory).texture_sets == attached.object(accessory).texture_sets,
        "Moving the original joint preserves accessory paint owners and fields");
  auto locked = attached.snapshot();
  locked.object(accessory).locked = true;
  const auto locked_before = locked.encode();
  bool refused = false;
  try { edit_rig(locked, rig, pose); } catch (const std::invalid_argument &) { refused = true; }
  check(refused && locked.encode() == locked_before, "A locked attached mesh refuses the whole linked pose");
  auto unlinked = attached.snapshot();
  auto separate = pose;
  separate.linked_pose = false;
  refused = false;
  try { edit_rig(unlinked, rig, separate); } catch (const std::invalid_argument &) { refused = true; }
  check(refused && unlinked.encode() == attached.encode(), "An attached accessory requires one shared pose across linked skin views");

  check(doc.wait_mesh() && doc.frame().state->can_export_avatar && doc.frame().state->can_export_editable_avatar,
        "The selected bone attachment enables both ordinary and editable export");
  doc.save_async(out / "head-posed.dsculpt").get();
  auto ids = imported.objects;
  ids.push_back(accessory);
  const auto subset = detail::emission_export_subset(posed, ids);
  export_vrm(detail::emission_export_subset(posed, imported.objects).export_surfaces(), out / "head-source-only.vrm");
  const auto verify_attachment = [&](const auto &path, const J &vrm, const AffineTransform &expected) {
    const auto joint = vrm.at("humanoid").at("humanBones").at("head").at("node").get<size_t>();
    cgltf_options options{};
    cgltf_data *raw = nullptr;
    check(cgltf_parse_file(&options, path.c_str(), &raw) == cgltf_result_success,
          "Independent cgltf opens the exported bone attachment");
    const auto owner = std::unique_ptr<cgltf_data, decltype(&cgltf_free)>(raw, cgltf_free);
    check(joint < raw->nodes_count && cgltf_load_buffers(&options, raw, path.c_str()) == cgltf_result_success &&
          cgltf_validate(raw) == cgltf_result_success, "Independent reader validates the emitted skin and accessory resources");
    const auto *find = std::find_if(raw->nodes, raw->nodes + raw->nodes_count, [](const auto &node) {
      return node.mesh && node.name && std::string_view(node.name) == "Native head light";
    });
    check(find != raw->nodes + raw->nodes_count && !find->skin && find->mesh->primitives_count == 2,
          "Both material partitions remain on one genuinely rigid accessory node");
    bool child = false;
    for (auto parent = find->parent; parent; parent = parent->parent) child |= parent == raw->nodes + joint;
    std::array<float, 16> world;
    cgltf_node_transform_world(find, world.data());
    check(child && near(world, expected.float_matrix()), "Portable accessory is a real child of the posed head and has the same complete affine transform");
    return joint;
  };
  for (const auto format : {AssetExportFormat::Avatar, AssetExportFormat::EditableAvatar512}) {
    const bool editable = format != AssetExportFormat::Avatar;
    const auto path = out / (editable ? "head-editable.vrm" : "head-standard.vrm");
    doc.export_asset(path, format).get();
    const auto j = json(path);
    const auto &vrm = j.at("extensions").at("VRMC_vrm");
    const auto joint = verify_attachment(path, vrm, predicted);
    const auto &spring = j.at("extensions").at("VRMC_springBone").at("springs").at(0);
    check(spring.at("center") == joint && spring.at("joints").size() == 2 &&
          vrm.at("expressions").at("preset").at("happy").at("materialColorBinds").size() == imported.objects.size(),
          "Original spring and expression references remain on their imported owners");
    const auto restored = editable ? extract_native_authoring(bytes(path)) : extract_native_emission(bytes(path));
    check(restored && restored->encode() == subset.encode(), "Export reopens with the exact attachment, paint and source hierarchy");
  }

  fixture.j["extensions"].erase("VRMC_springBone");
  std::erase(used, J("VRMC_springBone"));
  const auto fitted_source = out / "fitted-source.vrm";
  fixture.save(fitted_source);
  auto fitted_import = prepare_authoring_import(initial, fitted_source, settings);
  auto &fitted = fitted_import.scene;
  check(fitted_import.objects.front() == rig, "The fitted accessory fixture keeps the same native rig identity and slots");
  detail::attach_source_accessory(fitted, accessory, rig, head, {});
  const auto fit_before = fitted.world_matrix(accessory);
  const auto pivot = bone_world(fitted).point({0, 0, 0});
  RigRestJointEdit fit;
  fit.joint = head;
  fit.world_position = Vec3{float(pivot[0] + .006), float(pivot[1] + .002), float(pivot[2])};
  check(author_rig_rest(fitted, rig, {&fit, 1}) && fitted.world_matrix(accessory).matrix() == fit_before.matrix(),
        "Fitting the original rest pivot preserves the exact current accessory placement");
  const auto fitted_bone = bone_world(fitted);
  edit_rig(fitted, rig, pose);
  const auto fitted_predicted = bone_world(fitted) * fitted_bone.inverse() * fit_before;
  check(near(fitted_predicted.matrix(), fitted.world_matrix(accessory).matrix()),
        "A linked pose uses the fitted head's actual pivot to move the native accessory");
  fitted.select(accessory);
  doc.replace(fitted);
  for (const auto format : {AssetExportFormat::Avatar, AssetExportFormat::EditableAvatar512}) {
    const bool editable = format != AssetExportFormat::Avatar;
    const auto path = out / (editable ? "fitted-editable.vrm" : "fitted-standard.vrm");
    doc.export_asset(path, format).get();
    verify_attachment(path, json(path).at("extensions").at("VRMC_vrm"), fitted_predicted);
    const auto restored = editable ? extract_native_authoring(bytes(path)) : extract_native_emission(bytes(path));
    check(restored && restored->encode() == detail::emission_export_subset(fitted, ids).encode(),
          "Fitted export restores the exact current and first-rest owners with the attached mesh");
  }
  RigEdit reset;
  reset.reset_pose = true;
  edit_rig(fitted, rig, reset);
  check(near(fit_before.matrix(), fitted.world_matrix(accessory).matrix()) &&
        Scene::decode(fitted.encode()).encode() == fitted.encode(),
        "Reset follows the fitted rest attachment and the result survives a native restart");
  spatial_bone_accessory(out, scene, source_path, accessory);
  shape_texture_accessory(out, attached, accessory, rig, head);
  skinned_texture_accessory(out, initial);
}
} // namespace
#ifndef DOME_VRM1_SOURCE_EXPORT_NO_MAIN
int main(int argc, char **argv) try {
  if (argc < 3)
    return 2;
  if (argc == 3 && std::string_view(argv[1]) == "--avatar-tray-fixture") {
    const std::filesystem::path project = argv[2];
    std::filesystem::create_directories(project.parent_path());
    const auto source = project.parent_path() / "avatar-source.vrm";
    auto fixture = metadata_source();
    auto &custom = fixture.j["extensions"]["VRMC_vrm"]["expressions"]["custom"];
    for (int i = 1; i <= 6; ++i)
      custom["Soft smile " + std::to_string(i)] = {
          {"morphTargetBinds", {{{"node", 1}, {"index", 0}, {"weight", .025f * i}}}}};
    custom["Soft smile 6"]["morphTargetBinds"].push_back({{"node", 2}, {"index", 0}, {"weight", .25f}});
    fixture.save(source);
    ImportAuthoringOptions options;
    options.paint_resolution = 64;
    options.prepare_texture_atlas = true;
    auto authored = prepare_authoring_import(Scene{}, source, options);
    const auto body = std::ranges::find_if(authored.scene.objects(), [](const auto &part) {
      return part.appearance && part.appearance->source_node == 1;
    });
    check(body != authored.scene.objects().end(), "The avatar tray fixture has a genuine original avatar body");
    authored.scene.select(body->id);
    authored.scene.save(project);
    return 0;
  }
  if (argc == 4 && std::string_view(argv[1]) == "--constraint-projection") {
    constraint_projection(argv[2], argv[3]);
    std::cout << "PASS Bake and retopology of native VRM 1.0 constrained geometry\n";
    return 0;
  }
  if (argc == 4 && std::string_view(argv[1]) == "--constraint-edit") {
    constraint_edit(argv[2], argv[3]);
    std::cout << "PASS native VRM 1.0 constraint authoring\n";
    return 0;
  }
  if (argc == 4 && std::string_view(argv[1]) == "--constraint-xr-edit") {
    constraint_xr_edit(argv[2], argv[3]);
    std::cout << "PASS native OpenXR VRM 1.0 constraint authoring\n";
    return 0;
  }
  if (argc == 4 && std::string_view(argv[1]) == "--verify-xr-constraint") {
    verify_spatial_constraint(argv[2], argv[3]);
    return 0;
  }
  if (argc == 3 && std::string_view(argv[1]) == "--view-edit") {
    view_edit(argv[2]);
    std::cout << "PASS native VRM 1.0 view authoring\n";
    return 0;
  }
  if (argc == 3 && std::string_view(argv[1]) == "--meta-edit") {
    metadata_edit(argv[2]);
    std::cout << "PASS native VRM 1.0 metadata authoring\n";
    return 0;
  }
  if (argc == 4 && std::string_view(argv[1]) == "--view-xr-edit") {
    view_xr_edit(argv[2], argv[3]);
    std::cout << "PASS native OpenXR first-person and look-at authoring\n";
    return 0;
  }
  if (argc == 3 && std::string_view(argv[1]) == "--visibility-preview") {
    visibility_preview(argv[2]);
    std::cout << "PASS native VRM first-person and third-person visibility preview\n";
    return 0;
  }
  if (argc == 3 && std::string_view(argv[1]) == "--head-camera") {
    head_camera(argv[2]);
    std::cout << "PASS native VRM 1.0 head camera\n";
    return 0;
  }
  if (argc == 3 && std::string_view(argv[1]) == "--gaze-preview") {
    gaze_preview(argv[2]);
    std::cout << "PASS native VRM 1.0 gaze preview\n";
    return 0;
  }
  if (argc == 3 && std::string_view(argv[1]) == "--constraint-preview") {
    constraint_preview(argv[2]);
    std::cout << "PASS native VRM 1.0 constraint preview\n";
    return 0;
  }
  if (argc == 3 && std::string_view(argv[1]) == "--physics-scale") {
    physics_scale_export(argv[2]);
    std::cout << "PASS uniform VRM 1.0 physics scaling\n";
    return 0;
  }
  if (argc == 3 && std::string_view(argv[1]) == "--physics-rest") {
    physics_rest_export(argv[2]);
    std::cout << "PASS fitted VRM 1.0 physics export\n";
    return 0;
  }
  if (argc == 4 && std::string_view(argv[1]) == "--verify-xr-spring-structure") {
    verify_spatial_spring_structure(argv[2], argv[3]);
    return 0;
  }
  if (argc == 4 && std::string_view(argv[1]) == "--verify-xr-spring-settings") {
    verify_spatial_spring_settings(argv[2], argv[3]);
    return 0;
  }
  if (argc == 4 && std::string_view(argv[1]) == "--spring-xr-structure") {
    spring_xr_structure(argv[2], argv[3]);
    std::cout << "PASS native XR VRM 1.0 spring structure\n";
    return 0;
  }
  if (argc == 4 && std::string_view(argv[1]) == "--spring-xr-settings") {
    spring_xr_settings(argv[2], argv[3]);
    std::cout << "PASS native XR VRM 1.0 spring settings\n";
    return 0;
  }
  if (argc == 3 && std::string_view(argv[1]) == "--spring-structure") {
    spring_structure(argv[2]);
    std::cout << "PASS native VRM 1.0 spring structure\n";
    return 0;
  }
  if (argc == 3 && std::string_view(argv[1]) == "--spring-edit") {
    spring_edit(argv[2]);
    std::cout << "PASS native VRM 1.0 spring settings\n";
    return 0;
  }
  if (argc == 3 && std::string_view(argv[1]) == "--spring-endpoint") {
    spring_endpoint(argv[2]);
    return 0;
  }
  if (argc == 3 && std::string_view(argv[1]) == "--spring-preview") {
    spring_preview(argv[2]);
    std::cout << "PASS native VRM 1.0 spring preview\n";
    return 0;
  }
  if (argc == 3 && std::string_view(argv[1]) == "--linked-retopology") {
    linked_retopology(argv[2]);
    std::cout << "PASS original-joint retopology reapply\n";
    return 0;
  }
  if (argc == 3 && std::string_view(argv[1]) == "--linked-material-repack") {
    linked_material_repack(argv[2]);
    std::cout << "PASS original-joint material UV repack\n";
    return 0;
  }
  if (argc == 3 && std::string_view(argv[1]) == "--retained-skinned-accessory") {
    retained_skinned_accessory(argv[2]);
    std::cout << "PASS retained VRM 1.0 skinned accessory\n";
    return 0;
  }
  if (std::string_view(argv[1]) == "--bone-accessory") {
    bone_accessory(argv[2]);
    std::cout << "PASS native VRM1 bone accessory workflow\n";
    return 0;
  }
  if (std::string_view(argv[1]) == "--fixture") {
    source(false).save(argv[2]);
    return 0;
  }
  const bool selftest = std::string_view(argv[1]) == "--selftest";
  std::filesystem::path input = argv[1], output = argv[2];
  if (selftest) {
    std::filesystem::create_directories(output);
    input = output / "source.vrm";
    metadata_source().save(input);
    output /= "current.vrm";
  }
  dome::ImportAuthoringOptions options;
  options.paint_resolution = 64;
  options.prepare_texture_atlas = false;
  auto imported = dome::prepare_authoring_import(dome::Scene{}, input, options);
  auto before = imported.scene.encode();
  std::cout << "Native VRM1 imported " << imported.objects.size() << " parts\n"
            << std::flush;
  try {
    auto report = dome::export_vrm(imported.scene.preview_surfaces(), output);
    if (imported.scene.encode() != before)
      throw std::runtime_error("Export modified native source");
    std::cout << "Native VRM1 export meshes=" << report.meshes
              << " joints=" << report.joints << '\n';
    independent(imported.scene, output);
    const auto project = output.parent_path() / "retained.dsculpt";
    imported.scene.save(project);
    check(Scene::load(project).encode() == before,
          "Native source/typed roles/transforms/morphs and raw V1 metadata "
          "restart exactly");
    if (selftest) {
      auto fixture = metadata_source();
      auto expected = fixture.j;
      detail::validate_vrm1_metadata(expected);
      const auto emitted = json(output);
      const auto &actual = emitted["extensions"]["VRMC_vrm"];
      for (const auto &mesh : emitted.at("meshes"))
        check(
            mesh.at("extras").at("authorOpaque") ==
                    expected.at("meshes")[0].at("extras").at("authorOpaque") &&
                mesh.at("primitives")[0].at("extras") ==
                    expected.at("meshes")[0].at("primitives")[0].at("extras"),
            "Opaque authored mesh and primitive extras retain exact JSON "
            "values on every current instance without replacing target names");
      check(actual["meta"]["name"] ==
                    expected["extensions"]["VRMC_vrm"]["meta"]["name"] &&
                actual["meta"]["authors"] ==
                    expected["extensions"]["VRMC_vrm"]["meta"]["authors"] &&
                actual["lookAt"] ==
                    expected["extensions"]["VRMC_vrm"]["lookAt"],
            "Actual author/license/look-at payloads retain version-specific "
            "source meaning");
      for (const auto &bone : actual["humanoid"]["humanBones"].items()) {
        auto source_node = expected["extensions"]["VRMC_vrm"]["humanoid"]
                                   ["humanBones"][bone.key()]["node"]
                                       .get<size_t>();
        auto current = bone.value()["node"].get<size_t>();
        check(emitted["nodes"][current]["name"] ==
                  expected["nodes"][source_node]["name"],
              "V1 humanoid object/thumb role references map to their actual "
              "original nodes");
      }
      for (const auto &annotation : actual["firstPerson"]["meshAnnotations"])
        check(
            emitted["nodes"][annotation["node"].get<size_t>()].contains("mesh"),
            "V1 first-person binds real emitted mesh nodes");
      const auto &expression = actual["expressions"]["preset"]["happy"];
      check(expression["isBinary"] == true &&
                expression["overrideBlink"] == "blend" &&
                expression["morphTargetBinds"].size() == 1 &&
                expression["materialColorBinds"].size() == 3 &&
                expression["textureTransformBinds"].size() == 3,
            "V1 expressions expand material forks without multiplying "
            "node-specific morph binds");
      for (const auto &bind : expression["materialColorBinds"])
        check(bind["targetValue"] == J({.4f, .5f, .6f, .7f}),
              "V1 absolute material target RGBA remains exact");
      const auto &spring = emitted["extensions"]["VRMC_springBone"];
      check(spring["specVersion"] == "1.0" &&
                spring["springs"][0]["joints"].size() == 2,
            "Typed spring version and explicit joint order survive emission");
      for (size_t k = 0; k < 2; ++k) {
        auto n = spring["springs"][0]["joints"][k]["node"].get<size_t>();
        check(emitted["nodes"][n]["name"] ==
                  (k ? "Actual spring tail" : "Actual spring root"),
              "Spring joints retain exact source-node identities and order");
      }
      size_t constraints = 0;
      for (const auto &node : emitted["nodes"])
        if (node.contains("extensions") &&
            node["extensions"].contains("VRMC_node_constraint")) {
          ++constraints;
          for (const auto &kind :
               node["extensions"]["VRMC_node_constraint"]["constraint"]
                   .items()) {
            const auto n = kind.value()["source"].get<size_t>();
            check(emitted["nodes"][n]["name"] ==
                      (kind.key() == "rotation"
                           ? "Original unweighted hair joint 129"
                           : "head"),
                  "Roll/aim/rotation constraints reference the actual emitted "
                  "source endpoint");
          }
        }
      check(constraints == 3, "All three real constraint kinds survive export");
      check(imported.scene.groups().size() < 128 &&
                imported.scene.object(imported.objects.front())
                        .appearance->asset->nodes.size() > 128,
            "Full original joint/reference graph survives without expanding "
            "the editable Scene group cap");
      for (size_t i = 0; i < 130; ++i)
        check(std::any_of(emitted["nodes"].begin(), emitted["nodes"].end(),
                          [&](const auto &node) {
                            return node.value("name", std::string{}) ==
                                   "Original unweighted hair joint " +
                                       std::to_string(i);
                          }),
              "Every unweighted original joint outside mesh-ancestor closure "
              "survives source export");
      check(imported.scene.object(imported.objects.front())
                        .appearance->asset->avatar_version ==
                    ImportedAvatarVersion::Vrm1 &&
                Scene::load(project)
                        .object(imported.objects.front())
                        .appearance->asset->avatar_version ==
                    ImportedAvatarVersion::Vrm1,
            "Derived V1 kind comes from actual immutable metadata and is "
            "recomputed on native replay");
      for (int invalid = 0; invalid < 6; ++invalid) {
        auto bad = fixture;
        if (invalid == 0)
          bad.j["extensions"]["VRMC_springBone"]["springs"][0]["joints"][1]
               ["node"] = 0;
        if (invalid == 1)
          for (size_t n = 0; n < bad.j["nodes"].size(); ++n)
            if (bad.j["nodes"][n].value("name", std::string{}) ==
                "Actual rotation constraint")
              bad.j["nodes"][n]["extensions"]["VRMC_node_constraint"]
                   ["constraint"]["rotation"]["source"] = n;
        if (invalid == 2)
          bad.j["extensions"]["VRMC_vrm"]["expressions"]["preset"]["happy"]
               ["morphTargetBinds"][0]["index"] = 99;
        if (invalid == 3)
          bad.j["extensions"]["VRMC_springBone"]["specVersion"] = "1.1";
        if (invalid == 4)
          bad.j["extensions"]["VRMC_vrm"]["specVersion"] = "1.1";
        if (invalid == 5)
          bad.j["extensions"]["VRMC_vrm"]["humanoid"]["humanBones"]["head"]
               ["node"] = 100000;
        const auto file = output.parent_path() /
                          ("invalid" + std::to_string(invalid) + ".vrm");
        bad.save(file);
        bool refused = false;
        try {
          (void)prepare_authoring_import(imported.scene, file, options);
        } catch (const std::exception &) {
          refused = true;
        }
        check(refused && imported.scene.encode() == before,
              "Malformed spring order/constraint ownership/morph "
              "identity/version refuses atomically");
      }
      for (int unsupported = 0; unsupported < 5; ++unsupported) {
        auto unrepresented = metadata_source();
        J opaque = {{"sourceNode", 0}};
        if (unsupported == 0)
          unrepresented.j["extensions"]["DOME_unrepresented"] = opaque;
        if (unsupported == 1)
          unrepresented.j["nodes"][0]["extensions"]["DOME_unrepresented"] =
              opaque;
        if (unsupported == 2)
          unrepresented.j["meshes"][0]["extensions"]["DOME_unrepresented"] =
              opaque;
        if (unsupported == 3)
          unrepresented.j["meshes"][0]["primitives"][0]["extensions"]
                         ["DOME_unrepresented"] = opaque;
        if (unsupported == 4)
          unrepresented.j["scenes"].push_back({{"nodes", {0}}});
        const auto file =
            output.parent_path() /
            ("unrepresented" + std::to_string(unsupported) + ".vrm");
        unrepresented.save(file);
        auto retained = prepare_authoring_import(Scene{}, file, options);
        auto exact = retained.scene.encode();
        const auto previous = bytes(output);
        bool refused = false;
        try {
          (void)export_vrm(retained.scene.preview_surfaces(), output);
        } catch (const std::invalid_argument &) {
          refused = true;
        }
        check(refused && bytes(output) == previous &&
                  retained.scene.encode() == exact,
              "Unrepresented actual extension/reference or multi-scene state "
              "refuses without losing raw source or replacing prior output");
      }
      import_fixture::Fixture unused;
      unused.j["extensionsUsed"].push_back("VRMC_vrm");
      const auto unused_path = output.parent_path() / "unused-tag.glb";
      unused.save(unused_path);
      auto ordinary = prepare_authoring_import(Scene{}, unused_path, options);
      check(ordinary.scene.object(ordinary.objects.front())
                    .appearance->asset->avatar_version ==
                ImportedAvatarVersion::None,
            "A mere unused extensionsUsed declaration creates no avatar "
            "metadata authority");
      Document ordinary_doc;
      ordinary_doc.replace(ordinary.scene);
      check(
          !ordinary_doc.frame().state->can_export_avatar,
          "Ordinary glTF with an unused VRM tag does not enable avatar export");
      const auto ordinary_path = output.parent_path() / "ordinary.dsculpt";
      ordinary.scene.save(ordinary_path);
      check(Scene::load(ordinary_path)
                    .object(ordinary.objects.front())
                    .appearance->asset->avatar_version ==
                ImportedAvatarVersion::None,
            "Unused-tag None kind survives real archive replay without "
            "namespace inference");
      auto invalid_meta = metadata_source();
      invalid_meta.j["extensions"]["VRMC_vrm"]["meta"]["references"] =
          J::array();
      const auto invalid_meta_path =
          output.parent_path() / "preserved-invalid-meta.vrm";
      invalid_meta.save(invalid_meta_path);
      auto retained_meta =
          prepare_authoring_import(Scene{}, invalid_meta_path, options);
      auto prior_output = bytes(output);
      bool meta_refused = false;
      try {
        (void)export_vrm(retained_meta.scene.preview_surfaces(), output);
      } catch (const std::invalid_argument &e) {
        meta_refused =
            std::string_view(e.what()).find("empty optional meta.references") !=
            std::string_view::npos;
      }
      check(meta_refused && bytes(output) == prior_output &&
                *retained_meta.scene.object(retained_meta.objects.front())
                        .appearance->original_bytes == invalid_meta.bytes(),
            "Schema-invalid empty reference list stays exact in native source "
            "while conforming export refuses atomically");
      auto atlas_options = options;
      atlas_options.prepare_texture_atlas = true;
      auto atlas = prepare_authoring_import(Scene{}, input, atlas_options);
      const auto atlas_before = atlas.scene.encode();
      const auto atlas_output = output.parent_path() / "source-aware-atlas.vrm";
      (void)export_vrm(atlas.scene.export_surfaces(), atlas_output);
      independent(atlas.scene, atlas_output);
      check(atlas.scene.encode() == atlas_before && imported.scene.encode() == before,
            "Authenticated pristine Source4 export keeps native writable UVs and complete caller sources exact");
      const auto atlas_json = json(atlas_output);
      const auto &atlas_expression = atlas_json["extensions"]["VRMC_vrm"]["expressions"]["preset"]["happy"];
      check(atlas_expression["textureTransformBinds"].size() == 3 &&
                atlas_expression["materialColorBinds"].size() == 3,
            "Actual source-aware V1 export retains expression reference closure across all real material forks");
      for (const auto &bind : atlas_expression["textureTransformBinds"])
        check(bind["scale"] == expected["extensions"]["VRMC_vrm"]["expressions"]["preset"]["happy"]["textureTransformBinds"][0]["scale"] &&
                  bind["offset"] == expected["extensions"]["VRMC_vrm"]["expressions"]["preset"]["happy"]["textureTransformBinds"][0]["offset"],
              "Actual source-aware expression target transforms retain exact authored values");
      bool atlas_refused = false;
      try { (void)export_vrm(atlas.scene.preview_surfaces(), output); }
      catch (const std::invalid_argument &) { atlas_refused = true; }
      check(atlas_refused && bytes(output) == prior_output && atlas.scene.encode() == atlas_before,
            "Uncompiled preview packets refuse atomically instead of silently reinterpreting source UV-expression targets");
      Document atlas_worker;
      const auto atlas_empty = atlas_worker.copy_scene().encode();
      ImportSettings atlas_settings;atlas_settings.paint_resolution = 64;atlas_settings.prepare_texture_atlas = true;
      atlas_worker.import_asset(input, atlas_settings);
      atlas_worker.save_async(output.parent_path() / "source-aware-worker.dsculpt").get();
      check(atlas_worker.wait_asset() && atlas_worker.wait_mesh() && atlas_worker.frame().state->error.empty(),
            "Actual source-aware V1 worker import and immediately ordered Save complete");
      const auto atlas_accepted = atlas_worker.copy_scene().encode();
      check(atlas_accepted == atlas_before && Scene::load(output.parent_path() / "source-aware-worker.dsculpt").encode() == atlas_accepted,
            "Actual V1 worker Save/restart retains exact original metadata and independent writable authority");
      const auto atlas_worker_output = output.parent_path() / "source-aware-worker.vrm";
      atlas_worker.export_asset(atlas_worker_output, AssetExportFormat::Avatar).get();
      independent(atlas_worker.copy_scene(), atlas_worker_output);
      check(bytes(atlas_worker_output) == bytes(atlas_output) && atlas_worker.copy_scene().encode() == atlas_accepted &&
                atlas_worker.undo() && atlas_worker.copy_scene().encode() == atlas_empty &&
                atlas_worker.redo() && atlas_worker.copy_scene().encode() == atlas_accepted,
            "Actual source-aware Avatar FileJob agrees with detached export and preserves one exact Undo/Redo endpoint");
      auto painted_atlas = atlas.scene.snapshot();
      auto &painted_object = painted_atlas.object(atlas.objects.front());
      auto actual_paint = painted_object.painted->snapshot();
      PaintSettings ink;ink.color = {.95f, .01f, .8f, 1};ink.front_only = false;
      Brush brush;brush.from = brush.to = {0, 0, 0};brush.radius = 1;brush.strength = 1;
      actual_paint->begin_stroke();actual_paint->stamp(brush, ink);
      check(actual_paint->end_stroke(), "Genuine prepared Source4 V1 paint is a real changed authority");
      painted_object.painted = actual_paint;
      const auto painted_before = painted_atlas.encode();
      bool painted_preview_refused = false, painted_standard_refused = false;
      try { (void)export_vrm(painted_atlas.preview_surfaces(), atlas_output); }
      catch (const std::exception &) { painted_preview_refused = true; }
      try { (void)export_vrm(painted_atlas.export_surfaces(), atlas_output); }
      catch (const std::exception &) { painted_standard_refused = true; }
      check(painted_before != atlas_before && painted_preview_refused && painted_standard_refused &&
                bytes(atlas_output) == bytes(atlas_worker_output) &&
                painted_atlas.encode() == painted_before && atlas.scene.encode() == atlas_before,
            "Actual nonempty V1 paint requires its real animated/compiler adapter; neither strict route drops it or replaces prior output");
      Document doc;
      auto baseline = doc.copy_scene().encode();
      ImportSettings settings;
      settings.paint_resolution = 64;
      doc.import_asset(input, settings);
      auto saved = doc.save_async(output.parent_path() / "worker.dsculpt");
      saved.get();
      check(doc.wait_asset() && doc.frame().state->error.empty() &&
                doc.copy_scene().encode() == before,
            "Actual native import plus immediate ordered Save preserves exact "
            "V1 source");
      check(doc.frame().state->can_export_avatar,
            "Existing native avatar export command recognizes authenticated V1 "
            "source groups");
      auto future = doc.export_asset(output.parent_path() / "worker.vrm",
                                     AssetExportFormat::Avatar);
      future.get();
      check(doc.copy_scene().encode() == before,
            "Actual accepted native export leaves Scene and immutable source "
            "unchanged");
      check(doc.undo() && doc.copy_scene().encode() == baseline,
            "Native V1 admission is one complete global Undo");
      check(doc.redo() && doc.copy_scene().encode() == before,
            "Native V1 Redo retains every source/typed reference");
      auto posed_source = metadata_source();
      posed_source.j["extensions"].erase("VRMC_springBone");
      for (auto &node : posed_source.j["nodes"])
        if (node.contains("extensions")) {
          node["extensions"].erase("VRMC_node_constraint");
          if (node["extensions"].empty())
            node.erase("extensions");
        }
      auto &used = posed_source.j["extensionsUsed"];
      for (auto at = used.begin(); at != used.end();)
        if (*at == "VRMC_springBone" || *at == "VRMC_node_constraint")
          at = used.erase(at);
        else
          ++at;
      const auto posed_input = output.parent_path() / "kinematic-source.vrm";
      posed_source.save(posed_input);
      Document kinematic;
      kinematic.import_asset(posed_input, settings);
      check(kinematic.wait_asset() && kinematic.frame().state->error.empty(),
            "A separate genuine V1 source declares kinematic authoring without "
            "physics constraints");
      auto resting = kinematic.copy_scene();
      uint64_t active = 0;
      for (const auto &o : resting.objects())
        if (o.deformation && o.deformation->skin) {
          active = o.id;
          break;
        }
      check(active != 0,
            "Kinematic V1 fixture uses a real nonzero weighted source skin");
      kinematic.select_object(active);
      resting = kinematic.copy_scene();
      kinematic.edit_scene(
          "Pose actual V1 source",
          [active](Scene &scene, const std::function<bool()> &cancelled) {
            RigEdit edit;
            edit.joint = JointAdjustment{
                scene.object(active).deformation->humanoid->joints.at("head"),
                {0, 0, 13},
                {}};
            edit_rig(scene, active, edit, cancelled);
          });
      auto pose_saved =
          kinematic.save_async(output.parent_path() / "kinematic.dsculpt");
      pose_saved.get();
      check(kinematic.wait_asset() && kinematic.frame().state->error.empty(),
            "Native ordered worker transports one current source pose across "
            "distinct skins and a genuine rigid descendant");
      auto current = kinematic.copy_scene();
      check(current.encode() != resting.encode() &&
                Scene::load(output.parent_path() / "kinematic.dsculpt")
                        .encode() == current.encode(),
            "Current linked V1 pose and rigid compensation persist exactly "
            "before export");
      for (const auto &o : resting.objects())
        if (o.appearance)
          check(current.object(o.id).appearance == o.appearance &&
                    current.object(o.id).painted->mesh_owner() ==
                        o.painted->mesh_owner() &&
                    current.object(o.id).painted->encode() ==
                        o.painted->encode(),
                "Current source posing retains exact "
                "mesh/paint/raw-image/material/metadata owners");
      auto pose_export = kinematic.export_asset(
          output.parent_path() / "kinematic.vrm", AssetExportFormat::Avatar);
      pose_export.get();
      independent(current, output.parent_path() / "kinematic.vrm");
      check(kinematic.undo() &&
                kinematic.copy_scene().encode() == resting.encode() &&
                kinematic.redo() &&
                kinematic.copy_scene().encode() == current.encode(),
            "Linked kinematic V1 pose remains one exact native Undo/Redo");
      bone_accessory(output.parent_path() / "bone-accessory");
    }
    return argc > 3 ? 1 : 0;
  } catch (const std::exception &e) {
    std::cerr << "VRM1 export refusal: " << e.what() << '\n';
    if (argc > 3 &&
        std::string_view(e.what()).find("only original VRM0") !=
            std::string_view::npos &&
        imported.scene.encode() == before)
      return 0;
    return 1;
  }
} catch (const std::exception &e) {
  std::cerr << "FAIL " << e.what() << '\n';
  return 1;
}

#endif // DOME_VRM1_SOURCE_EXPORT_NO_MAIN
