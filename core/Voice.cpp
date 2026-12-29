#include "Voice.h"
#include "ReferenceCurve.h"
#include <cmath>

namespace juno {
namespace { constexpr double hpfMix[]{-1, 0, 1, 1}; }
void Voice::panic() noexcept {
  notes = {};
  // Volume and expression outlast a panic, so it can't jump to full level.
  for (auto& channel : channels) {
    const Channel old = channel;
    channel = {};
    channel.volume = old.volume;
    channel.expression = old.expression;
  }
  chordRoots.fill(-1);
  restartCapture();
  age = 0;
  programChange = -1;
  stereoChorus.clear();
}

void Voice::reset(double sampleRate) noexcept {
  panic();
  cursor = 0;
  count = first = 0;
  rate = sampleRate >= 8000 && sampleRate <= maximumSampleRate ? sampleRate : 48000;
  sampleSeconds = 1 / rate;
  smoothing = 1 - std::exp(-1 / (0.004 * rate));
  oscillatorCoupling = 1 - std::exp(-2 * pi * 16 * sampleSeconds);
  tailDecay = std::exp(-1 / (0.001 * rate));
  lfoPhase = pwmPhase = 0;
  noiseState = 1;
  stereoChorus.reset(rate, patch.get(chorus) != 0);
  updateSettings();
  highPass = highPassTarget;
  highPassMix = hpfMix[patch.get(hpf)];
  shelfG = std::tan(pi * 340 * sampleSeconds);
  resonanceState = resonanceTarget;
}

void Voice::setCutoff(int value) noexcept {
  setParameter(cutoff, std::clamp(value, 0, 127));
}

bool Voice::midi(int frame, int status, int key, int velocity) noexcept {
  if (status < 128 || status > 255 || key < 0 || key > 127 ||
      velocity < 0 || velocity > 127) return false;
  const int type = status & 0xf0;
  if (type != 0x80 && type != 0x90 && type != 0xe0 && type != 0xa0 && type != 0xd0 &&
      type != 0xc0 && !(type == 0xb0 && (key == 1 || key == 5 || key == 7 || key == 11 || key == 64 || key == 65 ||
                                        key == 120 || key == 121 || key == 123))) return false;
  // Recover safely if a flood would otherwise drop a note-off.
  if (count == queue.size()) {
    count = first = 0;
    cursor = 0;
    panic();
    return false;
  }
  if (first || cursor) {
    for (size_t i = 0; i < count; ++i) {
      queue[i] = queue[first+i];
      queue[i].frame -= cursor;
    }
    first = 0;
    cursor = 0;
  }
  frame = std::max(frame, 0);
  size_t pos = count++;
  while (pos && queue[pos-1].frame > frame) {
    queue[pos] = queue[pos-1];
    --pos;
  }
  queue[pos] = {frame, status, key, velocity};
  return true;
}

void Voice::setParameter(ParameterId id, int value) noexcept {
  Patch next = patch;
  if (next.set(id, value)) setPatch(next);
}

void Voice::setPatch(const Patch& values) noexcept {
  if (patch == values) return;
  const bool pitchChanged = patch.get(dcoRange) != values.get(dcoRange) ||
                            patch.get(bendRange) != values.get(bendRange) ||
                            patch.get(masterTune) != values.get(masterTune) ||
                            patch.get(detune) != values.get(detune);
  const bool keyChanged = patch.keyOffset() != values.keyOffset();
  const bool followChanged = patch.get(envelopeKeyFollow) != values.get(envelopeKeyFollow);
  const bool filterFollowChanged = patch.get(vcfKeyFollow) != values.get(vcfKeyFollow);
  const bool panelSwitchChanged = patch.get(portamento) != values.get(portamento);
  const bool panelGlideDisabled = panelSwitchChanged && !values.get(portamento);
  if (panelSwitchChanged)
    for (auto& channel : channels) channel.portamento = -1;
  if (patch.get(glide) != values.get(glide))
    for (auto& channel : channels) channel.glideTime = -1;
  patch = values;
  updateSettings();
  if (pitchChanged || keyChanged || followChanged || filterFollowChanged || panelGlideDisabled) {
    for (auto& note : notes) {
      if (!note.age) continue;
      if (pitchChanged || keyChanged) updatePitch(note);
      if (keyChanged || followChanged || filterFollowChanged) updateKeyFollow(note);
      if (panelGlideDisabled) {
        note.glideFrames = 0;
        note.glideOffset = 0;
      }
    }
  }
}

void Voice::updateSettings() noexcept {
  envelopeShape = {{envelopeTimeSeconds(patch.get(t1)), envelopeTimeSeconds(patch.get(t2), EnvelopeTime::Break),
                    envelopeTimeSeconds(patch.get(t3), EnvelopeTime::Decay),
                    envelopeTimeSeconds(patch.get(t4), EnvelopeTime::Release)},
                   {patch.get(l1) / 127.0, patch.get(l2) / 127.0, patch.get(l3) / 127.0},
                   {0, 0, 6.9, envelopeReleaseCurve(patch.get(t4))}};
  timeScale = envelopeTimeScale(patch.get(envelopeTime));
  lfoStep = lfoRateHz(patch.effectiveLfoRate()) * sampleSeconds;
  lfoDelaySeconds = lfoDelayTimeSeconds(patch.get(lfoDelay));
  lfoFadeSeconds = lfoFadeTimeSeconds(patch.get(lfoDelay));
  const double pitchDepth = patch.effectiveLfoDepth(dcoLfoDepth) / 127.0;
  pitchLfoRange = pitchDepth * (.8 + 3.2 * pitchDepth);
  pitchEnvelopeRange = dcoEnvelopeSemitones(patch.get(dcoEnvelopeDepth));
  pitchPressureRange = 2 * patch.get(dcoAftertouch) / 127.0;

  constexpr ReferencePoint pwmRates[]{
    {0, 0}, {1, .018}, {16, .041}, {32, .10}, {48, .245}, {64, .604},
    {80, 1.46}, {96, 3.56}, {112, 8.67}, {127, 20}
  };
  pwmStep = referenceCurve(patch.get(pwmRate), pwmRates) * sampleSeconds;
  stereoChorus.setRate(patch.get(chorusRate));
  constexpr double highPassHz[]{200, 200, 200, 800};
  const double hpG = std::tan(pi * highPassHz[patch.get(hpf)] * sampleSeconds);
  highPassTarget = hpG / (1 + hpG);
  resonanceTarget = filterResonance(patch.get(resonance));
  baseCutoff = patch.effectiveCutoff();
  filterLfoRange = 32 * patch.effectiveLfoDepth(vcfLfoDepth) / 127.0;
  filterEnvRange = 122.5 * patch.get(vcfEnvelopeDepth) / 127.0;
  filterKeyRange = patch.get(vcfKeyFollow) / (12.0 * 127);
  filterPressureRange = 48 * patch.get(vcfAftertouch) / 127.0;
  // Measured from TAL-Pha 1.4.3. Level 0 stays 26 dB below full level.
  const double level = patch.get(vcaLevel) / 127.0;
  ampLevel = .05 + .95 * level * level;
  patchLevel = volumeGain(patch.get(patchVolume));
  ampPressureRange = .5 * patch.get(vcaAftertouch) / 127.0;
}

void Voice::updateKeyFollow(Note& note) noexcept {
  const int key = note.key + patch.keyOffset();
  note.keyRate = envelopeKeyRate(key, patch.get(envelopeKeyFollow));
  note.filterKeyScale = std::exp2(filterKeyRange * (key - 60));
}

void Voice::updatePitch(Note& note) noexcept {
  const int bend = channels[note.channel].bend - 8192;
  const double semitones = patch.get(bendRange) * bend / (bend < 0 ? 8192.0 : 8191.0);
  // The MKS-50 manual puts full detune at about 25 cents.
  const double key = note.key + patch.keyOffset() + 12 * (1 - patch.get(dcoRange)) + semitones +
                     .25 * patch.get(detune) / 63;
  note.step = tuningHz(patch.get(masterTune)) * std::exp2((key - 69) / 12) / rate;
}

void Voice::setChord(const ChordMemory& next) noexcept {
  if (!next.valid()) return;
  if (!chord.sameShape(next) || chord.enabled != next.enabled) chordRoots.fill(-1);
  if (chord.learning != next.learning) restartCapture();
  chord = next;
}

void Voice::restartCapture() noexcept {
  captured = {};
  capturedKeys = {};
}

void Voice::captureKey(int channel, int key, bool down) noexcept {
  if (!chord.learning) return;
  if (down) {
    capturedKeys[channel].set(key);
    captured.add(key);
    return;
  }
  // Ignore keys that were already down when learning began.
  if (!capturedKeys[channel].test(key)) return;
  capturedKeys[channel].reset(key);
  if (std::any_of(capturedKeys.begin(), capturedKeys.end(), [](const KeySet& keys) { return keys.any(); })) return;
  auto learned = captured;
  learned.enabled = true;
  setChord(learned);
}

void Voice::releaseKey(int channel, int key) noexcept {
  for (auto& note : notes) {
    if (note.channel != channel || !note.owners.test(key)) continue;
    note.owners.reset(key);
    if (note.owners.any()) continue;
    note.held = false;
    note.sustained = channels[channel].sustain;
  }
}

void Voice::playKey(int channel, int key, int velocity) noexcept {
  releaseKey(channel, key); // A repeated key drops pitches that its new chord no longer has.
  if (chord.state() != ChordMemory::On) {
    noteOn(channel, key, velocity, key, nullptr);
    return;
  }

  // Resolve every pitch and glide origin before allocation can replace the previous chord.
  std::array<Expansion, ChordMemory::maxNotes> voices{};
  KeySet pitches;
  const int previousRoot = chordRoots[channel];
  chordRoots[channel] = key;
  for (unsigned i = 0; i < chord.count; ++i) {
    const int offset = chord.notes[i] - ChordMemory::middleC;
    const int pitch = key + offset, previous = previousRoot + offset;
    if (pitch < 0 || pitch > 127) continue;
    pitches.set(pitch);
    double from = previousRoot >= 0 && previous >= 0 && previous <= 127 ? previous : pitch;
    for (const auto& note : notes)
      if (previousRoot >= 0 && note.age && note.channel == channel && note.key == previous)
        from += note.glideOffset;
    voices[i].glideFrom = from;
  }
  for (unsigned i = 0; i < chord.count; ++i) {
    const int pitch = key + chord.notes[i] - ChordMemory::middleC;
    if (pitch < 0 || pitch > 127) continue;
    voices[i].pitches = pitches;
    voices[i].mono = chord.count == 1;
    noteOn(channel, pitch, velocity, key, &voices[i]);
  }
}

void Voice::noteOn(int channel, int key, int velocity, int trigger, const Expansion* expansion) noexcept {
  Note* slot = nullptr;
  for (auto& note : notes) {
    if (monophonic) { slot = &note; break; }
    if (note.age && note.channel == channel && note.key == key) {
      // Each channel/key owns one slot. Repeats retrigger its gain without stacking.
      slot = &note;
      break;
    }
    // Empty slots precede release tails, then pedal-held voices, then held keys.
    // A chord replaces older chord voices before other held keys, and never its own pitches.
    const auto rank = [&](const Note& n) {
      if (expansion && n.age && n.channel == channel && expansion->pitches.test(n.key)) return 5;
      if (n.age && n.held) return expansion && n.expanded ? 3 : 4;
      return !n.age ? 0 : n.sustained ? 2 : 1;
    };
    if (!slot || rank(note) < rank(*slot) ||
        (rank(note) == rank(*slot) && note.age < slot->age)) slot = &note;
  }
  if (expansion && expansion->mono && !(slot->age && slot->channel == channel && slot->key == key)) {
    // A one-note chord plays like a mono synth: the newest chord voice moves to the new key.
    Note* current = nullptr;
    for (auto& note : notes)
      if (note.age && note.expanded && note.channel == channel && (!current || note.age > current->age))
        current = &note;
    if (current) slot = current;
  }
  const double tail = slot->output + slot->tail;
  const bool repeat = slot->age && slot->channel == channel && slot->key == key;
  const double envelopeStart = repeat ? slot->envelope.value() : 0;
  const auto& state = channels[channel];
  const int time = state.glideTime < 0 ? patch.get(glide) : state.glideTime;
  const bool glideEnabled = state.portamento < 0 ? patch.get(portamento) != 0 : state.portamento != 0;
  const double from = expansion ? expansion->glideFrom :
    slot->key >= 0 && slot->channel == channel ? slot->key + slot->glideOffset : key;
  // A pitch shared with a key that is still down keeps that key's claim on it.
  const auto owners = repeat ? slot->owners : KeySet{};
  const bool expanded = expansion && (owners.none() || slot->expanded);
  *slot = {};
  slot->owners = owners;
  slot->owners.set(trigger);
  slot->expanded = expanded;
  if (glideEnabled && time > 0 && from != key) {
    const double scale = time / 127.0;
    slot->glideFrames = std::max(1, int(std::lround(4 * rate * scale * scale)));
    slot->glideOffset = from - key;
    slot->glideStep = -slot->glideOffset / slot->glideFrames;
  }
  slot->tail = tail;
  slot->channel = channel;
  slot->key = key;
  slot->held = true;
  slot->age = ++age;
  slot->velocity = velocity / 127.0;
  slot->envelope.trigger(envelopeStart);
  slot->filterCutoff = baseCutoff;
  updateKeyFollow(*slot);
  updatePitch(*slot);
}

void Voice::apply(Event e) noexcept {
  const int channel = e.status & 15;
  const int type = e.status & 0xf0;
  auto& state = channels[channel];

  if (type == 0xc0) {
    programChange = e.key;
    return;
  }
  if (type == 0x90 && e.velocity) {
    captureKey(channel, e.key, true);
    playKey(channel, e.key, e.velocity);
    return;
  }
  if (type == 0x80 || type == 0x90) {
    releaseKey(channel, e.key);
    captureKey(channel, e.key, false);
    return;
  }
  if (type == 0xd0) state.pressure = e.key;
  if (type == 0xe0) state.bend = e.key | (e.velocity << 7);
  if (type == 0xb0 && e.key == 64) state.sustain = e.velocity >= 64;

  if (type == 0xb0 && e.key == 1) { state.modWheel = e.velocity; return; }
  if (type == 0xb0 && e.key == 7) { state.volume = e.velocity; return; }
  if (type == 0xb0 && e.key == 11) { state.expression = e.velocity; return; }
  if (type == 0xb0 && e.key == 5) { state.glideTime = e.velocity; return; }
  if (type == 0xb0 && e.key == 65) {
    state.portamento = e.velocity >= 64;
    if (state.portamento) return;
  }
  if (type == 0xb0 && e.key == 121) {
    // The MIDI recommendation leaves volume alone.
    const int volume = state.volume;
    state = {};
    state.volume = volume;
  }
  if (type == 0xb0 && (e.key == 120 || e.key == 123)) restartCapture();
  if (type == 0xb0 && e.key == 120) chordRoots[channel] = -1;

  for (auto& note : notes) {
    if (note.channel != channel) continue;
    if (type == 0xb0 && e.key == 120) { note = {}; continue; }
    if (!note.age) continue;
    if (type == 0xb0 && (e.key == 65 || e.key == 121)) {
      note.glideFrames = 0;
      note.glideOffset = 0;
      if (e.key == 121) {
        updatePitch(note);
        note.sustained = false;
        note.pressure = 0;
      }
    } else if (type == 0xe0) {
      updatePitch(note);
    } else if (type == 0xa0 || type == 0xd0) {
      if (type == 0xd0) note.pressure = 0;
      else if (note.owners.test(e.key) || (note.owners.none() && !note.expanded && note.key == e.key))
        note.pressure = e.velocity;
    } else if (type == 0xb0 && e.key == 64) {
      if (!state.sustain) note.sustained = false;
    } else if (note.held) {
      note.owners.reset();
      note.held = false;
      note.sustained = state.sustain;
    }
  }
  if (type == 0xb0 && e.key == 120 &&
      std::none_of(notes.begin(), notes.end(), [](const Note& n) { return n.age; }))
    stereoChorus.clear();
}

namespace {
double wrap(double phase) noexcept { return phase - std::floor(phase); }

// Polynomial band-limited step around a periodic discontinuity.
double blep(double phase, double step) noexcept {
  if (phase < step) {
    const double x = phase / step - 1;
    return -x * x;
  }
  if (phase > 1 - step) {
    const double x = (phase - 1) / step + 1;
    return x * x;
  }
  return 0;
}

double edge(double phase, double at, double step) noexcept {
  return blep(wrap(phase - at), step);
}

double gate(double phase, double width, double step) noexcept {
  return (phase < width ? 1.0 : 0.0) - width +
    0.5 * (blep(phase, step) - edge(phase, width, step));
}

double spectralGain(double step) noexcept {
  return std::clamp((0.5 - step) / 0.1, 0.0, 1.0);
}

// A linear ramp admitted only between two phase positions. Each
// discontinuity is smoothed by its own jump height.
double rampWindow(double phase, double start, double end, double step) noexcept {
  const double level = phase >= start && phase < end ? 2 * phase : 0;
  return level - (end * end - start * start) +
    start * edge(phase, start, step) - end * edge(phase, end, step);
}

double saw(int mode, double phase, double step, double width) noexcept {
  const double ramp = 2 * phase - 1 - blep(phase, step);
  switch (mode) {
    case 1: return ramp;
    case 2:
    case 3: {
      const double gap = mode == 2 ? .25 : .5 * width;
      if (gap == 0) return ramp;
      if (gap == .5) return 0;
      return rampWindow(phase, gap, .5, step) +
             rampWindow(phase, .5 + gap, 1, step);
    }
    case 4:
    case 5: {
      constexpr unsigned allSlots = 0xff;
      constexpr unsigned sparseSlots = 0xcc; // Slots 2, 3, 6 and 7.
      const unsigned slots = mode == 4 ? allSlots : sparseSlots;
      const double blend = spectralGain(8 * step);
      double value = 0;
      for (int i = 0; i < 8 && blend > 0; ++i) {
        if (slots & (1u << i))
          value += rampWindow(phase, (i + .5) / 8, (i + 1.0) / 8, step);
      }
      // Blend to the fundamental when the narrow windows become unresolved.
      return blend * value + (1 - blend) * .5 * ramp;
    }
    default: return 0;
  }
}

double sub(int mode, double phase, double step) noexcept {
  switch (mode) {
    case 0: return gate(wrap(phase - .5), .5, step);
    case 1: case 5: return gate(wrap(phase - .75), .25, step);
    case 2: return gate(wrap(phase - .625), .125, step) +
                   gate(wrap(phase - .875), .125, step);
    case 3: return gate(wrap(phase - .5625), .0625, step) +
                   gate(wrap(phase - .6875), .0625, step) +
                   gate(wrap(phase - .8125), .0625, step) +
                   gate(wrap(phase - .9375), .0625, step);
    case 4: return gate(wrap(phase - .75), .5, step);
    default: return 0;
  }
}
} // namespace

double Voice::oscillator(Note& note, double width, double pitchStep) noexcept {
  note.phase += pitchStep;
  if (note.phase >= 4) note.phase = 4 * wrap(note.phase * 0.25);
  const double phase = wrap(note.phase);
  const double step = std::min(pitchStep, 0.5);
  const int pulse = patch.get(pulseWave);
  double primary = saw(patch.get(sawWave), phase, step, width);
  // JU-1 manual pp. 20–22. Pulse 03 narrows from a square to a closed gate.
  if (pulse == 1) primary += 2 * gate(wrap(phase - .5), .5, step);
  if (pulse == 2) primary += 2.12 * gate(wrap(phase - .75), .25, step);
  if (pulse == 3 && width < 1) {
    const double duty = .5 * (1 - width);
    primary += 2 * gate(wrap(phase + duty), duty, step);
  }

  const int subMode = patch.get(subWave);
  const double subLevelMix = patch.get(subLevel) / 3.0;
  const double division = subMode < 4 ? 0.5 : 0.25;
  const double subStep = pitchStep * division;
  const double subWaveform = subLevelMix > 0 ?
    sub(subMode, wrap(note.phase * division), std::min(subStep, 0.5)) : 0;
  // Independent deterministic white noise, generated only while the bank is heard.
  double noise = 0;
  if (patch.get(noiseLevel)) {
    noiseState ^= noiseState << 13;
    noiseState ^= noiseState >> 17;
    noiseState ^= noiseState << 5;
    noise = (noiseState / 2147483648.0 - 1) * (patch.get(noiseLevel) / 3.0);
  }
  const double mixed = .5 * spectralGain(pitchStep) * primary +
    .78 * subLevelMix * spectralGain(subStep) * subWaveform + .79 * noise;
  note.oscillatorLow += oscillatorCoupling * (mixed - note.oscillatorLow);
  return mixed - note.oscillatorLow;
}

double Voice::tick() noexcept {
  const auto stereo = tickStereo();
  return .5 * (stereo.left + stereo.right);
}

StereoSample Voice::tickStereo() noexcept {
  while (count && queue[first].frame == cursor) {
    apply(queue[first++]);
    --count;
  }
  if (count) ++cursor;
  else { first = 0; cursor = 0; }
  highPass += smoothing * (highPassTarget - highPass);
  highPassMix += smoothing * (hpfMix[patch.get(hpf)] - highPassMix);
  if (std::abs(highPassMix) < 1e-9) highPassMix = 0;
  resonanceState.firstDamping += smoothing * (resonanceTarget.firstDamping - resonanceState.firstDamping);
  resonanceState.secondDamping += smoothing * (resonanceTarget.secondDamping - resonanceState.secondDamping);
  resonanceState.gain += smoothing * (resonanceTarget.gain - resonanceState.gain);
  resonanceState.cutoffScale += smoothing * (resonanceTarget.cutoffScale - resonanceState.cutoffScale);

  constexpr double tau = 2 * pi;
  const double depth = patch.get(pulseWidth) / 127.0;
  const double width = depth * (pwmStep ? .5 - .5 * std::cos(tau * pwmPhase) : 1);
  if (pwmStep) pwmPhase = wrap(pwmPhase + pwmStep);
  // The LFO runs continuously. Each note applies its own delay and fade.
  const double triangle = 1 - 4 * std::abs(wrap(lfoPhase + .25) - .5);
  lfoPhase = wrap(lfoPhase + lfoStep);
  double mixed = 0;
  for (auto& note : notes) {
    if (!note.age) continue;
    const bool sounding = note.held || note.sustained;
    if (!sounding) note.envelope.release();
    const double envelope = note.envelope.tick(envelopeShape, sampleSeconds * note.keyRate / timeScale);
    const int ampMode = patch.get(vcaEnvelopeMode);
    const bool gateMode = ampMode & 1;
    const double amplitude = gateMode ? double(sounding) : envelope;
    const double velocity = ampMode & 2 ? .1 + .9 * note.velocity : 1;
    const double pressure = std::max(note.pressure, channels[note.channel].pressure) / 127.0;
    const double vca = std::min(1.0, ampLevel + ampPressureRange * pressure);
    note.gain += smoothing * (amplitude * velocity * vca * patchLevel * channels[note.channel].level() - note.gain);
    if (!sounding && (gateMode || note.envelope.finished()) &&
        note.gain < 1e-9 && std::abs(note.tail) < 1e-9) {
      const int key = note.key, channel = note.channel;
      note = {};
      note.key = key;
      note.channel = channel;
      continue;
    }

    double lfo = 0;
    if ((pitchLfoRange || filterLfoRange) && note.lfoElapsed >= lfoDelaySeconds) {
      const double fade = lfoFadeSeconds > 0 ?
        std::min(1.0, (note.lfoElapsed - lfoDelaySeconds) / lfoFadeSeconds) : 1;
      lfo = triangle * fade;
    }
    note.lfoElapsed += sampleSeconds;

    const int pitchMode = patch.get(dcoEnvelopeMode);
    const double pitchEnvelope = envelope * (pitchMode & 1 ? -1 : 1) *
      (pitchMode & 2 ? note.velocity : 1);
    const double lever = 4 * (channels[note.channel].modWheel / 127.0) *
                         (patch.get(modulationSensitivity) / 127.0) * triangle;
    const double pitch = pitchEnvelopeRange * pitchEnvelope +
                         std::clamp(pitchLfoRange * lfo + lever, -4.0, 4.0) +
                         pitchPressureRange * pressure + note.glideOffset;
    if (note.glideFrames > 0) {
      --note.glideFrames;
      note.glideOffset = note.glideFrames ? note.glideOffset + note.glideStep : 0;
    }
    const double pitchStep = note.step * (pitch == 0 ? 1 : std::exp2(pitch / 12));
    const int filterMode = patch.get(vcfEnvelopeMode);
    const double vcfEnvelope = filterMode == 3 ? note.velocity :
      envelope * (filterMode == 1 ? -1 : filterMode == 2 ? note.velocity : 1);
    const double cutoffTarget = std::clamp(baseCutoff +
      filterEnvRange * vcfEnvelope + filterPressureRange * pressure + filterLfoRange * lfo,
      0.0, 127.0);
    note.filterCutoff += smoothing * (cutoffTarget - note.filterCutoff);
    const double hz = filterCutoffHz(note.filterCutoff) * note.filterKeyScale * resonanceState.cutoffScale;
    const double g = std::tan(pi * std::min(.45, hz * sampleSeconds));
    const double wave = oscillator(note, width, pitchStep);
    note.output = note.gain * note.filter.tick(wave, highPass, highPassMix, g, resonanceState, shelfG);
    mixed += note.output + note.tail;
    note.tail *= tailDecay;
  }
  // Match TAL-Pha's level for single sources. See docs/factory-reference.md.
  constexpr double mixGain = .25;
  const auto stereo = stereoChorus.tick(mixGain * mixed, patch.get(chorus) != 0);
  // Leave ordinary levels untouched and cap extreme peaks smoothly after the chorus.
  const auto bound = [](double value) {
    const double magnitude = std::abs(value);
    return magnitude <= .75 ? value : std::copysign(.75 + .25 * std::tanh(4 * (magnitude - .75)), value);
  };
  return {bound(stereo.left), bound(stereo.right)};
}
} // namespace juno
