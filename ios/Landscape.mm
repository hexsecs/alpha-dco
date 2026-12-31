#include "Editor.h"
#include "EnvelopeReadout.h"
#include "Waveform.h"
#include "AlphaJuno.h"
#import "ChordSlots.h"
#import "PresetBank.h"
#include "IControl.h"
#include "IPlugWebView.h"
#import <WebKit/WebKit.h>
#import "StandaloneSettings.h"
#import "StandaloneKeyboard.h"
#import <UniformTypeIdentifiers/UniformTypeIdentifiers.h>

#include <array>
#include <cstdio>
#include <cstring>
#include <string>

@interface AlphaJunoPresetPicker : UIDocumentPickerViewController <UIDocumentPickerDelegate>
@property(nonatomic, copy) void (^onImport)(NSURL*);
@property(nonatomic, strong) NSURL* exportDirectory;
@end

@implementation AlphaJunoPresetPicker
- (void)documentPicker:(UIDocumentPickerViewController*)controller
    didPickDocumentsAtURLs:(NSArray<NSURL*>*)urls {
  if (self.onImport && urls.firstObject) self.onImport(urls.firstObject);
}
- (void)dealloc {
  if (_exportDirectory)
    [[NSFileManager defaultManager] removeItemAtURL:_exportDirectory error:nullptr];
}
@end

using namespace iplug;
using namespace igraphics;

namespace {
AlphaJuno* standaloneInstance = nullptr; // Main thread only.
}

juno::ChordMemory StandaloneChord() {
  return standaloneInstance ? standaloneInstance->CurrentChord() : juno::ChordMemory{};
}

void SetStandaloneChord(const juno::ChordMemory& chord) {
  if (standaloneInstance) standaloneInstance->SetChord(chord);
}

AlphaJuno::~AlphaJuno() {
  if (standaloneInstance == this) standaloneInstance = nullptr;
  CloseWindow();
}

// A host saves the chord and tuning with its session. The standalone app has no session, so it uses defaults.
void AlphaJuno::SyncStandaloneSettings() {
  if (!IsStandaloneApp()) return;
  NSString* const key = @"ChordMemory";
  NSString* const tuningKey = @"MasterTune";
  auto* defaults = NSUserDefaults.standardUserDefaults;
  if (!settingsLoaded) {
    settingsLoaded = true;
    standaloneInstance = this;
    id tuning = [defaults objectForKey:tuningKey];
    auto patch = CurrentPatch();
    if ([tuning isKindOfClass:NSNumber.class] && patch.set(juno::masterTune, [tuning intValue])) {
      storedTuning = [tuning intValue];
      if (GetParam(juno::masterTune)->Int() != storedTuning) ApplyPatch(patch, true);
    }
    id saved = [defaults objectForKey:key];
    if ([saved isKindOfClass:NSNumber.class]) {
      auto chord = juno::ChordMemory::unpack([saved unsignedLongLongValue]);
      chord.learning = false;
      if (chord.valid()) {
        SetChord(chord);
        storedChord = chord.pack();
      }
    }
    return;
  }
  const int tuning = GetParam(juno::masterTune)->Int();
  if (tuning != storedTuning) {
    storedTuning = tuning;
    [defaults setInteger:tuning forKey:tuningKey];
  }
  auto chord = CurrentChord();
  chord.learning = false;
  if (chord.pack() == storedChord) return;
  storedChord = chord.pack();
  [defaults setObject:@(storedChord) forKey:key];
}

void AlphaJuno::OnIdle() {
  SyncStandaloneSettings();
  const int count = programChanges.ElementsAvailable();
  if (!count) return;
  // Bank IO, host notifications and editor updates stay on iPlug's idle timer.
  const juno::PresetBank bank;
  std::string memoryTone;
  {
    std::lock_guard<std::mutex> lock(presetMutex);
    memoryTone = lastMemoryToneId;
  }
  std::optional<juno::BankProgram> selection;
  int number;
  for (int i = 0; i < count && programChanges.Pop(number); ++i) {
    if (auto next = bank.program(memoryTone, number)) selection = std::move(next);
  }
  if (selection) SelectPreset(selection->id, selection->name, selection->patch,
                              selection->performance ? &selection->chord : nullptr);
}

