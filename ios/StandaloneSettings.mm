#import "StandaloneSettings.h"
#import "StandaloneMidiInput.h"
#import <CoreAudioKit/CABTMIDICentralViewController.h>

#include "Patch.h"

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
constexpr ParameterId envelope[] {t1, l1, t2, l2, t3, l3, t4, envelopeKeyFollow};

struct Section {
  const char* name;
  const ParameterId* ids;
  size_t count;
};

constexpr Section sections[] {
  {"Play", play, std::size(play)}, {"Oscillator", oscillator, std::size(oscillator)},
  {"Filter", filter, std::size(filter)}, {"Amp / FX", amplifier, std::size(amplifier)},
  {"Envelope", envelope, std::size(envelope)}
};
static_assert(std::size(play) + std::size(oscillator) + std::size(filter) +
              std::size(amplifier) + std::size(envelope) == parameters.size());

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

- (NSInteger)tableView:(UITableView*)table numberOfRowsInSection:(NSInteger)section { return 2; }
- (NSString*)tableView:(UITableView*)table titleForHeaderInSection:(NSInteger)section { return @"MIDI"; }

- (UITableViewCell*)tableView:(UITableView*)table cellForRowAtIndexPath:(NSIndexPath*)path {
  auto* cell = SettingsCell(table, @"Settings");
  cell.textLabel.text = path.row == 0 ? @"Bluetooth MIDI" : @"MIDI Learn";
  cell.detailTextLabel.text = path.row == 0 ? @"Connect a wireless controller" : @"Assign knobs and faders";
  cell.accessoryType = UITableViewCellAccessoryDisclosureIndicator;
  return cell;
}

- (void)tableView:(UITableView*)table didSelectRowAtIndexPath:(NSIndexPath*)path {
  [table deselectRowAtIndexPath:path animated:YES];
  if (path.row == 0) {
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
