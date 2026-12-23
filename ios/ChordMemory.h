#pragma once

#include <array>
#include <bitset>
#include <cstdint>

namespace juno {

struct MidiMessage {
  uint8_t status, first, second;

  int size() const noexcept {
    const int type = status & 0xf0;
    return type == 0xc0 || type == 0xd0 ? 2 : 3;
  }
};

// Standalone performance state. All capture and routing happens on the UI queue.
class ChordMemory {
public:
  static constexpr int middleC = 60;
  static constexpr int maxNotes = 6;
  enum State { Empty, Off, On, Recording };

  struct Chord {
    std::array<uint8_t, maxNotes> notes{};
    unsigned count = 0;

    bool operator==(const Chord& other) const {
      return count == other.count && notes == other.notes;
    }
  };

  State state() const { return recording ? Recording : enabled ? On : chord.count ? Off : Empty; }
  const Chord& saved() const { return chord; }

  bool restore(const Chord& value) {
    if (!value.count || value.count > maxNotes) return false;
    for (unsigned i = 0; i < value.count; ++i)
      if (value.notes[i] >= 128 || (i && value.notes[i] <= value.notes[i - 1])) return false;
    chord = value;
    return true;
  }

  void arm() {
    cancel();
    recording = true;
  }

  void cancel() {
    recording = false;
    captureSource = 0;
    capturedKeys.reset();
    peak = {};
  }

  void cancelSource(uintptr_t source) {
    if (recording && captureSource == source) cancel();
  }

  void setEnabled(bool on) {
    cancel();
    enabled = on && chord.count;
  }

  void observe(uintptr_t source, MidiMessage message, int octaveShift) {
    if (!recording) return;
    const int type = message.status & 0xf0;
    const int channel = message.status & 15;
    const unsigned key = message.first;
    const bool down = type == 0x90 && message.second;
    if (!captureSource) {
      if (!down) return;
      captureSource = source;
      captureChannel = channel;
    }
    if (captureSource != source || captureChannel != channel) return;

    if (type == 0xb0 && (key == 120 || key == 123)) {
      cancel();
    } else if (down) {
      capturedKeys.set(key);
      if (peak.count == maxNotes || capturedKeys.count() <= peak.count) return;
      peak = {};
      for (int note = 0; note < 128 && peak.count < maxNotes; ++note) {
        const int unshifted = note - octaveShift;
        if (capturedKeys.test(note) && unshifted >= 0 && unshifted < 128)
          peak.notes[peak.count++] = static_cast<uint8_t>(unshifted);
      }
    } else if ((type == 0x80 || type == 0x90) && capturedKeys.test(key)) {
      capturedKeys.reset(key);
      if (capturedKeys.none()) {
        if (peak.count) {
          chord = peak;
          enabled = true;
        }
        cancel();
      }
    }
  }

  template<class Send>
  void route(MidiMessage message, const Send& send) {
    const int type = message.status & 0xf0;
    if (type != 0x90 && type != 0x80 && type != 0xa0) {
      send(message);
      return;
    }

    const int channel = message.status & 15;
    auto& trigger = triggers[channel][message.first];
    auto& counts = owners[channel];
    if (type == 0x90 && message.second) {
      // Repeated note-on retriggers its original output until the final release.
      if (!trigger.active) {
        trigger.active = true;
        if (state() == On) {
          for (unsigned i = 0; i < chord.count; ++i) {
            const int note = message.first + chord.notes[i] - middleC;
            if (note >= 0 && note < 128)
              trigger.output.notes[trigger.output.count++] = static_cast<uint8_t>(note);
          }
        } else {
          trigger.output.notes[trigger.output.count++] = message.first;
        }
        for (unsigned i = 0; i < trigger.output.count; ++i) ++counts[trigger.output.notes[i]];
      }
      for (unsigned i = 0; i < trigger.output.count; ++i)
        send({message.status, trigger.output.notes[i], message.second});
    } else if (type == 0xa0) {
      for (unsigned i = 0; i < trigger.output.count; ++i)
        send({message.status, trigger.output.notes[i], message.second});
    } else {
      for (unsigned i = 0; i < trigger.output.count; ++i) {
        const auto note = trigger.output.notes[i];
        if (--counts[note] == 0) send({static_cast<uint8_t>(0x80 | channel), note, 0});
      }
      trigger = {};
    }
  }

  void panic() {
    cancel();
    triggers = {};
    owners = {};
  }

private:
  struct Trigger {
    Chord output;
    bool active = false;
  };

  Chord chord, peak;
  bool enabled = false, recording = false;
  uintptr_t captureSource = 0;
  int captureChannel = 0;
  std::bitset<128> capturedKeys;
  std::array<std::array<Trigger, 128>, 16> triggers{};
  std::array<std::array<unsigned, 128>, 16> owners{};
};

} // namespace juno
