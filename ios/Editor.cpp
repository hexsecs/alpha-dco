#include "Editor.h"
#include "EnvelopeReadout.h"
#include "Waveform.h"
#include "AlphaJuno.h"
#include "SignalPath.h"
#include "IControls.h"

#include <array>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <functional>
#include <unordered_map>
#include <vector>

using namespace iplug;
using namespace igraphics;

namespace {
constexpr int editorTag = 540;
constexpr int firstNote = 48;
constexpr int lastNote = 72;
const IColor paper{255, 243, 242, 235};
const IColor ink{255, 36, 38, 34};
const IColor quiet{255, 85, 89, 84};
const IColor line{255, 184, 187, 179};
const IColor surface{255, 231, 231, 221};
const IColor accent{255, 237, 76, 32};
const IColor tileFill{255, 251, 250, 243};
const IColor choiceFill{255, 234, 233, 225};
const IColor choiceBorder{255, 200, 202, 192};
const IColor choicePaper{255, 255, 254, 248};
const IColor whiteKey{255, 252, 250, 241};
const IColor blackKey{255, 39, 43, 37};

const IVStyle style = DEFAULT_STYLE.WithDrawShadows(false).WithRoundness(0.08f)
  .WithColor(kBG, paper).WithColor(kFG, surface).WithColor(kFR, line)
  .WithColor(kON, accent).WithColor(kX1, accent)
  .WithLabelText(IText(12.f, quiet, "Inter-Regular"))
  .WithValueText(IText(13.f, ink, "Inter-Regular"));

void Position(IControl& control, const IRECT& bounds) {
  control.SetTargetAndDrawRECTs(bounds);
  control.Hide(false);
}

IText PanelText(float size, const IColor& color, EAlign align = EAlign::Near,
                const char* font = "Inter-Bold") {
  return IText(size, color, font).WithAlign(align);
}

void Chevron(IGraphics& g, float x, float y, const IColor& color) {
  g.DrawLine(color, x - 4, y - 2, x, y + 2, nullptr, 1.4f);
  g.DrawLine(color, x, y + 2, x + 4, y - 2, nullptr, 1.4f);
}

void DrawWave(IGraphics& g, const IRECT& r, int param, int mode, bool compact) {
  juno::waveformDiagram(param, mode, [&](float x, float y, float endX, float endY, bool dashed) {
    const float x1 = r.L + x * r.W(), y1 = r.T + y * r.H();
    const float x2 = r.L + endX * r.W(), y2 = r.T + endY * r.H();
    if (dashed) g.DrawDottedLine(quiet, x1, y1, x2, y2, nullptr, 1.f, 2.f);
    else g.DrawLine(ink, x1, y1, x2, y2, nullptr, compact ? 1.4f : 1.85f);
  });
}

class PickerClose final : public IVButtonControl {
public:
  explicit PickerClose(IActionFunction close) : IVButtonControl(IRECT(), close) {
    SetAccessibleLabel("Close picker");
  }

  void Draw(IGraphics& g) override {
    const float x = mRECT.MW(), y = mRECT.MH();
    g.DrawLine(ink, x - 7, y - 7, x + 7, y + 7, nullptr, 1.8f);
    g.DrawLine(ink, x - 7, y + 7, x + 7, y - 7, nullptr, 1.8f);
  }
};

void DrawMode(IGraphics& g, const IRECT& plot, int id, int option) {
  const bool inverted = id == juno::dcoEnvelopeMode ? (option & 1) : id == juno::vcfEnvelopeMode && option == 1;
  const bool gate = (id == juno::vcaEnvelopeMode && (option & 1)) ||
                    (id == juno::vcfEnvelopeMode && option == 3);
  const auto curve = [&](float height, bool dashed) {
    float x = plot.L, y = inverted ? plot.T : plot.B;
    const auto to = [&](float time, float level) {
      const float nextX = plot.L + time * plot.W();
      const float nextY = inverted ? plot.T + level * height : plot.B - level * height;
      if (dashed) g.DrawDottedLine(quiet, x, y, nextX, nextY, nullptr, 1.2f, 3);
      else g.DrawLine(ink, x, y, nextX, nextY, nullptr, 1.9f);
      x = nextX;
      y = nextY;
    };
    if (gate) {
      to(.09f, 0);
      to(.09f, 1);
      to(.9f, 1);
      to(.9f, 0);
    } else {
      to(.16f, 1);
      to(.35f, .72f);
      to(.52f, .45f);
      to(.78f, .45f);
    }
    to(1, 0);
  };
  if (option >= 2) curve(plot.H() * .46f, true);
  curve(plot.H(), false);
}

class PickerTile final : public IControl {
public:
  PickerTile(int id, const char* label, IActionFunction open)
  : IControl(IRECT(), id, open), title(label), option(-1) {
    SetAccessibleRole(EAccessibleRole::Button);
    SetAccessibleLabel(label);
  }

  PickerTile(int id, int value, const char* label)
  : IControl(IRECT(), id), title(label), option(value) {
    SetAccessibleRole(EAccessibleRole::Button);
    SetAccessibleLabel(label);
  }

  void Draw(IGraphics& g) override {
    const int value = int(std::lround(GetParam()->FromNormalized(GetValue())));
    const int id = GetParamIdx();
    const bool waveform = id == juno::pulseWave || id == juno::sawWave || id == juno::subWave;
    const bool picker = option >= 0;
    if (!picker && !waveform) {
      const auto row = mRECT.GetReducedFromRight(18);
      std::string label = GetParam()->GetDisplayText(value);
      const auto dynamics = label.find(" + Dynamics");
      if (dynamics != std::string::npos) label.replace(dynamics, std::string::npos, " + dyn");
      const std::string display = std::string(title) + "  " + label;
      const float size = row.W() < 100 || (row.W() < 125 && display.size() > 14) ? 11.f : 12.5f;
      g.DrawText(PanelText(size, quiet, EAlign::Far), display.c_str(), row);
      Chevron(g, mRECT.R - 6, row.MH(), quiet);
      return;
    }
    const bool selected = picker && option == value;
    g.FillRoundRect(selected ? choicePaper : choiceFill, mRECT, 3);
    g.DrawRoundRect(selected ? ink : choiceBorder, mRECT, 3, nullptr, selected ? 1.25f : .8f);
    if (picker) {
      if (selected) g.FillRoundRect(accent, mRECT.GetHPadded(-1).GetReducedFromTop(1).GetFromTop(3), 1);
      if (id == juno::bendRange || id == juno::dcoRange) {
        const auto label = id == juno::bendRange ? std::to_string(option) : std::string(title);
        const float size = id == juno::bendRange ? std::min(24.f, mRECT.H() * .43f) : 32.f;
        g.DrawText(PanelText(size, ink, EAlign::Center, id == juno::bendRange ? "DM-Mono" : "Inter-Regular"), label.c_str(), mRECT);
        if (selected) g.FillCircle(accent, mRECT.MW(), mRECT.B - 8, 2.8f);
        return;
      }
      const auto row = mRECT.GetHPadded(-11).GetFromTop(std::min(41.f, mRECT.H() * .39f));
      char number[8];
      std::snprintf(number, sizeof number, "%02d", option);
      g.DrawText(PanelText(13, quiet, EAlign::Near, "DM-Mono"), number, row);
      if (!waveform) {
        const std::string label(title);
        const auto split = label.find(" + ");
        const auto main = label.substr(0, split);
        g.DrawText(PanelText(13, ink, EAlign::Far), main.c_str(), row);
        if (split != std::string::npos)
          g.DrawText(PanelText(12, quiet, EAlign::Far, "Inter-Regular"), label.c_str() + split + 1,
                     row.GetTranslated(0, 16));
        const auto plot = mRECT.GetReducedFromTop(row.H() + 12).GetReducedFromBottom(8);
        DrawMode(g, plot.GetCentredInside(std::min(108.f, plot.W() - 30), std::min(42.f, plot.H() * .75f)), id, option);
        return;
      }
      const char* label = GetParamIdx() == juno::subWave ? (option < 4 ? "−1 oct" : "−2 oct") : title;
      g.DrawText(PanelText(13, ink, EAlign::Far), label, row);
      const auto plot = mRECT.GetReducedFromTop(row.H()).GetHPadded(-15).GetReducedFromBottom(12);
      DrawWave(g, plot.GetCentredInside(plot.W(), std::min(44.f, plot.H() * .63f)), GetParamIdx(), option, false);
    } else {
      const auto area = mRECT.GetHPadded(-10);
      const auto row = area.GetFromTop(std::min(28.f, area.H() * .48f));
      g.DrawText(PanelText(13, ink), title, row);
      char number[8];
      std::snprintf(number, sizeof number, "%02d", value);
      g.DrawText(PanelText(12, quiet, EAlign::Far, "DM-Mono"), number, row.GetReducedFromRight(18));
      Chevron(g, row.R - 4, row.MH(), quiet);
      const auto shape = area.GetReducedFromTop(row.H()).GetVPadded(-6);
      if (!value && GetParamIdx() != juno::subWave)
        g.DrawText(PanelText(12, quiet, EAlign::Center), "Off", shape);
      else DrawWave(g, shape, GetParamIdx(), value, true);
    }
  }

  void OnMouseUp(float x, float y, const IMouseMod&) override {
    if (mRECT.Contains(x, y)) Activate();
  }

  bool OnAccessibleAction(EAccessibleAction action, int node, double value) override {
    if (action != EAccessibleAction::Click)
      return IControl::OnAccessibleAction(action, node, value);
    if (option >= 0) GetDelegate()->BeginInformHostOfParamChangeFromUI(GetParamIdx());
    Activate();
    if (option >= 0) GetDelegate()->EndInformHostOfParamChangeFromUI(GetParamIdx());
    return true;
  }

private:
  void Activate() {
    if (option < 0) GetActionFunction()(this);
    else {
      const auto value = GetParam()->ToNormalized(option);
      if (value == GetValue()) GetActionFunction()(this);
      else SetValueFromUserInput(value);
    }
  }

  const char* title;
  int option;
};

class ChorusSwitch final : public ISwitchControlBase {
public:
  ChorusSwitch() : ISwitchControlBase(IRECT(), juno::chorus) {
    SetAccessibleRole(EAccessibleRole::Toggle);
    SetAccessibleLabel("Chorus");
  }

  void Draw(IGraphics& g) override {
    const bool on = GetValue() > .5;
    const auto track = mRECT.GetFromRight(42).GetCentredInside(42, 24);
    g.DrawText(PanelText(14, ink, EAlign::Far), on ? "On" : "Off", mRECT.GetReducedFromRight(53));
    g.FillRoundRect(on ? accent : quiet, track, 12);
    g.FillCircle(choicePaper, on ? track.R - 12 : track.L + 12, track.MH(), 9);
  }
};

class PortamentoButton final : public ISwitchControlBase {
public:
  PortamentoButton() : ISwitchControlBase(IRECT(), juno::portamento) {
    SetAccessibleRole(EAccessibleRole::Toggle);
    SetAccessibleLabel("Portamento");
  }

  void Draw(IGraphics& g) override {
    const bool enabled = GetValue() > .5;
    const auto button = mRECT.GetVPadded(-5);
    g.FillRoundRect(enabled ? accent : tileFill, button, 3, &mBlend);
    g.DrawRoundRect(line, button, 3, &mBlend);
    g.DrawText(PanelText(12, enabled ? paper : ink, EAlign::Center), "Porta", button, &mBlend);
  }
};

class Fader final : public IVSliderControl {
public:
  Fader(int id, const char* name)
  : IVSliderControl(IRECT(), id, name,
      style.WithValueText(IText(12.f, ink, "DM-Mono").WithVAlign(EVAlign::Bottom)),
      true, EDirection::Horizontal, 1., 7.f, 2.f) {}

  void Place(const IRECT& bounds, bool tall, bool performance = false) {
    portraitLabel = nullptr;
    macro = performance;
    mDirection = tall ? EDirection::Vertical : EDirection::Horizontal;
    Position(*this, bounds);
  }

