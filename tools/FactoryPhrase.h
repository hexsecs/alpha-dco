#pragma once
#include <array>

namespace factory_reference {

inline constexpr int rate = 48000;
inline constexpr int durationMs = 9000;
struct Event { int ms, status, key, value; };
inline constexpr std::array<Event, 14> phrase{{
  {250,0x90,48,80}, {1000,0x80,48,0},
  {1750,0x90,60,100}, {3250,0x80,60,0},
  {4250,0x90,72,112}, {5000,0x80,72,0},
  {5750,0x90,48,100}, {5750,0x90,55,100}, {5750,0x90,60,100}, {5750,0x90,64,100},
  {7000,0x80,48,0}, {7000,0x80,55,0}, {7000,0x80,60,0}, {7000,0x80,64,0}
}};
constexpr int frame(int ms) { return ms * (rate / 1000); }

} // namespace factory_reference
