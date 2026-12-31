/* SPDX-License-Identifier: GPL-3.0-or-later */
/* UNDERSTORY per M-VAVE FM-1: la meta' dell'app nel contratto con fm1-base (base/include/plat.h). */
#pragma once
#include <stdint.h>
#include "plat.h"
#define APP_NAME "UNDERSTORY"
#define APP_SPLASH_RGB RGB(158, 190, 104)
#define APP_BLOCK 256u
#define APP_CANVAS_PX (240u * 48u)              /* l'app disegna sulla propria striscia (draw.h) */
#define N_SLOTS 16
#define APP_TOUCH                               /* forza dei tasti (lib/touch.h): spenta finche' SETUP > KEYS non dice TOUCH */
enum { OBJ_SETTINGS, OBJ_PANEL, OBJ_PJ0, OBJ_WORK = OBJ_PJ0 + N_SLOTS, OBJ_NOBJ };   /* OBJ_WORK: il lavoro in corso, salvato da solo */
#define APP_STORE_MAP {0xFC000u, 0xDC000u, 0x98000u, 0x9A000u, 0x9C000u, 0x9E000u, 0xA0000u, 0xA2000u, 0xA4000u, 0xA6000u, \
                       0xA8000u, 0xAA000u, 0xAC000u, 0xAE000u, 0xB0000u, 0xB2000u, 0xB4000u, 0xB6000u, 0xB8000u}
/* copia e ripristino via USB (fm1.toml backup = true; base/tools/fm1_backup.py --magic USTB): impostazioni, i 16 slot, il lavoro in corso */
#define APP_BACKUP_OBJS {OBJ_SETTINGS, OBJ_PJ0, OBJ_PJ0 + 1, OBJ_PJ0 + 2, OBJ_PJ0 + 3, OBJ_PJ0 + 4, OBJ_PJ0 + 5, OBJ_PJ0 + 6, OBJ_PJ0 + 7, \
                         OBJ_PJ0 + 8, OBJ_PJ0 + 9, OBJ_PJ0 + 10, OBJ_PJ0 + 11, OBJ_PJ0 + 12, OBJ_PJ0 + 13, OBJ_PJ0 + 14, OBJ_PJ0 + 15, OBJ_WORK}
#define APP_BACKUP_MAGIC 0x42545355u            /* "USTB" */
#define APP_BACKUP_VERSION 1
#define APP_BACKUP_WHAT "replaces all 16 slots"
int app_backup_playing(void);
void app_backup_flush(void);
void app_backup_hold(int on);
void app_backup_restored(void);
void app_init(void);
void app_render(int32_t *lr, uint32_t n, uint32_t master_q12);
void app_panic(void);
void app_ui_init(void);
void app_frame(void);
void app_input_only(void);
void app_say(const char *a, const char *b);
