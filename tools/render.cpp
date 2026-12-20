#include "Voice.h"
#include "ToneSysEx.h"
#include "FactoryPhrase.h"
#include <cstdio>
#include <iterator>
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
bool factoryTone(const std::filesystem::path& source, size_t slot, const std::filesystem::path& output) {
  using namespace factory_reference;
  std::ifstream file(source, std::ios::binary);
  std::vector<uint8_t> bytes((std::istreambuf_iterator<char>(file)), {});
  std::vector<juno::sysex::Tone> tones;
  if (juno::sysex::decode(bytes.data(), bytes.size(), tones) != juno::sysex::ReadResult::Ok ||
      slot >= tones.size()) {
    std::fprintf(stderr, "Cannot read tone %zu from this SysEx file.\n", slot);
    return false;
  }
  juno::Voice voice;
  voice.setPatch(tones[slot].patch);
  voice.reset(rate);
  WaveFile wav(output, rate, frame(durationMs), 2);
  for (const auto& event : factory_reference::phrase) voice.midi(frame(event.ms), event.status, event.key, event.value);
  for (int sample = 0; sample < frame(durationMs); ++sample) {
    const auto stereo = voice.tickStereo();
    wav.sample(stereo.left);
    wav.sample(stereo.right);
  }
  if (!wav.finish()) return false;
  std::printf("%s\n%d\n", tones[slot].name.c_str(), tones[slot].patch.get(juno::cutoff));
  return true;
}
bool writeFactoryMidi(const std::filesystem::path& path) {
  // SMF format 0, 500 ticks per quarter at 120 BPM.
  // One tick is one millisecond, so the reference event offsets are exact.
  std::vector<uint8_t> track{0, 0xff, 0x51, 3, 0x07, 0xa1, 0x20};
  const auto delta = [&](int ticks) {
    bool writing = false;
    for (int shift : {21, 14, 7}) {
      if (ticks >> shift) writing = true;
      if (writing) track.push_back(uint8_t(0x80 | ((ticks >> shift) & 127)));
    }
    track.push_back(uint8_t(ticks & 127));
  };
  int previous = 0;
  for (const auto& event : factory_reference::phrase) {
    delta(event.ms - previous);
    track.insert(track.end(), {uint8_t(event.status), uint8_t(event.key), uint8_t(event.value)});
    previous = event.ms;
  }
  delta(factory_reference::durationMs - previous);
  track.insert(track.end(), {0xff, 0x2f, 0});
  std::ofstream out(path, std::ios::binary);
  const uint8_t header[]{'M','T','h','d',0,0,0,6,0,0,0,1,1,244,'M','T','r','k'};
  out.write(reinterpret_cast<const char*>(header), sizeof(header));
  for (int shift : {24, 16, 8, 0}) out.put(char((track.size() >> shift) & 255));
  out.write(reinterpret_cast<const char*>(track.data()), track.size());
  out.close();
  return bool(out);
}
} // namespace

int main(int argc, char** argv) {
  if (argc == 5 && std::string_view(argv[1]) == "--factory-tone") {
    std::string_view index(argv[3]);
    if (index.empty() || index.size() > 3 || index.find_first_not_of("0123456789") != index.npos) return 2;
    return factoryTone(argv[2], std::stoul(std::string(index)), argv[4]) ? 0 : 1;
  }
  if (argc == 3 && std::string_view(argv[1]) == "--factory-midi") return writeFactoryMidi(argv[2]) ? 0 : 1;
  if (argc == 2) return phrase(argv[1]) ? 0 : 1;
  if (argc == 3 && std::string_view(argv[1]) == "--stereo") return phrase(argv[2], true) ? 0 : 1;
  if (argc == 3 && std::string_view(argv[1]) == "--fixtures")
    return fixtures(argv[2]) ? 0 : 1;
  return 2;
}
