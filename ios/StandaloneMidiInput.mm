#import "StandaloneMidiInput.h"
#import "StandaloneSettings.h"
#import <CoreMIDI/CoreMIDI.h>
#import <os/lock.h>

#include "MidiLearn.h"
#include "StandaloneMidi.h"
#include "config.h"
#include <algorithm>
#include <atomic>
#include <memory>
#include <utility>
#include <vector>

namespace {
constexpr juno::StandaloneMidi::Source portraitKeys = 1, landscapeKeys = 2;
NSString* const chordKey = @"StandaloneChordMemory";

using juno::MidiMessage;
using Source = juno::StandaloneMidi::Source;
NSString* const mappingKey = @"MidiLearnMappingsV1";

int StoredIndex(id value, int limit) {
  if (![value isKindOfClass:NSNumber.class] || CFGetTypeID((__bridge CFTypeRef)value) == CFBooleanGetTypeID())
    return -1;
  const double number = [value doubleValue];
  if (!(number >= 0 && number < limit) || number != [value intValue]) return -1;
  return static_cast<int>(number);
}

struct Event {
  Source source;
  uint32_t epoch;
  MidiMessage bytes;
};

struct Batch {
  std::array<Event, 512> events{};
  size_t count = 0;
};

struct Inbox {
  os_unfair_lock lock = OS_UNFAIR_LOCK_INIT;
  Batch batches[2];
  Batch* incoming = &batches[0];
  Batch* outgoing = &batches[1];
  std::atomic<uint32_t> epoch{0};
  std::atomic<bool> overflow{false};
};

struct ReceiveContext {
  Batch& batch;
  Source source;
  uint32_t epoch;
  bool overflow = false;
};

void Visit(void* context, MIDITimeStamp, MIDIUniversalMessage message) {
  if (message.type != kMIDIMessageTypeChannelVoice1) return;
  const auto& voice = message.channelVoice1;
  MidiMessage bytes{static_cast<uint8_t>((voice.status << 4) | voice.channel), 0, 0};
  switch (voice.status) {
    case kMIDICVStatusNoteOff:
    case kMIDICVStatusNoteOn:
      bytes.first = voice.note.number;
      bytes.second = voice.note.velocity;
      break;
    case kMIDICVStatusPolyPressure:
      bytes.first = voice.polyPressure.noteNumber;
      bytes.second = voice.polyPressure.pressure;
      break;
    case kMIDICVStatusControlChange:
      bytes.first = voice.controlChange.index;
      bytes.second = voice.controlChange.data;
      break;
    case kMIDICVStatusProgramChange:
      bytes.first = voice.program;
      break;
    case kMIDICVStatusChannelPressure:
      bytes.first = voice.channelPressure;
      break;
    case kMIDICVStatusPitchBend:
      bytes.first = voice.pitchBend & 127;
      bytes.second = (voice.pitchBend >> 7) & 127;
      break;
    default: return;
  }
  auto& receiver = *static_cast<ReceiveContext*>(context);
  auto& batch = receiver.batch;
  if (batch.count == batch.events.size()) receiver.overflow = true;
  else batch.events[batch.count++] = {receiver.source, receiver.epoch, bytes};
}
} // namespace

@implementation StandaloneMidiInput {
  MIDIClientRef client;
  MIDIPortRef port;
  dispatch_source_t wake;
  std::shared_ptr<Inbox> inbox;
  AUScheduleMIDIEventBlock schedule;
  AUParameterTree* parameterTree;
  Source nextSource;
  std::unordered_map<MIDIEndpointRef, Source> connections;
  juno::StandaloneMidi router;
  juno::MidiLearn mappings;
  juno::ChordMemory::Chord storedChord;
}