namespace {
constexpr int landscapeTag = 541;
__weak id<AlphaDCOStandaloneKeyboard> standaloneKeyboard;

UIViewController* PickerPresenter(IGraphics* ui) {
  UIView* view = (__bridge UIView*)ui->GetWindow();
  if (!view.window) return nil;
  for (UIResponder* responder = view; responder; responder = responder.nextResponder) {
    if (![responder isKindOfClass:UIViewController.class]) continue;
    auto* controller = (UIViewController*)responder;
    return controller.presentedViewController ? nil : controller;
  }
  return nil;
}

class SoftFocusView final : public IControl, public IWebView {
public:
  explicit SoftFocusView(const IRECT& bounds) : IControl(bounds), IWebView(true, false) {
    SetIgnoreMouse(true);
  }

  ~SoftFocusView() override {
    Release();
    Plugin().StopPresetPreview();
    if (nativeView) GetUI()->RemovePlatformView(nativeView);
  }

  void OnAttached() override {
    auto* ui = GetUI();
    nativeView = OpenWebView(ui->GetWindow(), mRECT.L, mRECT.T, mRECT.W(), mRECT.H(), ui->GetDrawScale());
    if (!nativeView) return;
    auto* webView = (__bridge WKWebView*)nativeView;
    // The reference reserves its own camera and system gesture margins.
    webView.scrollView.contentInsetAdjustmentBehavior = UIScrollViewContentInsetAdjustmentNever;
    ui->AttachPlatformView(mRECT, nativeView);
    EnableScroll(false);
  }

  void Draw(IGraphics&) override {}

  void OnResize() override {
    if (nativeView) {
      const auto scale = GetUI()->GetDrawScale();
      SetWebViewBounds(mRECT.L * scale, mRECT.T * scale, mRECT.W() * scale, mRECT.H() * scale, scale);
    }
  }

  void Hide(bool hidden) override {
    if (nativeView) HideWebView(hidden);
    IControl::Hide(hidden);
  }

  void OnWebViewReady() override {
    WDL_String path;
    if (LocateResource("SoftFocus.html", "html", path, GetUI()->GetBundleID(), nullptr, nullptr) != kNotFound)
      LoadFile(path.Get());
  }

  void OnWebContentLoaded() override {
    // iPlug2 ignores JavaScript evaluations while navigation is still loading.
    ready = true;
    SendWaveforms();
    SendEnvelopeTimes();
    SendPatch(true);
    SendSession(true);
    SendBank();
    SendChord(true);
    Call("softFocusFilters", [NSUserDefaults.standardUserDefaults dictionaryForKey:@"PresetBrowserFilters"] ?: @{});
    Hide(!visible);
    Present(browser, true);
  }

  bool OnCanNavigateToURL(const char* url) override {
    constexpr const char* file = "/SoftFocus.html";
    const size_t size = std::strlen(url), suffix = std::strlen(file);
    return !std::strncmp(url, "file://", 7) && size >= suffix &&
           std::strcmp(url + size - suffix, file) == 0;
  }

  void Show(const IRECT& bounds, bool landscape) {
    const bool enteringLandscape = landscape && !wide;
    wide = landscape;
    visible = wide || browser;
    if (!visible) Release();
    SetTargetAndDrawRECTs(bounds);
    Hide(!visible || !ready);
    if (ready) Present(false, enteringLandscape);
  }

  void OpenBrowser() {
    browser = true;
    visible = true;
    if (!ready) return;
    SendPatch(true);
    SendSession(true);
    Hide(false);
    Present(true, true);
  }

