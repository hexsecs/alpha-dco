#pragma once
#import <Foundation/Foundation.h>

#include "ToneSysEx.h"

// The app keeps 16 chords for recall, as the MKS-50 does. They belong to the player, not to a preset.
namespace juno {
using ChordSlots = std::array<ChordMemory, sysex::chordSlots>;
inline NSString* const chordSlotsKey = @"ChordMemories";

inline ChordSlots ReadChordSlots() {
  ChordSlots slots{};
  NSArray* saved = [NSUserDefaults.standardUserDefaults arrayForKey:chordSlotsKey];
  for (NSUInteger i = 0; i < saved.count && i < slots.size(); ++i) {
    if (![saved[i] isKindOfClass:NSNumber.class]) continue;
    auto chord = ChordMemory::unpack([saved[i] unsignedLongLongValue]);
    chord.enabled = chord.learning = false;
    if (chord.valid()) slots[i] = chord;
  }
  return slots;
}

inline void WriteChordSlots(const ChordSlots& slots) {
  NSMutableArray* saved = [NSMutableArray array];
  for (auto chord : slots) {
    chord.enabled = chord.learning = false;
    [saved addObject:@(chord.pack())];
  }
  [NSUserDefaults.standardUserDefaults setObject:saved forKey:chordSlotsKey];
}

// Add the chords of a SysEx file to empty slots, keeping their numbers where possible.
inline size_t FillChordSlots(const ChordSlots& incoming) {
  auto slots = ReadChordSlots();
  size_t added = 0;
  for (size_t i = 0; i < incoming.size(); ++i) {
    const auto& chord = incoming[i];
    if (!chord.count || std::any_of(slots.begin(), slots.end(), [&](const auto& slot) { return slot.sameShape(chord); }))
      continue;
    auto* slot = !slots[i].count ? &slots[i] :
      std::find_if(slots.begin(), slots.end(), [](const auto& item) { return !item.count; });
    if (slot == slots.end()) break;
    *slot = chord;
    ++added;
  }
  if (added) WriteChordSlots(slots);
  return added;
}
} // namespace juno

// The chord in use by the standalone instrument. Main thread only.
juno::ChordMemory StandaloneChord();
void SetStandaloneChord(const juno::ChordMemory& chord);
