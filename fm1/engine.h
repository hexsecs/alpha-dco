#pragma once
#include <stdint.h>
enum {
    MONO = 43,
    CHANNEL,
    OCTAVE,
    TRANSPOSE,
    TEMPO,
    DIRECTION,
    ARP_OCT,
    GATE,
    LENGTH,
    STEP,
    NOTE,
    SPEED,
    CHORD,
    NP
};
typedef struct {
    int8_t p[NP];
    uint8_t sequence[16], count;
    int8_t interval[6];
} Sound;
typedef struct {
    Sound sound;
    uint8_t arp, play, velocity[27], pressure[27], reset;
} Controls;
typedef struct {
    uint8_t stage[6], progress[6], level[6], step, active;
    int8_t scope[512];
    unsigned writePos;
} Monitor;
extern volatile Controls control[2];
extern volatile unsigned published;
extern volatile Monitor monitor;
static inline int bound(int x, int lo, int hi) { return x < lo ? lo : x > hi ? hi : x; }
