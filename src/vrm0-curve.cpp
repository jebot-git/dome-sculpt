// SPDX-License-Identifier: GPL-3.0-or-later
#include "vrm0-curve.hpp"
#include <algorithm>
#include <cmath>
#include <nlohmann/json.hpp>
#include <numeric>

namespace dome::detail {
namespace {
using J = nlohmann::json;
constexpr std::array<Vrm0CurveKey, 2> linear_keys{{{0,0,1,1}, {1,1,1,1}}};
constexpr auto fields = std::tuple_size_v<Vrm0CurveKey>;
}

Vrm0CurveSample sample_vrm0_curve_segment(const Vrm0CurveKey &a, const Vrm0CurveKey &b, double time) {
  const double width = b[0] - a[0];
  const double s = (time - a[0]) / width;
  const double square = s * s, cube = square * s;
  const double tangent_delta = (6*square - 6*s) * (a[1] - b[1]);
  return {(2*cube - 3*square + 1)*a[1] + (cube - 2*square + s)*width*a[3] +
          (-2*cube + 3*square)*b[1] + (cube - square)*width*b[2],
          tangent_delta / width + (3*square - 4*s + 1)*a[3] + (3*square - 2*s)*b[2]};
}

size_t vrm0_curve_key_count(const J *source) {
  if (!source) return linear_keys.size();
  return source->is_array() && source->size() % fields == 0 ? source->size() / fields : 0;
}

Vrm0CurveKey vrm0_curve_key(const J *source, size_t index) {
  if (!source) return linear_keys.at(index);
  Vrm0CurveKey key;
  for (size_t field = 0; field < fields; ++field) key[field] = source->at(index * fields + field).get<double>();
  return key;
}

Vrm0CurveEdit::Vrm0CurveEdit(const J *source) : count_(vrm0_curve_key_count(source)) {
  if (count_) spans_.push_back({0, count_, {}});
}

void Vrm0CurveEdit::use_linear() {
  count_ = linear_keys.size();
  spans_ = {{0,count_,{}}};
  source_keys_ = false;
  linear_ = true;
}

bool Vrm0CurveEdit::matches_source(const J *source) const {
  if (linear_) return !source;
  if (!source_keys_ || count_ != vrm0_curve_key_count(source) || (source && source->size() % fields)) return false;
  size_t next = 0;
  for (const auto &span : spans_) {
    if (span.first != next || (span.changed && *span.changed != vrm0_curve_key(source,next))) return false;
    next += span.count;
  }
  return true;
}

Vrm0CurveEdit::Position Vrm0CurveEdit::locate(size_t index) const {
  for (size_t span = 0; span < spans_.size(); ++span) {
    if (index < spans_[span].count) return {span,index};
    index -= spans_[span].count;
  }
  throw std::out_of_range("VRM 0.0 curve key is outside the draft");
}

Vrm0CurveKey Vrm0CurveEdit::key(const J *source, size_t index) const {
  const auto [span,offset] = locate(index);
  const auto &part = spans_[span];
  return part.changed ? *part.changed : vrm0_curve_key(source_keys_ ? source : nullptr, *part.first + offset);
}

void Vrm0CurveEdit::replace(size_t index, bool remove, std::optional<Span> replacement) {
  if (index == count_ && !remove) spans_.push_back(*replacement);
  else {
    const auto [span,offset] = locate(index);
    const auto original = spans_[span];
    std::array<Span,3> pieces{};
    size_t count = 0;
    if (offset) pieces[count++] = {original.first, offset, {}};
    if (replacement) pieces[count++] = *replacement;
    const auto remaining = original.count - offset - size_t(remove);
    if (remaining) {
      auto tail = original;
      tail.count = remaining;
      if (tail.first) *tail.first += offset + size_t(remove);
      pieces[count++] = tail;
    }
    const auto at = spans_.erase(spans_.begin() + span);
    spans_.insert(at,pieces.begin(),pieces.begin() + count);
  }
  count_ = count_ - size_t(remove) + size_t(replacement.has_value());
  linear_ = false;
}

void Vrm0CurveEdit::change(const J *source, size_t index, size_t field, double value) {
  const auto [span,offset] = locate(index);
  auto entry = spans_[span];
  if (entry.first) *entry.first += offset;
  entry.count = 1;
  auto values = key(source,index);
  values.at(field) = value;
  entry.changed = values;
  replace(index,true,entry);
}

size_t Vrm0CurveEdit::insert(const J *source, size_t selected) {
  size_t at = count_;
  Vrm0CurveKey values{.5,0,0,0};
  if (count_ == 1) values = key(source,0);
  else if (count_ > 1) {
    at = std::min(selected + 1, count_ - 1);
    const auto lower = key(source,at-1), upper = key(source,at);
    values = key(source,selected);
    const double time = std::midpoint(lower[0],upper[0]);
    if (lower[0] < time && time < upper[0]) {
      const auto [value,tangent] = sample_vrm0_curve_segment(lower,upper,time);
      if (std::abs(value) <= vrm0_curve_limit && std::abs(tangent) <= vrm0_curve_limit)
        values = {time,value,tangent,tangent};
    }
  }
  replace(at,false,Span{{},1,values});
  return at;
}

void Vrm0CurveEdit::erase(size_t index) { replace(index,true,{}); }

J Vrm0CurveEdit::encode(const J *source, const std::function<bool()> &cancelled) const {
  if (linear_) return {};
  if (!source_keys_) source = nullptr;
  auto result = J::array();
  auto &raw = result.get_ref<J::array_t &>();
  raw.reserve(count_ * fields);
  size_t written = 0;
  for (const auto &span : spans_) {
    for (size_t i = 0; i < span.count; ++i) {
      if ((written++ & 255) == 0 && cancelled && cancelled())
        throw std::runtime_error("VRM 0.0 curve authoring cancelled");
      if (source && span.first) {
        const auto first = (*span.first + i) * fields;
        for (size_t field = 0; field < fields; ++field) {
          const auto &original = source->at(first + field);
          if (span.changed && original.get<double>() != (*span.changed)[field]) raw.emplace_back((*span.changed)[field]);
          else raw.push_back(original);
        }
      } else {
        const auto values = span.changed ? *span.changed : vrm0_curve_key(nullptr,*span.first + i);
        for (const auto value : values) raw.emplace_back(value);
      }
    }
  }
  return result;
}
}
