#pragma once
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>

namespace juno {
// ID is the array position. Keep the PG-300 order, then append software controls.
struct Parameter {
  const char* name;
  int initial, maximum, minimum = 0;
};

inline constexpr size_t legacyParameterCount = 40;
inline constexpr std::array<Parameter, 41> parameters{{
  {"DCO Envelope Mode", 0, 3}, {"VCF Envelope Mode", 0, 3},
  {"VCA Envelope Mode", 0, 3}, {"Pulse Wave", 3, 3},
  {"Saw Wave", 1, 5}, {"Sub Wave", 0, 5}, {"DCO Range", 1, 3},
  {"Sub Level", 2, 3}, {"Noise Level", 1, 3}, {"HPF", 1, 3},
  {"Chorus", 1, 1}, {"DCO LFO Depth", 16, 127},
  {"DCO Envelope Depth", 10, 127}, {"DCO Aftertouch", 0, 127},
  {"Pulse Width", 58, 127}, {"PWM Rate", 43, 127},
  {"Cutoff", 80, 127}, {"Resonance", 34, 127},
  {"VCF LFO Depth", 24, 127}, {"VCF Envelope Depth", 72, 127},
  {"VCF Key Follow", 69, 127}, {"VCF Aftertouch", 12, 127},
  {"VCA Level", 102, 127}, {"VCA Aftertouch", 32, 127},
  {"LFO Rate", 47, 127}, {"LFO Delay", 38, 127},
  {"T1", 24, 127}, {"L1", 113, 127}, {"T2", 41, 127},
  {"L2", 81, 127}, {"T3", 52, 127}, {"L3", 58, 127},
  {"T4", 79, 127}, {"Envelope Key Follow", 57, 127},
  {"Chorus Rate", 88, 127}, {"Bend Range", 2, 12},
  {"Brilliance", 0, 32, -32}, {"Envelope Time", 0, 32, -32},
  {"Modulation Rate", 0, 32, -32}, {"Modulation Depth", 0, 32, -32}, {"Glide", 0, 127}
}};
enum ParameterId {
  dcoEnvelopeMode = 0, vcfEnvelopeMode, vcaEnvelopeMode,
  pulseWave, sawWave, subWave, dcoRange, subLevel, noiseLevel, hpf, chorus,
  dcoLfoDepth, dcoEnvelopeDepth, dcoAftertouch, pulseWidth, pwmRate, cutoff, resonance,
  vcfLfoDepth, vcfEnvelopeDepth, vcfKeyFollow, vcfAftertouch, vcaLevel, vcaAftertouch,
  lfoRate, lfoDelay, t1, l1, t2, l2, t3, l3, t4, envelopeKeyFollow, chorusRate,
  bendRange, brilliance, envelopeTime, modulationRate, modulationDepth, glide
};

class Patch {
  std::array<int, parameters.size()> values{};
public:
  Patch() noexcept {
    for (size_t i = 0; i < values.size(); ++i) values[i] = parameters[i].initial;
  }
  int get(size_t id) const noexcept { return id < values.size() ? values[id] : 0; }
  bool set(size_t id, int value) noexcept {
    if (id >= values.size()) return false;
    const auto& p = parameters[id];
    if (value < p.minimum || value > p.maximum) return false;
    values[id] = value;
    return true;
  }
  int effectiveCutoff() const noexcept { return effective(cutoff, brilliance); }
  int effectiveLfoRate() const noexcept { return effective(lfoRate, modulationRate); }
  int effectiveLfoDepth(ParameterId depth) const noexcept { return effective(depth, modulationDepth); }

  bool operator==(const Patch& other) const noexcept { return values == other.values; }

  // 'A','J', schema version, field count, then one byte per field above minimum.
  using State = std::array<uint8_t, 4 + parameters.size()>;
  State save() const noexcept {
    State bytes{'A','J',1,parameters.size()};
    for (size_t i = 0; i < values.size(); ++i)
      bytes[4+i] = static_cast<uint8_t>(values[i] - parameters[i].minimum);
    return bytes;
  }
  bool restore(const uint8_t* data, size_t size) noexcept {
    if (!data || (size != State{}.size() && size != 4 + legacyParameterCount) ||
        data[0] != 'A' || data[1] != 'J' || data[2] != 1 || data[3] != size - 4) return false;
    Patch next;
    for (size_t i = 0; i < data[3]; ++i)
      if (!next.set(i, parameters[i].minimum + data[4+i])) return false;
    *this = next;
    return true;
  }

private:
  int effective(ParameterId base, ParameterId offset) const noexcept {
    return std::clamp(get(base) + get(offset), parameters[base].minimum, parameters[base].maximum);
  }
};
} // namespace juno
