/* SPDX-License-Identifier: GPL-3.0-only */
#pragma once
#include "plat.h"

#define APP_NAME "Gravitone Prism"
#ifndef APP_VERSION
#define APP_VERSION "1.0.0"
#endif
#define APP_SPLASH
void app_splash(void);
#define APP_SPLASH_RGB RGB(93, 219, 193)
#define APP_BLOCK 256u
#define APP_CANVAS_PX (240u * 240u)
#define APP_BTDEV
#define APP_BLE_PEERS
#define APP_BATTERY_RAW
#define APP_CPU_KHZ
#define APP_CPU_396
int app_cpu_396(void);
#define APP_LOG
#define APP_TOUCH
#define APP_DIM_LEVELS
#include "touch.h"
#define APP_FILES
#define APP_COMPANION_EXTRAS "patches=prism/1;slots=128"
#define FM1B_ERASE_SLICED 1
#define APP_PARAMS
#define APP_PARAM_MAX 538u
#define APP_HOST_EXPECT

enum { OBJ_SETTINGS, OBJ_PANEL, OBJ_BLE, OBJ_PEER, OBJ_NOBJ };
#define APP_STORE_MAP {0x97000u, 0xDC000u, 0xDE000u, 0xD9000u}
#define APP_FILE_OBJ_MAX 2716u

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
int app_file(uint32_t i, plat_file_info_t *f);
int app_file_read(uint32_t i, uint32_t off, uint8_t *dst, uint32_t n);
int app_file_begin(uint32_t i, uint32_t size);
int app_file_write(uint32_t i, uint32_t off, const uint8_t *src, uint32_t n);
int app_file_commit(uint32_t i, uint32_t size, uint32_t crc);
int app_file_delete(uint32_t i);
int app_param(uint32_t i, plat_param_t *param);
const char *app_param_group(uint32_t group);
int32_t app_param_get(uint32_t i);
int32_t app_param_set(uint32_t i, int32_t value);
int app_expect(const char *what, int *got);
