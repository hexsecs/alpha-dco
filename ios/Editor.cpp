#include "Editor.h"
#include "AlphaJuno.h"
#include "Envelope.h"
#include "IControls.h"

#include <array>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <unordered_map>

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
const IColor tileSelected{255, 249, 231, 221};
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

void DrawWave(IGraphics& g, const IRECT& r, int param, int mode, const IColor& color) {
  const auto segment = [&](float x, float y, float endX, float endY) {
    g.DrawLine(color, r.L + x * r.W(), r.B - y * r.H(),
               r.L + endX * r.W(), r.B - endY * r.H(), nullptr, 1.6f);
  };
  if ((param == juno::pulseWave || param == juno::sawWave) && mode == 0) {
    segment(0, .5f, 1, .5f);
    return;
  }

  const bool saw = param == juno::sawWave;
  if ((saw && mode == 1) || (param == juno::pulseWave && mode == 3)) {
    segment(0, 0, .5f, 1);
    segment(.5f, 1, .5f, 0);
    segment(.5f, 0, 1, 1);
    return;
  }

  const auto windows = [&](int slots, unsigned mask, float gap, float end, bool ramp) {
    float cursor = 0;
    for (int i = 0; i < slots; ++i) {
      if (!(mask & (1u << i))) continue;
      const float start = (i + gap) / slots;
      const float finish = (i + end) / slots;
      const float low = ramp ? .14f + .86f * start : 1.f;
      const float high = ramp ? .14f + .86f * finish : 1.f;
      segment(cursor, 0, start, 0);
      segment(start, 0, start, low);
      segment(start, low, finish, high);
      segment(finish, high, finish, 0);
      cursor = finish;
    }
    segment(cursor, 0, 1, 0);
  };
  if (saw) {
    if (mode < 4) windows(2, 0x3, mode == 2 ? .5f : .64f, 1, true);
    else windows(8, mode == 4 ? 0xff : 0xcc, .5f, 1, true);
  } else if (param == juno::subWave && (mode == 2 || mode == 3)) {
    if (mode == 2) windows(4, 0xc, .5f, 1, false);
    else windows(8, 0xf0, .5f, 1, false);
  } else {
    const bool narrow = param == juno::pulseWave ? mode == 2 : mode == 1 || mode == 5;
    windows(1, 1, 0, narrow ? .25f : .5f, false);
  }
}

class WaveTile final : public IControl {
public:
  WaveTile(int id, const char* label, IActionFunction open)
  : IControl(IRECT(), id, open), title(label), option(-1) {
    SetAccessibleRole(EAccessibleRole::Button);
    SetAccessibleLabel(label);
  }

  WaveTile(int id, int value, const char* label)
  : IControl(IRECT(), id), title(label), option(value) {
    SetAccessibleRole(EAccessibleRole::Button);
    SetAccessibleLabel(label);
  }

