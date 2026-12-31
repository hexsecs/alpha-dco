#import "StandaloneSettings.h"
#import "StandaloneMidiInput.h"
#import <CoreAudioKit/CABTMIDICentralViewController.h>

#include "ChordSlots.h"
#include <cstdlib>

namespace {
UIColor* Paper() { return [UIColor colorWithRed:243/255.0 green:242/255.0 blue:235/255.0 alpha:1]; }
UIColor* Ink() { return [UIColor colorWithRed:36/255.0 green:38/255.0 blue:34/255.0 alpha:1]; }

void StyleTable(UITableView* table) {
  table.backgroundColor = Paper();
  table.rowHeight = UITableViewAutomaticDimension;
  table.estimatedRowHeight = 50;
}

UITableViewCell* SettingsCell(UITableView* table, NSString* key) {
  auto* cell = [table dequeueReusableCellWithIdentifier:key];
  if (!cell) cell = [[UITableViewCell alloc] initWithStyle:UITableViewCellStyleSubtitle reuseIdentifier:key];
  cell.backgroundColor = UIColor.whiteColor;
  cell.textLabel.textColor = Ink();
  cell.detailTextLabel.textColor = UIColor.darkGrayColor;
  cell.textLabel.adjustsFontForContentSizeCategory = YES;
  cell.detailTextLabel.adjustsFontForContentSizeCategory = YES;
  cell.textLabel.font = [UIFont preferredFontForTextStyle:UIFontTextStyleBody];
  cell.detailTextLabel.font = [UIFont preferredFontForTextStyle:UIFontTextStyleSubheadline];
  return cell;
}

using namespace juno;
constexpr ParameterId play[] {brilliance, envelopeTime, modulationRate, modulationDepth, glide, portamento,
  modulationSensitivity};
constexpr ParameterId oscillator[] {dcoRange, bendRange, pulseWave, sawWave, subWave, subLevel, noiseLevel, pulseWidth,
  pwmRate, dcoLfoDepth, dcoEnvelopeMode, dcoEnvelopeDepth, dcoAftertouch, lfoRate, lfoDelay};
constexpr ParameterId filter[] {cutoff, resonance, hpf, vcfEnvelopeMode, vcfEnvelopeDepth, vcfLfoDepth, vcfKeyFollow, vcfAftertouch};
constexpr ParameterId amplifier[] {vcaLevel, vcaEnvelopeMode, vcaAftertouch, chorus, chorusRate};
constexpr ParameterId tuning[] {masterTune, transpose, patchVolume, keyShift, detune};
constexpr ParameterId envelope[] {t1, l1, t2, l2, t3, l3, t4, envelopeKeyFollow};

struct Section {
  const char* name;
  const ParameterId* ids;
  size_t count;
};

constexpr Section sections[] {
  {"Play", play, std::size(play)}, {"Oscillator", oscillator, std::size(oscillator)},
  {"Filter", filter, std::size(filter)}, {"Amp / FX", amplifier, std::size(amplifier)},
  {"Envelope", envelope, std::size(envelope)}, {"Tuning and Patch", tuning, std::size(tuning)}
};
static_assert(std::size(play) + std::size(oscillator) + std::size(filter) +
              std::size(amplifier) + std::size(envelope) + std::size(tuning) == parameters.size());

NSString* ParameterName(NSInteger id) {
  return [NSString stringWithUTF8String:parameters[id].name];
}

ParameterId ParameterAt(NSIndexPath* path) {
  return sections[path.section].ids[path.row];
}
} // namespace

@interface AlphaJunoLearnController : UITableViewController
- (instancetype)initWithMidi:(StandaloneMidiInput*)midi;
@end

@implementation AlphaJunoLearnController {
  StandaloneMidiInput* midi;
}

- (instancetype)initWithMidi:(StandaloneMidiInput*)input {
  self = [super initWithStyle:UITableViewStyleInsetGrouped];
  if (self) {
    midi = input;
    self.title = @"MIDI Learn";
  }
  return self;
}

- (void)viewDidLoad {
  [super viewDidLoad];
  StyleTable(self.tableView);
  [NSNotificationCenter.defaultCenter addObserver:self selector:@selector(mappingsChanged:)
      name:JunoMidiMappingsChanged object:midi];
  [self refresh];
}

- (void)viewWillDisappear:(BOOL)animated {
  [super viewWillDisappear:animated];
  [midi cancelLearning];
}

- (void)mappingsChanged:(NSNotification*)notice { [self refresh]; }

