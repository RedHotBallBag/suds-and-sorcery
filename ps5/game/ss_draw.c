/*
 * Copyright (C) 2026 RedHotBallBag
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "ss_draw.h"
#include "ss_math.h"

#define K 3.0f

#define WIZ_AX 38.0f
#define WIZ_AY 83.0f
#define SINK 3.0f
#define LEDGE_GAP 18.0f

static uint32_t const k_bubble_cols[SS_BUBBLES] = {0x8BD8FF, 0xFF8A3C, 0xA5F3FC, 0xFFE14A, 0xD29BFF, 0x3B9BFF, 0xFF8FA3};

int
ss_bubble_icon(int type)
{
    static int const icon[SS_BUBBLES] = {SPR_BUBBLE, SPR_ORB_FIRE, SPR_ORB_ICE, SPR_ORB_ZAP, SPR_ORB_GIANT, SPR_ORB_WATER, SPR_BUBBLE};
    return icon[type];
}
static uint32_t const k_env_cols[7] = {0xFFFFFF, 0xFFE14A, 0xFF8A3C, 0x4FA8FF, 0xFF9AD5, 0xFF8FA3, 0xA5F3FC};

uint32_t ss_bubble_colour(int type) { return k_bubble_cols[type]; }
uint32_t ss_env_colour(int env) { return k_env_cols[env]; }

static void
sprite_rect(struct vkr *r, struct ss_art const *art, int spr, int frame, float x, float y, float w, float h, bool flip_x,
            bool flip_y, uint32_t tint)
{
    if (art->atlas < 0)
        return;
    struct ss_sprite const *s = &ss_sprites[spr];
    frame %= s->frames;
    if (frame < 0)
        frame += s->frames;
    int per = (SS_ATLAS_W - s->x) / s->step;
    if (per < 1)
        per = 1;
    float u0 = (float)(s->x + frame % per * s->step) / SS_ATLAS_W, u1 = u0 + (float)s->w / SS_ATLAS_W;
    float v0 = (float)(s->y + frame / per * (s->h + 2)) / SS_ATLAS_H, v1 = v0 + (float)s->h / SS_ATLAS_H;
    if (flip_x) { float t = u0; u0 = u1; u1 = t; }
    if (flip_y) { float t = v0; v0 = v1; v1 = t; }
    vkr_image_uv(r, art->atlas, x, y, w, h, u0, v0, u1, v1, tint);
}

void
ss_sprite(struct vkr *r, struct ss_art const *art, int spr, int frame, float cx, float cy, float scale, bool flip_x,
          bool flip_y, uint32_t tint)
{
    float w = ss_sprites[spr].w * scale, h = ss_sprites[spr].h * scale;
    sprite_rect(r, art, spr, frame, cx - w / 2, cy - h / 2, w, h, flip_x, flip_y, tint);
}

void
ss_wizard(struct vkr *r, struct ss_art const *art, int player, int anim, int frame, float x, float y, int facing,
          float sx, float sy, float alpha)
{
    int base = player ? SPR_PUFF_IDLE : SPR_PIP_IDLE, spr = base;
    if (anim == SS_AN_RUN) spr = base + 1;
    else if (anim == SS_AN_BLOW) { spr = base + 2; if (frame > 7) frame = 7; }
    else if (anim == SS_AN_JUMP) spr = base + 3;
    else if (anim == SS_AN_HURT) spr = base + 4;
    float w = 86 * sx, h = 86 * sy;
    float ax = (facing >= 0 ? WIZ_AX : 86 - WIZ_AX) * sx;
    sprite_rect(r, art, spr, frame, x - ax, y - WIZ_AY * sy, w, h, facing < 0, false, ss_rgba(0xFFFFFF, alpha));
}

static int
monster_sprite(int kind, bool angry, bool hurt)
{
    static int const base[SS_ENEMY_KINDS] = {SPR_BLOBBER, SPR_SPITTER, SPR_BATWING, SPR_SHROOM, SPR_CRAB, SPR_JELLY,
                                             SPR_PUFFER, SPR_EEL, SPR_ANGLER, SPR_SNOWLING, SPR_PENGUIN, SPR_WISP,
                                             SPR_IMP, SPR_LEAPER, SPR_SHELL, SPR_KING, SPR_OCTO, SPR_YETI, SPR_GOLEM, SPR_BOSS};
    return base[kind] + (hurt && kind >= SS_KING ? 2 : angry ? 1 : 0);
}

void
ss_monster(struct vkr *r, struct ss_art const *art, int kind, int frame, float cx, float cy, float scale, int facing,
           bool angry, bool hurt, float alpha)
{
    if (kind == SS_SNOWLING)
        frame %= 8;
    else if (kind == SS_PENGUIN)
        frame %= 6;
    else if (kind == SS_IMP || kind == SS_LEAPER || kind == SS_SHELL || kind == SS_GRUBBLE)
        frame %= 8;
    else if (kind != SS_SPITTER && kind != SS_PUFFER && kind != SS_EEL && kind != SS_ANGLER && kind != SS_WISP)
        frame &= 3;
    ss_sprite(r, art, monster_sprite(kind, angry, hurt), frame, cx, cy, scale, facing < 0, false, ss_rgba(0xFFFFFF, alpha));
}

void
ss_bubble(struct vkr *r, struct ss_art const *art, uint32_t colour, float cx, float cy, float radius, float alpha)
{
    sprite_rect(r, art, SPR_BUBBLE, 0, cx - radius * 1.08f, cy - radius * 1.08f, radius * 2.16f, radius * 2.16f, false, false,
                ss_rgba(colour, alpha));
}

static void
glow(struct vkr *r, float x, float y, float radius, uint32_t hex, float a)
{
    vkr_blend(r, true);
    vkr_glow(r, x, y, radius, ss_rgba(hex, a), 0.35f);
    vkr_blend(r, false);
}

void
ss_bomb(struct vkr *r, float cx, float cy, float size, float t)
{
    float by = cy + size * 0.18f;
    vkr_circle(r, cx, by, size + 3, ss_rgba(0xFFFFFF, 0.85f));
    vkr_circle(r, cx, by, size, ss_rgba(0x1B1430, 1));
    vkr_circle(r, cx - size * 0.35f, by - size * 0.35f, size * 0.24f, ss_rgba(0x8C7FC0, 1));
    vkr_rect(r, cx + size * 0.2f, by - size * 1.25f, size * 0.55f, size * 0.45f, ss_rgba(0x7A6FA8, 1));
    float fx = cx + size * 0.95f, fy = by - size * 1.65f;
    vkr_line(r, cx + size * 0.5f, by - size * 1.2f, fx, fy, size * 0.18f, ss_rgba(0xE8C58A, 1));
    float spark = size * (0.28f + 0.1f * ss_sin(t * 30));
    glow(r, fx, fy, spark * 3.2f, 0xFFB030, 0.8f);
    vkr_circle(r, fx, fy, spark, ss_rgba(0xFFF3B0, 1));
}

void
ss_label(struct vkr *r, float size, float cx, float y, uint32_t colour, char const *text, float alpha)
{
    float x = cx - vkr_text_width(r, VKR_DISPLAY, size, text) / 2;
    uint32_t dark = ss_rgba(0x0A0618, alpha);
    float o = size * 0.1f;
    vkr_text(r, VKR_DISPLAY, size, x + o, y + o, dark, text);
    vkr_text(r, VKR_DISPLAY, size, x - o * 0.6f, y, dark, text);
    vkr_text(r, VKR_DISPLAY, size, x, y - o * 0.6f, dark, text);
    vkr_text(r, VKR_DISPLAY, size, x, y, ss_rgba(colour, alpha), text);
}

static uint32_t
packed_hex(uint32_t c)
{
    return ((c & 255) << 16) | (c & 0xFF00) | ((c >> 16) & 255);
}

static void
lava_tile(struct vkr *r, struct ss_game const *g, int c, int row, float x, float y)
{
    float t = g->tick;
    vkr_rect(r, x, y + 6, 48, 42, ss_rgba(0xC8340A, 1));
    for (int k = 0; k < 3; k++) {
        float bx = ss_mod(t * (14 + k * 9) + (c * 37 + k * 61) % 48, 60) - 12;
        vkr_rect(r, x + (bx < 0 ? 0 : bx), y + 14 + k * 11, ss_min(24, 48 - (bx < 0 ? 0 : bx)), 5, ss_rgba(k == 1 ? 0xFFD040 : 0xFF8A1E, 0.85f));
    }
    float wave = ss_sin(t * 3 + c * 1.7f) * 2;
    vkr_rect(r, x, y + 4 + wave, 48, 7, ss_rgba(0xFFE070, 1));
    vkr_rect(r, x, y + 9 + wave, 48, 3, ss_rgba(0xFF7A1A, 1));
    float bub = ss_mod(t * 0.7f + c * 0.31f + row * 0.17f, 1.0f);
    if (bub < 0.5f)
        vkr_circle(r, x + 10 + (float)((c * 13) % 28), y + 10 + wave, 2 + bub * 10, ss_rgba(0xFFC040, 0.9f - bub));
    glow(r, x + 24, y - 6, 62, 0xFF7A20, 0.18f + 0.06f * ss_sin(t * 4 + c));
}

static void
tiles(struct vkr *r, struct ss_art const *art, struct ss_game const *g, float ox, float oy)
{
    int w = g->level.world;
    static int const k_stone[5] = {SPR_STONE_WOODS, SPR_STONE_SEA, SPR_STONE_SNOW, SPR_STONE_EMBER, SPR_STONE_CASTLE};
    static int const k_top[5] = {SPR_STONETOP_WOODS, SPR_STONETOP_SEA, SPR_STONETOP_SNOW, SPR_STONETOP_EMBER, SPR_STONETOP_CASTLE};
    static int const k_ledge[5] = {SPR_LEDGE_WOODS, SPR_LEDGE_SEA, SPR_LEDGE_SNOW, SPR_LEDGE_EMBER, SPR_LEDGE_CASTLE};
    int stone = k_stone[w], top = k_top[w], ledge = k_ledge[w];
    for (int row = 0; row < SS_ROWS; row++)
        for (int c = 0; c < SS_COLS; c++)
            if (g->grid[row][c] && g->grid[row][c] != 6)
                vkr_rect(r, ox + c * 48 + 8, oy + row * 48 + 10, 48, g->grid[row][c] >= 2 && g->grid[row][c] <= 4 ? 24 : 48, ss_rgba(0x05030F, 0.32f));
    for (int row = 0; row < SS_ROWS; row++)
        for (int c = 0; c < SS_COLS; c++) {
            bool under = false;
            for (int i = 0; i < g->nice; i++)
                under |= g->ice[i].kind == 1 && g->ice[i].col == c && g->ice[i].row == row;
            if (g->grid[row][c] == 6 || under)
                lava_tile(r, g, c, row, ox + c * 48, oy + row * 48);
        }
    for (int i = 0; i < g->nice; i++)
        if (g->ice[i].kind == 2) {
            float back = g->ice[i].t < 1.6f ? 0.18f + 0.3f * (((int)(g->tick * 14)) % 2) : 0.1f;
            vkr_rect(r, ox + g->ice[i].col * 48, oy + g->ice[i].row * 48 + 6, 48, 42, ss_rgba(0xFF6A1A, back));
        }
    for (int row = 0; row < SS_ROWS; row++)
        for (int c = 0; c < SS_COLS; c++) {
            int t = g->grid[row][c];
            float x = ox + c * 48, y = oy + row * 48;
            if (t == 1) {
                bool open = row > 0 && g->grid[row - 1][c] != 1;
                sprite_rect(r, art, open ? top : stone, (c + row) & 1, x, y, 48, 48, false, false, 0xFFFFFFFFu);
            } else if (t == 2 || t == 3 || t == 4) {
                bool l = c > 0 && g->grid[row][c - 1], rt = c < SS_COLS - 1 && g->grid[row][c + 1];
                float shake = t == 4 && g->crack[row][c] > 0 ? ss_sin(g->tick * 70 + c) * 3 : 0;
                bool const crumble = t == 4 && w >= 3;
                sprite_rect(r, art, t == 3 ? SPR_LEDGE_GLASS : t == 4 && !crumble ? SPR_LEDGE_CRACK : ledge, l && rt ? 1 : l ? 2 : rt ? 0 : 3, x + shake, y, 48, 48, false, false, crumble ? ss_rgba(0xD8A080, 1) : 0xFFFFFFFFu);
                if (crumble) {
                    uint32_t hot = ss_rgba(g->crack[row][c] > 0 ? 0xFFE070 : 0xFF7A20, 0.95f);
                    vkr_line(r, x + shake + 8, y + 3, x + shake + 18, y + 12, 3, hot);
                    vkr_line(r, x + shake + 18, y + 12, x + shake + 14, y + 22, 3, hot);
                    vkr_line(r, x + shake + 32, y + 2, x + shake + 29, y + 11, 3, hot);
                    vkr_line(r, x + shake + 29, y + 11, x + shake + 40, y + 20, 3, hot);
                }
            } else if (t == 5) {
                float a = 0.92f;
                for (int i = 0; i < g->nice; i++)
                    if (g->ice[i].kind == 1 && g->ice[i].col == c && g->ice[i].row == row && g->ice[i].t < 1.4f && ((int)(g->tick * 14)) % 2)
                        a = 0.4f;
                sprite_rect(r, art, SPR_ICE, 0, x, y, 48, 48, false, false, ss_rgba(0xFFFFFF, a));
            }
            else if (t == 7)
                sprite_rect(r, art, SPR_GOLDBLOCK, 0, x, y, 48, 48, false, false, 0xFFFFFFFFu);
            else if (g->crack[row][c] < 0)
                sprite_rect(r, art, w >= 3 ? ledge : SPR_LEDGE_CRACK, 1, x, y, 48, 48, false, false,
                            ss_rgba(0xFFFFFF, 0.12f + 0.4f * ss_clamp(1 + g->crack[row][c], 0, 1)));
        }
}

static void
sea_scene(struct vkr *r, struct ss_art const *art, struct ss_game const *g, float ox, float oy)
{
    float t = g->tick;
    struct ss_level const *l = &g->level;
    for (int i = 0; i < l->ndeco; i++) {
        static int const k_snow[4] = {SPR_PINE, SPR_CRYSTALS, SPR_ROCK, SPR_SNOWPILE};
        static int const k_ash[4] = {SPR_DEADTREE, SPR_REDCRYSTAL, SPR_ASHROCK, SPR_BOULDER};
        int spr = l->world == 3 ? k_ash[l->deco[i].kind & 3] : l->world == 2 ? k_snow[l->deco[i].kind & 3] : l->deco[i].kind ? SPR_CORAL : SPR_WEED;
        float h = (float)ss_sprites[spr].h;
        ss_sprite(r, art, spr, 0, ox + (l->deco[i].x + 8) * K, oy + l->deco[i].y * K - h / 2 + SINK + 2, 1.0f, i & 2, false, 0xFFFFFFFFu);
    }
    for (int i = 0; i < l->ncur; i++) {
        float vx = l->cur[i].vx * (l->flip ? (float)g->cur_dir : 1.0f), bx = ox + l->cur[i].x * K, by = oy + l->cur[i].y * K;
        float bw = l->cur[i].w * K, bh = l->cur[i].h * K;
        vkr_rect(r, bx, by, bw, bh, ss_rgba(0x9FE8FF, 0.07f));
        for (int k = 0; k < 16; k++) {
            float x = bx + ss_mod(k * 211.0f + t * vx * K * 1.3f, bw), y = by + 12 + ss_mod(k * 97.0f, bh - 24);
            float a = 0.18f + 0.14f * ss_sin(t * 2 + k);
            vkr_rect(r, x, y, 44, 4, ss_rgba(0xE0F7FF, a));
            float tip = vx > 0 ? 44.0f : 0.0f, dir = vx > 0 ? -1.0f : 1.0f;
            vkr_tri(r, x + tip + dir * -6, y + 2, x + tip + dir * 8, y - 6, x + tip + dir * 8, y + 10, ss_rgba(0xE0F7FF, a));
        }
    }
    for (int i = 0; i < l->nvent && l->geysers; i++) {
        if (g->lava_speed > 0 && l->vent[i].y > g->lava_y + 4)
            continue;
        float vx = ox + l->vent[i].x * K, vy = oy + l->vent[i].y * K;
        int st = ss_geyser_state(g, i);
        float gh = (float)ss_sprites[SPR_GEYSER].h, mound_y = vy - gh / 2 + SINK + 2;
        float crater = mound_y - gh / 2 + gh * 0.34f;
        if (st == 2) {
            float at = ss_mod(g->geyser[i].t, SS_GEYSER_PERIOD) - (SS_GEYSER_QUIET + SS_GEYSER_WARN), span = SS_GEYSER_PERIOD - SS_GEYSER_QUIET - SS_GEYSER_WARN;
            float rise = ss_clamp(at / 0.18f, 0, 1), fall = ss_clamp((span - at) / 0.25f, 0, 1), height = (crater - (vy - SS_GEYSER_H * K)) * rise * (0.55f + 0.45f * fall);
            glow(r, vx, crater - height / 2, 70 + height * 0.3f, 0xFF6A10, 0.35f * fall);
            static uint32_t const k_col[3] = {0xD8340F, 0xFF8A1E, 0xFFF0A0};
            static float const k_wid[3] = {1.0f, 0.68f, 0.34f}, k_len[3] = {1.0f, 0.88f, 0.66f};
            for (int layer = 0; layer < 3; layer++)
                for (int k = 0; k < 14; k++) {
                    float f = (float)k / 13.0f, len = height * k_len[layer];
                    float rad = (11.0f * K * k_wid[layer]) * (1.0f - 0.78f * f) * (0.9f + 0.1f * ss_sin(t * 25 + k * 1.7f));
                    float x = vx + ss_sin(t * 17 + k * 0.8f + layer) * 3.5f * f * K;
                    vkr_circle(r, x, crater - f * len, rad, ss_rgba(k_col[layer], layer == 0 ? 0.9f : 0.95f));
                }
            for (int k = 0; k < 6; k++) {
                float f = ss_mod(t * 1.8f + k * 0.37f, 1.0f);
                vkr_circle(r, vx + ss_sin(k * 5.3f + t * 3) * 14 * K, crater - height - f * 30, 2.5f * (1 - f), ss_rgba(0xFFD060, 0.9f * (1 - f) * fall));
            }
        }
        ss_sprite(r, art, SPR_GEYSER, 0, vx, mound_y, 1.0f, false, false, 0xFFFFFFFFu);
        if (st == 1) {
            float pulse = 0.5f + 0.5f * ss_sin(t * 30), a = ss_clamp((ss_mod(g->geyser[i].t, SS_GEYSER_PERIOD) - SS_GEYSER_QUIET) / SS_GEYSER_WARN, 0, 1);
            glow(r, vx, crater, 38 + 26 * a, 0xFF7A1A, 0.3f + 0.4f * pulse);
            for (int k = 0; k < 3; k++)
                vkr_circle(r, vx + (k - 1) * 6 * K, crater - (2 + 10 * a * (1 + ss_sin(t * 35 + k))) * K, (3 + 3 * a) * K, ss_rgba(k == 1 ? 0xFFE070 : 0xFF8A1E, 0.9f));
        }
    }
    for (int i = 0; i < l->nvent && !l->geysers; i++) {
        float vx = ox + l->vent[i].x * K, vy = oy + l->vent[i].y * K;
        for (int k = 0; k < 9; k++) {
            float f = ss_mod(t * 0.9f + k * 0.37f, 1.0f);
            ss_bubble(r, art, 0xBFEFFF, vx + ss_sin(t * 3 + k * 2) * 12, vy - 18 - f * SS_VENT_H * K, 7 + (k % 3) * 3, 0.55f * (1 - f));
        }
        float h = (float)ss_sprites[SPR_VENT].h;
        ss_sprite(r, art, SPR_VENT, 0, vx, vy - h / 2 + SINK + 2, 1.0f, false, false, 0xFFFFFFFFu);
    }
    for (int i = 0; i < l->nclam; i++) {
        bool open = ss_clam_open(g, i);
        int spr = open ? SPR_CLAM_OPEN : SPR_CLAM_SHUT;
        float h = (float)ss_sprites[spr].h, cx = ox + (l->clam[i].x + 13) * K, cy = oy + l->clam[i].y * K;
        float shiver = !open && !g->clam[i].got && (int)(g->clam[i].t * 10 + (float)i * 22) % 44 >= 40 ? ss_sin(t * 50) * 2 : 0;
        ss_sprite(r, art, spr, 0, cx + shiver, cy - h / 2 + SINK + 2, 1.0f, false, false, 0xFFFFFFFFu);
        if (open) {
            glow(r, cx, cy - 30, 70, 0xFFFFFF, 0.35f);
            ss_sprite(r, art, SPR_PEARL, 0, cx, cy - 36 + ss_sin(t * 4 + i) * 3, 1.0f, false, false, 0xFFFFFFFFu);
        }
    }
}

static void
icicles(struct vkr *r, struct ss_art const *art, struct ss_game const *g, float ox, float oy)
{
    int spr = g->level.world == 3 || g->level.geysers ? SPR_FALLROCK : SPR_ICICLE;
    float h = (float)ss_sprites[spr].h;
    if (g->yeti.iced) {
        float y = oy + (SS_LH - SS_TILE) * K;
        vkr_rect(r, ox + SS_TILE * K, y - 4, (SS_LW - 2 * SS_TILE) * K, 14, ss_rgba(0x78E0FA, 0.75f));
        vkr_rect(r, ox + SS_TILE * K, y - 4, (SS_LW - 2 * SS_TILE) * K, 3, ss_rgba(0xFFFFFF, 0.95f));
    }
    for (int i = 0; i < g->level.nicicle; i++) {
        if (g->level.boss && g->icicle[i].shake > 0) {
            int c = (int)(g->level.icicle[i].x / SS_TILE), end = (int)(g->level.icicle[i].y / SS_TILE) + 1;
            while (end < SS_ROWS - 1 && !g->grid[end][c])
                end++;
            vkr_rect(r, ox + g->level.icicle[i].x * K - 24, oy + SS_TILE * K, 48, (float)((end - 1) * SS_TILE) * K,
                     ss_rgba(0x9FE8FF, 0.12f + 0.1f * ss_sin(g->tick * 24)));
        }
        float grow = g->icicle[i].gone > 0 ? ss_clamp(1 - g->icicle[i].gone / 1.2f, 0, 1) : 1;
        if (grow <= 0)
            continue;
        float shake = g->icicle[i].shake > 0 ? ss_sin(g->tick * 70) * 5 : 0;
        float x = ox + g->level.icicle[i].x * K + shake, y = oy + (g->level.icicle[i].y + g->icicle[i].drop) * K;
        int col = (int)(g->level.icicle[i].x / SS_TILE), row = (int)(g->level.icicle[i].y / SS_TILE) - 1;
        if (row >= 0 && g->grid[row][col] != 1)
            y -= ss_max(0, LEDGE_GAP - g->icicle[i].drop * K);
        if (g->icicle[i].shake > 0)
            glow(r, x, y + h / 2, 46, 0xFFFFFF, 0.35f);
        ss_sprite(r, art, spr, 0, x, y + h * grow / 2 - 2, grow, false, false, 0xFFFFFFFFu);
    }
}

static void
tentacles(struct vkr *r, struct ss_art const *art, struct ss_game const *g, float ox, float oy)
{
    float floor = oy + (SS_LH - SS_TILE) * K, top = floor - 110 * K;
    for (int k = 0; k < 2; k++) {
        float cx = ox + g->tent[k].x * K;
        if (g->tent[k].t > 0) {
            float pulse = 0.25f + 0.15f * ss_sin(g->tick * 24);
            vkr_rect(r, cx - 11 * K, top, 22 * K, 110 * K, ss_rgba(0xF43F5E, pulse * 0.6f));
            vkr_ring(r, cx - 11 * K, top, 22 * K, 110 * K, 4, 3, ss_rgba(0xFB7185, 0.5f + pulse));
            vkr_rect(r, cx - 11 * K, floor - 8, 22 * K, 8, ss_rgba(0xFFE4E6, 0.5f + pulse));
        } else if (g->tent[k].up > 0) {
            float rise = ss_min(1, (0.6f - g->tent[k].up) / 0.12f), fall = ss_min(1, g->tent[k].up / 0.15f), p = ss_min(rise, fall);
            float w = (float)ss_sprites[SPR_TENTACLE].w * 1.7f, h = 110 * K * p;
            sprite_rect(r, art, SPR_TENTACLE, 0, cx - w / 2, floor - h, w, h, false, false, 0xFFFFFFFFu);
        }
    }
}

static void
darkness(struct vkr *r, struct ss_game const *g, float ox, float oy, float level)
{
    struct { float x, y, rad; } lit[48];
    int n = 0;
    for (int i = 0; i < 2; i++) {
        struct ss_player const *p = &g->players[i];
        if (p->active && (p->lives > 0 || p->dead > 0))
            lit[n++] = (typeof(lit[0])){p->x + p->w / 2, p->y + p->h / 2, 62};
    }
    for (int i = 0; i < g->norbs && n < 40; i++)
        lit[n++] = (typeof(lit[0])){g->orbs[i].x, g->orbs[i].y, g->orbs[i].radius + 20};
    for (int i = 0; i < g->nenemies && n < 44; i++) {
        struct ss_enemy const *e = &g->enemies[i];
        if (e->kind == SS_ANGLER)
            lit[n++] = (typeof(lit[0])){e->x + e->w / 2 + e->facing * 10, e->y + e->h / 2 - 11, e->telegraph > 0 ? 62 : 44};
        else
            lit[n++] = (typeof(lit[0])){e->x + e->w / 2, e->y + e->h / 2, e->boss ? 90 : e->kind == SS_EEL && e->charge > 0 ? 60 : 20};
    }
    for (int i = 0; i < g->level.nclam && n < 46; i++)
        if (ss_clam_open(g, i))
            lit[n++] = (typeof(lit[0])){g->level.clam[i].x + 13, g->level.clam[i].y - 14, 24};
    for (int i = 0; i < g->ndrops && n < 48; i++)
        {
        float half = g->drops[i].giant ? SS_GIANT_SIZE / 2.0f : 8;
        lit[n++] = (typeof(lit[0])){g->drops[i].x + half, g->drops[i].y + half, half + 10};
    }
    float const coat = 1 - ss_sqrt(ss_max(0, 1 - level));
    uint32_t dark = ss_rgba(0x020611, coat), clear = ss_rgba(0x020611, 0);
    float const strip = 2, soft = 8, h = strip * K;
    for (int ring = 0; ring < 2; ring++)
    for (float sy = 0; sy < SS_LH; sy += strip) {
        float cy = sy + strip / 2, y = oy + sy * K;
        struct { float l, r; } iv[48];
        int m = 0;
        for (int i = 0; i < n; i++) {
            float dy = ss_fabs(lit[i].y - cy);
            float rad = lit[i].rad - 3 + ring * 12;
            if (dy >= rad)
                continue;
            float hw = ss_sqrt(rad * rad - dy * dy), l = lit[i].x - hw;
            int at = m++;
            while (at > 0 && iv[at - 1].l > l) {
                iv[at] = iv[at - 1];
                at--;
            }
            iv[at] = (typeof(iv[0])){l, lit[i].x + hw};
        }
        float cur = 0;
        for (int i = 0; i <= m; i++) {
            float a = cur, b = i < m ? iv[i].l : (float)SS_LW;
            if (i < m && iv[i].r > cur)
                cur = iv[i].r;
            if (b - a < 0.5f)
                continue;
            float sl = a > 0.5f ? soft : 0, sr = b < SS_LW - 0.5f ? soft : 0;
            if (sl + sr > b - a) {
                sl = sl ? (b - a) / (sl && sr ? 2 : 1) : 0;
                sr = sr ? (b - a) / (sl && sr ? 2 : 1) : 0;
            }
            if (sl > 0)
                vkr_rect_gradh(r, ox + a * K, y, sl * K, h, clear, dark);
            vkr_rect(r, ox + (a + sl) * K, y, (b - a - sl - sr) * K, h, dark);
            if (sr > 0)
                vkr_rect_gradh(r, ox + (b - sr) * K, y, sr * K, h, dark, clear);
        }
    }
}

static void
enemy(struct vkr *r, struct ss_art const *art, struct ss_game const *g, struct ss_enemy const *e, float ox, float oy)
{
    float cx = ox + (e->x + e->w / 2) * K, cy = oy + (e->y + e->h / 2) * K, bottom = oy + (e->y + e->h) * K;
    float alpha = 1;
    if (e->enter > 0) {
        float f = ss_min(1, e->enter / SS_ENTER_TIME);
        bottom -= f * 190;
        cy -= f * 190;
        alpha = ((int)(g->tick * 16)) % 2 ? 0.45f : 0.85f;
    }
    int frame = g->freeze_t > 0 || e->frozen > 0 ? 0 : (int)e->phase;
    if (e->hidden) {
        float px = ox + (e->x + e->w / 2) * K, py = oy + e->home_y * K;
        if (e->telegraph > 0) {
            float k = 1 - e->telegraph / SS_LEAP_WARN, rad = 12 + k * 26;
            glow(r, px, py - 4, 70 + k * 50, 0xFFB040, 0.5f);
            vkr_circle_ring(r, px, py + 6, rad + ss_sin(g->tick * 30) * 3, 4, ss_rgba(0xFFE070, 0.9f));
            vkr_circle_ring(r, px, py + 6, rad * 0.55f, 3, ss_rgba(0xFFFFFF, 0.8f));
            for (int k2 = 0; k2 < 4; k2++)
                vkr_circle(r, px + ss_sin(g->tick * 9 + k2 * 1.9f) * 18, py - ss_mod(g->tick * 40 + k2 * 17, 30), 3, ss_rgba(0xFFD060, 0.85f));
        } else
            vkr_circle_ring(r, px, py + 8, 7 + ss_mod(g->tick * 6, 8), 2, ss_rgba(0xFFC060, 0.35f));
        return;
    }
    if (e->boss) {
        float y = e->kind == SS_KING ? bottom - 76 + SINK : cy;
        if (e->angry)
            glow(r, cx, y, 150, 0xFF3050, 0.28f);
        float jitter = e->telegraph > 0 ? ss_sin(g->tick * 70) * 4 : 0;
        if (e->kind == SS_YETI) {
            static int const k_walk[4] = {11, 0, 1, 0};
            int f = k_walk[(int)(e->phase * 0.8f) & 3];
            if (g->yeti.act == SS_YETI_THROW)
                f = (int)(g->yeti.t / (e->angry ? 1.05f : 1.35f) * 12);
            else if (g->yeti.act == SS_YETI_WINDUP || g->yeti.act == SS_YETI_REST || g->yeti.act == SS_YETI_CROUCH)
                f = 1;
            else if (g->yeti.act == SS_YETI_JUMP)
                f = 7;
            else if (g->yeti.act == SS_YETI_CHARGE)
                f = (int)(g->tick * 12) & 1;
            f = f > 11 ? 11 : f;
            int spr = monster_sprite(e->kind, e->angry, e->flash > 0);
            y = bottom + SINK + 1 - ss_sprites[spr].h / 2.0f;
            ss_sprite(r, art, spr, f, cx + jitter, y, 1.0f, e->facing < 0, false, ss_rgba(0xFFFFFF, alpha));
            if (g->yeti.act == SS_YETI_CHARGE)
                for (int k = 0; k < 5; k++)
                    vkr_circle(r, cx - e->facing * (60 + k * 26), bottom - 8 - (k % 3) * 10, 12 - k * 1.5f, ss_rgba(0xEAF8FF, 0.8f - k * 0.14f));
        } else if (e->kind == SS_GRUBBLE) {
            static uint32_t const k_shield[4] = {0xFF7A2A, 0x4C9DFF, 0x8FE8FF, 0xFFE040};
            static int const k_orb[4] = {SPR_ORB_WATER, SPR_ORB_ZAP, SPR_ORB_FIRE, SPR_ORB_ICE};
            int const stage = g->wiz.stage;
            bool const casting = g->wiz.cast_t > 0, hit = e->flash > 0;
            int spr = hit ? SPR_BOSS_HURT : casting ? SPR_BOSS_CAST : e->angry ? SPR_BOSS_ANGRY : SPR_BOSS;
            int f = casting && !hit ? (int)((1 - g->wiz.cast_t / SS_GRUBBLE_WARN) * 7.99f) : (int)(g->tick * 9) % 8;
            float gy = cy + ss_sin(g->tick * 2.2f) * 5;
            if (e->angry)
                glow(r, cx, gy, 170, 0xFF3050, 0.3f);
            ss_sprite(r, art, spr, f, cx + jitter, gy, 1.0f, e->facing < 0, false, ss_rgba(0xFFFFFF, alpha));
            if (stage < 5 && e->enter <= 0) {
                bool const down = e->cool > 0, blink = down && e->cool < 1.6f && ((int)(g->tick * 12)) % 2;
                if (!down) {
                    ss_bubble(r, art, k_shield[stage - 1], cx, gy, 134 + ss_sin(g->tick * 4) * 4, 0.6f);
                    float iy = ss_max(oy + 74, gy - 168);
                    ss_bubble(r, art, 0xFFFFFF, cx, iy, 34, 0.95f);
                    ss_sprite(r, art, k_orb[stage - 1], 0, cx, iy, 0.8f, false, false, 0xFFFFFFFFu);
                } else if (blink)
                    ss_bubble(r, art, k_shield[stage - 1], cx, gy, 134, 0.35f);
            }
        } else if (e->kind == SS_GOLEM) {
            int f = e->attack_t < 0.7f ? (int)((0.7f - e->attack_t) / 0.7f * 8) : e->attack_t > 2.9f ? 9 : 0;
            f = f < 0 ? 0 : f > 11 ? 11 : f;
            int spr = monster_sprite(e->kind, e->angry, e->flash > 0);
            y = bottom + SINK + 1 - ss_sprites[spr].h / 2.0f;
            bool const grey = e->cool > 0 && (e->cool > 1.4f || ((int)(g->tick * 12)) % 2);
            if (!grey)
                glow(r, cx, cy, 150, 0xFF6A10, 0.3f + 0.08f * ss_sin(g->tick * 5));
            ss_sprite(r, art, spr, f, cx + jitter, y, 1.0f, e->facing < 0, false, ss_rgba(grey ? 0x7C90B8 : 0xFFFFFF, alpha));
        } else
            ss_monster(r, art, e->kind, frame, cx + jitter, y, 1.0f, e->facing, e->angry, e->flash > 0, alpha);
    } else {
        float y = bottom - 32 + SINK;
        bool floats = e->kind == SS_BATWING || e->kind == SS_JELLY || e->kind == SS_PUFFER || e->kind == SS_ANGLER || e->kind == SS_WISP;
        if (floats)
            y = cy;
        else if (e->kind == SS_SNOWLING || e->kind == SS_PENGUIN || e->kind == SS_IMP || e->kind == SS_SHELL)
            y = bottom + SINK + 1 - ss_sprites[monster_sprite(e->kind, false, false)].h / 2.0f;
        else if (e->kind == SS_LEAPER)
            y = cy;
        else if (e->kind == SS_EEL)
            y = bottom - 28 + SINK;
        else if (e->kind == SS_SPITTER)
            y = bottom - 31 + SINK;
        else if (e->kind == SS_SHROOM)
            y = bottom - 34 + SINK;
        float spin = 0;
        if (e->kind == SS_SPITTER || e->kind == SS_PUFFER)
            frame = e->telegraph > 0 ? 4 : frame & 3;
        else if (e->kind == SS_SNOWLING || e->kind == SS_PENGUIN) {
            bool going = e->charge > 0;
            if (e->kind == SS_SNOWLING) {
                frame = going ? 8 + (int)(g->tick * 14) % 4 : e->telegraph > 0 ? 1 : frame % 8;
                if (!going && e->telegraph <= 0 && e->on_ground && e->vx != 0 && g->freeze_t <= 0 && e->frozen <= 0) {
                    float u = ss_mod(e->phase - 2, 4) / 3;
                    if (u < 1)
                        y -= ss_sin(u * 3.14159f) * 22;
                }
            } else
                frame = going ? 7 + (int)(g->tick * 12) % 4 : e->telegraph > 0 ? 6 : frame % 6;
            spin = e->telegraph > 0 ? ss_sin(g->tick * 55) * 5 : 0;
        }
        else if (e->kind == SS_EEL || e->kind == SS_ANGLER || e->kind == SS_WISP)
            frame = e->telegraph > 0 || e->charge > 0 ? 4 : frame & 3;
        else if (e->kind == SS_IMP)
            frame = g->freeze_t > 0 || e->frozen > 0 ? 0 : (int)(e->phase * 1.7f) % 8;
        else if (e->kind == SS_LEAPER)
            frame = (int)(e->phase * 1.4f) % 8;
        else if (e->kind == SS_SHELL)
            frame = g->freeze_t > 0 || e->frozen > 0 ? 0 : (int)(e->phase * 1.2f) % 8;
        if (e->kind == SS_EEL && (e->telegraph > 0 || e->charge > 0) && g->freeze_t <= 0) {
            float live = e->charge > 0 ? 1.0f : 0.45f + ss_sin(g->tick * 40) * 0.2f;
            for (int k = 0; k < 6; k++) {
                float x0 = cx - 174 + k * 58, x1 = x0 + 58, j = ((int)(g->tick * 24) + k) % 2 ? 9.0f : -9.0f;
                if (!ss_eel_reaches(g, e, ((k < 3 ? x0 : x1 - 1) - ox) / K))
                    continue;
                vkr_line(r, x0, bottom - 2, (x0 + x1) / 2, bottom - 12 + j, 8, ss_rgba(0xFFD21E, live * 0.8f));
                vkr_line(r, (x0 + x1) / 2, bottom - 12 + j, x1, bottom - 2, 8, ss_rgba(0xFFD21E, live * 0.8f));
                vkr_line(r, x0, bottom - 2, (x0 + x1) / 2, bottom - 12 + j, 3, ss_rgba(0xFFFFFF, live));
                vkr_line(r, (x0 + x1) / 2, bottom - 12 + j, x1, bottom - 2, 3, ss_rgba(0xFFFFFF, live));
            }
            glow(r, cx, bottom - 10, 150, 0xFFE060, 0.35f * live);
        }
        if (e->kind == SS_ANGLER)
            glow(r, cx + e->facing * 30, y - 34, e->telegraph > 0 ? 120 : 76, 0xFFC040, e->telegraph > 0 ? 0.7f : 0.45f);
        if (ss_element(e->kind) == SS_EL_FIRE && e->on_ground) {
            int row = (int)((e->y + e->h + 1) / SS_TILE), col = (int)((e->x + e->w / 2) / SS_TILE);
            if (row >= 0 && row < SS_ROWS && col >= 0 && col < SS_COLS && g->grid[row][col] == 6)
                y += 5 * K;
        }
        if (e->kind == SS_SHELL)
            glow(r, cx, y, e->cool > 0 ? 0 : 60, 0xFF6A1A, 0.3f + 0.12f * ss_sin(g->tick * 6));
        float jitter = (e->kind == SS_CRAB && e->charge > SS_CRAB_RUSH) ? ss_sin(g->tick * 60) * 4 : spin;
        if (e->angry)
            glow(r, cx, y, 52, 0xFF3050, 0.22f);
        if (e->kind == SS_SNOWLING || e->kind == SS_PENGUIN)
            ss_sprite(r, art, monster_sprite(e->kind, e->angry, false), frame, cx + jitter, y, 1.0f, e->facing < 0, false,
                      ss_rgba(0xFFFFFF, alpha));
        else if (e->kind == SS_SHELL && e->cool > 0)
            ss_sprite(r, art, monster_sprite(e->kind, e->angry, false), frame, cx + jitter, y, 1.0f, e->facing < 0, false, ss_rgba(0x9AA7B8, alpha));
        else
            ss_monster(r, art, e->kind, frame, cx + jitter, y, 1.0f, e->facing, e->angry, false, alpha);
        if (e->telegraph > 0)
            glow(r, cx + e->facing * 24, y + 6, 40, 0xFFD060, 0.5f);
    }
    if (e->frozen > 0) {
        float w = e->w * K + 22, h = e->h * K + 20;
        if (e->sliding) {
            float back = e->slide_v > 0 ? -1.0f : 1.0f;
            for (int k = 1; k <= 3; k++)
                vkr_rect(r, cx + back * (w / 2 + k * 18) - 9, cy - 14 + k * 9, 20, 4, ss_rgba(0xE0F7FF, 0.75f - k * 0.18f));
            glow(r, cx, cy, 70, 0x8FE8FF, 0.4f);
        }
        bool going = !e->sliding && e->frozen < 1.2f;
        sprite_rect(r, art, SPR_ICE, 0, cx - w / 2, cy - h / 2, w, h, false, false, ss_rgba(0xFFFFFF, going ? 0.35f : 0.66f));
    }
    if (e->dazed > 0)
        for (int k = 0; k < 3; k++) {
            float a = g->tick * 6 + k * 2.094f;
            ss_sprite(r, art, SPR_STAR, 0, cx + ss_cos(a) * 24, cy - e->h * K / 2 - 14 + ss_sin(a) * 7, 0.34f, false, false,
                      0xFFFFFFFFu);
        }
    for (int n = 0; n < 2; n++) {
        struct ss_player const *p = &g->players[n];
        int el = p->active && p->lives > 0 ? ss_bubble_element(p->special) : SS_EL_NONE;
        if (el != SS_EL_NONE && el == ss_element(e->kind) && e->enter <= 0) {
            float top = e->boss ? cy - 96 : cy - 54;
            glow(r, cx, top, 26, 0xFFFFFF, 0.3f);
            ss_sprite(r, art, SPR_CHERRY + ss_element_shard(el), 0, cx, top + ss_sin(g->tick * 5) * 3, 0.5f, false, false, 0xFFFFFFFFu);
            break;
        }
    }
}

static void
door(struct vkr *r, struct ss_art const *art, struct ss_game const *g, float ox, float oy)
{
    if (!g->pm.active)
        return;
    bool waiting = g->pm.state == SS_PM_DOOR;
    float t = waiting ? g->pm.t : g->pm.phase;
    if (!waiting && t > SS_DOOR_LINGER)
        return;
    float w = ss_sprites[SPR_DOOR].w, h = ss_sprites[SPR_DOOR].h;
    float x = ox + g->pm.door_x * K - w / 2, y = oy + g->pm.door_y * K + SINK - h;
    float alpha = waiting ? ss_min(1, t / 0.5f) : ss_min(1, (SS_DOOR_LINGER - t) / 0.5f);
    float open = waiting ? ss_clamp((t - (SS_DOOR_TIME - 0.55f)) / 0.55f, 0, 1) : 1;
    if (waiting) {
        float beat = ss_fabs(ss_sin(t * (5 + t * 3)));
        glow(r, x + w / 2, y + h / 2, 150 + beat * 40, 0xE0203A, 0.25f + 0.3f * beat * alpha);
        if (t > 0.6f && open <= 0 && ss_mod(t, 0.45f) < 0.14f)
            x += ss_sin(t * 90) * 3;
    }
    vkr_rect(r, x - 4, y - 4, w + 8, h + 4, ss_rgba(0x05030F, 0.8f * alpha));
    if (open > 0) {
        vkr_rect(r, x + 2, y + 3, w - 4, h - 5, ss_rgba(0x120A06, alpha));
        glow(r, x + w / 2, y + h * 0.66f, 70, 0xFFB060, 0.5f * open * alpha);
        sprite_rect(r, art, SPR_DOOR, 0, x, y, w * (1 - 0.78f * open), h, false, false, ss_rgba(0xFFFFFF, alpha));
    } else
        sprite_rect(r, art, SPR_DOOR, 0, x, y, w, h, false, false, ss_rgba(0xFFFFFF, alpha));
}

static void
prime_minister(struct vkr *r, struct ss_art const *art, struct ss_game const *g, float ox, float oy)
{
    if (!g->pm.active || g->pm.state == SS_PM_DOOR)
        return;
    int spr = SPR_PM_IDLE, frame = (int)(g->pm.phase * 8);
    if (g->pm.state == SS_PM_RUN && g->pm.wait <= 0) {
        spr = SPR_PM_RUN;
        frame = (int)(g->pm.phase * 15);
    } else if (g->pm.state == SS_PM_LEAP) {
        spr = SPR_PM_JUMP;
        frame = 2 + (int)(ss_min(0.99f, g->pm.t / g->pm.dur) * 5);
    } else if (g->pm.state == SS_PM_ATTACK || g->pm.state == SS_PM_THROW) {
        spr = SPR_PM_ATTACK;
        frame = (int)(ss_min(0.99f, g->pm.t / SS_PM_PUNCH) * 8);
    }
    float w = ss_sprites[spr].w, h = ss_sprites[spr].h;
    float x = ox + g->pm.x * K, y = oy + g->pm.y * K + SINK;
    float in = g->pm.state == SS_PM_STARE ? ss_min(1, g->pm.t / 0.25f) : 1;
    glow(r, x, y - h / 2, 104, 0xFF3048, 0.5f);
    sprite_rect(r, art, spr, frame, x - w / 2, y - h + 1, w, h, g->pm.facing < 0, false, ss_rgba(0xFFFFFF, in));
}

static void
cat(struct vkr *r, struct ss_art const *art, struct ss_game const *g, float ox, float oy)
{
    if (!g->cat.active)
        return;
    int spr = SPR_CAT_RUN, frame = (int)(g->cat.phase * 14);
    if (g->cat.pounce > 0) {
        spr = SPR_CAT_POUNCE;
        frame = (int)(ss_min(0.99f, 1 - g->cat.pounce / SS_CAT_POUNCE) * 8);
    } else if (!g->cat.on_ground)
        frame = 6;
    else if (ss_fabs(g->cat.vx) < 4)
        frame = 0;
    float w = ss_sprites[spr].w * SS_CAT_SCALE, h = ss_sprites[spr].h * SS_CAT_SCALE;
    float x = ox + (g->cat.x + g->cat.w / 2) * K, y = oy + (g->cat.y + g->cat.h) * K + SINK;
    glow(r, x, y - 22 * SS_CAT_SCALE, 54 * SS_CAT_SCALE, 0xFFD1EC, 0.28f);
    sprite_rect(r, art, spr, frame, x - w / 2, y - h + 1, w, h, g->cat.facing < 0, false, 0xFFFFFFFFu);
}

static void
streams(struct vkr *r, struct ss_art const *art, struct ss_game const *g, float ox, float oy)
{
    float t = g->tick;
    for (int i = 0; i < SS_STREAMS; i++) {
        struct ss_stream const *s = &g->streams[i];
        if (!s->active)
            continue;
        for (int layer = 0; layer < 4; layer++)
            for (int k = 1; k < s->ntrail; k++) {
                if (ss_hypot(s->tx[k] - s->tx[k - 1], s->ty[k] - s->ty[k - 1]) > 40)
                    continue;
                float f = (float)(k + 1) / (float)s->ntrail, h = 5 + 27 * f;
                float x0 = ox + s->tx[k - 1] * K, x1 = ox + s->tx[k] * K;
                float y0 = oy + (s->ty[k - 1] + 8) * K + SINK - h / 2, y1 = oy + (s->ty[k] + 8) * K + SINK - h / 2;
                float w0 = ss_sin(t * 14 - k * 0.9f + 0.9f) * 3 * f, w1 = ss_sin(t * 14 - k * 0.9f) * 3 * f;
                if (layer == 0)
                    vkr_line(r, x0, y0 + w0, x1, y1 + w1, h + 7, ss_rgba(0x0E2F66, 1));
                else if (layer == 1)
                    vkr_line(r, x0, y0 + w0, x1, y1 + w1, h, ss_rgba(0x1E6FB8, 1));
                else if (layer == 2)
                    vkr_line(r, x0, y0 + w0 * 1.6f, x1, y1 + w1 * 1.6f, h * 0.28f, ss_rgba(0x45C4DE, 1));
                else {
                    vkr_line(r, x0, y0 + w0 - h / 2, x1, y1 + w1 - h / 2, 2 + h * 0.13f, ss_rgba(0xF4FCFF, 1));
                    if ((k + (int)(t * 12)) % 3 == 0)
                        vkr_circle(r, x1, y1 + w1 - h / 2 - 2, 2 + h * 0.13f, ss_rgba(0xF4FCFF, 1));
                }
            }
        for (int k = 0; k < s->ncarried; k++)
            ss_monster(r, art, s->carried[k], (int)(t * 12) + k, ox + s->x * K - s->dir * (44 + k * 24), oy + s->y * K - 14 + ss_sin(t * 9 + k) * 5, 0.6f,
                       s->dir, true, false, 0.95f);
        float cx = ox + s->x * K - s->dir * 16, foot = oy + (s->y + 8) * K + SINK + 2;
        glow(r, cx, foot - 40, 80, 0x60C0FF, 0.3f);
        ss_sprite(r, art, SPR_WAVE, (int)(t * 12) & 7, cx, foot - ss_sprites[SPR_WAVE].h / 2.0f, 1.0f, s->dir < 0, false, 0xFFFFFFFFu);
    }
}

static void
orb(struct vkr *r, struct ss_art const *art, struct ss_game const *g, struct ss_orb const *b, float ox, float oy)
{
    float t = g->tick, cx = ox + b->x * K, cy = oy + b->y * K, rad = (b->radius + ss_sin(b->wobble) * 0.7f) * K;
    if (b->env) {
        uint32_t col = k_env_cols[b->env];
        glow(r, cx, cy, rad * 2.1f, col, 0.34f);
        float bob = ss_sin(b->wobble * 1.4f) * 3;
        if (b->env == SS_ENV_ZAP)
            ss_sprite(r, art, SPR_ORB_ZAP, 0, cx, cy + bob, 0.82f, false, false, 0xFFFFFFFFu);
        else if (b->env == SS_ENV_FIRE)
            ss_sprite(r, art, SPR_FLAME, (int)(t * 9), cx, cy + bob - 2, 0.9f, false, false, 0xFFFFFFFFu);
        else if (b->env == SS_ENV_WATER)
            ss_sprite(r, art, SPR_WATER, (int)(t * 10) & 7, cx, cy + bob, 1.0f, false, false, 0xFFFFFFFFu);
        else if (b->env == SS_ENV_BOMB)
            ss_bomb(r, cx, cy + bob, rad * 0.48f, t);
        else if (b->env == SS_ENV_ICE)
            ss_sprite(r, art, SPR_ORB_ICE, 0, cx, cy + bob, 0.78f, false, false, 0xFFFFFFFFu);
        ss_bubble(r, art, col, cx, cy, rad, 1);
        if (b->env == SS_ENV_LETTER) {
            static char const *const l[SS_LETTERS] = {"W", "I", "Z", "A", "R", "D"};
            ss_label(r, 38, cx + 2, cy - 21 + bob, 0xFFFFFF, l[b->letter], 1);
        }
        return;
    }
    uint32_t col = k_bubble_cols[b->type];
    float alpha = 1, left = b->max_life - b->life;
    if (b->type == SS_BOMB) {
        bool hot = (int)(left * (left < 1 ? 16 : left < 2 ? 8 : 4)) % 2 == 0;
        if (left < 0.9f) {
            float reach = SS_BOMB_REACH * K;
            vkr_ring(r, cx - reach, cy - reach, reach * 2, reach * 2, reach, 4, ss_rgba(0xFF5050, hot ? 0.7f : 0.3f));
        }
        if (hot)
            glow(r, cx, cy, rad * 2.4f, 0xFF3030, 0.5f);
        ss_bomb(r, cx, cy, rad * 0.55f, t);
        ss_bubble(r, art, hot ? 0xFF4B4B : col, cx, cy, rad, 1);
        return;
    }
    if (!b->ntrapped && left < 1.6f && ((int)(t * 12)) % 2 == 0)
        alpha = 0.4f;
    if (b->ntrapped) {
        float remain = g->level.trap_time - b->trap_time;
        bool urgent = remain < 3.0f, flash = ((int)(t * (remain < 1.4f ? 16 : 8))) % 2 == 0;
        if (urgent) {
            col = flash ? 0xFF3B3B : 0xFFB03A;
            glow(r, cx, cy, rad * 2.2f, 0xFF3030, 0.35f);
        }
        float shake = urgent ? ss_sin(t * 55) * 3 : 0;
        for (int i = 0; i < b->ntrapped; i++) {
            float dx = b->ntrapped == 1 ? 0 : ((float)i - (b->ntrapped - 1) / 2.0f) * 28;
            ss_monster(r, art, b->trapped[i], (int)(t * 7) + i, cx + dx + shake, cy + ss_sin(t * 8 + i) * 4, 0.7f, 1, urgent, false, 1);
        }
    } else if (b->type != SS_BLUE) {
        int icon = ss_bubble_icon(b->type);
        ss_sprite(r, art, icon, 0, cx, cy, b->type == SS_GIANT ? 1.1f : 0.7f, false, false, ss_rgba(0xFFFFFF, alpha));
        glow(r, cx, cy, rad * 1.9f, col, 0.2f);
    }
    ss_bubble(r, art, col, cx, cy, rad, alpha);
}

void
ss_playfield(struct vkr *r, struct ss_art const *art, struct ss_game const *g, float ox, float oy)
{
    float t = g->tick, w = SS_LW * K, h = SS_LH * K;
    int world = g->level.world;
    if (art->bg[world] >= 0)
        vkr_image(r, art->bg[world], ox, oy, w, h, 0,
                  g->bonus ? ss_rgba(g->bonus_kind == SS_TREASURY ? 0xFFD27A : 0xFFB8F0, 1) : 0xFFFFFFFFu);
    else
        vkr_rect(r, ox, oy, w, h, ss_rgba(0x14102E, 1));
    if (g->bonus)
        for (int i = 0; i < 40; i++) {
            float x = ox + ss_mod(i * 213 + t * 36, w), y = oy + ss_mod(i * 131 + t * 72, h);
            vkr_rect(r, x, y, 6, 6, ss_rgba(i % 2 ? 0xC084FC : 0xFDE047, 0.8f));
        }
    else if (world == 3) {
        for (int i = 0; i < 6; i++)
            glow(r, ox + (float)i * w / 5, oy + h, 420, 0xFF5A10, 0.2f + 0.05f * ss_sin(t * 1.5f + i));
        for (int i = 0; i < 60; i++) {
            float x = ox + ss_mod(i * 173 + ss_sin(t * 0.9f + i) * 36, w), y = oy + h - ss_mod(i * 109 + t * (28 + i % 5 * 13), h);
            float s = 3.0f + (float)(i % 3) * 2;
            vkr_rect(r, x, y, s, s, ss_rgba(i % 3 ? 0xFF9A30 : 0xFFE070, 0.35f + 0.4f * ss_mod(i * 0.37f + t * 0.8f, 1)));
        }
    } else if (world == 2)
        for (int i = 0; i < 70; i++) {
            float x = ox + ss_mod(i * 173 + ss_sin(t * 0.8f + i) * 40 + t * 14, w), y = oy + ss_mod(i * 109 + t * (46 + i % 5 * 14), h);
            float s = 3.0f + (float)(i % 3) * 2;
            vkr_circle(r, x, y, s / 2 + 1, ss_rgba(0xEAF8FF, 0.35f + (i % 3) * 0.15f));
        }
    else
        for (int i = 0; i < 18; i++) {
            float x = ox + ss_mod(i * 173 + ss_sin(t * 0.6f + i) * 70 + (world ? t * 9 : 0), w);
            float y = oy + ss_mod(i * 109 + ss_cos(t * 0.45f + i * 2) * 46 - (world ? t * 22 : 0), h);
            glow(r, x, y, 15, world ? 0x9FE8FF : 0xB6F58A, 0.32f + ss_sin(t * 3 + i) * 0.18f);
        }
    door(r, art, g, ox, oy);
    tiles(r, art, g, ox, oy);
    sea_scene(r, art, g, ox, oy);
    icicles(r, art, g, ox, oy);
    for (int i = 0; i < g->nember; i++) {
        float cx = ox + g->ember[i].x * K, by = oy + g->ember[i].y * K + SINK, a = ss_min(1, g->ember[i].t / 0.4f);
        float h = (float)ss_sprites[SPR_GROUNDFLAME].h * 1.3f;
        glow(r, cx, by - h / 2, 40, 0xFF7A20, 0.4f * a);
        ss_sprite(r, art, SPR_GROUNDFLAME, (int)(t * 9) + i, cx, by - h / 2 + 2, 1.3f, i & 1, false, ss_rgba(0xFFFFFF, a));
    }

    for (int i = 0; i < g->ndrops; i++) {
        struct ss_drop const *d = &g->drops[i];
        if (d->life < 2.4f && ((int)(t * 14)) % 2 == 0)
            continue;
        float cx = ox + (d->x + 8) * K, cy = oy + (d->y + 8) * K;
        if (d->giant) {
            float half = SS_GIANT_SIZE / 2.0f, gx = ox + (d->x + half) * K, gy = oy + (d->y + half) * K;
            float swell = 2.5f + ss_sin(t * 5 + d->id) * 0.08f;
            glow(r, gx, gy, 130, 0xFFE070, 0.4f + ss_sin(t * 7) * 0.12f);
            ss_sprite(r, art, SPR_CHERRY + d->kind, 0, gx, gy + (d->on_ground ? SINK + 6 : 0), swell, false, false, 0xFFFFFFFFu);
        } else if (SS_IS_POWER(d->kind)) {
            float bob = ss_sin(t * 6 + d->id) * 5;
            glow(r, cx, cy + bob, 66, 0xFFF0A0, 0.42f + ss_sin(t * 8) * 0.15f);
            if (d->kind == SS_ORB_BOMB)
                ss_bomb(r, cx, cy + bob - 3, 22, t);
            else
                ss_sprite(r, art, SPR_CHERRY + d->kind, 0, cx, cy + bob - 3, 1.12f, false, false, 0xFFFFFFFFu);
        } else
            ss_sprite(r, art, SPR_CHERRY + d->kind, 0, cx, cy + (d->on_ground ? SINK + 2 : 0), 1.0f, false, false, 0xFFFFFFFFu);
    }

    for (int i = 0; i < g->nflames; i++) {
        struct ss_flame const *f = &g->flames[i];
        float cx = ox + (f->x + 8) * K, cy = oy + (f->y + 8) * K;
        glow(r, cx, cy, 46, 0xFF7A20, 0.38f);
        ss_sprite(r, art, SPR_FLAME, (int)(t * 13) + i, cx, cy, 1.0f, i % 2, false, ss_rgba(0xFFFFFF, ss_min(1, f->t * 2.5f)));
    }

    for (int i = 0; i < g->nenemies; i++)
        enemy(r, art, g, &g->enemies[i], ox, oy);

    tentacles(r, art, g, ox, oy);
    for (int i = 0; i < g->ncorpses; i++) {
        struct ss_corpse const *c = &g->corpses[i];
        float cx = ox + (c->x + 8) * K, cy = oy + (c->y + 8) * K;
        int turn = (int)(c->t * 14) & 3;
        if (c->kind >= SS_KING)
            ss_sprite(r, art, SPR_CHERRY + c->item, 0, cx, cy, 1.1f, turn & 1, false, 0xFFFFFFFFu);
        else
            ss_sprite(r, art, monster_sprite(c->kind, true, false), 0, cx, cy, 0.9f, turn == 1 || turn == 2, turn >= 2, 0xFFFFFFFFu);
    }

    streams(r, art, g, ox, oy);
    for (int i = 0; i < 2; i++) {
        struct ss_player const *p = &g->players[i];
        if (!p->active || (p->lives <= 0 && p->dead <= 0))
            continue;
        if (p->invuln > 0 && p->dead <= 0 && ((int)(t * 18)) % 2 == 0)
            continue;
        float x = ox + (p->x + p->w / 2) * K, y = oy + (p->y + p->h) * K + SINK;
        if (p->shoe && ss_fabs(p->vx) > 20)
            glow(r, x - p->facing * 30, y - 10, 34, 0xFFC060, 0.35f);
        bool blink_dead = p->dead > 0 && p->dead < 0.7f && ((int)(t * 20)) % 2;
        bool const swims = p->carried && p->dead <= 0;
        if (swims)
            y -= 34 + ss_sin(t * 9 + i * 2) * 5;
        ss_wizard(r, art, i, p->anim, (int)p->anim_t, x, y, p->facing, p->scale_x, p->scale_y, blink_dead ? 0.35f : 1);
        if (swims) {
            for (int k = -2; k <= 2; k++)
                vkr_circle(r, x + k * 11, y - 3 + ss_sin(t * 16 + k * 2) * 3, 9 - ss_fabs((float)k) * 1.5f, ss_rgba(0xF4FCFF, 0.95f));
            if (p->swim_t >= SS_SWIM_STUCK)
                ss_label(r, 30, x, y - 104, 0xFDE047, "JUMP!", 1);
        }
        if (p->magnet_t > 0)
            vkr_circle_ring(r, x, y - 32, 56 - ss_mod(t * 60, 24), 3, ss_rgba(0xFB7185, 0.6f));
        if (p->double_t > 0)
            glow(r, x, y - 32, 74, 0xFFC830, 0.3f);
        if (p->hits < SS_HITS && p->dead <= 0) {
            float hx = x - 14, hy = y - 100 + ss_sin(t * 6) * 3;
            uint32_t full = ss_rgba(0xFB7185, 1), gone = ss_rgba(0x4C1D3D, 0.95f);
            vkr_circle(r, hx + 8, hy + 9, 8, full);
            vkr_circle(r, hx + 20, hy + 9, 8, gone);
            vkr_tri(r, hx + 0.5f, hy + 12, hx + 14, hy + 12, hx + 14, hy + 28, full);
            vkr_tri(r, hx + 14, hy + 12, hx + 27.5f, hy + 12, hx + 14, hy + 28, gone);
        }
        if (p->shield && p->dead <= 0)
            ss_bubble(r, art, 0x8FF4FF, x, y - 32, 46 + ss_sin(t * 6) * 2, 0.55f);
        if ((p->burst > 0 || p->winded > 0) && p->dead <= 0) {
            float fill = p->winded > 0 ? 1 - p->winded / p->winded_len : 0;
            for (int k = 0; k < SS_BURST; k++) {
                float px = x + (k - (SS_BURST - 1) / 2.0f) * 17, py = y + 12;
                bool left = p->winded > 0 ? fill * SS_BURST > k : k >= p->burst;
                vkr_circle(r, px, py, 7.5f, ss_rgba(0x0B0620, 0.8f));
                vkr_circle(r, px, py, 5.5f, left ? (p->winded > 0 ? ss_rgba(0xFBBF24, 0.9f) : ss_rgba(0x9BE7FF, 1)) : ss_rgba(0x3B2A6B, 0.8f));
                if (p->dry_t > 0)
                    vkr_circle_ring(r, px, py, 8 + p->dry_t * 14, 2.5f, ss_rgba(0xFFF3D6, p->dry_t / 0.3f));
            }
        }
    }

    if (g->skull.active) {
        float cx = ox + g->skull.x * K, cy = oy + g->skull.y * K + ss_sin(g->skull.phase) * 6;
        glow(r, cx, cy, 90, 0xE0305A, 0.45f);
        ss_sprite(r, art, SPR_GRUBBLE, (int)g->skull.phase, cx, cy, 0.95f, g->skull.facing < 0, false, ss_rgba(0xFFFFFF, 0.95f));
    }
    prime_minister(r, art, g, ox, oy);
    cat(r, art, g, ox, oy);
    for (int i = 0; i < SS_MAX_MARKS; i++) {
        if (g->mark[i].t <= 0)
            continue;
        float const mx = ox + g->mark[i].x * K, my = oy + g->mark[i].y * K, pulse = 0.5f + 0.5f * ss_sin(t * 28);
        uint32_t const hot = ss_rgba(pulse > 0.5f ? 0xFFFFFF : 0xFFE040, 1);
        if (g->mark[i].kind == 0) {
            vkr_rect(r, mx - 3, my, 6, h - 2 * 48, ss_rgba(0xBFEFFF, 0.14f + 0.2f * pulse));
            vkr_tri(r, mx - 24, my + 6, mx + 24, my + 6, mx, my + 40, ss_rgba(0x14060A, 0.9f));
            vkr_tri(r, mx - 16, my + 10, mx + 16, my + 10, mx, my + 32, hot);
        } else if (g->mark[i].kind == 1) {
            float const d = g->mark[i].x < SS_LW / 2 ? 1.0f : -1.0f, ay = my - 30;
            glow(r, mx, ay, 70, 0x60C0FF, 0.4f + 0.4f * pulse);
            vkr_tri(r, mx - 16 * d, ay - 30, mx - 16 * d, ay + 30, mx + 34 * d, ay, ss_rgba(0x0A1430, 0.9f));
            vkr_tri(r, mx - 8 * d, ay - 18, mx - 8 * d, ay + 18, mx + 24 * d, ay, hot);
        } else if (g->mark[i].t > SS_STRIKE_TIME) {
            float const tall = SS_STRIKE_H * K;
            vkr_rect(r, mx - 30, my - tall, 60, tall, ss_rgba(0xFFF07A, 0.1f + 0.16f * pulse));
            vkr_tri(r, mx - 19, my - tall - 26, mx + 19, my - tall - 26, mx, my - tall, hot);
            vkr_rect(r, mx - 30, my - 6, 60, 9, ss_rgba(0xFFF0A0, 0.7f + 0.3f * pulse));
        } else {
            float px = mx, py = my - SS_STRIKE_H * K;
            glow(r, mx, my - SS_STRIKE_H * K / 2, 130, 0xFFE860, 0.5f);
            for (int k = 1; k <= 7; k++) {
                float nx = mx + (k == 7 ? 0 : ss_sin(t * 61 + k * 2.3f) * 20), ny = my - SS_STRIKE_H * K * (1 - k / 7.0f);
                vkr_line(r, px, py, nx, ny, 12, ss_rgba(0xFFD21E, 0.9f));
                vkr_line(r, px, py, nx, ny, 4, ss_rgba(0xFFFFFF, 1));
                px = nx, py = ny;
            }
        }
    }
    if (g->level.world == 4 && g->level.boss && g->state == SS_ST_STAGE_CLEAR && g->nenemies == 0) {
        float const at = g->clear_len - g->clear_t, rise = ss_min(1, at / 3.5f), ease = rise * rise * (3 - 2 * rise);
        float const bx = ox + g->end_x * K + (w / 2 - g->end_x * K) * ease;
        float const by = oy + g->end_y * K + (330 - g->end_y * K) * ease + ss_sin(t * 2) * 8;
        float const size = 40 + 80 * ss_min(1, at / 0.6f);
        glow(r, bx, by, 240, 0xBFEFFF, 0.3f);
        ss_sprite(r, art, SPR_BOSS_SMALL, (int)(t * 6) % 8, bx + ss_sin(t * 3) * 6, by, 1.0f, false, false, 0xFFFFFFFFu);
        ss_bubble(r, art, 0xBDF3FF, bx, by, size, 0.85f);
        if (at > 3.0f) {
            float const drop = ss_min(1, (at - 3.0f) / 0.5f);
            ss_sprite(r, art, SPR_CAT_RUN, 0, bx, by - size - 34 - (1 - drop) * 260, 1.0f, false, false, 0xFFFFFFFFu);
        }
        if (at > 3.8f) {
            float const k = ss_min(1, (at - 3.8f) / 3.0f), rr = 300 * (1 - k) + 34, spin = at * 2.4f, sy = by + 230;
            for (int s = 0; s < 4; s++) {
                float const a = spin + s * 1.5708f;
                ss_sprite(r, art, SPR_CHERRY + SS_SHARD_ZAP + s, 0, w / 2 + ox + ss_cos(a) * rr, sy + ss_sin(a) * rr * 0.55f, 2.2f, false, false, 0xFFFFFFFFu);
            }
            if (k >= 1) {
                glow(r, ox + w / 2, sy, 200 + ss_sin(t * 6) * 20, 0xFFFFFF, 0.7f);
                ss_label(r, 58, ox + w / 2, sy + 84, 0xFCD34D, "THE SOAPSTONE IS SAFE!", 1);
            }
        }
    }
    for (int i = 0; i < SS_MAX_ERUPTS; i++) {
        if (g->erupt[i].t <= 0)
            continue;
        float ex = ox + g->erupt[i].x * K, ey = oy + g->erupt[i].y * K;
        if (g->erupt[i].t > SS_ERUPT_TIME) {
            float pulse = 0.5f + 0.5f * ss_sin(t * 28);
            float tall = SS_ERUPT_H * K, ay = ey - tall - 18 - 8 * pulse;
            vkr_rect_gradh(r, ex - 24, ey - tall, 24, tall, ss_rgba(0xFFF0A0, 0), ss_rgba(0xFFF0A0, 0.22f + 0.3f * pulse));
            vkr_rect_gradh(r, ex, ey - tall, 24, tall, ss_rgba(0xFFF0A0, 0.22f + 0.3f * pulse), ss_rgba(0xFFF0A0, 0));
            vkr_tri(r, ex - 27, ay - 5, ex + 27, ay - 5, ex, ay + 32, ss_rgba(0x14060A, 0.9f));
            vkr_tri(r, ex - 19, ay, ex + 19, ay, ex, ay + 24, ss_rgba(pulse > 0.5f ? 0xFFFFFF : 0xFFE040, 1));
            glow(r, ex, ey, 56, 0xFF7A1A, 0.35f + 0.45f * pulse);
            vkr_rect(r, ex - 30, ey - 6, 60, 9, ss_rgba(0xFFF0A0, 0.7f + 0.3f * pulse));
        } else {
            float height = SS_ERUPT_H * K * ss_clamp(g->erupt[i].t / 0.2f, 0, 1);
            glow(r, ex, ey - height / 2, 90, 0xFF6A10, 0.45f);
            for (int k = 0; k < 10; k++) {
                float f = (float)k / 9.0f;
                vkr_circle(r, ex + ss_sin(t * 17 + k) * 3 * K * f, ey - f * height, 9 * K * (1 - 0.7f * f), ss_rgba(0xFF6A14, 0.9f));
                vkr_circle(r, ex, ey - f * height * 0.7f, 4 * K * (1 - 0.7f * f), ss_rgba(0xFFF0A0, 0.95f));
            }
        }
    }
    if (g->lava_speed > 0 && !g->bonus) {
        float top = oy + g->lava_y * K, floor_y = oy + SS_RISE_FLOOR * K;
        if (g->lava_wait > 0)
            glow(r, ox + w / 2, floor_y + 30, w * 0.45f, 0xFF5A10, 0.25f + 0.15f * ss_sin(t * 7));
        if (top < floor_y - 1) {
            float left = ox + SS_TILE * K, wide = w - 2 * SS_TILE * K;
            vkr_rect(r, left, top + 8, wide, floor_y - top - 8, ss_rgba(0xD8400A, 0.48f));
            for (float bx = 0; bx < wide; bx += 48) {
                float wave = ss_sin(t * 3 + bx * 0.03f) * 4;
                vkr_rect(r, left + bx, top + wave, 48, 9, ss_rgba(0xFFE070, 0.95f));
                vkr_rect(r, left + bx, top + 9 + wave, 48, 5, ss_rgba(0xFF7A1A, 0.9f));
            }
            for (int k = 0; k < 14; k++) {
                float f = ss_mod(t * 0.5f + k * 0.173f, 1.0f);
                vkr_circle(r, left + ss_mod(k * 397.0f, wide - 20) + 10, floor_y - f * (floor_y - top - 14), 4 + 5 * f, ss_rgba(0xFFC040, 0.8f * (1 - f)));
            }
        }
    }
    bool blowing;
    int wind = ss_gust(g, &blowing);
    if (wind && blowing && g->level.blizzard) {
        vkr_rect(r, ox, oy, w, h, ss_rgba(0xDCEEFF, 0.17f));
        for (int i = 0; i < 160; i++)
            vkr_circle(r, ox + ss_mod(i * 163.0f + (float)wind * t * (900 + i % 7 * 90), w - 8) + 4,
                       oy + ss_mod(i * 71.0f + t * (90 + i % 5 * 30), h - 8) + 4, 3.0f + (float)(i % 3), ss_rgba(0xFFFFFF, 0.7f));
    }
    if (wind)
        for (int i = 0; i < (blowing ? 60 : 24); i++) {
            float len = blowing ? 90.0f : 40.0f;
            float x = ox + ss_mod(i * 211.0f + (float)wind * t * (blowing ? 1500 : 500), w - len), y = oy + 20 + ss_mod(i * 97.0f, h - 40);
            vkr_rect(r, x, y, len, 4, ss_rgba(0xEAF8FF, blowing ? 0.55f : 0.3f));
        }

    for (int i = 0; i < g->norbs; i++)
        orb(r, art, g, &g->orbs[i], ox, oy);

    for (int i = 0; i < g->nshots; i++) {
        struct ss_shot const *s = &g->shots[i];
        float cx = ox + s->x * K, cy = oy + s->y * K;
        switch (s->kind) {
        case SS_SHOT_FIREBALL:
            glow(r, cx, cy, 54, 0xFF7A20, 0.5f);
            vkr_circle(r, cx, cy, s->radius * K, ss_rgba(0xF97316, 1));
            vkr_circle(r, cx + (s->vx > 0 ? 4 : -4), cy, s->radius * K * 0.55f, ss_rgba(0xFEF08A, 1));
            for (int k = 1; k <= 3; k++)
                vkr_circle(r, cx - s->vx * 0.035f * k * K, cy - s->vy * 0.035f * k * K, s->radius * K * (0.7f - k * 0.17f),
                           ss_rgba(0xFB923C, 0.7f - k * 0.18f));
            break;
        case SS_SHOT_SPINE: {
            int turn = (int)(t * 16) & 3;
            glow(r, cx, cy, 40, 0xFFE060, 0.45f);
            ss_sprite(r, art, SPR_URCHIN, 0, cx, cy, 1.0f, turn & 1, turn & 2, 0xFFFFFFFFu);
            break;
        }
        case SS_SHOT_TAX: {
            float flap = ss_sin(t * 13 + i);
            glow(r, cx, cy, 52, 0xFF5030, 0.45f);
            float w = ss_sprites[SPR_TAX].w * (0.9f + 0.1f * flap), h = ss_sprites[SPR_TAX].h;
            sprite_rect(r, art, SPR_TAX, 0, cx - w / 2, cy - h / 2 + flap * 3, w, h, false, false, 0xFFFFFFFFu);
            break;
        }
        case SS_SHOT_INK:
            glow(r, cx, cy, 56, 0xC070FF, 0.6f);
            ss_sprite(r, art, SPR_INK, 0, cx, cy, 1.0f + ss_sin(t * 12 + i) * 0.08f, s->vx > 0, false, 0xFFFFFFFFu);
            break;
        case SS_SHOT_SNOWBALL: {
            int turn = (int)(t * 14) & 3;
            glow(r, cx, cy, 64, 0xBFEFFF, 0.5f);
            ss_sprite(r, art, SPR_SNOWBALL, 0, cx, cy, 1.0f,turn == 1 || turn == 2, turn >= 2, 0xFFFFFFFFu);
            break;
        }
        case SS_SHOT_WAVE:
            glow(r, cx, cy, 64, 0x60C0FF, 0.45f);
            ss_sprite(r, art, SPR_WATER, (int)(t * 12) & 7, cx, cy, 1.7f, s->vx < 0, false, 0xFFFFFFFFu);
            break;
        case SS_SHOT_SHARD:
            glow(r, cx, cy, 44, 0xBFEFFF, 0.55f);
            ss_sprite(r, art, SPR_ICICLE, 0, cx, cy, 1.0f, false, false, 0xFFFFFFFFu);
            break;
        case SS_SHOT_BOULDER: {
            int turn = (int)(t * 10) & 3;
            glow(r, cx, cy, 58, 0xFF7A20, 0.45f);
            ss_sprite(r, art, SPR_BOULDER, 0, cx, cy, 0.75f, turn == 1 || turn == 2, turn >= 2, 0xFFFFFFFFu);
            break;
        }
        case SS_SHOT_QUAKE: {
            glow(r, cx, cy, 52, 0xFFC050, 0.45f);
            float j = ss_sin(t * 40 + i) * 4;
            vkr_tri(r, cx - 22, cy + 15, cx - 8, cy - 18 - j, cx + 2, cy + 15, ss_rgba(0xFFE08A, 1));
            vkr_tri(r, cx - 4, cy + 15, cx + 10, cy - 10 + j, cx + 22, cy + 15, ss_rgba(0xF59E0B, 1));
            break;
        }
        default: {
            glow(r, cx, cy, 80, 0xFFF060, 0.55f);
            float dir = s->vx > 0 ? -1.0f : 1.0f, px = cx - dir * 26, py = cy;
            for (int k = 1; k <= 4; k++) {
                float nx = cx - dir * 26 + dir * k * 24, ny = cy + (((int)(t * 30) + k) % 2 ? 15.0f : -15.0f) * (k == 4 ? 0 : 1);
                vkr_line(r, px, py, nx, ny, 13, ss_rgba(0xFFD21E, 1));
                vkr_line(r, px, py, nx, ny, 5, ss_rgba(0xFFFFFF, 1));
                px = nx;
                py = ny;
            }
            break;
        }
        }
    }

    for (int i = 0; i < g->nwaves; i++) {
        struct ss_wave const *v = &g->waves[i];
        float a = ss_max(0, v->life / v->max_life);
        glow(r, ox + v->x * K, oy + v->y * K, v->radius * 4, packed_hex(v->color), 0.22f * a);
        vkr_circle_ring(r, ox + v->x * K, oy + v->y * K, v->radius * K, 8, ss_rgba(packed_hex(v->color), a));
    }
    for (int i = 0; i < g->nbolts; i++) {
        struct ss_bolt const *b = &g->bolts[i];
        float a = b->life / b->max_life;
        for (int pass = 0; pass < 2; pass++)
            for (int k = 0; k < 6; k++)
                vkr_line(r, ox + b->x[k] * K, oy + b->y[k] * K, ox + b->x[k + 1] * K, oy + b->y[k + 1] * K, pass ? 4 : 12,
                         ss_rgba(pass ? 0xFFFFFF : 0xFFE14A, a));
    }
    for (int i = 0; i < g->nparticles; i++) {
        struct ss_particle const *p = &g->particles[i];
        vkr_rect(r, ox + p->x * K, oy + p->y * K, p->size * K, p->size * K,
                 ss_rgba(packed_hex(p->color), ss_clamp(p->life / p->max_life * 1.5f, 0, 1)));
    }
    if (g->level.dark || g->ink_t > 0) {
        float level = g->level.dark ? 0.84f : 0.8f * ss_min(1, g->ink_t / 0.8f);
        darkness(r, g, ox, oy, level);
    }
    if (g->freeze_t > 0)
        vkr_rect(r, ox, oy, w, h, ss_rgba(0x60C8FF, 0.12f));
    for (int i = 0; i < g->ntexts; i++) {
        struct ss_text const *f = &g->texts[i];
        float size = f->big ? 36 : 25;
        ss_label(r, size, ox + f->x * K, oy + f->y * K - size, packed_hex(f->color), f->text, ss_min(1, f->life / f->max_life * 1.6f));
    }
    if (g->banner_t > 0) {
        float a = ss_min(1, g->banner_t * 2.5f), size = 48;
        float tw = vkr_text_width(r, VKR_DISPLAY, size, g->banner);
        if (tw > w - 200)
            size *= (w - 200) / tw;
        float y = oy + 400;
        vkr_rect_gradh(r, ox, y, w / 2, 110, ss_rgba(0x0B0918, 0.1f * a), ss_rgba(0x0B0918, 0.86f * a));
        vkr_rect_gradh(r, ox + w / 2, y, w / 2, 110, ss_rgba(0x0B0918, 0.86f * a), ss_rgba(0x0B0918, 0.1f * a));
        ss_label(r, size, ox + w / 2, y + 55 - size * 0.62f, g->bonus || g->hurry ? 0xFCD34D : 0xFFFFFF, g->banner, a);
    }
    float in = g->bonus ? (g->bonus_kind == SS_TREASURY ? SS_TREASURY_TIME : SS_VAULT_TIME) - g->bonus_t
                        : g->state == SS_ST_PLAYING ? g->stage_t : 1;
    if (in < 0.35f)
        vkr_rect(r, ox, oy, w, h, ss_rgba(0x0B0918, 1 - in / 0.35f));
}
