// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "deformation-json.hpp"
#include "scene-feature-version.hpp"
#include "volume-archive.hpp"
#include "source-uv-archive.hpp"
#include "paint-archive-shape.hpp"
#include "baked-emission-codec.hpp"
#include "scene-paint-raster.hpp"
#include "scene-bake-archive.hpp"
#include "retopo-archive.hpp"
#include <nlohmann/json.hpp>
#include <optional>
namespace dome::detail {
// A Scene12 aggregate preflight runs before any Volume, SurfaceMap, mesh, skin
// or retained source object is decoded. Every serialized payload is charged;
// sharing is represented by bounded table references, not an assumed alias.
struct PolygonSceneBudget {
  bool owning_paint_domain=false;
  bool independent_source_paint=false;
  bool owning_physical_emission=false;
  const BakedEmissionReadCapability *baked_emission=nullptr;
  EncodedPaintRasterBudget paint_rasters;
  size_t samples = 0, pixels = 0, paint_bytes = 0, deformations = 0, remaps = 0,
         retopo_entries = 0, retopo_bytes = 0, retained_vertices = 0;
  static void add(size_t &n, size_t amount, size_t maximum,
                  const char *message) {
    if (n > maximum || amount > maximum - n)
      throw std::length_error(message);
    n += amount;
  }
  void volume(const nlohmann::json &v) {
    archive_detail::volume_header(v);
    size_t layers = 0;
    if (v.contains("sculpt_layers")) {
      const auto &ls = v.at("sculpt_layers");
      if (!ls.is_array() || ls.size() > 16)
        throw std::invalid_argument("Invalid retained polygon sculpt layers");
      for (const auto &l : ls) {
        const auto &d = l.at("delta");
        if (!d.is_array())
          throw std::invalid_argument("Invalid retained polygon sculpt layer");
        add(layers, d.size(), 4'000'000, "Scene sculpt layer budget exceeded");
      }
    }
    size_t n = std::max(layers, v.at("samples").size());
    if (v.contains("sculpt_mask"))
      add(n, v.at("sculpt_mask").at("values").size(), 4'000'000,
          "Scene sculpt mask budget exceeded");
    add(samples, n, 4'000'000,
        "Scene retained polygon sculpt storage exceeds budget");
  }
  void paint(const nlohmann::json &input, bool retained=false,unsigned version=std::numeric_limits<unsigned>::max(),bool shared_set_geometry=false,std::optional<bool> source_physical={}) {
    if (input.is_null())
      return;
    if(source_physical&&(version!=40||!shared_set_geometry||input.contains("version")||input.contains("mesh")))throw std::invalid_argument("Source-grid counting requires its inspected Scene40 shared geometry context");
    const auto &p=paint_archive_payload(input,owning_paint_domain,SourcePaintDecodeContext{independent_source_paint,owning_physical_emission&&version>=27,baked_emission});
    if(input.contains("version")&&(input.at("version")==4||input.at("version")==8)){
      if(version<28)throw std::invalid_argument("Independent source paint requires its actual Scene28 feature");
      add(paint_bytes,input.at("vertices").get_binary().size(),256*1024*1024,"Source paint corner-map budget exceeded");
      if(const auto bytes=source_paint_authored_uv1_bytes(input)){
        add(paint_bytes,bytes,256*1024*1024,"Scene authored UV1 before-domain storage exceeded");
        add(paint_bytes,input.at("vertices").get_binary().size()*2,256*1024*1024,"Scene authored UV1 current-domain storage exceeded");
      }
      paint(input.at("before"),true,version);
    }
    if(p.contains("source_maps"))add(paint_bytes,source_uv_archive_measure(p.at("source_maps"),version).bytes,256*1024*1024,"Scene retained source UV storage exceeded");
    const auto &r = p.at("resolution");
    if (!r.is_number_unsigned() &&
        (!r.is_number_integer() || r.get<int64_t>() < 0))
      throw std::invalid_argument("Invalid polygon paint resolution");
    auto n = r.get<uint64_t>();
    if (n < 64 || n > 2048 || (n & (n - 1)))
      throw std::invalid_argument("Invalid polygon paint resolution");
    add(pixels, paint_rasters.texels(input,p,uint32_t(n)), 16 * 1024 * 1024,
        "Scene retained paint-map budget exceeded");
    const auto &ls = p.at("layers");
    if (!ls.is_array() || ls.empty() || ls.size() > 16)
      throw std::invalid_argument("Invalid polygon paint layers");
    for (const auto &l : ls) {
      const auto &t = l.at("tiles");
      if (!t.is_array() || t.size() > 4096)
        throw std::invalid_argument("Invalid polygon paint tile count");
      for(const auto &tile:t)
        add(paint_bytes, PaintTile::encoded_storage_bytes(tile.at("data").get_binary()),
            256 * 1024 * 1024, "Scene retained paint storage exceeded");
      if (l.contains("pbr_color_tiles")) {
        const auto &pbr = l.at("pbr_color_tiles");
        if (!pbr.is_array() || pbr.size() > 4096)
          throw std::invalid_argument("Invalid polygon PBR color tile count");
        add(paint_bytes, pbr.size() * sizeof(PaintColorTile),
            256 * 1024 * 1024, "Scene retained PBR paint storage exceeded");
      }
      if(l.contains("physical_emission_tiles")){
        const auto &tiles=l.at("physical_emission_tiles");
        if(!owning_physical_emission||version<27||!(source_physical.value_or(false)||physical_paint_authority(input,SourcePaintDecodeContext{independent_source_paint,owning_physical_emission&&version>=27,baked_emission}))||!tiles.is_array()||tiles.empty()||tiles.size()>4096)
          throw std::invalid_argument("Physical paint requires actual Scene27/Paint3 capability");
        for (const auto &tile : tiles)
          add(paint_bytes,PaintEmissionTile::encoded_storage_bytes(tile.at("data").get_binary()),
              256*1024*1024,"Scene retained physical paint storage exceeded");
      }
    }
    if(shared_set_geometry){
      if(version!=40||p.contains("mesh"))throw std::invalid_argument("Paint7 must use its owning geometry table");
    }else{
    const auto &mesh = p.at("mesh");
    if(retained && mesh.at("positions").is_binary())
      add(retained_vertices,mesh.at("positions").get_binary().size()/12,8'000'000,
          "Scene retained polygon/UV geometry exceeds budget");
    for (const auto &item : mesh.items())
      if (item.value().is_binary())
        add(paint_bytes, item.value().get_binary().size(), 256 * 1024 * 1024,
            "Scene retained mesh storage exceeded");
    }
    if(shared_bake_for(input,p,uint32_t(n),baked_emission))return;
    if (p.contains("baked"))
      for (const auto *key :
           {"color", "orm", "emission", "normal", "coverage"}) {
        const auto &b = p.at("baked").at(key);
        if (!b.is_binary())
          throw std::invalid_argument("Invalid retained baked buffer");
        add(paint_bytes, b.get_binary().size(), 256 * 1024 * 1024,
            "Scene retained baked storage exceeded");
      }
    if(p.contains("baked"))add(paint_bytes,baked_float_preflight(p.at("baked"),uint32_t(n),baked_emission),256*1024*1024,"Scene retained FLOAT emission storage exceeded");
    if (p.contains("baked") && p.at("baked").contains("pbr_color")) {
      const auto &pbr = p.at("baked").at("pbr_color");
      if (!pbr.is_binary())
        throw std::invalid_argument("Invalid retained baked PBR buffer");
      add(paint_bytes, pbr.get_binary().size(), 256 * 1024 * 1024,
          "Scene retained baked PBR storage exceeded");
    }
    if(p.contains("baked")&&p.at("baked").contains("mtoon_normal")){
      const auto &bytes=p.at("baked").at("mtoon_normal");if(!bytes.is_binary())throw std::invalid_argument("Invalid retained prepared MToon normal buffer");
      add(paint_bytes,bytes.get_binary().size(),256*1024*1024,"Scene retained normal bake storage exceeded");
    }
  }
  void deformation(const nlohmann::json &d, unsigned version) {
    if (d.is_null())
      return;
    require_deformation_scene_version(d,version,
        "Retained deformation exceeds its declared Scene feature version");
    const auto &p = d.at("pose"), &w = d.at("morph_weights");
    if (!p.is_array() || p.size() > 256 || !w.is_array() || w.size() > 128)
      throw std::invalid_argument(
          "Invalid retained deformation preview dimensions");
    auto add_entries = [&](size_t n) {
      add(deformations, n, 8'000'000,
          "Scene retained deformation budget exceeded");
    };
    add_entries(p.size());
    add_entries(encoded_pose_matrix_entries(d));
    add_entries(encoded_source_skin_entries(d));
    add_entries(encoded_refined_skin_entries(d));
    add_entries(encoded_morph_normal_origins_entries(d));
    add_entries(w.size());
    if (!d.at("skin").is_null()) {
      const auto &rows = d.at("skin").at("vertices");
      if (!rows.is_array() || rows.size() > 2'000'000)
        throw std::length_error("Invalid retained skin rows");
      for (const auto &v : rows) {
        if (!v.is_array() || v.size() > 32)
          throw std::length_error("Invalid retained skin influences");
        add_entries(v.size());
      }
    }
    if (!d.at("morphs").is_null()) {
      const auto &ts = d.at("morphs").at("targets");
      if (!ts.is_array() || ts.size() > 128)
        throw std::length_error("Invalid retained morph targets");
      for (const auto &t : ts) {
        const auto &v = t.at("delta");
        if (!v.is_array() || v.size() > 2'000'000)
          throw std::length_error("Invalid retained morph rows");
        add_entries(v.size());
      }
    }
  }
  void appearance(const nlohmann::json &a) {
    if (a.is_null())
      return;
    const auto &v = a.at("source_vertices");
    if (!v.is_binary() || v.get_binary().size() % 4)
      throw std::invalid_argument("Invalid retained polygon source remap");
    add(remaps, v.get_binary().size() / 4, 8'000'000,
        "Scene retained source remap budget exceeded");
  }
  void retopology(const nlohmann::json &r) {
    if (r.is_null())
      return;
    if (!r.is_object() || r.size() != 2 || !r.at("topology").is_string())
      throw std::invalid_argument("Invalid retained polygon retopology");
    const auto &s = r.at("topology").get_ref<const std::string &>();
    add(retopo_bytes, s.size(), 64 * 1024 * 1024,
        "Scene retained retopology payload exceeded");
    auto j = nlohmann::json::parse(
        s, [](int depth, nlohmann::json::parse_event_t, nlohmann::json &) {
          if (depth > 32)
            throw std::length_error("Retained retopology nesting exceeded");
          return true;
        });
    if (!retopo_archive_shape(j))
      throw std::invalid_argument("Invalid retained retopology topology");
    for (const auto *key : {"vertices", "edges", "faces"}) {
      const auto &v = j.at(key);
      if (!v.is_array() ||
          v.size() > (std::string_view(key) == "edges" ? 300'000 : 100'000))
        throw std::length_error("Retained retopology record budget exceeded");
      add(retopo_entries, v.size(), 1'000'000,
          "Scene retained retopology budget exceeded");
    }
  }
};
} // namespace dome::detail
