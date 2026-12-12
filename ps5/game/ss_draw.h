/*
 * Copyright (C) 2026 RedHotBallBag
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#pragma once

#include "../gfx/vkr.h"
#include "ss.h"
#include "ss_atlas.h"

struct ss_art {
    int atlas;
    int bg[5];
    int key;
    int story[4];
    int ending[4];
    int cat_card;
};

static inline uint32_t
ss_rgba(uint32_t hex, float a)
{
    int al = (int)(a * 255.0f + 0.5f);
    al = al < 0 ? 0 : al > 255 ? 255 : al;
    return VKR_RGBA((hex >> 16) & 255, (hex >> 8) & 255, hex & 255, al);
}

void ss_sprite(struct vkr *r, struct ss_art const *art, int spr, int frame, float cx, float cy, float scale, bool flip_x,
               bool flip_y, uint32_t tint);
void ss_wizard(struct vkr *r, struct ss_art const *art, int player, int anim, int frame, float x, float y, int facing,
               float sx, float sy, float alpha);
void ss_monster(struct vkr *r, struct ss_art const *art, int kind, int frame, float cx, float cy, float scale, int facing,
                bool angry, bool hurt, float alpha);
void ss_bubble(struct vkr *r, struct ss_art const *art, uint32_t colour, float cx, float cy, float radius, float alpha);
uint32_t ss_bubble_colour(int type);
uint32_t ss_env_colour(int env);
int ss_bubble_icon(int type);
void ss_bomb(struct vkr *r, float cx, float cy, float size, float t);
void ss_playfield(struct vkr *r, struct ss_art const *art, struct ss_game const *g, float ox, float oy);
void ss_label(struct vkr *r, float size, float cx, float y, uint32_t colour, char const *text, float alpha);
