// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "vrm-spring-preview.hpp"

namespace dome::detail {
uint64_t creator_spring_instance(const Scene &, const SculptObject &);
void preview_creator_springs(const Scene &, std::optional<Scene> &, VrmSpringScenePreview &,
    uint64_t instance, double seconds, const std::function<bool()> &cancelled);
}
