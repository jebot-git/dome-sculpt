// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <algorithm>

namespace dome::detail {
// A VRM factor can drive one spatial field. Fixed paint must be proportional
// to that field wherever the channel also responds to an expression.
struct PortableExpressionBasis {
  float sample_source=0, sample_fixed=0, maximum_source=0;
  bool fixed_without_source=false;

  bool include(float source,float fixed) noexcept {
    if(source==0){
      fixed_without_source|=fixed!=0;
      return maximum_source==0||!fixed_without_source;
    }
    if(sample_source==0){sample_source=source;sample_fixed=fixed;}
    maximum_source=std::max(maximum_source,source);
    // A binary64 product is exact for these finite binary32 inputs.
    return !fixed_without_source&&double(fixed)*sample_source==double(sample_fixed)*source;
  }
};
}
