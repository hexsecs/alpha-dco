#pragma once
#include <stdint.h>
#include "plat.h"
#ifndef PLAT_SMK37
#define PLAT_SMK37 0 // the FM-1's pinned fm1-base has no SMK-37
#endif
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
#if PLAT_SMK37
enum { KEYS = 37, FIRST_KEY = 48 }; // C3-C6
#else
enum { KEYS = 27, FIRST_KEY = 53 }; // F3-G5
#endif
typedef struct {
    Sound sound;
    uint8_t arp, play, velocity[KEYS], pressure[KEYS], reset;
#if PLAT_SMK37
    // strike counts presses, so a key struck again under the pedal starts a new note.
    uint8_t strike[KEYS], wheel, pedal, latch, unlatch;
    int16_t bend;
#endif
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
