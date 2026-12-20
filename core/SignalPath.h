#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>

namespace juno {
struct StereoSample {
  double left, right;
};

inline constexpr double maximumSampleRate = 384000;
inline constexpr double pi = 3.14159265358979323846;

// Topology-preserving two-integrator low-pass. The bounded cutoff and damping
// keep the integrators stable as the envelope, LFO and pressure change.
class VoiceFilter {
public:
  double tick(double input, double highPass, double highPassMix, double g, double damping) noexcept {
    low += highPass * (input - low);
    const double filtered = input - highPassMix * low;
    const double feedback = 1 / (1 + g * (g + damping));
    const double band = feedback * (integrator1 + g * (filtered - integrator2));
    const double out = integrator2 + g * band;
    integrator1 = 2 * band - integrator1;
    integrator2 = 2 * out - integrator2;
    return out;
  }

private:
  double low = 0, integrator1 = 0, integrator2 = 0;
};

class StereoChorus {
public:
  void reset(double sampleRate, bool enabled) noexcept {
    rate = sampleRate;
    smoothing = 1 - std::exp(-1 / (.008 * rate));
    clear();
    phase = .25;
    mix = enabled ? wet : 0;
  }

  void clear() noexcept {
    delay.fill(0);
    write = 0;
  }

  void setRate(int value) noexcept {
    step = .12 * std::exp2(value / 22.0) / rate;
  }

  StereoSample tick(double dry, bool enabled) noexcept {
    const double target = enabled ? wet : 0;
    mix += smoothing * (target - mix);
    if (std::abs(target - mix) < 1e-8) mix = target;

    const double modulation = std::sin(2 * pi * phase) * depth;
    phase += step;
    if (phase >= 1) phase -= 1;
    delay[write] = dry;
    const StereoSample output = mix == 0 ? StereoSample{dry, dry} : StereoSample{
      dry + mix * (read((leftDelay + modulation) * rate) - dry),
      dry + mix * (read((rightDelay - modulation) * rate) - dry)
    };
    if (++write == delay.size()) write = 0;
    return output;
  }

private:
  static constexpr double wet = .34;
  static constexpr double leftDelay = .017, rightDelay = .019, depth = .0032;
  static constexpr auto capacity = static_cast<std::size_t>((rightDelay + depth) * maximumSampleRate) + 2;
  std::array<double, capacity> delay{};
  std::size_t write = 0;
  double rate = 48000, phase = .25, step = 0, smoothing = 0, mix = 0;

  double read(double samples) const noexcept {
    const auto whole = static_cast<std::size_t>(samples);
    const auto first = (write + delay.size() - whole) % delay.size();
    const auto second = first == 0 ? delay.size() - 1 : first - 1;
    return delay[first] + (samples - whole) * (delay[second] - delay[first]);
  }
};
} // namespace juno
