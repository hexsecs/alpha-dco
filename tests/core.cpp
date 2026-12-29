#include "Voice.h"
#include "ToneSysEx.h"
#include "PresetSession.h"
#include "../ios/StandaloneMidi.h"
#include "../ios/MidiLearn.h"
#include "../ios/PlayMonitor.h"
#include <cmath>
#include <cstdlib>
#include <iostream>
#include <string_view>
#include <vector>

#define CHECK(expr) do { if (!(expr)) { std::cerr << __LINE__ << " failed: " #expr "\n"; std::exit(1); } } while (0)
using namespace juno;

void patchTest() {
  Patch a, b;
  const Patch::State golden{'A','J',1,48,0,0,0,3,1,0,1,2,1,1,1,16,10,0,58,43,
    80,34,24,72,69,12,102,32,47,38,24,113,41,81,52,58,79,57,88,2,32,32,32,32,0,0,32,
    100,12,127,12,63};
  CHECK(a.save() == golden);
  for (size_t i = 0; i < parameters.size(); ++i) {
    const auto p = parameters[i];
    CHECK(p.name[0] && p.minimum <= p.initial && p.initial <= p.maximum);
    CHECK(a.set(i, p.minimum) && !a.set(i, p.minimum-1));
    CHECK(a.set(i, p.maximum) && !a.set(i, p.maximum+1));
    CHECK(a.get(i) == p.maximum);
  }
  CHECK(!a.set(parameters.size(), 0));
  CHECK(a.effectiveCutoff() == 127);
  CHECK(a.set(cutoff, 120) && a.effectiveCutoff() == 127);
  CHECK(a.set(brilliance, 0) && a.effectiveCutoff() == 120);
  CHECK(a.set(brilliance, -32) && a.effectiveCutoff() == 88);
  auto bytes = a.save();
  CHECK(b.restore(bytes.data(), bytes.size()) && b.save() == bytes);
  for (size_t i = 0; i < bytes.size(); ++i) {
    auto bad = golden;
    bad[i] = 255;
    CHECK(!b.restore(bad.data(), bad.size()) && b.save() == bytes);
  }
  CHECK(!b.restore(nullptr, bytes.size()));
  CHECK(!b.restore(bytes.data(), bytes.size()+1));
  CHECK(!b.restore(bytes.data(), bytes.size()-1));
  bytes[3] = untunedParameterCount; // Before tuning, each new field takes its neutral default.
  CHECK(b.restore(bytes.data(), bytes.size()-5) && b.get(modulationSensitivity) == 127);
  CHECK(tuningHz(b.get(masterTune)) == 440 && b.keyOffset() == 0 && b.get(patchVolume) == 127 && b.get(detune) == 0);
  bytes[3] = glideOnlyParameterCount;
  CHECK(b.restore(bytes.data(), bytes.size()-7) && b.get(glide) == 127 && b.get(portamento) == 1);
  bytes[3] = legacyParameterCount;
  CHECK(b.restore(bytes.data(), bytes.size()-8) && b.get(glide) == 0 && b.get(portamento) == 0);
  CHECK(b.get(modulationSensitivity) == 32);
  CHECK(b.set(cutoff, 12));
  b.retainPerformanceFrom(a);
  CHECK(b.get(glide) == 127 && b.get(modulationSensitivity) == 127 && b.get(cutoff) == 12);
  // Tuning and transpose stay with the player. Volume, key shift and detune come with the sound.
  CHECK(b.get(masterTune) == 240 && b.get(transpose) == 12);
  CHECK(b.get(patchVolume) == 127 && b.get(keyShift) == 0 && b.get(detune) == 0);
}

void presetSessionTest() {
  PresetSession state;
  state.id = "user.5";
  state.name = "Daylight";
  CHECK(state.patch.set(cutoff, 86) && state.baseline.set(cutoff, 32));
  CHECK(state.patch.set(glide, 99) && state.baseline.set(glide, 40));
  for (int note : {64, 67, 72}) state.chord.add(note);
  state.chord.enabled = true;
  const auto encoded = state.save();
  PresetSession restored;
  CHECK(restored.restore(encoded.data(), encoded.size()));
  CHECK(restored.id == state.id && restored.name == state.name);
  CHECK(restored.patch == state.patch && restored.baseline == state.baseline);
  CHECK(restored.chord.pack() == state.chord.pack());
  CHECK(!restored.restore(encoded.data(), encoded.size() - 1));
  auto invalid = encoded;
  invalid[4] = 3;
  CHECK(!restored.restore(invalid.data(), invalid.size()));
  CHECK(restored.name == state.name && restored.patch == state.patch);
  auto previous = encoded;
  const auto patchSize = Patch::State{}.size();
  constexpr size_t added = parameters.size() - legacyParameterCount;
  previous.erase(previous.begin() + 7 + 2 * patchSize - added, previous.begin() + 7 + 2 * patchSize);
  previous.erase(previous.begin() + 7 + patchSize - added, previous.begin() + 7 + patchSize);
  previous[7 + 3] = legacyParameterCount;
  previous[7 + 4 + legacyParameterCount + 3] = legacyParameterCount;
  CHECK(restored.restore(previous.data(), previous.size()));
  CHECK(restored.name == state.name && restored.patch.get(cutoff) == 86);
  CHECK(restored.patch.get(glide) == 0 && restored.baseline.get(glide) == 0);
  // Version 1 is the same session without a chord.
  auto beforeChord = encoded;
  beforeChord[4] = 1;
  CHECK(!restored.restore(beforeChord.data(), beforeChord.size()));
  beforeChord.resize(beforeChord.size() - 4);
  restored.chord = state.chord;
  CHECK(restored.restore(beforeChord.data(), beforeChord.size()));
  CHECK(restored.chord.pack() == 0 && restored.name == state.name && restored.patch == state.patch);
  invalid = encoded;
  invalid[invalid.size() - 4] = 128 | 7; // Too many notes.
  CHECK(!restored.restore(invalid.data(), invalid.size()));
  invalid = encoded;
  std::swap(invalid[invalid.size() - 1], invalid[invalid.size() - 2]); // Out of order.
  CHECK(!restored.restore(invalid.data(), invalid.size()));
  auto learning = state;
  learning.chord.learning = true;
  CHECK(learning.save() == encoded); // An unfinished recording is not part of the session.
  invalid = encoded;
  invalid[invalid.size() - 5] = 0;
  CHECK(!restored.restore(invalid.data(), invalid.size()));
  const auto legacy = state.patch.save();
  CHECK(restored.restore(legacy.data(), legacy.size()) && restored.patch == state.patch);
  CHECK(restored.chord.pack() == 0);
  CHECK(restored.id == "factory.soft-focus" && restored.name == "Soft Focus");
}

void midiTest() {
  Voice v;
  v.reset(48000);
  v.setParameter(vcaEnvelopeMode, 3);
  CHECK(!v.midi(0, 0x90, 128, 1));
  CHECK(v.midi(12, 0x90, 69, 93));
  for (int i=0; i<5; ++i) CHECK(v.tick() == 0);
  CHECK(v.midi(15, 0x90, 69, 0));
  for (int i=0; i<7; ++i) CHECK(v.tick() == 0);
  CHECK(v.tick() != 0);
  for (int i=0; i<5000; ++i) v.tick();
  CHECK(v.tick() == 0);
  CHECK(v.midi(0, 0x92, 60, 60));
  CHECK(v.midi(1, 0x92, 67, 60));
  CHECK(v.midi(2, 0x82, 67, 0));
  for (int i=0; i<5000; ++i) v.tick();
  CHECK(v.tick() != 0);
  CHECK(v.midi(0, 0xb2, 123, 0));
  for (int i=0; i<5000; ++i) v.tick();
  CHECK(v.tick() == 0);
  for (int i=0; i<256; ++i) CHECK(v.midi(i, 0x90, i%128, 90));
  CHECK(!v.midi(256, 0x80, 12, 0));
  for (int i=0; i<300; ++i) CHECK(v.tick() == 0);
  CHECK(v.midi(2, 0xc2, 5, 0));
  CHECK(v.tick() == 0 && v.takeProgramChange() == -1);
  CHECK(v.tick() == 0 && v.takeProgramChange() == -1);
  CHECK(v.tick() == 0 && v.takeProgramChange() == 5 && v.takeProgramChange() == -1);
  CHECK(!v.midi(0, 0xc2, 128, 0));
}

void isolate(Voice& voice, int rate, ParameterId wave, int mode, int cutoffValue = 127) {
  Patch patch;
  patch.set(vcaEnvelopeMode, 3);
  patch.set(vcaLevel, 127);
  patch.set(hpf, 0);
  patch.set(resonance, 0);
  patch.set(chorus, 0);
  patch.set(vcfLfoDepth, 0);
  patch.set(vcfEnvelopeDepth, 0);
  patch.set(vcfKeyFollow, 0);
  patch.set(vcfAftertouch, 0);
  patch.set(dcoLfoDepth, 0);
  patch.set(dcoEnvelopeDepth, 0);
  patch.set(pulseWave, 0);
  patch.set(sawWave, 0);
  patch.set(noiseLevel, 0);
  patch.set(subLevel, wave == subWave ? 3 : 0);
  patch.set(pwmRate, 0);
  patch.set(cutoff, cutoffValue);
  patch.set(wave, mode);
  voice.setPatch(patch);
  voice.reset(rate);
}

