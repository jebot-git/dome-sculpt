// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "dome/vrm.hpp"
#include "vrm1-prepared-uv.hpp"
namespace dome::detail {
struct EmissionExportPrepared;
class Vrm1AuthoringCompilation;
enum class Vrm1SourceEmissionMode { Unsupported, Original, Painted };
Vrm1SourceEmissionMode vrm1_source_emission_mode(const SculptObject &,const std::function<bool()> &);
void prepare_vrm1_source_emission_view(const SculptObject &,ObjectSurface &,const std::function<bool()> &);
class Vrm1SourceEmission final {
  const ObjectSurface *surface_;
  const Mesh *writable_;
  unsigned resolution_;
  std::optional<PreparedVrm1Uv> uv_;
  bool stationary_;
  Vrm1SourceEmission(const ObjectSurface &surface,const Mesh *writable,unsigned resolution,
      std::optional<PreparedVrm1Uv> uv,bool stationary)
      :surface_(&surface),writable_(writable),resolution_(resolution),uv_(uv),stationary_(stationary){}
public:
  static Vrm1SourceEmission authenticate(const SculptObject &,const ObjectSurface &,
                                         std::optional<PreparedVrm1Uv>,std::span<const std::array<float,3>>,
                                         const std::function<bool()> &);
  bool matches(const ObjectSurface &surface) const {return surface_==&surface;}
  const Mesh *writable_mesh() const {return writable_;}
  unsigned resolution() const {return resolution_;}
  const std::optional<PreparedVrm1Uv> &uv() const {return uv_;}
  bool source_stationary() const {return stationary_;}
};
VrmExportReport export_vrm1_authoring(const Vrm1AuthoringCompilation &,
    const std::filesystem::path &,const VrmExportOptions &);
VrmExportReport export_vrm1(const std::vector<ObjectSurface> &,
                            const nlohmann::json &original,
                            const std::filesystem::path &,
                            const VrmExportOptions &,EmissionExportPrepared * = nullptr);
}
