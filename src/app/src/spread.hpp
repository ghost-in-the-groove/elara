// SPDX-License-Identifier: AGPL-3.0-or-later
// How a set of timings spreads, as the checks that measure the app print it.
#pragma once

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <vector>

namespace ghostnote::app {

/// The median, the 95th percentile and the largest of a set of values.
struct Spread {
    double median = 0.0;
    double p95 = 0.0;
    double worst = 0.0;
};

/// How `values` spread, sorting them: the 95th percentile is the nearest
/// rank, the smallest value that 95 % of them do not exceed. Zeros when
/// there are none.
[[nodiscard]] inline Spread spreadOf(std::vector<double>& values) {
    if (values.empty()) {
        return {};
    }
    std::ranges::sort(values);
    const std::size_t n = values.size();
    const double median = n % 2 == 1 ? values[n / 2] : (values[(n / 2) - 1] + values[n / 2]) / 2.0;
    const auto rank = static_cast<std::size_t>(std::ceil(0.95 * static_cast<double>(n)));
    return {.median = median,
            .p95 = values[std::max<std::size_t>(rank, 1) - 1],
            .worst = values.back()};
}

} // namespace ghostnote::app