void advance(Voice& voice, int frames) {
  for (int i = 0; i < frames; ++i) voice.tick();
}

double tonePower(const std::vector<double>& samples, int rate, double hz) {
  constexpr double tau = 6.283185307179586;
  double cosine = 0, sine = 0;
  for (size_t i = 0; i < samples.size(); ++i) {
    const double phase = tau * hz * i / rate;
    cosine += samples[i] * std::cos(phase);
    sine += samples[i] * std::sin(phase);
  }
  const double size = samples.size();
  return (cosine * cosine + sine * sine) * 2 / (size * size);
}

double totalPower(const std::vector<double>& samples) {
  double sum = 0;
  for (double value : samples) sum += value * value;
  return sum / samples.size();
}

std::vector<double> capture(Voice& voice, int frames) {
  std::vector<double> samples(frames);
  for (auto& sample : samples) {
    sample = voice.tick();
    CHECK(std::isfinite(sample) && std::abs(sample) <= 1);
  }
  return samples;
}

void portamentoTest() {
  constexpr int rate = 48000;
  const auto crossings = [](const auto& samples) {
    int count = 0;
    for (size_t i = 1; i < samples.size(); ++i) count += samples[i-1] > 0 && samples[i] <= 0;
    return count;
  };
  Voice fresh, gliding;
  isolate(fresh, rate, sawWave, 1);
  gliding = fresh;
  gliding.setParameter(glide, 127);
  CHECK(fresh.midi(0, 0x90, 57, 127) && gliding.midi(0, 0x90, 57, 127));
  CHECK(capture(fresh, rate / 10) == capture(gliding, rate / 10));
  CHECK(gliding.midi(0, 0x80, 57, 0));
  advance(gliding, rate / 4);
  auto disabled = gliding;
  auto panel = gliding;
  auto panelEnabled = gliding;
  panelEnabled.setParameter(portamento, 1);
  CHECK(panel.midi(0, 0x90, 69, 127));
  CHECK(panelEnabled.midi(0, 0x90, 69, 127));
  CHECK(disabled.midi(0, 0xb0, 65, 0) && disabled.midi(0, 0x90, 69, 127));
  CHECK(gliding.midi(0, 0xb0, 5, 64) && gliding.midi(0, 0xb0, 65, 127) &&
        gliding.midi(0, 0x90, 69, 127));
  const int early = crossings(capture(gliding, rate / 20));
  const int off = crossings(capture(disabled, rate / 20));
  CHECK(early >= 10 && early <= 13 && off >= 20 && off <= 23);
  CHECK(crossings(capture(panel, rate / 20)) == off);
  CHECK(crossings(capture(panelEnabled, rate / 20)) < off);
  advance(gliding, rate);
  CHECK(tonePower(capture(gliding, rate / 5), rate, 440) > .00005);
}

void polyphonyTest() {
  {
    Voice mono;
    mono.setMonophonic(true);
    isolate(mono, 48000, sawWave, 1);
    CHECK(mono.midi(0, 0x90, 60, 120));
    CHECK(mono.midi(128, 0x90, 67, 120));
    CHECK(mono.midi(256, 0x80, 60, 0));
    advance(mono, 4800);
    auto slots = mono.cursors();
    CHECK(slots[0].segment >= 0);
    for (size_t i = 1; i < slots.size(); ++i) CHECK(slots[i].segment == -1);
  }
  constexpr int rate = 48000;
  Voice voice;
  isolate(voice, rate, sawWave, 1);
  const int keys[]{57, 61, 65, 69, 73, 77, 81};
  const auto hz = [](int key) { return 440 * std::exp2((key - 69) / 12.0); };
  for (int i = 0; i < 6; ++i) CHECK(voice.midi(0, 0x90, keys[i], 127));
  advance(voice, rate / 10);
  auto chord = capture(voice, rate / 2);
  for (int i = 0; i < 6; ++i) CHECK(tonePower(chord, rate, hz(keys[i])) > 0.00005);

  CHECK(voice.midi(0, 0x91, keys[6], 127));
  CHECK(voice.midi(0, 0x80, keys[0], 0)); // Stolen key owns no slot.
  advance(voice, rate / 10);
  chord = capture(voice, rate / 2);
  CHECK(tonePower(chord, rate, hz(keys[0])) < 0.000001);
  for (int i = 1; i < 7; ++i) CHECK(tonePower(chord, rate, hz(keys[i])) > 0.00005);

  CHECK(voice.midi(0, 0xb0, 123, 0)); // Channel 1 survives channel 0 all-notes-off.
  CHECK(voice.midi(0, 0xe1, 127, 127));
  advance(voice, rate / 10);
  auto bent = capture(voice, rate / 2);
  CHECK(tonePower(bent, rate, hz(keys[6] + 2)) > 0.00005);
  CHECK(tonePower(bent, rate, hz(keys[6])) < 0.000001);
  CHECK(voice.midi(0, 0xb1, 64, 127));
  CHECK(voice.midi(0, 0x81, keys[6], 0));
  advance(voice, rate / 10);
  CHECK(totalPower(capture(voice, rate / 10)) > 0.00005);
  CHECK(voice.midi(0, 0xb0, 64, 0)); // Another channel cannot release this pedal.
  advance(voice, rate / 10);
  CHECK(totalPower(capture(voice, rate / 10)) > 0.00005);
  CHECK(voice.midi(0, 0x91, keys[6], 127));
  CHECK(voice.midi(0, 0x91, keys[6], 100)); // Repeat replaces the same slot.
  CHECK(voice.midi(0, 0xb1, 64, 0));
  CHECK(voice.midi(0, 0x91, keys[6], 0));
  advance(voice, rate / 5);
  CHECK(voice.tick() == 0);
}

std::vector<double> isolatedWave(int rate, ParameterId wave, int mode, int key,
                                 int range = 1, int width = 58, int speed = 0) {
  Voice voice;
  isolate(voice, rate, wave, mode);
  voice.setParameter(dcoRange, range);
  voice.setParameter(pulseWidth, width);
  voice.setParameter(pwmRate, speed);
  CHECK(voice.midi(0, 0x90, key, 127));
  advance(voice, rate / 10);
  return capture(voice, rate / 5);
}

void waveformTest() {
  for (int rate : {44100, 48000}) {
    for (auto wave : {pulseWave, sawWave, subWave}) {
      std::vector<std::vector<double>> shapes;
      for (int mode = 0; mode <= parameters[wave].maximum; ++mode) {
        auto low = isolatedWave(rate, wave, mode, 69);
        if (wave != subWave && mode == 0) {
          CHECK(totalPower(low) == 0);
          continue;
        }
        const int division = wave != subWave ? 1 : mode < 4 ? 2 : 4;
        CHECK(tonePower(low, rate, 440.0 / division) > 0.000001);
        for (const auto& previous : shapes) CHECK(low != previous);
        shapes.push_back(low);

        // At a coherent high pitch, energy outside harmonics below Nyquist is
        // folded content. This bounds error without claiming alias-free output.
        const auto high = isolatedWave(rate, wave, mode, 105);
        const double power = totalPower(high);
        double harmonicPower = tonePower(high, rate, 0) / 2;
        const double fundamental = 3520.0 / division;
        for (double hz = fundamental; hz < rate * 0.5; hz += fundamental)
          harmonicPower += tonePower(high, rate, hz);
        CHECK(power > 0.000001 && (power - harmonicPower) / power < 0.12);
      }
    }
    for (int range = 0; range <= 3; ++range) {
      const double hz = 440 * std::exp2(1 - range);
      const auto samples = isolatedWave(rate, pulseWave, 1, 69, range);
      CHECK(tonePower(samples, rate, hz) > 0.00005);
    }
    const auto square = isolatedWave(rate, pulseWave, 1, 69);
    const auto quarter = isolatedWave(rate, pulseWave, 2, 69);
    CHECK(tonePower(square, rate, 880) < .001 * tonePower(square, rate, 440));
    CHECK(tonePower(quarter, rate, 880) > .2 * tonePower(quarter, rate, 440));

    const auto ramp = isolatedWave(rate, sawWave, 1, 69);
    const auto manualSquare = isolatedWave(rate, pulseWave, 3, 69, 1, 0);
    for (size_t i = 0; i < square.size(); ++i)
      CHECK(std::abs(manualSquare[i] - square[i]) < 1e-10);
    double previous = totalPower(square);
    for (int depth : {42, 64, 102, 127}) {
      const auto pulse = isolatedWave(rate, pulseWave, 3, 69, 1, depth);
      CHECK(totalPower(pulse) < previous);
      previous = totalPower(pulse);
    }
    CHECK(previous == 0);
    CHECK(isolatedWave(rate, sawWave, 3, 69, 1, 0) == ramp);
    const auto wide = isolatedWave(rate, sawWave, 3, 69, 1, 127);
    CHECK(totalPower(wide) == 0);

    for (auto bank : {pulseWave, sawWave}) {
      Voice pwm;
      isolate(pwm, rate, bank, 3);
      pwm.setParameter(pulseWidth, 96);
      pwm.setParameter(pwmRate, 127);
      CHECK(pwm.midi(0, 0x90, 69, 127));
      advance(pwm, rate / 5);
      const auto modulated = capture(pwm, rate);
      CHECK(tonePower(modulated, rate, 460) > .01 * tonePower(modulated, rate, 440));
      CHECK(tonePower(modulated, rate, 460) > 100 * tonePower(modulated, rate, 459));
    }
    double last = 0;
    for (int level = 0; level <= 3; ++level) {
      const double power = totalPower(isolatedWave(rate, noiseLevel, level, 69));
      if (level) CHECK(power > last);
      else CHECK(power == 0);
      last = power;
    }
  }
}

