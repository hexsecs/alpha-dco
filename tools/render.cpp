#include "Voice.h"
#include <cmath>
#include <filesystem>
#include <fstream>
#include <string>
#include <string_view>

namespace {
class WaveFile {
public:
  WaveFile(const std::filesystem::path& path, int rate, int frames, int channels = 1)
  : out(path, std::ios::binary) {
    const int bytesPerFrame = 2 * channels;
    out.write("RIFF", 4); put(36 + bytesPerFrame * frames, 4); out.write("WAVEfmt ", 8);
    put(16, 4); put(1, 2); put(channels, 2); put(rate, 4); put(rate * bytesPerFrame, 4);
    put(bytesPerFrame, 2); put(16, 2); out.write("data", 4); put(frames * bytesPerFrame, 4);
  }

  void sample(double value) {
    put(static_cast<unsigned>(std::lround(32767 * std::clamp(value, -1.0, 1.0))), 2);
  }

  bool finish() {
    out.close();
    return static_cast<bool>(out);
  }

private:
  std::ofstream out;

  void put(unsigned value, int bytes) {
    while (bytes--) {
      out.put(static_cast<char>(value & 255));
      value >>= 8;
    }
  }
};

bool phrase(const std::filesystem::path& path, bool stereo = false) {
  constexpr int notes[]{48,55,60,63,67,63,60,55,48,55,60,63,67,63,60,55};
  constexpr int rate = 48000, beat = rate / 4, frames = 16 * beat;
  WaveFile wav(path, rate, frames, stereo ? 2 : 1);
  juno::Voice voice;
  voice.reset(rate);
  for (int i = 0; i < 16; ++i) {
    voice.setCutoff(25 + 6 * i);
    voice.midi(0, 0x90, notes[i], 108);
    voice.midi(beat * 3 / 4, 0x80, notes[i], 0);
    for (int n = 0; n < beat; ++n) wav.sample(voice.tick());
  }
  return wav.finish();
}

bool fixtures(const std::filesystem::path& directory) {
  using namespace juno;
  std::error_code error;
  std::filesystem::create_directories(directory, error);
  if (error) return false;

  const struct { ParameterId id; const char* name; } banks[]{
    {pulseWave, "pulse"}, {sawWave, "saw"}, {subWave, "sub"}, {noiseLevel, "noise"}
  };
  for (int rate : {44100, 48000}) {
    for (const auto& bank : banks) {
      for (int mode = 0; mode <= parameters[bank.id].maximum; ++mode) {
        const auto name = std::to_string(rate) + "-" + bank.name + "-" + std::to_string(mode) + ".wav";
        WaveFile wav(directory / name, rate, 2 * rate);
        Patch patch;
        patch.set(vcaEnvelopeMode, 3);
        patch.set(vcaLevel, 127);
        patch.set(dcoLfoDepth, 0);
        patch.set(dcoEnvelopeDepth, 0);
        patch.set(cutoff, 127);
        patch.set(hpf, 0);
        patch.set(resonance, 0);
        patch.set(chorus, 0);
        patch.set(vcfLfoDepth, 0);
        patch.set(vcfEnvelopeDepth, 0);
        patch.set(vcfKeyFollow, 0);
        patch.set(pulseWave, 0);
        patch.set(sawWave, 0);
        patch.set(subLevel, bank.id == subWave ? 3 : 0);
        patch.set(noiseLevel, 0);
        patch.set(pwmRate, 0);
        patch.set(bank.id, mode);
        Voice voice;
        voice.setPatch(patch);
        voice.reset(rate);
        voice.midi(0, 0x90, 69, 127);
        voice.midi(rate * 3 / 4, 0x80, 69, 0);
        for (int frame = 0; frame < rate; ++frame) wav.sample(voice.tick());

        // Second note exercises high-frequency content and modulation.
        if ((bank.id == pulseWave || bank.id == sawWave) && mode == 3) voice.setParameter(pwmRate, 127);
        voice.midi(0, 0x90, 105, 127);
        voice.midi(rate * 3 / 4, 0x80, 105, 0);
        for (int frame = 0; frame < rate; ++frame) wav.sample(voice.tick());
        if (!wav.finish()) return false;
      }
    }
  }
  return true;
}
} // namespace

int main(int argc, char** argv) {
  if (argc == 2) return phrase(argv[1]) ? 0 : 1;
  if (argc == 3 && std::string_view(argv[1]) == "--stereo") return phrase(argv[2], true) ? 0 : 1;
  if (argc == 3 && std::string_view(argv[1]) == "--fixtures")
    return fixtures(argv[2]) ? 0 : 1;
  return 2;
}
