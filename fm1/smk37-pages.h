// The SMK-37 Elite's knob pages and fader banks. app.c includes this in place of the FM-1's pages.
#pragma once
enum { HOME, OSC, PITCH, FILTER, ENV, LFO, AMP, SEQ, MACRO, SYSTEM, SAVE_AS, PAGES };
enum { PAD_PAGES = MACRO }; // the first eight pages, one for each top pad
static const char *const title[] = {"PLAY", "OSC", "PITCH", "FILTER", "ENV", "LFO",
                                    "AMP",  "ARP/SEQ", "MACRO", "SYSTEM", "SAVE AS"};
// Knob targets that are not stored in the sound follow its parameters.
enum { MACRO_KNOB = NP, VOLUME, SOUND };
enum { KNOBS = 8 };
static const int8_t mapping[][KNOBS] = {
    [HOME] = {VOLUME, SOUND, MACRO_KNOB, 40, 36, 37, 38, 39},
    [OSC] = {3, 4, 5, 6, 7, 8, 14, 15},
    [PITCH] = {11, 12, 0, 13, 40, 41, MONO, TRANSPOSE},
    [FILTER] = {16, 17, 19, 1, 18, 20, 21, 9},
    [ENV] = {26, 27, 28, 29, 30, 31, 32, 33},
    [LFO] = {24, 25, 11, 18, 15, 42, 35, -1},
    [AMP] = {22, 2, 23, 10, 34, -1, -1, -1},
    [SEQ] = {TEMPO, DIRECTION, ARP_OCT, GATE, STEP, NOTE, LENGTH, SPEED},
    [MACRO] = {-1, -1, -1, -1, -1, -1, -1, -1},
    [SYSTEM] = {CHANNEL, OCTAVE, TRANSPOSE, 35, -1, -1, -1, -1},
    [SAVE_AS] = {-1, -1, -1, -1, -1, -1, -1, -1},
};
enum { TONE, TIMES, LEVELS, FADER_BANKS };
static const int8_t faderMap[][4] = {
    [TONE] = {16, 17, 19, 18}, [TIMES] = {26, 28, 30, 32}, [LEVELS] = {27, 29, 31, 22}};
static const char *const faderBankName[] = {"FADERS: TONE", "FADERS: TIMES", "FADERS: LEVELS"};
// What the 16 pads do. SAVE AS always shows the user slots.
enum { PADS_HOME, PADS_BANKS, PADS_STEPS, PADS_CHORDS };
enum { SHAPES = 15 }; // the last chord pad holds the learned chord
static const struct {
    const char *name;
    uint8_t count;
    int8_t interval[6];
} shape[SHAPES] = {
    {"Major", 3, {0, 4, 7}},         {"Minor", 3, {0, 3, 7}},          {"Major 7", 4, {0, 4, 7, 11}},
    {"Minor 7", 4, {0, 3, 7, 10}},   {"Dominant 7", 4, {0, 4, 7, 10}}, {"Sus 2", 3, {0, 2, 7}},
    {"Sus 4", 3, {0, 5, 7}},         {"Fifth", 2, {0, 7}},             {"Sixth", 4, {0, 4, 7, 9}},
    {"Minor 6", 4, {0, 3, 7, 9}},    {"Add 9", 4, {0, 4, 7, 14}},      {"Minor 9", 5, {0, 3, 7, 10, 14}},
    {"Dominant 9", 5, {0, 4, 7, 10, 14}}, {"Diminished", 3, {0, 3, 6}}, {"Augmented", 3, {0, 4, 8}},
};