std::vector<double> audio(int rate, int block, int value) {
  Voice v;
  isolate(v, rate, sawWave, 1, value);
  std::vector<double> result(rate);
  for (int start=0; start<rate; start+=block) {
    if (!start) CHECK(v.midi(0, 0x90, 69, 127));
    if (start <= rate/2 && start+block > rate/2)
      CHECK(v.midi(rate/2-start, 0x80, 69, 0));
    for (int i=start; i<std::min(rate, start+block); ++i) {
      result[i] = v.tick();
      CHECK(std::isfinite(result[i]) && std::abs(result[i]) <= 0.35);
    }
  }
  CHECK(result.back() == 0);
  return result;
}

void renderTest() {
  for (int rate : {44100,48000,96000}) {
    auto open = audio(rate, 64, 127);
    auto dark = audio(rate, 128, 0);
    CHECK(open == audio(rate, 511, 127));
    double hi=0, lo=0;
    int cycles=0;
    for (int i=rate/10; i<rate/2; ++i) {
      hi += open[i]*open[i];
      lo += dark[i]*dark[i];
      cycles += open[i-1] <= 0 && open[i] > 0;
    }
    CHECK(hi > 20*lo && lo > 0 && std::abs(cycles-176) <= 1);
  }
}

void envelopeTest() {
  EnvelopeShape shape{{.125, .125, .125, .25}, {1, .75, .5}};
  Envelope envelope;
  CHECK(envelope.finished() && envelope.tick(shape, .125) == 0);
  envelope.trigger();
  CHECK(envelope.tick(shape, .0625) == .5);
  CHECK(envelope.tick(shape, .0625) == 1);
  CHECK(envelope.tick(shape, .0625) == .875);
  CHECK(envelope.tick(shape, .0625) == .75);
  CHECK(envelope.tick(shape, .0625) == .625);
  CHECK(envelope.tick(shape, .0625) == .5);
  CHECK(envelope.tick(shape, 8) == .5);
  envelope.release();
  CHECK(envelope.tick(shape, .125) == .25);
  CHECK(envelope.tick(shape, .125) == 0 && envelope.finished());

  for (double elapsed : {.0625, .1875, .3125}) {
    envelope.trigger();
    const double level = envelope.tick(shape, elapsed);
    envelope.release();
    CHECK(envelope.tick(shape, .125) == level / 2);
    envelope.trigger(envelope.value());
    CHECK(envelope.tick(shape, .0625) == (1 + level / 2) / 2);
  }

  EnvelopeShape instant{{0, 0, 0, 0}, {1, .75, .5}};
  envelope.trigger();
  CHECK(envelope.tick(instant, 0) == .5);
  envelope.release();
  CHECK(envelope.tick(instant, 0) == 0 && envelope.finished());

  EnvelopeShape crossed{{.015625, 0, .015625, 0}, {1, .75, .5}};
  envelope.trigger();
  CHECK(envelope.tick(crossed, .0234375) == .625);
  CHECK(envelopeTimeSeconds(0) == 0 && envelopeTimeSeconds(127) > 30);
  CHECK(std::abs(envelopeTimeSeconds(64) - .412) < 1e-9);
  CHECK(std::abs(envelopeTimeSeconds(64, EnvelopeTime::Release) - 2.27) < 1e-9);
  EnvelopeShape curved{{0, 0, 0, 1}, {1, 1, 1}, {0, 0, 0, 5.75}};
  envelope.trigger();
  CHECK(envelope.tick(curved, 0) == 1);
  envelope.release();
  CHECK(envelope.tick(curved, .5) < .1);
  CHECK(envelope.tick(curved, .5) == 0 && envelope.finished());
  CHECK(envelopeTimeScale(-16) == .5 && envelopeTimeScale(16) == 2);
  CHECK(envelopeKeyRate(72, 127) == 2 && envelopeKeyRate(48, 127) == .5);
  CHECK(envelopeKeyRate(24, 0) == 1);
}

void modulationTest() {
  constexpr int rate = 48000;
  const auto voiceAtA = [] {
    Voice voice;
    isolate(voice, rate, sawWave, 1);
    voice.setParameter(t1, 0);
    voice.setParameter(t2, 0);
    voice.setParameter(t3, 0);
    voice.setParameter(l3, 127);
    return voice;
  };
  auto samplePitch = [&](int mode, int velocity) {
    auto voice = voiceAtA();
    voice.setParameter(dcoEnvelopeDepth, 127);
    voice.setParameter(dcoEnvelopeMode, mode);
    CHECK(voice.midi(0, 0x90, 69, velocity));
    advance(voice, rate / 5);
    return capture(voice, rate / 5);
  };
  const auto normal = samplePitch(0, 63);
  const auto inverted = samplePitch(1, 63);
  const double octaveShift = 31.5 / 12;
  const double velocityShift = octaveShift * 63.0 / 127;
  CHECK(tonePower(normal, rate, 440 * std::exp2(octaveShift)) > .00004);
  CHECK(tonePower(inverted, rate, 440 * std::exp2(-octaveShift)) > .00004);
  CHECK(tonePower(samplePitch(2, 63), rate, 440 * std::exp2(velocityShift)) > .00004);
  CHECK(tonePower(samplePitch(3, 63), rate, 440 * std::exp2(-velocityShift)) > .00004);
  CHECK(dcoEnvelopeSemitones(5) == 0 && dcoEnvelopeSemitones(6) == .5);
  CHECK(dcoEnvelopeSemitones(64) == 7.5 && dcoEnvelopeSemitones(96) == 16);

  auto delayed = voiceAtA();
  auto dry = delayed;
  delayed.setParameter(dcoLfoDepth, 127);
  delayed.setParameter(lfoDelay, 64);
  delayed.setParameter(lfoRate, 64);
  CHECK(delayed.midi(0, 0x90, 69, 127) && dry.midi(0, 0x90, 69, 127));
  CHECK(std::abs(lfoDelayTimeSeconds(64) - .417) < 1e-9);
  CHECK(std::abs(lfoFadeTimeSeconds(64) - .392) < 1e-9);
  const int before = int(.417 * rate);
  CHECK(capture(delayed, before) == capture(dry, before));
  auto faster = delayed;
  faster.setParameter(modulationRate, 16);
  const auto modulated = capture(delayed, rate / 3);
  CHECK(modulated != capture(dry, rate / 3) && modulated != capture(faster, rate / 3));

  const auto vibratoRange = [&](int depth, int wheel = 0, int sensitivity = 32, int wheelChannel = 0) {
    auto voice = voiceAtA();
    voice.setParameter(lfoDelay, 0);
    voice.setParameter(lfoRate, 64);
    voice.setParameter(dcoLfoDepth, depth);
    voice.setParameter(modulationSensitivity, sensitivity);
    CHECK(voice.midi(0, 0xb0 | wheelChannel, 1, wheel));
    CHECK(voice.midi(0, 0x90, 84, 127));
    advance(voice, rate / 5);
    const auto samples = capture(voice, rate);
    double last = 0, minimum = 0, maximum = 0;
    for (size_t i = 1; i < samples.size(); ++i) {
      if (samples[i - 1] < 0 || samples[i] >= 0) continue;
      const double crossing = i - 1 + samples[i - 1] / (samples[i - 1] - samples[i]);
      if (last) {
        const double cents = 1200 * std::log2(rate / ((crossing - last) * 1046.502261));
        minimum = std::min(minimum, cents);
        maximum = std::max(maximum, cents);
      }
      last = crossing;
    }
    return (maximum - minimum) / 2;
  };
  CHECK(std::abs(vibratoRange(64) - 122) < 5);
  CHECK(std::abs(vibratoRange(127) - 400) < 6);
  CHECK(std::abs(vibratoRange(0, 127, 127) - 400) < 6);
  CHECK(vibratoRange(0, 127, 0) < 5 && vibratoRange(0, 127, 127, 1) < 5);
  auto filterAtA = [&](int wheelChannel, int wheel) {
    Voice voice;
    isolate(voice, rate, noiseLevel, 3, 70);
    voice.setParameter(vcfLfoDepth, 64);
    voice.setParameter(modulationSensitivity, 127);
    voice.setParameter(lfoDelay, 0);
    CHECK(voice.midi(0, 0xb0 | wheelChannel, 1, wheel));
    CHECK(voice.midi(0, 0x90, 69, 127));
    advance(voice, rate / 5);
    return capture(voice, rate / 4);
  };
  const auto filterBaseline = filterAtA(0, 0);
  CHECK(filterAtA(0, 127) == filterBaseline && filterAtA(1, 127) == filterBaseline);

  auto pressure = voiceAtA();
  pressure.setParameter(dcoAftertouch, 127);
  CHECK(pressure.midi(0, 0x90, 69, 127));
  CHECK(pressure.midi(0, 0xa0, 69, 127));
  advance(pressure, rate / 10);
  const double pressedPitch = 440 * std::exp2(2.0 / 12);
  CHECK(tonePower(capture(pressure, rate / 5), rate, pressedPitch) > .00005);
  CHECK(pressure.midi(0, 0xd0, 0, 0));
  advance(pressure, rate / 10);
  CHECK(tonePower(capture(pressure, rate / 5), rate, 440) > .00005);

  auto sustained = voiceAtA();
  sustained.setParameter(vcaEnvelopeMode, 2);
  sustained.setParameter(t4, 78);
  CHECK(sustained.midi(0, 0x90, 69, 127));
  advance(sustained, rate / 10);
  CHECK(sustained.midi(0, 0xb0, 64, 127));
  CHECK(sustained.midi(0, 0x80, 69, 0));
  CHECK(totalPower(capture(sustained, rate / 5)) > .00005);
  CHECK(sustained.midi(0, 0xb0, 64, 0));
  advance(sustained, before / 2);
  CHECK(totalPower(capture(sustained, 100)) > .000005);
  advance(sustained, int(envelopeTimeSeconds(78, EnvelopeTime::Release) * rate) + rate / 5);
  CHECK(sustained.tick() == 0);

  auto quiet = voiceAtA(), loud = quiet;
  quiet.setParameter(vcaEnvelopeMode, 2);
  loud.setParameter(vcaEnvelopeMode, 2);
  CHECK(quiet.midi(0, 0x90, 69, 64) && loud.midi(0, 0x90, 69, 127));
  advance(quiet, rate / 10);
  advance(loud, rate / 10);
  const double quietPower = totalPower(capture(quiet, rate / 10));
  const double loudPower = totalPower(capture(loud, rate / 10));
  CHECK(std::abs(quietPower / loudPower - std::pow(.1 + .9 * 64 / 127, 2)) < 1e-9);
}

