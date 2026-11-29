// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "dome/material-bindings.hpp"
#include "dome/material-visibility.hpp"
#include <algorithm>

namespace dome::detail {

inline bool mtoon_shared_shade(const SourceMaterialBindings &binding) {
  const auto base=size_t(MToonSlot::Base), shade=size_t(MToonSlot::Shade);
  const auto &a=binding.roles[base], &b=binding.roles[shade];
  const auto &x=binding.material.textures[base], &y=binding.material.textures[shade];
  return a.image && a.image==b.image && a.wrap_s==b.wrap_s && a.wrap_t==b.wrap_t &&
      a.min_filter==b.min_filter && a.mag_filter==b.mag_filter &&
      mtoon_coordinate(x,7)==mtoon_coordinate(y,7) &&
      (binding.material.version()==MToonVersion::V0 ||
       (x.offset==y.offset && x.scale==y.scale && x.rotation==y.rotation));
}

struct MToonBakeShadeFactors {
  std::array<float,3> atlas, neutral;
};

inline MToonBakeShadeFactors mtoon_bake_shade_factors(const SourceMaterialBindings &binding,
    const std::array<float,4> &base_color) {
  const auto value=binding.material.parameters.shade_color;
  const std::array shade{value.x,value.y,value.z};
  MToonBakeShadeFactors result;
  for(size_t channel=0;channel<shade.size();++channel){
    // The source and premultiplied paint are unit-range. Scaling by the
    // native base fits their sum after the paint's base division. A larger
    // neutral shade also fits whenever the usual static atlas fits.
    const float base=base_color[channel];
    result.atlas[channel]=std::max(shade[channel],base!=0?base:1.f);
    result.neutral[channel]=shade[channel]/result.atlas[channel];
  }
  return result;
}

} // namespace dome::detail
