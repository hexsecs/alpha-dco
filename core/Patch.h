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
inline constexpr size_t glideOnlyParameterCount = 41;
inline constexpr size_t untunedParameterCount = 43;
inline constexpr std::array<Parameter, 48> parameters{{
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
  {"Modulation Rate", 0, 32, -32}, {"Modulation Depth", 0, 32, -32}, {"Glide Time", 0, 127},
  {"Portamento", 0, 1}, {"Modulation Sensitivity", 32, 127},
  {"Master Tune", 100, 240}, {"Transpose", 0, 12, -12}, {"Patch Volume", 127, 127},
  {"Key Shift", 0, 12, -12}, {"Detune", 0, 63, -63}
}};
enum ParameterId {
  dcoEnvelopeMode = 0, vcfEnvelopeMode, vcaEnvelopeMode,
  pulseWave, sawWave, subWave, dcoRange, subLevel, noiseLevel, hpf, chorus,
  dcoLfoDepth, dcoEnvelopeDepth, dcoAftertouch, pulseWidth, pwmRate, cutoff, resonance,
  vcfLfoDepth, vcfEnvelopeDepth, vcfKeyFollow, vcfAftertouch, vcaLevel, vcaAftertouch,
  lfoRate, lfoDelay, t1, l1, t2, l2, t3, l3, t4, envelopeKeyFollow, chorusRate,
  bendRange, brilliance, envelopeTime, modulationRate, modulationDepth, glide,
  portamento, modulationSensitivity, masterTune, transpose, patchVolume, keyShift, detune
};

// Glide through Transpose belong to the player and stay put when the sound changes.
constexpr bool isPerformanceParameter(size_t id) noexcept { return id >= glide && id <= transpose; }
// Master Tune counts tenths of a hertz above 430 Hz.
constexpr double tuningHz(int masterTuneValue) noexcept { return 430 + masterTuneValue / 10.0; }

constexpr bool supportedParameterCount(size_t count) noexcept {
  return count == legacyParameterCount || count == glideOnlyParameterCount ||
         count == untunedParameterCount || count == parameters.size();
}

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
  int keyOffset() const noexcept { return get(transpose) + get(keyShift); }
  int effectiveLfoDepth(ParameterId depth) const noexcept { return effective(depth, modulationDepth); }

  void retainPerformanceFrom(const Patch& current) noexcept {
    for (size_t id = 0; id < values.size(); ++id)
      if (isPerformanceParameter(id)) values[id] = current.values[id];
  }

  // Whether both make the same sound, whatever the player's own settings.
  bool sameSound(const Patch& other) const noexcept {
    Patch copy = other;
    copy.retainPerformanceFrom(*this);
    return copy == *this;
  }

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
    if (!data || size < 4 || !supportedParameterCount(size - 4) ||
        data[0] != 'A' || data[1] != 'J' || data[2] != 1 || data[3] != size - 4) return false;
    Patch next;
    for (size_t i = 0; i < data[3]; ++i)
      if (!next.set(i, parameters[i].minimum + data[4+i])) return false;
    if (data[3] == glideOnlyParameterCount) next.set(portamento, next.get(glide) > 0);
    *this = next;
    return true;
  }

private:
  int effective(ParameterId base, ParameterId offset) const noexcept {
    return std::clamp(get(base) + get(offset), parameters[base].minimum, parameters[base].maximum);
  }
};
} // namespace juno
