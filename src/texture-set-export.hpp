// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "texture-set-surface.hpp"
#include "emission-fallback-metrics.hpp"
#include <optional>
#include "dome/tangents.hpp"
#include "source-morph.hpp"
namespace dome { class MToonMaterial; }
namespace dome::detail {
struct TextureSetExportEmission {
  Image image;
  std::array<float,3> factor{};
  float strength=1;
  ResolvedFallbackMetrics measured;
  std::optional<double> filter_error;
  bool retopo_uv_domain=false;
  std::array<float,2> texture_offset{};
};
bool texture_set_physical_emission(const TextureSetView &);
struct EmissionExportRaster;
EmissionExportRaster texture_set_emission_raster(const TextureSetView &,const TextureSetLimits &,bool authored_mtoon);
struct TextureSetExportField {
  TextureSetId set=0;
  std::string name;
  size_t first=0,count=0;
  Material material;
  std::shared_ptr<const TextureMaps> textures;
  bool normal_role=false, tangent_attribute=false;
  bool vertex_alpha=false;
  bool portable_mtoon_bake_frame=false, portable_mtoon_derivative_frame=false;
  bool portable_mtoon_normal_coordinates=false;
  bool portable_core_normal_coordinates=false, intrinsic_normal_variant=false;
  bool paired_normal_variant=false;
  bool independent_mtoon_paint=false;
  bool scaled_mtoon_alpha=false;
  std::optional<TextureSetExportEmission> emission;
};
struct PortableMToonSetPaint {
  std::shared_ptr<const Image> color, shade, emission, normal, back_normal;
  std::array<float,2> normal_texture_offset{};
  std::array<float,2> back_normal_texture_offset{};
  float alpha_factor=1;
  // Max component errors for clamp-to-edge bilinear reads in linear units.
  double color_error=0, shade_error=0, shade_interpolation_error=0,
      alpha_error=0, emission_error=0, source_filter_error=0;
  double normal_error_radians=0;
  double back_normal_error_radians=0;
  bool retopo_uv_domain=false;
};
struct PortableRetopoNormal {
  std::shared_ptr<const Image> image;
  std::array<float,2> texture_offset{};
  double error_radians=0;
  bool uv_domain=false;
};
bool native_mtoon_back_surface(const TextureSetView &) noexcept;
std::optional<AffineTransform> texture_set_export_linear(const AffineTransform &,bool deformable,
                                                        std::span<const TextureSetView>);
PortableRetopoNormal compile_paired_core_normal(const TextureSetView &,TextureSetLimits &,bool required=true);
class RetopoMToonExport {
public:
  const TextureSetView &field() const noexcept { return field_; }
  bool requires_paired_normals() const;
  bool projected_polygon() const noexcept { return projected_polygon_; }
  static std::shared_ptr<const RetopoMToonExport> capture(const SculptObject &,
      const std::function<bool()> &);
  void authenticate(const ObjectSurface &,const TextureSetLimits &) const;
private:
  RetopoMToonExport()=default;
  uint64_t object_=0;
  bool projected_polygon_=false;
  TextureSetView field_;
  std::shared_ptr<const DeformationState> deformation_;
};
std::optional<PortableMToonSetPaint> compile_mtoon_set_paint(
    const TextureSetView &,const TextureSetExportField &,const MToonMaterial &,
    const TextureSetLimits &);
std::optional<PortableMToonSetPaint> compile_retopo_mtoon_paint(
    const TextureSetView &,const MToonMaterial &,TextureSetLimits &remaining,bool require_pair=false);
bool retopo_mtoon_uses_float(const TextureSetView &);
std::optional<TextureSetExportEmission> compile_retopo_mtoon_emission(
    const TextureSetView &,TextureSetLimits &remaining,bool require_pair=false);
struct MToonFloatPreview {
  TextureSetExportEmission emission;
  Image metal_rough;
  PortableMToonSetPaint paint;
};
std::optional<MToonFloatPreview> compile_editable_mtoon_float_preview(
    const TextureSetView &,const MToonMaterial &,TextureSetLimits &remaining);
// One REST geometry and deformation expansion for the entire mesh instance.
// Material ranges refer into one index stream; no per-material mesh/rig copies.
struct TextureSetExport {
  ObjectSurface surface;
  std::vector<Tangent> tangents;
  std::vector<PolygonRgba> colors;
 std::vector<SourceMorphChannels> morph_channels;
  std::vector<std::array<float,2>>paint_coordinates,normal_coordinates;
  std::vector<std::array<float,2>>core_normal_coordinates;
  std::vector<std::array<float,2>>mtoon_coordinates;
  std::vector<TextureSetExportField> fields;
  PortableRetopoNormal core_normal;
  size_t working_bound=0;
};
size_t texture_set_export_working_bound(const ObjectSurface &,
    const TextureSetLimits & = {}, bool measured_physical=false, bool editable_materials=false);
TextureSetExport compile_texture_set_export(const ObjectSurface &,
    const TextureSetLimits & = {}, bool measured_physical=false, bool editable_materials=false,
    bool paired_materials=false);
std::optional<TextureSetExport> compile_retopo_mtoon_export(const ObjectSurface &,
    TextureSetLimits &,bool require_pair);
} // namespace dome::detail