  void PlacePortrait(const IRECT& bounds, const char* label) {
    portraitLabel = label;
    macro = false;
    mDirection = EDirection::Vertical;
    Position(*this, bounds);
    SetAccessibleLabel(label);
  }

  bool IsHit(float x, float y) const override {
    return portraitLabel ? mRECT.Contains(x, y) : IVSliderControl::IsHit(x, y);
  }

  void SetSelected(bool value) {
    selected = value;
    SetDirty(false);
  }

  void SetPortraitLabel(const char* label) {
    if (!portraitLabel) return;
    portraitLabel = label;
    SetAccessibleLabel(label);
    SetDirty(false);
  }

  void Zero() { SetNonNormalizedValueFromUserInput(0, 0); }

  void SetTimeEdit(std::function<void(bool)> callback) { timeEdit = std::move(callback); }

  void OnMouseDown(float x, float y, const IMouseMod& mod) override {
    IVSliderControl::OnMouseDown(x, y, mod);
    if (timeEdit && mMouseDown) timeEdit(true);
  }

  void OnMouseDrag(float x, float y, float dx, float dy, const IMouseMod& mod) override {
    IVSliderControl::OnMouseDrag(x, y, dx, dy, mod);
    if (timeEdit && mMouseDown) timeEdit(true);
  }

  void OnMouseUp(float x, float y, const IMouseMod& mod) override {
    IVSliderControl::OnMouseUp(x, y, mod);
    if (timeEdit) timeEdit(false);
  }

  void OnTouchCancelled(float x, float y, const IMouseMod& mod) override {
    if (!timeEdit) return;
    ISliderControlBase::OnMouseUp(x, y, mod);
    timeEdit(false);
  }

  void Hide(bool hidden) override {
    if (hidden && timeEdit) timeEdit(false);
    IVSliderControl::Hide(hidden);
  }

  void Draw(IGraphics& g) override {
    if (IsPerformanceFader()) {
      const char* caption = GetParamIdx() == juno::glide ? "Time" : "Mod Sens";
      g.DrawText(PanelText(11.f, ink), caption, mRECT.GetFromLeft(57), &mBlend);
      DrawWidget(g);
      WDL_String value;
      GetParam()->GetDisplay(GetValue(), true, value);
      g.DrawText(PanelText(12.f, ink, EAlign::Far, "DM-Mono"),
                 value.Get(), mValueBounds, &mBlend);
      return;
    }
    if (portraitLabel) {
      g.DrawText(PanelText(12.5f, ink, EAlign::Center), portraitLabel, mRECT.GetFromTop(28), &mBlend);
      DrawWidget(g);
      WDL_String value;
      GetParam()->GetDisplay(GetValue(), true, value);
      g.DrawText(PanelText(17, ink, EAlign::Center, "DM-Mono"), value.Get(), mValueBounds, &mBlend);
      return;
    }
    if (!macro) {
      IVSliderControl::Draw(g);
      return;
    }
    constexpr const char* headings[]{"Brilliance", "Envelope", "Modulation", "Modulation"};
    constexpr const char* captions[]{"", "Time", "Rate", "Depth"};
    const auto font = IText(12.f, ink, "Inter-Bold");
    const int index = GetParamIdx() - juno::brilliance;
    g.DrawText(font, headings[index], mRECT.GetFromTop(17), &mBlend);
    if (index) g.DrawText(font, captions[index], mRECT.GetReducedFromTop(15).GetFromTop(15), &mBlend);
    DrawWidget(g);
    const int value = static_cast<int>(std::lround(GetParam()->FromNormalized(GetValue())));
    char display[12];
    std::snprintf(display, sizeof display, value > 0 ? "+%d" : "%d", value);
    g.DrawText(IText(22.f, ink, "DM-Mono"), display, mRECT.GetFromBottom(24), &mBlend);
  }

  void OnResize() override {
    IVSliderControl::OnResize();
    if (IsPerformanceFader()) {
      const float labelWidth = GetParamIdx() == juno::glide ? 30.f : 55.f;
      mTrackBounds = mRECT.GetReducedFromLeft(labelWidth).GetReducedFromRight(32).GetMidVPadded(1.f);
      mValueBounds = mRECT.GetFromRight(25);
      SetTargetRECT(mRECT);
    } else if (portraitLabel) {
      const float inset = IsEnvelope() ? std::min(32.f, mRECT.H() * .26f)
                                       : std::min(41.f, mRECT.H() * .32f);
      mTrackBounds = mRECT.GetVPadded(-inset).GetMidHPadded(1.f);
      mValueBounds = mRECT.GetFromBottom(29);
      SetTargetRECT(mRECT);
    } else if (macro) {
      const float clearance = mRECT.H() > 225 ? 16.f : 0.f;
      mTrackBounds = mRECT.GetReducedFromTop(43 + clearance)
                         .GetReducedFromBottom(33 + clearance).GetMidHPadded(1.f);
    }
  }

  void DrawTrack(IGraphics& g, const IRECT& filled) override {
    if (IsPerformanceFader()) {
      g.FillRect(line, mTrackBounds, &mBlend);
      return;
    }
    if (mDirection == EDirection::Horizontal) {
      IVSliderControl::DrawTrack(g, filled);
      return;
    }
    const float x = mTrackBounds.MW();
    if (IsEnvelope()) {
      g.DrawLine(ink, x, mTrackBounds.T, x, mTrackBounds.B, &mBlend, 3.2f);
      for (int i = 0; i <= 16; ++i) {
        const float y = mTrackBounds.T + mTrackBounds.H() * i / 16;
        const bool major = i % 4 == 0;
        for (int side : {-1, 1})
          g.DrawLine(major ? quiet : line, x + side * 6, y, x + side * (major ? 13.f : 8.5f),
                     y, &mBlend, major ? 1.f : .75f);
      }
      return;
    }
    g.DrawLine(line, x, mTrackBounds.T, x, mTrackBounds.B, &mBlend, macro ? 5.f : 3.f);
    g.DrawLine(ink, x, mTrackBounds.T, x, mTrackBounds.B, &mBlend, macro ? 2.5f : 1.5f);
    const int ticks = macro ? 32 : GetParam()->GetMax() == 3 ? 3 : 16;
    for (int i = 0; i <= ticks; ++i) {
      const float y = mTrackBounds.T + mTrackBounds.H() * i / ticks;
      const bool center = macro && i == ticks / 2;
      const bool major = i % 4 == 0 || ticks == 3;
      const float tick = center ? 22.f : major ? 13.f : 7.f;
      const auto& color = center ? ink : major ? quiet : line;
      g.DrawLine(color, x - 6.f - tick, y, x - 6.f, y, &mBlend);
      g.DrawLine(color, x + 6.f, y, x + 6.f + tick, y, &mBlend);
    }
    if (macro)
      g.DrawLine(accent, x, mTrackBounds.MH(), x, filled.T, &mBlend, 3.5f);
  }

  void DrawHandle(IGraphics& g, const IRECT& bounds) override {
    if (IsPerformanceFader()) {
      g.FillRoundRect(ink, bounds.GetCentredInside(6, 16), 2, &mBlend);
      return;
    }
    if (mDirection == EDirection::Horizontal) {
      IVSliderControl::DrawHandle(g, bounds);
      return;
    }
    if (IsEnvelope()) {
      const auto cap = bounds.GetCentredInside(28, 16);
      g.FillRoundRect(line, cap.GetTranslated(0, 1.6f), 2, &mBlend);
      g.FillRoundRect(selected ? accent : ink, cap, 2, &mBlend);
      g.DrawLine(paper, cap.L + 2, cap.MH(), cap.R - 2, cap.MH(), &mBlend, 1.6f);
      return;
    }
    const auto cap = bounds.GetCentredInside(macro ? 42.f : 28.f, macro ? 25.f : 15.f);
    g.FillRoundRect(line, cap.GetTranslated(0, 1.5f), 2.f, &mBlend);
    g.FillRoundRect(blackKey, cap, 2.f, &mBlend);
    for (int y : {-5, 5})
      g.DrawLine(quiet, cap.L + 5, cap.MH() + y, cap.R - 5, cap.MH() + y, &mBlend, .6f);
    g.DrawLine(macro && GetValue() != .5 ? accent : paper, cap.L + 4, cap.MH(), cap.R - 4, cap.MH(), &mBlend, 1.5f);
  }

private:
  bool IsPerformanceFader() const {
    return GetParamIdx() == juno::glide || GetParamIdx() == juno::modulationSensitivity;
  }

  bool IsEnvelope() const {
    return portraitLabel && GetParamIdx() >= juno::t1 && GetParamIdx() <= juno::envelopeKeyFollow;
  }
  bool selected = false;
  bool macro = false;
  const char* portraitLabel = nullptr;
  std::function<void(bool)> timeEdit;

};

class Keys final : public IControl {
public:
  Keys() : IControl(IRECT()) {
    SetWantsMultiTouch();
    SetWantsMidi();
    mDblAsSingleClick = true;
  }

  ~Keys() override { ReleaseAll(); }

  void Draw(IGraphics& g) override {
    for (bool black : {false, true}) {
      for (int note = firstNote; note <= Last(); ++note) {
        if (IsBlack(note) != black) continue;
        const auto key = KeyBounds(note);
        const bool down = Held(note) || latched[note] || hostNotes[Transpose(note)];
        g.FillRoundRect(black ? (down ? accent : blackKey) : (down ? surface : whiteKey),
                        key, black ? 2.f : 1.f);
        if (black) g.DrawLine(quiet, key.L + 3, key.B - 4, key.R - 3, key.B - 4);
        else {
          g.DrawRect(quiet, key);
          if (down) g.FillRoundRect(accent, key.GetFromBottom(20).GetFromTop(3).GetMidHPadded(7), 1.f);
        }
      }
    }
    if (mRECT.H() >= 65) {
      for (int note = firstNote; note <= Last(); note += 12) {
        char label[5];
        std::snprintf(label, sizeof label, "C%d", Transpose(note) / 12 - 1);
        g.DrawText(IText(10.f, quiet, "Inter-Bold"), label, KeyBounds(note).GetFromBottom(22));
      }
    }
  }

  void SetOctave(int next) {
    next = std::clamp(next, -3, 3);
    if (next == octave) return;
    ReleaseAll();
    octave = next;
    SetDirty(false);
  }

  int Octave() const { return octave; }

  void SetHold(bool enabled) {
    if (hold && !enabled) ReleaseAll();
    hold = enabled;
  }

  bool IsHold() const { return hold; }

  void SetOctaves(int count) {
    if (count != octaves) ReleaseAll();
    octaves = count;
  }

  void OnMouseDown(float x, float y, const IMouseMod& mod) override { Touch(x, y, mod.touchID); }
  void OnMouseDrag(float x, float y, float, float, const IMouseMod& mod) override { Touch(x, y, mod.touchID); }
  void OnMouseUp(float, float, const IMouseMod& mod) override { Release(mod.touchID); }
  void OnTouchCancelled(float, float, const IMouseMod& mod) override { Release(mod.touchID); }

  void OnMidi(const IMidiMsg& msg) override {
    const auto status = msg.StatusMsg();
    if (status == IMidiMsg::kNoteOn || status == IMidiMsg::kNoteOff) {
      const int note = msg.NoteNumber();
      if (note >= 0 && note < int(hostNotes.size()))
        hostNotes[note] = status == IMidiMsg::kNoteOn && msg.Velocity() > 0;
    } else if (status == IMidiMsg::kControlChange && msg.ControlChangeIdx() == IMidiMsg::kAllNotesOff) {
      hostNotes.fill(false);
    }
    SetDirty(false);
  }

  void ReleaseTouches() {
    while (!touches.empty()) Release(touches.begin()->first);
  }

  void ReleaseAll() {
    ReleaseTouches();
    for (int note = firstNote; note <= lastNote; ++note) {
      if (latched[note]) Send(note, 0);
      latched[note] = false;
    }
    SetDirty(false);
  }

private:
  std::unordered_map<ITouchID, int> touches;
  std::array<bool, 128> hostNotes{}, latched{};
  std::array<int, 128> sounding{};
  int octaves = 2, octave = 0;
  bool hold = false;

