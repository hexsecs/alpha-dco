#pragma once
#import <Foundation/Foundation.h>

#include "PresetSession.h"
#include "ToneSysEx.h"

namespace juno {
NSArray* PresetValues(const Patch& patch);
bool ReadPresetValues(id values, Patch& patch);

class PresetBank {
public:
  explicit PresetBank(NSURL* directory = nil);
  NSDictionary* read() const;
  // Mutations execute under a file lock and begin from the latest good snapshot.
  NSDictionary* edit(NSString* action, NSString* id, NSString* name, const Patch* patch) const;
  NSDictionary* importTones(const std::vector<sysex::Tone>& tones) const;

private:
  NSDictionary* update(NSString* action, NSString* id, NSString* name, const Patch* patch,
                       const std::vector<sysex::Tone>* tones) const;
  NSURL* directory;
};
} // namespace juno
