#include "AlphaJuno.h"
#include "Editor.h"
#include "IPlug_include_in_plug_src.h"

using namespace iplug;
using namespace igraphics;

AlphaJuno::AlphaJuno(const InstanceInfo& info)
: Plugin(info, MakeConfig(static_cast<int>(juno::parameters.size()), 1)) {
  for (int i = 0; i < NParams(); ++i) {
    const auto& p = juno::parameters[i];
    GetParam(i)->InitInt(p.name, p.initial, p.minimum, p.maximum);
  }
  const auto initChoices = [this](int id,
                                  std::initializer_list<const char*> choices) {
    const auto& parameter = juno::parameters[id];
    GetParam(id)->InitEnum(parameter.name, parameter.initial, choices);
  };
  initChoices(juno::pulseWave, {"Off", "Square", "Pulse", "PW/PWM"});
  initChoices(juno::sawWave, {"Off", "Saw", "Saw 2", "PW/PWM", "Saw 4", "Saw 5"});
  initChoices(juno::subWave, {"−1 Oct 1", "−1 Oct 2", "−1 Oct 3", "−1 Oct 4",
                             "−2 Oct 1", "−2 Oct 2"});
  initChoices(juno::dcoRange, {"4′", "8′", "16′", "32′"});
  initChoices(juno::dcoEnvelopeMode, {"Normal", "Inverted", "Normal + Dynamics", "Inverted + Dynamics"});
  initChoices(juno::vcfEnvelopeMode, {"Normal", "Inverted", "Normal + Dynamics", "Dynamics Only"});
  initChoices(juno::vcaEnvelopeMode, {"Envelope", "Gate", "Envelope + Dynamics", "Gate + Dynamics"});
  initChoices(juno::hpf, {"0", "1", "2", "3"});
  initChoices(juno::chorus, {"Off", "On"});
  initChoices(juno::portamento, {"Off", "On"});
  GetParam(juno::masterTune)->SetDisplayFunc([](double value, WDL_String& text) {
    text.SetFormatted(16, "%.1f Hz", juno::tuningHz(static_cast<int>(value)));
  });
  for (int id : {juno::transpose, juno::keyShift})
    GetParam(id)->SetDisplayFunc([](double value, WDL_String& text) {
      text.SetFormatted(16, "%+d st", static_cast<int>(value));
    });
  initChoices(juno::bendRange, {"0 st", "1 st", "2 st", "3 st", "4 st", "5 st", "6 st",
                              "7 st", "8 st", "9 st", "10 st", "11 st", "12 st"});
  MakeDefaultPreset("A01 Soft Focus");
  mMakeGraphicsFunc = [this]() {
    return MakeGraphics(*this, PLUG_WIDTH, PLUG_HEIGHT, PLUG_FPS,
                        GetScaleForScreen(PLUG_WIDTH, PLUG_HEIGHT));
  };
  mLayoutFunc = LayoutAlphaJunoEditor;
}

void AlphaJuno::OnReset() {
  monitor.reset();
  voice.reset(GetSampleRate());
  preview.reset(GetSampleRate());
  previewFrames = 0;
}

void AlphaJuno::ProcessMidiMsg(const IMidiMsg& msg) {
  const int type = msg.mStatus & 0xf0;
  voice.midi(msg.mOffset, msg.mStatus, msg.mData1,
             type == 0xc0 || type == 0xd0 ? 0 : msg.mData2);
}

juno::Patch AlphaJuno::CurrentPatch() const {
  juno::Patch patch;
  for (size_t id = 0; id < juno::parameters.size(); ++id)
    patch.set(id, GetParam(static_cast<int>(id))->Int());
  return patch;
}

juno::PresetSession AlphaJuno::CurrentPresetSession() const {
  std::lock_guard<std::mutex> lock(presetMutex);
  auto result = preset;
  result.patch = CurrentPatch();
  result.chord = CurrentChord();
  return result;
}

juno::ChordMemory AlphaJuno::CurrentChord() const {
  return juno::ChordMemory::unpack(chordWord.load());
}

void AlphaJuno::SetChord(const juno::ChordMemory& chord) { chordWord.store(chord.pack()); }

void AlphaJuno::EditChord(void (*edit)(juno::ChordMemory&)) {
  auto word = chordWord.load();
  juno::ChordMemory next;
  do {
    next = juno::ChordMemory::unpack(word);
    edit(next);
  } while (!chordWord.compare_exchange_weak(word, next.pack()));
}

void AlphaJuno::TapChord() { EditChord([](auto& chord) { chord.tap(); }); }
void AlphaJuno::LearnChord() { EditChord([](auto& chord) { chord.learning = true; }); }

void AlphaJuno::LabelPreset(const std::string& id, const std::string& name, const juno::Patch& baseline) {
  if (!juno::PresetSession::validText(id) || !juno::PresetSession::validText(name)) return;
  std::lock_guard<std::mutex> lock(presetMutex);
  preset.id = id;
  preset.name = name;
  preset.baseline = baseline;
  if (id.rfind("user.", 0) == 0) lastMemoryToneId = id;
}

void AlphaJuno::SetComparing(bool on) {
  if (on && !comparing.load() && !comparePatches.Push(CurrentPresetSession().baseline)) return;
  comparing.store(on);
}

bool AlphaJuno::HasEdits() const {
  const auto session = CurrentPresetSession();
  return !session.patch.sameSound(session.baseline);
}

