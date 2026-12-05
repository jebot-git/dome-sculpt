// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "dome/math.hpp"
#include <optional>
#include <memory>
#include <vector>
#include <nlohmann/json_fwd.hpp>

namespace dome {
struct ImportedVrmSpringCollider {
  uint32_t node;
  Vec3 offset;
  std::optional<Vec3> tail;
  float radius;
};

struct ImportedVrmSpringJoint {
  uint32_t node;
  float hit_radius = 0, stiffness = 1, gravity_power = 0, drag = .5f;
  Vec3 gravity{0, -1, 0};
};

struct ImportedVrmSpringSegment {
  ImportedVrmSpringJoint head;
  // VRM 0.0 leaves use a virtual tail along the last rest segment.
  std::optional<uint32_t> tail;
};

struct ImportedVrmSpringChain {
  std::optional<uint32_t> center;
  std::vector<ImportedVrmSpringSegment> segments;
  std::vector<uint32_t> collider_groups;
};

struct ImportedVrmSpringBone {
  std::vector<ImportedVrmSpringCollider> colliders;
  std::vector<std::vector<uint32_t>> collider_groups;
  std::vector<ImportedVrmSpringChain> chains;
  std::shared_ptr<const nlohmann::json> vrm1_source;
  size_t storage_bytes() const;
};
}
