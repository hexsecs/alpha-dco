#pragma once
#include "Patch.h"

namespace juno {
// First playable signal path. One channel-agnostic voice, last held key wins.
class Voice {
public:
  void reset(double sampleRate) noexcept;
  void setCutoff(int value) noexcept;
  // Enqueue before rendering. Events beyond a block carry over to the next.
  bool midi(int frame, int status, int key, int velocity) noexcept;
  double tick() noexcept;
private:
  struct Event { int frame, status, key, velocity; };
  std::array<Event, 256> queue{};
  size_t first = 0, count = 0;
  std::array<int, 128> keys{}, velocities{};
  size_t held = 0;
  int cursor = 0, control = -1;
  double rate = 48000, phase = 0, step = 0, targetGain = 0, gain = 0;
  double smoothing = 0, filter = 0, coefficient = 0, target = 0;
  void apply(Event event) noexcept;
  void panic() noexcept;
};
} // namespace juno
