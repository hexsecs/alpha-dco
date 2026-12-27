#include "Plugin.h"
#include "public.sdk/source/main/pluginfactory.h"

BEGIN_FACTORY_DEF("Alpha DCO","https://hexsecs.github.io/alpha-dco/","")
DEF_CLASS2(INLINE_UID(0x8D3AF44C,0xF6154A35,0xB1B80713,0xA3C19A73),
           Steinberg::PClassInfo::kManyInstances,kVstAudioEffectClass,
           "Alpha DCO",0,"Instrument|Synth","0.1.0",kVstVersionString,alpha::Plugin::create)
END_FACTORY