- (instancetype)initWithAudioUnit:(AUAudioUnit*)unit {
  self = [super init];
  if (!self) return nil;
  schedule = unit.scheduleMIDIEventBlock;
  parameterTree = unit.parameterTree;
  for (id row in [NSUserDefaults.standardUserDefaults arrayForKey:mappingKey]) {
    if (![row isKindOfClass:NSDictionary.class]) continue;
    mappings.assign(StoredIndex(row[@"parameter"], juno::parameters.size()),
                    StoredIndex(row[@"channel"], 16), StoredIndex(row[@"controller"], 120));
  }
  [NSNotificationCenter.defaultCenter addObserver:self selector:@selector(openSettings:)
      name:JunoOpenStandaloneSettings object:nil];
  inbox = std::make_shared<Inbox>();
  nextSource = landscapeKeys + 1;
  router.connect(portraitKeys);
  router.connect(landscapeKeys);
  NSArray* savedChord = [NSUserDefaults.standardUserDefaults arrayForKey:chordKey];
  if (savedChord.count && savedChord.count <= juno::ChordMemory::maxNotes) {
    juno::ChordMemory::Chord chord;
    for (id value in savedChord)
      chord.notes[chord.count++] = static_cast<uint8_t>(StoredIndex(value, 128));
    if (router.chord.restore(chord)) storedChord = chord;
  }
  SetStandaloneKeyboard(self);

  wake = dispatch_source_create(DISPATCH_SOURCE_TYPE_DATA_ADD, 0, 0, dispatch_get_main_queue());
  __weak StandaloneMidiInput* weakSelf = self;
  dispatch_source_set_event_handler(wake, ^{ [weakSelf drain]; });
  dispatch_activate(wake);

  const OSStatus clientStatus = MIDIClientCreateWithBlock(CFSTR(PLUG_NAME), &client,
      ^(const MIDINotification* notification) {
    switch (notification->messageID) {
      case kMIDIMsgSetupChanged:
      case kMIDIMsgObjectAdded:
      case kMIDIMsgObjectRemoved:
      case kMIDIMsgPropertyChanged: {
        dispatch_async(dispatch_get_main_queue(), ^{ [weakSelf updateSources]; });
        break;
      }
      default: break;
    }
  });
  if (clientStatus != noErr) {
    NSLog(@"AlphaJuno MIDI client error: %d", clientStatus);
    return self;
  }

  const auto queue = inbox;
  const auto signal = wake;
  const OSStatus portStatus = MIDIInputPortCreateWithProtocol(client, CFSTR(PLUG_NAME " Input"),
      kMIDIProtocol_1_0, &port, ^(const MIDIEventList* list, void* connection) {
    const uint32_t epoch = queue->epoch.load();
    if (!(epoch & 1)) return;
    // Core MIDI owns this thread. If it cannot enqueue immediately, request
    // recovery on the main queue instead of blocking or dropping a note-off.
    if (os_unfair_lock_trylock(&queue->lock)) {
      ReceiveContext context{*queue->incoming, reinterpret_cast<Source>(connection), epoch};
      MIDIEventListForEachEvent(list, Visit, &context);
      if (context.overflow) queue->overflow.store(true);
      os_unfair_lock_unlock(&queue->lock);
    } else {
      queue->overflow.store(true);
    }
    dispatch_source_merge_data(signal, 1);
  });
  if (portStatus != noErr) NSLog(@"AlphaJuno MIDI input error: %d", portStatus);
  if (port) NSLog(@"AlphaJuno Core MIDI input ready");
  [self updateSources];
  return self;
}

- (void)dealloc {
  [NSNotificationCenter.defaultCenter removeObserver:self];
  if (port) MIDIPortDispose(port);
  if (client) MIDIClientDispose(client);
  if (wake) dispatch_source_cancel(wake);
}

- (void)openSettings:(NSNotification*)notice {
  UIViewController* presenter = notice.object;
  if ([presenter isKindOfClass:UIViewController.class]) PresentStandaloneSettings(presenter, self);
}

- (NSInteger)armedParameter { return mappings.armedParameter(); }

- (NSString*)mappingForParameter:(NSInteger)parameter {
  const auto binding = mappings.binding(static_cast<int>(parameter));
  if (binding.channel < 0) return nil;
  return [NSString stringWithFormat:@"Ch %d · CC %d", binding.channel + 1, binding.controller];
}

- (void)learnParameter:(NSInteger)parameter {
  mappings.arm(static_cast<int>(parameter));
  [self notifyMappingsChanged];
}

- (void)cancelLearning {
  if (mappings.armedParameter() < 0) return;
  mappings.cancel();
  [self notifyMappingsChanged];
}

- (void)removeMappingForParameter:(NSInteger)parameter {
  if (mappings.remove(static_cast<int>(parameter))) [self storeMappings];
  [self notifyMappingsChanged];
}

- (void)notifyMappingsChanged {
  [NSNotificationCenter.defaultCenter postNotificationName:JunoMidiMappingsChanged object:self];
}

- (void)storeMappings {
  NSMutableArray* saved = [NSMutableArray array];
  for (int parameter = 0; parameter < static_cast<int>(juno::parameters.size()); ++parameter) {
    const auto binding = mappings.binding(parameter);
    if (binding.channel >= 0)
      [saved addObject:@{@"parameter":@(parameter), @"channel":@(binding.channel), @"controller":@(binding.controller)}];
  }
  [NSUserDefaults.standardUserDefaults setObject:saved forKey:mappingKey];
}

