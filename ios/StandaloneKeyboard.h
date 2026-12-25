#pragma once

#import <Foundation/Foundation.h>

// Implemented by the standalone host and used by the two embedded editors.
@protocol AlphaDCOStandaloneKeyboard <NSObject>
- (void)playKey:(int)key velocity:(int)velocity landscape:(bool)landscape;
@end

void SetStandaloneKeyboard(id<AlphaDCOStandaloneKeyboard> keyboard);
