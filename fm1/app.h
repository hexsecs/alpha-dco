#pragma once
#include "plat.h"
#define APP_NAME "ALPHA DCO"
#define APP_SPLASH_RGB RGB(238, 75, 32)
#define APP_BLOCK 256u
#define APP_TOUCH
enum { OBJ_SETTINGS, OBJ_PANEL, OBJ_BLE, OBJ_NOBJ };
#define APP_STORE_MAP {0xFC000u, 0xDC000u, 0xDE000u}
void app_init(void);
void app_render(int32_t *, uint32_t, uint32_t);
void app_panic(void);
void app_ui_init(void);
void app_frame(void);
void app_input_only(void);
void app_say(const char *, const char *);
#define APP_HOST_EXPECT
int app_expect(const char *, int *);
