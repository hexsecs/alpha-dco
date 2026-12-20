#include "Voice.h"
#include <cmath>
#include <cstdlib>
#include <iostream>
#include <string_view>
#include <vector>

#define CHECK(expr) do { if (!(expr)) { std::cerr << __LINE__ << " failed: " #expr "\n"; std::exit(1); } } while (0)
using namespace juno;

void patchTest() {
  Patch a, b;
  const Patch::State golden{'A','J',1,40,0,0,0,3,1,0,1,2,1,1,1,16,10,0,58,43,
    80,34,24,72,69,12,102,32,47,38,24,113,41,81,52,58,79,57,88,2,32,32,32,32};
  CHECK(a.save() == golden);
  for (size_t i = 0; i < parameters.size(); ++i) {
    const auto p = parameters[i];
    CHECK(p.name[0] && p.minimum <= p.initial && p.initial <= p.maximum);
    CHECK(a.set(i, p.minimum) && !a.set(i, p.minimum-1));
    CHECK(a.set(i, p.maximum) && !a.set(i, p.maximum+1));
    CHECK(a.get(i) == p.maximum);
  }
  CHECK(!a.set(40, 0));
  CHECK(a.effectiveCutoff() == 127);
  CHECK(a.set(cutoff, 120) && a.effectiveCutoff() == 127);
  CHECK(a.set(brilliance, 0) && a.effectiveCutoff() == 120);
  CHECK(a.set(brilliance, -32) && a.effectiveCutoff() == 88);
  auto bytes = a.save();
  CHECK(b.restore(bytes.data(), bytes.size()) && b.save() == bytes);
  for (size_t i = 0; i < bytes.size(); ++i) {
    auto bad = golden;
    bad[i] = 255;
    CHECK(!b.restore(bad.data(), bad.size()) && b.save() == bytes);
  }
  CHECK(!b.restore(nullptr, bytes.size()));
  CHECK(!b.restore(bytes.data(), bytes.size()+1));
  CHECK(!b.restore(bytes.data(), bytes.size()-1));
}

void midiTest() {
  Voice v;
  v.reset(48000);
  CHECK(!v.midi(0, 0x90, 128, 1));
  CHECK(v.midi(12, 0x90, 69, 93));
  for (int i=0; i<5; ++i) CHECK(v.tick() == 0);
  CHECK(v.midi(15, 0x90, 69, 0));
  for (int i=0; i<7; ++i) CHECK(v.tick() == 0);
  CHECK(v.tick() != 0);
  for (int i=0; i<5000; ++i) v.tick();
  CHECK(v.tick() == 0);
  CHECK(v.midi(0, 0x92, 60, 60));
  CHECK(v.midi(1, 0x92, 67, 60));
  CHECK(v.midi(2, 0x82, 67, 0));
  for (int i=0; i<5000; ++i) v.tick();
  CHECK(v.tick() != 0);
  CHECK(v.midi(0, 0xb2, 123, 0));
  for (int i=0; i<5000; ++i) v.tick();
  CHECK(v.tick() == 0);
  for (int i=0; i<256; ++i) CHECK(v.midi(i, 0x90, i%128, 90));
  CHECK(!v.midi(256, 0x80, 12, 0));
  for (int i=0; i<300; ++i) CHECK(v.tick() == 0);
}

std::vector<double> audio(int rate, int block, int value) {
  Voice v;
  v.reset(rate);
  v.setCutoff(value);
  std::vector<double> result(rate);
  for (int start=0; start<rate; start+=block) {
    if (!start) CHECK(v.midi(0, 0x90, 69, 127));
    if (start <= rate/2 && start+block > rate/2)
      CHECK(v.midi(rate/2-start, 0x80, 69, 0));
    for (int i=start; i<std::min(rate, start+block); ++i) {
      result[i] = v.tick();
      CHECK(std::isfinite(result[i]) && std::abs(result[i]) <= 0.35);
    }
  }
  CHECK(result.back() == 0);
  return result;
}

void renderTest() {
  for (int rate : {44100,48000,96000}) {
    auto open = audio(rate, 64, 127);
    auto dark = audio(rate, 128, 0);
    CHECK(open == audio(rate, 511, 127));
    double hi=0, lo=0;
    int cycles=0;
    for (int i=rate/10; i<rate/2; ++i) {
      hi += open[i]*open[i];
      lo += dark[i]*dark[i];
      cycles += open[i-1] <= 0 && open[i] > 0;
    }
    CHECK(hi > 20*lo && lo > 0 && std::abs(cycles-176) <= 1);
  }
}

int main(int argc, char** argv) {
  if (argc != 2) return 2;
  const std::string_view test(argv[1]);
  if (test == "patch") patchTest();
  else if (test == "midi") midiTest();
  else if (test == "render") renderTest();
  else return 2;
}