void AlphaJuno::SelectPreset(const std::string& id, const std::string& name, const juno::Patch& patch,
                             const juno::ChordMemory* performanceChord) {
  StopPresetPreview();
  SetComparing(false);
  const auto current = CurrentPatch();
  auto next = patch;
  if (performanceChord) {
    for (int id : {juno::masterTune, juno::transpose}) next.set(id, current.get(id));
    auto chord = performanceChord->count ? *performanceChord : CurrentChord();
    chord.enabled = performanceChord->count > 0;
    chord.learning = false;
    SetChord(chord);
  } else next.retainPerformanceFrom(current);
  LabelPreset(id, name, next);
  ApplyPatch(next, true);
}

void AlphaJuno::ApplyPatch(const juno::Patch& patch, bool notifyHost) {
  if (notifyHost) {
    for (int i = 0; i < NParams(); ++i) {
      if (GetParam(i)->Int() == patch.get(i)) continue;
      BeginInformHostOfParamChangeFromUI(i);
      SendParameterValueFromUI(i, GetParam(i)->ToNormalized(patch.get(i)));
      EndInformHostOfParamChangeFromUI(i);
    }
  } else {
    for (int i = 0; i < NParams(); ++i) GetParam(i)->Set(patch.get(i));
  }
  OnParamReset(kPresetRecall);
  SendCurrentParamValuesFromDelegate();
}

void AlphaJuno::PreviewPreset(const juno::Patch& patch, int note, const juno::ChordMemory& presetChord) {
  auto tuned = patch;
  const auto current = CurrentPatch();
  for (int id : {juno::masterTune, juno::transpose}) tuned.set(id, current.get(id));
  if (!previewCommands.Push({tuned, note, presetChord})) previewOverflow.store(true);
}

void AlphaJuno::StopPresetPreview() {
  PreviewPreset({}, -2);
}

void AlphaJuno::ProcessBlock(sample**, sample** outputs, int frames) {
  auto patch = CurrentPatch();
  const bool compare = comparing.load(); // Read first, so the matching sound is already queued.
  while (comparePatches.Pop(comparePatch)) {}
  if (compare) {
    auto saved = comparePatch;
    saved.retainPerformanceFrom(patch);
    patch = saved;
  }
  voice.setPatch(patch);
  const auto requestedChord = chordWord.load();
  if (requestedChord != audioChord) {
    voice.setChord(juno::ChordMemory::unpack(requestedChord));
    audioChord = requestedChord;
  }
  PreviewCommand command, last;
  bool hasCommand = false;
  while (previewCommands.Pop(command)) {
    last = command;
    hasCommand = true;
  }
  if (previewOverflow.exchange(false)) previewFrames = 0;
  else if (hasCommand) {
    if (last.note == -2) previewFrames = 0;
    else {
      const auto rate = GetSampleRate();
      preview.setPatch(last.patch);
      preview.setChord(last.chord);
      preview.reset(rate);
      previewFrames = static_cast<int>(2.5 * rate);
      const auto play = [&](int key, int offset) {
        preview.midi(offset, 0x90, key, 103);
        preview.midi(offset + static_cast<int>(.75 * rate), 0x80, key, 0);
      };
      if (last.note >= 0) play(last.note, 0);
      else if (last.chord.enabled) play(juno::ChordMemory::middleC, 0);
      else {
        play(48, 0);
        play(55, static_cast<int>(.11 * rate));
        play(63, static_cast<int>(.22 * rate));
        play(67, static_cast<int>(.33 * rate));
      }
    }
  }

  const int channels = NOutChansConnected();
  for (int i = 0; i < frames; ++i) {
    auto stereo = voice.tickStereo();
    const int program = voice.takeProgramChange();
    if (program >= 0) programChanges.Push(program);
    if (previewFrames > 0) {
      const auto audition = preview.tickStereo();
      const double gain = .55 * std::min(1.0, previewFrames / (GetSampleRate() * .025));
      stereo.left = std::clamp(stereo.left + gain * audition.left, -1.0, 1.0);
      stereo.right = std::clamp(stereo.right + gain * audition.right, -1.0, 1.0);
      --previewFrames;
    }
    monitor.push(float(.5 * (stereo.left + stereo.right)));
    if (channels == 1) outputs[0][i] = static_cast<sample>(.5 * (stereo.left + stereo.right));
    else if (channels >= 2) {
      outputs[0][i] = static_cast<sample>(stereo.left);
      outputs[1][i] = static_cast<sample>(stereo.right);
    }
  }
  // Publish a chord learned in this block, unless the editor or host changed it meanwhile.
  const auto learnedChord = voice.chordMemory().pack();
  if (learnedChord != audioChord) {
    auto expected = audioChord;
    if (chordWord.compare_exchange_strong(expected, learnedChord)) audioChord = learnedChord;
  }
  monitor.publish(voice, GetSampleRate(), previewFrames > 0 ? &preview : nullptr);
}

bool AlphaJuno::SerializeState(IByteChunk& chunk) const {
  const auto bytes = CurrentPresetSession().save();
  if (bytes.empty()) return false;
  const int size = static_cast<int>(bytes.size());
  const int end = chunk.Size() + size;
  return chunk.PutBytes(bytes.data(), size) == end;
}

int AlphaJuno::UnserializeState(const IByteChunk& chunk, int pos) {
  juno::PresetSession restored;
  if (pos < 0 || pos > chunk.Size() ||
      !restored.restore(chunk.GetData() + pos, chunk.Size() - pos)) return -1;
  SetComparing(false);
  LabelPreset(restored.id, restored.name, restored.baseline);
  SetChord(restored.chord);
  ApplyPatch(restored.patch, false);
  return chunk.Size();
}
