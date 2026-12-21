#pragma once
#import <AudioToolbox/AudioToolbox.h>

@interface StandaloneMidiInput : NSObject

- (instancetype)initWithAudioUnit:(AUAudioUnit*)unit;
- (void)suspend;
- (void)resume;

@property(nonatomic, readonly) NSInteger armedParameter;
- (NSString*)mappingForParameter:(NSInteger)parameter;
- (void)learnParameter:(NSInteger)parameter;
- (void)cancelLearning;
- (void)removeMappingForParameter:(NSInteger)parameter;

@end