void outputLevelTest() {
  // TAL-Pha 1.4.3 levels for a dry C4 saw at 48 kHz.
  constexpr int rate = 48000;
  const auto level = [](ParameterId id, int value, int envelopeMode, int velocity) {
    Voice voice;
    Patch patch;
    for (auto off : {pulseWave, subLevel, noiseLevel, chorus, resonance, dcoLfoDepth, dcoEnvelopeDepth,
                     vcfLfoDepth, vcfEnvelopeDepth, vcfKeyFollow, t1, t2, t3, t4}) patch.set(off, 0);
    for (auto full : {cutoff, vcaLevel, l1, l2, l3}) patch.set(full, 127);
    patch.set(hpf, 1);
    patch.set(vcaEnvelopeMode, envelopeMode);
    patch.set(id, value);
    voice.setPatch(patch);
    voice.reset(rate);
    CHECK(voice.midi(0, 0x90, 60, velocity));
    advance(voice, rate / 4);
    return 10 * std::log10(totalPower(capture(voice, rate / 2)));
  };
  const auto near = [](double actual, double expected) { return std::abs(actual - expected) < .2; };
  CHECK(near(level(vcaLevel, 127, 0, 100), -22.86));
  CHECK(near(level(vcaLevel, 96, 0, 100), -27.41));
  CHECK(near(level(vcaLevel, 64, 0, 100), -33.58));
  CHECK(near(level(vcaLevel, 32, 0, 100), -42.01));
  CHECK(near(level(vcaLevel, 0, 0, 100), -48.88));
  CHECK(near(level(l3, 64, 0, 100), -28.82));
  CHECK(near(level(vcaLevel, 127, 2, 100), -24.71));
  CHECK(near(level(vcaLevel, 127, 2, 64), -28.00));
  CHECK(near(level(vcaLevel, 127, 2, 1), -42.27));
  CHECK(near(level(vcaLevel, 64, 2, 64), -38.72));
}

void filterTest() {
  constexpr int rate = 48000;
  CHECK(filterCutoffHz(0) == 8);
  CHECK(std::abs(filterCutoffHz(127) - 33000) < 1e-8);
  CHECK(std::abs(filterCutoffHz(64) - 512.2) < 1e-9);
  CHECK(filterCutoffHz(64.5) > filterCutoffHz(64) && filterCutoffHz(64.5) < filterCutoffHz(65));
  CHECK(std::abs(chorusRateHz(64) - .299) < 1e-9);
  CHECK(std::abs(lfoRateHz(64) - 1.074) < 1e-9);
  const auto gainDb = [](int hz) {
    VoiceFilter filter;
    const double g = std::tan(pi * 400 / rate);
    const auto resonance = filterResonance(0);
    std::vector<double> rendered;
    for (int i = 0; i < rate / 4; ++i) {
      const double out = filter.tick(std::sin(2 * pi * hz * i / rate), 0, 0, g, resonance);
      if (i >= rate / 20) rendered.push_back(out);
    }
    return 10 * std::log10(tonePower(rendered, rate, hz) / .5);
  };
  CHECK(std::abs(gainDb(400) + 3.01) < .1);
  CHECK(std::abs(gainDb(3200) - gainDb(1600) + 24) < 1);
  auto fundamental = [](ParameterId id, int value, int note, int cutoffValue) {
    Voice voice;
    isolate(voice, rate, sawWave, 1, cutoffValue);
    voice.setParameter(id, value);
    CHECK(voice.midi(0, 0x90, note, 127));
    advance(voice, rate / 10);
    const double hz = 440 * std::exp2((note - 69) / 12.0);
    return tonePower(capture(voice, rate / 5), rate, hz);
  };
  const auto bass = fundamental(hpf, 0, 45, 127);
  double previous = bass;
  for (int mode = 1; mode <= 3; ++mode) {
    const auto filtered = fundamental(hpf, mode, 45, 127);
    CHECK(filtered < previous);
    previous = filtered;
  }
  CHECK(previous < bass * .2);
  const auto flat = fundamental(hpf, 1, 36, 127);
  CHECK(fundamental(hpf, 0, 36, 127) > 3.5 * flat);
  CHECK(fundamental(hpf, 2, 36, 127) < .12 * flat);
  CHECK(fundamental(resonance, 127, 69, 61) > 10 * fundamental(resonance, 0, 69, 61));
  const auto resonanceAt = [&](int value) {
    return 10 * std::log10(fundamental(resonance, value, 72, 64) /
                           fundamental(resonance, 0, 72, 64));
  };
  CHECK(std::abs(resonanceAt(64) - 8.1) < .5);
  CHECK(std::abs(resonanceAt(127) - 13.3) < 1.0);
  CHECK(std::abs(10 * std::log10(fundamental(hpf, 3, 36, 127) / flat) + 21.8) < .5);

  for (int sampleRate : {8000, 44100, 48000, 96000, 384000}) {
    Voice voice;
    Patch patch;
    for (size_t id = 0; id < parameters.size(); ++id) CHECK(patch.set(id, parameters[id].maximum));
    CHECK(patch.set(dcoRange, 1) && patch.set(pulseWave, 1) && patch.set(sawWave, 1));
    voice.setPatch(patch);
    voice.reset(sampleRate);
    for (int i = 0; i < 6; ++i) {
      CHECK(voice.midi(i, 0x90, 48 + i * 4, 127));
      CHECK(voice.midi(i + 8, 0xa0, 48 + i * 4, 127));
    }
    bool stereo = false;
    for (int i = 0; i < sampleRate / 3; ++i) {
      if (i % 137 == 0) {
        const int extreme = (i / 137) % 2;
        voice.setCutoff(extreme * 127);
        voice.setParameter(vcfEnvelopeMode, (i / 137) % 4);
        voice.setParameter(hpf, extreme * 3);
        voice.setParameter(chorusRate, extreme * 127);
      }
      const auto sample = voice.tickStereo();
      CHECK(std::isfinite(sample.left) && std::isfinite(sample.right));
      CHECK(std::abs(sample.left) <= 1 && std::abs(sample.right) <= 1);
      stereo |= std::abs(sample.left - sample.right) > 1e-5;
    }
    CHECK(stereo);
    CHECK(voice.midi(0, 0xb0, 120, 0));
    for (int i = 0; i < sampleRate / 10; ++i) {
      const auto sample = voice.tickStereo();
      CHECK(sample.left == 0 && sample.right == 0);
    }
  }
}