  void TickMonitor(unsigned ticks) {
    if (!wide || !ready || !visible) return;
    // Live monitor animation can prevent iPlug's idle callback.
    SendPatch(false);
    if (ticks % 12 == 0) {
      SendSession(false);
      SendChord(false);
    }
    if (!monitorVisible) return;
    auto& monitor = Plugin().monitor;
    const auto source = monitorSource;
    const bool envelope = source == juno::PlayMonitor::Env || source == juno::PlayMonitor::Audition;
    if (ticks % 2 && !envelope) return;
    if (!monitor.update(source)) return;
    NSMutableArray* data = [NSMutableArray array];
    if (envelope) {
      monitor.forEachDot([&](const auto& cursor, int index, int count) {
        [data addObject:@[@(cursor.segment), @(cursor.progress), @(index), @(count)]];
      });
    } else {
      for (float point : monitor.trace) [data addObject:@(int(std::round(point * 1000)))];
    }
    Call("softFocusMonitor", @[@(int(source)), data]);
  }

  void OnGUIIdle() override {
    if (ready && visible) {
      SendPatch(false);
      SendSession(false);
      SendChord(false);
    }
  }

  void OnMessageFromWebView(const char* json) override {
    if (!json) return;
    int event, id, value, end = -1;
    if (std::sscanf(json, " { \"event\" : [ %d , %d , %d ] } %n", &event, &id, &value, &end) != 3 ||
        end < 0 || json[end]) {
      PresetCommand(json);
      return;
    }

    if (!visible || !ready) return;
    if (event == 10) {
      Plugin().SetComparing(wide && !browser && value != 0);
      return;
    }
    if (event == 9) {
      if (wide && !browser) {
        if (id == 1) Plugin().LearnChord();
        else Plugin().TapChord();
        SendChord(false);
      }
      return;
    }
    if (event == 8) {
      if (wide && id >= 0 && id < AlphaJuno::editorPageCount) Plugin().editorPage = id;
      return;
    }
    if (event == 7) {
      OpenStandaloneSettings(GetUI());
      return;
    }
    if (event == 6) {
      if (id < juno::PlayMonitor::Env || id > juno::PlayMonitor::Audition) return;
      monitorVisible = value != 0;
      monitorSource = static_cast<juno::PlayMonitor::Mode>(id);
      if (wide && value == 1) Plugin().monitor.select(id);
      return;
    }
    if (event == 5) {
      if (id >= 0 && id < 128 && value >= 0 && value < 128 * 8) {
        const int encodedOctave = value / 128;
        Note(id, value % 128, encodedOctave ? 12 * (encodedOctave - 4) : 0);
      }
      return;
    }
    if (id < 0 || id >= int(juno::parameters.size())) return;

    const auto& param = juno::parameters[id];
    switch (event) {
      case 1:
        if (!gestures[id]) GetDelegate()->BeginInformHostOfParamChangeFromUI(id);
        gestures[id] = true;
        break;
      case 2:
      case 4:
        if (value < param.minimum || value > param.maximum || (event == 2 && !gestures[id])) break;
        if (event == 4 && !gestures[id]) GetDelegate()->BeginInformHostOfParamChangeFromUI(id);
        GetDelegate()->SendParameterValueFromUI(id, GetDelegate()->GetParam(id)->ToNormalized(value));
        GetDelegate()->SendParameterValueFromDelegate(id, value, false);
        if (event == 4 && !gestures[id]) GetDelegate()->EndInformHostOfParamChangeFromUI(id);
        break;
      case 3:
        if (gestures[id]) GetDelegate()->EndInformHostOfParamChangeFromUI(id);
        gestures[id] = false;
        SendPatch(true);
        break;
    }
  }

private:
  AlphaJuno& Plugin() { return *static_cast<AlphaJuno*>(GetDelegate()); }

  void Call(const char* function, id data) {
    NSData* json = [NSJSONSerialization dataWithJSONObject:data options:0 error:nullptr];
    if (!json) return;
    NSString* text = [[NSString alloc] initWithData:json encoding:NSUTF8StringEncoding];
    if (!text) return;
    const std::string call = std::string("window.") + function + "(" + text.UTF8String + ")";
    EvaluateJavaScript(call.c_str());
  }

  void Present(bool open, bool syncPage) {
    const auto& plugin = Plugin();
    Call("softFocusPresentation", @[@(!wide), @(open), @(int(plugin.monitor.mode)),
                                    @(IsStandaloneApp()), @(syncPage ? plugin.editorPage : -1)]);
    if (!visible) EvaluateJavaScript("window.softFocusRelease()");
  }

