#pragma once

#include "ChordMemory.h"
#include "Patch.h"
#include <algorithm>
#include <string>
#include <vector>

namespace juno {
struct PresetSession {
  static constexpr size_t maxTextBytes = 128;
  std::string id = "factory.soft-focus";
  std::string name = "Soft Focus";
  Patch baseline;
  Patch patch;
  ChordMemory chord;

  std::vector<uint8_t> save() const {
    if (!validText(id) || !validText(name)) return {};
    std::vector<uint8_t> out{'A', 'J', 'P', 'S', 2, uint8_t(id.size()), uint8_t(name.size())};
    const auto current = patch.save();
    const auto stored = baseline.save();
    out.insert(out.end(), current.begin(), current.end());
    out.insert(out.end(), stored.begin(), stored.end());
    out.insert(out.end(), id.begin(), id.end());
    out.insert(out.end(), name.begin(), name.end());
    // Version 2 appends the chord as on/off and count, then its notes. Learning is not saved.
    out.push_back(uint8_t(chord.count | (chord.enabled ? 128 : 0)));
    out.insert(out.end(), chord.notes.begin(), chord.notes.begin() + chord.count);
    return out;
  }

  bool restore(const uint8_t* data, size_t size) {
    PresetSession next;
    if (size >= 4 && supportedParameterCount(size - 4)) {
      // Version 0 was a complete patch without a source-preset label.
      if (!next.patch.restore(data, size)) return false;
    } else {
      constexpr size_t header = 7;
      if (!data || size < header + 4 || data[0] != 'A' || data[1] != 'J' ||
          data[2] != 'P' || data[3] != 'S' || (data[4] != 1 && data[4] != 2)) return false;
      const size_t patchSize = 4 + data[header + 3];
      const size_t textOffset = header + 2 * patchSize;
      const size_t chordOffset = textOffset + data[5] + data[6];
      if (data[4] == 1) {
        if (size != chordOffset) return false;
      } else {
        if (size <= chordOffset) return false;
        next.chord.count = data[chordOffset] & 127;
        next.chord.enabled = data[chordOffset] & 128;
        if (next.chord.count > ChordMemory::maxNotes || size != chordOffset + 1 + next.chord.count) return false;
        std::copy(data + chordOffset + 1, data + size, next.chord.notes.begin());
        if (!next.chord.valid()) return false;
      }
      if (!next.patch.restore(data + header, patchSize) ||
          !next.baseline.restore(data + header + patchSize, patchSize)) return false;
      next.id.assign(reinterpret_cast<const char*>(data + textOffset), data[5]);
      next.name.assign(reinterpret_cast<const char*>(data + textOffset + data[5]), data[6]);
      if (!validText(next.id) || !validText(next.name)) return false;
    }
    *this = std::move(next);
    return true;
  }

  static bool validText(const std::string& value) noexcept {
    if (value.empty() || value.size() > maxTextBytes) return false;
    for (unsigned char ch : value)
      if (ch < 32 || ch == 127) return false;
    return true;
  }
};
} // namespace juno