void chorusTest() {
  constexpr int rate = 48000;
  Voice bypass, wet;
  isolate(bypass, rate, sawWave, 1);
  wet = bypass;
  wet.setParameter(chorus, 1);
  wet.setParameter(chorusRate, 127);
  wet.reset(rate);
  CHECK(bypass.midi(0, 0x90, 57, 127) && wet.midi(0, 0x90, 57, 127));
  double stereoDifference = 0;
  for (int i = 0; i < rate / 4; ++i) {
    const auto dry = bypass.tickStereo();
    const auto effected = wet.tickStereo();
    CHECK(dry.left == dry.right);
    stereoDifference += std::abs(effected.left - effected.right);
  }
  CHECK(stereoDifference > 1);
  wet.setParameter(chorus, 0);
  for (int i = 0; i < rate / 5; ++i) {
    bypass.tickStereo();
    wet.tickStereo();
  }
  for (int i = 0; i < 1000; ++i) {
    const auto dry = bypass.tickStereo();
    const auto effected = wet.tickStereo();
    CHECK(effected.left == dry.left && effected.right == dry.right);
  }
}

std::vector<double> exercisePatch(const Patch& patch) {
  constexpr int rate = 16000;
  Voice voice;
  voice.setPatch(patch);
  voice.reset(rate);
  CHECK(voice.midi(0, 0x90, 69, 82));
  CHECK(voice.midi(rate / 16, 0xa0, 69, 113));
  CHECK(voice.midi(rate / 8, 0xe0, 127, 127));
  CHECK(voice.midi(rate / 4, 0x90, 50, 107));
  CHECK(voice.midi(rate / 2, 0x80, 69, 0));
  CHECK(voice.midi(rate * 5 / 8, 0x80, 50, 0));
  std::vector<double> samples;
  samples.reserve(rate * 2);
  for (int i = 0; i < rate; ++i) {
    const auto sample = voice.tickStereo();
    CHECK(std::isfinite(sample.left) && std::isfinite(sample.right));
    samples.push_back(sample.left);
    samples.push_back(sample.right);
  }
  return samples;
}

void signalControlsTest() {
  Patch initial;
  CHECK(initial.set(sawWave, 3));
  CHECK(initial.set(subWave, 1));
  CHECK(initial.set(dcoAftertouch, 37));
  CHECK(initial.set(vcaEnvelopeMode, 2));
  CHECK(initial.set(vcfKeyFollow, 28));
  const auto baseline = exercisePatch(initial);

  const int probes[]{3, 3, 3, 1, 1, 5, 2, 3, 2, 3, 0, 64, 64, 127, 110, 0,
                     30, 127, 112, 115, 127, 112, 45, 115, 92, 91,
                     69, 34, 80, 21, 84, 93, 99, 127, 127, 12, 24, 24, 24, 24};
  static_assert(std::size(probes) == glide);
  for (size_t id = 0; id < std::size(probes); ++id) {
    auto variation = initial;
    CHECK(variation.set(id, probes[id]));
    if (baseline == exercisePatch(variation)) {
      std::cerr << parameters[id].name << " did not affect audio" << std::endl;
      std::exit(1);
    }
  }
  for (auto mode : {dcoEnvelopeMode, vcfEnvelopeMode, vcaEnvelopeMode}) {
    for (int a = 0; a < 4; ++a) {
      auto first = initial;
      CHECK(first.set(mode, a));
      const auto reference = exercisePatch(first);
      for (int b = a + 1; b < 4; ++b) {
        auto second = first;
        CHECK(second.set(mode, b));
        CHECK(reference != exercisePatch(second));
      }
    }
  }
}

void toneModifyTest() {
  for (int base : {4, 123}) {
    Patch patch;
    for (auto id : {cutoff, lfoRate, dcoLfoDepth, vcfLfoDepth}) CHECK(patch.set(id, base));
    const auto stored = patch.save();
    const auto original = exercisePatch(patch);
    for (int limit : {-32, 32}) {
      for (auto offset : {brilliance, envelopeTime, modulationRate, modulationDepth})
        CHECK(patch.set(offset, limit));
      const int effective = std::clamp(base + limit, 0, 127);
      CHECK(patch.effectiveCutoff() == effective && patch.effectiveLfoRate() == effective);
      CHECK(patch.effectiveLfoDepth(dcoLfoDepth) == effective);
      CHECK(patch.effectiveLfoDepth(vcfLfoDepth) == effective);
      CHECK(exercisePatch(patch) != original);
      for (auto id : {cutoff, lfoRate, dcoLfoDepth, vcfLfoDepth}) CHECK(patch.get(id) == base);
    }
    for (auto offset : {brilliance, envelopeTime, modulationRate, modulationDepth})
      CHECK(patch.set(offset, 0));
    CHECK(patch.save() == stored);
    CHECK(exercisePatch(patch) == original);
  }
}

void standaloneMidiTest() {
  MidiLearn learn;
  CHECK(learn.armedParameter() == -1 && learn.receive(0, 74, 80).parameter == -1);
  learn.arm(cutoff);
  CHECK(learn.receive(0, 64, 127).parameter == -1 && learn.armedParameter() == cutoff);
  CHECK(learn.receive(0, 123, 0).parameter == -1 && learn.armedParameter() == cutoff);
  CHECK(learn.receive(16, 74, 80).parameter == -1 && learn.armedParameter() == cutoff);
  const auto acquired = learn.receive(2, 74, 80);
  CHECK(acquired.learned && acquired.parameter == cutoff && learn.armedParameter() == -1);
  CHECK(learn.receive(2, 74, 110).value == 110 && learn.receive(0, 74, 110).parameter == -1);
  learn.arm(brilliance);
  CHECK(learn.receive(2, 74, 100).learned && learn.binding(cutoff).channel == -1);
  CHECK(learn.binding(brilliance).channel == 2 && learn.binding(brilliance).controller == 74);
  CHECK(learn.receive(2, 74, 0).value == -32 && learn.receive(2, 74, 127).value == 32);
  CHECK(learn.receive(2, 74, 64).value == 0);
  CHECK(learn.assign(pulseWave, 0, 20) && !learn.assign(-1, 0, 20));
  CHECK(learn.receive(0, 20, 64).value == 2 && learn.receive(0, 20, 127).value == 3);
  learn.arm(resonance);
  learn.cancel();
  CHECK(!learn.receive(0, 20, 64).learned && learn.binding(resonance).channel == -1);
  CHECK(learn.remove(brilliance) && learn.receive(2, 74, 64).parameter == -1);

  StandaloneMidi router;
  Voice voice;
  isolate(voice, 48000, sawWave, 1);
  std::vector<MidiMessage> events;
  const auto send = [&](MidiMessage message) {
    events.push_back(message);
    CHECK(voice.midi(0, message.status, message.first, message.second));
  };
  constexpr StandaloneMidi::Source controller = 1, other = 2, replacement = 3;
  router.connect(controller);
  router.connect(other);

  router.receive(controller, {0x90, 60, 100}, send);
  router.receive(controller, {0xb0, 64, 127}, send);
  router.receive(controller, {0x80, 60, 0}, send);
  CHECK(events.size() == 1);
  advance(voice, 4800);
  CHECK(std::abs(voice.tick()) > 0);
  router.disconnect(controller, send);
  CHECK(events.size() == 2 && events.back().status == 0x80 && events.back().first == 60);
  advance(voice, 9600);
  CHECK(voice.tick() == 0);

  // A delayed packet from an endpoint that disappeared cannot retrigger a key.
  router.connect(replacement);
  router.receive(controller, {0x90, 60, 127}, send);
  CHECK(events.size() == 2);
  router.receive(other, {0x91, 65, 90}, send);
  router.receive(replacement, {0x91, 65, 100}, send);
  router.disconnect(other, send);
  CHECK(events.size() == 4);
  router.receive(replacement, {0x91, 65, 0}, send);
  CHECK(events.size() == 5 && events.back().status == 0x81);
  advance(voice, 9600);
  CHECK(voice.tick() == 0);

  router.receive(replacement, {0x92, 50, 100}, send);
  router.receive(replacement, {0xb2, 64, 127}, send);
  router.receive(replacement, {0xb2, 123, 0}, send);
  CHECK(events.size() == 6);
  router.receive(replacement, {0xb2, 64, 0}, send);
  CHECK(events.size() == 7 && events.back().status == 0x82);
  router.receive(replacement, {0xd2, 64, 0}, send);
  CHECK(events.back().size() == 2);
  router.receive(replacement, {0xe2, 127, 127}, send);
  CHECK(events.back().size() == 3);
  router.disconnect(replacement, send);
  CHECK(events.size() == 10 && events.back().status == 0xb2 && events.back().first == 121);

  router.connect(other);
  for (uint8_t controller : {1, 5, 7, 11, 65}) {
    router.receive(other, {0xb0, controller, 127}, send);
    CHECK(events.back().status == 0xb0 && events.back().first == controller);
  }
  router.receive(other, {0xc0, 3, 0}, send);
  CHECK(events.back().status == 0xc0 && events.back().first == 3 && events.back().size() == 2);
  router.receive(other, {0x90, 60, 127}, send);
  advance(voice, 1000);
  router.panic(send);
  for (int i = 0; i < 100; ++i) CHECK(voice.tick() == 0);
  router.receive(other, {0x90, 60, 127}, send);
  advance(voice, 1000);
  CHECK(voice.tick() != 0);
  // The last controller to set the volume gives it back when it goes.
  router.connect(controller);
  router.receive(controller, {0xb0, 7, 20}, send);
  router.disconnect(controller, send);
  CHECK(events.back().first == 7 && events.back().second == 20);
  router.disconnect(other, send);
  CHECK(std::any_of(events.end() - 2, events.end(), [](auto e) { return e.first == 7 && e.second == 127; }));
}

