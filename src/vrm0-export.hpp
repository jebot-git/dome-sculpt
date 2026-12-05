// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "dome/vrm.hpp"

namespace dome::detail {
class NativeAuthoringCapture;
VrmExportReport export_vrm0_authoring(const NativeAuthoringCapture &, const std::filesystem::path &,
                                      const VrmExportOptions &);
}
