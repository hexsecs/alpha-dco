#pragma once

#include "Patch.h"
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace juno::sysex {

inline constexpr size_t maxFileBytes = 256 * 1024;
inline constexpr size_t maxTones = 256;
inline constexpr size_t toneParameterCount = brilliance;
inline constexpr std::string_view alphabet = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789 -";

struct Tone {
  std::string name;
  Patch patch;
};

inline std::string nameFromBytes(const uint8_t* data) {
  std::string name;
  for (size_t i = 0; i < 10; ++i) name += alphabet[data[i] & 63];
  const auto last = name.find_last_not_of(' ');
  return last == std::string::npos ? "" : name.substr(0, last + 1);
}

using Apr = std::array<uint8_t, 54>;
inline Apr encode(const Tone& tone) {
  Apr data{0xf0, 0x41, 0x35, 0, 0x23, 0x20, 1};
  for (size_t i = 0; i < toneParameterCount; ++i) data[7 + i] = uint8_t(tone.patch.get(i));
  size_t i = 43;
  for (unsigned char c : tone.name) {
    if ((c & 0xc0) == 0x80) continue; // One replacement for a non-ASCII UTF-8 character.
    const auto index = alphabet.find(char(c));
    data[i++] = index == std::string_view::npos ? 62 : uint8_t(index);
    if (i == 53) break;
  }
  std::fill(data.begin() + i, data.end() - 1, 62);
  data.back() = 0xf7;
  return data;
}

// Roland JU-1 MIDI implementation, section 3.3. Tone banks pack four
// 32-byte records into each message, with the low nibble sent first.
inline bool decodeBulkTone(const uint8_t* data, Tone& tone) {
  std::array<uint8_t, 32> packed{};
  for (size_t i = 0; i < packed.size(); ++i) {
    const int low = data[2 * i], high = data[2 * i + 1];
    if (low > 15 || high > 15) return false;
    packed[i] = uint8_t(low | (high << 4));
  }
  constexpr ParameterId unpacked[]{
    dcoLfoDepth, dcoEnvelopeDepth, pulseWidth, pwmRate, cutoff, resonance,
    vcfEnvelopeDepth, vcfLfoDepth, vcaLevel, lfoRate, lfoDelay, t1, l1, t2, l2, t3, l3, t4
  };
  for (size_t i = 0; i < std::size(unpacked); ++i) tone.patch.set(unpacked[i], packed[3 + i] & 127);
  tone.patch.set(dcoAftertouch, (packed[0] >> 4) * 8);
  tone.patch.set(vcfKeyFollow, (packed[0] & 15) * 8);
  tone.patch.set(vcfAftertouch, (packed[1] >> 4) * 8);
  tone.patch.set(vcaAftertouch, (packed[1] & 15) * 8);
  tone.patch.set(envelopeKeyFollow, (packed[2] >> 4) * 8);
  if (!tone.patch.set(bendRange, packed[2] & 15)) return false;

  struct Switch { ParameterId id; int first, count; };
  constexpr Switch switches[]{
    {chorus,0,1}, {dcoEnvelopeMode,1,2}, {vcfEnvelopeMode,3,2}, {vcaEnvelopeMode,5,2},
    {subWave,7,3}, {sawWave,10,3}, {pulseWave,13,2}, {hpf,15,2},
    {dcoRange,17,2}, {subLevel,19,2}, {noiseLevel,21,2}
  };
  for (const auto& field : switches) {
    int value = 0;
    for (int bit = 0; bit < field.count; ++bit)
      value = value * 2 + (packed[4 + field.first + bit] >> 7);
    if (!tone.patch.set(field.id, value)) return false;
  }
  int rate = 0;
  for (int i = 0; i < 4; ++i) rate |= (packed[27 + i] >> 6) << (2 * i);
  if (!tone.patch.set(chorusRate, rate & 127)) return false;
  tone.name = nameFromBytes(packed.data() + 21);
  return true;
}

enum class ReadResult { Ok, NoTones, Invalid, TooLarge };

// Skip unrelated SysEx messages, including MKS-50 patch and chord data.
inline ReadResult decode(const uint8_t* data, size_t size, std::vector<Tone>& output) {
  if (size > maxFileBytes) return ReadResult::TooLarge;
  std::vector<Tone> tones;
  size_t begin = 0;
  while (begin < size) {
    while (begin < size && data[begin] != 0xf0) ++begin;
    if (begin == size) break;
    size_t end = begin + 1;
    while (end < size && data[end] != 0xf7 && data[end] != 0xf0) ++end;
    const auto* frame = data + begin;
    const size_t body = end - begin;
    begin = end < size && data[end] == 0xf7 ? end + 1 : end;
    if (body < 7 || frame[1] != 0x41 || frame[3] > 15 ||
        frame[4] != 0x23 || frame[5] != 0x20 || frame[6] != 1) continue;
    if (frame[2] != 0x35 && frame[2] != 0x37) continue;
    if (end == size || data[end] != 0xf7) return ReadResult::Invalid;

    if (frame[2] == 0x35) {
      if (body != 43 && body != 53) return ReadResult::Invalid;
      Tone tone;
      for (size_t i = 0; i < toneParameterCount; ++i)
        if (!tone.patch.set(i, frame[7 + i])) return ReadResult::Invalid;
      if (body == 53) {
        if (std::any_of(frame + 43, frame + 53, [](int value) { return value > 63; }))
          return ReadResult::Invalid;
        tone.name = nameFromBytes(frame + 43);
      }
      tones.push_back(std::move(tone));
    } else {
      if (body != 265 || frame[7] != 0 || frame[8] > 60) return ReadResult::Invalid;
      for (size_t offset = 9; offset < body; offset += 64) {
        Tone tone;
        if (!decodeBulkTone(frame + offset, tone)) return ReadResult::Invalid;
        tones.push_back(std::move(tone));
      }
    }
    if (tones.size() > maxTones) return ReadResult::TooLarge;
  }
  if (tones.empty()) return ReadResult::NoTones;
  output = std::move(tones);
  return ReadResult::Ok;
}
} // namespace juno::sysex
