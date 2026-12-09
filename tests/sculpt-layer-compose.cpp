// SPDX-License-Identifier: GPL-3.0-or-later
#include "dome/volume.hpp"
#include "native-read-scope.hpp"
#include <bit>
#include <iostream>
#include <nlohmann/json.hpp>

namespace {
using namespace dome;
using nlohmann::json;
constexpr float voxel = .03125f;
constexpr float band = voxel * 4;

void check(bool condition, const char *message) {
  if (!condition) throw std::runtime_error(message);
  std::cout << "PASS " << message << '\n';
}

Volume fixture() {
  auto file = Volume(voxel).encode();
  std::array<json, 4> displacements{json::array(), json::array(), json::array(), json::array()};
  constexpr std::array opacity{1.f, .37f, .5f, 0.f};
  auto samples = json::array();
  for (int i = 0; i < 36'000; ++i) {
    const int x = i % 64 - 29, y = (i / 64) % 35 - 19, z = i / (64 * 35) - 7;
    const auto write = [&](size_t layer, double delta) {
      displacements[layer].push_back({x, y, z, delta});
      return delta * double(opacity[layer]);
    };
    double value = band;
    if (i % 5 != 0) value += write(0, -.03125 * (1 + i % 9));
    if (i % 7 != 0) value += write(1, (i % 2 ? 1 : -1) * (.25 + i % 13) / 37);
    if (i % 3 != 0) value += write(2, std::ldexp(double(i % 23 - 13), -21));
    if (i % 4 == 0) value += write(3, -.75);
    const auto composed = std::clamp(float(value), -band, band);
    if (composed < band) samples.push_back({x, y, z, composed});
  }
  // The small middle contribution rounds away between the two large ones.
  // Summing that contribution last would leave a different field sample.
  displacements[0].push_back({-80, -81, -82, -500000.});
  displacements[1].push_back({-80, -81, -82, -1e-11});
  displacements[2].push_back({-80, -81, -82, 999999.75});
  samples.push_back({-80, -81, -82, 0.f});
  auto layers = json::array();
  for (size_t i = 0; i < opacity.size(); ++i)
    layers.push_back({{"id", i + 1}, {"name", "Layer " + std::to_string(i + 1)},
                      {"visible", true}, {"locked", false}, {"opacity", opacity[i]},
                      {"delta", std::move(displacements[i])}});
  file["sculpt_layers"] = std::move(layers);
  file["samples"] = std::move(samples);
  file["active_sculpt_layer"] = 2;
  file["next_sculpt_layer"] = 5;
  return Volume::decode(file);
}

constexpr Int3 untouched{-28, -19, -7};
constexpr Int3 detail_left{-96, -81, -82}, detail_right{96, 81, 82};

Volume sparse_fixture(bool legacy_sample = false) {
  auto file = fixture().encode();
  file["sculpt_layers"].push_back({{"id", 5}, {"name", "Sparse detail"},
      {"visible", true}, {"locked", false}, {"opacity", 1},
      {"delta", json::array({{detail_left.x, detail_left.y, detail_left.z, -.15625},
                             {detail_right.x, detail_right.y, detail_right.z, -.1875}})}});
  file["active_sculpt_layer"] = 5;
  file["next_sculpt_layer"] = 6;
  auto &samples = file["samples"];
  samples.push_back({detail_left.x, detail_left.y, detail_left.z, -.03125f});
  samples.push_back({detail_right.x, detail_right.y, detail_right.z, -.0625f});
  if (legacy_sample) {
    const auto sample = std::ranges::find_if(samples, [](const json &cell) {
      return cell[0] == untouched.x && cell[1] == untouched.y && cell[2] == untouched.z;
    });
    if (sample == samples.end()) throw std::logic_error("The legacy fixture lacks its untouched sample");
    (*sample)[3] = std::nextafter((*sample)[3].get<float>(), band);
  }
  return Volume::decode(file);
}

// Independent host sum over the authored order, without the device merge or
// binary64 emulation. This file is compiled with contraction disabled.
bool matches_reference(const Volume &volume) {
  std::unordered_map<Int3, double, IntHash> reference;
  for (const auto &layer : volume.layers()) {
    if (!layer.visible) continue;
    for (auto [point, delta] : layer.delta)
      reference.try_emplace(point, double(volume.band())).first->second += delta * layer.opacity;
  }
  size_t count = 0;
  const auto voxels = volume.voxels();
  for (auto [point, result] : reference) {
    const auto expected = std::clamp(float(result), -volume.band(), volume.band());
    if (expected >= volume.band()) continue;
    const auto found = voxels.find(point);
    if (found == voxels.end() || std::bit_cast<uint32_t>(found->second) != std::bit_cast<uint32_t>(expected))
      return false;
    ++count;
  }
  return voxels.size() == count;
}
}

