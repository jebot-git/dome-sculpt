// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "dome/document.hpp"

namespace dome::detail {
uint64_t vrm1_visibility_instance(const Scene &, const SculptObject &);

class Vrm1VisibilityPreview {
public:
  Vrm1VisibilityPreview(const Scene &, uint64_t instance, VrmVisibilityMode,
                       const std::function<bool()> &cancelled);
  void apply(MeshSnapshot &, size_t first_range, const Scene &, uint64_t object,
             size_t packed_offset, std::span<const uint32_t> packed_vertices,
             const std::function<bool()> &cancelled) const;
  const std::optional<CanvasTransform> &head_camera() const { return camera_; }

private:
  struct Member {
    bool hidden = false, skin_auto = false;
    std::shared_ptr<const SourceNodePlacement> source;
  };
  std::map<uint64_t, Member> members_;
  std::vector<uint8_t> head_nodes_;
  std::optional<CanvasTransform> camera_;
};
}
