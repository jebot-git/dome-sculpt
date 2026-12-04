// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "dome/polygon-scene.hpp"
namespace dome {
// One source-capture seam for topology conversion and explicit strict-UV color
// preparation. Every direct origin retains its own complete prior authority.
std::shared_ptr<const PolygonOrigin>
capture_polygon_origin(const SculptObject &, CanvasTransform);
std::shared_ptr<const PolygonOrigin> capture_polygon_origin(const Scene &,uint64_t);
std::shared_ptr<const PolygonOrigin> capture_polygon_origin(const SculptObject &,CanvasTransform,
    std::shared_ptr<const SourcePlacementCapsule>);
// Pure atlas preparation for a fresh unpainted authority. Stable logical vertex
// and corner identities survive UV seam splits in its packed derivative.
PolygonMesh prepare_unpainted_polygon_atlas(const PolygonMesh &,uint32_t,
    const std::function<bool()> & = {}, std::span<const uint32_t> face_charts = {});
PolygonMesh pack_projected_polygon_atlas(const PolygonMesh &,std::span<const std::array<float,2>>,
    std::span<const uint32_t> face_charts,uint32_t resolution,const std::function<bool()> &cancelled);
PolygonMesh replace_polygon_ordered_uvs(const PolygonMesh &,
    std::span<const std::array<float,2>>,const PolygonLimits &);
bool polygon_conversion_required(const SculptObject &);
// Refined sources and their accepted polygon derivatives share a writable
// paint grid. The detached conversion authenticates the actual source roles.
bool polygon_refined_paint_atlas(const SculptObject &);
struct PolygonWorkspaceSource {
  PolygonMesh topology;
  std::shared_ptr<const PolygonColorField> colors;
};
PolygonMesh evaluate_polygon_source_topology(const PolygonAuthority &,const Mesh &rest,
    const Mesh &posed,const PolygonLimits & = {});
PolygonWorkspaceSource
prepare_polygon_workspace_source(const SculptObject &, bool convert_source,
                                 const std::function<bool()> & = {});
void adopt_polygon_edit(Scene &, uint64_t, const PolygonMesh &,
                        std::shared_ptr<const PolygonColorField>,
                        const SculptObject &original,
                        CanvasTransform original_world, bool convert_source,
                        const std::function<bool()> & = {});

// Captures the real initial placement capsule, including affine/group owners.
// Current placement may legitimately advance during a held-object edit.
void adopt_polygon_edit(Scene &,uint64_t,const PolygonMesh &,
                        std::shared_ptr<const PolygonColorField>,
                        const Scene &original_scene,bool convert_source,
                        const std::function<bool()> & = {});

PolygonMesh
prepare_polygon_workspace_topology(const SculptObject &, bool convert_source,
                                   const std::function<bool()> & = {});
void adopt_polygon_edit(Scene &, uint64_t, const PolygonMesh &,
                        const SculptObject &original,
                        CanvasTransform original_world, bool convert_source,
                        const std::function<bool()> & = {});
struct PolygonUvDerivative {
  std::shared_ptr<const PolygonAuthority> authority;
  Mesh mesh;
  std::vector<uint32_t> source_vertices;
};
PolygonUvDerivative
prepare_polygon_uv_derivative(const SculptObject &, const Mesh &,
                              std::span<const uint32_t> source_vertices,
                              const std::function<bool()> & = {});
void restore_polygon_origin(Scene &, uint64_t,
                            const std::function<bool()> & = {});
} // namespace dome
