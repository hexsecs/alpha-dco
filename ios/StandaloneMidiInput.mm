#import "StandaloneMidiInput.h"
#import <CoreMIDI/CoreMIDI.h>
#import <os/lock.h>

#include "StandaloneMidi.h"
#include <algorithm>
#include <atomic>
#include <memory>
#include <utility>
#include <vector>

namespace {
using juno::MidiMessage;
using Source = juno::StandaloneMidi::Source;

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
      if (bytes.first != 64 && bytes.first != 120 && bytes.first != 121 && bytes.first != 123) return;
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
  Source nextSource;
  std::unordered_map<MIDIEndpointRef, Source> connections;
  juno::StandaloneMidi router;
}

- (instancetype)initWithAudioUnit:(AUAudioUnit*)unit {
  self = [super init];
  if (!self) return nil;
  schedule = unit.scheduleMIDIEventBlock;
  inbox = std::make_shared<Inbox>();
  nextSource = 1;

  wake = dispatch_source_create(DISPATCH_SOURCE_TYPE_DATA_ADD, 0, 0, dispatch_get_main_queue());
  __weak StandaloneMidiInput* weakSelf = self;
  dispatch_source_set_event_handler(wake, ^{ [weakSelf drain]; });
  dispatch_activate(wake);

  const OSStatus clientStatus = MIDIClientCreateWithBlock(CFSTR("AlphaJuno"), &client,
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
  const OSStatus portStatus = MIDIInputPortCreateWithProtocol(client, CFSTR("AlphaJuno Input"),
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
  if (port) MIDIPortDispose(port);
  if (client) MIDIClientDispose(client);
  if (wake) dispatch_source_cancel(wake);
}

- (void)send:(MidiMessage)message {
  if (!schedule) return;
  const uint8_t bytes[]{message.status, message.first, message.second};
  schedule(AUEventSampleTimeImmediate, 0, message.size(), bytes);
}

- (void)suspend {
  if (!(inbox->epoch.load() & 1)) return;
  ++inbox->epoch;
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
      if (event.epoch == epoch) router.receive(event.source, event.bytes, send);
    }
  }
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