// Pitch in cents from A4 = 440 Hz, by counting whole cycles of a dry saw.
double measuredCents(Voice voice, int rate) {
  advance(voice, rate / 20);
  double first = 0, last = 0;
  int cycles = -1;
  const auto samples = capture(voice, rate);
  for (size_t i = 1; i < samples.size(); ++i) {
    if (samples[i - 1] < 0 || samples[i] >= 0) continue;
    last = i - 1 + samples[i - 1] / (samples[i - 1] - samples[i]);
    if (++cycles == 0) first = last;
  }
  return 1200 * std::log2(cycles * rate / (last - first) / 440);
}

void tuningTest() {
  constexpr int rate = 48000;
  const auto near = [](double actual, double expected) { return std::abs(actual - expected) < .3; };
  Voice voice;
  isolate(voice, rate, sawWave, 1, 60);
  CHECK(voice.midi(0, 0x90, 69, 127));
  CHECK(near(measuredCents(voice, rate), 0));
  const std::pair<ParameterId, std::pair<int, double>> changes[]{
    {masterTune, {120, 1200 * std::log2(442 / 440.)}}, {masterTune, {0, 1200 * std::log2(430 / 440.)}},
    {transpose, {-5, -500}}, {keyShift, {7, 700}}, {detune, {63, 25}}, {detune, {-63, -25}}};
  for (const auto& [id, change] : changes) {
    auto held = voice; // A held note follows at once.
    held.setParameter(id, change.first);
    CHECK(near(measuredCents(held, rate), change.second));
    Voice fresh;
    isolate(fresh, rate, sawWave, 1, 60);
    fresh.setParameter(id, change.first);
    CHECK(fresh.midi(0, 0x90, 69, 127));
    CHECK(near(measuredCents(fresh, rate), change.second));
  }
  // Transposing equals playing another key, key tracking included.
  Voice moved, played;
  isolate(moved, rate, sawWave, 1, 60);
  moved.setParameter(vcfKeyFollow, 127);
  moved.setParameter(envelopeKeyFollow, 127);
  moved.setParameter(vcaEnvelopeMode, 2);
  played = moved;
  moved.setParameter(transpose, 12);
  CHECK(moved.midi(0, 0x90, 50, 127) && played.midi(0, 0x90, 62, 127));
  CHECK(capture(moved, rate / 2) == capture(played, rate / 2));
}

void volumeTest() {
  constexpr int rate = 48000;
  Voice voice;
  isolate(voice, rate, sawWave, 1);
  CHECK(voice.midi(0, 0x90, 69, 127));
  advance(voice, rate / 10);
  const auto db = [](Voice& v) {
    advance(v, rate / 10);
    return 10 * std::log10(totalPower(capture(v, rate / 10)) + 1e-30);
  };
  const auto near = [](double actual, double expected) { return std::abs(actual - expected) < .05; };
  const double full = db(voice), half = 40 * std::log10(64 / 127.);
  const auto send = [&](int controller, int value, int channel = 0) {
    CHECK(voice.midi(0, 0xb0 | channel, controller, value));
  };
  send(7, 64);
  CHECK(near(db(voice), full + half));
  send(11, 64);
  CHECK(near(db(voice), full + 2 * half));
  send(7, 0, 1); // Another channel's volume leaves this one alone.
  CHECK(near(db(voice), full + 2 * half));
  send(121, 0); // Expression goes back up. Volume stays.
  CHECK(near(db(voice), full + half));
  send(7, 0);
  CHECK(db(voice) < -150);
  send(7, 64);
  advance(voice, 1);
  voice.reset(rate); // A restart keeps the volume.
  CHECK(voice.midi(0, 0x90, 69, 127));
  CHECK(near(db(voice), full + half));
  send(7, 127);
  voice.setParameter(patchVolume, 64);
  CHECK(near(db(voice), full + half));
}

// Lists the played keys without advancing the caller's voice. Fundamentals share one level on
// an open saw, so half the strongest rejects its harmonics. Avoid chords containing octaves.
std::vector<int> soundingKeys(Voice voice, int low = 40, int high = 90) {
  constexpr int rate = 48000;
  advance(voice, rate / 5); // Let release tails and gliding voices settle.
  auto samples = capture(voice, rate / 2);
  for (size_t i = 0; i < samples.size(); ++i)
    samples[i] *= 1 - std::cos(2 * pi * i / samples.size());
  std::vector<double> powers;
  for (int key = low; key <= high; ++key)
    powers.push_back(tonePower(samples, rate, 440 * std::exp2((key - 69) / 12.0)));
  const double strongest = *std::max_element(powers.begin(), powers.end());
  std::vector<int> keys;
  for (size_t i = 0; i < powers.size(); ++i)
    if (strongest > .00002 && powers[i] > .5 * strongest) keys.push_back(low + int(i));
  return keys;
}

