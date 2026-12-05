// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "vrm1-spring-edit.hpp"
#include <nlohmann/json_fwd.hpp>
#include <optional>

namespace dome {
class Document;
struct ImportedAsset;
void edit_vrm_springs_dialog(Document &);
void edit_vrm_spring_structure_dialog(Document &);
void edit_vrm_constraints_dialog(Document &);
void edit_vrm_view_dialog(Document &);
namespace detail {
std::optional<nlohmann::json> vrm_spring_structure_dialog(const nlohmann::json &, const ImportedAsset &,
                                                         VrmSpringEndpoints &);
}
}
