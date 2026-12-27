#pragma once
#include "Envelope.h"
#include "SignalPath.h"

namespace juno {
class Voice {
public:
  void reset(double sampleRate) noexcept;
  // Configure before reset. Mono retriggers one slot so portamento follows the last note.
  void setMonophonic(bool enabled) noexcept { monophonic = enabled; }
  void setCutoff(int value) noexcept;
  void setParameter(ParameterId id, int value) noexcept;
  void setPatch(const Patch& values) noexcept;
  // Enqueue before rendering. Events beyond a block carry over to the next.
  bool midi(int frame, int status, int key, int velocity) noexcept;
  int takeProgramChange() noexcept {
    const int next = programChange;
    programChange = -1;
    return next;
  }
  double tick() noexcept;
  StereoSample tickStereo() noexcept;
  using Cursors = std::array<Envelope::Cursor, 6>;
  Cursors cursors() const noexcept {
    Cursors result{};
    for (size_t i = 0; i < notes.size(); ++i)
      if (notes[i].age) result[i] = notes[i].envelope.cursor();
    return result;
  }
private:
  struct Event { int frame, status, key, velocity; };
  struct Note {
    int channel = 0, key = -1;
    bool held = false, sustained = false;
    uint64_t age = 0;
    double phase = 0, step = 0, gain = 0, velocity = 0;
    double output = 0, tail = 0, oscillatorLow = 0;
    double keyRate = 1, lfoElapsed = 0;
    double filterCutoff = 0, filterKeyScale = 1;
    int pressure = 0, glideFrames = 0;
    double glideOffset = 0, glideStep = 0;
    Envelope envelope;
    VoiceFilter filter;
  };
  struct Channel {
    bool sustain = false;
    int bend = 8192, pressure = 0, modWheel = 0, glideTime = -1, portamento = -1;
  };

  std::array<Event, 256> queue{};
  size_t first = 0, count = 0;
  std::array<Note, 6> notes{};
  std::array<Channel, 16> channels{};
  uint64_t age = 0;
  uint32_t noiseState = 1;
  bool monophonic = false;
  int cursor = 0, programChange = -1;
  Patch patch;
  StereoChorus stereoChorus;
  EnvelopeShape envelopeShape;
  double lfoPhase = 0, lfoStep = 0, lfoDelaySeconds = 0, lfoFadeSeconds = 0;
  double pitchLfoRange = 0, pitchEnvelopeRange = 0;
  double timeScale = 1, sampleSeconds = 1.0 / 48000;
  double rate = 48000, smoothing = 0, tailDecay = 0;
  double pwmPhase = 0, pwmStep = 0, oscillatorCoupling = 0;
  double highPass = 0, highPassMix = 0, highPassTarget = 0, shelfG = 0;
  FilterResonance resonanceState{}, resonanceTarget{};
  double pitchPressureRange = 0, filterLfoRange = 0, filterEnvRange = 0;
  double filterKeyRange = 0, filterPressureRange = 0, ampPressureRange = 0;
  double baseCutoff = 0, ampLevel = 0;
  void apply(Event event) noexcept;
  void noteOn(int channel, int key, int velocity) noexcept;
  void updatePitch(Note& note) noexcept;
  void updateSettings() noexcept;
  void panic() noexcept;
  double oscillator(Note& note, double width, double pitchStep) noexcept;
};
} // namespace juno
