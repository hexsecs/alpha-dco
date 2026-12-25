#import "IPlugAUPlayer.h"
#import "StandaloneMidiInput.h"
#import <UIKit/UIKit.h>
#include <cmath>
#if JUNO_VERIFY_STANDALONE_MIDI
#include <cstdlib>
extern void VerifyStandaloneMidiOnDevice(AVAudioEngine*, AUAudioUnit*);
#endif

@implementation IPlugAUPlayer {
  AVAudioEngine* engine;
  AVAudioUnit* instrument;
  StandaloneMidiInput* midi;
  bool interrupted;
  bool waitForActivation;
  bool sessionConfigured;
}

- (instancetype)initWithComponentType:(UInt32)unitComponentType {
  self = [super init];
  if (self) engine = [[AVAudioEngine alloc] init];
  return self;
}

- (void)loadAudioUnitWithComponentDescription:(AudioComponentDescription)description
                                    completion:(void (^)(void))completion {
  [AVAudioUnit instantiateWithComponentDescription:description options:0
      completionHandler:^(AVAudioUnit* unit, NSError* error) {
    dispatch_async(dispatch_get_main_queue(), ^{
      if (!unit) {
        NSLog(@"AlphaJuno Audio Unit could not load: %@", error);
        return;
      }
      self->instrument = unit;
      self.currentAudioUnit = unit.AUAudioUnit;
      [self->engine attachNode:unit];
      [self->engine connect:unit to:self->engine.mainMixerNode format:nil];
      self->midi = [[StandaloneMidiInput alloc] initWithAudioUnit:unit.AUAudioUnit];

      auto* center = [NSNotificationCenter defaultCenter];
      [center addObserver:self selector:@selector(interruption:) name:AVAudioSessionInterruptionNotification object:nil];
      [center addObserver:self selector:@selector(configurationChanged:)
                     name:AVAudioEngineConfigurationChangeNotification object:self->engine];
      [center addObserver:self selector:@selector(becameActive:)
                     name:UIApplicationDidBecomeActiveNotification object:nil];
      [self start];
      completion();
#if JUNO_VERIFY_STANDALONE_MIDI
      if (std::getenv("JUNO_VERIFY_MIDI") && self->engine.isRunning)
        VerifyStandaloneMidiOnDevice(self->engine, unit.AUAudioUnit);
#endif
    });
  }];
}

- (void)dealloc {
  [[NSNotificationCenter defaultCenter] removeObserver:self];
  [midi suspend];
  [engine stop];
}

- (void)start {
  if (interrupted || waitForActivation || !instrument || engine.isRunning) return;
  auto* session = [AVAudioSession sharedInstance];
  NSError* error = nil;
  if (!sessionConfigured) {
    if (![session setCategory:AVAudioSessionCategoryPlayback mode:AVAudioSessionModeDefault options:0 error:&error]) {
      NSLog(@"AlphaJuno audio session could not configure: %@", error);
      return;
    }
    [session setPreferredSampleRate:48000 error:nullptr];
    [session setPreferredIOBufferDuration:128.0 / 48000 error:nullptr];
    sessionConfigured = true;
  }
  if (![session setActive:YES error:&error]) {
    NSLog(@"AlphaJuno audio session could not start: %@", error);
    return;
  }

  [engine prepare];
  if (![engine startAndReturnError:&error]) {
    NSLog(@"AlphaJuno audio engine could not start: %@", error);
    return;
  }
  [midi resume];
  NSLog(@"AlphaJuno audio ready: %@, %.0f Hz, %ld frames",
        session.currentRoute.outputs.firstObject.portType, session.sampleRate,
        std::lround(session.IOBufferDuration * session.sampleRate));
}

- (void)interruption:(NSNotification*)notification {
  const auto type = [notification.userInfo[AVAudioSessionInterruptionTypeKey] unsignedIntegerValue];
  const auto options = [notification.userInfo[AVAudioSessionInterruptionOptionKey] unsignedIntegerValue];
  dispatch_async(dispatch_get_main_queue(), ^{
    self->interrupted = type == AVAudioSessionInterruptionTypeBegan;
    if (self->interrupted) {
      [self->midi suspend];
      [self->engine pause];
    } else {
      self->waitForActivation = !(options & AVAudioSessionInterruptionOptionShouldResume);
      [self start];
    }
  });
}

- (void)configurationChanged:(NSNotification*)notification {
  dispatch_async(dispatch_get_main_queue(), ^{
    if (self->engine.isRunning) return;
    [self->midi suspend];
    [self start];
  });
}

- (void)becameActive:(NSNotification*)notification {
  waitForActivation = false;
  [self start];
}

@end
