// Byte layout shared by the firmware and SysEx converter.
#pragma once
#include <stdint.h>

enum { IMPORT_BANKS = 4, IMPORT_TONES = 64, IMPORT_PARAMS = 36 };
typedef struct {
    char name[11];
    uint8_t params[IMPORT_PARAMS];
} ImportedTone;
typedef struct {
    char magic[4], name[25];
    uint8_t count;
    ImportedTone tones[IMPORT_TONES];
} ImportedBank;
