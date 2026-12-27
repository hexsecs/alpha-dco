// Render the homepage demos from the factory programs.
// Writes 44.1 kHz stereo float files and prints an SVG waveform path for each one.
#include "Voice.h"
#include "FactoryPrograms.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <string>
#include <string_view>
#include <vector>

namespace {
constexpr int rate = 44100;
struct Note { double start, length; int key, velocity; };
struct Demo { const char* file; const char* program; double seconds; std::vector<Note> notes; };

void chord(std::vector<Note>& notes, double start, double length, std::initializer_list<int> keys, int velocity) {
  for (int key : keys) notes.push_back({start, length, key, velocity});
}

std::vector<Demo> demos() {
  Demo pad{"soft-focus", "Soft Focus", 9.5, {}};
  chord(pad.notes, .05, 3.3, {36, 55, 58, 62, 63}, 96);
  chord(pad.notes, 3.5, 3.4, {32, 51, 55, 60, 63}, 100);

  Demo bass{"jetty", "Jetty", 7.6, {}};
  constexpr int riff[]{33, 0, 33, 45, 0, 33, 36, 0, 33, 0, 40, 33, 0, 43, 45, 31};
  constexpr double sixteenth = 60. / 112 / 4;
  for (int bar = 0; bar < 3; ++bar)
    for (int i = 0; i < 16; ++i)
      if (riff[i]) bass.notes.push_back({.05 + (bar * 16 + i) * sixteenth, .8 * sixteenth,
                                         riff[i] - (bar == 1 ? 4 : 0), i % 4 ? 92 : 120});
  bass.notes.push_back({.05 + 48 * sixteenth, .5, 33, 120});

  Demo brass{"silk-brass", "Silk Brass", 7, {}};
  const auto stab = [&](double beat, double length, std::initializer_list<int> keys) {
    chord(brass.notes, .05 + beat * 60 / 104, length * 60 / 104, keys, 112);
  };
  stab(0, .4, {48, 60, 64, 67, 72});
  stab(.75, .4, {48, 60, 64, 67, 72});
  stab(1.5, 1.8, {46, 58, 62, 65, 70});
  stab(4, .4, {41, 57, 60, 65, 69});
  stab(4.75, .4, {41, 57, 60, 65, 69});
  stab(5.5, .9, {43, 59, 62, 67, 71});
  stab(7, 3, {48, 60, 64, 67, 76});

  Demo strings{"daybreak", "Daybreak", 10, {}};
  chord(strings.notes, .05, 2.7, {41, 53, 60, 64, 69}, 100);
  chord(strings.notes, 2.8, 2.6, {43, 55, 59, 62, 69}, 100);
  chord(strings.notes, 5.5, 2.5, {45, 52, 60, 64, 71}, 104);
  return {pad, bass, brass, strings};
}

std::vector<float> render(const Demo& demo) {
  const auto program = std::find_if(std::begin(juno::factoryPrograms), std::end(juno::factoryPrograms),
    [&](const auto& item) { return std::string_view(item.name) == demo.program; });
  if (program == std::end(juno::factoryPrograms)) return {};
  juno::Patch patch;
  for (size_t id = 0; id < program->values.size(); ++id) patch.set(id, program->values[id]);
  juno::Voice voice;
  voice.setPatch(patch);
  voice.reset(rate);

  const int frames = int(demo.seconds * rate), fade = int(1.2 * rate);
  std::vector<float> samples;
  samples.reserve(2 * frames);
  float peak = 0;
  for (int frame = 0; frame < frames; ++frame) {
    for (const auto& note : demo.notes) {
      if (int(note.start * rate) == frame) voice.midi(0, 0x90, note.key, note.velocity);
      if (int((note.start + note.length) * rate) == frame) voice.midi(0, 0x80, note.key, 0);
    }
    const auto stereo = voice.tickStereo();
    const double gain = std::min(1., double(frames - frame) / fade);
    for (double value : {double(stereo.left), double(stereo.right)}) {
      samples.push_back(float(value * gain));
      peak = std::max(peak, std::abs(samples.back()));
    }
  }
  if (peak > 0) for (auto& sample : samples) sample *= .8f / peak;
  return samples;
}

void waveform(const Demo& demo, const std::vector<float>& samples) {
  constexpr int bars = 90;
  std::vector<float> peaks(bars);
  const size_t frames = samples.size() / 2;
  for (size_t i = 0; i < frames; ++i) {
    auto& bar = peaks[i * bars / frames];
    bar = std::max(bar, std::abs(samples[2 * i] + samples[2 * i + 1]) / 2);
  }
  const float top = *std::max_element(peaks.begin(), peaks.end());
  std::printf("%s ", demo.file);
  for (int i = 0; i < bars; ++i) {
    const float height = 22 * std::max(.03f, peaks[i] / top);
    std::printf("M%d %.1fV%.1f", 4 * i + 2, 24 - height, 24 + height);
  }
  std::puts("");
}
} // namespace

int main(int argc, char** argv) {
  if (argc != 2) return 2;
  for (const auto& demo : demos()) {
    const auto samples = render(demo);
    std::ofstream out(std::string(argv[1]) + "/" + demo.file + ".f32", std::ios::binary);
    out.write(reinterpret_cast<const char*>(samples.data()), std::streamsize(samples.size() * sizeof(float)));
    out.close();
    if (samples.empty() || !out) {
      std::fprintf(stderr, "Cannot render %s\n", demo.file);
      return 1;
    }
    waveform(demo, samples);
  }
}
