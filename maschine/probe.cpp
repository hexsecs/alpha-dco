// Exercise the actual SD bundle through the public interfaces, not a second synth.
#include "Panel.h"
#include "public.sdk/source/common/memorystream.h"
#include "public.sdk/source/vst/hosting/eventlist.h"
#include "public.sdk/source/vst/hosting/parameterchanges.h"
#include "pluginterfaces/vst/ivsteditcontroller.h"
#include "pluginterfaces/vst/ivstaudioprocessor.h"
#include <dlfcn.h>
#include <unistd.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>
using namespace Steinberg;
using namespace Steinberg::Vst;
#define CHECK(x) do { if(!(x)) { std::fprintf(stderr,"Failure at %d: %s\n",__LINE__,#x); std::exit(1); } } while(false)

void run(IPluginFactory* factory,double rate) {
  PClassInfo info{};
  CHECK(factory->getClassInfo(0,&info)==kResultOk);
  IComponent* c=nullptr;
  CHECK(factory->createInstance(info.cid,IComponent::iid,(void**)&c)==kResultOk);
  CHECK(c->initialize(nullptr)==kResultOk);
  FUnknownPtr<IAudioProcessor> processor(c);
  FUnknownPtr<IEditController> edit(c);
  CHECK(processor && edit);
  for(int i=0;i<alpha::size;i++) {
    ParameterInfo p{};
    CHECK(edit->getParameterInfo(i,p)==kResultOk && p.id==alpha::slots[i]);
    CHECK(p.stepCount==alpha::spec(alpha::canonical(p.id)).maximum-alpha::spec(alpha::canonical(p.id)).minimum);
  }
  constexpr int frames=512;
  ProcessSetup setup{kRealtime,kSample32,frames,rate};
  CHECK(processor->setupProcessing(setup)==kResultOk);
  CHECK(c->setActive(true)==kResultOk && processor->setProcessing(true)==kResultOk);
  ParameterChanges changes(60);
  EventList events;
  AudioBusBuffers bus;
  float left[frames]{},right[frames]{};
  float* buffers[]={left,right};
  bus.numChannels=2;
  bus.channelBuffers32=buffers;
  ProcessData data;
  data.numOutputs=1;
  data.outputs=&bus;
  data.numSamples=frames;
  data.inputEvents=&events;
  data.inputParameterChanges=&changes;
  auto set=[&](int id,int x,int sample=0) {
    int32 index=0;
    auto q=changes.addParameterData(id,index);
    CHECK(q && q->addPoint(sample,alpha::normalize(alpha::canonical(id),x),index)==kResultOk);
  };
  auto render=[&] {
    CHECK(processor->process(data)==kResultOk);
    changes.clearQueue();
    events.clear();
    double sum=0;
    for(int i=0;i<frames;++i) {
      CHECK(std::isfinite(left[i]) && std::isfinite(right[i]));
      sum+=left[i]*left[i]+right[i]*right[i];
    }
    return sum;
  };
  auto save=[&] {
    MemoryStream s;
    alpha::Panel::State bytes;
    CHECK(c->getState(&s)==kResultOk && s.getSize()==bytes.size());
    std::memcpy(bytes.data(),s.getData(),bytes.size());
    return bytes;
  };
  // Hold six notes in a long attack and release before L1. Poll real packets
  // from the worker while rendering successive blocks, including FFT history.
  set(juno::t1,105);
  set(juno::t4,92);
  set(juno::envelopeKeyFollow,0);
  set(juno::cutoff,109);
  auto six=[&](bool on) {
    for(int pitch:{48,55,60,64,67,72}) {
      Event note{};
      if(on) {
        note.type=Event::kNoteOnEvent;
        note.noteOn.pitch=pitch;
        note.noteOn.velocity=.8f;
      } else {
        note.type=Event::kNoteOffEvent;
        note.noteOff.pitch=pitch;
      }
      events.addEvent(note);
    }
  };
  auto waitFrame=[&](int stage) {
    for(int block=0;block<160;++block) {
      render();
      usleep(5000);
      std::array<unsigned char,123> packet{};
      FILE* f=std::fopen("/dev/shm/alpha-dco-live-v1","rb");
      if(!f) continue;
      const auto n=std::fread(packet.data(),1,packet.size(),f);
      std::fclose(f);
      if(n!=packet.size() || packet[6]!=109 || packet[13]!=105) continue;
      CHECK(!std::memcmp(packet.data(),"ADC\1",4));
      bool all=true;
      for(int i=0;i<6;++i) all&=packet[21+2*i]==stage;
      auto peak=*std::max_element(packet.begin()+33,packet.end());
      if(all && peak>5 && packet[22]>0) {
        CHECK(peak<=84);
        std::printf("%.0f Hz: 6 voices stage %d, progress %u/255, peak %u/84\n",
                    rate,stage,unsigned(packet[22]),unsigned(peak));
        return;
      }
    }
    CHECK(false);
  };
  six(true);
  waitFrame(1);
  six(false);
  waitFrame(5);
  CHECK(processor->setProcessing(false)==kResultOk && processor->setProcessing(true)==kResultOk);
  for(int i=0;i<16;++i) set(alpha::slots[i+16],alpha::spec(alpha::slots[i+16]).initial);
  render();
  for(int i=0;i<16;++i) {
    // Include zero-length parameter flushes and ensure selecting a tone updates all values.
    data.numSamples=0;
    set(alpha::bank,i/8);
    set(alpha::tone,i%8);
    render();
    alpha::Panel p;
    CHECK(p.restore(save()));
    for(int j=0;j<40;j++) CHECK(p.get(j)==juno::factoryPrograms[i].values[j]);
    data.numSamples=frames;
    CHECK(processor->setProcessing(false)==kResultOk && processor->setProcessing(true)==kResultOk);
    Event e{};
    e.type=Event::kNoteOnEvent;
    e.noteOn.pitch=60;
    e.noteOn.velocity=.8f;
    e.sampleOffset=83;
    events.addEvent(e);
    double energy=render();
    for(int j=0;j<83;++j) CHECK(left[j]==0 && right[j]==0);
    for(int j=0;j<20;++j) energy+=render();
    CHECK(energy>1e-8);
    e.type=Event::kNoteOffEvent;
    e.noteOff.pitch=60;
    events.addEvent(e);
    render();
  }
  set(alpha::chord,2);
  for(int pitch:{60,63,67,70}) {
    Event e{};
    e.type=Event::kNoteOnEvent;
    e.noteOn.pitch=pitch;
    e.noteOn.velocity=.8f;
    events.addEvent(e);
  }
  render();
  for(int pitch:{60,63,67,70}) {
    Event e{};
    e.type=Event::kNoteOffEvent;
    e.noteOff.pitch=pitch;
    events.addEvent(e);
  }
  render();
  set(alpha::chord,1);
  set(50,99);
  set(juno::cutoff,90,1);
  set(juno::cutoff,42,256);
  set(alpha::octave,-1);
  set(alpha::mono,1);
  render();
  auto before=save();
  alpha::Panel restored;
  CHECK(restored.restore(before) && restored.get(juno::pulseWidth)==99 && restored.get(juno::cutoff)==42);
  CHECK(restored.shape.count==4 && restored.shape.notes[1]==63 && restored.shape.notes[3]==70);
  set(alpha::bank,0);
  render();
  CHECK(save()!=before);
  MemoryStream stream(before.data(),before.size());
  CHECK(c->setState(&stream)==kResultOk);
  render();
  CHECK(save()==before && edit->getParamNormalized(50)==edit->getParamNormalized(juno::pulseWidth));
  auto bad=before;
  bad[bad.size()-7]=255;
  MemoryStream invalid(bad.data(),bad.size());
  CHECK(c->setState(&invalid)!=kResultOk && save()==before);
  CHECK(processor->setProcessing(false)==kResultOk && c->setActive(false)==kResultOk);
  c->terminate();
  c->release();
  std::printf("Passed %.0f Hz, 16 presets, note offset, linked edits, state recall and invalid state\n",rate);
}
int main(int argc,char** argv) {
  CHECK(argc==2);
  auto module=dlopen(argv[1],RTLD_NOW);
  CHECK(module);
  auto entry=(bool(*)(void*))dlsym(module,"ModuleEntry");
  auto factory=(IPluginFactory*(*)())dlsym(module,"GetPluginFactory");
  auto leave=(bool(*)())dlsym(module,"ModuleExit");
  CHECK(entry && factory && leave && entry(module));
  auto f=factory();
  CHECK(f);
  run(f,44100);
  run(f,48000);
  f->release();
  CHECK(leave());
  dlclose(module);
}
