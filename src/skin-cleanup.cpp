// SPDX-License-Identifier: GPL-3.0-or-later
#include "dome/weight-authoring.hpp"
#include "geometry-weight-authoring.hpp"
#include "weight-cleanup-device.hpp"
#ifdef DOME_WEIGHT_CLEANUP_REFERENCE
#include "surface-ray-kernel.hpp"
#include "weight-cleanup-kernel.hpp"
#endif

namespace dome {
size_t clean_skin_weights(Scene &scene, uint64_t id, WeightLimits limits, std::span<const uint8_t> locks,
                          const std::function<bool()> &cancelled) {
  using namespace detail::weight_cleanup;
  auto &object = scene.object(id);
  const auto &deformation = object.deformation;
  if (!object.visible || object.locked || !object.mesh_active || !object.painted ||
      !deformation || !deformation->skeleton || !deformation->skin)
    throw std::invalid_argument("Select a visible, unlocked skinned mesh");
  const auto bones = deformation->skeleton->bones.size();
  if (!bones || bones > 256 || !limits.max_influences || limits.max_influences > max_influences ||
      !std::isfinite(limits.prune) || limits.prune < 0 || limits.prune >= 1 ||
      (!locks.empty() && locks.size() != bones) || std::ranges::any_of(locks, [](uint8_t lock) { return lock > 1; }))
    throw std::invalid_argument("Invalid skin cleanup options");
  const auto &source = deformation->skin->vertices;
  if (source.empty() || source.size() > 2'000'000 || source.size() != object.painted->mesh().positions.size())
    throw std::invalid_argument("Skin cleanup requires one weight row per rest vertex");

  detail::weight_surface::Budget work{0, 3'000'000'000, cancelled};
  const auto stop = [&] {
    if (cancelled && cancelled()) throw std::runtime_error("Skin cleanup cancelled");
  };
  detail::geometry_weight_authoring::Bytes bytes{0, 256u * 1024u * 1024u};
  detail::geometry_weight_authoring::deformation_copy_bytes(*deformation, bytes, work);
  bytes.add(source.size(), sizeof(VertexWeights) + 32);
  for (const auto &vertex : source) {
    work.step(1 + vertex.size());
    bytes.add(std::min<size_t>(vertex.size(), limits.max_influences), sizeof(Influence));
  }
  const std::array<uint8_t, 256> unlocked{};
  if (locks.empty()) locks = std::span(unlocked).first(bones);
  std::vector<Influence> packed;
  packed.reserve(batch_rows * max_influences);
  std::vector<Row> rows;
  rows.reserve(batch_rows);
  SkinWeights result;
  result.vertices.reserve(source.size());
  stop();
#ifndef DOME_WEIGHT_CLEANUP_REFERENCE
  auto device = upload(locks);
#endif
  size_t changed = 0;
  for (size_t first = 0; first < source.size(); first += batch_rows) {
    stop();
    const auto count = std::min(batch_rows, source.size() - first);
    rows.clear();
    packed.clear();
    for (const auto &vertex : std::span(source).subspan(first, count)) {
      if (vertex.empty() || vertex.size() > max_influences || std::ranges::any_of(vertex, [bones](const auto &value) {
            return value.joint >= bones || !std::isfinite(value.weight) || value.weight <= 0 || value.weight > 1;
          }))
        throw std::invalid_argument("Skin cleanup encountered an invalid weight row");
      rows.push_back({uint32_t(packed.size()), uint32_t(vertex.size())});
      packed.insert(packed.end(), vertex.begin(), vertex.end());
    }
#ifdef DOME_WEIGHT_CLEANUP_REFERENCE
    for (auto &row : rows)
      clean_weights<detail::surface_ray::NativePrecision>(packed.data(), row, locks.data(), limits);
#else
    device->clean(packed, rows, limits);
#endif
    stop();
    for (size_t i = 0; i < count; ++i) {
      const auto &row = rows[i];
      if (row.failure == Failure::LockedCap)
        throw std::invalid_argument("Locked influences exceed the weight limit at vertex " + std::to_string(first + i));
      if (row.failure == Failure::NoRemainder)
        throw std::invalid_argument("No unlocked influence can absorb the remaining weight at vertex " + std::to_string(first + i));
      if (!row.count || row.count > limits.max_influences || row.offset + row.count > packed.size())
        throw std::runtime_error("Skin cleanup returned an invalid result");
      auto &target = result.vertices.emplace_back(packed.begin() + row.offset, packed.begin() + row.offset + row.count);
      changed += target != source[first + i];
    }
  }
  if (changed) {
    result.validate(source.size(), bones);
    stop();
    auto next = std::make_shared<DeformationState>(*deformation);
    next->skin = std::move(result);
    stop();
    object.deformation = std::move(next);
  }
  return changed;
}
}