  int Last() const { return firstNote + 12 * octaves; }
  int Transpose(int note) const { return note + 12 * octave; }

  static bool IsBlack(int note) {
    constexpr bool pattern[]{false, true, false, true, false, false, true, false, true, false, true, false};
    return pattern[note % 12];
  }

  IRECT KeyBounds(int note) const {
    constexpr int offset[]{0, 1, 1, 2, 2, 3, 4, 4, 5, 5, 6, 6};
    const float width = mRECT.W() / (7 * octaves + 1.f);
    const int step = note % 12;
    const float left = mRECT.L + width * (7 * ((note - firstNote) / 12) + offset[step]);
    if (IsBlack(note)) {
      constexpr float centerShift[]{0, -.055f, 0, .055f, 0, 0, -.080f, 0, 0, 0, .080f, 0};
      const float center = left + centerShift[step] * width;
      return IRECT(center - width * .29f, mRECT.T, center + width * .29f, mRECT.T + mRECT.H() * .605f);
    }
    return IRECT(left, mRECT.T, left + width, mRECT.B);
  }

  bool Held(int note) const {
    return std::any_of(touches.begin(), touches.end(), [note](const auto& touch) { return touch.second == note; });
  }

  bool Learning() { return static_cast<AlphaJuno*>(GetDelegate())->CurrentChord().learning; }

  void Send(int note, int velocity) {
    // Learning plays and records pitches without the octave buttons, so C4 stays C4.
    if (velocity) sounding[note] = Learning() ? note : Transpose(note);
    const int pitch = sounding[note];
    if (PlayStandaloneKey(pitch, velocity, false)) return;
    IMidiMsg message;
    if (velocity) message.MakeNoteOnMsg(pitch, velocity, 0);
    else message.MakeNoteOffMsg(pitch, 0);
    GetDelegate()->SendMidiMsgFromUI(message);
  }

  void Release(ITouchID touch) {
    auto found = touches.find(touch);
    if (found == touches.end()) return;
    const int note = found->second;
    touches.erase(found);
    if (!Held(note) && !latched[note]) Send(note, 0);
    SetDirty(false);
  }

  void Touch(float x, float y, ITouchID touch) {
    int key = -1;
    for (bool black : {true, false}) {
      for (int note = firstNote; note <= Last(); ++note)
        if (IsBlack(note) == black && KeyBounds(note).Contains(x, y)) { key = note; break; }
      if (key >= 0) break;
    }
    const auto previous = touches.find(touch);
    if (previous != touches.end() && previous->second == key) return;
    Release(touch);
    if (key < 0) return;
    if (!Held(key)) {
      if (hold && !Learning()) {
        latched[key] = !latched[key];
        Send(key, latched[key] ? 103 : 0);
      } else if (!latched[key]) Send(key, 103);
    }
    touches.emplace(touch, key);
    SetDirty(false);
  }
};

enum class PreviewKind { Envelope, Filter, Chorus };

class Preview final : public IControl {
public:
  Preview(PreviewKind kind, std::initializer_list<int> params)
  : IControl(IRECT(), params), kind(kind) { SetIgnoreMouse(true); }

  void OnInit() override { plugin = static_cast<AlphaJuno*>(GetDelegate()); }

  ~Preview() override { EndDrag(); }

  void SetPlay(bool enabled) { play = enabled; }

  void SetFaderTimeEdit(int id, bool editing) {
    const auto previous = std::find(timeFaders.begin(), timeFaders.end(), id);
    if (previous != timeFaders.end()) timeFaders.erase(previous);
    else if (!editing) return;
    if (editing) timeFaders.push_back(id);
    SetDirty(false);
  }

  void EnableEditing(bool enabled) {
    EndDrag();
    editing = enabled;
    SetIgnoreMouse(!editing);
  }

  bool IsHit(float x, float y) const override {
    return ClosestHandle(x, y) >= 0;
  }

  void OnMouseDown(float x, float y, const IMouseMod&) override {
    if (drag.handle >= 0) return;
    const int handle = ClosestHandle(x, y);
    if (handle < 0) return;
    drag.handle = handle;
    drag.x = x;
    drag.y = y;
    if (ShowsFilter()) {
      drag.ids = {juno::cutoff, juno::resonance};
      drag.width = FilterBounds().W();
      drag.height = FilterBounds().H();
    } else {
      constexpr int levels[]{juno::l1, juno::l2, juno::l3, -1};
      drag.ids = {juno::envelopeTimeParameters[handle], levels[handle]};
      const auto bounds = EnvelopeBounds();
      drag.width = bounds.W();
      drag.height = bounds.H();
      const auto widths = EnvelopeWidths();
      for (int i = 0; i < 5; ++i) {
        if (i < handle || (handle == 3 && i == 3)) drag.before += widths[i];
        else if (i > handle && handle != 3) drag.after += widths[i];
      }
      drag.stageWidth = widths[handle == 3 ? 4 : handle];
    }
    for (int i = 0; i < 2; ++i) {
      if (drag.ids[i] < 0) continue;
      drag.values[i] = Parameter(drag.ids[i]);
      GetDelegate()->BeginInformHostOfParamChangeFromUI(drag.ids[i]);
    }
    SetDirty(false);
  }

  void OnMouseDrag(float x, float y, float, float, const IMouseMod&) override {
    if (drag.handle < 0) return;
    const float dx = (x - drag.x) / drag.width;
    const float dy = (y - drag.y) / drag.height;
    if (ShowsFilter()) {
      SetParameter(drag.ids[0], drag.values[0] + dx * 127 * 289 / 259);
      SetParameter(drag.ids[1], drag.values[1] - dy * 93 / .19f);
      return;
    }
    const float total = drag.before + drag.after + drag.stageWidth;
    const float start = (drag.before + (drag.handle == 3 ? 0 : drag.stageWidth)) / total;
    const float position = std::clamp(start + dx, 0.0001f, .9999f);
    const float width = drag.handle == 3 ? drag.before / position - drag.before
                                        : position * drag.after / (1 - position) - drag.before;
    SetParameter(drag.ids[0], drag.values[0] + width - drag.stageWidth);
    if (drag.ids[1] >= 0) SetParameter(drag.ids[1], drag.values[1] - dy * 127);
  }

  void OnMouseUp(float, float, const IMouseMod&) override {
    EndDrag();
    SetDirty(false);
  }
  void OnTouchCancelled(float x, float y, const IMouseMod& mod) override { OnMouseUp(x, y, mod); }

  void Draw(IGraphics& g) override {
    if (play && Monitor().mode == juno::PlayMonitor::Scope) {
      g.FillRect(paper, mRECT);
      const auto area = mRECT.GetPadded(-5);
      DrawGrid(g, area, 16, 2);
      DrawSignal(g, area, juno::PlayMonitor::Scope, ink);
      return;
    }
    if (kind == PreviewKind::Filter || (play && Monitor().mode == juno::PlayMonitor::Filter))
      return DrawFilter(g);
    if (kind == PreviewKind::Chorus) return DrawChorus(g);
    DrawEnvelope(g);
    DrawEnvelopeTime(g);
  }

private:
  const IColor grid{255, 211, 212, 204};
  const IColor guide{255, 133, 137, 129};

  juno::PlayMonitor& Monitor() { return static_cast<AlphaJuno*>(GetDelegate())->monitor; }

  struct Point { float x, y; };
  struct Drag {
    int handle = -1;
    std::array<int, 2> ids{-1, -1}, values{};
    float x = 0, y = 0, width = 0, height = 0;
    int before = 0, after = 0, stageWidth = 0;
  } drag;
  bool editing = false;
  AlphaJuno* plugin = nullptr;
  std::vector<int> timeFaders;

  void EndDrag() {
    if (drag.handle < 0) return;
    for (int id : drag.ids)
      if (id >= 0) GetDelegate()->EndInformHostOfParamChangeFromUI(id);
    drag = Drag{};
  }

  int Parameter(int id) const { return plugin->GetParam(id)->Int(); }

  void DrawEnvelopeTime(IGraphics& g) const {
    const int id = drag.handle >= 0 ? drag.ids[0] : timeFaders.empty() ? -1 : timeFaders.back();
    const auto& ids = juno::envelopeTimeParameters;
    const auto found = std::find(ids.begin(), ids.end(), id);
    if (found == ids.end()) return;

    const int value = Parameter(id);
    const double seconds = juno::envelopeTimeReadoutSeconds(found - ids.begin(), value,
                                                            Parameter(juno::envelopeTime));
    const long milliseconds = std::lround(seconds * 1000);
    char duration[16], text[40];
    if (milliseconds < 1000) {
      std::snprintf(duration, sizeof duration, "%ld ms", milliseconds);
    } else {
      const long hundredths = std::lround(seconds * 100);
      std::snprintf(duration, sizeof duration, "%ld.%02ld s", hundredths / 100, hundredths % 100);
    }
    std::snprintf(text, sizeof text, "%s  %d · %s", juno::parameters[id].name, value, duration);
    const auto badge = mRECT.GetPadded(-4).GetFromTop(23).GetFromRight(136);
    g.FillRoundRect(tileFill, badge, 3);
    g.DrawRoundRect(line, badge, 3);
    g.DrawText(PanelText(12.f, ink, EAlign::Center, "DM-Mono"), text, badge);
  }

  void SetParameter(int id, float value) {
    const int next = int(std::lround(std::clamp(value, 0.f, 127.f)));
    if (next == Parameter(id)) return;
    auto* delegate = GetDelegate();
    delegate->SendParameterValueFromUI(id, delegate->GetParam(id)->ToNormalized(next));
    delegate->SendParameterValueFromDelegate(id, next, false);
    SetDirty(false);
  }

  bool ShowsFilter() const {
    return kind == PreviewKind::Filter ||
           (play && plugin->monitor.mode == juno::PlayMonitor::Filter);
  }

  IRECT EnvelopeBounds() const {
    const auto bounds = mRECT.GetPadded(-6);
    return mRECT.H() < 86 ? bounds : bounds.GetReducedFromTop(12).GetReducedFromBottom(22);
  }

  IRECT FilterBounds() const {
    return mRECT.GetPadded(-6).GetReducedFromBottom(mRECT.H() < 88 ? 0 : 22);
  }

  std::array<int, 5> EnvelopeWidths() const {
    return juno::PlayMonitor::envelopeWidths(Parameter(juno::t1), Parameter(juno::t2),
                                            Parameter(juno::t3), Parameter(juno::t4));
  }

  std::array<Point, 6> EnvelopePoints(const IRECT& area) const {
    const auto widths = EnvelopeWidths();
    const float unit = area.W() / (widths[0] + widths[1] + widths[2] + widths[3] + widths[4]);
    const int levels[]{0, Parameter(juno::l1), Parameter(juno::l2), Parameter(juno::l3), Parameter(juno::l3), 0};
    std::array<Point, 6> points{};
    points[0] = {area.L, area.B};
    for (int i = 1; i <= 5; ++i)
      points[i] = {points[i-1].x + widths[i-1] * unit, area.B - area.H() * levels[i] / 127};
    return points;
  }

  float FilterPeak() const {
    const int cutoff = std::clamp(Parameter(juno::cutoff) + (play ? Parameter(juno::brilliance) : 0), 0, 127);
    return 14 + 259.f * cutoff / 127;
  }

  float FilterHeight(float position, float peak) const {
    const float distance = position - peak;
    const float rolloff = distance > 0 ? distance * distance / (distance + 20) : 0;
    const float low = (Parameter(juno::hpf) - 1) * 23 * std::pow(std::max(0.f, 1 - position / 90), 1.6f);
    const float resonance = .19f * Parameter(juno::resonance) * std::exp(-distance * distance / 361);
    return std::clamp(26 - resonance + rolloff + low, 1.f, 93.f) / 93;
  }