- (void)refresh {
  const NSInteger armed = midi.armedParameter;
  self.navigationItem.prompt = armed >= 0
    ? [NSString stringWithFormat:@"Move a MIDI control for %@", ParameterName(armed)]
    : @"Choose a parameter, then move a MIDI control.";
  if (armed < 0) self.navigationItem.rightBarButtonItem = nil;
  else if (!self.navigationItem.rightBarButtonItem)
    self.navigationItem.rightBarButtonItem = [[UIBarButtonItem alloc] initWithTitle:@"Cancel Learn"
      style:UIBarButtonItemStylePlain target:self action:@selector(cancelLearning)];
  [self.tableView reloadData];
}

- (void)cancelLearning { [midi cancelLearning]; }

- (NSInteger)numberOfSectionsInTableView:(UITableView*)table { return std::size(sections); }
- (NSInteger)tableView:(UITableView*)table numberOfRowsInSection:(NSInteger)section {
  return sections[section].count;
}
- (NSString*)tableView:(UITableView*)table titleForHeaderInSection:(NSInteger)section {
  return [NSString stringWithUTF8String:sections[section].name];
}
- (NSString*)tableView:(UITableView*)table titleForFooterInSection:(NSInteger)section {
  return section == 0 ? @"Swipe a mapping left to remove it." : nil;
}

- (UITableViewCell*)tableView:(UITableView*)table cellForRowAtIndexPath:(NSIndexPath*)path {
  auto* cell = SettingsCell(table, @"Mapping");
  const auto id = ParameterAt(path);
  cell.textLabel.text = ParameterName(id);
  cell.detailTextLabel.text = id == midi.armedParameter ? @"Waiting for MIDI CC…" :
    [midi mappingForParameter:id] ?: @"Unassigned";
  cell.accessoryType = id == midi.armedParameter ? UITableViewCellAccessoryCheckmark : UITableViewCellAccessoryNone;
  return cell;
}

- (void)tableView:(UITableView*)table didSelectRowAtIndexPath:(NSIndexPath*)path {
  [table deselectRowAtIndexPath:path animated:YES];
  const auto id = ParameterAt(path);
  if (id == midi.armedParameter) [midi cancelLearning];
  else [midi learnParameter:id];
}

- (BOOL)tableView:(UITableView*)table canEditRowAtIndexPath:(NSIndexPath*)path {
  return [midi mappingForParameter:ParameterAt(path)] != nil;
}
- (NSString*)tableView:(UITableView*)table titleForDeleteConfirmationButtonForRowAtIndexPath:(NSIndexPath*)path {
  return @"Remove";
}
- (void)tableView:(UITableView*)table commitEditingStyle:(UITableViewCellEditingStyle)style
   forRowAtIndexPath:(NSIndexPath*)path {
  if (style == UITableViewCellEditingStyleDelete) [midi removeMappingForParameter:ParameterAt(path)];
}
@end

// Instrument tuning, then the settings that the current sound carries.
@interface AlphaJunoTuningController : UITableViewController
- (instancetype)initWithMidi:(StandaloneMidiInput*)midi;
@end

@implementation AlphaJunoTuningController {
  StandaloneMidiInput* midi;
}

- (instancetype)initWithMidi:(StandaloneMidiInput*)input {
  self = [super initWithStyle:UITableViewStyleInsetGrouped];
  if (self) {
    midi = input;
    self.title = @"Tuning";
  }
  return self;
}

- (void)viewDidLoad {
  [super viewDidLoad];
  StyleTable(self.tableView);
  self.navigationItem.rightBarButtonItem = [[UIBarButtonItem alloc] initWithTitle:@"Reset"
    style:UIBarButtonItemStylePlain target:self action:@selector(resetTuning)];
}

- (void)resetTuning {
  for (const auto id : tuning) [midi setParameter:id value:parameters[id].initial];
  [self.tableView reloadData];
}

- (NSInteger)numberOfSectionsInTableView:(UITableView*)table { return 2; }
- (NSInteger)tableView:(UITableView*)table numberOfRowsInSection:(NSInteger)section { return section == 0 ? 2 : 3; }
- (NSString*)tableView:(UITableView*)table titleForHeaderInSection:(NSInteger)section {
  return section == 0 ? @"Instrument" : @"This Sound";
}
- (NSString*)tableView:(UITableView*)table titleForFooterInSection:(NSInteger)section {
  return section == 0 ? @"These stay the same when you change presets."
                      : @"These are saved with your preset. MKS-50 patches set them on import.";
}

