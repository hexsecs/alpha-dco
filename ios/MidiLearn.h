#pragma once

#include "Patch.h"

namespace juno {

// Owned by the standalone host and only accessed on its main queue.
class MidiLearn {
public:
  struct Binding {
    int channel = -1;
    int controller = -1;
  };

  struct Update {
    int parameter = -1;
    int value = 0;
    bool learned = false;
  };

  int armedParameter() const noexcept { return armed; }

  void arm(int parameter) noexcept { armed = validParameter(parameter) ? parameter : -1; }
  void cancel() noexcept { armed = -1; }

  Binding binding(int parameter) const noexcept {
    return validParameter(parameter) ? bindings[parameter] : Binding{};
  }

  bool assign(int parameter, int channel, int controller) noexcept {
    if (!validParameter(parameter) || !canLearn(channel, controller)) return false;
    const int previous = find(channel, controller);
    if (previous >= 0) bindings[previous] = {};
    bindings[parameter] = {channel, controller};
    return true;
  }

  bool remove(int parameter) noexcept {
    if (armed == parameter) cancel();
    if (binding(parameter).channel < 0) return false;
    bindings[parameter] = {};
    return true;
  }

  Update receive(int channel, int controller, int value) noexcept {
    if (!canLearn(channel, controller) || value < 0 || value > 127) return {};
    if (armed >= 0) {
      const int parameter = armed;
      assign(parameter, channel, controller);
      cancel();
      return {parameter, 0, true};
    }
    const int parameter = find(channel, controller);
    if (parameter < 0) return {};
    const auto& range = parameters[parameter];
    return {parameter, range.minimum + ((range.maximum - range.minimum) * value + 63) / 127, false};
  }

private:
  std::array<Binding, parameters.size()> bindings{};
  int armed = -1;

  static bool validParameter(int parameter) noexcept {
    return parameter >= 0 && parameter < static_cast<int>(parameters.size());
  }

  static bool canLearn(int channel, int controller) noexcept {
    // Sustain and channel mode messages retain their MIDI functions.
    return channel >= 0 && channel < 16 && controller >= 0 && controller < 120 && controller != 64;
  }

  int find(int channel, int controller) const noexcept {
    for (size_t i = 0; i < bindings.size(); ++i)
      if (bindings[i].channel == channel && bindings[i].controller == controller) return static_cast<int>(i);
    return -1;
  }
};

} // namespace juno
