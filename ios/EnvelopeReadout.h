#pragma once

#include "Envelope.h"

namespace juno {
inline constexpr std::array<ParameterId, 4> envelopeTimeParameters{t1, t2, t3, t4};

inline double envelopeTimeReadoutSeconds(size_t stage, int value, int timeOffset = 0) {
  // At middle C the engine's key-follow rate is one.
  return envelopeTimeSeconds(value, static_cast<EnvelopeTime>(stage)) * envelopeTimeScale(timeOffset);
}
}