- (NSString*)valueText:(NSInteger)parameter {
  const int value = [midi valueOfParameter:parameter];
  if (parameter == masterTune) return [NSString stringWithFormat:@"A4 = %.1f Hz", tuningHz(value)];
  if (parameter == patchVolume) return [NSString stringWithFormat:@"%d", value];
  if (parameter == detune) return [NSString stringWithFormat:@"%+d (%+.0f cents)", value, 25. * value / 63];
  return [NSString stringWithFormat:@"%+d semitone%@", value, std::abs(value) == 1 ? @"" : @"s"];
}

- (UITableViewCell*)tableView:(UITableView*)table cellForRowAtIndexPath:(NSIndexPath*)path {
  auto* cell = SettingsCell(table, @"Tuning");
  const auto id = tuning[path.section * 2 + path.row];
  cell.textLabel.text = ParameterName(id);
  cell.detailTextLabel.text = [self valueText:id];
  cell.selectionStyle = UITableViewCellSelectionStyleNone;
  auto* stepper = [[UIStepper alloc] init];
  stepper.minimumValue = parameters[id].minimum;
  stepper.maximumValue = parameters[id].maximum;
  stepper.value = [midi valueOfParameter:id];
  stepper.tag = id;
  stepper.accessibilityLabel = ParameterName(id);
  stepper.accessibilityValue = cell.detailTextLabel.text;
  [stepper addTarget:self action:@selector(stepped:) forControlEvents:UIControlEventValueChanged];
  cell.accessoryView = stepper;
  return cell;
}

- (void)stepped:(UIStepper*)stepper {
  [midi setParameter:stepper.tag value:static_cast<int>(stepper.value)];
  // Reloading the row would interrupt a held stepper.
  for (UITableViewCell* cell in self.tableView.visibleCells)
    if (cell.accessoryView == stepper) cell.detailTextLabel.text = [self valueText:stepper.tag];
  stepper.accessibilityValue = [self valueText:stepper.tag];
}
@end

@interface AlphaJunoChordController : UITableViewController
@end

@implementation AlphaJunoChordController

- (instancetype)init {
  self = [super initWithStyle:UITableViewStyleInsetGrouped];
  if (self) self.title = @"Chord Memories";
  return self;
}

- (void)viewDidLoad {
  [super viewDidLoad];
  StyleTable(self.tableView);
}

- (NSInteger)tableView:(UITableView*)table numberOfRowsInSection:(NSInteger)section { return sysex::chordSlots; }
- (NSString*)tableView:(UITableView*)table titleForHeaderInSection:(NSInteger)section {
  const auto current = StandaloneChord();
  return !current.count ? @"No chord in use" :
    [NSString stringWithFormat:@"In use: %s", chordNames(current, true).c_str()];
}
- (NSString*)tableView:(UITableView*)table titleForFooterInSection:(NSInteger)section {
  return @"Importing an MKS-50 file adds its chords to empty memories.";
}

- (UITableViewCell*)tableView:(UITableView*)table cellForRowAtIndexPath:(NSIndexPath*)path {
  auto* cell = SettingsCell(table, @"Chord");
  const auto chord = ReadChordSlots()[path.row];
  cell.textLabel.text = [NSString stringWithFormat:@"Chord %ld", static_cast<long>(path.row + 1)];
  cell.detailTextLabel.text = chord.count ? [NSString stringWithUTF8String:chordNames(chord, true).c_str()] : @"Empty";
  return cell;
}

- (void)store:(const ChordMemory&)chord at:(NSInteger)row {
  auto slots = ReadChordSlots();
  slots[row] = chord;
  WriteChordSlots(slots);
  [self.tableView reloadData];
}

