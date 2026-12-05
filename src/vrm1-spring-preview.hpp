// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "source-rest-graph.hpp"

namespace dome::detail {
// A worker-owned simulation for one original source instance. Its Verlet
// history never enters the authored scene, undo journal or file archives.
class Vrm1SpringPreview {
public:
  SourceRestPose step(const SourceRestGraph &, SourceRestPose input,
      const AffineTransform &instance_world, double seconds,
      const std::function<bool()> &cancelled = {});
private:
  struct Tail {
    AffineVector previous, current;
    bool initialized = false;
  };
  std::weak_ptr<const CreatorSourceModel> model_;
  uint64_t instance_ = 0;
  std::vector<int> parents_;
  std::vector<RigMatrix> rest_local_;
  std::vector<Tail> tails_;
};

using Vrm1SpringScenePreview = std::map<uint64_t, Vrm1SpringPreview>;
std::optional<Scene> vrm1_spring_preview(const Scene &, Vrm1SpringScenePreview &, double seconds,
    const std::function<bool()> &cancelled = {}, uint64_t instance = 0);
uint64_t vrm1_spring_instance(const Scene &, const SculptObject &);
}
