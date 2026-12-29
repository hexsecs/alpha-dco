#pragma once

#include "ChordMemory.h"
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
  // An MKS-50 patch adds glide, portamento and modulation sensitivity to its tone, and says
  // whether to play a chord. A plain tone leaves those to the player.
  bool performance = false;
  ChordMemory chord;
};

// An MKS-50 patch as stored: settings around a tone that it names by number.
struct PatchMemory {
  std::string name;
  int tone = 0; // 0-63 in group a, 64-127 in group b.
  int glide = 0, modulation = 0, keyShift = 0, volume = 127, detune = 0;
  bool portamento = false;
  int chord = -1; // Chord memory 0-15, or -1 to play normally.
};

inline constexpr size_t chordSlots = 16;
struct File {
  std::vector<Tone> tones;
  std::vector<PatchMemory> patches;
  std::array<ChordMemory, chordSlots> chords{};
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

// Bulk messages split each byte in two, with the low nibble first.
inline bool unpackNibbles(const uint8_t* data, uint8_t* output, size_t count) noexcept {
  for (size_t i = 0; i < count; ++i) {
    if (data[2 * i] > 15 || data[2 * i + 1] > 15) return false;
    output[i] = uint8_t(data[2 * i] | (data[2 * i + 1] << 4));
  }
  return true;
}

// Roland JU-1 MIDI implementation, section 3.3. Tone banks pack four
// 32-byte records into each message, with the low nibble sent first.
inline bool decodeBulkTone(const uint8_t* data, Tone& tone) {
  std::array<uint8_t, 32> packed{};
  if (!unpackNibbles(data, packed.data(), packed.size())) return false;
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

// MKS-50 owner's manual, MIDI implementation. Negative settings count down from 128.
inline bool signedSetting(int value, int limit, int& output) noexcept {
  if (value > 127 || (value > limit && value < 128 - limit)) return false;
  output = value > limit ? value - 128 : value;
  return true;
}

// The assign byte holds poly, chord or MIDI mono in bits 6 and 5. Mono spreads voices over
// MIDI channels on the MKS-50, so it plays as poly here.
inline bool usesChord(int assign) noexcept { return (assign & 0x60) == 0x40; }

inline bool readPatch(const uint8_t* values, PatchMemory& patch) {
  for (int i = 0; i < 13; ++i) if (values[i] > 127) return false;
  patch.tone = values[0];
  patch.glide = values[3];
  patch.portamento = values[4] != 0;
  patch.modulation = values[5];
  patch.volume = values[7];
  if (values[11] >= chordSlots) return false;
  if (usesChord(values[12])) patch.chord = values[11];
  return signedSetting(values[6], 12, patch.keyShift) && signedSetting(values[8], 63, patch.detune);
}

inline bool decodeBulkPatch(const uint8_t* data, PatchMemory& patch) {
  std::array<uint8_t, 32> r{};
  if (!unpackNibbles(data, r.data(), r.size())) return false;
  for (auto& byte : r) byte &= 127;
  const uint8_t values[13]{r[0], r[1], r[2], r[3], uint8_t((r[10] >> 4) & 1), r[4], r[5], r[6],
                           r[7], r[9], uint8_t(r[8] >> 4), uint8_t(r[8] & 15), uint8_t(r[10] & 0x60)};
  if (!readPatch(values, patch)) return false;
  patch.name = nameFromBytes(r.data() + 11);
  return true;
}

// Combine each patch with its tone. Patches whose tone is not in the file are left out.
inline std::vector<Tone> combinePatches(const File& file) {
  std::vector<Tone> result;
  for (const auto& memory : file.patches) {
    if (size_t(memory.tone) >= file.tones.size()) continue;
    Tone tone = file.tones[memory.tone];
    if (!memory.name.empty()) tone.name = memory.name;
    tone.performance = true;
    tone.patch.set(glide, memory.glide);
    tone.patch.set(portamento, memory.portamento);
    tone.patch.set(modulationSensitivity, memory.modulation);
    tone.patch.set(patchVolume, memory.volume);
    tone.patch.set(keyShift, memory.keyShift);
    tone.patch.set(detune, memory.detune);
    if (memory.chord >= 0) tone.chord = file.chords[memory.chord];
    tone.chord.enabled = tone.chord.count > 0;
    result.push_back(std::move(tone));
  }
  return result;
}

enum class ReadResult { Ok, NoTones, Invalid, TooLarge };

// Skip unrelated SysEx messages.
inline ReadResult decode(const uint8_t* data, size_t size, File& output, bool tonesOnly = false) {
  if (size > maxFileBytes) return ReadResult::TooLarge;
  File file;
  auto& tones = file.tones;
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
        frame[4] != 0x23 || frame[6] != 1) continue;
    if (frame[2] != 0x35 && frame[2] != 0x37) continue;
    const int level = frame[5]; // Tone, patch or chord memory.
    if (level != 0x20 && (tonesOnly || (level != 0x30 && level != 0x40))) continue;
    if (end == size || data[end] != 0xf7) {
      if (level != 0x20) continue;
      return ReadResult::Invalid;
    }

    // Damaged patches and chords are left out, so they can't keep good tones from loading.
    if (level == 0x30) {
      const auto keep = [&](bool valid, PatchMemory patch) {
        if (valid && file.patches.size() < maxTones) file.patches.push_back(std::move(patch));
      };
      PatchMemory patch;
      if (frame[2] == 0x35) {
        if (body != 30) continue;
        patch.name = nameFromBytes(frame + 20);
        const bool valid = readPatch(frame + 7, patch);
        keep(valid, std::move(patch));
      } else if (body == 265 && frame[7] == 0) {
        for (size_t offset = 9; offset < body; offset += 64) {
          patch = {};
          const bool valid = decodeBulkPatch(frame + offset, patch);
          keep(valid, std::move(patch));
        }
      }
      continue;
    }
    if (level == 0x40) {
      // A single edited chord doesn't say which of the 16 memories it belongs to.
      if (frame[2] == 0x35) continue;
      std::array<uint8_t, 6 * chordSlots> notes{};
      if (body != 9 + 2 * notes.size() || !unpackNibbles(frame + 9, notes.data(), notes.size())) continue;
      for (size_t i = 0; i < notes.size(); ++i)
        if (notes[i] < 127) file.chords[i / 6].add(notes[i]);
      continue;
    }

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
  if (tones.empty() && file.patches.empty() &&
      std::none_of(file.chords.begin(), file.chords.end(), [](const auto& chord) { return chord.count > 0; }))
    return ReadResult::NoTones;
  output = std::move(file);
  return ReadResult::Ok;
}

inline ReadResult decode(const uint8_t* data, size_t size, std::vector<Tone>& output) {
  File file;
  const auto result = decode(data, size, file, true);
  if (result == ReadResult::Ok) output = std::move(file.tones);
  return result;
}
} // namespace juno::sysex