  void SendSession(bool force) {
    const auto current = Plugin().CurrentPresetSession();
    if (!force && current.id == sentId && current.name == sentName && current.baseline == sentBaseline) return;
    sentId = current.id;
    sentName = current.name;
    sentBaseline = current.baseline;
    Call("softFocusSession", @{@"id": [NSString stringWithUTF8String:current.id.c_str()] ?: @"",
       @"name": [NSString stringWithUTF8String:current.name.c_str()] ?: @"Soft Focus",
       @"baseline": juno::PresetValues(current.baseline)});
  }

  void SendBank() { Call("softFocusBank", bank.read()); }

  NSDictionary* UserPreset(NSString* id) {
    for (NSDictionary* row in bank.read()[@"user"])
      if ([row[@"id"] isEqual:id]) return row;
    return nil;
  }

  void ImportSysEx(NSURL* url) {
    const BOOL scoped = [url startAccessingSecurityScopedResource];
    NSFileHandle* file = [NSFileHandle fileHandleForReadingFromURL:url error:nullptr];
    NSData* data = [file readDataUpToLength:juno::sysex::maxFileBytes + 1 error:nullptr];
    [file closeFile];
    if (scoped) [url stopAccessingSecurityScopedResource];
    if (!data) {
      Call("softFocusStatus", @[@"Could not read the SysEx file."]);
      return;
    }

    juno::sysex::File contents;
    using juno::sysex::ReadResult;
    const auto result = juno::sysex::decode(static_cast<const uint8_t*>(data.bytes), data.length, contents);
    if (result != ReadResult::Ok) {
      NSString* message = @"No Roland Alpha Juno tones found.";
      if (result == ReadResult::Invalid) message = @"The file contains malformed Roland tone data.";
      if (result == ReadResult::TooLarge) message = @"The SysEx file is too large. Import one bank at a time.";
      Call("softFocusStatus", @[message]);
      return;
    }
    const auto& tones = contents.tones;
    const auto patches = juno::sysex::combinePatches(contents);
    const auto chords = juno::FillChordSlots(contents.chords);
    NSString* chordStatus = !chords ? @"" : [NSString stringWithFormat:@"%lu %@ to Chord Memories",
      static_cast<unsigned long>(chords), chords == 1 ? @"chord" : @"chords"];
    if (tones.empty()) {
      Call("softFocusStatus", @[chords ? [@"Added " stringByAppendingFormat:@"%@.", chordStatus] :
        contents.patches.empty() ? @"No new chords found." :
        @"These MKS-50 patches need their tones. Import a file that has both."]);
      return;
    }
    NSString* name = Shortened(url.lastPathComponent.stringByDeletingPathExtension, 40);
    NSDictionary* saved = bank.importTones(tones, name);
    NSDictionary* savedPatches = saved && !patches.empty() ?
      bank.importTones(patches, [Shortened(name, 32) stringByAppendingString:@" Patches"]) : nil;
    if (!saved || (!patches.empty() && !savedPatches)) {
      if (saved) Call("softFocusBank", saved[@"bank"]);
      Call("softFocusStatus", @[@"Could not save everything in the file. Check available space in the user library."]);
      return;
    }
    const bool newTones = ![saved[@"duplicate"] boolValue];
    const auto added = [saved[@"imported"][@"tones"] unsignedIntegerValue];
    const auto banks = [saved[@"imported"][@"banks"] unsignedIntegerValue];
    NSString* toneStatus = [NSString stringWithFormat:@"%lu %@", static_cast<unsigned long>(added),
                            added == 1 ? @"tone" : @"tones"];
    if (banks > 1) toneStatus = [toneStatus stringByAppendingFormat:@" into %lu banks", static_cast<unsigned long>(banks)];
    // Patches are complete sounds, so show them first.
    if (savedPatches) saved = savedPatches;
    const auto addedPatches = [savedPatches[@"imported"][@"tones"] unsignedIntegerValue];
    Call("softFocusBank", saved[@"bank"]);
    Call("softFocusSaved", @[saved[@"saved"]]);
    NSMutableArray* parts = [NSMutableArray array];
    if (newTones) [parts addObject:toneStatus];
    if (addedPatches) [parts addObject:[NSString stringWithFormat:@"%lu %@", static_cast<unsigned long>(addedPatches),
                                        addedPatches == 1 ? @"patch" : @"patches"]];
    if (chords) [parts addObject:chordStatus];
    Call("softFocusStatus", @[parts.count ? [@"Imported " stringByAppendingString:[parts componentsJoinedByString:@", "]] :
                              @"Already imported. Showing the existing bank."]);
  }

