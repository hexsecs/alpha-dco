#pragma once
#include "Voice.h"
#include <atomic>
#include <complex>

namespace juno {
// Audio and display own separate buffers. Neither waits for the other.
class PlayMonitor {
public:
  enum Mode { Env, Filter, Scope, Audition };
  static constexpr int size = 4096, points = 320;
  using Trace = std::array<float, points + 1>;
  Mode mode = Env; // UI thread only
  Trace trace{};
  Mode traceSource = Env;
  Voice::Cursors voices{};

  void select(int value) {
    if (value == mode || value < Env || value > Scope) return;
    mode = Mode(value);
    traceSource = Env;
    voices = {};
  }

  // Keep chord members distinguishable when their markers coincide, especially at sustain.
  template <class Draw>
  void forEachDot(Draw draw) const {
    for (const auto& dot : voices) {
      if (dot.segment < 0) continue;
      int count = 0, index = 0;
      for (const auto& other : voices) {
        if (dot.segment != other.segment || std::abs(dot.level - other.level) > .01f ||
            std::abs(dot.progress - other.progress) > .01f) continue;
        if (&other < &dot) ++index;
        ++count;
      }
      draw(dot, index, count);
    }
  }

  // Match envelopeWidths() in the landscape reference. These are diagram
  // proportions only. Live cursors still use the engine's stage progress.
  static constexpr std::array<int, 5> envelopeWidths(int t1, int t2, int t3, int t4) {
    return {std::max(20, t1), std::max(20, t2), std::max(20, t3), 52, std::max(20, t4)};
  }

  // Separate coincident voices along the segment, including vertical attacks.
  static float position(float progress, float length, int index, int count) {
    if (count <= 1 || length <= 0) return progress;
    const float spacing = std::min(8.f / length, 1.f / (count - 1));
    const float span = spacing * (count - 1);
    return std::clamp(progress - span * .5f, 0.f, 1.f - span) + index * spacing;
  }

  void reset() noexcept {
    history.fill(0);
    head = 0;
  }

  void push(float sample) noexcept {
    history[head] = sample;
    head = (head + 1) % size;
  }

  void publish(const Voice& voice, double rate, const Voice* audition = nullptr) noexcept {
    // Keep only the newest block, even if several arrive between display ticks.
    frames[writer].main = voice.cursors();
    frames[writer].preview = audition ? audition->cursors() : Voice::Cursors{};
    writer = middle.exchange(writer | changed, std::memory_order_acq_rel) & ~changed;

    const int request = state.load(std::memory_order_acquire);
    if (request < 0) return;
    sampleRate = rate >= 8000 && rate <= maximumSampleRate ? rate : 48000;
    std::copy(history.begin() + head, history.end(), samples.begin());
    std::copy_n(history.begin(), head, samples.begin() + size - head);
    state.store(ready - request, std::memory_order_release);
  }

  // Panel and preset previews leave the selected PLAY graph unchanged.
  bool update() { return update(mode); }
  bool update(Mode source) {
    if (source == Env || source == Audition) {
      if (!(middle.load(std::memory_order_acquire) & changed)) return false;
      reader = middle.exchange(reader, std::memory_order_acq_rel) & ~changed;
      voices = source == Audition ? frames[reader].preview : frames[reader].main;
      return true;
    }
    const int status = state.load(std::memory_order_acquire);
    if (status >= 0) return false;
    const bool fresh = status == ready - source;
    if (fresh) {
      traceSource = source;
      if (std::all_of(samples.begin(), samples.end(), [](float v) { return std::abs(v) < 1.e-6f; }))
        trace.fill(source == Scope ? .5f : 0);
      else if (source == Filter) spectrum();
      else scope();
    }
    state.store(source, std::memory_order_release);
    return fresh;
  }

private:
  static constexpr int ready = -2;
  static_assert(std::atomic<int>::is_always_lock_free);
  std::atomic<int> state{-1};
  std::array<float, size> history{}, samples{};
  int head = 0;
  double sampleRate = 48000;
  // Triple buffer: the writer and reader swap their private slot with the middle slot.
  static constexpr int changed = 4;
  struct Frame { Voice::Cursors main, preview; };
  std::array<Frame, 3> frames{};
  int writer = 0, reader = 1;
  std::atomic<int> middle{2};

  void scope() {
    // Anchor a 12 ms window at the last rising zero crossing that fits.
    const int length = std::clamp(int(sampleRate * .012), 1, size / 2);
    const int latest = size - length - 1;
    int start = latest;
    for (int i = latest; i > latest - length; --i) {
      if (samples[i-1] <= 0 && samples[i] > 0) { start = i; break; }
    }
    float peak = .06f;
    for (int i = 0; i <= length; ++i) peak = std::max(peak, std::abs(samples[start+i]));
    for (int i = 0; i <= points; ++i)
      trace[i] = .5f + .45f * samples[start + i * length / points] / peak;
  }

  void spectrum() {
    using Complex = std::complex<float>;
    std::array<Complex, size> bins;
    // Hann window, bit-reversed input, then radix-2 FFT.
    for (int i = 0, j = 0; i < size; ++i) {
      bins[j] = samples[i] * (.5f - .5f * std::cos(float(2*pi*i/size)));
      int bit = size / 2;
      while (bit && (j & bit)) { j ^= bit; bit >>= 1; }
      j ^= bit;
    }
    for (int span = 2; span <= size; span *= 2) {
      const auto step = std::polar(1.f, float(-2*pi/span));
      for (int base = 0; base < size; base += span) {
        Complex phase{1, 0};
        for (int k = 0; k < span/2; ++k) {
          auto& a = bins[base+k];
          auto& b = bins[base+k+span/2];
          const auto v = b * phase;
          b = a - v;
          a += v;
          phase *= step;
        }
      }
    }
    // Peak per logarithmic interval, aligned with the filter's 20 Hz–20 kHz axis.
    int first = 1;
    for (int i = 0; i <= points; ++i) {
      const double bin = 20 * std::pow(1000., double(i)/points) * size / sampleRate;
      const int last = int(bin);
      float peak = 0;
      if (last < size/2) {
        // Interpolate below one bin per pixel. At higher frequencies keep
        // every peak between adjacent pixels instead of skipping harmonics.
        const float fraction = float(bin - last);
        peak = (1 - fraction) * std::abs(bins[last]) + fraction * std::abs(bins[last+1]);
      }
      for (int k = first; k <= std::min(last, size/2); ++k)
        peak = std::max(peak, std::abs(bins[k]));
      first = last + 1;
      const float db = 20 * std::log10(std::max(1.e-5f, peak * (4.f / size)));
      trace[i] = std::clamp(1 + db / 90, 0.f, 1.f);
    }
  }
};
} // namespace juno
