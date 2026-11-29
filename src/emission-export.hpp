// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "emission-package.hpp"
#include "emission-exr-owned.hpp"
#include "emission-fallback-metrics.hpp"
#include "vrm1-emission-base.hpp"
#include <stdexcept>
namespace dome::detail {
// The immutable SculptObject owns the writable mesh for this raster's lifetime.
struct EmissionExportRaster {
 uint32_t resolution=0, version=0;
 size_t working_bytes=0;
 EmissionExrSource read;
};
EmissionExportRaster export_emission_raster(const SculptObject &,
    const std::function<bool()> &, bool authored_mtoon,bool prepared_source=false,bool source_coefficient=false);
struct Vrm1SourceEmissionAtlas {
 PaintSourceTexture texture;
 std::array<float,3> initial{},factor{};
 std::array<double,3> response{};
 float strength=1;
 ResolvedFallbackMetrics error;
};
class Vrm1IndependentEmissionRequired final : public std::invalid_argument {
public:
 using std::invalid_argument::invalid_argument;
};
struct Vrm1EmissionLayer {
 PaintSourceTexture coverage,emission;
 std::array<float,3> factor{};
 float strength=1;
 double maximum_linear_error=0,maximum_coverage_error=0;
 std::optional<double> maximum_base_error;
 std::array<double,3> source_peak{},paint_peak{},reference_peak{},linear_error{};
};
struct Vrm1ExpressionLayer;
struct Vrm1JointPaint {
 PaintSourceTexture color,overlap;
 double color_weight_error=0,emission_weight_error=0,base_error=0,hdr_error=0;
};
Vrm1JointPaint compile_vrm1_joint_paint(const Vrm1ExpressionLayer &,const Vrm1EmissionLayer &,
    size_t max_working_bytes,const std::function<bool()> &);
Vrm1EmissionLayer compile_vrm1_emission_layer(const SculptObject &,const Vrm1EmissionBase &,
    std::span<const std::array<float,3>> expression_targets,size_t max_working_bytes,
    const std::function<bool()> &);
Vrm1SourceEmissionAtlas compile_vrm1_source_emission_atlas(const SculptObject &,
    std::span<const std::array<float,3>> expression_targets,size_t max_working_bytes,
    const std::function<bool()> &);
EmissionInterchangeImage canonical_paint_emission_field(const SculptObject &,const std::function<bool()> &);
EmissionInterchangeImage native_paint_emission_field(const SculptObject &,const std::function<bool()> &);
EmissionInterchangeImage baked_emission_field(const SculptObject &,const std::function<bool()> &,bool authored_mtoon);
bool requires_native_emission_package(const Scene &,const std::function<bool()> & = {});
bool has_prepared_bake_material(const Scene &) noexcept;
bool prepared_vrm1_bake_material(const SculptObject &) noexcept;
class EmissionExportProof;
struct EmissionExportPrepared {
 std::vector<ObjectSurface> surfaces;
 std::vector<EmissionExportImage> images;
 std::vector<uint64_t> ids;
 bool authored_mtoon=false;
 bool streaming=false;
 std::shared_ptr<const EmissionExportProof> proof;
};
void validate_native_emission_surfaces(const EmissionExportPrepared &,const std::function<bool()> &);
bool matches_texture_set_emission_surface(const EmissionExportPrepared &,const ObjectSurface &);
bool matches_native_emission_surface(const EmissionExportPrepared &,const ObjectSurface &,const std::function<bool()> &);
EmissionExportPrepared prepare_emission_export(std::span<const ObjectSurface>,
 const NativeEmissionExport &,const std::function<bool()> &,bool authored_mtoon=false,
 bool independent_normal_roles=false);
void finish_emission_export(GltfDocument &,EmissionExportPrepared &,
 const NativeEmissionExport &,size_t,const std::function<bool()> &,bool attach_native=true);
}
