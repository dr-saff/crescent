/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 the Crescent project */
/* Crescent's own fixed colors, replacing fm1-base's generic THEME-selectable palette (device/gfx.c's C_HI/
 * C_AMB, which pick a color from whichever of the five built-in palettes GLOBAL has set): Crescent is meant to
 * look like Crescent, not whichever theme a generic firmware's settings screen landed on. Mostly monochrome
 * (device/gfx.c's C_BLACK/C_LINE/C_DIM/C_GRAY stay in use as-is -- they're neutral greys in every built-in
 * palette already, so they fit this theme too), with one dominant accent and two secondary ones, named by what
 * they mean rather than scattered hex literals through every screen's draw function. RGB() is device/gfx.c's
 * macro (in scope here: this header is included from app.c, after gfx.c, in the unity build). */
#pragma once

#define CR_YELLOW RGB(255, 184, 0)    /* #FFB800, Digitakt 1's yellow: the dominant accent -- dials, the current
                                       * choice in a list, "this is on/active" generally */
#define CR_WHITE  RGB(240, 232, 216)  /* a warm, slightly dirty off-white, not pure #FFFFFF: a second kind of
                                       * highlight -- a cursor/position marker distinct from "selected" yellow */
#define CR_GREEN  RGB(150, 225, 170)  /* a light, easy green: "alive" feedback -- the transport actually running,
                                       * a Raintree branch that just fired -- distinct from the static yellow UI */
#define CR_YELLOW_DIM RGB(95, 69, 0)  /* CR_YELLOW at ~37% brightness: a secondary layer behind a screen's main
                                       * curve -- EDIT's filtered-waveform preview behind the frequency response */
#define CR_GREEN_DIM  RGB(56, 95, 68) /* CR_GREEN at ~37% brightness: 3D shadow rim on the active green marble */
#define CR_RED        RGB(255, 90, 70)  /* alarms only: HOME's audio CPU past 90 % and late audio blocks */
