#include "Voice.h"
#include <fstream>
#include <cmath>

int main(int argc, char** argv) {
  if (argc != 2) return 2;
  std::ofstream out(argv[1], std::ios::binary);
  auto put = [&](unsigned value, int bytes) {
    while (bytes--) { out.put(static_cast<char>(value & 255)); value >>= 8; }
  };
  constexpr int notes[]{48,55,60,63,67,63,60,55,48,55,60,63,67,63,60,55};
  constexpr int rate = 48000, beat = rate/4, frames = 16*beat;
  out.write("RIFF",4); put(36+2*frames,4); out.write("WAVEfmt ",8);
  put(16,4); put(1,2); put(1,2); put(rate,4); put(rate*2,4);
  put(2,2); put(16,2); out.write("data",4); put(frames*2,4);
  juno::Voice voice;
  voice.reset(rate);
  for (int i=0; i<16; ++i) {
    voice.setCutoff(25 + 6*i);
    voice.midi(0, 0x90, notes[i], 108);
    voice.midi(beat*3/4, 0x80, notes[i], 0);
    for (int n=0; n<beat; ++n)
      put(static_cast<unsigned>(std::lround(32767 * voice.tick())),2);
  }
  out.close();
  return out ? 0 : 1;
}
