#pragma once
#import <AudioToolbox/AudioToolbox.h>
#import "StandaloneKeyboard.h"

@interface StandaloneMidiInput : NSObject <AlphaDCOStandaloneKeyboard>

- (instancetype)initWithAudioUnit:(AUAudioUnit*)unit;
- (void)suspend;
- (void)resume;

@property(nonatomic, readonly) NSInteger armedParameter;
- (NSString*)mappingForParameter:(NSInteger)parameter;
- (void)learnParameter:(NSInteger)parameter;
- (void)cancelLearning;
- (void)removeMappingForParameter:(NSInteger)parameter;
- (int)valueOfParameter:(NSInteger)parameter;
- (void)setParameter:(NSInteger)parameter value:(int)value;

@end
