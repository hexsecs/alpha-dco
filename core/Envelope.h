#pragma once

#include "Patch.h"
#include "ReferenceCurve.h"
#include <cmath>

namespace juno {
enum class EnvelopeTime { Attack, Break, Decay, Release };

inline double envelopeTimeSeconds(int value, EnvelopeTime stage = EnvelopeTime::Attack) noexcept {
  constexpr ReferencePoint attack[]{{0,0}, {16,.010}, {32,.038}, {48,.122}, {64,.412},
    {80,1.06}, {96,3.46}, {112,9.66}, {127,31.2}};
  constexpr ReferencePoint breakpoint[]{{0,0}, {16,.014}, {32,.052}, {48,.130}, {64,.330},
    {80,.910}, {96,2.53}, {112,7.50}, {127,23.0}};
  constexpr ReferencePoint decay[]{{0,0}, {16,.12}, {32,.36}, {48,.93}, {64,2.8},
    {80,7.3}, {96,18.3}, {112,35.0}, {127,49.0}};
  constexpr ReferencePoint release[]{{0,0}, {16,.11}, {32,.29}, {48,.8}, {64,2.27},
    {80,5.03}, {96,16.8}, {112,24.0}, {127,40.0}};
  switch (stage) {
    case EnvelopeTime::Attack: return referenceCurve(value, attack);
    case EnvelopeTime::Break: return referenceCurve(value, breakpoint);
    case EnvelopeTime::Decay: return referenceCurve(value, decay);
    case EnvelopeTime::Release: return referenceCurve(value, release);
  }
  return 0;
}

inline double envelopeReleaseCurve(int value) noexcept {
  constexpr ReferencePoint curve[]{{0,5.75}, {64,5.75}, {80,5.1}, {96,5.75}, {112,2.0}, {127,.9}};
  return referenceCurve(value, curve);
}

inline double lfoDelayTimeSeconds(int value) noexcept {
  constexpr ReferencePoint points[]{
    {0, 0}, {1, .0056}, {16, .0155}, {32, .045}, {48, .137}, {64, .417},
    {80, 1.276}, {96, 3.899}, {112, 11.923}, {127, 34}
  };
  return referenceCurve(value, points);
}

inline double lfoFadeTimeSeconds(int value) noexcept {
  constexpr ReferencePoint points[]{{0, 0}, {1, .328}, {32, .357}, {64, .392},
    {96, .438}, {127, .490}};
  return referenceCurve(value, points);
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
  std::array<double, 4> curvature{};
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
        const double curve = shape.curvature[index];
        if (curve != lastCurve) {
          lastCurve = curve;
          curveScale = curve > 0 ? 1 / std::expm1(-curve) : 0;
        }
        const double position = curve > 0 ? std::expm1(-curve * progress) * curveScale : progress;
        current = start + (target - start) * position;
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

  // Segment in the editor's T1, T2, T3, Hold, T4 order. Read on the audio thread.
  struct Cursor { int segment = -1; float progress = 0, level = 0; };
  Cursor cursor() const noexcept {
    if (stage == Idle) return {};
    if (stage == Sustain) return {3, .5f, float(current)};
    return {stage == Release ? 4 : int(stage), float(progress), float(current)};
  }

  bool finished() const noexcept { return stage == Idle; }
  double value() const noexcept { return current; }

private:
  enum Stage { Attack, Decay, Settle, Release, Sustain, Idle };
  Stage stage = Idle;
  double progress = 0, start = 0, current = 0;
  double lastCurve = 0, curveScale = 0;
};
} // namespace juno
