#pragma once
#import <Foundation/Foundation.h>

#include "PresetSession.h"
#include "ToneSysEx.h"
#include <optional>

namespace juno {
NSArray* PresetValues(const Patch& patch);
bool ReadPresetValues(id values, Patch& patch);

// MKS-50 patches carry glide, portamento, modulation sensitivity and a chord. False for other presets.
bool ReadPresetPerformance(NSDictionary* row, ChordMemory& chord);

struct BankProgram : PresetSession {
  bool performance = false;
};

class PresetBank {
public:
  explicit PresetBank(NSURL* directory = nil);
  NSDictionary* read() const;
  std::optional<BankProgram> program(const std::string& memoryToneId, int number) const;
  // Mutations execute under a file lock and begin from the latest good snapshot.
  NSDictionary* edit(NSString* action, NSString* presetId, NSString* name, const Patch* patch, id ids = nil) const;
  NSDictionary* importTones(const std::vector<sysex::Tone>& tones, NSString* name) const;

private:
  NSDictionary* update(NSString* action, NSString* presetId, NSString* name, const Patch* patch,
                       const std::vector<sysex::Tone>* tones, id ids) const;
  NSURL* directory;
};
} // namespace juno