  int ClosestHandle(float x, float y) const {
    if (!editing || IsHidden() || !mRECT.GetPadded(8).Contains(x, y)) return -1;
    if (ShowsFilter()) {
      const auto area = FilterBounds();
      if (area.W() <= 0 || area.H() <= 0) return -1;
      const float peak = FilterPeak();
      return std::hypot(x - (area.L + area.W() * peak / 289),
                        y - (area.T + area.H() * FilterHeight(peak, peak))) <= 21 ? 0 : -1;
    }
    if (kind != PreviewKind::Envelope ||
        (play && plugin->monitor.mode != juno::PlayMonitor::Env)) return -1;
    const auto area = EnvelopeBounds();
    if (area.W() <= 0 || area.H() <= 0) return -1;
    const auto points = EnvelopePoints(area);
    float closest = 21;
    int handle = -1;
    for (int i = 1; i <= 4; ++i) {
      const float distance = std::hypot(x - points[i].x, y - points[i].y);
      if (distance >= closest) continue;
      closest = distance;
      handle = i - 1;
    }
    return handle;
  }

  void DrawSignal(IGraphics& g, const IRECT& area, juno::PlayMonitor::Mode source, const IColor& color) {
    if (Monitor().traceSource != source) return;
    const auto& trace = Monitor().trace;
    g.PathClear();
    g.PathMoveTo(area.L, area.B - area.H() * trace[0]);
    for (int i = 1; i <= juno::PlayMonitor::points; ++i)
      g.PathLineTo(area.L + area.W() * i / juno::PlayMonitor::points, area.B - area.H() * trace[i]);
    g.PathStroke(color, 1.5f);
  }

  void DrawGrid(IGraphics& g, const IRECT& plot, int columns, int majorRow) {
    for (int i = 0; i <= columns; ++i) {
      const float x = plot.L + plot.W() * i / columns;
      g.DrawLine(grid, x, plot.T, x, plot.B, nullptr, .65f);
    }
    for (int i = 0; i <= 4; ++i) {
      const float y = plot.T + plot.H() * i / 4;
      g.DrawLine(i == majorRow ? line : grid, plot.L, y, plot.R, y, nullptr, .75f);
    }
  }

  void DrawEnvelope(IGraphics& g) {
    g.FillRect(paper, mRECT);
    const bool small = mRECT.H() < 86;
    const auto area = EnvelopeBounds();
    if (area.W() <= 0 || area.H() <= 0) return;
    DrawGrid(g, area, small ? 8 : 16, 4);

    const auto points = EnvelopePoints(area);
    float x[6], y[6];
    for (int i = 0; i < 6; ++i) {
      x[i] = points[i].x;
      y[i] = points[i].y;
    }

    if (!small) {
      const char* stages[]{"T1", "T2", "T3", "Hold", "T4"};
      for (int i = 0; i < 5; ++i) {
        if (i > 0 && y[i] < area.B)
          g.DrawDottedLine(guide, x[i], y[i], x[i], area.B, nullptr, 1, 3);
        if (x[i+1] - x[i] >= (i == 3 ? 30 : 18))
          g.DrawText(PanelText(12, quiet, EAlign::Center), stages[i],
                     IRECT(x[i], area.B + 4, x[i+1], mRECT.B));
      }
    }

    const auto trace = [&] {
      g.PathClear();
      g.PathMoveTo(x[0], y[0]);
      for (int i = 1; i <= 5; ++i) g.PathLineTo(x[i], y[i]);
    };
    trace();
    g.PathClose();
    g.PathFill(IColor{14, 36, 38, 34});
    trace();
    g.PathStroke(ink, small ? 1.65f : 2.2f);
    const float radius = small ? 2.95f : 5.1f;
    for (int i = 1; i <= 4; ++i) {
      g.FillCircle(paper, x[i], y[i], radius);
      g.DrawCircle(ink, x[i], y[i], radius, nullptr, small ? 1.f : 1.7f);
    }
    Monitor().forEachDot([&](const auto& dot, int index, int count) {
      const int i = dot.segment;
      const float dx = x[i+1] - x[i];
      const float dy = y[i+1] - y[i];
      const float t = juno::PlayMonitor::position(dot.progress, std::hypot(dx, dy), index, count);
      const float cx = x[i] + t * dx;
      const float level = y[i] + t * dy;
      g.FillCircle(paper, cx, level, count == 1 ? 6.f : 4.3f);
      g.FillCircle(accent, cx, level, count == 1 ? 4.6f : 3.3f);
    });
    if (small) return;

    // Very short stages can put several level markers at the same position.
    const char* levels[]{"L1", "L2", "L3"};
    IRECT labels[3];
    for (int i = 1; i <= 3; ++i) {
      for (float dx : {7.f, -23.f}) {
        const float left = x[i] + dx;
        const float bottom = std::max(mRECT.T + 14, y[i] - 8);
        const IRECT label(left, bottom - 14, left + 16, bottom);
        if (label.L < mRECT.L || label.R > mRECT.R) continue;
        bool clear = true;
        for (int j = 1; j <= 5; ++j) {
          // Avoid rising and falling segments as well as their endpoint markers.
          const IRECT segment(x[j-1], std::min(y[j-1], y[j]), x[j], std::max(y[j-1], y[j]));
          if (label.Intersects(segment.GetPadded(2))) clear = false;
          if (j < 5 && label.Intersects(IRECT(x[j]-6, y[j]-6, x[j]+6, y[j]+6))) clear = false;
        }
        for (int j = 0; j < i-1; ++j)
          if (label.Intersects(labels[j])) clear = false;
        if (!clear) continue;
        labels[i-1] = label;
        g.DrawText(PanelText(12, ink, EAlign::Center), levels[i-1], label);
        break;
      }
    }
  }

  float Value(int index) {
    return float(GetParam(index)->FromNormalized(GetValue(index)));
  }

  // Mirror the illustrative response in soft-focus/prototype/base.js.
  void DrawFilter(IGraphics& g) {
    g.FillRect(paper, mRECT);
    const bool compact = mRECT.H() < 88;
    const auto plot = FilterBounds();
    if (plot.W() <= 0 || plot.H() <= 0) return;
    for (int i = 0; i <= 4; ++i) {
      const float y = plot.T + plot.H() * i / 4;
      g.DrawLine(i == 4 ? line : grid, plot.L, y, plot.R, y, nullptr, .75f);
    }
    const auto hz = [&](float f) { return plot.L + plot.W() * std::log10(f / 20) / 3; };
    for (int f : {30, 40, 50, 70, 200, 300, 400, 500, 700, 2000, 3000, 4000, 7000, 10000}) {
      g.DrawLine(grid, hz(f), plot.T, hz(f), plot.B, nullptr, .5f);
    }
    const auto tick = [&](int f, const char* label, EAlign align = EAlign::Center) {
      const float x = hz(f);
      g.DrawLine(line, x, plot.T, x, plot.B, nullptr, .8f);
      if (compact) return;
      const float left = align == EAlign::Near ? x : align == EAlign::Far ? x - 40 : x - 20;
      g.DrawText(PanelText(12, quiet, align, "Inter-Regular"), label,
                 IRECT(left, plot.B + 4, left + 40, mRECT.B));
    };
    tick(20, "20 Hz", EAlign::Near);
    tick(100, "100");
    tick(1000, "1k");
    tick(5000, "5k");
    tick(20000, "20k", EAlign::Far);

    constexpr int width = 289;
    const float peak = FilterPeak();
    const auto x = [&](float u) { return plot.L + plot.W() * u / width; };
    const auto y = [&](float u) { return plot.T + plot.H() * FilterHeight(u, peak); };
    const auto trace = [&] {
      g.PathClear();
      g.PathMoveTo(plot.L, y(0));
      for (int i = 1; i <= width; ++i) g.PathLineTo(x(i), y(i));
    };
    trace();
    g.PathLineTo(plot.R, plot.B);
    g.PathLineTo(plot.L, plot.B);
    g.PathClose();
    g.PathFill(IColor{14, 36, 38, 34});
    DrawSignal(g, plot, juno::PlayMonitor::Filter, accent);
    g.DrawDottedLine(guide, x(peak), y(peak), x(peak), plot.B, nullptr, 1, 3);
    trace();
    g.PathStroke(ink, 2.2f);
    g.FillCircle(accent, x(peak), y(peak), 5.3f);
    g.DrawCircle(paper, x(peak), y(peak), 5.3f, nullptr, 1.7f);
  }

  void DrawChorus(IGraphics& g) {
    g.FillRect(paper, mRECT);
    const auto plot = mRECT.GetPadded(-2);
    if (plot.W() <= 0 || plot.H() <= 0) return;
    DrawGrid(g, plot, 16, 2);
    const float sweep = (1.4f + Value(1) / 25) * float(juno::pi);
    const float amplitude = plot.H() * (plot.H() < 80 ? 17.f / 48 : .275f);
    const auto y = [&](float t, float phase) {
      return plot.MH() - amplitude * std::sin(t * sweep + phase);
    };
    constexpr float offset = 1.55f;
    const int steps = int(std::ceil(plot.W()));
    for (float phase : {offset, 0.f}) {
      g.PathClear();
      g.PathMoveTo(plot.L, y(0, phase));
      for (int i = 1; i <= steps; ++i) {
        const float t = float(i) / steps;
        g.PathLineTo(plot.L + plot.W() * t, y(t, phase));
      }
      g.PathStroke(phase == 0 ? ink : IColor{255, 150, 154, 144}, phase == 0 ? 1.9f : 1.5f);
    }
    constexpr float t = .625f;
    const float x = plot.L + plot.W() * t;
    g.DrawDottedLine(guide, x, plot.T, x, plot.B, nullptr, .9f, 2);
    g.FillCircle(paper, x, y(t, offset), 3.8f);
    g.DrawCircle(quiet, x, y(t, offset), 3.8f, nullptr, 1.25f);
    g.FillCircle(accent, x, y(t, 0), 4.6f);
    g.DrawCircle(paper, x, y(t, 0), 4.6f, nullptr, 1.25f);
    if (GetValue(0) < .5) g.FillRect(paper.WithOpacity(.6f), mRECT);
  }

  PreviewKind kind;
  bool play = false;
};

struct Field { int id; const char* name; };
constexpr Field playFaders[]{{36, "Brilliance"}, {37, "Env Time"}, {38, "Mod Rate"}, {39, "Mod Depth"}};
constexpr Field oscMenus[]{{3, "Pulse"}, {4, "Saw"}, {5, "Sub Wave"}, {6, "Footage"}, {0, "Pitch Env"}, {35, "Bend"}};
constexpr Field oscFaders[]{{7, "Sub Level"}, {8, "Noise"}, {14, "PW / Depth"}, {15, "PWM Rate"},
                            {11, "Pitch LFO"}, {12, "Pitch Env"}, {13, "Pitch Touch"}, {24, "LFO Rate"}, {25, "LFO Delay"}};
constexpr Field filterMenus[]{{1, "Filter Env"}, {9, "HPF"}};
constexpr Field filterFaders[]{{16, "Cutoff"}, {17, "Resonance"}, {19, "Env Depth"}, {18, "LFO Depth"}, {20, "Key Follow"}, {21, "Touch"}};
constexpr Field ampMenus[]{{2, "Amp Mode"}, {10, "Chorus"}};
constexpr Field ampFaders[]{{22, "Level"}, {23, "Amp Touch"}, {34, "Chorus Rate"}};
constexpr Field envFaders[]{{26, "T1"}, {27, "L1"}, {28, "T2"}, {29, "L2"}, {30, "T3"}, {31, "L3"}, {32, "T4"}, {33, "Key Follow"}};

constexpr bool CompleteFieldMap() {
  std::array<int, juno::parameters.size()> counts{};
  const auto add = [&counts](const auto& fields) {
    for (const auto& field : fields) ++counts[field.id];
  };
  add(playFaders);
  ++counts[juno::glide];
  ++counts[juno::portamento];
  ++counts[juno::modulationSensitivity];
  // The app's settings and a plug-in host's parameter list show these.
  for (int id : {juno::masterTune, juno::transpose, juno::patchVolume, juno::keyShift, juno::detune}) ++counts[id];
  add(oscMenus);
  add(oscFaders);
  add(filterMenus);
  add(filterFaders);
  add(ampMenus);
  add(ampFaders);
  add(envFaders);
  for (int count : counts) if (count != 1) return false;
  return true;
}
static_assert(CompleteFieldMap(), "Every patch parameter must have exactly one control");

class ResetButton final : public IVButtonControl {
public:
  explicit ResetButton(IActionFunction action)
  : IVButtonControl(IRECT(), action, "", style.WithDrawFrame(false).WithShowValue(false)) {
    SetAccessibleLabel("Zero performance offsets");
  }