  static NSString* Shortened(NSString* name, NSUInteger limit) {
    if (name.length <= limit) return name;
    const auto last = [name rangeOfComposedCharacterSequenceAtIndex:limit - 1];
    return [name substringToIndex:NSMaxRange(last) <= limit ? NSMaxRange(last) : last.location];
  }

  void PickSysEx() {
    auto* presenter = PickerPresenter(GetUI());
    if (!presenter) return;
    auto* picker = [[AlphaJunoPresetPicker alloc] initForOpeningContentTypes:@[UTTypeData] asCopy:YES];
    __weak NSObject* lifetime = pickerLifetime;
    picker.onImport = ^(NSURL* url) {
      if (lifetime) ImportSysEx(url);
    };
    picker.delegate = picker;
    [presenter presentViewController:picker animated:YES completion:nil];
  }

  void ExportSysEx(NSString* presetId, NSString* name, id values) {
    const bool userTone = [presetId hasPrefix:@"user."];
    NSDictionary* row = userTone ? UserPreset(presetId) : nil;
    juno::sysex::Tone tone;
    NSString* title = userTone ? row[@"name"] : name;
    if ((!userTone && ![presetId hasPrefix:@"factory."]) || !title.UTF8String ||
        !juno::ReadPresetValues(userTone ? row[@"values"] : values, tone.patch)) {
      Call("softFocusStatus", @[@"Select a preset to export."]);
      return;
    }
    tone.name = title.UTF8String;
    const auto bytes = juno::sysex::encode(tone);
    const auto encodedName = juno::sysex::nameFromBytes(bytes.data() + 43);
    NSString* filename = encodedName.empty() ? @PLUG_NAME : [NSString stringWithUTF8String:encodedName.c_str()];
    ExportSysExFile(filename, [NSData dataWithBytes:bytes.data() length:bytes.size()]);
  }

  void ExportSysExBank(NSString* bankId) {
    NSDictionary* snapshot = bank.read();
    NSString* name = nil;
    for (NSDictionary* folder in snapshot[@"banks"])
      if ([folder[@"id"] isEqual:bankId]) { name = folder[@"name"]; break; }
    NSMutableData* data = [NSMutableData data];
    if (name) {
      for (NSDictionary* row in snapshot[@"user"]) {
        if (![row[@"bank"] isEqual:bankId]) continue;
        juno::sysex::Tone tone;
        if (!juno::ReadPresetValues(row[@"values"], tone.patch)) continue;
        tone.name = [row[@"name"] UTF8String];
        const auto bytes = juno::sysex::encode(tone);
        [data appendBytes:bytes.data() length:bytes.size()];
      }
    }
    if (!data.length) {
      Call("softFocusStatus", @[@"Select an imported bank to export."]);
      return;
    }
    ExportSysExFile(name, data);
  }

  void ExportSysExFile(NSString* name, NSData* data) {
    auto* presenter = PickerPresenter(GetUI());
    if (!presenter) return;
    auto* separators = [NSCharacterSet characterSetWithCharactersInString:@"/:"];
    NSString* filename = [[name componentsSeparatedByCharactersInSet:separators] componentsJoinedByString:@"-"];
    if ([filename hasPrefix:@"."]) filename = [@PLUG_NAME " " stringByAppendingString:filename];
    auto* manager = NSFileManager.defaultManager;
    auto* folder = [manager.temporaryDirectory URLByAppendingPathComponent:NSUUID.UUID.UUIDString isDirectory:YES];
    auto* output = [folder URLByAppendingPathComponent:[filename stringByAppendingPathExtension:@"syx"]];
    if (![manager createDirectoryAtURL:folder withIntermediateDirectories:YES attributes:nil error:nullptr] ||
        ![data writeToURL:output options:NSDataWritingAtomic error:nullptr]) {
      [manager removeItemAtURL:folder error:nullptr];
      Call("softFocusStatus", @[@"Could not prepare the SysEx file."]);
      return;
    }
    auto* picker = [[AlphaJunoPresetPicker alloc] initForExportingURLs:@[output] asCopy:YES];
    picker.exportDirectory = folder;
    [presenter presentViewController:picker animated:YES completion:nil];
  }

