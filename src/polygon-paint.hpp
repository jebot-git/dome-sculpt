// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "dome/paint.hpp"
namespace dome {
class AffineTransform;
struct SculptObject;
struct SourcePaintOptions;
namespace detail {
struct PolygonPaintConversion {
  std::shared_ptr<const PaintSourceMaps> maps;
  // Baked detail in the original chart's geometric UV0 frame, aligned with
  // its existing coverage grid. The edited raster encodes this in its Mikk
  // frame before the replacement Bake is installed.
  std::vector<Vec3> baked_directions;
};
}
// Keep the same physical UV tile domain, every layer/channel/ID and immutable
// source/bake payload. Caller owns explicit conversion of any external source
// accessor/frame authority before adopting the new geometric derivative.
std::shared_ptr<PaintedMesh>
polygon_paint_geometry(const PaintedMesh &, Mesh,
                       const PaintSurfaceOptions & = {});
// Explicit source conversion has already resolved its sampled roles to the
// existing writable atlas. Preserve the current sparse paint and replace the
// old independently indexed texture roles.
std::shared_ptr<PaintedMesh> polygon_paint_geometry(const PaintedMesh &,Mesh,
    detail::PolygonPaintConversion,const PaintSurfaceOptions &);
// Certifies the writable UV footprint and the original face for each texel.
std::shared_ptr<PaintedMesh> refined_paint_geometry(const PaintedMesh &,Mesh,
    std::span<const uint32_t> parent_faces,const PaintSurfaceOptions &);
std::shared_ptr<PaintedMesh> refined_source_paint_geometry(const PaintedMesh &,
    const PaintedMesh &prepared,const SourcePaintOptions &,
    std::span<const uint32_t> parent_faces);
namespace detail {
PolygonPaintConversion resolve_polygon_source_maps(const SculptObject &,
    const AffineTransform &,const std::function<bool()> &,bool project_base_color=true);
}
} // namespace dome
