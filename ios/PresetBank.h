#pragma once
#import <Foundation/Foundation.h>

#include "PresetSession.h"

namespace juno {
NSArray* PresetValues(const Patch& patch);
bool ReadPresetValues(id values, Patch& patch);

class PresetBank {
public:
  explicit PresetBank(NSURL* directory = nil);
  NSDictionary* read() const;
  // Mutations execute under a file lock and begin from the latest good snapshot.
  NSDictionary* edit(NSString* action, NSString* id, NSString* name, const Patch* patch) const;

private:
  NSURL* directory;
};
} // namespace juno
