// SPDX-License-Identifier: GPL-3.0-or-later
#include "sculpt-layer-compose.hpp"

namespace dome::sculpt_layers {
struct Composer::Impl {};

Composer::Composer(size_t, size_t) {}
Composer::~Composer() = default;

void Composer::evaluate(std::span<const uint32_t> rows, std::span<const Contribution> terms,
                        uint32_t band, std::span<uint32_t> values) {
  for (size_t i = 0; i < values.size(); ++i)
    values[i] = compose(terms.data(), rows[i], rows[i + 1], band);
}
} // namespace dome::sculpt_layers
