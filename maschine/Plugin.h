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
  ChordMemory memory;
  Panel audio;
  Snapshot published, incoming;
  std::atomic<unsigned> applied{0};
  static constexpr int controllers[]={kPitchBend,kCtrlModWheel,kAfterTouch,kCtrlSustainOnOff};

  void syncController(const Panel& p) {
    for(int id:slots) {
      int key=canonical(id);
      SingleComponentEffect::setParamNormalized(id,normalize(key,p.get(key)));
    }
  }
  void resetVoice() {
    memory.panic();
    memory.restore(audio.shape);
    memory.setEnabled(audio.get(chord)==1);
    if(audio.get(chord)==2) memory.arm();
    voice.setPatch(audio.patch);
    voice.setMonophonic(audio.get(mono) && !audio.get(chord));
    voice.reset(processSetup.sampleRate);
    monitor.reset();
  }
  void restorePending() {
    unsigned version=incoming.sequence.load();
    Panel::State bytes;
    if(version!=applied.load() && incoming.read(bytes,version) && audio.restore(bytes)) {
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
    MidiMessage msg{uint8_t(status|channel),uint8_t(key),uint8_t(velocity)};
    if(audio.get(chord)==2) {
      memory.observe(1,msg,0);
      if(memory.state()==ChordMemory::On) {
        audio.shape=memory.saved();
        memory.arm();
        published.store(audio);
      }
    }
    const int shift=12*audio.get(octave)+audio.get(transpose);
    memory.route(msg,[&](MidiMessage note) {
      voice.midi(0,note.status,note.first+shift,note.second);
    });
  }
  static int plainVelocity(float value) {
    return std::isfinite(value)?int(std::lround(127*std::clamp(value,0.f,1.f))):0;
  }
  void controller(int id,double value) {
    int x=int(std::lround(value*127)),bend=int(std::lround(value*16383));
    for(int ch=0;ch<16;++ch) {
      switch(controllers[id-size]) {
        case kPitchBend: voice.midi(0,0xe0|ch,bend&127,bend>>7); break;
        case kAfterTouch: voice.midi(0,0xd0|ch,x,0); break;
        default: voice.midi(0,0xb0|ch,controllers[id-size],x);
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
    addEventInput(STR16("Pads"));
    addAudioOutput(STR16("Stereo"),SpeakerArr::kStereo);
    for(int id:slots) {
      auto p=spec(canonical(id));
      char name[80];
      std::snprintf(name,sizeof name,"%s%s",p.name,id>=count?" (link)":"");
      String128 title;
      UString(title,128).fromAscii(name);
      auto param=new RangeParameter(title,id,nullptr,p.minimum,p.maximum,p.initial,p.maximum-p.minimum);
      param->setPrecision(0);
      parameters.addParameter(param);
    }
    const TChar* labels[]={STR16("Pitch bend"),STR16("Mod wheel"),STR16("Pressure"),STR16("Sustain")};
    for(int i=0;i<4;++i)
      parameters.addParameter(labels[i],nullptr,0,i?0.:.5,ParameterInfo::kIsHidden|ParameterInfo::kIsReadOnly,size+i);
    published.store(audio);
    syncController(audio);
    return kResultOk;
  }
  tresult PLUGIN_API getMidiControllerAssignment(int32 bus,int16 ch,CtrlNumber number,ParamID& id) override {
    if(bus==0 && ch>=0 && ch<16)
      for(int i=0;i<4;++i) if(controllers[i]==number) { id=size+i; return kResultOk; }
    return kResultFalse;
  }
  tresult PLUGIN_API getParamStringByValue(ParamID id,ParamValue x,String128 str) override {
    if(!std::isfinite(x)) return kInvalidArgument;
    if(id>=size) return SingleComponentEffect::getParamStringByValue(id,x,str);
    int key=canonical(id),n=plain(key,x);
    const char* env[]={"Normal","Inverse","Dyn +","Dyn -"};
    const char* amp[]={"Env","Gate","Env dyn","Gate dyn"};
    const char* range[]={"4'","8'","16'","32'"};
    char buffer[24];
    const char* value=buffer;
    switch(key) {
      case bank: value=n?"B":"A"; break;
      case tone: std::snprintf(buffer,sizeof buffer,"%02d",n+1); break;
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
    if(id>=size) return SingleComponentEffect::setParamNormalized(id,x);
    int key=canonical(id);
    if((key==bank || key==tone) && plain(key,x)!=plain(key,getParamNormalized(id))) {
      Panel next;
      for(int i=0;i<count;++i) {
        int n=plain(i,getParamNormalized(i));
        if(i<bank) next.patch.set(i,n);
        else next.extra[i-bank]=n;
      }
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
    if(stream->read(bytes.data(),bytes.size(),&n)!=kResultOk || n!=bytes.size() || !next.restore(bytes))
      return kResultFalse;
    incoming.store(next);
    syncController(next);
    return kResultOk;
  }
  tresult PLUGIN_API process(ProcessData& data) override {
    restorePending();
    Queue queues[size+4]{};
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
        bool touched[size]{};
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
             audio.get(octave)!=old.get(octave) || audio.get(transpose)!=old.get(transpose)) resetVoice();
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
        for(int id=size;id<size+4;++id) {
          auto& q=queues[id];
          while(q.source && q.frame<=frame) { controller(id,q.x); q.advance(); }
          if(q.source) nextChange=std::min(nextChange,q.frame);
        }
      }
      while(pending && e.sampleOffset<=frame) { event(e); pending=nextEvent(); }
      if(frame<data.numSamples) {
        const auto sample=voice.tickStereo();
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
