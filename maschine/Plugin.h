#pragma once
#include "Monitor.h"
#include "public.sdk/source/vst/vstsinglecomponenteffect.h"
#include "pluginterfaces/base/ibstream.h"
#include "pluginterfaces/base/ustring.h"
#include "pluginterfaces/vst/ivstevents.h"
#include "pluginterfaces/vst/ivstmidicontrollers.h"
#include "pluginterfaces/vst/ivstparameterchanges.h"
#include <atomic>
#include <cstdio>

namespace alpha {
using namespace Steinberg;
using namespace Steinberg::Vst;

// The controller and audio thread never share mutable Patch or Voice objects.
// One writer per snapshot. Only the non-realtime reader retries a busy copy.
struct Snapshot {
  std::atomic<unsigned> sequence{0};
  std::array<std::atomic<uint8_t>,Panel::State{}.size()> data{};
  static_assert(std::atomic<unsigned>::is_always_lock_free && std::atomic<uint8_t>::is_always_lock_free);
  void store(const Panel& panel) {
    auto bytes=panel.save();
    ++sequence;
    for(size_t i=0;i<bytes.size();++i) data[i]=bytes[i];
    ++sequence;
  }
  bool read(Panel::State& bytes,unsigned version) const {
    if(version&1) return false;
    for(size_t i=0;i<bytes.size();++i) bytes[i]=data[i];
    return sequence.load()==version;
  }
};

class Plugin final : public SingleComponentEffect, public IMidiMapping {
  Voice voice;
  Monitor monitor;
  Library library;
  Panel audio;
  Snapshot published, incoming;
  std::atomic<unsigned> applied{0};
  struct Controller { ParamID id; int number; const TChar* name; double initial; };
  static constexpr Controller controllers[]={
    {56,kPitchBend,STR16("Pitch bend"),.5}, {57,kCtrlModWheel,STR16("Mod wheel"),0},
    {58,kAfterTouch,STR16("Pressure"),0}, {59,kCtrlSustainOnOff,STR16("Sustain"),0},
    {64,kCtrlVolume,STR16("Volume"),1}, {65,kCtrlExpression,STR16("Expression"),1},
    {66,kCtrlPortaTime,STR16("Portamento time"),0}, {67,kCtrlPortaOnOff,STR16("Portamento switch"),0}
  };
  static_assert(controllers[0].id==firstController && controllers[7].id==idLimit-1);

