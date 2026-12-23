#pragma once

#import <Foundation/Foundation.h>
#include "ChordMemory.h"

// Implemented by the standalone host and used by the two embedded editors.
@protocol AlphaDCOStandaloneKeyboard <NSObject>
- (void)playKey:(int)key velocity:(int)velocity octaveShift:(int)shift landscape:(bool)landscape;
- (juno::ChordMemory::State)chordMemoryState;
- (void)recordChord;
- (void)cancelChordRecording;
- (void)enableChord:(bool)enabled;
@end

void SetStandaloneKeyboard(id<AlphaDCOStandaloneKeyboard> keyboard);
