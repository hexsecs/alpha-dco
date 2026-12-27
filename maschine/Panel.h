#pragma once
#include "FactoryPrograms.h"
#include "Voice.h"
#include "../ios/ChordMemory.h"
#include <cmath>

namespace alpha {
using namespace juno;
enum Control { bank = 43, tone, mono, chord, octave, transpose, count };
static_assert(bank == parameters.size() && std::size(factoryPrograms) >= 16);
constexpr Parameter performance[] = {
  {"Bank",0,1}, {"Tone",0,7}, {"Assign",0,1}, {"Chord",0,2},
  {"Octave",0,2,-2}, {"Transpose",0,12,-12}
};
// VST3 enumeration order gives the host seven consecutive pages. Keep original
// engine IDs on first use. Repeated controls have separate host automation IDs.
constexpr int slots[] = {
  bank,tone,mono,chord, brilliance,envelopeTime,modulationRate,modulationDepth,
  dcoRange,pulseWave,sawWave,subWave, subLevel,noiseLevel,pulseWidth,pwmRate,
  hpf,cutoff,resonance,vcfLfoDepth, vcfEnvelopeMode,vcfEnvelopeDepth,vcfKeyFollow,vcfAftertouch,
  t1,l1,t2,l2, t3,l3,t4,envelopeKeyFollow,
  lfoRate,lfoDelay,modulationSensitivity,bendRange, dcoEnvelopeMode,dcoLfoDepth,dcoEnvelopeDepth,dcoAftertouch,
  vcaEnvelopeMode,vcaLevel,vcaAftertouch,49, chorus,chorusRate,50,51,
  52,53,portamento,glide, octave,transpose,54,55
};
constexpr int mirrors[] = {vcfAftertouch,pulseWidth,pwmRate,mono,chord,bendRange,modulationSensitivity};
constexpr int canonical(int id) { return id<count ? id : mirrors[id-count]; }
constexpr Parameter spec(int id) { return id<bank ? parameters[id] : performance[id-bank]; }
constexpr int size = std::size(slots);
constexpr bool validOrder() {
  bool used[size]{};
  for(int id:slots) {
    if(id<0 || id>=size || used[id]) return false;
    used[id]=true;
  }
  return true;
}
static_assert(validOrder() && size==count+std::size(mirrors));
inline double normalize(int id,int x) {
  auto p=spec(id);
  return double(x-p.minimum)/(p.maximum-p.minimum);
}
inline int plain(int id,double x) {
  auto p=spec(id);
  return p.minimum+int(std::lround(std::clamp(x,0.,1.)*(p.maximum-p.minimum)));
}
struct Panel {
  Patch patch;
  ChordMemory::Chord shape{{60,64,67},3};
  std::array<int,count-bank> extra{};
  int get(int id) const { return id<bank ? patch.get(id) : extra[id-bank]; }
  void set(int id,int value) {
    if(id<bank) { patch.set(id,value); return; }
    if(get(id)==value) return;
    extra[id-bank]=value;
    if(id==bank || id==tone) {
      auto& preset=factoryPrograms[get(bank)*8+get(tone)];
      for(size_t i=0;i<preset.values.size();++i) patch.set(i,preset.values[i]);
    }
  }
  using State=std::array<uint8_t,Patch::State{}.size()+count-bank+1+ChordMemory::maxNotes>;
  State save() const {
    State bytes{};
    auto p=patch.save();
    std::copy(p.begin(),p.end(),bytes.begin());
    for(int i=bank;i<count;++i) bytes[p.size()+i-bank]=get(i)-spec(i).minimum;
    bytes[p.size()+count-bank]=uint8_t(shape.count);
    std::copy(shape.notes.begin(),shape.notes.end(),bytes.end()-ChordMemory::maxNotes);
    return bytes;
  }
  bool restore(const State& bytes) {
    Panel next;
    constexpr auto n=Patch::State{}.size();
    if(!next.patch.restore(bytes.data(),n)) return false;
    for(int i=bank;i<count;++i) {
      int x=bytes[n+i-bank]+spec(i).minimum;
      if(x>spec(i).maximum) return false;
      next.extra[i-bank]=x;
    }
    next.shape.count=bytes[n+count-bank];
    if(!next.shape.count || next.shape.count>ChordMemory::maxNotes) return false;
    std::copy(bytes.end()-ChordMemory::maxNotes,bytes.end(),next.shape.notes.begin());
    for(unsigned i=0;i<next.shape.count;++i)
      if(next.shape.notes[i]>=128 || (i && next.shape.notes[i]<=next.shape.notes[i-1])) return false;
    *this=next;
    return true;
  }
};
} // namespace alpha
