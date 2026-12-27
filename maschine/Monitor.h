#pragma once
#include "Panel.h"
#include "../ios/PlayMonitor.h"

namespace alpha {
// Only push(), reset() and publish() run on the audio path. The existing
// monitor hands off the newest complete voice frame and requested samples.
class Monitor {
public:
  Monitor() = default;
  ~Monitor();
  void start();
  void stop();
  void reset() noexcept { display.reset(); }
  void push(float sample) noexcept { display.push(sample); }
  void publish(const juno::Voice& voice, const juno::Patch& patch, double rate) noexcept {
    for (int page=0; page<2; ++page) {
      uint64_t signature=0;
      for (int i=0; i<8; ++i)
        signature |= uint64_t(patch.get(slots[16+8*page+i])) << (8*i);
      keys[page].store(signature,std::memory_order_release);
    }
    display.publish(voice,rate);
  }

private:
  friend class DisplayWorker;
  static_assert(std::atomic<uint64_t>::is_always_lock_free);
  std::atomic<uint64_t> keys[2]{};
  juno::PlayMonitor display;
  bool registered=false;
  // Worker-owned state. Each frame contains 2 x 8 parameter bytes, six
  // (stage, progress) pairs and 90 logarithmic FFT levels from 20 Hz to 20 kHz.
  std::array<uint8_t,118> frame{};
  int stale=0;
  bool update();
};
} // namespace alpha
