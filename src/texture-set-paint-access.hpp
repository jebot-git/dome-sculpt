// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "dome/texture-sets.hpp"
namespace dome {struct TextureSetResolutionOptions;struct TextureSetResolutionReport;}
namespace dome::detail {
struct PolygonSurfaceStage;
class RetopoTransfer;
class NativePaintSampling;
class SourceBakeNormalResolver;
struct TextureSetPaintAccess {
  static bool can_resize_raw(const PaintedMesh&) noexcept;
  static bool can_resize_unpainted(const PaintedMesh&) noexcept;
  static bool has_authored_layers(const PaintedMesh&) noexcept;
  static bool remesh_native_grid(const PaintedMesh&) noexcept;
  static bool grid_covered(const PaintedMesh&,size_t) noexcept;
  static std::shared_ptr<PaintedMesh> resize_unpainted(const PaintedMesh&,uint32_t,const TextureSetLimits&);
  static std::shared_ptr<PaintedMesh> resample_plain(const PaintedMesh&,const TextureSetResolutionOptions&,const TextureSetLimits&,TextureSetResolutionReport&,bool independent_images=false,const NativePaintSampling *retained_uv=nullptr,const TextureSetFieldSource *retained_field=nullptr);
  static void reproject_retopology(const PaintedMesh &from, PaintedMesh &replacement,
                                  RetopoTransfer &,bool prepared_normals=false,
                                  const TextureSetView *retained=nullptr,
                                  const SculptObject *source_object=nullptr,bool mapped_roles=false,bool paired_backfaces=false,
                                  const SourceBakeNormalResolver *prepared_toon_frames=nullptr,
                                  const SourceBakeNormalResolver *resolved_toon_frames=nullptr);
  static std::shared_ptr<const SourceMaterialBindings> reproject_retopology_roles(const PaintedMesh &from,
      PaintedMesh &replacement, const Material &, const std::shared_ptr<const SourceMaterialBindings> &, RetopoTransfer &,
      const SculptObject *framed_source=nullptr,const SculptObject *refined_base=nullptr,
      const SourceBakeNormalResolver *prepared_toon_frames=nullptr);
  static std::shared_ptr<const BakedNormalField> reproject_retopology_normals(
      const PaintedMesh &from,const SourceMaterialBindings &before,
      const PaintedMesh &replacement,const SourceMaterialBindings &after,RetopoTransfer &,
      const DeformationState *source_pose);
  static const std::shared_ptr<const TextureSetFaceDomain>& domain(const PaintedMesh&)noexcept;
  static std::shared_ptr<const void> raster_owner(const PaintedMesh&)noexcept;
  // Membership-required Paint7 payload. The domain is minted only by the
  // authenticated collection decoder; no standalone bool grants authority.
  static nlohmann::json encode(const PaintedMesh &,PaintImageArchive *,NormalSamplingArchive *,PaintSamplingArchive *);
  static std::shared_ptr<PaintedMesh> decode(const nlohmann::json &,const PaintImageArchive *,bool,
      const NormalSamplingArchive *,const PaintSamplingArchive *,const SourcePaintDecodeContext &,
      const std::shared_ptr<const TextureSetFaceDomain> &,const PaintedMesh*shared_raster=nullptr);
  static size_t snapshot_bytes(const PaintedMesh&);
  static bool same_current(const PaintedMesh&,const PaintedMesh&)noexcept;
  static bool stroke_structure(const PaintedMesh&,const PaintedMesh&)noexcept;
  static void swap_stroke(PaintedMesh&,PaintedMesh&);
  static bool valid_raster(const PaintedMesh&)noexcept;
  static size_t initial_raster_bytes(uint32_t);
  static std::shared_ptr<PaintedMesh> empty(std::shared_ptr<const TextureSetFaceDomain>,uint32_t,const TextureSetLimits&,
      const std::shared_ptr<const PaintSourceMaps> & = {});
  static size_t working_bytes(const PaintedMesh&,uint32_t resolution);
  // Source-backed read view only: actual subset membership and original
  // raster/attachment are independently authenticated, never inferred by UV.
  static bool valid_source_member(const PaintedMesh &member,const PaintedMesh &original,
      const std::shared_ptr<const TextureSetFaceDomain>&,
      const PaintedMesh *current_bake=nullptr)noexcept;
  static std::shared_ptr<const PaintedMesh> field_source_view(const PaintedMesh &member,
      const PaintedMesh &original,const std::shared_ptr<const TextureSetFaceDomain>&,
      const TextureSetLimits&,const PaintedMesh *current_bake=nullptr,const PaintedMesh *read_raster=nullptr);
  static std::shared_ptr<PaintedMesh> source_grid_prototype(const PaintedMesh &original,
      const std::shared_ptr<const TextureSetFaceDomain>&,uint32_t,const TextureSetLimits&);
  static void restore_source_bake(PaintedMesh &,const PaintedMesh &original,
                                  const TextureSetLimits & = {});
  static std::shared_ptr<PaintedMesh> bind_raster(const PaintedMesh&,
      std::shared_ptr<const TextureSetFaceDomain>,const PaintedMesh&,
      const TextureSetLimits&);
  static nlohmann::json encode_source_grid(const PaintedMesh&,
      const std::shared_ptr<const TextureSetFieldSource>&,PaintImageArchive*,
      NormalSamplingArchive*,PaintSamplingArchive*);
  static std::shared_ptr<PaintedMesh> decode_source_grid(const nlohmann::json&,
      const PaintImageArchive*,bool,const NormalSamplingArchive*,const PaintSamplingArchive*,
      const SourcePaintDecodeContext&,const PolygonSurfaceStage&,const PaintedMesh&,
      const std::shared_ptr<const TextureSetFaceDomain>& = {},
      const std::shared_ptr<const TextureSetFieldSource>& = {});
  static std::shared_ptr<PaintedMesh> bind(const PaintedMesh&,
      std::shared_ptr<const TextureSetFaceDomain>,uint32_t resolution,
      const TextureSetLimits&);
};
} // namespace dome::detail
