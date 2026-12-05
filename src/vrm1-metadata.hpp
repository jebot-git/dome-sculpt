// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <array>
#include <functional>
#include <map>
#include <memory>
#include <span>
#include <nlohmann/json.hpp>
namespace dome {
struct ImportedVrmConstraint;
struct ImportedVrmSpringBone;
struct ImportedNode;
}
namespace dome::detail {
nlohmann::json read_vrm_source_json(std::span<const uint8_t>, const std::function<bool()> &cancelled);
inline constexpr const char *vrm1_view_fields[] = {"firstPerson", "lookAt"};
void validate_vrm1_meta(const nlohmann::json &, size_t image_count,
                        const std::function<bool()> &cancelled = {});
inline constexpr std::array<double, 3> vrm1_default_head_offset{0., .06, 0.};
inline constexpr const char *vrm1_look_at_ranges[] = {"rangeMapHorizontalInner", "rangeMapHorizontalOuter",
    "rangeMapVerticalUp", "rangeMapVerticalDown"};
void validate_vrm1_view(const nlohmann::json &, std::span<const ImportedNode>,
                        const std::function<bool()> &cancelled = {});
std::shared_ptr<ImportedVrmSpringBone> compile_vrm1_springs(
    const nlohmann::json &, std::span<const ImportedNode>,
    const std::function<bool()> &cancelled = {}, std::span<const int> endpoint_parents = {});
// Each source mesh NODE can emit multiple primitive leaves. VRM1 expression
// and first-person binds address nodes, unlike VRM0's mesh identities.
struct Vrm1SurfaceIdentity {
  int node = -1;
  std::vector<int> morph_targets;
};
struct Vrm1IdentityMap {
  std::vector<int> nodes, images;
  std::vector<std::vector<Vrm1SurfaceIdentity>> surfaces;
  std::vector<std::vector<int>> materials;
};
void validate_vrm1_metadata(const nlohmann::json &source,
                            const std::function<bool()> &cancelled = {},
                            bool standard_export = false,
                            std::vector<ImportedVrmConstraint> *constraints_out = nullptr,
                            std::shared_ptr<const ImportedVrmSpringBone> *springs_out = nullptr,
                            std::shared_ptr<const nlohmann::json> *view_out = nullptr);
// Returns the versioned root extensions. Node constraints are remapped onto
// the emitted original endpoints separately, never onto generated mesh leaves.
nlohmann::json remap_vrm1_metadata(const nlohmann::json &source,
                                   const Vrm1IdentityMap &,
                                   const std::function<bool()> &cancelled = {});
void remap_vrm1_constraints(nlohmann::json &output,
                            const nlohmann::json &source,
                            const Vrm1IdentityMap &,
                            const std::function<bool()> &cancelled = {});
} // namespace dome::detail
