#pragma once

#include "Patch.h"
#include <string>
#include <vector>

namespace juno {
struct PresetSession {
  static constexpr size_t maxTextBytes = 128;
  std::string id = "factory.soft-focus";
  std::string name = "Soft Focus";
  Patch baseline;
  Patch patch;

  std::vector<uint8_t> save() const {
    if (!validText(id) || !validText(name)) return {};
    std::vector<uint8_t> out{'A', 'J', 'P', 'S', 1, uint8_t(id.size()), uint8_t(name.size())};
    const auto current = patch.save();
    const auto stored = baseline.save();
    out.insert(out.end(), current.begin(), current.end());
    out.insert(out.end(), stored.begin(), stored.end());
    out.insert(out.end(), id.begin(), id.end());
    out.insert(out.end(), name.begin(), name.end());
    return out;
  }

  bool restore(const uint8_t* data, size_t size) {
    PresetSession next;
    if (size == Patch::State{}.size() || size == 4 + legacyParameterCount) {
      // Version 0 was a complete patch without a source-preset label.
      if (!next.patch.restore(data, size)) return false;
    } else {
      constexpr size_t header = 7;
      if (!data || size < header + 4 || data[0] != 'A' || data[1] != 'J' ||
          data[2] != 'P' || data[3] != 'S' || data[4] != 1) return false;
      const size_t patchSize = 4 + data[header + 3];
      const size_t textOffset = header + 2 * patchSize;
      if (size != textOffset + data[5] + data[6]) return false;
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