  void PresetCommand(const char* bytes) {
    const size_t length = std::strlen(bytes);
    if (!ready || length > 256 * 1024) return;
    NSData* data = [NSData dataWithBytes:bytes length:length];
    id object = [NSJSONSerialization JSONObjectWithData:data options:0 error:nullptr];
    if (![object isKindOfClass:NSDictionary.class]) return;
    NSDictionary* command = object;
    NSString* action = command[@"preset"];
    if (![action isKindOfClass:NSString.class]) return;

    if ([action isEqualToString:@"code"]) {
      NSString* presetId = command[@"id"];
      NSString* code = command[@"code"];
      if ([presetId isKindOfClass:NSString.class] && [code isKindOfClass:NSString.class] &&
          presetId.UTF8String && code.UTF8String && code.length <= 5)
        UpdateAlphaJunoPresetCode(GetUI(), presetId.UTF8String, code.UTF8String);
      return;
    }
    if (!visible) return;

    if ([action isEqualToString:@"open"]) {
      browser = true;
      SendBank();
      return;
    }
    if ([action isEqualToString:@"filters"]) {
      if (!browser) return;
      NSMutableDictionary* filters = [NSMutableDictionary dictionary];
      for (NSString* key in @[@"collection", @"type", @"query"]) {
        NSString* value = command[key];
        if (![value isKindOfClass:NSString.class] || value.length > 128) return;
        filters[key] = value;
      }
      [NSUserDefaults.standardUserDefaults setObject:filters forKey:@"PresetBrowserFilters"];
      return;
    }
    if ([action isEqualToString:@"close"]) {
      browser = false;
      if (!wide) Show(GetUI()->GetBounds(), false);
      Plugin().StopPresetPreview();
      return;
    }
    if ([action isEqualToString:@"stop"]) {
      Plugin().StopPresetPreview();
      return;
    }

    NSString* presetId = command[@"id"];
    NSString* name = command[@"name"];
    if (![presetId isKindOfClass:NSString.class]) presetId = @"";
    if (![name isKindOfClass:NSString.class]) name = @"";
    if ([action isEqualToString:@"import-sysex"] || [action isEqualToString:@"export-sysex"] ||
        [action isEqualToString:@"export-bank-sysex"]) {
      if (!browser || !IsStandaloneApp()) return;
      Call("softFocusStatus", @[@""]);
      if ([action isEqualToString:@"import-sysex"]) PickSysEx();
      else if ([action isEqualToString:@"export-bank-sysex"]) ExportSysExBank(presetId);
      else ExportSysEx(presetId, name, command[@"values"]);
      return;
    }
    if ([action isEqualToString:@"select"] || [action isEqualToString:@"audition"]) {
      NSDictionary* user = [presetId hasPrefix:@"user."] ? UserPreset(presetId) : nil;
      if (user) name = user[@"name"];
      juno::Patch patch;
      if ((!user && ![presetId hasPrefix:@"factory."]) ||
          !juno::ReadPresetValues(user ? user[@"values"] : command[@"values"], patch) ||
          !presetId.UTF8String || !name.UTF8String ||
          !juno::PresetSession::validText(presetId.UTF8String) ||
          !juno::PresetSession::validText(name.UTF8String)) return;
      juno::ChordMemory chord;
      const bool performance = user && juno::ReadPresetPerformance(user, chord);
      if ([action isEqualToString:@"audition"]) {
        NSNumber* note = command[@"note"];
        const int key = [note isKindOfClass:NSNumber.class] ? note.intValue : -1;
        if (key >= -1 && key <= 127) Plugin().PreviewPreset(patch, key, chord);
      } else {
        Plugin().SelectPreset(presetId.UTF8String, name.UTF8String, patch, performance ? &chord : nullptr);
        bank.edit(@"recent", presetId, nil, nullptr);
        SendPatch(true);
        SendSession(true);
        SendBank();
      }
      return;
    }

    const auto patch = Plugin().CurrentPatch();
    NSDictionary* result = bank.edit(action, presetId, name, &patch, command[@"ids"]);
    if (!result) {
      Call("softFocusStatus", @[@"The preset bank could not be updated."]);
      return;
    }
    NSString* saved = result[@"saved"];
    if (saved.length) {
      for (NSDictionary* entry in result[@"bank"][@"user"]) {
        if ([entry[@"id"] isEqual:saved]) {
          Plugin().LabelPreset(saved.UTF8String, [entry[@"name"] UTF8String], patch);
          SendSession(true);
          break;
        }
      }
    } else if ([action isEqualToString:@"rename"]) {
      const auto current = Plugin().CurrentPresetSession();
      if (current.id == presetId.UTF8String) {
        NSDictionary* row = UserPreset(presetId);
        if (row) Plugin().LabelPreset(current.id, [row[@"name"] UTF8String], current.baseline);
        SendSession(true);
      }
    }
    Call("softFocusBank", result[@"bank"]);
    if (saved.length) Call("softFocusSaved", @[saved]);
    Call("softFocusStatus", @[[action isEqualToString:@"delete-many"] ?
      [NSString stringWithFormat:@"Deleted %lu %@", static_cast<unsigned long>([command[@"ids"] count]),
        [command[@"ids"] count] == 1 ? @"preset" : @"presets"] : @""]);
  }

