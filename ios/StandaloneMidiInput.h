#pragma once
#import <AudioToolbox/AudioToolbox.h>

@interface StandaloneMidiInput : NSObject

- (instancetype)initWithAudioUnit:(AUAudioUnit*)unit;
- (void)suspend;
- (void)resume;

@end
