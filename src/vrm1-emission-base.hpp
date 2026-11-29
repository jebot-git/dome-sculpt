// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "vrm1-prepared-uv.hpp"
#include <cstddef>
#include <cstdint>

namespace dome { struct PaintSourceTexture; }
namespace dome::detail {
struct Vrm1EmissionBase {
  std::array<uint8_t,3> constant{255,255,255};
  bool project=false;
  const Image *painted=nullptr;
  double painted_error=0;
};
std::optional<Vrm1EmissionBase> vrm1_emission_layer_base(const SculptObject &,
    const std::optional<PreparedVrm1Uv> &,const std::function<bool()> &cancelled);
double project_vrm1_emission_base(const SculptObject &,Image &,
    const std::function<void(size_t)> &reserve,const std::function<bool()> &cancelled);
double project_vrm1_orm_source(const SculptObject &,const PaintSourceTexture &,Image &,
    const std::function<void(size_t)> &reserve,const std::function<bool()> &cancelled);
double project_vrm1_color_source(const SculptObject &,const PaintSourceTexture &,Image &,bool opaque,
    const std::function<void(size_t)> &reserve,const std::function<bool()> &cancelled);
}