  void Draw(IGraphics& g) override {
    const float x = mRECT.MW(), y = mRECT.MH();
    g.DrawArc(ink, x, y, 7.f, -60.f, 236.f, &mBlend, 1.6f);
    g.DrawLine(ink, x - 7, y - 7, x - 7, y - 1, &mBlend, 1.5f);
    g.DrawLine(ink, x - 7, y - 1, x - 1, y - 1, &mBlend, 1.5f);
  }
};

class PageTabs final : public IVTabSwitchControl {
public:
  PageTabs(IActionFunction action, const std::vector<const char*>& names)
  : IVTabSwitchControl(IRECT(), action, names, "", style.WithShowLabel(false)) {}

  void SetSegmented(bool enabled) { segmented = enabled; }

  void DrawButton(IGraphics& g, const IRECT& r, bool selected, bool hover,
                  ETabSegment, bool disabled) override {
    if (segmented) {
      if (mRECT.W() > 250) {
        g.FillRoundRect(surface, r, 4);
        if (selected) {
          g.FillRoundRect(tileFill, r.GetPadded(-3), 4);
          g.DrawRoundRect(line, r.GetPadded(-3), 4);
        }
      } else if (selected || (hover && !disabled)) g.FillRoundRect(surface, r.GetPadded(-2), 5);
      return;
    }
    if (hover && !disabled) g.FillRect(surface, r);
    g.FillRect(selected && !disabled ? accent : line, r.GetFromBottom(selected ? 2.f : 1.f));
  }

  void DrawButtonText(IGraphics& g, const IRECT& r, bool selected, bool,
                      ETabSegment, bool disabled, const char* name) override {
    g.DrawText(IText(12.f, selected && !disabled ? ink : quiet, "Inter-Bold"), name, r, &mBlend);
  }

private:
  bool segmented = false;
};

class KeyboardToggleButton final : public IVButtonControl {
public:
  explicit KeyboardToggleButton(IActionFunction action)
  : IVButtonControl(IRECT(), action, "",
      style.WithDrawFrame(false).WithShowLabel(false).WithShowValue(false)) {}

  void SetKeyboardVisible(bool visible) {
    keyboardVisible = visible;
    SetAccessibleLabel(visible ? "Hide keyboard" : "Show keyboard");
  }

  void Draw(IGraphics& g) override {
    const float x = mRECT.MW(), y = mRECT.MH() - 1;
    g.DrawRoundRect(ink, IRECT(x - 12, y - 9, x + 12, y + 5), 1.3f, nullptr, 1.45f);
    for (int i = 1; i <= 4; ++i) {
      const float key = x - 12 + i * 4.8f;
      g.DrawLine(ink, key, y - 9, key, y + 5);
      if (i != 3) g.FillRoundRect(ink, IRECT(key - 1.8f, y - 9, key + 1.8f, y - 1), .25f);
    }
    const float side = y + (keyboardVisible ? 9 : 12);
    const float tip = y + (keyboardVisible ? 12 : 9);
    g.DrawLine(ink, x - 4, side, x, tip, nullptr, 1.5f);
    g.DrawLine(ink, x, tip, x + 4, side, nullptr, 1.5f);
  }

private:
  bool keyboardVisible = true;
};

class SettingsButton final : public IVButtonControl {
public:
  explicit SettingsButton(IActionFunction action)
  : IVButtonControl(IRECT(), action, "",
      style.WithDrawFrame(false).WithShowLabel(false).WithShowValue(false)) {
    SetAccessibleLabel("Settings");
  }

  void Draw(IGraphics& g) override {
    const float x = mRECT.MW(), y = mRECT.MH() - 1;
    constexpr std::array<float, 4> radii{7.5f, 10.f, 10.f, 7.5f};
    g.PathClear();
    for (int i = 0; i < 32; ++i) {
      const auto angle = float(i) * 6.2831853f / 32;
      const auto radius = radii[i % radii.size()];
      const float px = x + radius * std::cos(angle), py = y + radius * std::sin(angle);
      if (i == 0) g.PathMoveTo(px, py);
      else g.PathLineTo(px, py);
    }
    g.PathClose();
    g.PathStroke(ink, 1.45f);
    g.DrawCircle(ink, x, y, 3.3f, nullptr, 1.45f);
  }
};

class GraphSizeButton final : public IControl {
public:
  explicit GraphSizeButton(IActionFunction action) : IControl(IRECT()) {
    SetActionFunction(action);
  }

  void SetExpanded(bool value) {
    expanded = value;
    SetAccessibleLabel(value ? "Exit full screen graph" : "Full screen graph");
  }

  void OnMouseDown(float, float, const IMouseMod&) override { GetActionFunction()(this); }

  void Draw(IGraphics& g) override {
    for (int dx : {-1, 1}) for (int dy : {-1, 1}) {
      const float x = mRECT.MW() + dx * (expanded ? 3 : 9);
      const float y = mRECT.MH() + dy * (expanded ? 3 : 9);
      const float arm = expanded ? 7 : -7;
      g.DrawLine(ink, x, y, x + dx * arm, y, nullptr, 1.8f);
      g.DrawLine(ink, x, y, x, y + dy * arm, nullptr, 1.8f);
    }
  }

private:
  bool expanded = false;
};

class PresetNameButton final : public IControl {
public:
  explicit PresetNameButton(IActionFunction action) : IControl(IRECT()) {
    SetActionFunction(action);
    SetAccessibleRole(EAccessibleRole::Button);
    SetAccessibleLabel(name.c_str());
  }

  void SetName(const std::string& next) {
    if (next == name) return;
    name = next;
    SetAccessibleLabel(name.c_str());
    SetDirty(false);
  }

  void Place(const IRECT& bounds, float size) {
    titleSize = size;
    Position(*this, bounds);
  }

  void OnMouseDown(float, float, const IMouseMod&) override { GetActionFunction()(this); }

  void Draw(IGraphics& g) override {
    const auto labelBounds = mRECT.GetReducedFromRight(16);
    auto text = PanelText(titleSize, ink);
    auto measured = labelBounds;
    const float width = g.MeasureText(text, name.c_str(), measured);
    if (width > labelBounds.W()) text = text.WithSize(titleSize * labelBounds.W() / width);
    g.DrawText(text, name.c_str(), labelBounds);
    Chevron(g, labelBounds.L + std::min(width, labelBounds.W()) + 9, labelBounds.MH(), ink);
  }

private:
  std::string name = "Soft Focus";
  float titleSize = 34.f;
};

// Tap toggles Chord Memory or cancels learning. Press and hold learns a new chord.
class ChordButton final : public IControl {
public:
  using Clock = std::chrono::steady_clock;

  ChordButton(std::function<void()> tap, std::function<void()> hold)
  : IControl(IRECT()), onTap(std::move(tap)), onHold(std::move(hold)) {
    SetAccessibleRole(EAccessibleRole::Button);
  }

  void OnMouseDown(float, float, const IMouseMod&) override {
    pressed = true;
    pressedAt = Clock::now();
  }

  void OnMouseUp(float x, float y, const IMouseMod&) override {
    if (pressed && mRECT.Contains(x, y)) onTap();
    pressed = false;
  }

  void OnTouchCancelled(float, float, const IMouseMod&) override { pressed = false; }

  // Called on display ticks. While learning, any press remains a tap that cancels.
  void Tick() {
    if (!pressed || chord.learning || Clock::now() - pressedAt < std::chrono::milliseconds(500)) return;
    pressed = false;
    onHold();
  }

  void SetChord(const juno::ChordMemory& next) {
    chord = next;
    names = juno::chordNames(chord, false);
    constexpr const char* states[]{"empty, tap to learn", "off", "on", "learning, tap to cancel"};
    auto label = std::string("Chord Memory ") + states[chord.state()];
    if (chord.count) label += ", " + juno::chordNames(chord, true);
    SetAccessibleLabel(label.c_str());
    SetDirty(false);
  }

  void Draw(IGraphics& g) override {
    const bool named = chord.count && !chord.learning;
    const char* label = chord.learning ? "Learning" : chord.state() == juno::ChordMemory::On ? "●  Chord" : "○  Chord";
    g.DrawText(IText(12.f, chord.learning ? accent : ink, "Inter-Bold"), label,
               named ? mRECT.GetReducedFromBottom(13) : mRECT);
    if (!named) return;
    const auto row = mRECT.GetFromBottom(15).GetHPadded(-2);
    IText text(10.f, quiet, "DM-Mono");
    auto measured = row;
    const float width = g.MeasureText(text, names.c_str(), measured);
    if (width > row.W()) text = text.WithSize(10.f * row.W() / width);
    g.DrawText(text, names.c_str(), row);
  }

private:
  std::function<void()> onTap, onHold;
  juno::ChordMemory chord;
  std::string names;
  Clock::time_point pressedAt{};
  bool pressed = false;
};

// Plays the saved sound while held. Shown only when the sound has edits.
class CompareButton final : public IControl {
public:
  explicit CompareButton(std::function<void(bool)> change) : IControl(IRECT()), onChange(std::move(change)) {
    SetAccessibleRole(EAccessibleRole::Button);
    SetAccessibleLabel("Compare, hold to hear the saved sound");
  }

  void OnMouseDown(float, float, const IMouseMod&) override { Set(true); }
  void OnMouseUp(float, float, const IMouseMod&) override { Set(false); }
  void OnTouchCancelled(float, float, const IMouseMod&) override { Set(false); }

  void Hide(bool hidden) override {
    if (hidden) Set(false);
    IControl::Hide(hidden);
  }

  void Draw(IGraphics& g) override {
    const auto button = mRECT.GetFromTop(24).GetPadded(-1);
    if (pressed) g.FillRoundRect(accent, button, 4);
    else g.DrawRoundRect(line, button, 4);
    g.DrawText(IText(12.f, pressed ? paper : ink, "Inter-Bold"), pressed ? "Saved sound" : "Compare", button);
  }

private:
  void Set(bool on) {
    if (pressed == on) return;
    pressed = on;
    onChange(on);
    SetDirty(false);
  }

  std::function<void(bool)> onChange;
  bool pressed = false;
};

class Editor final : public IControl {
public:
  explicit Editor(IGraphics& graphics)
  : IControl(IRECT(), {juno::sawWave, juno::pwmRate, juno::chorus, juno::pulseWave}), ui(graphics) { SetIgnoreMouse(true); }

