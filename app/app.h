/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Riyaz authors */
/* Riyaz's half of the contract with fm1-base (device/unity.c, host/plat_host.c). */
#pragma once
#include <stdint.h>
#include "plat.h"

#define APP_NAME "RIYAZ"
#define APP_SPLASH_RGB RGB(232, 160, 48)
#define APP_BLOCK 256u                   /* frames per audio block: 5.8 ms at 44.1 kHz */
#define APP_TOUCH                        /* velocity and pressure from the keys (lib/touch.h) */
#define APP_BLE_AT_BOOT 1

/* the store: the session, the panel calibration (the platform's) and Bluetooth's pairings */
enum { OBJ_SETTINGS, OBJ_PANEL, OBJ_BLE, OBJ_NOBJ };
#define APP_STORE_MAP {0xFC000u, 0xDC000u, 0xDE000u}

/* the resource region: the tabla's sample bank (fm1.toml resources; tools/pack_bank.py), the data area below the
 * store's objects: 0x97000..0xDBFFF */
#define APP_RES_BASE 0x97000u
#define APP_RES_SECTORS 69u

/* backup and restore of the session over USB (fm1.toml backup: the resource region's transfer is the restore's) */
#define APP_BACKUP_OBJS {OBJ_SETTINGS}
#define APP_BACKUP_MAGIC 0x5A595252u      /* "RRYZ" */
#define APP_BACKUP_VERSION 1
#define APP_BACKUP_WHAT "replaces the saved session"
int app_backup_playing(void);
void app_backup_flush(void);
void app_backup_hold(int on);
void app_backup_restored(void);

#define APP_FILE_OBJS {{OBJ_SETTINGS, PLAT_FK_SETTINGS, PLAT_FF_READ | PLAT_FF_WRITE, "session"}}
int app_file_busy(void);
void app_file_changed(uint32_t obj);

void app_init(void);
void app_render(int32_t *lr, uint32_t n, uint32_t master_q12);
void app_panic(void);
void app_ui_init(void);
void app_frame(void);
void app_input_only(void);
void app_say(const char *a, const char *b);

/* the host simulator's checks: see app_expect in app.c */
#define APP_HOST_EXPECT
int app_expect(const char *what, int *got);
