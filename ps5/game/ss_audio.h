/*
 * Copyright (C) 2026 RedHotBallBag
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#pragma once

#include "ss.h"
#include <stddef.h>

void ss_audio_init(void);
bool ss_audio_load_tune(int track, char const *path);
void ss_audio_volumes(int music, int sfx);
void ss_audio_music(int track);
void ss_audio_hurry(bool hurry);
void ss_audio_event(int type, int arg);
void ss_audio_ui_move(void);
void ss_audio_ui_back(void);
void ss_audio_ui_confirm(void);
void ss_audio_pull(int16_t *lr, size_t frames);
