// SPDX-License-Identifier: GPL-3.0-or-later
#include "dome/volume.hpp"
#include <algorithm>
#include <array>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <new>
#include <nlohmann/json.hpp>
#include <thread>
#ifdef DOME_TEST_ONEAPI
#include <sycl/sycl.hpp>
#ifdef DOME_TEST_UR_ERRORS
#include <unified-runtime/ur_api.h>
#endif
#endif
namespace {
thread_local int64_t fail = -1;
thread_local size_t allocations = 0;
thread_local bool injected = false;
thread_local bool injected_nothrow = false;
void *allocate(size_t n, bool nothrow) {
  ++allocations;
  if (fail == 0) {
    injected = true;
    injected_nothrow = nothrow;
#ifdef DOME_TEST_ONEAPI
    fail = -1;
#endif
    throw std::bad_alloc();
  }
  if (fail > 0)
    --fail;
  if (auto p = std::malloc(n ? n : 1))
    return p;
  throw std::bad_alloc();
}
} // namespace
void *operator new(size_t n) { return allocate(n, false); }
void *operator new[](size_t n) { return ::operator new(n); }
void *operator new(size_t n, const std::nothrow_t &) noexcept {
  try { return allocate(n, true); } catch (const std::bad_alloc &) { return nullptr; }
}
void *operator new[](size_t n, const std::nothrow_t &tag) noexcept { return ::operator new(n, tag); }
void operator delete(void *p) noexcept { std::free(p); }
void operator delete[](void *p) noexcept { std::free(p); }
void operator delete(void *p, const std::nothrow_t &) noexcept { std::free(p); }
void operator delete[](void *p, const std::nothrow_t &) noexcept { std::free(p); }
void operator delete(void *p, size_t) noexcept { std::free(p); }
void operator delete[](void *p, size_t) noexcept { std::free(p); }
using namespace dome;
namespace {
size_t checks = 0;
void check(bool b, const char *s) {
  if (!b)
    throw std::runtime_error(s);
  ++checks;
  std::cout << "PASS " << s << '\n';
}
Brush brush(Vec3 p, float r, Tool t = Tool::Clay) {
  Brush b;
  b.from = b.to = p;
  b.radius = r;
  b.blend = 0;
  b.tool = t;
  return b;
}
void stroke(Volume &v, Brush b) {
  v.begin_stroke();
  v.stamp(b);
  v.end_stroke();
}
bool exact_accepted_endpoint(Volume actual, Volume expected, const Volume::GeometryOwner &source) {
  const auto same_field = [&] {
    return actual.revision() == expected.revision() && actual.undo_count() == expected.undo_count() &&
           actual.in_stroke() == expected.in_stroke() && actual.pending_changes() == expected.pending_changes() &&
           nlohmann::json::to_cbor(actual.geometry_snapshot().encode()) ==
               nlohmann::json::to_cbor(expected.geometry_snapshot().encode());
  };
  const auto got = actual.geometry_change(source);
  const auto wanted = expected.geometry_change(source);
  if (got.kind != wanted.kind || got.events != wanted.events ||
      !std::ranges::equal(got.regions(), wanted.regions(), [](const auto &a, const auto &b) {
        return a.minimum == b.minimum && a.maximum == b.maximum;
      }) || !same_field()) return false;
  if (actual.in_stroke() && (actual.end_stroke() != expected.end_stroke() || !same_field()))
    return false;
  return actual.undo() == expected.undo() && same_field() &&
         actual.redo() == expected.redo() && same_field();
}
void faults(const Volume &source, const auto &operation, const char *label) {
#ifdef DOME_TEST_ONEAPI
  auto prime = [&] {
    auto warm = source;
    operation(warm);
    if (warm.in_stroke())
      warm.cancel_stroke();
  };
  prime();
#endif
#ifdef DOME_TEST_ONEAPI
  size_t resource_host = 0, resource_device = 0, resource_standard = 0;
#endif
  auto probe = source;
  allocations = 0;
  operation(probe);
  size_t count = allocations;
  const auto originally_measured = count;
  size_t optional_recoveries = 0;
  size_t confirmed_warm_count = count;
  check(count > 0, "Operation exposes real allocation boundaries");
  for (size_t i = 0, repeated = 0; i < count;) {
#ifdef DOME_TEST_ONEAPI
    prime();
#endif
    auto v = source;
    auto owner = v.geometry_owner();
    auto revision = v.revision();
    auto history = v.undo_count();
    auto mask = v.mask_values().owner();
    std::vector<std::shared_ptr<const void>> layers;
    for (auto &l : v.layers())
      layers.push_back(l.delta.owner());
    bool refused = false;
    injected = false;
    injected_nothrow = false;
    allocations = 0;
    fail = int64_t(i);
    try {
      operation(v);
    } catch (const std::bad_alloc &) {
      refused = true;
    }
#ifdef DOME_TEST_ONEAPI
    catch (const sycl::exception &error) {
      if (!injected)
        throw;
      if (error.code() == sycl::make_error_code(sycl::errc::memory_allocation))
        ++resource_standard;
#ifdef DOME_TEST_UR_ERRORS
      else if (error.code() == sycl::make_error_code(sycl::errc::runtime) &&
               sycl::detail::get_ur_error(error) ==
                   UR_RESULT_ERROR_OUT_OF_HOST_MEMORY)
        ++resource_host;
      else if (error.code() == sycl::make_error_code(sycl::errc::runtime) &&
               sycl::detail::get_ur_error(error) ==
                   UR_RESULT_ERROR_OUT_OF_DEVICE_MEMORY)
        ++resource_device;
#endif
      else
        throw;
      refused = true;
    }
#endif
    fail = -1;
    const auto observed = allocations;
#ifdef DOME_TEST_ONEAPI
    // Queue bookkeeping can retire two measured allocations during a warm
    // replay. Confirm the shorter exact path before closing a sweep at its
    // final reached boundary. A missed ordinal never counts as an injection.
    if (i && !injected && !refused && observed <= i && exact_accepted_endpoint(v, probe, owner)) {
      prime();
      auto confirmation = source;
      allocations = 0;
      operation(confirmation);
      const auto confirmed = allocations;
      if (confirmed <= i && exact_accepted_endpoint(confirmation, probe, owner)) {
        confirmed_warm_count = std::max(observed, confirmed);
        count = i;
        break;
      }
      if (++repeated < 3) continue;
    }
#endif
    bool same =
        v.geometry_owner() == owner && v.revision() == revision &&
        v.undo_count() == history && v.in_stroke() == source.in_stroke() &&
        v.mask_values().owner() == mask && v.layers().size() == layers.size();
    for (size_t j = 0; same && j < layers.size(); ++j)
      same = v.layers()[j].delta.owner() == layers[j];
    if (injected && !refused && injected_nothrow && exact_accepted_endpoint(v, probe, owner))
      ++optional_recoveries;
    else if (!injected || !refused || !same)
      throw std::runtime_error(std::string(label) + " boundary " +
                               std::to_string(i) + "/" + std::to_string(count) +
                               ", observed allocations " + std::to_string(observed) +
                               ", injected " + std::to_string(injected) +
                               ", refused " + std::to_string(refused));
    if (v.in_stroke()) {
      fail = 0;
      v.cancel_stroke();
      fail = -1;
    }
    ++i;
    repeated = 0;
  }
#ifdef DOME_TEST_ONEAPI
  std::cout << "Typed resource rejections: SYCLmemory=" << resource_standard
            << " runtime/URhost38=" << resource_host
            << " runtime/URdevice39=" << resource_device << "\n";
#endif
  std::cout << "PASS " << label << " (" << count
            << " injected boundaries, " << optional_recoveries << " exact nothrow recoveries";
  if (count != originally_measured)
    std::cout << ", warm replay used at most " << confirmed_warm_count << " of " << originally_measured << " measured allocations";
  std::cout << ")\n";
  ++checks;
}
#ifdef DOME_TEST_ONEAPI
void cold_backend_staging() {
  for (int64_t boundary : {0, 1}) {
    bool refused = false, actual = false, same = false, exact_site = false;
    std::thread worker([&] {
      std::array<Sample, 2> samples{{{{.01f, .02f, .03f}, .04f, .05f, .6f},
                                     {{.11f, .12f, .13f}, .14f, .15f, .8f}}};
      auto before = samples;
      Brush b;
      allocations = 0;
      injected = false;
      fail = boundary;
      try {
        apply_brush(samples, b);
      } catch (const std::bad_alloc &) {
        refused = true;
      }
      fail = -1;
      actual = injected;
      exact_site = allocations == size_t(boundary + 1);
      same = std::memcmp(samples.data(), before.data(), sizeof(samples)) == 0;
    });
    worker.join();
    check(refused && actual && same && exact_site,
          boundary == 0 ? "Cold GPU result-staging allocation rejects before "
                          "any caller sample changes"
                        : "Cold GPU device-record allocation rejects before "
                          "entering foreign queue construction");
  }
}
#endif

} // namespace
int main() try {
#ifdef DOME_TEST_ONEAPI
  cold_backend_staging();
#endif
  Volume v(.04f);
  stroke(v, brush({}, .32f));
  v.add_layer("Paged details");
  auto original = v.geometry_owner();
  auto expected_samples = v.voxels().size();
  v.begin_stroke();
  v.stamp(brush({.28f, 0, 0}, .09f, Tool::Carve));
  faults(
      v, [](Volume &w) { w.stamp(brush({-.28f, 0, 0}, .09f, Tool::Carve)); },
      "Paged continued stamp remains atomic at every allocation");
  faults(
      v, [](Volume &w) { w.end_stroke(); },
      "Paged End remains atomic at every allocation");
  v.end_stroke();
  faults(
      v, [](Volume &w) { w.undo(); },
      "Paged Undo remains atomic at every allocation");
  v.undo();
  faults(
      v, [](Volume &w) { w.redo(); },
      "Paged Redo remains atomic at every allocation");
  v.redo();
  faults(
      v,
      [&](Volume &w) {
        w.layer_properties(w.active_layer(), "Paged details", true, false, .5f);
      },
      "Paged recomposition remains atomic at every allocation");
  auto owner = v.geometry_owner();
  auto settings = v.sculpt_settings();
  settings.symmetry_axes = 7;
  v.sculpt_settings(settings);
  v.fill_mask(1);
  auto stat = sculpt_storage_stats();
  auto history = v.undo_count();
  auto revision = v.revision();
  v.begin_stroke();
  v.stamp(brush({0, 0, 0}, .2f));
  bool changed = v.end_stroke();
  check(!changed && v.geometry_owner() == owner && v.undo_count() == history &&
            v.revision() == revision,
        "Global protection performs no geometry replacement or history edit");
  v.begin_stroke();
  allocations = 0;
  fail = 0;
  auto zero = brush({0, 0, 0}, .2f);
  zero.pressure = 0;
  v.stamp(zero);
  zero.pressure = 1;
  zero.strength = 0;
  v.stamp(zero);
  changed = v.end_stroke();
  fail = -1;
  check(!changed && v.geometry_owner() == owner && v.undo_count() == history &&
            v.revision() == revision && allocations == 0,
        "Zero pressure and strength perform no allocation, geometry "
        "replacement or history edit");
  v.fill_mask(0);
  check(v.mask_values().empty() && v.geometry_owner() == owner,
        "Global mask clear creates no sample pages and preserves strong SDF "
        "identity");
  v.begin_stroke();
  auto saved = v.geometry_owner();
  v.stamp(brush({0, .28f, 0}, .09f, Tool::Carve));
  fail = 0;
  v.cancel_stroke();
  fail = -1;
  check(v.geometry_owner() == saved,
        "Cancel restores exact paged root without allocation");
  auto cap = sculpt_storage_budget();
  auto before = v.encode();
  v.begin_stroke();
  set_sculpt_storage_budget(sculpt_storage_stats().live_bytes + 256);
  bool denied = false;
  try {
    v.stamp(brush({0, -.28f, 0}, .09f, Tool::Carve));
  } catch (const std::length_error &) {
    denied = true;
  }
  set_sculpt_storage_budget(cap);
  v.cancel_stroke();
  check(denied && v.encode() == before,
        "Retained-page budget refusal leaves full native state unchanged");
  check(v.stored_samples() >= expected_samples,
        "Aggregate sample quota counts all paged displacement channels");
  auto quota_owner = v.geometry_owner();
  auto quota_revision = v.revision();
  v.begin_stroke();
  bool quota = false;
  try {
    v.stamp(brush({3, 3, 3}, .1f), v.stored_samples());
  } catch (const std::length_error &) {
    quota = true;
  }
  check(quota && v.geometry_owner() == quota_owner &&
            v.revision() == quota_revision && !v.pending_changes(),
        "Aggregate sample quota refuses a far sparse edit before publication");
  v.cancel_stroke();
  // A rooted ancestor and far branch exercise weak control-block ancestry
  // while intermediate roots expire. No raw-address identity is used.
  auto ancestor = v.geometry_owner();
  auto branch = v.geometry_snapshot();
  for (int i = 0; i < 70; ++i)
    stroke(v, brush({float(i) * .2f - 7.f, 1, 0}, .06f));
  check(v.geometry_change(ancestor).kind ==
            Volume::GeometryChange::Kind::Rebuild,
        "Expired bounded history falls back safely even with a rooted old "
        "paged owner");
  stroke(branch, brush({0, 1, 1}, .06f));
  check(v.geometry_change(branch.geometry_owner()).kind ==
            Volume::GeometryChange::Kind::Rebuild,
        "Unrelated paged ancestry cannot authenticate a dirty region");
  check(ancestor != v.geometry_owner() && original->size() == expected_samples,
        "Old SDF pages remain immutable across branches and history expiry");
  (void)stat;
  std::cout << checks << " paged Volume checks passed\n";
} catch (const std::exception &e) {
  fail = -1;
  std::cerr << "FAIL " << e.what() << '\n';
  return 1;
}
