// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <functional>
#include <optional>

namespace dome {
struct ImportedAsset;
namespace detail {
std::optional<size_t> pick_vrm_source_node(const char *title, int width, int row,
    const ImportedAsset &, const std::function<bool(size_t)> &eligible, bool world = false);
}
}
