// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <cstddef>
#include <functional>
#include <nlohmann/json_fwd.hpp>

namespace dome::detail {
struct GltfDocument;
// Converts the fully emitted and authenticated native VRoid creator view.
// The native Scene and its immutable legacy source are separate owners.
void convert_creator_vrm1(GltfDocument &, size_t max_output_bytes,
                          const std::function<bool()> &cancelled,
                          const nlohmann::json *publication = nullptr);
}
