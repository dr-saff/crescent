/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 the Crescent project */
/* Crescent: a single-part FM-1 synth, OP-1-style (one screen per function, a knob-per-function page, no
 * drawings/animation in this alpha). This header is the app's half of the contract with the platform
 * (device/unity.c, host/plat_host.c). See docs/ALPHA.md (repo root) for the screen map and every judgment call
 * this alpha makes where the spec was open. */
#pragma once
#include <stdint.h>
#include "plat.h"

#define APP_NAME "CRESCENT"
#define APP_SPLASH_RGB RGB(150, 100, 220)
#define APP_SPLASH                       /* app_splash: the moon logo from the first frame, not fm1-base's
                                         * name on grey (device/main_fm1.c splash) */
#define APP_BIG_FONT FONT_M              /* Crescent never uses FONT_L (reclaims ~20 KiB of Flash) */
#define APP_FONT_CACHE 1536u             /* decoded-glyph LRU cache for font_pack (saves 1,536 B SRAM) */
#define APP_FONT_CACHE_BITS 6            /* 64 slots matches 1,536 B pool (saves 384 B SRAM) */
#define APP_BLOCK 256u                   /* frames per audio block: 5.8 ms at 44.1 kHz */
/* device/gfx.c's off-screen canvas defaults to 240x144 (X0X's two-band layout); app.c draws the whole 240x240
 * screen in one cv_begin/cv_blit pass, so it needs the full area -- without this, anything below y=144 (found
 * the hard way: the knob dials, their labels, the bottom of some option lists) is silently clipped, not drawn. */
#define APP_CANVAS_PX (240u * 240u)
#define APP_CANVAS_8BIT 1                /* 8-bit palette canvas (57,600 B vs 115,200 B; -56.6 KiB net SRAM) */
#define APP_SINGLE_PALETTE 1             /* fixed default theme (elides unused PALETTES[5] table & pal[5] BSS) */

/* the store: the patch (osc/filter/env/lfo/fx settings -- SAVE), the panel calibration (the platform's), and the
 * ARP screen's settings (SAVE too: its own object, so the patch's layout and saved copies stay as they were) */
enum { OBJ_PATCH, OBJ_PANEL, OBJ_ARP, OBJ_NOBJ };
#define APP_STORE_MAP         {0x97000u, 0x99000u, 0x9B000u}
#define APP_STORE_PAYLOAD_MAX 1024u      /* OBJ_PATCH/OBJ_ARP/OBJ_PANEL are all <512 B */
#define APP_STORE_BUF         ui_scratch /* main-loop-only, disjoint from bu_buf[0..1023] & sysex[0..1879] */
#define APP_STORE_BUF_OFF     2048u      /* uses ui_scratch[2048..3071] (-3,840 B static BSS) */

/* Factory CRSB sample bank resource region (0xBB000..0xDFFFF = 37 sectors = 148 KiB, outside app Flash;
 * user-uploaded sample banks live at 0x9D000..0xBAFFF = 120 KiB and are never overwritten by firmware updates) */
#define APP_RES_BASE    0xBB000u
#define APP_RES_SECTORS 37u

/* USB backup/restore (required by FM1B_RES; borrows Crescent's main-loop ui_scratch[3840] for 0 B extra pool SRAM) */
#define APP_BACKUP_OBJS    {OBJ_PATCH, OBJ_ARP}
#define APP_BACKUP_MAGIC   0x4B425243u /* "CRBK" */
#define APP_BACKUP_VERSION 1u
#define APP_BACKUP_WHAT    "replaces saved patch"
#define APP_BACKUP_BUF     ui_scratch
int  app_backup_playing(void);
void app_backup_flush(void);
void app_backup_hold(int on);
void app_backup_restored(void);

/* the contract: the platform calls these */
void app_init(void);
void app_render(int32_t *lr, uint32_t n, uint32_t master_q12);
void app_panic(void);
void app_ui_init(void);
void app_frame(void);
void app_input_only(void);
void app_say(const char *a, const char *b);

/* live WebMIDI preset manager SysEx transport (crescent/preset.h) */
#define APP_SYSEX
int app_sysex(const uint8_t *p, uint32_t n);

/* live battery divider ADC reading for % display and charging/low-battery status */
#define APP_BATTERY_RAW

/* the host simulator's checks (host/plat_host.c "expect") */
#define APP_HOST_EXPECT
int app_expect(const char *what, int *got);
