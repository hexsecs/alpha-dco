#include "Voice.h"
#include <cmath>

namespace juno {
void Voice::panic() noexcept {
  held = 0;
  gain = targetGain = phase = filter = 0;
}

void Voice::reset(double sampleRate) noexcept {
  panic();
  cursor = 0;
  count = first = 0;
  rate = sampleRate >= 8000 && sampleRate <= 384000 ? sampleRate : 48000;
  smoothing = 1 - std::exp(-1 / (0.004 * rate));
  control = -1;
  setCutoff(parameters[cutoff].initial);
  coefficient = target;
}

void Voice::setCutoff(int value) noexcept {
  value = std::clamp(value, 0, 127);
  if (value == control) return;
  control = value;
  const double hz = std::min(0.45 * rate, 32 * std::exp2(value / 14.0));
  target = 1 - std::exp(-6.283185307179586 * hz / rate);
}

bool Voice::midi(int frame, int status, int key, int velocity) noexcept {
  if (status < 128 || status > 255 || key < 0 || key > 127 ||
      velocity < 0 || velocity > 127) return false;
  status &= 0xf0;
  if (status != 0x80 && status != 0x90 &&
      !(status == 0xb0 && (key == 120 || key == 123))) return false;
  // Recover safely if a flood would otherwise drop a note-off.
  if (count == queue.size()) {
    count = first = 0;
    cursor = 0;
    panic();
    return false;
  }
  if (first || cursor) {
    for (size_t i = 0; i < count; ++i) {
      queue[i] = queue[first+i];
      queue[i].frame -= cursor;
    }
    first = 0;
    cursor = 0;
  }
  frame = std::max(frame, 0);
  size_t pos = count++;
  while (pos && queue[pos-1].frame > frame) {
    queue[pos] = queue[pos-1];
    --pos;
  }
  queue[pos] = {frame, status, key, velocity};
  return true;
}

void Voice::apply(Event e) noexcept {
  if (e.status == 0xb0) {
    held = 0;
    targetGain = 0;
    if (e.key == 120) panic();
    return;
  }
  auto end = keys.begin() + held;
  held = static_cast<size_t>(std::remove(keys.begin(), end, e.key) - keys.begin());
  if (e.status == 0x90 && e.velocity > 0) {
    keys[held++] = e.key;
    velocities[e.key] = e.velocity;
  }
  if (!held) { targetGain = 0; return; }
  const int key = keys[held-1];
  step = std::min(0.45, 440 * std::exp2((key-69) / 12.0) / rate);
  targetGain = 0.35 * velocities[key] / 127.0;
}

double Voice::tick() noexcept {
  while (count && queue[first].frame == cursor) {
    apply(queue[first++]);
    --count;
  }
  if (count) ++cursor;
  else { first = 0; cursor = 0; }
  coefficient += smoothing * (target - coefficient);
  gain += smoothing * (targetGain - gain);
  if (gain < 1e-9 && !held) { gain = filter = 0; return 0; }
  // A triangle makes the cutoff audible while the hardware DCO is in development.
  phase += step;
  if (phase >= 1) phase -= 1;
  const double wave = 4 * std::abs(phase - 0.5) - 1;
  filter += coefficient * (gain * wave - filter);
  return filter;
}
} // namespace juno