  void syncController(const Panel& p) {
    for(int id:slots) {
      int key=canonical(id);
      SingleComponentEffect::setParamNormalized(id,normalize(key,p.get(key)));
    }
  }
  void setChord() {
    auto next=audio.shape;
    next.enabled=audio.get(chord)==1;
    next.learning=audio.get(chord)==2;
    voice.setChord(next);
  }
  // The voice stops learning when every key is up. Keep the chord and listen for another.
  bool learned() {
    if(audio.get(chord)!=2 || voice.chordMemory().learning) return false;
    const auto& heard=voice.chordMemory();
    ChordMemory shape;
    for(unsigned i=0;i<heard.count;++i) {
      const int note=heard.notes[i]-12*audio.get(octave);
      if(note>=0 && note<128) shape.add(note);
    }
    if(shape.count) audio.shape=shape;
    setChord();
    return shape.count>0;
  }
  void resetVoice() {
    setChord();
    voice.setPatch(audio.patch);
    voice.setMonophonic(audio.get(mono) && !audio.get(chord));
    voice.reset(processSetup.sampleRate);
    monitor.reset();
  }
  void restorePending() {
    unsigned version=incoming.sequence.load();
    Panel::State bytes;
    if(version!=applied.load() && incoming.read(bytes,version) && audio.restore(bytes.data(),bytes.size())) {
      resetVoice();
      published.store(audio);
      applied=version;
    }
  }
  void event(const Event& e) {
    int channel,key,velocity;
    bool on;
    if(e.type==Event::kNoteOnEvent) {
      channel=e.noteOn.channel;
      key=e.noteOn.pitch;
      velocity=plainVelocity(e.noteOn.velocity);
      on=velocity>0;
    } else if(e.type==Event::kNoteOffEvent) {
      channel=e.noteOff.channel;
      key=e.noteOff.pitch;
      velocity=0;
      on=false;
    } else if(e.type==Event::kPolyPressureEvent) {
      channel=e.polyPressure.channel;
      key=e.polyPressure.pitch;
      velocity=plainVelocity(e.polyPressure.pressure);
      on=false;
    } else return;
    if(channel<0 || channel>15 || key<0 || key>127) return;
    int status=e.type==Event::kPolyPressureEvent?0xa0:on?0x90:0x80;
    const int shifted=key+12*audio.get(octave);
    voice.midi(0,status|channel,shifted,velocity);
  }
  static int plainVelocity(float value) {
    return std::isfinite(value)?int(std::lround(127*std::clamp(value,0.f,1.f))):0;
  }
  void controller(int number,double value) {
    int x=int(std::lround(value*127)),bend=int(std::lround(value*16383));
    for(int ch=0;ch<16;++ch) {
      switch(number) {
        case kPitchBend: voice.midi(0,0xe0|ch,bend&127,bend>>7); break;
        case kAfterTouch: voice.midi(0,0xd0|ch,x,0); break;
        default: voice.midi(0,0xb0|ch,number,x);
      }
    }
  }
  struct Queue {
    IParamValueQueue* source=nullptr;
    int32 frame=0,point=0;
    double x=0;
    void advance() {
      while(point<source->getPointCount()) {
        if(source->getPoint(point++,frame,x)==kResultOk && std::isfinite(x)) {
          x=std::clamp(x,0.,1.);
          return;
        }
      }
      source=nullptr;
    }
  };
public:
  static FUnknown* create(void*) { return static_cast<IAudioProcessor*>(new Plugin); }
  REFCOUNT_METHODS(SingleComponentEffect)
  tresult PLUGIN_API queryInterface(const TUID iid,void** obj) override {
    QUERY_INTERFACE(iid,obj,IMidiMapping::iid,IMidiMapping)
    return SingleComponentEffect::queryInterface(iid,obj);
  }
  tresult PLUGIN_API initialize(FUnknown* context) override {
    auto r=SingleComponentEffect::initialize(context);
    if(r!=kResultOk) return r;
    // The instrument must still play if the card can't be read.
    try { library.load(Library::folder()); } catch (...) {}
    audio.library=&library;
    addEventInput(STR16("Pads"));
    addAudioOutput(STR16("Stereo"),SpeakerArr::kStereo);
    for(int id:slots) {
      auto p=spec(canonical(id));
      char name[80];
      std::snprintf(name,sizeof name,"%s%s",p.name,canonical(id)!=id?" (link)":"");
      String128 title;
      UString(title,128).fromAscii(name);
      auto param=new RangeParameter(title,id,nullptr,p.minimum,p.maximum,p.initial,p.maximum-p.minimum);
      param->setPrecision(0);
      parameters.addParameter(param);
    }
    for(const auto& c:controllers)
      parameters.addParameter(c.name,nullptr,0,c.initial,ParameterInfo::kIsHidden|ParameterInfo::kIsReadOnly,c.id);
    published.store(audio);
    syncController(audio);
    return kResultOk;
  }
  tresult PLUGIN_API getMidiControllerAssignment(int32 bus,int16 ch,CtrlNumber number,ParamID& id) override {
    if(bus==0 && ch>=0 && ch<16)
      for(const auto& c:controllers) if(c.number==number) { id=c.id; return kResultOk; }
    return kResultFalse;
  }
  tresult PLUGIN_API getParamStringByValue(ParamID id,ParamValue x,String128 str) override {
    if(!std::isfinite(x)) return kInvalidArgument;
    if(!isControl(id)) return SingleComponentEffect::getParamStringByValue(id,x,str);
    int key=canonical(id),n=plain(key,x);
    const char* env[]={"Normal","Inverse","Dyn +","Dyn -"};
    const char* amp[]={"Env","Gate","Env dyn","Gate dyn"};
    const char* range[]={"4'","8'","16'","32'"};
    char buffer[40];
    const char* value=buffer;
    switch(key) {
      case bank:
        if(n<factoryBanks) std::snprintf(buffer,sizeof buffer,"%c",'A'+n);
        else std::snprintf(buffer,sizeof buffer,"I%d",n-factoryBanks+1);
        break;
      case tone: {
        // The panel takes the name from this text.
        Panel shown;
        shown.library=&library;
        shown.put(bank,plain(bank,getParamNormalized(bank)));
        shown.put(tone,n);
        std::snprintf(buffer,sizeof buffer,"%02d %.27s",n+1,shown.name());
        break;
      }
      case firstLateId: std::snprintf(buffer,sizeof buffer,"%.1f Hz",tuningHz(n)); break;
      case mono: value=n?"Mono":"Poly"; break;
      case chord: value=n==2?"Learn":n?"On":"Off"; break;
      case chorus: case portamento: value=n?"On":"Off"; break;
      case dcoRange: value=range[n]; break;
      case dcoEnvelopeMode: case vcfEnvelopeMode: value=key==vcfEnvelopeMode && n==3?"Dyn only":env[n]; break;
      case vcaEnvelopeMode: value=amp[n]; break;
      default: std::snprintf(buffer,sizeof buffer,key>=pulseWave && key<=subWave?"%02d":"%d",n);
    }
    UString(str,128).fromAscii(value);
    return kResultOk;
  }
  tresult PLUGIN_API setParamNormalized(ParamID id,double x) override {
    if(!std::isfinite(x)) return kInvalidArgument;
    if(!isControl(id)) return SingleComponentEffect::setParamNormalized(id,x);
    int key=canonical(id);
    if((key==bank || key==tone) && plain(key,x)!=plain(key,getParamNormalized(id))) {
      Panel next;
      next.library=&library;
      for(int other:slots)
        if(canonical(other)==other) next.put(other,plain(other,getParamNormalized(other)));
      next.set(key,plain(key,x));
      syncController(next);
    } else {
      for(int other:slots) if(canonical(other)==key) SingleComponentEffect::setParamNormalized(other,x);
    }
    return kResultOk;
  }
  tresult PLUGIN_API setBusArrangements(SpeakerArrangement*,int32 ins,SpeakerArrangement* out,int32 outs) override {
    return !ins && outs==1 && out && *out==SpeakerArr::kStereo?kResultOk:kResultFalse;
  }
  tresult PLUGIN_API setActive(TBool active) override {
    if(active) { restorePending(); resetVoice(); monitor.start(); }
    else monitor.stop();
    return kResultOk;
  }
  tresult PLUGIN_API setProcessing(TBool running) override {
    if(!running) resetVoice();
    return kResultOk;
  }
  uint32 PLUGIN_API getTailSamples() override { return kInfiniteTail; }
  tresult PLUGIN_API getState(IBStream* stream) override {
    if(!stream) return kInvalidArgument;
    Panel::State bytes;
    auto& source=incoming.sequence.load()!=applied.load()?incoming:published;
    while(!source.read(bytes,source.sequence.load())) {}
    int32 n=0;
    return stream->write(bytes.data(),bytes.size(),&n)==kResultOk && n==bytes.size()?kResultOk:kResultFalse;
  }
  tresult PLUGIN_API setState(IBStream* stream) override {
    if(!stream) return kInvalidArgument;
    Panel::State bytes;
    Panel next;
    int32 n=0;
    if(stream->read(bytes.data(),bytes.size(),&n)!=kResultOk || n<0 || !next.restore(bytes.data(),n))
      return kResultFalse;
    incoming.store(next);
    syncController(next);
    return kResultOk;
  }
  tresult PLUGIN_API process(ProcessData& data) override {
    restorePending();
    Queue queues[idLimit]{};
    int nextChange=data.numSamples+1;
    if(auto in=data.inputParameterChanges) {
      for(int i=0;i<in->getParameterCount();++i) {
        auto q=in->getParameterData(i);
        if(!q || q->getParameterId()>=std::size(queues)) continue;
        auto& cursor=queues[q->getParameterId()];
        cursor.source=q;
        cursor.advance();
        if(cursor.source) nextChange=std::min(nextChange,cursor.frame);
      }
    }
    int eventIndex=0;
    Event e{};
    auto nextEvent=[&] {
      return data.inputEvents && eventIndex<data.inputEvents->getEventCount()
        && data.inputEvents->getEvent(eventIndex++,e)==kResultOk;
    };
    bool pending=nextEvent();
    auto out=data.numOutputs && data.outputs?data.outputs:nullptr;
    if(out && (data.symbolicSampleSize!=kSample32 || out->numChannels!=2 ||
       !out->channelBuffers32 || !out->channelBuffers32[0] || !out->channelBuffers32[1])) out=nullptr;
    if(out) out->silenceFlags=0;
    bool dirty=false;
    for(int frame=0;frame<std::max(1,data.numSamples);++frame) {
      if(frame>=nextChange) {
        nextChange=data.numSamples+1;
        auto old=audio;
        // Select the factory tone first. Explicit edits at this offset win.
        bool touched[idLimit]{};
        for(int id:slots) {
          auto& q=queues[id];
          while(q.source && q.frame<=frame) {
            int key=canonical(id);
            touched[id]=true;
            audio.set(key,plain(key,q.x));
            q.advance();
          }
          if(q.source) nextChange=std::min(nextChange,q.frame);
        }
        if(audio.extra!=old.extra || !(audio.patch==old.patch)) {
          dirty=true;
          if(audio.get(mono)!=old.get(mono) || audio.get(chord)!=old.get(chord) ||
             audio.get(octave)!=old.get(octave)) resetVoice();
          else if(audio.get(chord) && !audio.shape.sameShape(old.shape)) resetVoice();
          else voice.setPatch(audio.patch);
          if(auto changes=data.outputParameterChanges) {
            for(int id:slots) {
              int key=canonical(id);
              if(touched[id] || old.get(key)==audio.get(key)) continue;
              int32 index=0;
              if(auto q=changes->addParameterData(id,index))
                q->addPoint(frame,normalize(key,audio.get(key)),index);
            }
          }
        }
        for(const auto& c:controllers) {
          auto& q=queues[c.id];
          while(q.source && q.frame<=frame) { controller(c.number,q.x); q.advance(); }
          if(q.source) nextChange=std::min(nextChange,q.frame);
        }
      }
      while(pending && e.sampleOffset<=frame) { event(e); pending=nextEvent(); }
      if(frame<data.numSamples) {
        const auto sample=voice.tickStereo();
        dirty|=learned();
        monitor.push(float(.5*(sample.left+sample.right)));
        if(out) {
          out->channelBuffers32[0][frame]=float(sample.left);
          out->channelBuffers32[1][frame]=float(sample.right);
        }
      }
    }
    if(data.numSamples>0) monitor.publish(voice,audio.patch,processSetup.sampleRate);
    if(dirty) published.store(audio);
    return kResultOk;
  }
};
} // namespace alpha