- (void)send:(MidiMessage)message {
  if (!schedule) return;
  const uint8_t bytes[]{message.status, message.first, message.second};
  schedule(AUEventSampleTimeImmediate, 0, message.size(), bytes);
}

- (void)playKey:(int)key velocity:(int)velocity octaveShift:(int)shift landscape:(bool)landscape {
  if (!(inbox->epoch.load() & 1)) return;
  router.receive(landscape ? landscapeKeys : portraitKeys,
                 {static_cast<uint8_t>(velocity ? 0x90 : 0x80),
                  static_cast<uint8_t>(key), static_cast<uint8_t>(velocity)},
                 [self](MidiMessage bytes) { [self send:bytes]; }, shift);
  [self saveChordIfChanged];
}

- (juno::ChordMemory::State)chordMemoryState { return router.chord.state(); }
- (void)recordChord { router.chord.arm(); }
- (void)cancelChordRecording { router.chord.cancel(); }
- (void)enableChord:(bool)enabled { router.chord.setEnabled(enabled); }

- (void)saveChordIfChanged {
  const auto& chord = router.chord.saved();
  if (storedChord == chord) return;
  storedChord = chord;
  NSMutableArray* notes = [NSMutableArray arrayWithCapacity:chord.count];
  for (unsigned i = 0; i < chord.count; ++i) [notes addObject:@(chord.notes[i])];
  [NSUserDefaults.standardUserDefaults setObject:notes forKey:chordKey];
}

- (void)suspend {
  if (!(inbox->epoch.load() & 1)) return;
  ++inbox->epoch;
  [self cancelLearning];
  router.panic([self](MidiMessage bytes) { [self send:bytes]; });
}

- (void)resume {
  if (inbox->epoch.load() & 1) return;
  // Clear touch notes too, even if interruption suspended the render thread
  // before its last batch of note-offs could run.
  router.panic([self](MidiMessage bytes) { [self send:bytes]; });
  ++inbox->epoch;
}

- (void)drain {
  os_unfair_lock_lock(&inbox->lock);
  std::swap(inbox->incoming, inbox->outgoing);
  os_unfair_lock_unlock(&inbox->lock);

  const auto epoch = inbox->epoch.load();
  const auto send = [self](MidiMessage bytes) { [self send:bytes]; };
  const bool overflow = inbox->overflow.exchange(false);
  if ((epoch & 1) && overflow) {
    inbox->epoch.fetch_add(2);
    router.panic(send);
  } else if (epoch & 1) {
    const auto& batch = *inbox->outgoing;
    for (size_t i = 0; i < batch.count; ++i) {
      const auto& event = batch.events[i];
      if (event.epoch != epoch) continue;
      const auto bytes = event.bytes;
      if ((bytes.status & 0xf0) == 0xb0 && router.connected(event.source)) {
        const auto update = mappings.receive(bytes.status & 15, bytes.first, bytes.second);
        if (update.learned) {
          [self storeMappings];
          [self notifyMappingsChanged];
        } else if (update.parameter >= 0) {
          AUParameter* parameter = [parameterTree parameterWithAddress:update.parameter];
          if (parameter.value != update.value) parameter.value = update.value;
        }
      }
      router.receive(event.source, bytes, send);
    }
  }
  [self saveChordIfChanged];
  inbox->outgoing->count = 0;
}

- (void)updateSources {
  if (!port) return;
  std::vector<MIDIEndpointRef> available;
  const ItemCount count = MIDIGetNumberOfSources();
  for (ItemCount index = 0; index < count; ++index) {
    const MIDIEndpointRef endpoint = MIDIGetSource(index);
    if (!endpoint) continue;
    SInt32 offline = 0;
    if (MIDIObjectGetIntegerProperty(endpoint, kMIDIPropertyOffline, &offline) == noErr && offline) continue;
    available.push_back(endpoint);
  }

  for (auto found = connections.begin(); found != connections.end();) {
    if (std::find(available.begin(), available.end(), found->first) != available.end()) {
      ++found;
      continue;
    }
    MIDIPortDisconnectSource(port, found->first);
    router.disconnect(found->second, [self](MidiMessage bytes) { [self send:bytes]; });
    found = connections.erase(found);
    NSLog(@"AlphaJuno MIDI source disconnected");
  }

  for (const auto endpoint : available) {
    if (connections.count(endpoint)) continue;
    const auto source = nextSource++;
    const auto status = MIDIPortConnectSource(port, endpoint, reinterpret_cast<void*>(source));
    if (status == noErr) {
      connections.emplace(endpoint, source);
      router.connect(source);
      NSLog(@"AlphaJuno MIDI source connected");
    } else NSLog(@"AlphaJuno MIDI connect error: %d", status);
  }
}

@end