  void Init() {
    brand = MakeLabel(PLUG_NAME, 17.f);
    programCode = Add(new ITextControl(IRECT(), "PRESET",
      IText(11.f, quiet, "DM-Mono").WithAlign(EAlign::Near)));
    presetName = Add(new PresetNameButton([this](IControl*) { OpenSoftFocusPresets(&ui); }));
    compareButton = Add(new CompareButton([this](bool on) { Plugin().SetComparing(on); }));
    octaveTitle = MakeLabel("Octave", 12.f);
    octaveValue = Add(new ITextControl(IRECT(), "0", IText(14.f, ink, "DM-Mono")));
    const auto trim = style.WithDrawFrame(false).WithShowValue(false).WithColor(kFG, paper)
      .WithLabelText(IText(15.f, ink, "Inter-Bold"));
    octaveDown = Add(new IVButtonControl(IRECT(), [this](IControl*) { ShiftOctave(-1); }, "−", trim));
    octaveUp = Add(new IVButtonControl(IRECT(), [this](IControl*) { ShiftOctave(1); }, "+", trim));
    octaveDown->SetAccessibleLabel("Octave down");
    octaveUp->SetAccessibleLabel("Octave up");
    holdButton = Add(new IVButtonControl(IRECT(), [this](IControl*) {
      if (Plugin().CurrentChord().learning) return;
      keys->SetHold(!keys->IsHold());
      UpdateKeyboardLabels();
    }, "○  Hold", trim.WithLabelText(IText(12.f, ink, "Inter-Bold"))));
    holdButton->SetAccessibleLabel("Hold off");
    chordButton = Add(new ChordButton([this] { Plugin().TapChord(); ChordEdited(); },
                                      [this] { Plugin().LearnChord(); ChordEdited(); }));
    chordButton->SetChord(Plugin().CurrentChord());
    graphSize = Add(new GraphSizeButton([this](IControl*) {
      graphExpanded = !graphExpanded;
      if (graphExpanded) keys->ReleaseTouches();
      Layout();
    }));
    monitorTabs = Add(new PageTabs([this](IControl* control) {
      auto& monitor = static_cast<AlphaJuno*>(GetDelegate())->monitor;
      envelope->EnableEditing(true);
      monitor.select(int(std::lround(control->GetValue() * 2)));
      envelope->SetDirty(false);
    }, {"Envelope", "Filter", "Scope"}));
    monitorTabs->SetSegmented(true);
    monitorTabs->SetAccessibleLabel("Live PLAY graph");
    portraitReset = Add(new ResetButton([this](IControl*) { ResetOffsets(); }));
    zeroHint = Add(new ITextControl(IRECT(), "0 = preset", IText(12.f, quiet, "Inter-Regular")));
    if (IsStandaloneApp()) {
      settingsButton = Add(new SettingsButton([this](IControl*) {
        keys->ReleaseAll();
        OpenStandaloneSettings(&ui);
      }));
    }
    heading = MakeLabel("", 20.f);
    tabs = Add(new PageTabs([this](IControl* control) {
      static_cast<AlphaJuno*>(GetDelegate())->editorPage =
        int(std::lround(control->GetValue() * (AlphaJuno::editorPageCount - 1)));
      openPicker = -1;
      Layout();
    }, {"PLAY", "OSC", "FILTER", "AMP/FX", "ENV"}));
    const auto chooseMode = [this](int next) {
      keys->ReleaseAll();
      mode = next;
      openPicker = -1;
      Layout();
    };
    keyboardMode = Add(new PageTabs([chooseMode](IControl* control) {
      chooseMode(int(std::lround(control->GetValue() * 2)));
    }, {"Editor", "Split", "Keys"}));
    keyboardToggle = Add(new KeyboardToggleButton([this, chooseMode](IControl*) {
      chooseMode(mode == 0 ? 1 : 0);
    }));

    AddFields(playFaders, false); AddFields(oscMenus, true); AddFields(oscFaders, false);
    controls[juno::glide] = Add(new Fader(juno::glide, "Portamento Time"));
    controls[juno::portamento] = Add(new PortamentoButton());
    controls[juno::modulationSensitivity] = Add(new Fader(juno::modulationSensitivity, "Modulation Sensitivity"));
    AddFields(filterMenus, true); AddFields(filterFaders, false); AddFields(ampMenus, true);
    AddFields(ampFaders, false); AddFields(envFaders, false);
    for (const auto& field : envFaders) {
      controls[field.id]->SetActionFunction([this](IControl* active) {
        for (const auto& item : envFaders)
          static_cast<Fader*>(controls[item.id])->SetSelected(controls[item.id] == active);
      });
    }

    reset = Add(new IVButtonControl(IRECT(), [this](IControl*) { ResetOffsets(); }, "Zero", style.WithShowValue(false)));
    envelope = Add(new Preview(PreviewKind::Envelope, {}));
    for (const auto id : juno::envelopeTimeParameters)
      static_cast<Fader*>(controls[id])->SetTimeEdit([this, id](bool editing) {
        envelope->SetFaderTimeEdit(id, editing);
      });
    filter = Add(new Preview(PreviewKind::Filter, {}));
    chorus = Add(new Preview(PreviewKind::Chorus, {10, 34}));
    keys = Add(new Keys());
    InitPortraitControls();
    UpdateAvailability();
    Layout();
    ui.SetDisplayTickFunc([this] {
      auto& monitor = static_cast<AlphaJuno*>(GetDelegate())->monitor;
      ++ticks;
      chordButton->Tick();
      // Check the title even when OSC and AMP/FX have no live monitor.
      if (ticks % 12 == 0) OnGUIIdle();
      if (!portrait && TickSoftFocusMonitor(&ui, ticks)) return;
      const bool filterPage = !filter->IsHidden();
      if (!filterPage && envelope->IsHidden()) return;
      const auto source = filterPage ? juno::PlayMonitor::Filter :
                          monitorTabs->IsHidden() ? juno::PlayMonitor::Env : monitor.mode;
      if (ticks % 2 && source != juno::PlayMonitor::Env) return;
      if (monitor.update(source)) (filterPage ? filter : envelope)->SetDirty(false);
    });
  }

  void Draw(IGraphics& g) override {
    if (!portrait) return;
    for (const auto& rect : rules)
      if (rect.W() > 0 || rect.H() > 0) g.DrawLine(line, rect.L, rect.T, rect.R, rect.B);
  }

  void OnGUIIdle() override {
    UpdateChord();
    UpdateCompare();
    const auto preset = static_cast<AlphaJuno*>(GetDelegate())->CurrentPresetSession();
    presetName->SetName(preset.name);
    const auto code = preset.id == presetCodeId ? presetCode :
      preset.id == "factory.soft-focus" ? "A01" : "";
    const auto caption = code.empty() ? std::string("PRESET") : "PRESET " + code;
    if (caption != programCode->GetStr()) programCode->SetStr(caption.c_str());
  }

  void UpdatePresetCode(const std::string& id, const std::string& code) {
    if (id != static_cast<AlphaJuno*>(GetDelegate())->CurrentPresetSession().id) return;
    presetCodeId = id;
    presetCode = code;
    OnGUIIdle();
  }

  void SetValueFromDelegate(double value, int index) override {
    IControl::SetValueFromDelegate(value, index);
    if (keys) UpdateAvailability();
  }

  void Layout() {
    OnGUIIdle();
    const auto page = static_cast<AlphaJuno*>(GetDelegate())->editorPage;
    tabs->SetValue(double(page) / (AlphaJuno::editorPageCount - 1));
    ui.GetControl(0)->SetTargetAndDrawRECTs(ui.GetBounds());
    const float width = ui.Width(), height = ui.Height();
    SetTargetAndDrawRECTs(ui.GetBounds());
    portrait = width >= 320 && width <= 540 && height >= 620 && height > width * 1.3f;
    const bool upright = height > width;
    if (upright && mode == 2) mode = 1;
    keyboardMode->SetValue(mode / 2.);
    keyboardToggle->SetKeyboardVisible(mode == 1);
    keyboardMode->Hide(true);
    keyboardToggle->Hide(true);
    oscGroups->Hide(true);
    for (auto& picker : pickers) {
      if (picker.button) picker.button->Hide(true);
      for (auto* choice : picker.choices) choice->Hide(true);
    }
    portraitHPF->Hide(true);
    chorusSwitch->Hide(true);
    chorusHeading->Hide(true);
    for (auto* item : oscSections) item->Hide(true);
    pickerDone->Hide(true);
    pickerHint->Hide(true);
    // Settings such as Master Tune have no control here.
    for (auto* item : controls) if (item) item->Hide(true);
    for (auto* item : std::initializer_list<IControl*>{
           brand, programCode, presetName, heading, reset, portraitReset, zeroHint,
           envelope, filter, chorus, octaveTitle, octaveDown, octaveUp, octaveValue, holdButton,
           graphSize, monitorTabs}) item->Hide(true);
    if (settingsButton) settingsButton->Hide(true);
    chordButton->Hide(true);
    compareAllowed = false;
    compareButton->Hide(true);
    envelope->EnableEditing(portrait);
    filter->EnableEditing(portrait);
    if (!portrait) graphExpanded = false;
    graphSize->SetExpanded(graphExpanded);
    if (portrait) {
      LayoutPortrait(IRECT(20, 51, width - 20, height - 34), page);
      ui.SetAllControlsDirty();
      return;
    }
    openPicker = -1;
    keys->SetOctaves(2);
    envelope->SetPlay(false);
    const bool wide = width >= 620;
    const float inset = wide ? std::clamp(width * .072f, 44.f, 64.f) : 12.f;
    const float top = height >= 600 ? 48.f : 6.f;
    const float bottom = height >= 600 ? 29.f : wide ? 19.f : 8.f;
    const auto canvas = IRECT(inset, top, width - inset, std::max(top + 105, height - bottom));
    const auto header = canvas.GetFromTop(43);
    const auto controlsHeader = settingsButton ? header.GetReducedFromRight(44) : header;
    if (settingsButton) Position(*settingsButton, header.GetFromRight(44));
    if (wide) {
      const float titleWidth = controlsHeader.W() * .21f, modeWidth = controlsHeader.W() * .28f;
      presetName->Place(controlsHeader.GetFromLeft(titleWidth), 19.f);
      if (upright) Position(*keyboardToggle, controlsHeader.GetFromRight(44));
      else Position(*keyboardMode, controlsHeader.GetFromRight(modeWidth).GetVPadded(-3));
      const auto pageRow = controlsHeader.GetReducedFromLeft(titleWidth + 5).GetReducedFromRight(modeWidth + 12);
      Position(*tabs, pageRow.GetVPadded(-3));
    } else {
      presetName->Place(controlsHeader.GetFromLeft(controlsHeader.W() * .48f), 19.f);
      if (upright) Position(*keyboardToggle, controlsHeader.GetFromRight(44));
      else Position(*keyboardMode, controlsHeader.GetFromRight(controlsHeader.W() * .50f).GetVPadded(-3));
      Position(*tabs, canvas.GetReducedFromTop(44).GetFromTop(35));
    }
    tabs->SetDisabled(mode == 2);

    const auto workspace = canvas.GetReducedFromTop(wide ? 51 : 87);
    const bool split = mode == 1 && workspace.H() >= (wide ? 188 : 255);
    const float keyHeight = mode == 2 ? workspace.H() : height >= 600
      ? std::min(240.f, height * .27f) : std::clamp(workspace.H() * .40f, 62.f, 145.f);
    const auto keyBounds = workspace.GetFromBottom(keyHeight);
    if (keys->GetRECT() != keyBounds) keys->ReleaseAll();
    if (!split && mode != 2) keys->Hide(true);
    else Position(*keys, keyBounds);
    if (mode == 2) { ui.SetAllControlsDirty(); return; }

    auto area = split ? workspace.GetReducedFromBottom(keyHeight + 8) : workspace;
    if (area.H() < 70) area.B = area.T + 70;
    constexpr const char* headings[]{"Tone Modify", "Oscillator / LFO", "Filter", "Amplifier / Chorus", "Envelope"};
    heading->SetStr(headings[page]);
    Position(*heading, area.GetFromTop(24));
    if (page == 0) {
      const auto row = area.GetFromTop(25);
      Position(*reset, (wide ? row.GetFromLeft(row.W() * .66f) : row).GetFromRight(64));
    }
    area = area.GetReducedFromTop(27);
    if (page == 0) {
      LayoutPerformance(area.GetFromTop(30));
      area = area.GetReducedFromTop(30);
    }

    switch (page) {
      case 0: FadersAndPreview(playFaders, area, envelope, wide, true); break;
      case 1: {
        if (wide) {
          const auto rows = area.GetReducedFromTop(37);
          const float modesWidth = std::min(140.f, area.W() * .19f);
          PlaceFields(oscMenus, rows.GetFromLeft(modesWidth), 1, false, 0, 3);
          PlaceFields(oscMenus, area.GetFromTop(38).GetFromLeft(std::min(430.f, area.W())), 3, false, 3, 3);
          PlaceFields(oscFaders, rows.GetReducedFromLeft(modesWidth + 8), 9, true);
        } else {
          const float menuHeight = std::clamp(area.H() * .35f, 46.f, 98.f);
          PlaceFields(oscMenus, area.GetFromTop(menuHeight), 3, false);
          PlaceFields(oscFaders, area.GetReducedFromTop(menuHeight + 5), 3, false);
        }
        break;
      }
      case 2: {
        PlaceFields(filterMenus, area.GetFromTop(42).GetFromLeft(std::min(360.f, area.W())), 2, false);
        FadersAndPreview(filterFaders, area.GetReducedFromTop(47), filter, wide);
        break;
      }
      case 3: {
        PlaceFields(ampMenus, area.GetFromTop(42).GetFromLeft(std::min(360.f, area.W())), 2, false);
        FadersAndPreview(ampFaders, area.GetReducedFromTop(47), chorus, wide);
        break;
      }
      case 4: FadersAndPreview(envFaders, area, envelope, wide); break;
    }
    ui.SetAllControlsDirty();
  }

private:
  void LayoutPerformance(const IRECT& row) {
    Position(*controls[juno::portamento], row.GetFromLeft(52));
    const auto sliders = row.GetReducedFromLeft(64);
    static_cast<Fader*>(controls[juno::glide])->Place(sliders.SubRectHorizontal(2, 0).GetHPadded(-4), false);
    static_cast<Fader*>(controls[juno::modulationSensitivity])->Place(sliders.SubRectHorizontal(2, 1).GetHPadded(-4), false);
  }