- (void)tableView:(UITableView*)table didSelectRowAtIndexPath:(NSIndexPath*)path {
  [table deselectRowAtIndexPath:path animated:YES];
  const auto chord = ReadChordSlots()[path.row];
  const auto current = StandaloneChord();
  const NSInteger row = path.row;
  auto* sheet = [UIAlertController alertControllerWithTitle:[NSString stringWithFormat:@"Chord %ld", static_cast<long>(row + 1)]
    message:nil preferredStyle:UIAlertControllerStyleActionSheet];
  const auto add = [sheet](NSString* title, UIAlertActionStyle style, void (^action)(UIAlertAction*)) {
    [sheet addAction:[UIAlertAction actionWithTitle:title style:style handler:action]];
  };
  if (chord.count) add(@"Use This Chord", UIAlertActionStyleDefault, ^(UIAlertAction*) {
    auto next = chord;
    next.enabled = true;
    SetStandaloneChord(next);
    [self.tableView reloadData];
  });
  if (current.count) add(chord.count ? @"Replace with Chord in Use" : @"Store Chord in Use",
      chord.count ? UIAlertActionStyleDestructive : UIAlertActionStyleDefault, ^(UIAlertAction*) {
    [self store:current at:row];
  });
  if (chord.count) add(@"Clear", UIAlertActionStyleDestructive, ^(UIAlertAction*) { [self store:ChordMemory{} at:row]; });
  if (!sheet.actions.count) sheet.message = @"Learn a chord with the Chord button first, then store it here.";
  add(@"Cancel", UIAlertActionStyleCancel, nil);
  UIView* cell = [table cellForRowAtIndexPath:path];
  sheet.popoverPresentationController.sourceView = cell ?: self.view;
  sheet.popoverPresentationController.sourceRect = (cell ?: self.view).bounds;
  [self presentViewController:sheet animated:YES completion:nil];
}
@end

@interface AlphaJunoSettingsController : UITableViewController
- (instancetype)initWithMidi:(StandaloneMidiInput*)midi;
@end

@implementation AlphaJunoSettingsController {
  StandaloneMidiInput* midi;
}

- (instancetype)initWithMidi:(StandaloneMidiInput*)input {
  self = [super initWithStyle:UITableViewStyleInsetGrouped];
  if (self) {
    midi = input;
    self.title = @"Settings";
  }
  return self;
}

- (void)viewDidLoad {
  [super viewDidLoad];
  StyleTable(self.tableView);
  self.navigationItem.rightBarButtonItem = [[UIBarButtonItem alloc]
    initWithBarButtonSystemItem:UIBarButtonSystemItemDone target:self action:@selector(closeSettings)];
}

- (void)closeSettings { [self dismissViewControllerAnimated:YES completion:nil]; }

- (NSInteger)numberOfSectionsInTableView:(UITableView*)table { return 2; }
- (NSInteger)tableView:(UITableView*)table numberOfRowsInSection:(NSInteger)section { return 2; }
- (NSString*)tableView:(UITableView*)table titleForHeaderInSection:(NSInteger)section {
  return section == 0 ? @"Instrument" : @"MIDI";
}

- (UITableViewCell*)tableView:(UITableView*)table cellForRowAtIndexPath:(NSIndexPath*)path {
  auto* cell = SettingsCell(table, @"Settings");
  const auto index = path.section * 2 + path.row;
  cell.textLabel.text = @[@"Tuning", @"Chord Memories", @"Bluetooth MIDI", @"MIDI Learn"][index];
  cell.detailTextLabel.text = @[@"Master tune, transpose and patch settings", @"Store and recall 16 chords",
                                @"Connect a wireless controller", @"Assign knobs and faders"][index];
  cell.accessoryType = UITableViewCellAccessoryDisclosureIndicator;
  return cell;
}

- (void)tableView:(UITableView*)table didSelectRowAtIndexPath:(NSIndexPath*)path {
  [table deselectRowAtIndexPath:path animated:YES];
  if (path.section == 0) {
    UIViewController* next = path.row == 0 ? [[AlphaJunoTuningController alloc] initWithMidi:midi]
                                           : [[AlphaJunoChordController alloc] init];
    [self.navigationController pushViewController:next animated:YES];
  } else if (path.row == 0) {
    auto* picker = [[CABTMIDICentralViewController alloc] init];
    picker.title = @"Bluetooth MIDI";
    [self.navigationController pushViewController:picker animated:YES];
  } else {
    [self.navigationController pushViewController:[[AlphaJunoLearnController alloc] initWithMidi:midi] animated:YES];
  }
}
@end

void PresentStandaloneSettings(UIViewController* presenter, StandaloneMidiInput* midi) {
  if (presenter.presentedViewController) return;
  auto* settings = [[AlphaJunoSettingsController alloc] initWithMidi:midi];
  auto* navigation = [[UINavigationController alloc] initWithRootViewController:settings];
  navigation.overrideUserInterfaceStyle = UIUserInterfaceStyleLight;
  navigation.view.tintColor = Ink();
  auto* appearance = [[UINavigationBarAppearance alloc] init];
  [appearance configureWithOpaqueBackground];
  appearance.backgroundColor = Paper();
  navigation.navigationBar.standardAppearance = appearance;
  navigation.navigationBar.scrollEdgeAppearance = appearance;
  navigation.modalPresentationStyle = UIModalPresentationFullScreen;
  [presenter presentViewController:navigation animated:YES completion:nil];
}
