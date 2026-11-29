// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <array>
#include <functional>
#include <optional>
#include <span>
#include <nlohmann/json_fwd.hpp>

namespace dome {struct Image;struct SculptObject;}
namespace dome::detail {
struct PreparedVrm1Uv {
  std::array<float,2> scale{1,1},offset{};
  std::array<bool,2> invariant{};
  bool identity()const noexcept {return scale==std::array{1.f,1.f}&&offset==std::array{0.f,0.f};}
};
std::optional<PreparedVrm1Uv> prepared_vrm1_uv(const nlohmann::json &document,int material,
    const std::function<bool()> &cancelled);
void require_prepared_vrm1_uv_sources(const SculptObject &,const nlohmann::json &source,
    const PreparedVrm1Uv &,const std::function<bool()> &cancelled);
bool painted_vrm1_emission_source_stationary(const SculptObject &,const PreparedVrm1Uv &,
    std::span<const std::array<float,3>> emission_targets,const std::function<bool()> &cancelled);
void require_prepared_vrm1_uv_image(const Image &,const PreparedVrm1Uv &,
    const std::function<bool()> &cancelled);
void bind_prepared_vrm1_uv(nlohmann::json &texture,const PreparedVrm1Uv &,
    unsigned atlas_coordinate,unsigned carrier_coordinate);
}
