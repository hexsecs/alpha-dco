#pragma once
#include "plat.h"
#define APP_NAME "ALPHA DCO"
#define APP_SPLASH_RGB RGB(238, 75, 32)
#define APP_BLOCK 256u
#if PLAT_SMK37
#define APP_DATA_FAMILY "ALPHDCO" // Other firmware's saved data is cleared, never parsed as ours.
#ifndef PLAT_HOST
// Data is checked as code: at an odd address this BSP table and the zero before it read as a jump table.
static const uint8_t FM1_ADC_FADER_OF[4] __attribute__((aligned(4)));
#endif
#else
#define APP_TOUCH
#endif
enum { OBJ_SETTINGS, OBJ_PANEL, OBJ_BLE, OBJ_IMPORT1, OBJ_IMPORT2, OBJ_IMPORT3, OBJ_IMPORT4, OBJ_NOBJ };
#if PLAT_SMK37
#define APP_SETTINGS_AT PLAT_GLOB
#else
#define APP_SETTINGS_AT 0xFC000u
#endif
#define APP_STORE_MAP {APP_SETTINGS_AT, 0xDC000u, 0xDE000u, 0xD4000u, 0xD6000u, 0xD8000u, 0xDA000u}
#define IMPORT_FILE(obj, name) {obj, PLAT_FK_BANK, PLAT_FF_READ | PLAT_FF_WRITE | PLAT_FF_DELETE, name}
#define APP_FILE_OBJS {IMPORT_FILE(OBJ_IMPORT1, "bank1"), IMPORT_FILE(OBJ_IMPORT2, "bank2"), \
                       IMPORT_FILE(OBJ_IMPORT3, "bank3"), IMPORT_FILE(OBJ_IMPORT4, "bank4")}
int app_file_busy(void);
void app_file_changed(uint32_t obj);
void app_init(void);
void app_render(int32_t *, uint32_t, uint32_t);
void app_panic(void);
void app_ui_init(void);
void app_frame(void);
void app_input_only(void);
void app_say(const char *, const char *);
#define APP_HOST_EXPECT
int app_expect(const char *, int *);
