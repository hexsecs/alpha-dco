#pragma once
#include "PlayMonitor.h"
#include "PresetSession.h"
#include <atomic>
#include <mutex>
#include "IPlug_include_in_plug_hdr.h"
#include "IControls.h"

class AlphaJuno final : public iplug::Plugin {
public:
  explicit AlphaJuno(const iplug::InstanceInfo& info);
  ~AlphaJuno() override;
  juno::PlayMonitor monitor;
  // UI-only state shared by the native editor and the landscape WebView.
  static constexpr int editorPageCount = 5;
  int editorPage = 0;
  void OnReset() override;
  void OnIdle() override;
  void ProcessMidiMsg(const iplug::IMidiMsg& msg) override;
  void ProcessBlock(iplug::sample**, iplug::sample** outputs, int frames) override;
  bool SerializeState(iplug::IByteChunk& chunk) const override;
  int UnserializeState(const iplug::IByteChunk& chunk, int pos) override;
  juno::Patch CurrentPatch() const;
  juno::PresetSession CurrentPresetSession() const;
  void SelectPreset(const std::string& id, const std::string& name, const juno::Patch& patch);
  void LabelPreset(const std::string& id, const std::string& name, const juno::Patch& baseline);
  // The Chord control in both editors. Audio picks changes up at the next block.
  juno::ChordMemory CurrentChord() const;
  void TapChord();
  void LearnChord();
  void PreviewPreset(const juno::Patch& patch, int note);
  void StopPresetPreview();

private:
  struct PreviewCommand { juno::Patch patch; int note; };
  void ApplyPatch(const juno::Patch& patch, bool notifyHost);
  void EditChord(void (*edit)(juno::ChordMemory&));
  void SetChord(const juno::ChordMemory& chord);
  void SyncStandaloneChord();
  juno::Voice voice, preview;
  // Packed ChordMemory shared by the editor, host state and audio threads.
  std::atomic<uint64_t> chordWord{0};
  uint64_t audioChord = 0; // Audio thread only.
  uint64_t storedChord = 0; // Main thread only.
  bool chordLoaded = false;
  iplug::IPlugQueue<PreviewCommand> previewCommands{16};
  iplug::IPlugQueue<int> programChanges{128};
  std::atomic<bool> previewOverflow{false};
  int previewFrames = 0;
  mutable std::mutex presetMutex;
  juno::PresetSession preset;
  std::string lastMemoryToneId;

};
