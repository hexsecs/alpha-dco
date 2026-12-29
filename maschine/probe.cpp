// Exercise the actual SD bundle through the public interfaces, not a second synth.
#include "Panel.h"
#include "public.sdk/source/common/memorystream.h"
#include "public.sdk/source/vst/hosting/eventlist.h"
#include "public.sdk/source/vst/hosting/parameterchanges.h"
#include "pluginterfaces/vst/ivsteditcontroller.h"
#include "pluginterfaces/vst/ivstaudioprocessor.h"
#include "pluginterfaces/vst/ivstmidicontrollers.h"
#include <dlfcn.h>
#include <unistd.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
using namespace Steinberg;
using namespace Steinberg::Vst;
#define CHECK(x) do { if(!(x)) { std::fprintf(stderr,"Failure at %d: %s\n",__LINE__,#x); std::exit(1); } } while(false)

// A tone file, then a file with two bulk tone blocks, one patch that shifts and plays a chord, and
// the 16 chord memories. Unreadable files must not disturb them.
void writeCard(const std::filesystem::path& folder) {
  namespace fs=std::filesystem;
  fs::create_directories(folder);
  auto write=[&](const char* name,const std::vector<uint8_t>& bytes) {
    std::ofstream(folder/name,std::ios::binary).write((const char*)bytes.data(),bytes.size());
  };
  auto tone=[](const char* name,int cutoff) {
    juno::sysex::Tone t;
    t.name=name;
    t.patch.set(juno::cutoff,cutoff);
    auto apr=juno::sysex::encode(t);
    return std::vector<uint8_t>(apr.begin(),apr.end());
  };
  std::vector<uint8_t> nine;
  for(int i=0;i<9;++i) {
    auto one=tone(("Tone "+std::to_string(i)).c_str(),30+i);
    nine.insert(nine.end(),one.begin(),one.end());
  }
  write("1 tones.SYX",nine);
  auto patches=tone("Base",77);
  // Tone 0, glide 50 on, modulation 20, key shift -2, volume 100, detune 5, chord 3.
  std::vector<uint8_t> patch{0xf0,0x41,0x35,0,0x23,0x30,1, 0,0,0,50,1,20,126,100,5,0,0,3,0x40};
  for(int i=0;i<10;++i) patch.push_back(i);
  patch.push_back(0xf7);
  patches.insert(patches.end(),patch.begin(),patch.end());
  std::vector<uint8_t> chords{0xf0,0x41,0x37,0,0x23,0x40,1,0,0};
  for(int i=0;i<96;++i) {
    const int note=i==18?60:i==19?67:127;
    chords.push_back(note&15);
    chords.push_back(note>>4);
  }
  chords.push_back(0xf7);
  patches.insert(patches.end(),chords.begin(),chords.end());
  write("2 patches.syx",patches);
  write("._1 tones.SYX",nine);
  write("0 broken.syx",{0xf0,0x41,0x35,0,0x23,0x20,1,9});
  write("0 huge.syx",std::vector<uint8_t>(300*1024));
  write("notes.txt",nine);
  fs::create_directories(folder/"0 folder.syx");
}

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
  ParameterChanges changes(80);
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
  for(int i=0;i<64;++i) {
    // Include zero-length parameter flushes and ensure selecting a tone updates all values.
    data.numSamples=0;
    set(alpha::bank,i/8);
    set(alpha::tone,i%8);
    render();
    alpha::Panel p;
    { auto state=save(); CHECK(p.restore(state.data(),state.size())); }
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
  CHECK(restored.restore(before.data(),before.size()) && restored.get(juno::pulseWidth)==99 && restored.get(juno::cutoff)==42);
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

  // A 0.2.0 project has 43 engine values and must restore with the new ones at their defaults.
  auto panel=[&] {
    alpha::Panel p;
    auto state=save();
    CHECK(p.restore(state.data(),state.size()));
    return p;
  };
  alpha::Panel p;
  p.set(alpha::bank,1);
  p.set(alpha::tone,3);
  p.set(juno::cutoff,33);
  p.set(alpha::octave,1);
  p.set(alpha::transpose,-5);
  p.set(60,200);
  auto current=p.save();
  std::vector<uint8_t> old(current.begin(),current.begin()+47);
  old[3]=43;
  old.insert(old.end(),current.begin()+52,current.end());
  old.back()=99; // An unused note.
  CHECK(old.size()==60);
  MemoryStream oldState(old.data(),old.size());
  CHECK(c->setState(&oldState)==kResultOk);
  render();
  p=panel();
  CHECK(p.get(alpha::bank)==1 && p.get(alpha::tone)==3 && p.get(juno::cutoff)==33 && p.get(alpha::octave)==1);
  CHECK(p.get(alpha::transpose)==-5 && p.get(60)==100 && p.get(63)==127 && p.shape.count==3);

  auto text=[&](int id) {
    String128 wide{};
    CHECK(edit->getParamStringByValue(id,edit->getParamNormalized(id),wide)==kResultOk);
    std::string result;
    for(auto* x=wide;*x;++x) result+=char(*x);
    return result;
  };
  auto choose=[&](int bank,int tone) {
    set(alpha::bank,bank);
    set(alpha::tone,tone);
    edit->setParamNormalized(alpha::bank,alpha::normalize(alpha::bank,bank));
    edit->setParamNormalized(alpha::tone,alpha::normalize(alpha::tone,tone));
    render();
  };
  set(60,120);
  set(alpha::transpose,3);
  edit->setParamNormalized(60,alpha::normalize(60,120));
  CHECK(text(60)=="442.0 Hz");
  choose(8,2);
  p=panel();
  CHECK(p.get(juno::cutoff)==32 && p.get(60)==120 && p.get(alpha::transpose)==3);
  CHECK(text(alpha::bank)=="I1" && text(alpha::tone)=="03 Tone 2");
  choose(9,0);
  CHECK(panel().get(juno::cutoff)==38);
  choose(9,1); // Past the ninth tone: keep the sound.
  CHECK(panel().get(juno::cutoff)==38 && text(alpha::tone)=="02 (empty)");
  choose(10,0);
  CHECK(panel().get(juno::cutoff)==77 && text(alpha::tone)=="01 Base");
  choose(11,0);
  p=panel();
  CHECK(text(alpha::tone)=="01 ABCDEFGHIJ" && p.get(juno::cutoff)==77);
  CHECK(p.get(juno::glide)==50 && p.get(juno::portamento)==1 && p.get(juno::modulationSensitivity)==20);
  CHECK(p.get(61)==-2 && p.get(62)==5 && p.get(63)==100 && p.get(60)==120 && p.get(alpha::transpose)==3);
  CHECK(p.get(alpha::chord)==1 && p.shape.count==2 && p.shape.notes[0]==60 && p.shape.notes[1]==67);
  CHECK(edit->getParamNormalized(alpha::chord)==alpha::normalize(alpha::chord,1));
  choose(12,0);
  CHECK(panel().patch==p.patch && text(alpha::tone)=="01 (empty)");
  choose(0,0);
  p=panel();
  CHECK(p.get(61)==0 && p.get(62)==0 && p.get(63)==127 && p.get(juno::glide)==50);

  // Learn while shifted by an octave. The chord keeps the keys as played.
  set(alpha::octave,-1);
  set(alpha::chord,2);
  for(bool on:{true,false}) {
    for(int pitch:{60,65}) {
      Event e{};
      e.type=on?Event::kNoteOnEvent:Event::kNoteOffEvent;
      if(on) { e.noteOn.pitch=pitch; e.noteOn.velocity=.8f; }
      else e.noteOff.pitch=pitch;
      events.addEvent(e);
    }
    render();
  }
  p=panel();
  CHECK(p.get(alpha::chord)==2 && p.shape.count==2 && p.shape.notes[0]==60 && p.shape.notes[1]==65);
  set(alpha::chord,0);
  render();

  // Volume and expression reach the voices through the host's MIDI mapping.
  FUnknownPtr<IMidiMapping> mapping(c);
  CHECK(mapping);
  auto turn=[&](int number,double value) {
    ParamID id=0;
    int32 index=0;
    CHECK(mapping->getMidiControllerAssignment(0,0,number,id)==kResultOk && !alpha::isControl(id));
    changes.addParameterData(id,index)->addPoint(0,value,index);
  };
  auto level=[&] {
    CHECK(processor->setProcessing(false)==kResultOk && processor->setProcessing(true)==kResultOk);
    Event e{};
    e.type=Event::kNoteOnEvent;
    e.noteOn.pitch=60;
    e.noteOn.velocity=.8f;
    events.addEvent(e);
    double sum=0;
    for(int i=0;i<40;++i) sum+=render();
    return sum;
  };
  const double full=level();
  turn(kCtrlExpression,.5);
  const double half=level();
  CHECK(half<full/8 && half>full/32);
  turn(kCtrlExpression,1);
  turn(kCtrlVolume,0);
  render();
  CHECK(level()<full*1e-6);
  turn(kCtrlVolume,1);
  CHECK(level()>full*.5);
  for(int number:{kCtrlPortaTime,kCtrlPortaOnOff}) turn(number,0);
  render();
  CHECK(processor->setProcessing(false)==kResultOk && c->setActive(false)==kResultOk);
  c->terminate();
  c->release();
  std::printf("Passed %.0f Hz, 64 presets, SysEx import, MIDI volume, note offset, linked edits, state recall and old and invalid states\n",rate);
}
int main(int argc,char** argv) {
  CHECK(argc==2);
  auto card=std::filesystem::absolute(argv[1]);
  for(int i=0;i<5;++i) card=card.parent_path();
  CHECK(card.filename()=="Native Instruments"); // Never write test files anywhere else.
  writeCard(card/"Alpha DCO");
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
