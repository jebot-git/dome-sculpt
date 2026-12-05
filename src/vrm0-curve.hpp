// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <array>
#include <functional>
#include <nlohmann/json_fwd.hpp>
#include <optional>
#include <vector>

namespace dome::detail {
using Vrm0CurveKey = std::array<double, 4>; // Time, value, incoming tangent, outgoing tangent.
inline constexpr double vrm0_curve_limit = 1e20;

struct Vrm0CurveSample {
  double value, tangent;
};
Vrm0CurveSample sample_vrm0_curve_segment(const Vrm0CurveKey &, const Vrm0CurveKey &, double time);
size_t vrm0_curve_key_count(const nlohmann::json *);
Vrm0CurveKey vrm0_curve_key(const nlohmann::json *, size_t index);

// Keep untouched keys in spans of the immutable source array. The controller
// copies only the edited spans and the worker expands them on Apply.
class Vrm0CurveEdit {
public:
  explicit Vrm0CurveEdit(const nlohmann::json *source);
  size_t size() const { return count_; }
  bool linear() const { return linear_; }
  bool matches_source(const nlohmann::json *) const;
  void use_linear();
  Vrm0CurveKey key(const nlohmann::json *source, size_t index) const;
  void change(const nlohmann::json *source, size_t index, size_t field, double value);
  size_t insert(const nlohmann::json *source, size_t selected);
  void erase(size_t index);
  nlohmann::json encode(const nlohmann::json *source, const std::function<bool()> &cancelled) const;

private:
  struct Span {
    std::optional<size_t> first;
    size_t count;
    std::optional<Vrm0CurveKey> changed;
  };
  struct Position { size_t span, offset; };
  Position locate(size_t index) const;
  void replace(size_t index, bool remove, std::optional<Span> replacement);

  std::vector<Span> spans_;
  size_t count_ = 0;
  bool source_keys_ = true;
  bool linear_ = false;
};
}
