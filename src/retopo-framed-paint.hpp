// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "retopo-transfer.hpp"
#include "source-bake-normal.hpp"

namespace dome::detail {
struct RetopoPreparedNormals {
  SourceBakeNormalResolver intrinsic, active_bake;
};
bool retopology_mapped_pbr(const PaintedMesh &,const std::shared_ptr<const SourceMaterialBindings> &);
bool prepared_retopology_mtoon(const SculptObject &) noexcept;
RetopoPreparedNormals capture_prepared_retopology_normals(const SculptObject &,const AffineTransform &,
    const std::function<bool()> &cancelled);
std::shared_ptr<const SourceMaterialBindings> reproject_framed_retopology_paint(
    const SculptObject &,PaintedMesh &,RetopoTransfer &,const RetopoPreparedNormals &);
} // namespace dome::detail
