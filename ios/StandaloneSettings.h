#pragma once

#import <UIKit/UIKit.h>

@class StandaloneMidiInput;

inline NSString* const JunoOpenStandaloneSettings = @"AlphaJunoOpenStandaloneSettings";
inline NSString* const JunoMidiMappingsChanged = @"AlphaJunoMidiMappingsChanged";

void PresentStandaloneSettings(UIViewController* presenter, StandaloneMidiInput* midi);