  void SendWaveforms() {
    NSMutableDictionary* diagrams = [NSMutableDictionary dictionary];
    for (int bank : {juno::pulseWave, juno::sawWave, juno::subWave}) {
      NSMutableArray* shapes = [NSMutableArray array];
      for (int mode = 0; mode <= juno::parameters[bank].maximum; ++mode) {
        NSMutableArray* segments = [NSMutableArray array];
        juno::waveformDiagram(bank, mode, [&](float x, float y, float x2, float y2, bool dashed) {
          [segments addObject:@[@(x), @(y), @(x2), @(y2), @(dashed)]];
        });
        [shapes addObject:segments];
      }
      diagrams[@(bank).stringValue] = shapes;
    }
    Call("softFocusWaveforms", diagrams);
  }

  void SendEnvelopeTimes() {
    NSMutableDictionary* curves = [NSMutableDictionary dictionary];
    for (size_t stage = 0; stage < juno::envelopeTimeParameters.size(); ++stage) {
      const auto id = juno::envelopeTimeParameters[stage];
      const auto& param = juno::parameters[id];
      NSMutableArray* seconds = [NSMutableArray array];
      for (int value = 0; value <= param.maximum; ++value)
        [seconds addObject:@(juno::envelopeTimeReadoutSeconds(stage, value))];
      curves[@(id).stringValue] = @[[NSString stringWithUTF8String:param.name], seconds];
    }
    NSMutableDictionary* scales = [NSMutableDictionary dictionary];
    const auto& offset = juno::parameters[juno::envelopeTime];
    for (int value = offset.minimum; value <= offset.maximum; ++value)
      scales[@(value).stringValue] = @(juno::envelopeTimeScale(value));
    Call("softFocusEnvelopeTimes", @[curves, scales]);
  }

  void SendPatch(bool force) {
    std::array<int, juno::parameters.size()> patch;
    for (int id = 0; id < int(patch.size()); ++id) patch[id] = GetDelegate()->GetParam(id)->Int();
    if (!force && patch == sent) return;
    sent = patch;
    std::string call = "window.softFocusPatch([";
    for (size_t id = 0; id < patch.size(); ++id) {
      if (id) call += ',';
      call += std::to_string(patch[id]);
    }
    call += "])";
    EvaluateJavaScript(call.c_str());
  }

