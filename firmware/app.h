/* SPDX-License-Identifier: GPL-3.0-only */
#pragma once
#include "plat.h"

#define APP_NAME "PRISM-FM1"
#ifndef APP_VERSION
#define APP_VERSION "M5.2"
#endif
#define APP_SPLASH_RGB RGB(93, 219, 193)
#define APP_BLOCK 256u
#define APP_CANVAS_PX (240u * 240u)
#define APP_BTDEV
#define APP_BATTERY_RAW
#define APP_CPU_KHZ
#define APP_LOG
#define APP_TOUCH
#include "touch.h"
#define APP_PARAMS
#define APP_PARAM_MAX 512u
#define APP_HOST_EXPECT

enum { OBJ_SETTINGS, OBJ_PANEL, OBJ_BLE, OBJ_NOBJ };
#define APP_STORE_MAP {0x97000u, 0xDC000u, 0xDE000u}
#define APP_FILE_OBJS {{OBJ_SETTINGS, PLAT_FK_SETTINGS, PLAT_FF_READ, "settings"}}
#define APP_FILE_OBJ_MAX 3072u

void app_init(void);
void app_render(int32_t *lr, uint32_t n, uint32_t master_q12);
void app_panic(void);
void app_ui_init(void);
void app_frame(void);
void app_input_only(void);
void app_say(const char *title, const char *value);
int prism_flash_supported(uint32_t jedec);
void app_log(void (*line)(const char *text));
#define FM1B_FLASH_JEDEC_OK(id) prism_flash_supported(id)
int app_file_busy(void);
void app_file_changed(uint32_t object);
int app_param(uint32_t i, plat_param_t *param);
const char *app_param_group(uint32_t group);
int32_t app_param_get(uint32_t i);
int32_t app_param_set(uint32_t i, int32_t value);
int app_expect(const char *what, int *got);
