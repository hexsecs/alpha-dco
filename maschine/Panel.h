#pragma once
#include "FactoryPrograms.h"
#include "Library.h"
#include "Voice.h"
#include <cmath>

namespace alpha {
using namespace juno;
// Host IDs never change once released: 0-42 are the first engine parameters, 43-48 performance and
// browser controls, 49-55 repeats, 56-59 the first MIDI controllers, 60-63 later engine parameters
// and 64-67 later MIDI controllers.
enum Control { bank = 43, tone, mono, chord, octave, transpose, count };
constexpr int factoryBanks = 8;
static_assert(bank == untunedParameterCount && std::size(factoryPrograms) == factoryBanks*8);
constexpr Parameter performance[] = {
  {"Bank",0,factoryBanks+Library::banks-1}, {"Tone",0,7}, {"Assign",0,1}, {"Chord",0,2},
  {"Octave",0,2,-2}, {"Transpose",0,12,-12}
};
constexpr int firstLateId = 60;
constexpr ParameterId late[] = {masterTune,keyShift,detune,patchVolume};
// VST3 enumeration order gives the host eight consecutive pages. Keep original
// engine IDs on first use. Repeated controls have separate host automation IDs.
constexpr int slots[] = {
  bank,tone,mono,chord, brilliance,envelopeTime,modulationRate,modulationDepth,
  dcoRange,pulseWave,sawWave,subWave, subLevel,noiseLevel,pulseWidth,pwmRate,
  hpf,cutoff,resonance,vcfLfoDepth, vcfEnvelopeMode,vcfEnvelopeDepth,vcfKeyFollow,vcfAftertouch,
  t1,l1,t2,l2, t3,l3,t4,envelopeKeyFollow,
  lfoRate,lfoDelay,modulationSensitivity,bendRange, dcoEnvelopeMode,dcoLfoDepth,dcoEnvelopeDepth,dcoAftertouch,
  vcaEnvelopeMode,vcaLevel,vcaAftertouch,49, chorus,chorusRate,50,51,
  52,53,portamento,glide, octave,transpose,54,55,
  60,61,62,63
};
constexpr int mirrors[] = {vcfAftertouch,pulseWidth,pwmRate,mono,chord,bendRange,modulationSensitivity};
constexpr int firstController = count+std::size(mirrors);
constexpr int idLimit = firstLateId+std::size(late)+4;
constexpr bool isControl(int id) {
  return id>=0 && (id<firstController || (id>=firstLateId && id<firstLateId+int(std::size(late))));
}
constexpr int canonical(int id) { return id<count || id>=firstLateId ? id : mirrors[id-count]; }
// The engine parameter behind a control, or -1 for performance and browser controls.
constexpr int engineId(int id) {
  return id<bank ? id : id==transpose ? int(juno::transpose) : id>=firstLateId ? int(late[id-firstLateId]) : -1;
}
constexpr Parameter spec(int id) {
  return id>=bank && id<count ? performance[id-bank] : parameters[engineId(id)];
}
constexpr int size = std::size(slots);
constexpr bool validOrder() {
  bool used[idLimit]{};
  for(int id:slots) {
    if(!isControl(id) || used[id]) return false;
    used[id]=true;
  }
  return true;
}
static_assert(firstController==56 && validOrder() && size==firstController+std::size(late));
inline double normalize(int id,int x) {
  auto p=spec(id);
  return double(x-p.minimum)/(p.maximum-p.minimum);
}
inline int plain(int id,double x) {
  auto p=spec(id);
  return p.minimum+int(std::lround(std::clamp(x,0.,1.)*(p.maximum-p.minimum)));
}
struct Panel {
  const Library* library=nullptr;
  Patch patch;
  ChordMemory shape; // Notes only. The Chord control decides whether they play.
  std::array<int,count-bank> extra{};
  Panel() { for(int note:{60,64,67}) shape.add(note); }

  int get(int id) const { return engineId(id)>=0 ? patch.get(engineId(id)) : extra[id-bank]; }
  // Store a value alone. A new bank or tone doesn't load its sound.
  void put(int id,int value) {
    if(engineId(id)>=0) patch.set(engineId(id),value);
    else extra[id-bank]=value;
  }
  void set(int id,int value) {
    if(get(id)==value) return;
    put(id,value);
    if(id==bank || id==tone) load();
  }
  const sysex::Tone* imported() const {
    return library && get(bank)>=factoryBanks ? library->find(get(bank)-factoryBanks,get(tone)) : nullptr;
  }
  const char* name() const {
    if(get(bank)<factoryBanks) return factoryPrograms[get(bank)*8+get(tone)].name;
    const auto* sound=imported();
    return sound ? sound->name.c_str() : "(empty)";
  }

  using State=std::array<uint8_t,Patch::State{}.size()+count-bank+1+ChordMemory::maxNotes>;
  // Version 0.2.0 saved 43 engine parameters.
  static constexpr size_t oldStateSize=State{}.size()-(parameters.size()-untunedParameterCount);
  State save() const {
    State bytes{};
    auto p=patch.save();
    std::copy(p.begin(),p.end(),bytes.begin());
    for(int i=bank;i<count;++i) bytes[p.size()+i-bank]=get(i)-spec(i).minimum;
    bytes[p.size()+count-bank]=uint8_t(shape.count);
    std::copy(shape.notes.begin(),shape.notes.end(),bytes.end()-ChordMemory::maxNotes);
    return bytes;
  }
  bool restore(const uint8_t* bytes,size_t length) {
    if(length!=State{}.size() && length!=oldStateSize) return false;
    const auto n=length-(count-bank)-1-ChordMemory::maxNotes;
    Panel next;
    next.library=library;
    if(!next.patch.restore(bytes,n)) return false;
    for(int i=bank;i<count;++i) {
      int x=bytes[n+i-bank]+spec(i).minimum;
      if(x>spec(i).maximum) return false;
      next.put(i,x);
    }
    next.shape={};
    next.shape.count=bytes[n+count-bank];
    if(!next.shape.count || next.shape.count>ChordMemory::maxNotes) return false;
    // 0.2.0 could leave notes after the last one.
    std::copy_n(bytes+length-ChordMemory::maxNotes,next.shape.count,next.shape.notes.begin());
    if(!next.shape.valid()) return false;
    *this=next;
    return true;
  }

private:
  // The player's own settings stay. An empty slot changes nothing.
  void load() {
    Patch next;
    if(get(bank)<factoryBanks) {
      auto& preset=factoryPrograms[get(bank)*8+get(tone)];
      for(size_t i=0;i<preset.values.size();++i) next.set(i,preset.values[i]);
      next.retainPerformanceFrom(patch);
    } else {
      const auto* sound=imported();
      if(!sound) return;
      next=sound->patch;
      next.retainPerformanceFrom(patch);
      if(sound->performance) {
        for(int id:{glide,portamento,modulationSensitivity}) next.set(id,sound->patch.get(id));
        extra[chord-bank]=sound->chord.count>0;
        if(sound->chord.count) {
          shape=sound->chord;
          shape.enabled=shape.learning=false;
        }
      }
    }
    patch=next;
  }
};
} // namespace alpha
