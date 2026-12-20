#pragma once
#include "Voice.h"
#include "IPlug_include_in_plug_hdr.h"
#include "IControls.h"

class AlphaJuno final : public iplug::Plugin {
public:
  explicit AlphaJuno(const iplug::InstanceInfo& info);
  void OnReset() override;
  void ProcessMidiMsg(const iplug::IMidiMsg& msg) override;
  void ProcessBlock(iplug::sample**, iplug::sample** outputs, int frames) override;
  bool SerializeState(iplug::IByteChunk& chunk) const override;
  int UnserializeState(const iplug::IByteChunk& chunk, int pos) override;
private:
  juno::Voice voice;
};
