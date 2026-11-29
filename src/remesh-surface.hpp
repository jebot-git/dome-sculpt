// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "dome/mesh-processing.hpp"
#include "retopo-surface-device.hpp"
#include <vector>

namespace dome::detail {
struct RemeshProjection {
  // A speculative point may have no hit. Its topology owner decides if the
  // candidate is actually reached before charging visits or reporting a miss.
  std::optional<SurfaceHit> hit;
  uint32_t visits;
};

class RemeshSurface {
  const SurfaceQuery &source_;
  const std::span<const uint32_t> charts_;
  const std::span<const Vec3> normals_;
  std::unique_ptr<retopo_surface::ChartQuery> device_;
  std::vector<retopo_surface::ChartHit> device_hits_;
public:
  RemeshSurface(const SurfaceQuery &source,std::span<const uint32_t> charts,std::span<const Vec3> normals):
      source_(source),charts_(charts),normals_(normals){}
  void project(std::span<const retopo_surface::ChartPoint>,std::span<RemeshProjection>,
               uint32_t triangle_budget,const std::function<bool()> &cancelled);
};
}
