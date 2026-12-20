#pragma once

#include "ReferenceCurve.h"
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

inline constexpr double minimumFilterHz = 8;
inline constexpr double maximumFilterHz = 33000;

// Fit the central cutoff range from steady saw harmonics. The outer points
// use published endpoints where low signal and Nyquist limit the fit.
inline const auto filterCutoffs = [] {
  constexpr ReferencePoint points[]{{0, minimumFilterHz}, {16,25.5}, {24,42.4}, {32,69.5},
    {40,113.3}, {48,189.6}, {56,312.4}, {64,512.2}, {72,852.7}, {80,1427},
    {88,2388}, {96,3855}, {104,6034}, {112,10800}, {120,17400}, {127,maximumFilterHz}};
  std::array<double, 128> result{};
  for (int i = 0; i <= 127; ++i) result[i] = referenceCurve(i, points);
  return result;
}();

inline double filterCutoffHz(double control) noexcept {
  control = std::clamp(control, 0., 127.);
  const int index = static_cast<int>(control);
  if (index == 127) return filterCutoffs[index];
  return filterCutoffs[index] + (control - index) * (filterCutoffs[index + 1] - filterCutoffs[index]);
}

inline double dcoEnvelopeSemitones(int depth) noexcept {
  // The envelope depth has half-semitone steps, spaced more closely at the top.
  if (depth <= 64) return .5 * (std::max(0, depth - 2) / 4);
  if (depth < 96) return 8 + .5 * ((depth - 65) / 2);
  if (depth < 125) return .5 * (depth - 64);
  return depth == 125 ? 31 : 31.5;
}

inline double lfoRateHz(int value) noexcept {
  constexpr ReferencePoint points[]{{0,.0165}, {32,.134}, {64,1.074}, {96,8.716}, {127,66.4}};
  return referenceCurve(value, points);
}

inline double chorusRateHz(int value) noexcept {
  constexpr ReferencePoint points[]{{0,.025}, {16,.037}, {32,.055}, {48,.110}, {64,.299},
    {80,.836}, {96,2.13}, {112,4.93}, {127,9.99}};
  return referenceCurve(value, points);
}

struct FilterResonance {
  double firstDamping, secondDamping, gain, cutoffScale;
};

inline FilterResonance filterResonance(int value) noexcept {
  constexpr ReferencePoint firstQ[]{{0,.5411961}, {32,1.233}, {64,1.982},
    {96,3.269}, {112,4.198}, {127,5.001}};
  constexpr ReferencePoint secondQ[]{{0,1.306563}, {32,1.341}, {64,1.996},
    {96,3.304}, {112,4.307}, {127,4.918}};
  constexpr ReferencePoint gain[]{{0,1}, {32,.688}, {64,.472}, {96,.242}, {112,.153}, {127,.157}};
  return {1 / referenceCurve(value, firstQ), 1 / referenceCurve(value, secondQ),
          referenceCurve(value, gain), 1 - .007 * value / 127};
}

// Two topology-preserving low-pass stages give 24 dB/octave. Their Q values
// give a fourth-order Butterworth response at zero resonance. Resonance
// raises the Q of both stages and reduces the gain below the peak.
class VoiceFilter {
public:
  double tick(double input, double highPass, double highPassMix, double g, FilterResonance resonance, double shelfG = 0) noexcept {
    const double delta = highPass * (input - low);
    const double lowPass = low + delta;
    low = lowPass + delta;
    double filtered = input;
    if (highPassMix < 0) {
      double band = 0;
      const double bass = shelf.tick(input, shelfG, 1.68, &band);
      filtered -= highPassMix * (bass + .68 * band);
    } else filtered -= highPassMix * lowPass;
    return resonance.gain * second.tick(first.tick(filtered, g, resonance.firstDamping), g, resonance.secondDamping);
  }

private:
  struct Section {
    double integrator1 = 0, integrator2 = 0;

    double tick(double input, double g, double damping, double* bandOut = nullptr) noexcept {
      const double feedback = 1 / (1 + g * (g + damping));
      const double band = feedback * (integrator1 + g * (input - integrator2));
      const double output = integrator2 + g * band;
      if (bandOut) *bandOut = band;
      integrator1 = 2 * band - integrator1;
      integrator2 = 2 * output - integrator2;
      return output;
    }
  };

  double low = 0;
  Section first, second, shelf;
};

class StereoChorus {
public:
  void reset(double sampleRate, bool enabled) noexcept {
    rate = sampleRate;
    smoothing = 1 - std::exp(-1 / (.008 * rate));
    wetTone = 1 - std::exp(-2 * pi * 5200 / rate);
    clear();
    phase = .25;
    mix = enabled ? wet : 0;
  }

  void clear() noexcept {
    delay.fill(0);
    write = 0;
    leftWet = rightWet = 0;
  }

  void setRate(int value) noexcept {
    step = chorusRateHz(value) / rate;
  }

  StereoSample tick(double dry, bool enabled) noexcept {
    const double target = enabled ? wet : 0;
    mix += smoothing * (target - mix);
    if (std::abs(target - mix) < 1e-8) mix = target;

    const double modulation = .5 + .5 * std::sin(2 * pi * phase);
    phase += step;
    if (phase >= 1) phase -= 1;
    delay[write] = dry;
    const double left = read((minimumDelay + leftSweep * modulation * std::sqrt(modulation)) * rate);
    const double right = read((minimumDelay + rightSweep * (1 - modulation)) * rate);
    leftWet += wetTone * (left - leftWet);
    rightWet += wetTone * (right - rightWet);
    if (left == 0 && std::abs(leftWet) < 1e-9) leftWet = 0;
    if (right == 0 && std::abs(rightWet) < 1e-9) rightWet = 0;
    const StereoSample output{dry + mix * leftWet, dry + mix * rightWet};
    if (++write == delay.size()) write = 0;
    return output;
  }

private:
  static constexpr double wet = 1.02;
  static constexpr double minimumDelay = .0006, leftSweep = .0056, rightSweep = .0032;
  static constexpr auto capacity = static_cast<std::size_t>((minimumDelay + leftSweep) * maximumSampleRate) + 2;
  std::array<double, capacity> delay{};
  std::size_t write = 0;
  double rate = 48000, phase = .25, step = 0, smoothing = 0, mix = 0;
  double wetTone = 0, leftWet = 0, rightWet = 0;

  double read(double samples) const noexcept {
    const auto whole = static_cast<std::size_t>(samples);
    const auto first = (write + delay.size() - whole) % delay.size();
    const auto second = first == 0 ? delay.size() - 1 : first - 1;
    return delay[first] + (samples - whole) * (delay[second] - delay[first]);
  }
};
} // namespace juno