  ITextControl* MakeLabel(const char* text, float size) {
    return Add(new ITextControl(IRECT(), text, IText(size, ink, "Inter-Bold").WithAlign(EAlign::Near)));
  }

  void ResetOffsets() {
    for (const auto& field : playFaders) static_cast<Fader*>(controls[field.id])->Zero();
  }

  void ShiftOctave(int delta) {
    keys->SetOctave(keys->Octave() + delta);
    UpdateKeyboardLabels();
  }

  AlphaJuno& Plugin() { return *static_cast<AlphaJuno*>(GetDelegate()); }

  void ChordEdited() {
    if (Plugin().CurrentChord().learning) {
      keys->SetHold(false);
      UpdateKeyboardLabels();
    }
    UpdateChord();
  }

  void UpdateChord() {
    const auto chord = Plugin().CurrentChord();
    if (chord.pack() == shownChord) return;
    shownChord = chord.pack();
    chordButton->SetChord(chord);
    holdButton->SetDisabled(chord.learning);
  }

  // The button leaves with the last edit, unless a finger is still on it.
  void UpdateCompare() {
    const bool show = compareAllowed && (Plugin().HasEdits() || Plugin().IsComparing());
    if (compareButton->IsHidden() == show) compareButton->Hide(!show);
  }

  void UpdateKeyboardLabels() {
    char value[5];
    const int octave = keys->Octave();
    std::snprintf(value, sizeof value, octave > 0 ? "+%d" : "%d", octave);
    octaveValue->SetStr(value);
    holdButton->SetLabelStr(keys->IsHold() ? "●  Hold" : "○  Hold");
    holdButton->SetAccessibleLabel(keys->IsHold() ? "Hold on" : "Hold off");
  }

  void InitPortraitControls() {
    oscGroups = Add(new PageTabs([this](IControl*) { Layout(); }, {"Mix & PWM", "Pitch & LFO"}));
    oscGroups->SetSegmented(true);
    const auto addPicker = [this](int id, const char* label, const char* name, const char* hint) {
      auto& picker = pickers[id];
      picker.name = name;
      picker.hint = hint;
      picker.button = Add(new PickerTile(id, label, [this, id](IControl*) {
        openPicker = id;
        Layout();
      }));
      picker.button->SetAccessibleLabel(name);
      const auto* param = GetDelegate()->GetParam(id);
      for (int i = 0; i <= juno::parameters[id].maximum; ++i) {
        auto* choice = Add(new PickerTile(id, i, param->GetDisplayText(i)));
        choice->SetActionFunction([this](IControl*) { ClosePicker(); });
        picker.choices.push_back(choice);
      }
    };
    addPicker(juno::pulseWave, "Pulse", "Pulse waveform", "03 enables PW/PWM");
    addPicker(juno::sawWave, "Saw", "Saw waveform", "03 enables PW/PWM");
    addPicker(juno::subWave, "Sub", "Sub waveform", "Octaves below");
    addPicker(juno::dcoRange, "Range", "Oscillator range", "Footage");
    addPicker(juno::bendRange, "Bend", "Bender range", "Semitones");
    addPicker(juno::dcoEnvelopeMode, "Env", "Oscillator envelope", "Pitch");
    addPicker(juno::vcfEnvelopeMode, "Env", "Filter envelope", "Cutoff");
    addPicker(juno::vcaEnvelopeMode, "Mode", "Amplifier mode", "Level");
    portraitHPF = Add(new Fader(juno::hpf, "HPF"));
    chorusSwitch = Add(new ChorusSwitch());
    chorusHeading = MakeLabel("Chorus", 20.f);
    constexpr const char* sections[]{"Mix", "PW/PWM", "Pitch", "LFO"};
    for (size_t i = 0; i < oscSections.size(); ++i) oscSections[i] = MakeLabel(sections[i], 14.f);
    pickerDone = Add(new PickerClose([this](IControl*) { ClosePicker(); }));
    pickerHint = Add(new ITextControl(IRECT(), "", PanelText(12, quiet, EAlign::Far, "Inter-Regular")));
  }

  void ClosePicker() {
    openPicker = -1;
    Layout();
  }

  void LayoutPicker(const IRECT& body) {
    const auto& picker = pickers[openPicker];
    heading->SetStr(picker.name);
    const auto header = body.GetFromTop(46);
    Position(*heading, header.GetReducedFromRight(44));
    Position(*pickerDone, header.GetFromRight(44));
    if (body.W() >= 345 || openPicker == juno::bendRange) {
      pickerHint->SetStr(picker.hint);
      Position(*pickerHint, header.GetReducedFromLeft(158).GetReducedFromRight(44));
    }
    const auto cards = body.GetReducedFromTop(46).GetFromTop(std::min(394.f, body.H() - 52));
    const int count = int(picker.choices.size());
    const int columns = openPicker == juno::bendRange ? 4 : 2;
    const int rows = (count + columns - 1) / columns;
    for (int i = 0; i < count; ++i) {
      auto cell = cards.SubRectVertical(rows, i / columns).SubRectHorizontal(columns, i % columns);
      if (count % columns == 1 && i == count - 1) cell = cell.GetTranslated((cards.W() - cell.W()) / 2, 0);
      Position(*picker.choices[i], cell.GetPadded(-4));
    }
  }

  void LayoutPortraitOscillator(const IRECT& body) {
    const float scale = std::clamp((body.H() - 126) / 196, .59f, 1.f);
    const float headerHeight = 40 * scale;
    const auto header = body.GetFromTop(headerHeight);
    heading->SetStr("Oscillator");
    Position(*heading, header.GetFromLeft(104));
    const auto menus = header.GetReducedFromLeft(105);
    Position(*pickers[juno::dcoRange].button, menus.SubRectHorizontal(2, 0));
    Position(*pickers[juno::bendRange].button, menus.SubRectHorizontal(2, 1));
    rules[2] = IRECT(body.L, header.B, body.R, header.B);

    const auto tiles = body.GetReducedFromTop(headerHeight + 10 * scale).GetFromTop(63 * scale);
    for (int i = 0; i < 3; ++i)
      Position(*pickers[juno::pulseWave + i].button, tiles.SubRectHorizontal(3, i).GetHPadded(-3));
    const auto groups = body.GetReducedFromTop(tiles.B - body.T + 10 * scale).GetFromTop(40 * scale);
    Position(*oscGroups, groups);

    const bool pitch = oscGroups->GetValue() > .5;
    const float divider = body.L + body.W() * (pitch ? .58f : .5f);
    const auto panel = body.GetReducedFromTop(groups.B - body.T + 4 * scale);
    const auto left = panel.GetFromLeft(divider - panel.L - 9);
    const auto right = panel.GetFromRight(panel.R - divider - 9);
    const float sectionHeight = 32 * scale;
    const auto leftTitle = left.GetFromTop(sectionHeight);
    const auto rightTitle = right.GetFromTop(sectionHeight);
    Position(*oscSections[pitch ? 2 : 0], leftTitle.GetFromLeft(60));
    Position(*oscSections[pitch ? 3 : 1], rightTitle);
    rules[3] = IRECT(left.L, leftTitle.B, left.R, leftTitle.B);
    rules[4] = IRECT(right.L, rightTitle.B, right.R, rightTitle.B);
    rules[5] = IRECT(divider, panel.T + 5, divider, panel.B - 10);

    const auto place = [this, sectionHeight](int id, const char* label, const IRECT& area, int count, int index) {
      const auto slot = area.GetReducedFromTop(sectionHeight + 5).SubRectHorizontal(count, index);
      static_cast<Fader*>(controls[id])->PlacePortrait(slot, label);
    };
    if (pitch) {
      Position(*pickers[juno::dcoEnvelopeMode].button, leftTitle.GetReducedFromLeft(40));
      place(juno::dcoLfoDepth, "LFO", left, 3, 0);
      place(juno::dcoEnvelopeDepth, "Env", left, 3, 1);
      place(juno::dcoAftertouch, "Touch", left, 3, 2);
      place(juno::lfoRate, "Rate", right, 2, 0);
      place(juno::lfoDelay, "Delay", right, 2, 1);
    } else {
      place(juno::subLevel, "Sub level", left, 2, 0);
      place(juno::noiseLevel, "Noise", left, 2, 1);
      place(juno::pulseWidth, GetParam(1)->Int() ? "Depth" : "Width", right, 2, 0);
      place(juno::pwmRate, "Rate", right, 2, 1);
    }
  }

  void LayoutMonitorHeader(const IRECT& row) {
    monitorTabs->SetValue(static_cast<AlphaJuno*>(GetDelegate())->monitor.mode / 2.);
    Position(*monitorTabs, row.GetReducedFromRight(46).GetVPadded(-3));
    Position(*graphSize, row.GetFromRight(44));
  }

