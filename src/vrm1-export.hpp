// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "dome/vrm.hpp"
namespace dome::detail {
struct EmissionExportPrepared;
class Vrm1AuthoringCompilation;
bool can_retain_vrm1_source_emission(const SculptObject &,const std::function<bool()> &);
void prepare_vrm1_source_emission_view(const SculptObject &,ObjectSurface &,const std::function<bool()> &);
class Vrm1SourceEmission final {
  const ObjectSurface *surface_;
  explicit Vrm1SourceEmission(const ObjectSurface &surface):surface_(&surface){}
public:
  static Vrm1SourceEmission authenticate(const SculptObject &,const ObjectSurface &,
                                         const std::function<bool()> &);
  bool matches(const ObjectSurface &surface) const {return surface_==&surface;}
};
VrmExportReport export_vrm1_authoring(const Vrm1AuthoringCompilation &,
    const std::filesystem::path &,const VrmExportOptions &);
VrmExportReport export_vrm1(const std::vector<ObjectSurface> &,
                            const nlohmann::json &original,
                            const std::filesystem::path &,
                            const VrmExportOptions &,EmissionExportPrepared * = nullptr);
}
