#include "AlphaJuno.h"
#include "IPlug_include_in_plug_src.h"

using namespace iplug;
using namespace igraphics;

AlphaJuno::AlphaJuno(const InstanceInfo& info)
: Plugin(info, MakeConfig(static_cast<int>(juno::parameters.size()), 1)) {
  for (int i = 0; i < NParams(); ++i) {
    const auto& p = juno::parameters[i];
    GetParam(i)->InitInt(p.name, p.initial, p.minimum, p.maximum);
  }
  MakeDefaultPreset("A01 Soft Focus");
  mMakeGraphicsFunc = [this]() {
    return MakeGraphics(*this, PLUG_WIDTH, PLUG_HEIGHT, PLUG_FPS,
                        GetScaleForScreen(PLUG_WIDTH, PLUG_HEIGHT));
  };
  mLayoutFunc = [](IGraphics* ui) {
    const IColor paper{255, 243, 241, 233}, ink{255, 44, 45, 42}, active{255, 210, 66, 30};
    ui->AttachCornerResizer(EUIResizerMode::Scale, false);
    ui->AttachPanelBackground(paper);
    ui->EnableMultiTouch(true);
    ui->LoadFont("Roboto-Regular", "Roboto-Regular.ttf");
    const auto style = DEFAULT_STYLE.WithDrawShadows(false).WithColor(kBG, paper)
      .WithColor(kFG, active).WithColor(kFR, ink).WithColor(kX1, active)
      .WithLabelText(IText(15.f, ink)).WithValueText(IText(18.f, ink));
    ui->AttachControl(new ITextControl(IRECT(18, 18, 372, 44), "ALPHA JUNO", IText(14.f, ink)));
    ui->AttachControl(new ITextControl(IRECT(18, 46, 372, 82), "A01   Soft Focus", IText(25.f, ink)));
    ui->AttachControl(new IVSliderControl(IRECT(28, 98, 362, 190), juno::cutoff,
      "Cutoff", style, false, EDirection::Horizontal, 1., 12.f, 3.f));
    ui->AttachControl(new IVKeyboardControl(IRECT(16, 208, 374, 336), 48, 60));
  };
}

void AlphaJuno::OnReset() { voice.reset(GetSampleRate()); }

void AlphaJuno::ProcessMidiMsg(const IMidiMsg& msg) {
  voice.midi(msg.mOffset, msg.mStatus, msg.mData1, msg.mData2);
}

void AlphaJuno::ProcessBlock(sample**, sample** outputs, int frames) {
  voice.setCutoff(GetParam(juno::cutoff)->Int() + GetParam(juno::brilliance)->Int());
  const int channels = NOutChansConnected();
  for (int i = 0; i < frames; ++i) {
    const auto value = static_cast<sample>(voice.tick());
    for (int ch = 0; ch < channels; ++ch) outputs[ch][i] = value;
  }
}

bool AlphaJuno::SerializeState(IByteChunk& chunk) const {
  juno::Patch patch;
  for (int i = 0; i < NParams(); ++i)
    if (!patch.set(i, GetParam(i)->Int())) return false;
  const auto bytes = patch.save();
  const int end = chunk.Size() + static_cast<int>(bytes.size());
  return chunk.PutBytes(bytes.data(), static_cast<int>(bytes.size())) == end;
}

int AlphaJuno::UnserializeState(const IByteChunk& chunk, int pos) {
  juno::Patch patch;
  if (pos < 0 || pos > chunk.Size() ||
      !patch.restore(chunk.GetData() + pos, chunk.Size() - pos)) return -1;
  for (int i = 0; i < NParams(); ++i) GetParam(i)->Set(patch.get(i));
  OnParamReset(kPresetRecall);
  SendCurrentParamValuesFromDelegate();
  return chunk.Size();
}