  void SendChord(bool force) {
    const auto chord = Plugin().CurrentChord();
    if (!force && chord.pack() == sentChord) return;
    sentChord = chord.pack();
    NSMutableArray* names = [NSMutableArray array];
    for (unsigned i = 0; i < chord.count; ++i)
      [names addObject:[NSString stringWithUTF8String:juno::noteName(chord.notes[i]).c_str()]];
    Call("softFocusChord", @[@(int(chord.state())), names]);
  }

  // Learning plays and records keyboard pitches without the octave buttons, so C4 stays C4.
  void Note(int key, int velocity, int octaveShift = 0) {
    if ((sounding[key] >= 0) == (velocity > 0)) return;
    const int pitch = velocity ? key - (Plugin().CurrentChord().learning ? octaveShift : 0) : sounding[key];
    if (pitch < 0 || pitch > 127) return;
    sounding[key] = velocity ? pitch : -1;
    if (PlayStandaloneKey(pitch, velocity, true)) return;
    IMidiMsg msg;
    if (velocity) msg.MakeNoteOnMsg(pitch, velocity, 0);
    else msg.MakeNoteOffMsg(pitch, 0);
    GetDelegate()->SendMidiMsgFromUI(msg);
  }

  void Release() {
    Plugin().SetComparing(false);
    for (int key = 0; key < int(sounding.size()); ++key)
      if (sounding[key] >= 0) Note(key, 0);
    for (int id = 0; id < int(gestures.size()); ++id) {
      if (gestures[id]) GetDelegate()->EndInformHostOfParamChangeFromUI(id);
      gestures[id] = false;
    }
  }

  NSObject* pickerLifetime = [[NSObject alloc] init];
  void* nativeView = nullptr;
  juno::PresetBank bank;
  juno::Patch sentBaseline;
  std::string sentId, sentName;
  bool monitorVisible = false;
  juno::PlayMonitor::Mode monitorSource = juno::PlayMonitor::Env;
  uint64_t sentChord = 0;
  bool ready = false, visible = false, wide = false, browser = false;
  std::array<int, juno::parameters.size()> sent{};
  std::array<bool, juno::parameters.size()> gestures{};
  std::array<int, 128> sounding = [] {
    std::array<int, 128> silent;
    silent.fill(-1);
    return silent;
  }();
};
} // namespace

static SoftFocusView* PresetView(IGraphics* ui, bool create) {
  auto* view = static_cast<SoftFocusView*>(ui->GetControlWithTag(landscapeTag));
  if (!view && create) {
    const auto bounds = ui->GetBounds();
    view = new SoftFocusView(bounds);
    ui->AttachControl(view, landscapeTag);
  }
  return view;
}

void LayoutSoftFocusLandscape(IGraphics* ui) {
  const auto bounds = ui->GetBounds();
  const bool wide = bounds.W() >= 620 && bounds.W() > bounds.H() * 1.55f;
  if (auto* view = PresetView(ui, wide)) view->Show(bounds, wide);
}

void OpenSoftFocusPresets(IGraphics* ui) {
  PresetView(ui, true)->OpenBrowser();
}

bool TickSoftFocusMonitor(IGraphics* ui, unsigned ticks) {
  auto* view = PresetView(ui, false);
  if (!view || view->IsHidden()) return false;
  view->TickMonitor(ticks);
  return true;
}

bool IsStandaloneApp() {
  return [[NSBundle mainBundle].bundleIdentifier isEqualToString:@"com.hexsecs.AlphaJuno"];
}

void OpenStandaloneSettings(IGraphics* ui) {
  if (!IsStandaloneApp()) return;
  if (auto* presenter = PickerPresenter(ui))
    [NSNotificationCenter.defaultCenter postNotificationName:JunoOpenStandaloneSettings object:presenter];
}

void SetStandaloneKeyboard(id<AlphaDCOStandaloneKeyboard> keyboard) {
  standaloneKeyboard = keyboard;
}

bool PlayStandaloneKey(int key, int velocity, bool landscape) {
  auto keyboard = standaloneKeyboard;
  if (!keyboard) return false;
  [keyboard playKey:key velocity:velocity landscape:landscape];
  return true;
}
