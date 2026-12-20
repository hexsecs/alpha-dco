#pragma once

#include "Patch.h"
#include <cmath>

namespace juno {
// Provisional timing curve. Hardware calibration can change the curve without
// changing parameter values, automation, or the stored patch.
inline double envelopeTimeSeconds(int value) noexcept {
  return value == 0 ? 0 : .002 * std::exp2(std::log2(5000.0) * value / 127.0);
}

inline double envelopeTimeScale(int offset) noexcept {
  return std::exp2(offset / 16.0);
}

inline double envelopeKeyRate(int key, int amount) noexcept {
  // A maximum setting doubles the speed per octave above middle C.
  return std::exp2((key - 60) * (amount / (12.0 * 127)));
}

inline constexpr double previewHoldSeconds = .15;

struct EnvelopeShape {
  std::array<double, 4> seconds{};
  std::array<double, 3> levels{};
};

class Envelope {
public:
  void trigger(double level = 0) noexcept {
    stage = Attack;
    progress = 0;
    start = current = level;
  }

  void release() noexcept {
    if (stage == Release || stage == Idle) return;
    stage = Release;
    progress = 0;
    start = current;
  }

  double tick(const EnvelopeShape& shape, double seconds) noexcept {
    while (stage != Idle && stage != Sustain) {
      const auto index = static_cast<size_t>(stage);
      const double duration = shape.seconds[index];
      const double target = stage == Release ? 0 : shape.levels[index];
      const double remaining = duration * (1 - progress);
      if (remaining > seconds) {
        progress += seconds / duration;
        current = start + (target - start) * progress;
        return current;
      }
      seconds -= remaining;
      start = current = target;
      progress = 0;
      switch (stage) {
        case Attack: stage = Decay; break;
        case Decay: stage = Settle; break;
        case Settle: stage = Sustain; break;
        case Release: stage = Idle; break;
        default: break;
      }
    }
    if (stage == Sustain) current = shape.levels[2];
    return current;
  }

  bool finished() const noexcept { return stage == Idle; }
  double value() const noexcept { return current; }

private:
  enum Stage { Attack, Decay, Settle, Release, Sustain, Idle };
  Stage stage = Idle;
  double progress = 0, start = 0, current = 0;
};
} // namespace juno