  void LayoutPortrait(const IRECT& canvas, int page) {
    rules.fill(IRECT());
    const float width = canvas.W();
    envelope->SetPlay(page == 0);

    if (graphExpanded) {
      keys->Hide(true);
      tabs->Hide(true);
      const auto row = canvas.GetFromTop(44);
      if (page == 0) LayoutMonitorHeader(row);
      else {
        heading->SetStr(page == 2 ? "Filter" : page == 3 ? "Chorus" : "Envelope");
        Position(*heading, row.GetReducedFromRight(44));
        Position(*graphSize, row.GetFromRight(44));
        rules[0] = IRECT(row.L, row.B, row.R, row.B);
      }
      auto* graph = page == 2 ? filter : page == 3 ? chorus : envelope;
      Position(*graph, canvas.GetReducedFromTop(56));
      return;
    }
    const auto brandRow = canvas.GetFromTop(43);
    const auto brandArea = brandRow.GetFromLeft(width * .48f);
    Position(*brand, brandArea);
    const auto right = settingsButton ? brandRow.GetReducedFromRight(44) : brandRow;
    Position(*keyboardToggle, right.GetFromRight(46));
    if (settingsButton) Position(*settingsButton, brandRow.GetFromRight(44));
    rules[0] = IRECT(canvas.L, brandRow.B, canvas.R, brandRow.B);
    const auto presetRow = canvas.GetReducedFromTop(45).GetFromTop(57);
    Position(*programCode, presetRow.GetFromTop(22));
    presetName->Place(presetRow.GetReducedFromTop(19), 34.f);
    // The touch area reaches a little into the name's row.
    compareButton->SetTargetAndDrawRECTs(presetRow.GetFromTop(30).GetFromRight(98));
    compareAllowed = true;
    UpdateCompare();
    Position(*tabs, canvas.GetReducedFromTop(103).GetFromTop(39));
    tabs->SetDisabled(false);

    auto body = canvas.GetReducedFromTop(151);
    if (mode == 1 && body.H() < 432) body.T -= 6;
    keys->SetOctaves(1);
    const bool keyboardVisible = mode == 1;
    if (keyboardVisible) {
      const float height = std::min(std::clamp(width * .36f, 95.f, 150.f), body.H() - 307);
      const auto keyBounds = canvas.GetFromBottom(height);
      if (keys->GetRECT() != keyBounds) keys->ReleaseAll();
      Position(*keys, keyBounds);
      const auto octaveRow = canvas.GetReducedFromBottom(height + 7).GetFromBottom(38);
      rules[1] = IRECT(canvas.L, octaveRow.T - 4, canvas.R, octaveRow.T - 4);
      const float spacing = std::min(1.f, (octaveRow.W() - 158) / 178);
      Position(*octaveTitle, octaveRow.GetFromLeft(60 * spacing));
      Position(*octaveDown, octaveRow.GetReducedFromLeft(60 * spacing).GetFromLeft(40 * spacing));
      Position(*octaveValue, octaveRow.GetReducedFromLeft(100 * spacing).GetFromLeft(38 * spacing));
      Position(*octaveUp, octaveRow.GetReducedFromLeft(138 * spacing).GetFromLeft(40 * spacing));
      Position(*holdButton, octaveRow.GetFromRight(70));
      Position(*chordButton, octaveRow.GetReducedFromRight(70).GetFromRight(88));
      body.B = octaveRow.T - 11;
    } else {
      keys->ReleaseAll();
      keys->Hide(true);
    }
    if (openPicker >= 0) {
      LayoutPicker(body);
      return;
    }
    if (page == 1) {
      LayoutPortraitOscillator(body);
      return;
    }

    constexpr const char* headings[]{"Tone Modify", "Oscillator", "Filter", "Amplifier", "Envelope"};
    heading->SetStr(headings[page]);
    const auto headingRow = body.GetFromTop(36);
    Position(*heading, headingRow.GetFromLeft(width * .68f));
    auto area = body.GetReducedFromTop(42);
    switch (page) {
      case 0: {
        Position(*portraitReset, headingRow.GetFromRight(38));
        Position(*zeroHint, headingRow.GetReducedFromRight(41).GetFromRight(76));
        LayoutPerformance(area.GetFromTop(38));
        area = area.GetReducedFromTop(38);
        const float previewHeight = std::clamp(area.H() * .39f, 92.f, 208.f);
        const auto peek = area.GetFromBottom(previewHeight);
        LayoutMonitorHeader(peek.GetFromTop(44));
        Position(*envelope, peek.GetReducedFromTop(45));
        const auto bank = area.GetReducedFromBottom(previewHeight + 7);
        for (int i = 0; i < int(std::size(playFaders)); ++i) {
          auto* fader = static_cast<Fader*>(controls[playFaders[i].id]);
          const auto slot = bank.SubRectHorizontal(std::size(playFaders), i).GetPadded(-2);
          fader->Place(slot, bank.H() >= 125, bank.H() >= 125);
        }
        break;
      }
      case 2: {
        Position(*graphSize, headingRow.GetReducedFromLeft(58).GetFromLeft(44).GetVPadded(4));
        Position(*pickers[juno::vcfEnvelopeMode].button, headingRow.GetReducedFromLeft(104));
        rules[2] = IRECT(area.L, area.T, area.R, area.T);
        const float previewHeight = std::min(170.f, area.H() * .4f);
        Position(*filter, area.GetReducedFromTop(8).GetFromTop(previewHeight));
        const auto bank = area.GetReducedFromTop(previewHeight + 16);
        portraitHPF->PlacePortrait(bank.SubRectHorizontal(7, 0), "HPF");
        constexpr const char* labels[]{"Cutoff", "Res", "Env", "LFO", "Key", "Touch"};
        for (int i = 0; i < 6; ++i)
          static_cast<Fader*>(controls[filterFaders[i].id])->PlacePortrait(bank.SubRectHorizontal(7, i + 1), labels[i]);
        break;
      }
      case 3: {
        Position(*pickers[juno::vcaEnvelopeMode].button, headingRow.GetReducedFromLeft(106));
        rules[2] = IRECT(area.L, area.T, area.R, area.T);
        const float ampHeight = (area.H() - 44) * .5f;
        const auto amp = area.GetFromTop(ampHeight);
        static_cast<Fader*>(controls[juno::vcaLevel])->PlacePortrait(amp.SubRectHorizontal(2, 0), "Level");
        static_cast<Fader*>(controls[juno::vcaAftertouch])->PlacePortrait(amp.SubRectHorizontal(2, 1), "Aftertouch");
        const auto row = area.GetReducedFromTop(ampHeight).GetFromTop(44);
        Position(*chorusHeading, row.GetFromLeft(80));
        Position(*graphSize, row.GetReducedFromLeft(80).GetFromLeft(44));
        Position(*chorusSwitch, row.GetFromRight(95));
        rules[3] = IRECT(row.L, row.B, row.R, row.B);
        const auto fx = area.GetReducedFromTop(ampHeight + 44);
        Position(*chorus, fx.GetReducedFromRight(88).GetVPadded(-14));
        static_cast<Fader*>(controls[juno::chorusRate])->PlacePortrait(fx.GetFromRight(80), "Rate");
        break;
      }
      case 4: {
        Position(*graphSize, headingRow.GetFromRight(44).GetVPadded(4));
        const float previewHeight = std::clamp(area.H() * .38f, 51.f, 155.f);
        Position(*envelope, area.GetFromTop(previewHeight));
        const auto bank = area.GetReducedFromTop(previewHeight + 8);
        for (int i = 0; i < int(std::size(envFaders)); ++i) {
          const auto slot = bank.SubRectVertical(2, i / 4).SubRectHorizontal(4, i % 4);
          const auto& field = envFaders[i];
          static_cast<Fader*>(controls[field.id])->PlacePortrait(slot, field.name);
        }
        break;
      }
    }
  }

  void UpdateAvailability() {
    const bool pwm = GetParam(0)->Int() == 3 || GetParam(3)->Int() == 3;
    auto* width = static_cast<Fader*>(controls[juno::pulseWidth]);
    width->SetDisabled(!pwm);
    width->SetLabelStr(GetParam(1)->Int() ? "PWM Depth" : "Pulse Width");
    width->SetPortraitLabel(GetParam(1)->Int() ? "Depth" : "Width");
    width->OnResize();
    controls[juno::pwmRate]->SetDisabled(!pwm);
    controls[juno::chorusRate]->SetDisabled(GetParam(2)->Int() == 0);
  }

  template <class T> T* Add(T* control) {
    ui.AttachControl(control);
    return control;
  }

  template <size_t N> void AddFields(const Field (&fields)[N], bool menu) {
    for (const auto& field : fields) {
      controls[field.id] = menu ? static_cast<IControl*>(Add(new IVMenuButtonControl(IRECT(), field.id, field.name, style)))
                                : static_cast<IControl*>(Add(new Fader(field.id, field.name)));
    }
  }

  template <size_t N> void PlaceFields(const Field (&fields)[N], const IRECT& bounds, int columns, bool tall, size_t first = 0, size_t count = N) {
    const int rows = (int(count) + columns - 1) / columns;
    for (int i = 0; i < int(count); ++i) {
      const auto rect = bounds.SubRectVertical(rows, i / columns).SubRectHorizontal(columns, i % columns).GetPadded(-3.f);
      auto& control = *controls[fields[first + i].id];
      if (auto* fader = dynamic_cast<Fader*>(&control)) fader->Place(rect, tall);
      else Position(control, rect);
    }
  }

  template <size_t N> void FadersAndPreview(const Field (&fields)[N], const IRECT& bounds, Preview* preview, bool wide, bool previewOnRight = false) {
    if (wide && bounds.H() >= 85) {
      const float graphWidth = bounds.W() * .34f;
      const auto graph = previewOnRight ? bounds.GetFromRight(graphWidth) : bounds.GetFromLeft(graphWidth);
      const auto bank = previewOnRight ? bounds.GetReducedFromRight(graphWidth + 6)
                                       : bounds.GetReducedFromLeft(graphWidth + 6);
      Position(*preview, graph.GetPadded(-3));
      PlaceFields(fields, bank, N, true);
    } else {
      const float graphHeight = bounds.H() >= 175 ? std::min(135.f, bounds.H() * .34f) : 0;
      if (graphHeight) Position(*preview, bounds.GetFromTop(graphHeight).GetPadded(-3));
      PlaceFields(fields, bounds.GetReducedFromTop(graphHeight), N <= 4 ? 2 : 3, false);
    }
  }

  IGraphics& ui;
  SettingsButton* settingsButton = nullptr;
  PresetNameButton* presetName = nullptr;
  bool portrait = false;
  std::array<IRECT, 6> rules{};
  PageTabs* oscGroups = nullptr;
  int openPicker = -1;
  struct Picker {
    const char* name = nullptr;
    const char* hint = nullptr;
    PickerTile* button = nullptr;
    std::vector<PickerTile*> choices;
  };
  std::array<Picker, juno::parameters.size()> pickers{};
  Fader* portraitHPF = nullptr;
  ChorusSwitch* chorusSwitch = nullptr;
  ITextControl* chorusHeading = nullptr;
  std::array<ITextControl*, 4> oscSections{};
  PickerClose* pickerDone = nullptr;
  ITextControl* pickerHint = nullptr;
  ITextControl* brand = nullptr;
  ITextControl* programCode = nullptr;
  std::string presetCodeId, presetCode;
  ITextControl* octaveTitle = nullptr;
  ITextControl* octaveValue = nullptr;
  ITextControl* zeroHint = nullptr;
  IVButtonControl* octaveDown = nullptr;
  IVButtonControl* octaveUp = nullptr;
  IVButtonControl* holdButton = nullptr;
  ChordButton* chordButton = nullptr;
  uint64_t shownChord = 0;
  CompareButton* compareButton = nullptr;
  bool compareAllowed = false;
  GraphSizeButton* graphSize = nullptr;
  bool graphExpanded = false;
  PageTabs* monitorTabs = nullptr;
  IVButtonControl* portraitReset = nullptr;
  unsigned ticks = 0;
  int mode = 1;
  std::array<IControl*, juno::parameters.size()> controls{};
  ITextControl* heading = nullptr;
  IVTabSwitchControl* tabs = nullptr;
  PageTabs* keyboardMode = nullptr;
  KeyboardToggleButton* keyboardToggle = nullptr;
  IVButtonControl* reset = nullptr;
  Preview* envelope = nullptr;
  Preview* filter = nullptr;
  Preview* chorus = nullptr;
  Keys* keys = nullptr;
};
} // namespace

void UpdateAlphaJunoPresetCode(IGraphics* ui, const std::string& id, const std::string& code) {
  if (auto* editor = static_cast<Editor*>(ui->GetControlWithTag(editorTag)))
    editor->UpdatePresetCode(id, code);
}

void LayoutAlphaJunoEditor(IGraphics* ui) {
  if (auto* editor = ui->GetControlWithTag(editorTag)) {
    static_cast<Editor*>(editor)->Layout();
    LayoutSoftFocusLandscape(ui);
    return;
  }
  ui->AttachPanelBackground(paper);
  ui->EnableMultiTouch(true);
  ui->LoadFont("Inter-Regular", "Inter_400Regular.ttf");
  ui->LoadFont("Inter-Bold", "Inter_700Bold.ttf");
  ui->LoadFont("DM-Mono", "DMMono_400Regular.ttf");
  ui->SetLayoutOnResize(true);
  auto* editor = new Editor(*ui);
  ui->AttachControl(editor, editorTag);
  editor->Init();
  LayoutSoftFocusLandscape(ui);
}
