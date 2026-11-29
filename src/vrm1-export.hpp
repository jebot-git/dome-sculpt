// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "dome/vrm.hpp"
#include "vrm1-prepared-uv.hpp"
namespace dome::detail {
struct EmissionExportPrepared;
class Vrm1AuthoringCompilation;
struct Vrm1SourcePaint { bool emission=false,orm=false,color=false,metallic=false; };
std::optional<Vrm1SourcePaint> vrm1_source_paint(const SculptObject &,const std::function<bool()> &);
void prepare_vrm1_source_emission_view(const SculptObject &,ObjectSurface &,const std::function<bool()> &);
class Vrm1SourceEmission final {
  const ObjectSurface *surface_;
  const Mesh *writable_;
  unsigned resolution_;
  std::optional<PreparedVrm1Uv> uv_;
  Vrm1SourcePaint paint_;
  bool stationary_;
  Vrm1SourceEmission(const ObjectSurface &surface,const Mesh *writable,unsigned resolution,
      std::optional<PreparedVrm1Uv> uv,Vrm1SourcePaint paint,bool stationary)
      :surface_(&surface),writable_(writable),resolution_(resolution),uv_(uv),paint_(paint),stationary_(stationary){}
public:
  static Vrm1SourceEmission authenticate(const SculptObject &,const ObjectSurface &,
                                         std::optional<PreparedVrm1Uv>,std::span<const std::array<float,3>>,
                                         const std::function<bool()> &);
  bool matches(const ObjectSurface &surface) const {return surface_==&surface;}
  const Mesh *writable_mesh() const {return writable_;}
  unsigned resolution() const {return resolution_;}
  const std::optional<PreparedVrm1Uv> &uv() const {return uv_;}
  const Vrm1SourcePaint &paint() const {return paint_;}
  bool source_stationary() const {return stationary_;}
};
VrmExportReport export_vrm1_authoring(const Vrm1AuthoringCompilation &,
    const std::filesystem::path &,const VrmExportOptions &);
VrmExportReport export_vrm1(const std::vector<ObjectSurface> &,
                            const nlohmann::json &original,
                            const std::filesystem::path &,
                            const VrmExportOptions &,EmissionExportPrepared * = nullptr);
}
