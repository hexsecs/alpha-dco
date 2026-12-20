#pragma once

#include <algorithm>
#include <cmath>
#include <cstddef>

namespace juno {
struct ReferencePoint {
  int control;
  double value;
};

// Interpolate positive frequency and time anchors in log space. A zero
// duration stays instantaneous and joins the first measured anchor linearly.
template<std::size_t N>
double referenceCurve(int control, const ReferencePoint (&points)[N]) noexcept {
  if (control <= points[0].control) return points[0].value;
  for (std::size_t i = 1; i < N; ++i) {
    const auto& a = points[i - 1];
    const auto& b = points[i];
    if (control > b.control) continue;
    const double fraction = double(control - a.control) / (b.control - a.control);
    if (b.value == 0 || a.value == 0) return a.value + fraction * (b.value - a.value);
    return a.value * std::exp2(fraction * std::log2(b.value / a.value));
  }
  return points[N - 1].value;
}
} // namespace juno
