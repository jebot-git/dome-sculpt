// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "dome/paint.hpp"
namespace dome {
struct SourcePaintOptions;
// Keep the same physical UV tile domain, every layer/channel/ID and immutable
// source/bake payload. Caller owns explicit conversion of any external source
// accessor/frame authority before adopting the new geometric derivative.
std::shared_ptr<PaintedMesh>
polygon_paint_geometry(const PaintedMesh &, Mesh,
                       const PaintSurfaceOptions & = {});
// Certifies the writable UV footprint and the original face for each texel.
std::shared_ptr<PaintedMesh> refined_paint_geometry(const PaintedMesh &,Mesh,
    std::span<const uint32_t> parent_faces,const PaintSurfaceOptions &);
std::shared_ptr<PaintedMesh> refined_source_paint_geometry(const PaintedMesh &,
    const PaintedMesh &prepared,const SourcePaintOptions &,
    std::span<const uint32_t> parent_faces);
} // namespace dome