void chordMemoryTest() {
  using Keys = std::vector<int>;
  constexpr int rate = 48000;
  const auto chordOf = [](std::initializer_list<int> notes, bool enabled = true) {
    ChordMemory chord;
    for (int note : notes) chord.add(note);
    chord.enabled = enabled;
    return chord;
  };
  const auto fresh = [&](std::initializer_list<int> notes) {
    Voice voice;
    isolate(voice, rate, sawWave, 1);
    voice.setChord(chordOf(notes));
    return voice;
  };
  const auto on = [](Voice& voice, int key, int channel = 0) { CHECK(voice.midi(0, 0x90 | channel, key, 127)); voice.tick(); };
  const auto off = [](Voice& voice, int key, int channel = 0) { CHECK(voice.midi(0, 0x80 | channel, key, 0)); voice.tick(); };
  const auto cc = [](Voice& voice, int id, int value) { CHECK(voice.midi(0, 0xb0, id, value)); voice.tick(); };

  // Shape editing, the control and the packed state.
  ChordMemory shape;
  CHECK(shape.state() == ChordMemory::Empty);
  shape.tap();
  CHECK(shape.state() == ChordMemory::Learning); // An empty chord cannot be switched on.
  shape.tap();
  CHECK(shape.state() == ChordMemory::Empty);
  for (int note : {72, 64, 67, 64}) shape.add(note);
  CHECK(shape.count == 3 && chordNames(shape, true) == "E4 G4 C5" && chordNames(shape, false) == "E G C");
  shape.tap();
  CHECK(shape.state() == ChordMemory::On);
  shape.learning = true;
  shape.tap();
  CHECK(shape.state() == ChordMemory::On); // Cancelling restores the previous state.
  CHECK(ChordMemory::unpack(shape.pack()).pack() == shape.pack() && ChordMemory::unpack(shape.pack()).sameShape(shape));
  shape.tap();
  CHECK(shape.state() == ChordMemory::Off && shape.valid());
  auto broken = shape;
  broken.notes[1] = broken.notes[0];
  CHECK(!broken.valid());

  // Learning joins pitches until every key is up, and plays them as single notes.
  auto voice = fresh({60, 64});
  on(voice, 50); // Down before learning, so neither its pitch nor its release counts.
  auto arm = voice.chordMemory();
  arm.learning = true;
  voice.setChord(arm);
  on(voice, 64);
  on(voice, 72, 3);
  off(voice, 64);
  off(voice, 50);
  on(voice, 67);
  CHECK((soundingKeys(voice) == Keys{67, 72}));
  off(voice, 72, 3);
  CHECK(voice.chordMemory().learning);
  off(voice, 67);
  CHECK(voice.chordMemory().state() == ChordMemory::On && chordNames(voice.chordMemory(), true) == "E4 G4 C5");
  advance(voice, rate / 5);
  on(voice, 60);
  CHECK((soundingKeys(voice) == Keys{64, 67, 72})); // C4 recalls the inversion exactly.
  off(voice, 60);
  on(voice, 62);
  CHECK((soundingKeys(voice) == Keys{66, 69, 74}));
  off(voice, 62);
  CHECK(soundingKeys(voice).empty());

  // Six distinct pitches at most. Cancelling, panic and reset keep the stored chord.
  arm.learning = true;
  voice.setChord(arm);
  for (int key : {80, 78, 76, 74, 72, 70, 50, 52}) on(voice, key);
  for (int key : {80, 78, 76, 74, 72, 70, 50, 52}) off(voice, key);
  CHECK((voice.chordMemory().notes == std::array<uint8_t, 6>{70, 72, 74, 76, 78, 80}));
  arm = voice.chordMemory();
  arm.learning = true;
  voice.setChord(arm);
  on(voice, 61);
  cc(voice, 123, 0);
  off(voice, 61);
  CHECK(voice.chordMemory().learning && voice.chordMemory().sameShape(arm));
  on(voice, 61);
  arm.learning = false;
  voice.setChord(arm);
  off(voice, 61);
  CHECK(voice.chordMemory().state() == ChordMemory::On && voice.chordMemory().sameShape(arm));
  voice.reset(rate);
  CHECK(voice.chordMemory().state() == ChordMemory::On && voice.chordMemory().sameShape(arm));

  // A six-note chord replaces the previous one, and the stolen trigger's release does nothing.
  voice = fresh({60, 62, 64, 66, 68, 70});
  on(voice, 60);
  CHECK((soundingKeys(voice) == Keys{60, 62, 64, 66, 68, 70}));
  on(voice, 61);
  CHECK((soundingKeys(voice) == Keys{61, 63, 65, 67, 69, 71}));
  off(voice, 60);
  CHECK((soundingKeys(voice) == Keys{61, 63, 65, 67, 69, 71}));
  on(voice, 63); // Overlaps by five pitches.
  off(voice, 61);
  CHECK((soundingKeys(voice) == Keys{63, 65, 67, 69, 71, 73}));
  off(voice, 63);
  CHECK(soundingKeys(voice).empty());

  // Three-note chords overlap twice before the oldest is replaced.
  voice = fresh({60, 61, 62});
  on(voice, 60);
  on(voice, 65);
  CHECK((soundingKeys(voice) == Keys{60, 61, 62, 65, 66, 67}));
  on(voice, 70);
  CHECK((soundingKeys(voice) == Keys{65, 66, 67, 70, 71, 72}));
  off(voice, 60);
  off(voice, 70);
  CHECK((soundingKeys(voice) == Keys{65, 66, 67}));

  // Older chord voices go before a plain key held since before Chord Memory was on.
  voice = fresh({60, 61, 62});
  voice.setChord(chordOf({60, 61, 62}, false));
  on(voice, 45);
  voice.setChord(chordOf({60, 61, 62}));
  CHECK((soundingKeys(voice) == Keys{45})); // Turning on does not expand a held key.
  on(voice, 60);
  on(voice, 65);
  CHECK((soundingKeys(voice) == Keys{45, 61, 62, 65, 66, 67}));

  // A shared pitch sounds until both triggers release it.
  voice = fresh({60, 64});
  on(voice, 60);
  on(voice, 64);
  CHECK((soundingKeys(voice) == Keys{60, 64, 68}));
  off(voice, 60);
  CHECK((soundingKeys(voice) == Keys{64, 68}));
  off(voice, 64);
  CHECK(soundingKeys(voice).empty());

  // Turning off mid-hold leaves the chord under its trigger. New keys play normally.
  on(voice, 60);
  voice.setChord(chordOf({60, 64}, false));
  on(voice, 70);
  CHECK((soundingKeys(voice) == Keys{60, 64, 70}));
  off(voice, 60);
  CHECK((soundingKeys(voice) == Keys{70}));
  off(voice, 70);
  voice.setChord(chordOf({60, 64}));

  // Sustain, all-notes-off and all-sound-off leave nothing stuck.
  cc(voice, 64, 127);
  on(voice, 60);
  off(voice, 60);
  CHECK((soundingKeys(voice) == Keys{60, 64}));
  cc(voice, 64, 0);
  CHECK(soundingKeys(voice).empty());
  for (int message : {123, 120}) {
    on(voice, 60);
    on(voice, 64);
    cc(voice, message, 0);
    CHECK(soundingKeys(voice).empty());
    off(voice, 60);
    on(voice, 60);
    off(voice, 60);
    CHECK(soundingKeys(voice).empty());
  }

  // Pitches outside MIDI are dropped, not folded.
  voice = fresh({60, 72});
  on(voice, 120);
  CHECK((soundingKeys(voice, 0, 127) == Keys{120}));
  off(voice, 120);
  voice = fresh({48, 60});
  on(voice, 5);
  off(voice, 5);
  CHECK(soundingKeys(voice, 0, 127).empty());

  // Velocity and polyphonic aftertouch reach every note of the trigger.
  auto pressed = fresh({60, 64});
  auto soft = pressed;
  on(pressed, 60);
  CHECK(soft.midi(0, 0x90, 60, 64));
  auto loud = pressed;
  advance(soft, rate / 5);
  advance(loud, rate / 5);
  const auto quiet = capture(soft, rate / 2), full = capture(loud, rate / 2);
  for (int key : {60, 64}) {
    const double hz = 440 * std::exp2((key - 69) / 12.0);
    CHECK(std::abs(tonePower(quiet, rate, hz) / tonePower(full, rate, hz) - .306) < .02);
  }
  pressed.setParameter(dcoAftertouch, 127);
  CHECK(pressed.midi(0, 0xa0, 60, 127));
  CHECK((soundingKeys(pressed) == Keys{62, 66})); // Full depth is two semitones.

  // A one-note chord is monophonic: the last trigger wins and older releases do nothing.
  voice = fresh({60});
  on(voice, 60);
  on(voice, 65);
  CHECK((soundingKeys(voice) == Keys{65}));
  off(voice, 60);
  CHECK((soundingKeys(voice) == Keys{65}));
  off(voice, 65);
  CHECK(soundingKeys(voice).empty());

  // Portamento pairs voices by chord position, whichever slots they use.
  voice = fresh({60, 67});
  voice.setParameter(portamento, 1);
  voice.setParameter(glide, 127);
  on(voice, 60);
  CHECK((soundingKeys(voice) == Keys{60, 67})); // The first chord has nowhere to glide from.
  advance(voice, rate / 5);
  off(voice, 60);
  on(voice, 72);
  auto middle = voice;
  advance(middle, 2 * rate - rate / 100); // Halfway through a four-second glide.
  auto window = capture(middle, rate / 50);
  const auto near = [&](int key) { return tonePower(window, rate, 440 * std::exp2((key - 69) / 12.0)); };
  CHECK(near(66) > 10 * near(60) && near(73) > 10 * near(79));
  advance(voice, 4 * rate);
  CHECK((soundingKeys(voice) == Keys{72, 79}));
}

void playMonitorTest() {
  // Same reference values as the Soft Focus web view, including the fixed Hold.
  CHECK((PlayMonitor::envelopeWidths(24, 41, 52, 76) == std::array<int, 5>{24, 41, 52, 52, 76}));
  CHECK((PlayMonitor::envelopeWidths(0, 1, 19, 0) == std::array<int, 5>{20, 20, 20, 52, 20}));
  Voice voice;
  voice.reset(48000);
  PlayMonitor monitor;
  CHECK(!monitor.update());
  for (int i = 0; i < 6; ++i) voice.midi(0, 0x90, 60+i, 100);
  advance(voice, 16);
  monitor.publish(voice, 48000);
  const float firstProgress = voice.cursors()[0].progress;
  advance(voice, 48);
  monitor.publish(voice, 48000);
  CHECK(monitor.update());
  CHECK(monitor.voices[0].progress > firstProgress);
  CHECK(monitor.voices[0].progress == voice.cursors()[0].progress);
  CHECK(!monitor.update());
  CHECK(PlayMonitor::position(.5f, 100, 0, 1) == .5f);
  CHECK(PlayMonitor::position(.5f, 100, 0, 2) < .5f);
  CHECK(PlayMonitor::position(.5f, 100, 1, 2) > .5f);
  for (const auto& dot : monitor.voices) CHECK(dot.segment == 0 && dot.level > 0);
  advance(voice, 100000);
  monitor.publish(voice, 48000);
  CHECK(monitor.update());
  for (const auto& dot : monitor.voices) CHECK(dot.segment == 3);
  int dots = 0;
  monitor.forEachDot([&](const auto&, int index, int count) {
    CHECK(index == dots && count == 6);
    ++dots;
  });
  CHECK(dots == 6);
  Voice preview;
  preview.reset(48000);
  preview.midi(0, 0x90, 48, 100);
  advance(preview, 64);
  monitor.select(PlayMonitor::Scope);
  monitor.publish(voice, 48000, &preview);
  CHECK(monitor.update(PlayMonitor::Audition));
  CHECK(monitor.voices[0].segment == 0 && monitor.voices[1].segment == -1);
  monitor.publish(voice, 48000);
  CHECK(monitor.update(PlayMonitor::Audition) && monitor.voices[0].segment == -1);
  monitor.publish(voice, 48000, &preview);
  CHECK(monitor.update(PlayMonitor::Env) && monitor.mode == PlayMonitor::Scope);
  for (const auto& dot : monitor.voices) CHECK(dot.segment == 3);
  monitor.select(PlayMonitor::Env);
  voice.midi(0, 0x80, 60, 0);
  advance(voice, 1000);
  monitor.publish(voice, 48000);
  CHECK(monitor.update());
  CHECK(monitor.voices[0].segment == 4);
  advance(voice, 300000);
  monitor.publish(voice, 48000);
  CHECK(monitor.update() && monitor.voices[0].segment == -1);

  for (double rate : {44100., 48000., 96000.}) {
    monitor.select(PlayMonitor::Filter);
    monitor.publish(voice, rate);
    CHECK(!monitor.update()); // Discard the previous mode's in-flight frame.
    for (int i = 0; i < PlayMonitor::size; ++i)
      monitor.push(float(.5 * std::sin(2 * pi * 1000 * i / rate)));
    monitor.publish(voice, rate);
    CHECK(monitor.update());
    auto peak = std::max_element(monitor.trace.begin(), monitor.trace.end());
    const double hz = 20 * std::pow(1000., double(peak - monitor.trace.begin()) / PlayMonitor::points);
    CHECK(std::abs(hz - 1000) < 35 && *peak > .90 && *peak < .95);
    monitor.select(PlayMonitor::Scope);
    monitor.publish(voice, rate);
    CHECK(!monitor.update());
    monitor.publish(voice, rate);
    CHECK(monitor.update());
    CHECK(monitor.trace.front() >= .5f && monitor.trace.front() < .58f);
    CHECK(*std::max_element(monitor.trace.begin(), monitor.trace.end()) > .93f);
    monitor.reset();
    monitor.publish(voice, rate);
    CHECK(monitor.update());
    for (float v : monitor.trace) CHECK(v == .5f);
    monitor.publish(voice, rate);
    CHECK(!monitor.update(PlayMonitor::Filter)); // Discard the outstanding scope request.
    monitor.publish(voice, rate);
    CHECK(monitor.update(PlayMonitor::Filter));
    CHECK(monitor.mode == PlayMonitor::Scope && monitor.traceSource == PlayMonitor::Filter);
    for (float v : monitor.trace) CHECK(v == 0.f);
    monitor.publish(voice, rate);
    CHECK(!monitor.update());
    monitor.publish(voice, rate);
    CHECK(monitor.update() && monitor.traceSource == PlayMonitor::Scope);
  }
}

