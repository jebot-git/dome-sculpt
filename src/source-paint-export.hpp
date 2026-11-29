// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "dome/mtoon.hpp"
#include "dome/scene.hpp"
#include "dome/source-maps.hpp"
#include "vrm1-prepared-uv.hpp"
#include <stdexcept>

namespace dome::detail {
struct EmissionExportImage;
struct PreparedBaseColor {
 std::shared_ptr<const Image> atlas;
 std::array<float,4> initial{},neutral{1,1,1,1},response{};
};
struct BaseColorMaskRange { double minimum_factor,maximum_factor; float cutoff; };
struct Vrm1PaintedOrm {
 PaintSourceTexture texture;
 double linear_error=0;
};
struct Vrm1BaseColorRange {
 std::array<double,4> minimum,maximum;
 size_t bindings=0;
};
struct Vrm1PaintedColorResponse {
 std::array<float,4> initial,neutral{1,1,1,1};
 std::array<double,4> slope{};
};
struct Vrm1PaintedColor {
 PaintSourceTexture base,shade;
 std::array<float,3> shade_divisor{1,1,1};
 double linear_error=0;
 std::optional<Vrm1PaintedColorResponse> response;
};
struct Vrm1IndependentColorRequired : std::invalid_argument {
 using std::invalid_argument::invalid_argument;
};
Vrm1PaintedColor compile_vrm1_painted_color(const SculptObject &,const ObjectSurface &,
    const std::optional<PreparedVrm1Uv> &,MToonAlpha,float alpha_cutoff,
    const std::optional<Vrm1BaseColorRange> &,
    size_t max_working_bytes,const std::function<bool()> &);
Vrm1PaintedOrm compile_vrm1_painted_orm(const SculptObject &,const PaintSourceTexture &,
    const std::optional<PreparedVrm1Uv> &,size_t max_working_bytes,const std::function<bool()> &);
PreparedBaseColor prepare_baked_base_color_expression(const SculptObject &,const Image &,
    std::array<float,4> initial,std::array<bool,4> animated,std::optional<BaseColorMaskRange>,
    const std::function<bool()> &);
bool prepared_mtoon_back_surface(const SculptObject &);
enum class SourcePaintExport { Factors, Standard, StandardHdr, AuthoredRoles };
// StandardHdr compiles the non-emission channels. The HDR field supplies its
// own portable emissive image and binding after core material compilation.
void source_paint_export(const PaintedMesh &,ObjectSurface &,
    const std::function<bool()> &cancelled={},SourcePaintExport mode=SourcePaintExport::Factors);
PaintSourceTexture source_baked_hdr_export(const SculptObject &,ObjectSurface &,const std::function<bool()> &,
                                           PaintSourceTexture *core_normal=nullptr);
void prepared_bake_hdr_export(const SculptObject &,ObjectSurface &,EmissionExportImage &,
                              const std::function<bool()> &);
std::vector<ObjectSurface> prepare_standard_glb_surfaces(const Scene &,const std::function<bool()> &);
}
