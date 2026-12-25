#pragma once

#include <array>
#include <cstdint>
#include <string>

namespace juno {
// One learned chord per instrument instance. It is performance state, not part of a tone.
// Notes are absolute pitches played back from middle C, so other keys transpose them.
struct ChordMemory {
  static constexpr int middleC = 60;
  static constexpr unsigned maxNotes = 6;
  enum State { Empty, Off, On, Learning };

  std::array<uint8_t, maxNotes> notes{}; // Ascending, zero after count.
  unsigned count = 0;
  bool enabled = false, learning = false;

  State state() const noexcept { return learning ? Learning : !count ? Empty : enabled ? On : Off; }

  bool sameShape(const ChordMemory& other) const noexcept {
    return count == other.count && notes == other.notes;
  }

  bool valid() const noexcept {
    if (count > maxNotes || (enabled && !count)) return false;
    for (unsigned i = 0; i < maxNotes; ++i) {
      if (i >= count ? notes[i] != 0 : notes[i] > 127) return false;
      if (i && i < count && notes[i] <= notes[i - 1]) return false;
    }
    return true;
  }

  // Distinct pitches join in ascending order. Pitches past the sixth are ignored.
  void add(int note) noexcept {
    unsigned at = 0;
    while (at < count && notes[at] < note) ++at;
    if (count == maxNotes || (at < count && notes[at] == note)) return;
    for (unsigned i = count++; i > at; --i) notes[i] = notes[i - 1];
    notes[at] = static_cast<uint8_t>(note);
  }

  // The Chord control. Tapping while learning keeps the previous chord and on/off setting.
  void tap() noexcept {
    if (learning) learning = false;
    else if (!count) learning = true;
    else enabled = !enabled;
  }

  // The whole state fits one word, so the editor and audio threads can share it atomically.
  uint64_t pack() const noexcept {
    uint64_t word = uint64_t(count) << 42 | uint64_t(enabled) << 45 | uint64_t(learning) << 46;
    for (unsigned i = 0; i < maxNotes; ++i) word |= uint64_t(notes[i]) << (7 * i);
    return word;
  }

  static ChordMemory unpack(uint64_t word) noexcept {
    ChordMemory result;
    for (unsigned i = 0; i < maxNotes; ++i) result.notes[i] = (word >> (7 * i)) & 127;
    result.count = (word >> 42) & 7;
    result.enabled = (word >> 45) & 1;
    result.learning = (word >> 46) & 1;
    return result;
  }
};

inline std::string noteName(int note, bool octave = true) {
  constexpr const char* names[]{"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
  return names[note % 12] + (octave ? std::to_string(note / 12 - 1) : std::string());
}

inline std::string chordNames(const ChordMemory& chord, bool octaves) {
  std::string result;
  for (unsigned i = 0; i < chord.count; ++i)
    result += (i ? " " : "") + noteName(chord.notes[i], octaves);
  return result;
}
} // namespace juno