int main(int argc, char **argv) try {
  auto volume = fixture();
  const auto original = volume.encode();
  check(matches_reference(volume), "Native archive verification preserves the stored field");
  if (argc == 2 && std::string_view(argv[1]) == "--missing-device") {
    if (compute_backend() == "CPU") throw std::logic_error("This test requires a GPU build");
    bool refused = false;
    try { volume.layer_properties(2, "Layer 2", true, false, .625f); }
    catch (const std::exception &) { refused = true; }
    check(refused && volume.encode() == original, "Without a selected GPU the edit fails without changing the source");
    auto sparse = sparse_fixture();
    const auto sparse_original = sparse.encode();
    refused = false;
    try { sparse.erase_layer(5); }
    catch (const std::exception &) { refused = true; }
    check(refused && sparse.encode() == sparse_original, "Empty contribution rows still require the selected GPU");
    return 0;
  }
  const auto original_revision = volume.revision();
  const auto original_view = volume.voxels();
  size_t checkpoints = 0;
  bool stopped = false;
  {
    // At 100 checks the first 16K-point device batch has returned and the
    // rebuilt cells are still detached. The current edit must remain exact.
    detail::NativeReadScope cancel([&] { return ++checkpoints == 100; });
    try { volume.layer_properties(2, "Layer 2", true, false, .625f); }
    catch (const std::runtime_error &) { stopped = true; }
  }
  check(stopped && checkpoints == 100 && volume.revision() == original_revision &&
        volume.voxels() == original_view && volume.encode() == original,
        "Cancelling a partially composed field leaves the original layers and cells exact");
  volume.layer_properties(2, "Layer 2", true, false, .625f);
  check(matches_reference(volume) && volume.voxels() != original_view,
        "Multi-batch opacity changes match the host field bit for bit");
  volume.layer_properties(1, "Layer 1", false, false, 1);
  check(matches_reference(volume), "Hiding a base layer preserves overlapping and disjoint support");
  volume.layer_properties(4, "Layer 4", true, false, 1);
  check(matches_reference(volume), "Restoring opacity to a dormant layer applies its sparse support");
  volume.erase_layer(2);
  check(matches_reference(volume) && volume.active_layer() == 1,
        "Removing the active layer rebuilds the exact field and selects a surviving layer");
  const auto saved = volume.encode();
  check(Volume::decode(saved).encode() == saved, "A device-composed field round-trips through the native archive");
  auto sparse = sparse_fixture();
  const auto base = sparse.geometry_owner();
  const auto base_page = base->page_owner(untouched);
  const auto left_page = base->page_owner(detail_left);
  sparse.layer_properties(5, "Sparse detail", true, false, .5f);
  const auto change = sparse.geometry_change(base);
  check(base_page && left_page && sparse.geometry_owner()->page_owner(untouched) == base_page &&
        sparse.geometry_owner()->page_owner(detail_left) != left_page &&
        change.kind == Volume::GeometryChange::Kind::Local && change.events == 1 && change.count == 2,
        "Two distant changed coordinates share the untouched page and publish two local regions");
  check(matches_reference(sparse) && sparse.at(detail_left) == .046875f && sparse.at(detail_right) == .03125f,
        "Sparse opacity changes match the independent layered field bit for bit");
  sparse.layer_properties(5, "Sparse detail", false, false, .5f);
  check(matches_reference(sparse) && !sparse.voxels().contains(detail_left) && !sparse.voxels().contains(detail_right),
        "Rows without surviving contributions remove their field samples");
  const auto hidden = sparse.geometry_owner();
  sparse.layer_properties(5, "Sparse detail", false, false, .25f);
  sparse.erase_layer(5);
  check(sparse.geometry_owner() == hidden && sparse.active_layer() == 1 && matches_reference(sparse),
        "Changing or deleting a hidden layer keeps the exact field and chooses the surviving layer");
  auto legacy = sparse_fixture(true);
  const auto legacy_bits = std::bit_cast<uint32_t>(legacy.at(untouched));
  check(!matches_reference(legacy), "Archive fixture retains a valid cached sample from older arithmetic");
  legacy.layer_properties(5, "Sparse detail", true, false, .5f);
  const auto legacy_reopened = Volume::decode(legacy.encode());
  check(std::bit_cast<uint32_t>(legacy_reopened.at(untouched)) == legacy_bits &&
        legacy_reopened.at(detail_left) == .046875f,
        "A sparse layer edit and archive round trip preserve unrelated legacy sample bits");
  std::cout << compute_backend() << " composed " << volume.voxels().size() << " stored samples\n";
  return 0;
} catch (const std::exception &error) {
  std::cerr << "FAIL " << error.what() << '\n';
  return 1;
}
