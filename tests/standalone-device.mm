#import <AVFoundation/AVFoundation.h>
#import <CoreMIDI/CoreMIDI.h>
#include "Patch.h"
#include <algorithm>
#include <atomic>
#include <initializer_list>
#include <cmath>
#include <cstdio>
#include <memory>

namespace {
struct DeviceCheck {
  MIDIClientRef client = 0;
  MIDIEndpointRef source = 0;
  std::atomic<float> peak{0};

  bool connect() {
    if (!client && MIDIClientCreate(CFSTR("AlphaJuno verification"), nullptr, nullptr, &client) != noErr)
      return false;
    return MIDISourceCreateWithProtocol(client, CFSTR("AlphaJuno verification source"),
                                        kMIDIProtocol_1_0, &source) == noErr;
  }

  void send(std::initializer_list<UInt32> words) const {
    MIDIEventList events{};
    const auto* packet = MIDIEventListAdd(&events, sizeof(events), MIDIEventListInit(&events, kMIDIProtocol_1_0),
                                          0, words.size(), words.begin());
    if (packet) MIDIReceivedEventList(source, &events);
  }

  void disconnect() {
    if (source) MIDIEndpointDispose(source);
    source = 0;
  }

  ~DeviceCheck() {
    disconnect();
    if (client) MIDIClientDispose(client);
  }
};

void After(double seconds, dispatch_block_t work) {
  dispatch_after(dispatch_time(DISPATCH_TIME_NOW, static_cast<int64_t>(seconds * NSEC_PER_SEC)),
                 dispatch_get_main_queue(), work);
}

void Interrupt(AVAudioSessionInterruptionType type) {
  [[NSNotificationCenter defaultCenter] postNotificationName:AVAudioSessionInterruptionNotification
      object:[AVAudioSession sharedInstance]
      userInfo:@{AVAudioSessionInterruptionTypeKey: @(type),
                 AVAudioSessionInterruptionOptionKey: @(AVAudioSessionInterruptionOptionShouldResume)}];
}
} // namespace

void VerifyStandaloneMidiOnDevice(AVAudioEngine* engine, AUAudioUnit* instrument) {
  const auto check = std::make_shared<DeviceCheck>();
  if (!check->connect()) {
    std::fprintf(stderr, "AlphaJuno device check FAIL: virtual MIDI source creation\n");
    return;
  }
  // Keep the disconnect check independent of the selected tone's release tail.
  AUParameter* release = [instrument.parameterTree parameterWithAddress:juno::t4];
  const AUValue savedRelease = release.value;
  release.value = 0;

  [engine.mainMixerNode installTapOnBus:0 bufferSize:512 format:nil
      block:^(AVAudioPCMBuffer* buffer, AVAudioTime*) {
    if (!buffer.floatChannelData) return;
    float peak = 0;
    const auto* samples = buffer.floatChannelData[0];
    for (AVAudioFrameCount i = 0; i < buffer.frameLength; ++i) peak = std::max(peak, std::abs(samples[i]));
    float previous = check->peak.load(std::memory_order_relaxed);
    while (peak > previous && !check->peak.compare_exchange_weak(previous, peak, std::memory_order_relaxed)) {}
  }];

  // Use the same Core MIDI input path as a USB/Bluetooth controller. The
  // synthetic endpoint is confined to this opt-in development check.
  After(.55, ^{
    check->send({MIDI1UPControlChange(0, 0, 64, 127), MIDI1UPNoteOn(0, 0, 69, 103),
                 MIDI1UPNoteOff(0, 0, 69, 0)});
  });
  After(.95, ^{
    std::fprintf(stderr, "AlphaJuno device check %s: Core MIDI note under sustain, peak %.6f\n",
                 check->peak.load() > .001 ? "PASS" : "FAIL", check->peak.load());
    check->disconnect();
  });
  After(1.6, ^{ check->peak.store(0); });
  After(1.85, ^{
    std::fprintf(stderr, "AlphaJuno device check %s: silence after disconnect, peak %.6f\n",
                 check->peak.load() < .00001 ? "PASS" : "FAIL", check->peak.load());
    release.value = savedRelease;
    Interrupt(AVAudioSessionInterruptionTypeBegan);
  });
  After(2.1, ^{
    std::fprintf(stderr, "AlphaJuno device check %s: engine paused on interruption notification\n",
                 engine.isRunning ? "FAIL" : "PASS");
    Interrupt(AVAudioSessionInterruptionTypeEnded);
  });
  After(2.4, ^{
    std::fprintf(stderr, "AlphaJuno device check %s: engine resumed on interruption notification\n",
                 engine.isRunning ? "PASS" : "FAIL");
    const bool connected = check->connect();
    std::fprintf(stderr, "AlphaJuno device check %s: replacement Core MIDI source created\n", connected ? "PASS" : "FAIL");
    check->peak.store(0);
  });
  After(2.65, ^{ if (check->source) check->send({MIDI1UPNoteOn(0, 0, 72, 103)}); });
  After(3.1, ^{
    std::fprintf(stderr, "AlphaJuno device check %s: MIDI playback after resume, peak %.6f\n",
                 check->peak.load() > .001 ? "PASS" : "FAIL", check->peak.load());
    [engine.mainMixerNode removeTapOnBus:0];
    if (check->source) check->send({MIDI1UPProgramChange(0, 0, 65)});
  });
  AUParameter* cutoff = [instrument.parameterTree parameterWithAddress:juno::cutoff];
  After(3.5, ^{
    std::fprintf(stderr, "AlphaJuno device check %s: Program Change loaded Sub Transit, cutoff %.0f\n",
                 cutoff.value == 44 ? "PASS" : "FAIL", cutoff.value);
    if (check->source) check->send({MIDI1UPProgramChange(0, 0, 127)});
  });
  After(3.9, ^{
    std::fprintf(stderr, "AlphaJuno device check %s: out-of-range Program Change preserved tone\n",
                 cutoff.value == 44 ? "PASS" : "FAIL");
    check->disconnect();
  });
}
