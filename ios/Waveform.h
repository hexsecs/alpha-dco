#pragma once
#include "Patch.h"

namespace juno {
// Normalized segments for both iPhone layouts. Dashed lines mark the other
// width extreme in the JU-1 manual's Pulse 03 and Saw 03 diagrams.
template <typename Draw>
void waveformDiagram(int bank, int mode, Draw draw) {
  if (bank != subWave && mode == 0) {
    draw(0, .5f, 1, .5f, false);
    return;
  }
  const int cycles = (bank == subWave || bank == sawWave) && mode >= 4 ? 1 : 2;
  for (int cycle = 0; cycle < cycles; ++cycle) {
    const auto line = [&](float x, float y, float toX, float toY, bool dashed = false) {
      draw((cycle + x) / cycles, 1 - y, (cycle + toX) / cycles, 1 - toY, dashed);
    };
    if (bank == sawWave) {
      const int slots = mode == 1 ? 1 : mode < 4 ? 2 : 8;
      const float gap = mode == 1 ? 0.f : mode == 3 ? .72f : .5f;
      for (int i = 0; i < slots; ++i) {
        const float start = float(i) / slots;
        const float end = (i + 1.f) / slots;
        if (mode == 5 && i % 4 < 2) {
          line(start, 0, end, 0);
          continue;
        }
        const float up = (i + gap) / slots;
        if (mode == 3) line(start, start, up, up, true);
        if (gap > 0) {
          line(start, 0, up, 0);
          line(up, 0, up, up);
        }
        line(up, up, end, end);
        line(end, end, end, 0);
      }
    } else {
      const bool sub = bank == subWave;
      const int count = sub && mode == 2 ? 2 : sub && mode == 3 ? 4 : 1;
      const bool square = sub ? mode == 0 || mode == 4 : mode == 1;
      const float width = square ? .5f : !sub && mode == 3 ? .16f : .25f / count;
      float cursor = 0;
      for (int i = 0; i < count; ++i) {
        const float end = 1 - (count - 1 - i) * 2 * width;
        line(cursor, 0, end - width, 0);
        line(end - width, 0, end - width, 1);
        line(end - width, 1, end, 1);
        line(end, 1, end, 0);
        cursor = end;
      }
      if (!sub && mode == 3) {
        line(.5f, 0, .5f, 1, true);
        line(.5f, 1, 1 - width, 1, true);
      }
    }
  }
}
} // namespace juno
