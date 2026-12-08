// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "source-rest-graph.hpp"

namespace dome::detail {
struct CreatorRigPreviewPlan;
// A worker-owned simulation for one original source instance. Its Verlet
// history never enters the authored scene, undo journal or file archives.
class VrmSpringPreview {
public:
  SourceRestPose step(const SourceRestGraph &, SourceRestPose input,
      const AffineTransform &instance_world, double seconds,
      const std::function<bool()> &cancelled = {}, const ImportedVrmSpringBone *refitted = nullptr);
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

struct VrmSpringScenePreview {
  std::map<uint64_t, VrmSpringPreview> solvers;
  std::map<uint64_t, std::shared_ptr<const CreatorRigPreviewPlan>> creators;
  void clear() { solvers.clear(); creators.clear(); }
};
std::optional<Scene> vrm_spring_preview(const Scene &, VrmSpringScenePreview &, double seconds,
    const std::function<bool()> &cancelled = {}, uint64_t instance = 0);
uint64_t vrm_spring_instance(const Scene &, const SculptObject &);
}
