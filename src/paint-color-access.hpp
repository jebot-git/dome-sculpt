// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "dome/color-preparation.hpp"
#include <span>
namespace dome {
struct PaintColorPreparationResult {
  std::shared_ptr<PaintedMesh> paint;
  ColorPreparationReceipt receipt;
};
struct PaintColorProjectionResult {
  std::shared_ptr<const PaintColorProjection> projection;
  uint64_t projected_texels=0;
  uint64_t raster_samples=0;
};
struct SourceColorPreparationAccess {
  // Rebuild only the static raw color field in an adopted writable UV domain.
  // Existing resolved PBR layer and baked pixels must not be multiplied again.
  static PaintColorProjectionResult project(
      const PaintedMesh &,std::span<const std::array<float,4>>,
      const ColorPreparationOptions &);
  static PaintColorProjectionResult project_uv(
      const PaintedMesh &,const Mesh &,std::span<const std::array<float,4>>,
      const ColorPreparationOptions &,uint64_t max_raster_samples);
  static PaintColorPreparationResult prepare(
      const PaintedMesh &,std::span<const std::array<float,4>>,
      const Material &,const ColorPreparationOptions &,
      SourceColorField=SourceColorField::OriginalAccessor,
      std::shared_ptr<const PaintColorProjection> retained_projection={});
};
struct SourceUvBakeInput;
struct SourceUvBakeOptions;
struct SourceUvAdoption;
namespace detail {
SourceUvAdoption resolve_source_color_atlas(const SourceUvBakeInput &,const SourceUvBakeOptions &);
}
} // namespace dome
