/*
 * Copyright (C) 2026 RedHotBallBag
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "../gfx/vkr.h"
#include "ss.h"

enum {
    PAD_L3 = 0x2, PAD_R3 = 0x4, PAD_OPTIONS = 0x8,
    PAD_UP = 0x10, PAD_RIGHT = 0x20, PAD_DOWN = 0x40, PAD_LEFT = 0x80,
    PAD_L2 = 0x100, PAD_R2 = 0x200, PAD_L1 = 0x400, PAD_R1 = 0x800,
    PAD_TRIANGLE = 0x1000, PAD_CIRCLE = 0x2000, PAD_CROSS = 0x4000, PAD_SQUARE = 0x8000,
    PAD_TOUCHPAD = 0x100000,
};

struct app_input {
    uint32_t held;
    uint32_t pressed;
    bool connected;
};

struct app_env {
    char data_dir[200];
    char asset_dir[200];
    void (*log)(char const *fmt, ...);
};

struct app;

struct app *app_create(struct app_env const *env);
void app_frame(struct app *a, struct app_input const pads[2], double now, struct vkr *r);
void app_audio_pull(struct app *a, int16_t *lr, size_t frames);
void app_rumble(struct app const *a, int player, uint8_t *large, uint8_t *small);
bool app_wants_exit(struct app const *a);
void app_shutdown(struct app *a);

enum {
    APP_SC_TITLE, APP_SC_JOIN, APP_SC_PLAY, APP_SC_PAUSE, APP_SC_END, APP_SC_SCORES, APP_SC_TROPHIES,
    APP_SC_SETTINGS, APP_SC_HELP, APP_SC_SELECT, APP_SC_STORY, APP_SC_OUTRO, APP_SC_CREDITS
};
