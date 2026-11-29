// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "dome/emission-native.hpp"
#include "dome/source-maps.hpp"
#include "gltf-document.hpp"
#include "source-paint-export.hpp"
#include "vrm1-prepared-uv.hpp"
namespace dome::detail {
class CanonicalPaintSampling;
constexpr size_t emission_dense_bytes = 128u * 1024 * 1024;
constexpr size_t emission_stream_pixels = 16u * 1024 * 1024;
Scene emission_export_subset(const Scene &,std::span<const uint64_t>);
struct EmissionExportImage {
 struct Expression {
  std::array<float,3> initial{};
  std::array<bool,3> animated{};
 };
 uint64_t object=0;
 int node=-1,material=-1;
 EmissionInterchangeImage image;
 float fallback_strength=1;
 // Legacy metrics retain their original F32 calculation before conversion.
 // Resolved fallback2 measures in binary64, including dimensionless ratios
 // far beyond F32 when the real source is a positive F32 subnormal.
 double maximum_absolute_error=0,maximum_relative_error=0;
 bool authored_mtoon=false; // Resolved fallback2's actual source-view contract.
 std::optional<Expression> expression;
 std::array<float,3> fallback_factor{1,1,1};
 size_t erased_nonzero_samples=0;
 // Genuine native32 field; legacy images retain their implicit UV0 meaning.
 bool native_paint_domain=false;
 std::shared_ptr<const Mesh> prepared_source_mesh;
 std::shared_ptr<const BakedTextures> prepared_mtoon_bake;
 PaintSourceTexture prepared_mtoon_shade;
 PaintSourceTexture prepared_mtoon_color,prepared_mtoon_normal,prepared_mtoon_back_normal;
 std::optional<PreparedBaseColor> base_expression;
 std::optional<PreparedVrm1Uv> prepared_uv;
 // Editable GLB can carry a genuine second normal role as a material variant.
 PaintSourceTexture prepared_core_normal;
 unsigned texcoord=0;
 std::optional<uint32_t> texture_set;
 // Package4 only: actual independently authenticated canonical writable owner.
 std::shared_ptr<const CanonicalPaintSampling> canonical_paint_domain;
};
void attach_native_emission(GltfDocument &,const NativeEmissionExport &,
                            std::span<const uint64_t> exported_objects,
                            std::span<const EmissionExportImage>,size_t max_bytes,
                            const std::function<bool()> &cancelled={}, bool streaming=false);
}
