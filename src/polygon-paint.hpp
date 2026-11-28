// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "dome/paint.hpp"
namespace dome {
class AffineTransform;
struct SculptObject;
struct SourcePaintOptions;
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
    std::shared_ptr<const PaintSourceMaps>,const PaintSurfaceOptions &);
// Certifies the writable UV footprint and the original face for each texel.
std::shared_ptr<PaintedMesh> refined_paint_geometry(const PaintedMesh &,Mesh,
    std::span<const uint32_t> parent_faces,const PaintSurfaceOptions &);
std::shared_ptr<PaintedMesh> refined_source_paint_geometry(const PaintedMesh &,
    const PaintedMesh &prepared,const SourcePaintOptions &,
    std::span<const uint32_t> parent_faces);
namespace detail {
std::shared_ptr<const PaintSourceMaps> resolve_polygon_source_maps(const SculptObject &,
    const AffineTransform &,const std::function<bool()> &);
}
} // namespace dome