  void Draw(IGraphics& g) override {
    const int value = int(std::lround(GetParam()->FromNormalized(GetValue())));
    const bool picker = option >= 0;
    const bool selected = picker && option == value;
    const auto& color = selected ? accent : ink;
    g.FillRoundRect(selected ? tileSelected : tileFill, mRECT, 5);
    g.DrawRoundRect(selected ? accent : line, mRECT, 5);
    if (picker) {
      const auto wave = mRECT.GetFromTop(mRECT.H() * .69f).GetCentredInside(
        std::min(100.f, mRECT.W() - 30), std::min(34.f, mRECT.H() * .36f));
      DrawWave(g, wave, GetParamIdx(), option, color);
      const auto row = mRECT.GetFromBottom(26).GetHPadded(-12);
      g.DrawText(PanelText(14, ink), title, row);
      if (selected) {
        const float x = row.R - 13, y = row.MH();
        g.DrawLine(accent, x, y, x + 4, y + 4, nullptr, 1.8f);
        g.DrawLine(accent, x + 4, y + 4, x + 12, y - 5, nullptr, 1.8f);
      }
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
      else DrawWave(g, shape, GetParamIdx(), value, ink);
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

class PortraitMenu final : public IControl {
public:
  PortraitMenu(int id, const char* name)
  : IControl(IRECT(), id), title(name) {
    DisablePrompt(false);
    SetAccessibleRole(EAccessibleRole::ComboBox);
    SetAccessibleLabel(name);
  }

  void Draw(IGraphics& g) override {
    const auto row = mRECT.GetReducedFromRight(18);
    const int value = int(std::lround(GetParam()->FromNormalized(GetValue())));
    const char* label = GetParam()->GetDisplayText(value);
    if (GetParamIdx() == juno::dcoEnvelopeMode) {
      constexpr const char* compact[]{"Normal", "Inverted", "Norm + dyn", "Inv + dyn"};
      label = compact[value];
    }
    const std::string display = std::string(title) + "  " + label;
    g.DrawText(PanelText(row.W() < 88 ? 11 : 12.5f, quiet, EAlign::Far), display.c_str(), row);
    Chevron(g, mRECT.R - 6, row.MH(), quiet);
  }

  void OnMouseUp(float x, float y, const IMouseMod&) override {
    if (mRECT.Contains(x, y)) PromptUserInput(mRECT);
  }

  bool OnAccessibleAction(EAccessibleAction action, int node, double value) override {
    if (action != EAccessibleAction::Click)
      return IControl::OnAccessibleAction(action, node, value);
    PromptUserInput(mRECT);
    return true;
  }

private:
  const char* title;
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

  void SetPortraitLabel(const char* label) {
    if (!portraitLabel) return;
    portraitLabel = label;
    SetAccessibleLabel(label);
    SetDirty(false);
  }

  void Zero() { SetNonNormalizedValueFromUserInput(0, 0); }

  void Draw(IGraphics& g) override {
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
    if (portraitLabel) {
      mTrackBounds = mRECT.GetReducedFromTop(39).GetReducedFromBottom(43).GetMidHPadded(1.f);
      mValueBounds = mRECT.GetFromBottom(29);
      SetTargetRECT(mRECT);
    } else if (macro) {
      const float clearance = mRECT.H() > 225 ? 16.f : 0.f;
      mTrackBounds = mRECT.GetReducedFromTop(43 + clearance)
                         .GetReducedFromBottom(33 + clearance).GetMidHPadded(1.f);
    }
  }

  void DrawTrack(IGraphics& g, const IRECT& filled) override {
    if (mDirection == EDirection::Horizontal) {
      IVSliderControl::DrawTrack(g, filled);
      return;
    }
    const float x = mTrackBounds.MW();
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
    if (mDirection == EDirection::Horizontal) {
      IVSliderControl::DrawHandle(g, bounds);
      return;
    }
    const auto cap = bounds.GetCentredInside(macro ? 42.f : 28.f, macro ? 25.f : 15.f);
    const int id = GetParamIdx();
    const bool primary = !macro && (id == juno::cutoff || id == juno::pulseWidth);
    g.FillRoundRect(line, cap.GetTranslated(0, 1.5f), 2.f, &mBlend);
    g.FillRoundRect(primary ? accent : blackKey, cap, 2.f, &mBlend);
    for (int y : {-5, 5})
      g.DrawLine(quiet, cap.L + 5, cap.MH() + y, cap.R - 5, cap.MH() + y, &mBlend, .6f);
    g.DrawLine(macro && GetValue() != .5 ? accent : paper, cap.L + 4, cap.MH(), cap.R - 4, cap.MH(), &mBlend, 1.5f);
  }

private:
  bool macro = false;
  const char* portraitLabel = nullptr;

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

  void ReleaseAll() {
    while (!touches.empty()) Release(touches.begin()->first);
    for (int note = firstNote; note <= lastNote; ++note) {
      if (latched[note]) Send(note, 0);
      latched[note] = false;
    }
    SetDirty(false);
  }

private:
  std::unordered_map<ITouchID, int> touches;
  std::array<bool, 128> hostNotes{}, latched{};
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

  void Send(int note, int velocity) {
    IMidiMsg message;
    if (velocity) message.MakeNoteOnMsg(Transpose(note), velocity, 0);
    else message.MakeNoteOffMsg(Transpose(note), 0);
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
      if (hold) {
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

  void SetStrip(bool enabled) { strip = enabled; }

  void Draw(IGraphics& g) override {
    g.FillRect(strip ? paper : surface, mRECT);
    g.DrawRect(line, mRECT);
    const auto area = mRECT.GetPadded(strip ? -4.f : -10.f);
    for (int i = 1; i < 4; ++i) {
      const float x = area.L + i * area.W() / 4;
      const float y = area.T + i * area.H() / 4;
      g.DrawLine(line, x, area.T, x, area.B, nullptr, .5f);
      g.DrawLine(line, area.L, y, area.R, y, nullptr, .5f);
    }

    if (kind == PreviewKind::Envelope) {
      const int offset = static_cast<int>(std::lround(GetParam(7)->FromNormalized(GetValue(7))));
      const auto time = [this, scale = juno::envelopeTimeScale(offset)](int i) {
        return scale * juno::envelopeTimeSeconds(static_cast<int>(std::lround(GetValue(i) * 127)),
                                                 static_cast<juno::EnvelopeTime>(i / 2));
      };
      const double duration[]{time(0), time(2), time(4), juno::previewHoldSeconds, time(6)};
      const double total = duration[0] + duration[1] + duration[2] + duration[3] + duration[4];
      const double unit = area.W() / total;
      float x = area.L, y = area.B;
      const float level[]{float(GetValue(1)), float(GetValue(3)), float(GetValue(5)),
                          float(GetValue(5)), 0};
      for (int i = 0; i < 5; ++i) {
        const float nextX = x + static_cast<float>(duration[i] * unit);
        const float nextY = area.B - level[i] * area.H();
        g.DrawLine(strip ? ink : accent, x, y, nextX, nextY, nullptr, 1.4f);
        if (i < 3) g.FillCircle(accent, nextX, nextY, strip ? 2.3f : 3.f);
        if (i == 3) {
          g.FillCircle(paper, nextX, nextY, 2.5f);
          g.DrawCircle(quiet, nextX, nextY, 2.5f);
        }
        x = nextX; y = nextY;
      }
      return;
    }

    const auto curve = [this](float p) {
      if (kind == PreviewKind::Chorus) {
        const float amount = GetValue(0) > .5 ? .3f : .05f;
        return .5f + amount * std::sin(p * (7.f + 17.f * float(GetValue(1))));
      }
      const float cutoff = .17f + .75f * float(GetValue(0));
      const float x = (p - cutoff) * 15.f;
      const float peak = .27f * float(GetValue(1)) * std::exp(-x*x);
      const float low = .16f * float(GetValue(2)) * std::exp(-9.f*p);
      return .16f + .58f / (1.f + std::exp(x)) + peak - low;
    };
    float previous = curve(0);
    for (int i = 1; i <= 64; ++i) {
      const float p = i / 64.f;
      const float current = curve(p);
      g.DrawLine(accent, area.L + (p - 1.f / 64) * area.W(), area.B - previous * area.H(),
                 area.L + p * area.W(), area.B - current * area.H(), nullptr, 1.8f);
      previous = current;
    }
  }

private:
  PreviewKind kind;
  bool strip = false;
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
static_assert(CompleteFieldMap(), "Every patch parameter must have exactly one editor control");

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

class Editor final : public IControl {
public:
  explicit Editor(IGraphics& graphics)
  : IControl(IRECT(), {juno::sawWave, juno::pwmRate, juno::chorus}), ui(graphics) { SetIgnoreMouse(true); }

  void Init() {
    brand = MakeLabel("Alpha Juno", 17.f);
    programCode = Add(new ITextControl(IRECT(), "PRESET A01",
      IText(11.f, quiet, "DM-Mono").WithAlign(EAlign::Near)));
    portraitTitle = MakeLabel("Soft Focus", 34.f);
    octaveTitle = MakeLabel("Octave", 12.f);
    octaveValue = Add(new ITextControl(IRECT(), "0", IText(14.f, ink, "DM-Mono")));
    const auto trim = style.WithDrawFrame(false).WithShowValue(false).WithColor(kFG, paper)
      .WithLabelText(IText(15.f, ink, "Inter-Bold"));
    octaveDown = Add(new IVButtonControl(IRECT(), [this](IControl*) { ShiftOctave(-1); }, "−", trim));
    octaveUp = Add(new IVButtonControl(IRECT(), [this](IControl*) { ShiftOctave(1); }, "+", trim));
    octaveDown->SetAccessibleLabel("Octave down");
    octaveUp->SetAccessibleLabel("Octave up");
    holdButton = Add(new IVButtonControl(IRECT(), [this](IControl*) {
      keys->SetHold(!keys->IsHold());
      UpdateKeyboardLabels();
    }, "○  Hold", trim.WithLabelText(IText(12.f, ink, "Inter-Bold"))));
    holdButton->SetAccessibleLabel("Hold off");
    envelopeLink = Add(new IVButtonControl(IRECT(), [this](IControl*) {
      tabs->SetValueFromUserInput(1.0);
    }, "Envelope", trim.WithLabelText(IText(13.f, ink, "Inter-Bold"))));
    envelopeArrow = Add(new IVButtonControl(IRECT(), [this](IControl*) {
      tabs->SetValueFromUserInput(1.0);
    }, "›", trim));
    envelopeArrow->SetAccessibleLabel("Open Envelope panel");
    portraitReset = Add(new ResetButton([this](IControl*) { ResetOffsets(); }));
    zeroHint = Add(new ITextControl(IRECT(), "0 = preset", IText(12.f, quiet, "Inter-Regular")));
    portraitBrowser = Add(new IVButtonControl(IRECT(), [this](IControl*) { OpenSoftFocusPresets(&ui); },
      "Presets ›", style.WithShowValue(false).WithColor(kFG, tileFill)
        .WithLabelText(IText(13.f, ink, "Inter-Bold"))));
    compactBrowser = Add(new IVButtonControl(IRECT(), [this](IControl*) { OpenSoftFocusPresets(&ui); },
      "Presets ›", trim.WithLabelText(IText(13.f, ink, "Inter-Bold"))));
    title = Add(new ITextControl(IRECT(), "A01   Soft Focus", IText(19.f, ink, "Inter-Bold").WithAlign(EAlign::Near)));
    heading = MakeLabel("", 20.f);
    tabs = Add(new PageTabs([this](IControl* control) {
      page = int(std::lround(control->GetValue() * 4));
      wavePicker = -1;
      Layout();
    }, {"PLAY", "OSC", "FILTER", "AMP/FX", "ENV"}));
    keyboardMode = Add(new PageTabs([this](IControl* control) {
      keys->ReleaseAll();
      mode = int(std::lround(control->GetValue() * 2));
      wavePicker = -1;
      Layout();
    }, {"Editor", "Split", "Keys"}));
    keyboardMode->SetValue(.5);

    AddFields(playFaders, false); AddFields(oscMenus, true); AddFields(oscFaders, false);
    AddFields(filterMenus, true); AddFields(filterFaders, false); AddFields(ampMenus, true);
    AddFields(ampFaders, false); AddFields(envFaders, false);

    reset = Add(new IVButtonControl(IRECT(), [this](IControl*) { ResetOffsets(); }, "Zero", style.WithShowValue(false)));
    envelope = Add(new Preview(PreviewKind::Envelope, {26, 27, 28, 29, 30, 31, 32, juno::envelopeTime}));
    filter = Add(new Preview(PreviewKind::Filter, {16, 17, 9}));
    chorus = Add(new Preview(PreviewKind::Chorus, {10, 34}));
    keys = Add(new Keys());
    InitPortraitOscillator();
    UpdateAvailability();
    Layout();
  }

  void Draw(IGraphics& g) override {
    if (!portrait) return;
    for (const auto& rect : rules)
      if (rect.W() > 0 || rect.H() > 0) g.DrawLine(line, rect.L, rect.T, rect.R, rect.B);
  }

  void OnGUIIdle() override {
    const auto preset = static_cast<AlphaJuno*>(GetDelegate())->CurrentPresetSession();
    if (preset.name == presetTitle) return;
    presetTitle = preset.name;
    title->SetStr(presetTitle.c_str());
    portraitTitle->SetStr(presetTitle.c_str());
  }

  void SetValueFromDelegate(double value, int index) override {
    IControl::SetValueFromDelegate(value, index);
    if (keys) UpdateAvailability();
  }

  void Layout() {
    ui.GetControl(0)->SetTargetAndDrawRECTs(ui.GetBounds());
    const float width = ui.Width(), height = ui.Height();
    SetTargetAndDrawRECTs(ui.GetBounds());
    portrait = width >= 320 && width <= 540 && height >= 620 && height > width * 1.3f;
    keyboardMode->SetSegmented(portrait);
    oscGroups->Hide(true);
    for (auto* item : waveTiles) item->Hide(true);
    for (auto& bank : waveChoices) for (auto* item : bank) if (item) item->Hide(true);
    for (auto* item : oscSections) item->Hide(true);
    for (auto* item : portraitMenus) item->Hide(true);
    pickerDone->Hide(true);
    for (auto* item : controls) item->Hide(true);
    for (auto* item : std::initializer_list<IControl*>{
           title, brand, programCode, portraitTitle, heading, reset, portraitReset, zeroHint, portraitBrowser, compactBrowser,
           envelope, filter, chorus, octaveTitle, octaveDown, octaveUp, octaveValue, holdButton,
           envelopeLink, envelopeArrow}) item->Hide(true);
    if (portrait) {
      LayoutPortrait(IRECT(20, 51, width - 20, height - 34));
      ui.SetAllControlsDirty();
      return;
    }
    wavePicker = -1;
    keys->SetOctaves(2);
    envelope->SetStrip(false);
    const bool wide = width >= 620;
    const float inset = wide ? std::clamp(width * .072f, 44.f, 64.f) : 12.f;
    const float top = height >= 600 ? 48.f : 6.f;
    const float bottom = height >= 600 ? 29.f : wide ? 19.f : 8.f;
    const auto canvas = IRECT(inset, top, width - inset, std::max(top + 105, height - bottom));
    const auto header = canvas.GetFromTop(43);
    if (wide) {
      const float titleWidth = header.W() * .21f, modeWidth = header.W() * .28f;
      Position(*title, header.GetFromLeft(titleWidth));
      Position(*keyboardMode, header.GetFromRight(modeWidth).GetVPadded(-3));
      Position(*tabs, header.GetReducedFromLeft(titleWidth + 5).GetReducedFromRight(modeWidth + 12).GetVPadded(-3));
    } else {
      Position(*compactBrowser, header.GetFromLeft(header.W() * .48f));
      Position(*keyboardMode, header.GetFromRight(header.W() * .50f).GetVPadded(-3));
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

  void UpdateKeyboardLabels() {
    char value[5];
    const int octave = keys->Octave();
    std::snprintf(value, sizeof value, octave > 0 ? "+%d" : "%d", octave);
    octaveValue->SetStr(value);
    holdButton->SetLabelStr(keys->IsHold() ? "●  Hold" : "○  Hold");
    holdButton->SetAccessibleLabel(keys->IsHold() ? "Hold on" : "Hold off");
  }

  void InitPortraitOscillator() {
    oscGroups = Add(new PageTabs([this](IControl*) { Layout(); }, {"Mix & PWM", "Pitch & LFO"}));
    oscGroups->SetSegmented(true);
    constexpr int waves[]{juno::pulseWave, juno::sawWave, juno::subWave};
    constexpr const char* names[]{"Pulse", "Saw", "Sub"};
    for (int bank = 0; bank < 3; ++bank) {
      const int id = waves[bank];
      waveTiles[bank] = Add(new WaveTile(id, names[bank], [this, bank](IControl*) {
        wavePicker = bank;
        Layout();
      }));
      const auto* param = GetDelegate()->GetParam(id);
      for (int i = 0; i <= juno::parameters[id].maximum; ++i) {
        auto* choice = Add(new WaveTile(id, i, param->GetDisplayText(i)));
        choice->SetActionFunction([this](IControl*) { CloseWavePicker(); });
        waveChoices[bank][i] = choice;
      }
    }
    portraitMenus = {Add(new PortraitMenu(juno::dcoRange, "Range")),
                     Add(new PortraitMenu(juno::bendRange, "Bend")),
                     Add(new PortraitMenu(juno::dcoEnvelopeMode, "Env"))};
    constexpr const char* sections[]{"Mix", "PW/PWM", "Pitch", "LFO"};
    for (size_t i = 0; i < oscSections.size(); ++i) oscSections[i] = MakeLabel(sections[i], 14.f);
    pickerDone = Add(new IVButtonControl(IRECT(), [this](IControl*) { CloseWavePicker(); }, "Done",
      style.WithShowValue(false).WithColor(kFG, tileFill).WithLabelText(PanelText(13, ink, EAlign::Center))));
  }

  void CloseWavePicker() {
    wavePicker = -1;
    Layout();
  }

  void LayoutWavePicker(const IRECT& body) {
    constexpr const char* titles[]{"Pulse waveform", "Saw waveform", "Sub waveform"};
    heading->SetStr(titles[wavePicker]);
    const auto header = body.GetFromTop(46);
    Position(*heading, header.GetReducedFromRight(78));
    Position(*pickerDone, header.GetFromRight(70).GetVPadded(-4));
    const auto cards = body.GetReducedFromTop(55).GetFromTop(std::min(336.f, body.H() - 62));
    const auto& choices = waveChoices[wavePicker];
    const int rows = choices[4] ? 3 : 2;
    for (int i = 0; i < rows * 2; ++i)
      Position(*choices[i], cards.SubRectVertical(rows, i / 2).SubRectHorizontal(2, i % 2).GetPadded(-3));
  }

  void LayoutPortraitOscillator(const IRECT& body) {
    if (wavePicker >= 0) {
      LayoutWavePicker(body);
      return;
    }
    const float scale = std::clamp((body.H() - 126) / 196, .59f, 1.f);
    const float headerHeight = 40 * scale;
    const auto header = body.GetFromTop(headerHeight);
    heading->SetStr("Oscillator");
    Position(*heading, header.GetFromLeft(104));
    const auto menus = header.GetReducedFromLeft(105);
    Position(*portraitMenus[0], menus.SubRectHorizontal(2, 0));
    Position(*portraitMenus[1], menus.SubRectHorizontal(2, 1));
    rules[2] = IRECT(body.L, header.B, body.R, header.B);

    const auto tiles = body.GetReducedFromTop(headerHeight + 10 * scale).GetFromTop(63 * scale);
    for (int i = 0; i < 3; ++i)
      Position(*waveTiles[i], tiles.SubRectHorizontal(3, i).GetHPadded(-3));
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
      Position(*portraitMenus[2], leftTitle.GetReducedFromLeft(40));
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

  void LayoutPortrait(const IRECT& canvas) {
    rules.fill(IRECT());
    const float width = canvas.W();
    const auto brandRow = canvas.GetFromTop(43);
    Position(*brand, brandRow.GetFromLeft(width * .48f));
    Position(*keyboardMode, brandRow.GetFromRight(width * .52f).GetVPadded(-5));
    rules[0] = IRECT(canvas.L, brandRow.B, canvas.R, brandRow.B);
    const auto presetRow = canvas.GetReducedFromTop(45).GetFromTop(57);
    Position(*programCode, presetRow.GetFromTop(22));
    Position(*portraitTitle, presetRow.GetReducedFromTop(19).GetReducedFromRight(95));
    Position(*portraitBrowser, presetRow.GetFromRight(90).GetVPadded(-11));
    Position(*tabs, canvas.GetReducedFromTop(103).GetFromTop(39));
    tabs->SetDisabled(mode == 2);

    auto body = canvas.GetReducedFromTop(151);
    if (mode == 1 && body.H() < 432) body.T -= 6;
    keys->SetOctaves(mode == 2 ? 2 : 1);
    envelope->SetStrip(page == 0);
    const bool keyboardVisible = mode != 0;
    if (keyboardVisible) {
      const float height = mode == 2 ? std::min(310.f, body.H() - 50.f)
                                     : std::min(std::clamp(width * .36f, 95.f, 150.f), body.H() - 307);
      const auto keyBounds = canvas.GetFromBottom(height);
      if (keys->GetRECT() != keyBounds) keys->ReleaseAll();
      Position(*keys, keyBounds);
      const auto octaveRow = canvas.GetReducedFromBottom(height + 7).GetFromBottom(38);
      rules[1] = IRECT(canvas.L, octaveRow.T - 4, canvas.R, octaveRow.T - 4);
      Position(*octaveTitle, octaveRow.GetFromLeft(60));
      Position(*octaveDown, octaveRow.GetReducedFromLeft(60).GetFromLeft(40));
      Position(*octaveValue, octaveRow.GetReducedFromLeft(100).GetFromLeft(38));
      Position(*octaveUp, octaveRow.GetReducedFromLeft(138).GetFromLeft(40));
      Position(*holdButton, octaveRow.GetFromRight(80));
      body.B = octaveRow.T - 11;
    } else {
      keys->ReleaseAll();
      keys->Hide(true);
    }
    if (mode == 2) return;
    if (page == 1) {
      LayoutPortraitOscillator(body);
      return;
    }
    wavePicker = -1;

    constexpr const char* headings[]{"Tone Modify", "Oscillator", "Filter", "Amplifier & Chorus", "Envelope"};
    heading->SetStr(headings[page]);
    const auto headingRow = body.GetFromTop(36);
    Position(*heading, headingRow.GetFromLeft(width * .68f));
    auto area = body.GetReducedFromTop(42);
    switch (page) {
      case 0: {
        Position(*portraitReset, headingRow.GetFromRight(38));
        Position(*zeroHint, headingRow.GetReducedFromRight(41).GetFromRight(76));
        const float previewHeight = area.H() >= 225 ? 65.f : 44.f;
        const auto peek = area.GetFromBottom(previewHeight);
        rules[2] = IRECT(peek.L, peek.T, peek.R, peek.T);
        Position(*envelopeLink, peek.GetFromLeft(84).GetVPadded(-4));
        Position(*envelopeArrow, peek.GetFromRight(33).GetVPadded(-4));
        Position(*envelope, peek.GetReducedFromLeft(87).GetReducedFromRight(36).GetVPadded(-9));
        const auto bank = area.GetReducedFromBottom(previewHeight + 7);
        for (int i = 0; i < int(std::size(playFaders)); ++i) {
          auto* fader = static_cast<Fader*>(controls[playFaders[i].id]);
          const auto slot = bank.SubRectHorizontal(std::size(playFaders), i).GetPadded(-2);
          fader->Place(slot, bank.H() >= 125, bank.H() >= 125);
        }
        break;
      }
      case 2: {
        PlaceFields(filterMenus, area.GetFromTop(47), 2, false);
        area = area.GetReducedFromTop(53);
        const float previewHeight = std::clamp(area.H() * .4f, 45.f, 145.f);
        Position(*filter, area.GetFromTop(previewHeight));
        const auto bank = area.GetReducedFromTop(previewHeight + 8);
        PlaceFields(filterFaders, bank, 3, bank.H() >= 170);
        break;
      }
      case 3: {
        PlaceFields(ampMenus, area.GetFromTop(47), 2, false);
        area = area.GetReducedFromTop(53);
        const float previewHeight = std::clamp(area.H() * .38f, 45.f, 130.f);
        Position(*chorus, area.GetFromTop(previewHeight));
        const auto bank = area.GetReducedFromTop(previewHeight + 8);
        PlaceFields(ampFaders, bank, 3, bank.H() >= 105);
        break;
      }
      case 4: {
        const float previewHeight = std::clamp(area.H() * .38f, 51.f, 155.f);
        Position(*envelope, area.GetFromTop(previewHeight));
        const auto bank = area.GetReducedFromTop(previewHeight + 8);
        PlaceFields(envFaders, bank, 4, bank.H() >= 170);
        break;
      }
    }
  }

  void UpdateAvailability() {
    const bool pwm = GetParam(0)->Int() == 3;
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
  std::string presetTitle;
  IVButtonControl* portraitBrowser = nullptr;
  IVButtonControl* compactBrowser = nullptr;
  bool portrait = false;
  std::array<IRECT, 6> rules{};
  PageTabs* oscGroups = nullptr;
  int wavePicker = -1;
  std::array<WaveTile*, 3> waveTiles{};
  std::array<std::array<WaveTile*, 6>, 3> waveChoices{};
  std::array<PortraitMenu*, 3> portraitMenus{};
  std::array<ITextControl*, 4> oscSections{};
  IVButtonControl* pickerDone = nullptr;
  ITextControl* brand = nullptr;
  ITextControl* programCode = nullptr;
  ITextControl* portraitTitle = nullptr;
  ITextControl* octaveTitle = nullptr;
  ITextControl* octaveValue = nullptr;
  ITextControl* zeroHint = nullptr;
  IVButtonControl* octaveDown = nullptr;
  IVButtonControl* octaveUp = nullptr;
  IVButtonControl* holdButton = nullptr;
  IVButtonControl* envelopeLink = nullptr;
  IVButtonControl* envelopeArrow = nullptr;
  IVButtonControl* portraitReset = nullptr;
  int page = 0, mode = 1;
  std::array<IControl*, juno::parameters.size()> controls{};
  ITextControl* title = nullptr;
  ITextControl* heading = nullptr;
  IVTabSwitchControl* tabs = nullptr;
  PageTabs* keyboardMode = nullptr;
  IVButtonControl* reset = nullptr;
  Preview* envelope = nullptr;
  Preview* filter = nullptr;
  Preview* chorus = nullptr;
  Keys* keys = nullptr;
};
} // namespace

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