void toneSysExTest() {
  using namespace juno::sysex;
  Tone source{"Wide Brass", Patch{}};
  CHECK(source.patch.set(cutoff, 42) && source.patch.set(bendRange, 12));
  CHECK(source.patch.set(brilliance, 22));
  auto apr = encode(source);
  CHECK(apr[0] == 0xf0 && apr[2] == 0x35 && apr[23] == 42 && apr[53] == 0xf7);
  CHECK(apr[43] == 22 && apr[47] == 62 && apr[52] == 44);
  std::vector<Tone> tones;
  CHECK(decode(apr.data(), apr.size(), tones) == ReadResult::Ok);
  CHECK(tones.size() == 1 && tones[0].name == source.name && tones[0].patch.get(brilliance) == 0);
  for (size_t i = 0; i < toneParameterCount; ++i) CHECK(tones[0].patch.get(i) == source.patch.get(i));

  std::vector<uint8_t> unnamed(apr.begin(), apr.begin() + 43);
  unnamed.push_back(0xf7);
  CHECK(decode(unnamed.data(), unnamed.size(), tones) == ReadResult::Ok && tones[0].name.empty());
  CHECK(decode(apr.data(), apr.size() - 1, tones) == ReadResult::Invalid);
  apr[23] = 0x80;
  CHECK(decode(apr.data(), apr.size(), tones) == ReadResult::Invalid && tones[0].name.empty());

  std::array<uint8_t, 32> tone{};
  tone[0] = 0x4a; // 4-bit DCO aftertouch and VCF key follow.
  tone[1] = 0x93;
  tone[2] = 0x72;
  tone[4] = 0x80; // Chorus on.
  tone[7] = 45;
  tone[17] = 0x80; // Pulse wave 2.
  tone[27] = 0x80 | 62;
  tone[28] = 0xc0 | 62;
  tone[29] = 0x40 | 62;
  tone[30] = 62;
  std::fill(tone.begin() + 21, tone.begin() + 27, 62);
  tone[21] = 1;
  std::vector<uint8_t> bank{0xf0,0x41,0x37,0,0x23,0x20,1,0,0};
  for (int i = 0; i < 4; ++i) for (uint8_t byte : tone) {
    bank.push_back(byte & 15);
    bank.push_back(byte >> 4);
  }
  bank.push_back(0xf7);
  CHECK(decode(bank.data(), bank.size(), tones) == ReadResult::Ok && tones.size() == 4);
  CHECK(tones[0].name == "B" && tones[0].patch.get(pulseWave) == 2);
  CHECK(tones[0].patch.get(cutoff) == 45 && tones[0].patch.get(chorus) == 1);
  CHECK(tones[0].patch.get(dcoAftertouch) == 32 && tones[0].patch.get(vcfKeyFollow) == 80);
  CHECK(tones[0].patch.get(chorusRate) == 30);
  bank[5] = 0x30;
  CHECK(decode(bank.data(), bank.size(), tones) == ReadResult::NoTones && tones.size() == 4);
  bank[5] = 0x20;
  bank[100] = 16;
  CHECK(decode(bank.data(), bank.size(), tones) == ReadResult::Invalid && tones.size() == 4);
  bank[100] = 0;

  // An MKS-50 file: four tones, four patches in bulk, one single patch and 16 chords.
  const auto message = [&](uint8_t level, const std::vector<uint8_t>& values) {
    std::vector<uint8_t> out{0xf0,0x41,0x37,2,0x23,level,1,0,0};
    for (uint8_t byte : values) { out.push_back(byte & 15); out.push_back(byte >> 4); }
    out.push_back(0xf7);
    return out;
  };
  std::vector<uint8_t> file = bank, patches, chords(96, 127);
  const auto addPatch = [&](std::array<uint8_t, 11> values) {
    std::vector<uint8_t> record(values.begin(), values.end());
    record.insert(record.end(), {7, 34, 45, 45, 62, 62, 62, 62, 62, 62});
    record.resize(31, 0);
    record.push_back(0x10);
    patches.insert(patches.end(), record.begin(), record.end());
  };
  // Tone, key range, glide, modulation, key shift, volume, detune, bender/chord, function, assign.
  addPatch({2, 12, 109, 40, 90, 5, 100, 63, 0x23, 0, 0x50}); // Chord 3 with portamento.
  addPatch({1, 12, 109, 0, 32, 116, 127, 65, 0x20, 0, 0x00}); // Key shift -12, detune -63.
  addPatch({64, 12, 109, 0, 32, 0, 127, 0, 0x20, 0, 0x00}); // A tone that isn't in the file.
  addPatch({0, 12, 109, 0, 32, 50, 127, 0, 0x20, 0, 0x00}); // No such key shift.
  const std::array<uint8_t, 6> notes{67, 60, 64, 127, 127, 127};
  std::copy(notes.begin(), notes.end(), chords.begin() + 18);
  for (const auto& part : {message(0x30, patches), message(0x40, chords)}) file.insert(file.end(), part.begin(), part.end());
  const std::vector<uint8_t> single{0xf0,0x41,0x35,0,0x23,0x30,1, 3,12,109,10,127,64,127,80,127,0,2,0,0,
                                    12,40,45,62,62,62,62,62,62,62,0xf7};
  file.insert(file.end(), single.begin(), single.end());
  File read;
  CHECK(decode(file.data(), file.size(), read) == ReadResult::Ok);
  CHECK(read.tones.size() == 4 && read.patches.size() == 4 && chordNames(read.chords[3], true) == "C4 E4 G4");
  const auto combined = combinePatches(read);
  CHECK(combined.size() == 3 && combined[0].performance && combined[0].name == "Hitt");
  const auto& first = combined[0].patch;
  CHECK(first.get(cutoff) == 45 && first.get(glide) == 40 && first.get(portamento) == 1);
  CHECK(first.get(modulationSensitivity) == 90 && first.get(keyShift) == 5 && first.get(patchVolume) == 100);
  CHECK(first.get(detune) == 63 && combined[0].chord.state() == ChordMemory::On && combined[0].chord.count == 3);
  CHECK(combined[1].patch.get(keyShift) == -12 && combined[1].patch.get(detune) == -63);
  CHECK(combined[1].patch.get(portamento) == 0 && combined[1].chord.count == 0);
  CHECK(combined[2].patch.get(keyShift) == -1 && combined[2].patch.get(detune) == -1);
  CHECK(combined[2].patch.get(portamento) == 1 && combined[2].patch.get(patchVolume) == 80);
  // The tone-only reader sees the same file as before.
  CHECK(decode(file.data(), file.size(), tones) == ReadResult::Ok && tones.size() == 4 && !tones[0].performance);
  const auto alone = message(0x40, chords);
  CHECK(decode(alone.data(), alone.size(), read) == ReadResult::Ok && read.tones.empty());
  CHECK(decode(alone.data(), alone.size(), tones) == ReadResult::NoTones);
}

int main(int argc, char** argv) {
  if (argc != 2) return 2;
  const std::string_view test(argv[1]);
  if (test == "tone-sysex") toneSysExTest();
  else if (test == "play-monitor") playMonitorTest();
  else if (test == "tuning") tuningTest();
  else if (test == "volume") volumeTest();
  else if (test == "patch") patchTest();
  else if (test == "preset-session") presetSessionTest();
  else if (test == "midi") midiTest();
  else if (test == "render") renderTest();
  else if (test == "polyphony") polyphonyTest();
  else if (test == "portamento") portamentoTest();
  else if (test == "waveforms") waveformTest();
  else if (test == "envelope") envelopeTest();
  else if (test == "modulation") modulationTest();
  else if (test == "filter") filterTest();
  else if (test == "output-level") outputLevelTest();
  else if (test == "chorus") chorusTest();
  else if (test == "signal-controls") signalControlsTest();
  else if (test == "tone-modify") toneModifyTest();
  else if (test == "standalone-midi") standaloneMidiTest();
  else if (test == "chord-memory") chordMemoryTest();
  else return 2;
}
