#pragma once

#include "ChordMemory.h"
#include <array>
#include <bitset>
#include <cstdint>
#include <unordered_map>

namespace juno {
// The standalone host owns each input source's keys and pedal. The Audio Unit
// sees an ordinary MIDI stream and remains unaware of device connections.
class StandaloneMidi {
public:
  using Source = uintptr_t;

  ChordMemory chord;

  void connect(Source source) { sources.try_emplace(source); }
  bool connected(Source source) const { return sources.count(source) != 0; }

  template<class Send>
  void receive(Source source, MidiMessage message, const Send& output, int octaveShift = 0) {
    auto found = sources.find(source);
    if (found == sources.end() || message.first >= 128 || message.second >= 128) return;
    const auto send = [&](MidiMessage bytes) { chord.route(bytes, output); };
    const int index = message.status & 15;
    auto& channel = found->second[index];
    const auto key = message.first;
    switch (message.status & 0xf0) {
      case 0x90:
        if (message.second) {
          channel.held.set(key);
          if (!channel.sounding.test(key)) {
            channel.sounding.set(key);
            ++owners[index][key];
          }
          send(message);
          break;
        }
        [[fallthrough]];
      case 0x80:
        channel.held.reset(key);
        if (!channel.sustain) release(channel, index, key, send);
        break;
      case 0xa0:
        if (channel.sounding.test(key)) send(message);
        break;
      case 0xc0:
        send(message);
        break;
      case 0xd0:
      case 0xe0:
        channel.expression = true;
        send(message);
        break;
      case 0xb0:
        if (key == 1 || key == 5 || key == 65) {
          channel.expression = true;
          send(message);
        } else if (key == 64) {
          channel.sustain = message.second >= 64;
          if (!channel.sustain) releaseUnheld(channel, index, send);
        } else if (key == 120 || key == 123) {
          channel.held.reset();
          if (key == 120 || !channel.sustain) releaseUnheld(channel, index, send);
        } else if (key == 121) {
          channel.sustain = false;
          releaseUnheld(channel, index, send);
          resetExpression(index, send);
          channel.expression = false;
        }
        break;
    }
    chord.observe(source, message, octaveShift);
  }

  template<class Send>
  void disconnect(Source source, const Send& output) {
    auto found = sources.find(source);
    if (found == sources.end()) return;
    chord.cancelSource(source);
    const auto send = [&](MidiMessage bytes) { chord.route(bytes, output); };
    for (int index = 0; index < 16; ++index) {
      auto& channel = found->second[index];
      channel.held.reset();
      releaseUnheld(channel, index, send);
      if (!channel.expression) continue;
      bool remaining = false;
      for (const auto& other : sources)
        if (other.first != source &&
            (other.second[index].expression || other.second[index].sounding.any())) remaining = true;
      if (!remaining) resetExpression(index, send);
    }
    sources.erase(found);
  }

  template<class Send>
  void panic(const Send& send) {
    chord.panic();
    owners = {};
    for (auto& source : sources) source.second = {};
    for (int channel = 0; channel < 16; ++channel) {
      send({static_cast<uint8_t>(0xb0 | channel), 64, 0});
      send({static_cast<uint8_t>(0xb0 | channel), 120, 0});
      resetExpression(channel, send);
    }
  }

private:
  struct Channel {
    std::bitset<128> held, sounding;
    bool sustain = false, expression = false;
  };

  std::unordered_map<Source, std::array<Channel, 16>> sources;
  std::array<std::array<unsigned, 128>, 16> owners{};

  template<class Send>
  void release(Channel& channel, int index, uint8_t key, const Send& send) {
    if (!channel.sounding.test(key)) return;
    channel.sounding.reset(key);
    if (--owners[index][key] == 0) send({static_cast<uint8_t>(0x80 | index), key, 0});
  }

  template<class Send>
  void releaseUnheld(Channel& channel, int index, const Send& send) {
    const auto released = channel.sounding & ~channel.held;
    if (released.none()) return;
    for (int key = 0; key < 128; ++key)
      if (released.test(key)) release(channel, index, static_cast<uint8_t>(key), send);
  }

  template<class Send>
  static void resetExpression(int channel, const Send& send) {
    send({static_cast<uint8_t>(0xb0 | channel), 121, 0});
  }
};
} // namespace juno
