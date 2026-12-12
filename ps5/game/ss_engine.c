/*
 * Copyright (C) 2026 RedHotBallBag
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "ss.h"
#include "ss_math.h"

#include <stdio.h>
#include <string.h>

#define C(r, g, b) ((uint32_t)(r) | ((uint32_t)(g) << 8) | ((uint32_t)(b) << 16) | 0xFF000000u)
#define C_GOLD C(250, 204, 21)
#define C_ROSE C(251, 113, 133)
#define C_SKY C(56, 189, 248)
#define C_ICE C(103, 232, 249)
#define C_GREEN C(74, 222, 128)
#define C_VIOLET C(192, 132, 252)
#define C_FIRE C(249, 115, 22)
#define C_FLAME C(253, 224, 71)
#define C_CREAM C(254, 240, 138)
#define C_PALE C(224, 242, 254)
#define C_MINT C(167, 243, 208)
#define C_PINK C(244, 114, 182)
#define C_RED C(244, 63, 94)
#define C_WHITE C(255, 255, 255)
#define C_WATER C(90, 170, 250)

static uint32_t const k_rim[SS_BUBBLES] = {C(125, 211, 252), C_FIRE, C_ICE, C_GOLD, C_VIOLET, C_WATER, C_ROSE};

static int const k_points[SS_ITEMS] = {500, 700, 800, 1000, 2000, 3000, 3000, 4000, 5000, 5000, 7000, 10000,
                                       1000, 1000, 1000, 1000, 1000, 1000, 1000, 1000, 1000, 1000, 1000, 2000,
                                       3000, 3000, 5000, 3000, 10000, 10000, 10000, 10000, 2000, 1000};

static float const k_speed[SS_ENEMY_KINDS] = {52, 46, 56, 70, 46, 68, 34, 40, 30, 44, 38, 30, 48, 60, 22, 54, 62, 26, 28, 40};

static float
frand(struct ss_game *g)
{
    uint32_t x = g->rng;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    g->rng = x;
    return (float)(x >> 8) / 16777216.0f;
}

static int irand(struct ss_game *g, int n) { int i = (int)(frand(g) * (float)n); return i >= n ? n - 1 : i; }

static void
ev2(struct ss_game *g, int type, int arg, int arg2)
{
    if (g->nevents < SS_MAX_EVENTS)
        g->events[g->nevents++] = (struct ss_event){(uint8_t)type, (int16_t)arg, (int16_t)arg2};
}

static void ev(struct ss_game *g, int type, int arg) { ev2(g, type, arg, 0); }

static void
award(struct ss_game *g, int trophy)
{
    if (g->trophies_run & (1u << trophy))
        return;
    g->trophies_run |= 1u << trophy;
    ev(g, SS_EV_TROPHY, trophy);
}

static void
banner(struct ss_game *g, float secs, char const *text)
{
    snprintf(g->banner, sizeof(g->banner), "%s", text);
    g->banner_t = secs;
}

#define REMOVE(arr, n, i)                                                                                          \
    do {                                                                                                           \
        memmove(&(arr)[(i)], &(arr)[(i) + 1], (size_t)((n) - (i) - 1) * sizeof((arr)[0]));                         \
        (n)--;                                                                                                     \
    } while (0)

static void
particle(struct ss_game *g, struct ss_particle p)
{
    if (g->nparticles < SS_MAX_PARTICLES)
        g->particles[g->nparticles++] = p;
}

static void
burst(struct ss_game *g, float x, float y, uint32_t color, int count)
{
    for (int i = 0; i < count; i++) {
        float ang = (float)(SS_TAU * i) / (float)count + (frand(g) - 0.5f) * 0.5f;
        float spd = 25.0f + frand(g) * 85.0f;
        float size = 1.0f + (float)irand(g, 3);
        float life = 0.3f + frand(g) * 0.3f;
        particle(g, (struct ss_particle){x, y, ss_cos(ang) * spd, ss_sin(ang) * spd - 15.0f, size, life, 0.6f, 120.0f, color});
    }
}

static void
floating(struct ss_game *g, float x, float y, char const *text, uint32_t color, bool big)
{
    if (g->ntexts >= SS_MAX_TEXTS)
        REMOVE(g->texts, g->ntexts, 0);
    struct ss_text *t = &g->texts[g->ntexts++];
    t->x = ss_clamp(x, 56.0f, SS_LW - 56.0f);
    t->y = ss_clamp(y, 24.0f, SS_LH - 20.0f);
    t->vy = -26.0f;
    t->life = t->max_life = big ? 1.4f : 0.9f;
    t->big = big;
    t->color = color;
    snprintf(t->text, sizeof(t->text), "%s", text);
}

static void
wave(struct ss_game *g, float x, float y, float r, float max, uint32_t color, float life)
{
    if (g->nwaves < SS_MAX_WAVES)
        g->waves[g->nwaves++] = (struct ss_wave){x, y, r, max, life, life, color};
}

static void
shake(struct ss_game *g, float mag)
{
    if (mag > g->shake)
        g->shake = mag;
}

static void
shoot(struct ss_game *g, float x, float y, float vx, float vy, float radius, float life, bool from_enemy, int kind, int owner)
{
    if (g->nshots < SS_MAX_SHOTS)
        g->shots[g->nshots++] = (struct ss_shot){x, y, vx, vy, radius, life, from_enemy, kind, owner};
}

static int
tile(struct ss_game const *g, int col, int row)
{
    if (col < 0 || col >= SS_COLS)
        return 1;
    if (row < 0 || row >= SS_ROWS)
        return 0;
    return g->grid[row][col];
}

static bool
solid(struct ss_game const *g, int col, int row)
{
    int t = tile(g, col, row);
    return t == 1 || t == 5 || t == 7;
}

static bool walkable(struct ss_game const *g, int col, int row) { return tile(g, col, row) != 0; }

static bool s_swim;
static bool floor_ok(struct ss_game const *g, int col, int row) { int t = tile(g, col, row); return t != 0 && (t != 6 || s_swim); }

static bool
over_lava(struct ss_game const *g, float x, float w, float bottom)
{
    int row = ss_ifloor((bottom + 1) / SS_TILE), l = ss_ifloor((x + 2) / SS_TILE), r = ss_ifloor((x + w - 2) / SS_TILE);
    bool lava = false;
    for (int c = l; c <= r; c++) {
        if (floor_ok(g, c, row))
            return false;
        lava |= tile(g, c, row) == 6;
    }
    return lava && ss_fabs(bottom - (float)(row * SS_TILE)) < 4;
}

static bool
wall_between(struct ss_game const *g, float x0, float y0, float x1, float y1)
{
    int steps = (int)(ss_hypot(x1 - x0, y1 - y0) / 4) + 1;
    for (int s = 0; s <= steps; s++) {
        float t = (float)s / steps;
        if (solid(g, ss_ifloor((x0 + (x1 - x0) * t) / SS_TILE), ss_ifloor((y0 + (y1 - y0) * t) / SS_TILE)))
            return true;
    }
    return false;
}

static bool
collide_x(struct ss_game const *g, float *x, float y, float w, float h, float *vx)
{
    int top = ss_ifloor((y + 1) / SS_TILE), bot = ss_ifloor((y + h - 1) / SS_TILE);
    if (*vx > 0) {
        int col = ss_ifloor((*x + w) / SS_TILE);
        for (int r = top; r <= bot; r++)
            if (solid(g, col, r)) {
                *x = col * SS_TILE - w - 0.01f;
                *vx = 0;
                return true;
            }
    } else if (*vx < 0) {
        int col = ss_ifloor(*x / SS_TILE);
        for (int r = top; r <= bot; r++)
            if (solid(g, col, r)) {
                *x = (col + 1) * SS_TILE + 0.01f;
                *vx = 0;
                return true;
            }
    }
    return false;
}

static void
collide_y(struct ss_game const *g, float x, float *y, float w, float h, float *vy, bool *on_ground, float prev_bottom)
{
    *on_ground = false;
    int left = ss_ifloor((x + 2) / SS_TILE), right = ss_ifloor((x + w - 2) / SS_TILE);
    if (*vy >= 0) {
        int row = ss_ifloor((*y + h) / SS_TILE);
        float top = (float)(row * SS_TILE);
        if (prev_bottom > top + 4)
            return;
        if (row <= 0)
            return;
        for (int c = left; c <= right; c++)
            if (walkable(g, c, row)) {
                *y = top - h;
                *vy = 0;
                *on_ground = true;
                break;
            }
    } else {
        int row = ss_ifloor(*y / SS_TILE);
        for (int c = left; c <= right; c++)
            if (solid(g, c, row)) {
                *y = (float)((row + 1) * SS_TILE);
                *vy = 0;
                break;
            }
    }
}

static bool
on_glass(struct ss_game const *g, float x, float w, float bottom)
{
    if (g->yeti.iced && bottom + 1 >= SS_LH - SS_TILE)
        return true;
    int row = ss_ifloor((bottom + 1) / SS_TILE), l = ss_ifloor((x + 2) / SS_TILE), r = ss_ifloor((x + w - 2) / SS_TILE);
    int a = tile(g, l, row), b = tile(g, r, row);
    return (a == 3 || b == 3) && (a == 3 || a == 0) && (b == 3 || b == 0);
}

static void
wrap(float *y, float h)
{
    if (*y > SS_LH + 4)
        *y = -h + 2;
    else if (*y + h < -10)
        *y = SS_LH - 4;
}

static void
strip_powers(struct ss_player *p)
{
    p->range = p->fast = p->rapid = p->shoe = p->shield = false;
    p->burst = 0;
    p->winded = 0;
    p->magnet_t = p->double_t = 0;
    p->special = SS_BLUE;
    p->ammo = 0;
}

static struct ss_player
new_player(int id, bool active)
{
    struct ss_player p;
    memset(&p, 0, sizeof(p));
    p.active = active;
    p.w = 14;
    p.h = 20;
    p.facing = id == 0 ? 1 : -1;
    p.scale_x = p.scale_y = 1;
    p.next_life = SS_LIFE_FIRST;
    p.lives = SS_START_LIVES;
    p.hits = SS_HITS;
    return p;
}

static float
round_pace(struct ss_game const *g)
{
    int n = g->level.number > 0 ? g->level.number - 1 : 0;
    float climb = n < 30 ? (float)n : 29.0f + (float)(n - 29) * 0.5f;
    return 1.0f + 0.017f * climb * 20.0f / 30.0f;
}

static struct ss_enemy
new_enemy(struct ss_game *g, int kind, float x, float y, int facing)
{
    struct ss_enemy e;
    memset(&e, 0, sizeof(e));
    e.id = g->next_id++;
    e.kind = kind;
    e.boss = kind >= SS_KING;
    e.x = x;
    e.y = y;
    e.w = e.boss ? 44 : 14;
    e.h = e.boss ? 42 : 16;
    if (kind == SS_YETI || kind == SS_GOLEM)
        e.w = e.h = 50;
    e.facing = facing;
    e.hp = e.max_hp = kind == SS_KING ? SS_KING_HP : kind == SS_OCTO ? SS_OCTO_HP : kind == SS_YETI ? SS_YETI_HP : kind == SS_GOLEM ? SS_GOLEM_HP : kind == SS_GRUBBLE ? SS_GRUBBLE_HP : 1;
    if (kind == SS_GRUBBLE) {
        e.w = 36;
        e.h = 52;
    }
    if (kind == SS_IMP) {
        e.w = 16;
        e.h = 18;
    }
    if (kind == SS_EEL) {
        e.w = 18;
        e.h = 12;
    } else if (kind == SS_ANGLER) {
        e.w = 20;
        e.h = 16;
    }
    e.ai_t = 0.4f + frand(g) * 0.9f;
    e.attack_t = 1.4f + frand(g) * 1.6f;
    e.phase = frand(g) * 6.0f;
    if (kind == SS_BATWING || kind == SS_JELLY) {
        e.vx = (float)facing * k_speed[kind];
        e.vy = k_speed[kind] * (kind == SS_BATWING ? 0.8f : 0.3f);
    }
    return e;
}

static void
add_enemy(struct ss_game *g, struct ss_enemy e)
{
    if (g->nenemies < SS_MAX_ENEMIES)
        g->enemies[g->nenemies++] = e;
}

static void
add_drop(struct ss_game *g, int kind, float x, float y, float vx, float vy)
{
    if (g->ndrops < SS_MAX_DROPS)
        g->drops[g->ndrops++] = (struct ss_drop){g->next_id++, kind, x, y, vx, vy, SS_IS_POWER(kind) ? 9.0f : 10.0f, k_points[kind],
                                                 false, false, false, 0};
}

static void
add_giant(struct ss_game *g, float x, float y, float wait)
{
    if (g->ndrops >= SS_MAX_DROPS)
        return;
    int kind = SS_CHERRY + irand(g, SS_MELON - SS_CHERRY + 1);
    x = ss_clamp(x, SS_TILE + 2, SS_LW - SS_TILE - SS_GIANT_SIZE - 2);
    g->drops[g->ndrops++] = (struct ss_drop){g->next_id++, kind, x, y, 0, 0, 15.0f, SS_GIANT_POINTS, false, true, false, wait};
    floating(g, x + SS_GIANT_SIZE / 2, y + 30, "GIANT FRUIT!", C_GOLD, true);
    ev(g, SS_EV_POWER, 0);
}

static void
clear_actors(struct ss_game *g)
{
    g->nice = g->norbs = g->nshots = g->ndrops = g->ncorpses = g->nflames = 0;
    g->nparticles = g->nwaves = g->nbolts = g->ntexts = g->nenemies = 0;
    memset(g->streams, 0, sizeof(g->streams));
}

static void
place_player(struct ss_game *g, int i)
{
    struct ss_player *p = &g->players[i];
    p->x = i == 0 ? g->level.p1x : g->level.p2x;
    p->y = i == 0 ? g->level.p1y : g->level.p2y;
    p->vx = p->vy = 0;
    p->facing = i == 0 ? 1 : -1;
    p->dead = 0;
    p->carried = 0;
    p->swim_t = p->dry_off = 0;
    p->anim = SS_AN_IDLE;
    p->anim_lock = 0;
    p->scale_x = p->scale_y = 1;
    p->on_ground = false;
}

static int
level_track(struct ss_level const *l)
{
    return l->boss ? SS_TRK_BOSS : l->world == 4 ? SS_TRK_CASTLE : l->world == 3 ? SS_TRK_EMBER : l->world == 2 ? SS_TRK_ICE : l->world ? SS_TRK_SEA : SS_TRK_WOODS;
}

static void
start_lesson(struct ss_game *g)
{
    g->lesson = g->lesson_step = 0;
    if (!g->lessons || g->bonus)
        return;
    int n = g->level.number;
    g->lesson = n == 2 ? SS_BOMB : n == SS_PER_WORLD + 1 ? SS_ZAP : n == 2 * SS_PER_WORLD + 1 ? SS_WATERB : n == 3 * SS_PER_WORLD + 1 ? SS_ICE : 0;
    if (!g->lesson)
        return;
    for (int i = 0; i < 2; i++) {
        struct ss_player *p = &g->players[i];
        p->special = SS_BLUE;
        p->ammo = 0;
    }
}

void
ss_game_lessons(struct ss_game *g)
{
    g->lessons = true;
    start_lesson(g);
}

static void add_drop(struct ss_game *g, int kind, float x, float y, float vx, float vy);

static void
teach(struct ss_game *g, float dt)
{
    if (!g->lesson)
        return;
    if (g->lesson_step == 2) {
        if ((g->lesson_t -= dt) <= 0)
            g->lesson = 0;
        return;
    }
    int item = g->lesson == SS_BOMB ? SS_ORB_BOMB : g->lesson == SS_ZAP ? SS_ORB_ZAP : g->lesson == SS_ICE ? SS_ORB_ICE : SS_ORB_WATER;
    bool held = false, waiting = false;
    for (int i = 0; i < g->ndrops; i++)
        waiting |= g->drops[i].kind == item;
    for (int i = 0; i < 2; i++) {
        struct ss_player *p = &g->players[i];
        if (!p->active)
            continue;
        held |= p->special == g->lesson;
        p->invuln = ss_max(p->invuln, 0.2f);
    }
    if (!held && !waiting)
        for (int i = 0; i < 2; i++) {
            struct ss_player const *p = &g->players[i];
            if (p->active && p->lives > 0)
                add_drop(g, item, ss_clamp(p->x + (p->x < SS_LW / 2 ? 40.0f : -40.0f), SS_TILE, SS_LW - 2 * SS_TILE), p->y - 24, 0, 0);
        }
    g->lesson_step = held ? 1 : 0;
    g->freeze_t = ss_max(g->freeze_t, 0.1f);
    g->stage_t = ss_min(g->stage_t, 0.4f);
}

static void
load_level(struct ss_game *g, int index)
{
    g->level_index = index;
    ss_level_build(&g->level, index);
    memcpy(g->grid, g->level.grid, sizeof(g->grid));
    clear_actors(g);
    g->bonus = false;
    g->stage_t = g->clear_t = 0;
    g->stage_damaged = g->hurry = false;
    g->hitstop = g->shake = g->freeze_t = 0;
    g->env_t = 4.0f;
    g->pm.active = g->skull.active = false;
    g->letter_sent = g->rare_sent = false;
    memset(g->clam, 0, sizeof(g->clam));
    memset(g->tent, 0, sizeof(g->tent));
    memset(g->icicle, 0, sizeof(g->icicle));
    memset(g->geyser, 0, sizeof(g->geyser));
    for (int k = 0; k < SS_MAX_VENTS; k++)
        g->geyser[k].t = (float)k * 1.5f;
    memset(g->crack, 0, sizeof(g->crack));
    memset(g->erupt, 0, sizeof(g->erupt));
    memset(&g->golem, 0, sizeof(g->golem));
    memset(&g->wiz, 0, sizeof(g->wiz));
    g->end_x = g->end_y = 0;
    memset(g->mark, 0, sizeof(g->mark));
    g->wiz.stage = 1;
    g->wiz.drop_t = 1.5f;
    g->lava_speed = g->level.rise;
    g->lava_y = SS_RISE_FLOOR;
    g->lava_top = SS_RISE_TOP;
    g->lava_wait = SS_RISE_WAIT;
    memset(g->frost, 0, sizeof(g->frost));
    g->nember = 0;
    g->lava_hit = false;
    g->cur_t = g->ink_t = 0;
    g->tent_t = 3.5f;
    g->cur_dir = 1;
    g->octo_phase = 1;
    memset(&g->yeti, 0, sizeof(g->yeti));
    g->yeti.stamp_t = 4.0f;
    g->combo[0] = g->combo[1] = 0;
    g->combo_t[0] = g->combo_t[1] = 0;
    g->combo_piece = false;
    g->cat.active = g->cat_used = false;
    g->card_t = 0;
    g->was_hurried = g->boss_heart = false;
    g->round_combo = 0;
    g->letter_t = !g->level.boss && frand(g) < SS_LETTER_ODDS ? 4.0f + frand(g) * 14.0f : 0;
    g->giant_t = !g->level.boss && frand(g) < SS_GIANT_ODDS ? 5.0f + frand(g) * 16.0f : 0;
    ev(g, SS_EV_LEVEL, g->level.number);

    for (int i = 0; i < 2; i++) {
        struct ss_player *p = &g->players[i];
        if (!p->active)
            continue;
        place_player(g, i);
        p->magnet_t = p->double_t = 0;
        p->hits = SS_HITS;
        p->invuln = SS_ENTER_TIME + 1.3f;
        if (p->lives <= 0 && g->two_players)
            p->lives = 1;
    }

    for (int i = 0; i < g->level.nspawns; i++) {
        struct ss_spawn const *s = &g->level.spawns[i];
        float x = (float)(s->tx * SS_TILE + 1), y = (float)(s->ty * SS_TILE);
        if (s->kind >= SS_KING) {
            x -= 8;
            y -= 20;
        }
        struct ss_enemy e = new_enemy(g, s->kind, x, y, s->facing);
        if (s->kind == SS_YETI) {
            e.x = (SS_PERCH_L + SS_PERCH_R) / 2 - e.w / 2;
            e.y = SS_PERCH_Y - e.h;
        }
        e.enter = SS_ENTER_TIME;
        if (s->kind == SS_LEAPER) {
            int row = s->ty;
            while (row < SS_ROWS - 1 && g->grid[row][s->tx] != 6)
                row++;
            e.home_y = (float)(row * SS_TILE);
            e.y = e.home_y - e.h;
            e.hidden = true;
            e.enter = 0;
            e.attack_t = 1.2f + 0.7f * (float)i;
        }
        add_enemy(g, e);
    }

    if (g->level.boss)
        banner(g, 2.4f, g->level.world == 4 ? "GRUBBLE" : g->level.world == 3 ? "THE MAGMA GOLEM" : g->level.world == 2 ? "THE GREAT FROST YETI" : g->level.world ? "CAPTAIN OCTOBUB" : "KING BLOBBER");
    else {
        char b[64];
        snprintf(b, sizeof(b), "ROUND %d \xC2\xB7 %s", g->level.number, g->level.name);
        for (char *c = b; *c; c++)
            if (*c >= 'a' && *c <= 'z')
                *c = (char)(*c - 32);
        banner(g, 1.5f, b);
    }
    ev(g, SS_EV_HURRY_MODE, 0);
    ev(g, SS_EV_MUSIC, level_track(&g->level));
    start_lesson(g);
}

static void
lay_treasure(struct ss_game *g)
{
    static int const row_kind[SS_ROWS] = {[3] = SS_CROWN, [6] = SS_SAPPHIRE, [9] = SS_DIAMOND, [12] = SS_EMERALD, [15] = SS_RUBY, [18] = SS_CAKE};
    g->prizes_left = 0;
    for (int r = 3; r < SS_ROWS - 1; r += 3)
        for (int c = 2; c < SS_COLS - 2; c += 2) {
            if (!g->grid[r + 1][c] || g->grid[r][c] || g->ndrops >= SS_MAX_DROPS - 24)
                continue;
            add_drop(g, row_kind[r], (float)(c * SS_TILE), (float)(r * SS_TILE), 0, 0);
            struct ss_drop *d = &g->drops[g->ndrops - 1];
            d->life = 999;
            d->prize = true;
            d->wait = 0.8f;
            g->prizes_left++;
        }
}

static void
enter_bonus(struct ss_game *g, int kind)
{
    int world = g->level.world;
    if (kind == SS_TREASURY)
        ss_level_treasury(&g->level, world);
    else
        ss_level_bonus(&g->level, world);
    g->bonus = true;
    g->bonus_kind = kind;
    if (kind == SS_TREASURY) {
        g->pending_treasury = false;
        g->letters = 0;
    } else
        g->pending_bonus = false;
    g->state = SS_ST_BONUS;
    memcpy(g->grid, g->level.grid, sizeof(g->grid));
    clear_actors(g);
    g->bonus_t = kind == SS_TREASURY ? SS_TREASURY_TIME : SS_VAULT_TIME;
    g->bonus_spawn_t = kind == SS_TREASURY ? 2.0f : 0.2f;
    g->giant_t = kind == SS_TREASURY ? 5.0f : 0;
    g->prizes_left = 0;
    g->hurry = false;
    g->pm.active = false;
    g->cat.active = false;
    for (int i = 0; i < 2; i++)
        if (g->players[i].active) {
            place_player(g, i);
            g->players[i].invuln = 2.0f;
        }
    if (kind == SS_TREASURY) {
        lay_treasure(g);
        banner(g, 2.4f, "WIZARD'S TREASURY \xC2\xB7 TAKE IT ALL!");
    } else
        banner(g, 2.4f, "SECRET VAULT \xC2\xB7 GRAB THE TREASURE!");
    ev(g, SS_EV_HURRY_MODE, 0);
    ev(g, SS_EV_MUSIC, SS_TRK_BONUS);
}

void
ss_game_start(struct ss_game *g, bool two_players, int level_number, uint32_t seed)
{
    memset(g, 0, sizeof(*g));
    g->rng = seed ? seed : 0x5eed1234u;
    g->two_players = two_players;
    g->next_id = 1;
    g->players[0] = new_player(0, true);
    g->players[1] = new_player(1, two_players);
    g->state = SS_ST_PLAYING;
    g->power_need = 4 + irand(g, 3);
    if (level_number < 1) level_number = 1;
    if (level_number > SS_LEVELS) level_number = SS_LEVELS;
    if (two_players)
        award(g, SS_TR_COOP);
    load_level(g, level_number - 1);
}

int
ss_game_score(struct ss_game const *g)
{
    return g->players[0].score + (g->players[1].active ? g->players[1].score : 0);
}

int
ss_game_enemies_left(struct ss_game const *g)
{
    int n = g->nenemies;
    for (int i = 0; i < g->norbs; i++)
        n += g->orbs[i].ntrapped;
    for (int i = 0; i < SS_STREAMS; i++)
        if (g->streams[i].active)
            n += g->streams[i].ncarried;
    return n;
}

struct ss_enemy const *
ss_game_boss(struct ss_game const *g)
{
    for (int i = 0; i < g->nenemies; i++)
        if (g->enemies[i].boss)
            return &g->enemies[i];
    return NULL;
}

static int
next_life(int had)
{
    return had == SS_LIFE_FIRST ? SS_LIFE_SECOND : had + SS_LIFE_EVERY;
}

static void
add_score(struct ss_game *g, int who, int pts)
{
    struct ss_player *p = &g->players[who];
    p->score += p->double_t > 0 ? pts * 2 : pts;
    while (p->score >= p->next_life) {
        if (p->lives < 9)
            p->lives++;
        p->next_life = next_life(p->next_life);
        ev(g, SS_EV_EXTRA_LIFE, 0);
        floating(g, p->x + 7, p->y - 10, "1UP!", C_GREEN, true);
    }
}

static int
food_for(struct ss_game *g, int chain)
{
    if (chain >= 5) return frand(g) < 0.5f ? SS_CROWN : SS_DIAMOND;
    if (chain == 4) return SS_EMERALD + irand(g, 2);
    if (chain == 3) return frand(g) < 0.5f ? SS_CAKE : SS_RUBY;
    if (chain == 2) return SS_ORANGE + irand(g, 3);
    return SS_CHERRY + irand(g, 3);
}

int
ss_game_shards(struct ss_game const *g)
{
    int done = g->level_index / SS_PER_WORLD;
    done = done > SS_SHARDS ? SS_SHARDS : done;
    return ((1 << done) - 1) | g->shard_won;
}

static bool
holds(struct ss_game const *g, int el)
{
    static int const world[5] = {0, 3, 1, 0, 2};
    return el != SS_EL_NONE && (ss_game_shards(g) & (1 << world[el]));
}

bool
ss_unlocked(struct ss_game const *g, int type)
{
    return type == SS_BLUE || type == SS_BOMB || holds(g, ss_bubble_element(type));
}

static int
power_for(struct ss_game *g, int who)
{
    static struct { int item, weight, el; } const t[13] = {
        {SS_CANDY_RANGE, 13, 0}, {SS_CANDY_SPEED, 12, 0}, {SS_CANDY_RAPID, 12, 0}, {SS_SHOE, 10, 0},
        {SS_ORB_FIRE, 7, SS_EL_FIRE}, {SS_ORB_ZAP, 7, SS_EL_ZAP}, {SS_ORB_ICE, 7, SS_EL_ICE}, {SS_ORB_WATER, 5, SS_EL_WATER},
        {SS_ORB_GIANT, 8, 0}, {SS_CLOCK, 8, 0}, {SS_STAR, 4, 0}, {SS_HEART, SS_HEART_WEIGHT, 0},
        {SS_ORB_BOMB, 12, 0},
    };
    struct ss_player const *p = &g->players[who];
    int weight[13], total = 0;
    for (int i = 0; i < 13; i++)
        total += weight[i] = t[i].el && !holds(g, t[i].el) ? 0 : t[i].weight + (holds(g, t[i].el) ? SS_SHARD_WEIGHT : 0);
    for (int tries = 0; tries < 8; tries++) {
        int roll = irand(g, total), i = 0;
        while (i < 12 && roll >= weight[i])
            roll -= weight[i++];
        int k = t[i].item;
        if ((k == SS_CANDY_RANGE && p->range) || (k == SS_CANDY_SPEED && p->fast) || (k == SS_CANDY_RAPID && p->rapid) || (k == SS_SHOE && p->shoe))
            continue;
        return k;
    }
    return SS_ORB_GIANT;
}

static int
rare_for(struct ss_game *g, int who)
{
    int k = SS_SHIELD + irand(g, SS_POTION - SS_SHIELD + 1);
    return k == SS_SHIELD && g->players[who].shield ? SS_CHEST : k;
}

static bool
power_waiting(struct ss_game const *g)
{
    for (int i = 0; i < g->ndrops; i++)
        if (SS_IS_POWER(g->drops[i].kind))
            return true;
    for (int i = 0; i < g->ncorpses; i++)
        if (SS_IS_POWER(g->corpses[i].item))
            return true;
    return false;
}

static void
corpse(struct ss_game *g, int kind, float x, float y, int who, int chain)
{
    g->total_popped++;
    award(g, SS_TR_FIRST_POP);
    if (!g->bonus) {
        int n = g->combo_t[who] > 0 ? g->combo[who] + 1 : 1;
        g->combo[who] = n;
        g->combo_t[who] = SS_COMBO_TIME;
        if (n > g->best_combo)
            g->best_combo = n;
        if (n > g->round_combo)
            g->round_combo = n;
        if (n >= 2) {
            int pts = SS_COMBO_STEP * ((n < SS_COMBO_TOP ? n : SS_COMBO_TOP) - 1);
            add_score(g, who, pts);
            char t[32];
            snprintf(t, sizeof(t), "COMBO %d  +%d", n, pts);
            floating(g, ss_clamp(x, 60, SS_LW - 60), ss_clamp(y - 22 - (n % 4) * 13, 24, SS_LH - 30), t, n >= SS_COMBO_PIECE ? C_GOLD : C_MINT,
                     n >= SS_COMBO_PIECE);
        }
        if (n >= SS_COMBO_PIECE && !g->combo_piece && g->state == SS_ST_PLAYING) {
            g->combo_piece = true;
            g->pieces_due++;
            ev(g, SS_EV_EXTRA_LIFE, 0);
            banner(g, 1.8f, "BIG COMBO! HEART PIECE");
        }
    }
    int item = food_for(g, chain);
    g->power_meter++;
    if (!g->bonus && (g->power_meter >= g->power_need || chain == 3) && !power_waiting(g)) {
        item = power_for(g, who);
        g->power_meter = 0;
        g->power_need = 4 + irand(g, 4);
    }
    if (!g->bonus && !g->rare_sent && irand(g, SS_RARE_ODDS) == 0) {
        item = rare_for(g, who);
        g->rare_sent = true;
    }
    if (g->ncorpses >= SS_MAX_CORPSES) {
        add_drop(g, item, x - 8, y - 8, 0, 0);
        return;
    }
    float vx = (frand(g) < 0.5f ? -1.0f : 1.0f) * (90.0f + frand(g) * 90.0f);
    g->corpses[g->ncorpses++] = (struct ss_corpse){x - 8, y - 8, vx, -190.0f - frand(g) * 110.0f, 0, kind, item, who};
}

static void
kill_enemy(struct ss_game *g, int i, int who, uint32_t color)
{
    if (i < 0 || i >= g->nenemies || g->enemies[i].boss)
        return;
    struct ss_enemy e = g->enemies[i];
    REMOVE(g->enemies, g->nenemies, i);
    add_score(g, who, 200);
    burst(g, e.x + e.w / 2, e.y + e.h / 2, color, 10);
    corpse(g, e.kind, e.x + e.w / 2, e.y + e.h / 2, who, 1);
}

static bool
damage_boss(struct ss_game *g, int i, int dmg, int who)
{
    struct ss_enemy *b = &g->enemies[i];
    if (b->enter > 0)
        return false;
    float x = b->x + b->w / 2, y = b->y;
    if (b->kind == SS_GRUBBLE) {
        int const stage = g->wiz.stage;
        if (stage < 5 && b->cool <= 0) {
            if (b->nope_t <= 0) {
                static char const *const k[4] = {"HIS SHIELD! USE WATER", "HIS SHIELD! USE LIGHTNING", "HIS SHIELD! USE FIRE", "HIS SHIELD! USE ICE"};
                b->nope_t = 1.2f;
                floating(g, x, y - 8, k[stage - 1], C_PALE, true);
            }
            return false;
        }
        int const low = SS_GRUBBLE_HP - stage * SS_GRUBBLE_STAGE;
        if (stage < 5 && b->hp - dmg < low)
            dmg = b->hp - low;
    }
    if (b->kind == SS_GOLEM && b->cool <= 0) {
        if (b->nope_t <= 0) {
            b->nope_t = 1.2f;
            floating(g, x, y - 6, "TOO HOT! COOL HIM FIRST", C_FIRE, true);
        }
        return false;
    }
    b->hp -= dmg;
    if (b->hp < 0)
        b->hp = 0;
    b->flash = 0.14f;
    shake(g, dmg > 2 ? 6 : 2);
    ev(g, SS_EV_BOSS_HIT, 0);
    if (dmg > 1) {
        char t[16];
        snprintf(t, sizeof(t), "-%d", dmg);
        floating(g, x, y - 6, t, C_GOLD, true);
        g->hitstop = 0.05f;
        ev2(g, SS_EV_RUMBLE, who, 150);
    }
    if (b->kind == SS_GRUBBLE && g->wiz.stage < 5 && b->hp > 0 && b->hp <= SS_GRUBBLE_HP - g->wiz.stage * SS_GRUBBLE_STAGE) {
        g->wiz.stage++;
        for (int k = g->ndrops - 1; k >= 0; k--)
            if (g->drops[k].kind == SS_ORB_WATER || g->drops[k].kind == SS_ORB_ZAP || g->drops[k].kind == SS_ORB_FIRE || g->drops[k].kind == SS_ORB_ICE)
                REMOVE(g->drops, g->ndrops, k);
        b->cool = 0;
        g->wiz.cast_t = 0;
        g->wiz.drop_t = 1.0f;
        memset(g->mark, 0, sizeof(g->mark));
        shake(g, 8);
        static char const *const k[4] = {"A SHIELD OF WATER!", "A SHIELD OF ICE!", "A SHIELD OF LIGHTNING!", "HIS SHIELDS ARE GONE!"};
        banner(g, 2.0f, k[g->wiz.stage - 2]);
    }
    if (b->hp > 0) {
        if (!g->boss_heart && b->hp <= b->max_hp / 2 && g->ndrops < SS_MAX_DROPS) {
            g->boss_heart = true;
            add_drop(g, SS_HEART, x - 8, y - 8, 0, -170);
            g->drops[g->ndrops - 1].life = 20;
            g->drops[g->ndrops - 1].wait = 0.6f;
            banner(g, 2.0f, "HE DROPPED A HEART!");
        }
        return false;
    }
    int kind = b->kind;
    float cy = y + b->h / 2;
    g->nenemies = 0;
    g->nshots = 0;
    for (int k = 0; k < g->norbs; k++)
        g->orbs[k].ntrapped = 0;
    add_score(g, who, 30000);
    if (frand(g) < SS_BOSS_GIANT_ODDS)
        add_giant(g, x - SS_GIANT_SIZE / 2, cy - SS_GIANT_SIZE, 1.0f);
    int w = g->level.world;
    if (kind == SS_GRUBBLE) {
        g->end_x = x;
        g->end_y = cy;
        memset(g->mark, 0, sizeof(g->mark));
    }
    g->lava_speed = 0;
    memset(g->erupt, 0, sizeof(g->erupt));
    if (w < SS_SHARDS && !(ss_game_shards(g) & (1 << w)) && g->ndrops < SS_MAX_DROPS) {
        add_drop(g, SS_SHARD_ZAP + w, x + 14, cy - 8, 0, -170);
        g->drops[g->ndrops - 1].life = 999;
        g->drops[g->ndrops - 1].wait = 0.8f;
    }
    shake(g, 12);
    g->hitstop = 0.12f;
    for (int k = 0; k < 10 && g->ncorpses < SS_MAX_CORPSES && kind != SS_GRUBBLE; k++)
        g->corpses[g->ncorpses++] = (struct ss_corpse){x - 8, cy - 8, ((float)k - 4.5f) * 34, -230 - frand(g) * 140, 0, kind,
                                                       k % 2 ? SS_DIAMOND : SS_CROWN, who};
    for (int k = 0; k < 5; k++)
        burst(g, x + (frand(g) - 0.5f) * 50, cy + (frand(g) - 0.5f) * 40, k % 2 ? C_GOLD : C_WHITE, 18);
    return true;
}

static bool
immune(struct ss_enemy const *e, int el)
{
    return ss_element(e->kind) == el;
}

static bool inert(struct ss_enemy const *e) { return e->enter > 0 || e->hidden; }

static void
nope(struct ss_game *g, struct ss_enemy *e)
{
    if (e->nope_t > 0)
        return;
    e->nope_t = 0.9f;
    floating(g, e->x + e->w / 2, e->y - 4, "NO EFFECT", C_PALE, false);
}

static void
add_flame(struct ss_game *g, float x, float y, int left, int right, bool grounded, int owner)
{
    if (g->nflames < SS_MAX_FLAMES)
        g->flames[g->nflames++] = (struct ss_flame){x, y, 0, grounded ? 2.4f : 4.0f, 0.09f, left, right, owner, grounded};
}

static void
fire_burst(struct ss_game *g, float x, float y, int who)
{
    ev(g, SS_EV_FIRE, 0);
    shake(g, 4);
    wave(g, x, y, 6, 44, C_FIRE, 0.3f);
    burst(g, x, y, C_FIRE, 14);
    burst(g, x, y, C_FLAME, 8);
    for (int k = -1; k <= 1; k++)
        add_flame(g, x + k * 18 - 8, y - 8, 2, 2, false, who);
}

static void
zap_bolt(struct ss_game *g, float x, float y, int dir, int who)
{
    ev(g, SS_EV_ZAP, 0);
    shake(g, 3);
    shoot(g, x, y, (float)dir * 330, 0, 9, 1.1f, false, SS_SHOT_ZAP, who);
    burst(g, x, y, C_GOLD, 10);
}

static int touch_lava(struct ss_game *g, float x, float y, int kind);

static void shut_geysers(struct ss_game *g, float x, float y);
static void golem_cool(struct ss_game *g, struct ss_enemy *b);

static void
grubble_break(struct ss_game *g, int i, int el)
{
    struct ss_enemy *b = &g->enemies[i];
    if (b->kind != SS_GRUBBLE || b->enter > 0 || g->wiz.stage >= 5 || el != ss_grubble_counter(g->wiz.stage))
        return;
    bool fresh = b->cool <= 0;
    b->cool = SS_GRUBBLE_OPEN;
    if (fresh) {
        g->wiz.cast_t = 0;
        g->wiz.swoop_t = 0;
        memset(g->mark, 0, sizeof(g->mark));
        shake(g, 6);
        ev(g, SS_EV_ZAP, 0);
        burst(g, b->x + b->w / 2, b->y + b->h / 2, C_PALE, 30);
        floating(g, b->x + b->w / 2, b->y - 8, "SHIELD DOWN! HIT HIM", C_GOLD, true);
    }
}

static void
water_burst(struct ss_game *g, float x, float y, int dir, int who)
{
    shut_geysers(g, x, y);
    if (touch_lava(g, x, y, 2)) {
        ev(g, SS_EV_WATER, 0);
        wave(g, x, y, 6, 44, C_WATER, 0.3f);
        burst(g, x, y, C_PALE, 10);
    }
    for (int i = 0; i < SS_STREAMS; i++) {
        struct ss_stream *s = &g->streams[i];
        if (s->active)
            continue;
        memset(s, 0, sizeof(*s));
        s->active = true;
        s->x = x;
        s->y = y;
        s->dir = dir;
        s->owner = who;
        ev(g, SS_EV_WATER, 0);
        burst(g, x, y, C_WATER, 14);
        return;
    }
}

static int
chain_lightning(struct ss_game *g, float x, float y, int who, float reach)
{
    int found = 0;
    ev(g, SS_EV_ZAP, 0);
    g->hitstop = 0.05f;
    shake(g, 5);
    float cx = x, cy = y;
    for (int hop = 0; hop < SS_ZAP_HOPS; hop++) {
        int best = -1;
        float dist = reach;
        for (int i = 0; i < g->nenemies; i++) {
            struct ss_enemy const *e = &g->enemies[i];
            float d = ss_hypot(e->x + e->w / 2 - cx, e->y + e->h / 2 - cy);
            if (d < dist && !inert(e) && !immune(e, SS_EL_ZAP)) {
                dist = d;
                best = i;
            }
        }
        if (best < 0)
            break;
        struct ss_enemy const *e = &g->enemies[best];
        float tx = e->x + e->w / 2, ty = e->y + e->h / 2;
        if (g->nbolts < SS_MAX_BOLTS) {
            struct ss_bolt *bo = &g->bolts[g->nbolts++];
            bo->life = bo->max_life = 0.4f;
            for (int s = 0; s <= 6; s++) {
                float t = (float)s / 6.0f;
                bool end = s == 0 || s == 6;
                bo->x[s] = cx + (tx - cx) * t + (end ? 0 : (frand(g) - 0.5f) * 16);
                bo->y[s] = cy + (ty - cy) * t + (end ? 0 : (frand(g) - 0.5f) * 16);
            }
        }
        cx = tx;
        cy = ty;
        found++;
        if (e->boss) {
            grubble_break(g, best, SS_EL_ZAP);
            damage_boss(g, best, 5, who);
            break;
        }
        kill_enemy(g, best, who, C_GOLD);
    }
    return found;
}

static void
update_flames(struct ss_game *g, float dt)
{
    for (int i = g->nflames - 1; i >= 0; i--) {
        if (i >= g->nflames)
            continue;
        struct ss_flame *f = &g->flames[i];
        f->t -= dt;
        if (f->t <= 0) {
            REMOVE(g->flames, g->nflames, i);
            continue;
        }
        if (!f->grounded) {
            f->vy = ss_min(220, f->vy + SS_GRAVITY * dt);
            float pb = f->y + 16;
            f->y += f->vy * dt;
            bool on = false;
            collide_y(g, f->x, &f->y, 16, 16, &f->vy, &on, pb);
            if (on) {
                f->grounded = true;
                f->t = 2.4f;
            }
            wrap(&f->y, 16);
        } else if (f->spread_left > 0 || f->spread_right > 0) {
            f->spread_t -= dt;
            if (f->spread_t <= 0) {
                struct ss_flame c = *f;
                f->spread_left = f->spread_right = 0;
                int row = ss_ifloor((c.y + 17) / SS_TILE);
                for (int side = -1; side <= 1; side += 2) {
                    int left = side < 0 ? c.spread_left : 0, right = side > 0 ? c.spread_right : 0;
                    if (left + right <= 0)
                        continue;
                    float nx = c.x + side * 15;
                    int col = ss_ifloor((nx + 8) / SS_TILE);
                    if (walkable(g, col, row) && !solid(g, col, row - 1))
                        add_flame(g, nx, c.y, side < 0 ? left - 1 : 0, side > 0 ? right - 1 : 0, true, c.owner);
                }
                continue;
            }
        }
        float fx = f->x + 8, fy = f->y + 8;
        int who = f->owner;
        for (int k = g->nenemies - 1; k >= 0; k--) {
            if (k >= g->nenemies)
                continue;
            struct ss_enemy *e = &g->enemies[k];
            if (inert(e) || ss_fabs(e->x + e->w / 2 - fx) > e->w / 2 + 6 || ss_fabs(e->y + e->h / 2 - fy) > e->h / 2 + 6)
                continue;
            if (immune(e, SS_EL_FIRE))
                continue;
            if (e->boss) {
                if (e->burn_t <= 0) {
                    e->burn_t = 0.45f;
                    grubble_break(g, k, SS_EL_FIRE);
                    damage_boss(g, k, 2, who);
                }
            } else
                kill_enemy(g, k, who, C_FIRE);
        }
    }
}

static void
end_stream(struct ss_game *g, int i)
{
    struct ss_stream *s = &g->streams[i];
    float y = s->y > SS_LH - 20 ? 30 : s->y;
    float x = ss_clamp(s->x, 28, SS_LW - 28);
    for (int k = 0; k < s->ncarried; k++) {
        add_score(g, s->owner, 300);
        corpse(g, s->carried[k], x, y, s->owner, k + 1);
    }
    if (s->ncarried >= 3)
        award(g, SS_TR_CHAIN3);
    for (int n = 0; n < 2; n++)
        if (g->players[n].carried == i + 1) {
            g->players[n].carried = 0;
            g->players[n].invuln = ss_max(g->players[n].invuln, 0.8f);
            if (g->players[n].y > SS_LH - 24)
                g->players[n].y = -16;
        }
    s->active = false;
}

static bool
wave_at_lava(struct ss_game const *g, struct ss_stream const *s)
{
    if (g->lava_speed > 0 && s->y > g->lava_y - 26)
        return true;
    int col = ss_ifloor((s->x + s->dir * 14) / SS_TILE);
    for (int r = ss_ifloor(s->y / SS_TILE); r < SS_ROWS; r++) {
        int t = tile(g, col, r);
        if (t == 6)
            return true;
        if (t)
            return false;
    }
    return false;
}

static void
update_streams(struct ss_game *g, float dt)
{
    for (int i = 0; i < SS_STREAMS; i++) {
        struct ss_stream *s = &g->streams[i];
        if (!s->active)
            continue;
        s->t += dt;
        int col = ss_ifloor(s->x / SS_TILE), below = ss_ifloor((s->y + 9) / SS_TILE);
        bool floor = walkable(g, col, below) && s->y + 9 - below * SS_TILE < 5;
        if (floor) {
            s->y = (float)(below * SS_TILE - 8);
            s->x += (float)s->dir * 165 * dt;
            int ahead = ss_ifloor((s->x + s->dir * 8) / SS_TILE);
            if (solid(g, ahead, ss_ifloor(s->y / SS_TILE))) {
                s->dir = -s->dir;
                s->bounces++;
            }
        } else
            s->y += 210 * dt;
        s->trail_t -= dt;
        if (s->trail_t <= 0) {
            s->trail_t = 0.035f;
            if (s->ntrail == SS_TRAIL) {
                memmove(s->tx, s->tx + 1, sizeof(float) * (SS_TRAIL - 1));
                memmove(s->ty, s->ty + 1, sizeof(float) * (SS_TRAIL - 1));
                s->ntrail--;
            }
            s->tx[s->ntrail] = s->x;
            s->ty[s->ntrail] = s->y;
            s->ntrail++;
        }
        for (int k = g->nenemies - 1; k >= 0; k--) {
            struct ss_enemy const *e = &g->enemies[k];
            if (inert(e) || immune(e, SS_EL_WATER) ||
                ss_hypot(e->x + e->w / 2 - s->x, e->y + e->h / 2 - s->y) > (e->boss ? 30 : 15))
                continue;
            if (e->boss) {
                if (!s->hit_boss) {
                    s->hit_boss = true;
                    grubble_break(g, k, SS_EL_WATER);
                    if (e->kind == SS_GOLEM && e->cool <= 0) {
                        golem_cool(g, &g->enemies[k]);
                        continue;
                    }
                    if (damage_boss(g, k, 6, s->owner))
                        break;
                }
            } else if (s->ncarried < 8) {
                s->carried[s->ncarried++] = (uint8_t)e->kind;
                REMOVE(g->enemies, g->nenemies, k);
            }
        }
        for (int n = 0; n < 2; n++) {
            struct ss_player *p = &g->players[n];
            if (!p->active || p->dead > 0 || p->lives <= 0)
                continue;
            if (!p->carried && p->dry_off <= 0 && s->t > 0.12f && ss_hypot(p->x + 7 - s->x, p->y + 10 - s->y) < 11 &&
                !wave_at_lava(g, s)) {
                p->carried = i + 1;
                p->swim_t = 0;
            }
            if (p->carried == i + 1) {
                p->x = s->x - 7;
                p->y = s->y - 12;
                p->vy = 0;
                p->swim_t += dt;
                bool const hot = wave_at_lava(g, s);
                if (hot || p->swim_t >= SS_SWIM_MAX || (p->swim_t >= SS_SWIM_STUCK && g->in[n].jump_pressed)) {
                    p->carried = 0;
                    p->dry_off = 1.0f;
                    p->vy = hot ? SS_JUMP * 1.25f : SS_JUMP;
                    p->on_ground = false;
                    p->invuln = ss_max(p->invuln, hot ? 1.2f : 0.6f);
                    burst(g, s->x, s->y, C_PALE, 12);
                }
            }
        }
        if (s->y > SS_LH + 6 || s->t > 4.0f || s->bounces > 2)
            end_stream(g, i);
    }
}

static int
add_orb(struct ss_game *g, struct ss_orb o)
{
    if (g->norbs >= SS_MAX_ORBS) {
        for (int i = 0; i < g->norbs; i++)
            if (!g->orbs[i].ntrapped) {
                REMOVE(g->orbs, g->norbs, i);
                break;
            }
    }
    if (g->norbs >= SS_MAX_ORBS)
        return -1;
    g->orbs[g->norbs] = o;
    return g->norbs++;
}

static bool
bubble_front_blocked(struct ss_game const *g, float x, float y, float radius, float dir)
{
    float fx = x + dir * radius * 0.8f;
    for (int k = -1; k <= 1; k++)
        if (solid(g, ss_ifloor(fx / SS_TILE), ss_ifloor((y + (float)k * radius * 0.5f) / SS_TILE)))
            return true;
    return false;
}

static bool catch_near(struct ss_game *g, int i);

static bool teaching(struct ss_game const *g) { return g->lesson && g->lesson_step < 2; }

static void
blow(struct ss_game *g, int id, bool special)
{
    struct ss_player *p = &g->players[id];
    int type = special && p->special != SS_BLUE && p->ammo > 0 ? p->special : SS_BLUE;
    if (teaching(g) && type != g->lesson) {
        p->blow_cooldown = 0.5f;
        ev(g, SS_EV_DRY, 0);
        floating(g, p->x + p->w / 2, p->y - 6, g->lesson_step ? "BLOW IT WITH R1" : "PICK UP THE NEW BUBBLE FIRST", C_PALE, true);
        return;
    }
    int pinned = -1;
    {
        float radius = type == SS_GIANT ? 18 : 11, dir = (float)p->facing;
        float mx = p->x + p->w / 2, my = p->y + 9, bx = ss_clamp(p->x + 7 + dir * 14, SS_TILE + radius * 0.6f, SS_LW - SS_TILE - radius * 0.6f);
        if (wall_between(g, mx, my, bx + dir * radius * 0.8f, my) || wall_between(g, mx, my, bx, my) ||
            bubble_front_blocked(g, bx, my, radius, dir)) {
            for (int k = 0; k < g->nenemies && type != SS_BOMB; k++) {
                struct ss_enemy const *e = &g->enemies[k];
                float ex = e->x + e->w / 2, ey = e->y + e->h / 2, ahead = (ex - mx) * dir;
                if (!inert(e) && e->frozen <= 0 && ahead > -6 && ahead < 24 && ss_fabs(ey - my) < 14 && !wall_between(g, mx, my, ex, ey))
                    pinned = k;
            }
            if (pinned < 0) {
                p->blow_cooldown = 0.18f;
                p->anim = SS_AN_BLOW;
                p->anim_t = 0;
                p->anim_lock = 0.2f;
                ev(g, SS_EV_POP, 1);
                burst(g, mx + dir * 10, my, C_PALE, 4);
                return;
            }
        }
    }
    if (type != SS_BLUE && --p->ammo <= 0)
        p->special = SS_BLUE;
    if (g->lesson && type == g->lesson && g->lesson_step < 2) {
        g->lesson_step = 2;
        g->lesson_t = 4.5f;
        g->freeze_t = 0;
    }
    p->blow_cooldown = p->rapid ? SS_BLOW_WAIT_RAPID : SS_BLOW_WAIT;
    if (type == SS_GIANT)
        p->blow_cooldown += 0.12f;
    p->burst_t = SS_BURST_BACK;
    if (++p->burst >= SS_BURST) {
        p->burst = 0;
        p->winded_len = p->winded = p->rapid ? SS_BURST_PAUSE_RAPID : SS_BURST_PAUSE;
        p->blow_cooldown = ss_max(p->blow_cooldown, p->winded);
    }
    p->anim = SS_AN_BLOW;
    p->anim_t = 0;
    p->anim_lock = 0.28f;

    struct ss_orb b;
    memset(&b, 0, sizeof(b));
    float speed = p->fast ? SS_BUBBLE_SPEED_CANDY : SS_BUBBLE_SPEED;
    b.owner = id;
    b.type = type;
    b.radius = type == SS_GIANT ? 18 : 11;
    b.x = p->x + 7 + (float)p->facing * 14;
    b.y = p->y + 9;
    b.x = ss_clamp(b.x, SS_TILE + b.radius * 0.6f, SS_LW - SS_TILE - b.radius * 0.6f);
    if (pinned >= 0)
        b.x = g->enemies[pinned].x + g->enemies[pinned].w / 2;
    b.vx = (float)p->facing * speed;
    b.launch = type == SS_BOMB ? (p->range ? SS_BOMB_TIME_CANDY : SS_BOMB_TIME)
                               : (p->range ? SS_RANGE_TIME_CANDY : SS_RANGE_TIME);
    b.max_life = type == SS_BOMB ? SS_BOMB_FUSE : 9.0f;
    b.wobble = frand(g) * (float)SS_TAU;
    int at = add_orb(g, b);
    ev(g, SS_EV_BLOW, type);
    burst(g, b.x, b.y, k_rim[type], 4);
    if (at >= 0 && type != SS_BOMB)
        catch_near(g, at);
}

static void
env_orb(struct ss_game *g, int env, int letter, float x, float y)
{
    struct ss_orb b;
    memset(&b, 0, sizeof(b));
    b.env = env;
    b.letter = letter;
    b.x = x;
    b.y = y;
    b.radius = 11;
    b.max_life = env == SS_ENV_LETTER ? 13.0f : 15.0f;
    b.wobble = frand(g) * (float)SS_TAU;
    if (add_orb(g, b) >= 0)
        burst(g, x, y, C_PALE, 6);
}

static bool
tile_occupied(struct ss_game const *g, int col, int row)
{
    float x0 = (float)(col * SS_TILE), y0 = (float)(row * SS_TILE);
    for (int i = 0; i < 2; i++) {
        struct ss_player const *p = &g->players[i];
        if (p->active && p->dead <= 0 && p->x < x0 + SS_TILE && p->x + p->w > x0 && p->y < y0 + SS_TILE && p->y + p->h > y0)
            return true;
    }
    for (int i = 0; i < g->nenemies; i++) {
        struct ss_enemy const *e = &g->enemies[i];
        if (e->x < x0 + SS_TILE && e->x + e->w > x0 && e->y < y0 + SS_TILE && e->y + e->h > y0)
            return true;
    }
    return false;
}

static int
touch_lava(struct ss_game *g, float x, float y, int kind)
{
    int mid = ss_ifloor(x / SS_TILE), row0 = ss_ifloor(y / SS_TILE), changed = 0;
    if (row0 < 0)
        row0 = 0;
    for (int dc = -SS_LAVA_REACH; dc <= SS_LAVA_REACH; dc++) {
        int c = mid + dc;
        if (c < 1 || c >= SS_COLS - 1)
            continue;
        for (int r = row0; r <= row0 + SS_LAVA_DEPTH && r < SS_ROWS; r++) {
            int t = g->grid[r][c];
            if (t == 1 || t == 2 || t == 3 || t == 4 || t == 5 || t == 7)
                break;
            if (t != 6)
                continue;
            if (g->nice < SS_MAX_ICE) {
                g->grid[r][c] = kind == 1 ? 5 : 0;
                g->ice[g->nice].col = c;
                g->ice[g->nice].row = r;
                g->ice[g->nice].t = kind == 1 ? SS_LAVA_FROZEN : SS_LAVA_GONE;
                g->ice[g->nice].kind = kind;
                g->nice++;
                changed++;
                burst(g, (float)(c * SS_TILE + 8), (float)(r * SS_TILE + 4), kind == 1 ? C_ICE : C_PALE, 5);
            }
            break;
        }
    }
    return changed;
}

static void
golem_cool(struct ss_game *g, struct ss_enemy *b)
{
    if (b->enter > 0)
        return;
    bool fresh = b->cool <= 0;
    b->cool = SS_GOLEM_COOL;
    wave(g, b->x + b->w / 2, b->y + b->h / 2, 10, 46, C_PALE, 0.35f);
    if (fresh) {
        ev(g, SS_EV_ICE, 0);
        floating(g, b->x + b->w / 2, b->y - 8, "COOLED! NOW HIT HIM", C_PALE, true);
    }
}

static void
ice_ledge(struct ss_game *g, float x, float y)
{
    ev(g, SS_EV_ICE, 0);
    for (int k = 0; k < g->nenemies; k++)
        if (g->enemies[k].kind == SS_GOLEM && ss_hypot(g->enemies[k].x + g->enemies[k].w / 2 - x, g->enemies[k].y + g->enemies[k].h / 2 - y) < 56)
            golem_cool(g, &g->enemies[k]);
    for (int k = 0; k < g->nenemies; k++)
        if (g->enemies[k].kind == SS_GRUBBLE && ss_hypot(g->enemies[k].x + g->enemies[k].w / 2 - x, g->enemies[k].y + g->enemies[k].h / 2 - y) < 56)
            grubble_break(g, k, SS_EL_ICE);
    if (touch_lava(g, x, y, 1)) {
        wave(g, x, y, 6, 40, C_ICE, 0.3f);
        return;
    }
    int mid = ss_ifloor(x / SS_TILE), row = ss_ifloor(y / SS_TILE);
    mid = mid < 2 ? 2 : mid > SS_COLS - 3 ? SS_COLS - 3 : mid;
    row = row < 3 ? 3 : row > SS_ROWS - 3 ? SS_ROWS - 3 : row;
    for (int dc = -1; dc <= 1; dc++) {
        int c = mid + dc;
        if (g->grid[row][c] == 0 && g->nice < SS_MAX_ICE && !tile_occupied(g, c, row)) {
            g->grid[row][c] = 5;
            g->ice[g->nice].col = c;
            g->ice[g->nice].row = row;
            g->ice[g->nice].t = 6.0f;
            g->ice[g->nice].kind = 0;
            g->nice++;
        }
    }
    burst(g, (float)(mid * SS_TILE + 8), (float)(row * SS_TILE + 8), C_ICE, 12);
}

static void
trap_enemy(struct ss_game *g, struct ss_orb *b, int i)
{
    if (b->ntrapped >= SS_MAX_TRAPPED)
        return;
    b->trapped[b->ntrapped++] = (uint8_t)g->enemies[i].kind;
    b->launch = 0;
    b->vx = 0;
    b->vy = -20;
    b->trap_time = 0;
    b->life = 0;
    ev(g, SS_EV_TRAP, 0);
    burst(g, b->x, b->y, C_WHITE, 7);
    REMOVE(g->enemies, g->nenemies, i);
}

static void
send_letter(struct ss_game *g, float x, float y)
{
    int missing[SS_LETTERS], n = 0;
    for (int k = 0; k < SS_LETTERS; k++)
        if (!(g->letters & (1 << k)))
            missing[n++] = k;
    if (!n || g->letter_sent || g->bonus)
        return;
    g->letter_sent = true;
    x = ss_clamp(x, 40, SS_LW - 40);
    y = ss_clamp(y, 40, SS_LH - 60);
    env_orb(g, SS_ENV_LETTER, missing[irand(g, n)], x, y);
    floating(g, x, y - 14, "A RARE LETTER!", C_PINK, true);
}

static void hurt_player(struct ss_game *g, int id);

static void
bomb_burst(struct ss_game *g, float x, float y, int who)
{
    ev(g, SS_EV_FIRE, 0);
    ev2(g, SS_EV_RUMBLE, who, 160);
    shake(g, 8);
    wave(g, x, y, 8, SS_BOMB_REACH, C_FIRE, 0.3f);
    burst(g, x, y, C_GOLD, 22);
    burst(g, x, y, C_FIRE, 16);
    for (int r = 0; r < SS_ROWS; r++)
        for (int c = 0; c < SS_COLS; c++) {
            float tx = (float)(c * SS_TILE + 8), ty = (float)(r * SS_TILE + 8);
            if (g->grid[r][c] != 7 || ss_hypot(tx - x, ty - y) > SS_BOMB_REACH)
                continue;
            g->grid[r][c] = 0;
            burst(g, tx, ty, C_GOLD, 8);
            static int const k_gem[4] = {SS_RUBY, SS_SAPPHIRE, SS_CROWN, SS_DIAMOND};
            if ((r + c) % 2 == 0)
                add_drop(g, k_gem[irand(g, 4)], tx - 8, ty - 8, (frand(g) - 0.5f) * 80, -120);
        }
    for (int k = 0; k < g->norbs; k++) {
        struct ss_orb *o = &g->orbs[k];
        if (o->chain_t <= 0 && ss_hypot(o->x - x, o->y - y) <= SS_BOMB_REACH) {
            o->chain_t = 0.07f;
            o->chain_owner = who;
        }
    }
    for (int k = g->nenemies - 1; k >= 0; k--) {
        if (k >= g->nenemies)
            continue;
        struct ss_enemy const *e = &g->enemies[k];
        float ex = e->x + e->w / 2, ey = e->y + e->h / 2;
        if (inert(e) || ss_hypot(ex - x, ey - y) > SS_BOMB_REACH + e->w / 2 || wall_between(g, x, y, ex, ey))
            continue;
        if (e->boss)
            damage_boss(g, k, SS_BOMB_BOSS, who);
        else
            kill_enemy(g, k, who, C_FIRE);
    }
    {
        struct ss_player const *p = &g->players[who];
        float px = p->x + p->w / 2, py = p->y + p->h / 2;
        if (p->active && p->dead <= 0 && p->lives > 0 && ss_hypot(px - x, py - y) < SS_BOMB_HURT && !wall_between(g, x, y, px, py))
            hurt_player(g, who);
    }
}

static void
light_bomb(struct ss_game *g, float x, float y, int who)
{
    struct ss_orb b;
    memset(&b, 0, sizeof(b));
    b.owner = who;
    b.type = SS_BOMB;
    b.x = x;
    b.y = y;
    b.radius = 11;
    b.vx = (float)g->players[who].facing * 150;
    b.max_life = SS_BOMB_LIT;
    b.wobble = frand(g) * (float)SS_TAU;
    add_orb(g, b);
    ev(g, SS_EV_BOUNCE, 0);
}

static void
hang_bomb(struct ss_game *g, struct ss_orb *b, float dt)
{
    b->vx *= ss_pow(0.05f, dt);
    b->vy += (-7.0f - b->vy) * ss_min(1, dt * 3.0f);
    float nx = b->x + b->vx * dt, ny = b->y + b->vy * dt;
    if (solid(g, ss_ifloor((nx + (b->vx > 0 ? b->radius : -b->radius) * 0.8f) / SS_TILE), ss_ifloor(b->y / SS_TILE)))
        b->vx = -b->vx * 0.5f;
    else
        b->x = nx;
    b->y = ss_clamp(ny, SS_TILE + b->radius + 3, SS_LH - SS_TILE - b->radius + 6);
    b->x = ss_clamp(b->x, SS_TILE + b->radius * 0.8f, SS_LW - SS_TILE - b->radius * 0.8f);
}

static void
frost_wave(struct ss_game *g, float x, float y)
{
    wave(g, x, y, 8, SS_FROST_WAVE, C_ICE, 0.35f);
    for (int k = 0; k < g->nenemies; k++) {
        struct ss_enemy *e = &g->enemies[k];
        float ex = e->x + e->w / 2, ey = e->y + e->h / 2;
        if (e->boss || inert(e) || ss_hypot(ex - x, ey - y) > SS_FROST_WAVE + e->w / 2 || wall_between(g, x, y, ex, ey))
            continue;
        if (e->kind == SS_SHELL && e->cool <= 0) {
            e->cool = SS_SHELL_COOL;
            floating(g, ex, e->y - 6, "COOLED", C_PALE, false);
        } else if (!immune(e, SS_EL_ICE)) {
            e->frozen = SS_FROZEN_TIME;
            e->sliding = false;
            e->drop_v = e->dazed = 0;
        }
    }
}

static void
pop(struct ss_game *g, int i, int who)
{
    struct ss_orb b = g->orbs[i];
    REMOVE(g->orbs, g->norbs, i);

    for (int k = 0; k < g->norbs; k++) {
        struct ss_orb *o = &g->orbs[k];
        if (o->chain_t <= 0 && o->launch <= 0 && ss_hypot(o->x - b.x, o->y - b.y) <= b.radius + o->radius + 6) {
            if (o->type == SS_BOMB && !o->env) {
                o->max_life = ss_min(o->max_life, o->life + SS_BOMB_CHAIN_FUSE);
                continue;
            }
            o->chain_t = 0.07f;
            o->chain_owner = who;
        }
    }

    if (b.env == SS_ENV_BOMB) {
        light_bomb(g, b.x, b.y, who);
        return;
    }
    if (!b.env && b.type == SS_BOMB) {
        bomb_burst(g, b.x, b.y, who);
        return;
    }
    if (b.env == SS_ENV_ZAP) {
        burst(g, b.x, b.y, C_GOLD, 10);
        if (!chain_lightning(g, b.x, b.y, who, SS_ZAP_REACH))
            zap_bolt(g, b.x, b.y, -g->players[who].facing, who);
        return;
    }
    if (b.env == SS_ENV_FIRE) {
        fire_burst(g, b.x, b.y, who);
        return;
    }
    if (b.env == SS_ENV_WATER) {
        water_burst(g, b.x, b.y, -g->players[who].facing, who);
        return;
    }
    if (b.env == SS_ENV_ICE) {
        burst(g, b.x, b.y, C_ICE, 10);
        frost_wave(g, b.x, b.y);
        ice_ledge(g, b.x, b.y);
        return;
    }
    if (b.env == SS_ENV_LETTER) {
        ev(g, SS_EV_POP, 1);
        burst(g, b.x, b.y, C_PINK, 8);
        return;
    }

    if (b.ntrapped == 0) {
        ev(g, SS_EV_POP, 1);
        burst(g, b.x, b.y, k_rim[b.type], 5);
        if (b.type == SS_FIRE)
            fire_burst(g, b.x, b.y, who);
        else if (b.type == SS_WATERB)
            water_burst(g, b.x, b.y, -g->players[who].facing, who);
        else if (b.type == SS_ICE) {
            frost_wave(g, b.x, b.y);
            ice_ledge(g, b.x, b.y);
        }
        else if (b.type == SS_ZAP)
            chain_lightning(g, b.x, b.y, who, SS_ZAP_REACH);
        return;
    }

    int before = g->chain[who];
    for (int m = 0; m < b.ntrapped; m++) {
        int n = ++g->chain[who];
        int e = n - 1 < 5 ? n - 1 : 5;
        int pts = 1000 * (1 << e);
        add_score(g, who, pts);
        corpse(g, b.trapped[m], b.x, b.y, who, n);
        if (n > g->max_chain)
            g->max_chain = n;
        if (n >= 2) {
            char t[32];
            snprintf(t, sizeof(t), "%dx %d", n, pts);
            floating(g, b.x, b.y - 8 - m * 10, t, n >= 5 ? C_GOLD : n >= 3 ? C_VIOLET : C_PINK, n >= 3);
        }
    }
    int total = g->chain[who];
    if (total >= 3 && before < 3)
        award(g, SS_TR_CHAIN3);
    if (total >= 4 && before < 4)
        send_letter(g, b.x, b.y - 30);
    if (total >= 5 && before < 5 && !g->pending_bonus && !g->bonus && !g->level.boss) {
        g->pending_bonus = true;
        award(g, SS_TR_CHAIN5);
        banner(g, 2.4f, "5x CHAIN! THE SECRET VAULT OPENS");
    }
    ev(g, SS_EV_POP, total);
    ev2(g, SS_EV_RUMBLE, who, 60 + total * 25);
    g->hitstop = ss_min(0.07f, 0.02f + (float)total * 0.008f);
    shake(g, ss_min(8, 1.5f + (float)total));
    uint32_t col = total >= 5 ? C_GOLD : total >= 3 ? C_VIOLET : C_SKY;
    wave(g, b.x, b.y, b.radius, 34 + total * 4, col, 0.26f);
    burst(g, b.x, b.y, col, 10 + total * 2);

    for (int k = 0; k < g->nenemies; k++) {
        struct ss_enemy const *en = &g->enemies[k];
        if (en->boss && ss_hypot(en->x + en->w / 2 - b.x, en->y + en->h / 2 - b.y) < 80) {
            damage_boss(g, k, 4, who);
            break;
        }
    }
}

static float
current_at(struct ss_game const *g, float x, float y)
{
    for (int i = 0; i < g->level.ncur; i++) {
        float cx = g->level.cur[i].x, cy = g->level.cur[i].y;
        if (x > cx && x < cx + g->level.cur[i].w && y > cy && y < cy + g->level.cur[i].h)
            return g->level.cur[i].vx * (g->level.flip ? (float)g->cur_dir : 1.0f);
    }
    return 0;
}

static bool
in_vent(struct ss_game const *g, float x, float feet)
{
    if (g->level.geysers)
        return false;
    for (int i = 0; i < g->level.nvent; i++)
        if (ss_fabs(x - g->level.vent[i].x) < 11 && feet < g->level.vent[i].y + 2 && feet > g->level.vent[i].y - SS_VENT_H)
            return true;
    return false;
}

static void
sea_push_orb(struct ss_game *g, struct ss_orb *b, float dt)
{
    float vx = current_at(g, b->x, b->y);
    if (vx != 0) {
        float nx = b->x + vx * dt;
        if (!solid(g, ss_ifloor((nx + (vx > 0 ? b->radius : -b->radius) * 0.8f) / SS_TILE), ss_ifloor(b->y / SS_TILE)))
            b->x = nx;
    }
    if (in_vent(g, b->x, b->y + b->radius)) {
        float ny = b->y - 80 * dt;
        if (ny > SS_TILE + b->radius + 3 && !solid(g, ss_ifloor(b->x / SS_TILE), ss_ifloor((ny - b->radius) / SS_TILE)))
            b->y = ny;
    }
}

static void
float_orb(struct ss_game *g, struct ss_orb *b, float dt)
{
    float gather = SS_LW / 2.0f;
    if (g->level.gather_sides)
        gather = b->x < SS_LW / 2 ? 74.0f : SS_LW - 74.0f;
    float toward = gather - b->x;
    float drift = ss_fabs(toward) < 6 ? 0 : (toward > 0 ? 24.0f : -24.0f);
    float top = SS_TILE + b->radius + 3;
    bool roof = solid(g, ss_ifloor(b->x / SS_TILE), ss_ifloor((b->y - b->radius - 1) / SS_TILE)) || b->y <= top;
    float tvx = roof ? drift : ss_sin(b->wobble) * 10;
    float tvy = roof ? 0 : -27.0f;
    b->vx += (tvx - b->vx) * ss_min(1, dt * 3.0f);
    b->vy += (tvy - b->vy) * ss_min(1, dt * 3.0f);
    if (roof && b->vy < 0)
        b->vy = 0;
    float nx = b->x + b->vx * dt, ny = b->y + b->vy * dt + (roof ? ss_sin(b->wobble * 1.3f) * 3 * dt : 0);
    if (solid(g, ss_ifloor((nx + (b->vx > 0 ? b->radius : -b->radius) * 0.8f) / SS_TILE), ss_ifloor(b->y / SS_TILE)))
        b->vx = -b->vx * 0.4f;
    else
        b->x = nx;
    b->y = ss_clamp(ny, top, SS_LH - SS_TILE - b->radius + 6);
    b->x = ss_clamp(b->x, SS_TILE + b->radius * 0.8f, SS_LW - SS_TILE - b->radius * 0.8f);
}

static void
separate(struct ss_game *g)
{
    for (int i = 0; i < g->norbs; i++) {
        struct ss_orb *a = &g->orbs[i];
        if (a->launch > 0)
            continue;
        for (int k = i + 1; k < g->norbs; k++) {
            struct ss_orb *b = &g->orbs[k];
            if (b->launch > 0)
                continue;
            float dx = b->x - a->x, dy = b->y - a->y, d = ss_hypot(dx, dy), want = a->radius + b->radius - 3;
            if (d >= want)
                continue;
            if (d < 0.1f) {
                dx = 1;
                dy = 0;
                d = 1;
            }
            float push = (want - d) * 0.12f;
            float ax = a->x - dx / d * push, bx = b->x + dx / d * push;
            if (!solid(g, ss_ifloor((ax - a->radius * 0.7f * dx / d) / SS_TILE), ss_ifloor(a->y / SS_TILE))) {
                a->x = ss_clamp(ax, SS_TILE + a->radius * 0.8f, SS_LW - SS_TILE - a->radius * 0.8f);
                a->y = ss_max(SS_TILE + a->radius + 3, a->y - dy / d * push);
            }
            if (!solid(g, ss_ifloor((bx + b->radius * 0.7f * dx / d) / SS_TILE), ss_ifloor(b->y / SS_TILE))) {
                b->x = ss_clamp(bx, SS_TILE + b->radius * 0.8f, SS_LW - SS_TILE - b->radius * 0.8f);
                b->y = ss_max(SS_TILE + b->radius + 3, b->y + dy / d * push);
            }
        }
    }
}

static bool
strike(struct ss_game *g, int i, int k)
{
    struct ss_orb *b = &g->orbs[i];
    struct ss_enemy *e = &g->enemies[k];
    float ex = e->x + e->w / 2, ey = e->y + e->h / 2;
    struct ss_orb copy = *b;
    int el = ss_bubble_element(copy.type);
    if (el != SS_EL_NONE && immune(e, el)) {
        REMOVE(g->orbs, g->norbs, i);
        burst(g, copy.x, copy.y, k_rim[copy.type], 8);
        ev(g, SS_EV_POP, 1);
        nope(g, e);
        return true;
    }
    if (e->kind == SS_SHELL && e->cool <= 0 && copy.type != SS_ZAP) {
        if (copy.type == SS_ICE || copy.type == SS_WATERB) {
            e->cool = SS_SHELL_COOL;
            REMOVE(g->orbs, g->norbs, i);
            ev(g, copy.type == SS_ICE ? SS_EV_ICE : SS_EV_WATER, 0);
            burst(g, ex, ey, C_PALE, 14);
            wave(g, ex, ey, 6, 34, copy.type == SS_ICE ? C_ICE : C_WATER, 0.3f);
            floating(g, ex, e->y - 6, "COOLED", C_PALE, false);
            return true;
        }
        b->vx = -(b->vx != 0 ? b->vx : (float)e->facing * 60);
        b->x += b->vx > 0 ? 5 : -5;
        burst(g, copy.x, copy.y, C_FIRE, 4);
        if (e->nope_t <= 0) {
            e->nope_t = 0.9f;
            floating(g, ex, e->y - 6, g->hinted_shell ? "TOO HOT!" : "TOO HOT! USE ICE OR WATER", C_FIRE, !g->hinted_shell);
            g->hinted_shell = true;
        }
        return false;
    }
    if (e->kind == SS_GOLEM && e->cool <= 0 && (copy.type == SS_ICE || copy.type == SS_WATERB)) {
        REMOVE(g->orbs, g->norbs, i);
        golem_cool(g, e);
        return true;
    }
    if (e->kind == SS_GRUBBLE && g->wiz.stage < 5 && e->cool <= 0 && ss_bubble_element(copy.type) != ss_grubble_counter(g->wiz.stage)) {
        b->vx = -(b->vx != 0 ? b->vx : (float)e->facing * 60);
        b->x += b->vx > 0 ? 5 : -5;
        burst(g, copy.x, copy.y, C_PALE, 4);
        damage_boss(g, k, 1, copy.owner);
        return false;
    }
    if (e->boss) {
        grubble_break(g, k, ss_bubble_element(copy.type));
        REMOVE(g->orbs, g->norbs, i);
        if (copy.type == SS_FIRE) {
            if (e->kind == SS_GRUBBLE)
                damage_boss(g, k, 3, copy.owner);
            fire_burst(g, copy.x, copy.y, copy.owner);
        } else if (copy.type == SS_ZAP)
            chain_lightning(g, copy.x, copy.y, copy.owner, SS_ZAP_REACH);
        else {
            burst(g, copy.x, copy.y, k_rim[copy.type], 7);
            damage_boss(g, k, copy.type == SS_BLUE ? 1 : 3, copy.owner);
        }
        return true;
    }
    if (copy.type == SS_FIRE) {
        REMOVE(g->orbs, g->norbs, i);
        kill_enemy(g, k, copy.owner, C_FIRE);
        fire_burst(g, ex, ey, copy.owner);
        return true;
    }
    if (copy.type == SS_ZAP) {
        REMOVE(g->orbs, g->norbs, i);
        chain_lightning(g, ex, ey, copy.owner, SS_ZAP_REACH);
        return true;
    }
    if (copy.type == SS_WATERB) {
        REMOVE(g->orbs, g->norbs, i);
        water_burst(g, ex, ey, copy.vx >= 0 ? 1 : -1, copy.owner);
        return true;
    }
    if (copy.type == SS_ICE) {
        e->frozen = SS_FROZEN_TIME;
        e->sliding = false;
        e->drop_v = e->dazed = 0;
        ev(g, SS_EV_ICE, 0);
        burst(g, ex, ey, C_ICE, 12);
        REMOVE(g->orbs, g->norbs, i);
        return true;
    }
    trap_enemy(g, b, k);
    return false;
}

static bool
catch_near(struct ss_game *g, int i)
{
    struct ss_orb const *b = &g->orbs[i];
    int cap = b->type == SS_GIANT ? SS_MAX_TRAPPED : 1;
    for (int k = g->nenemies - 1; k >= 0 && b->ntrapped < cap; k--) {
        struct ss_enemy const *e = &g->enemies[k];
        if (inert(e) || e->frozen > 0)
            continue;
        float reach = e->boss ? b->radius + 19 : e->kind == SS_LEAPER ? b->radius + 12 : b->radius + 8;
        if (ss_hypot(e->x + e->w / 2 - b->x, e->y + e->h / 2 - b->y) >= reach)
            continue;
        if (wall_between(g, b->x, b->y, e->x + e->w / 2, e->y + e->h / 2))
            continue;
        if (strike(g, i, k))
            return true;
    }
    return false;
}

static void
update_orbs(struct ss_game *g, float dt)
{
    for (int i = g->norbs - 1; i >= 0; i--) {
        if (i >= g->norbs)
            continue;
        struct ss_orb *b = &g->orbs[i];
        b->life += dt;
        b->wobble += dt * 4.5f;

        if (b->chain_t > 0) {
            b->chain_t -= dt;
            if (b->chain_t <= 0) {
                pop(g, i, b->chain_owner);
                continue;
            }
        }

        if (b->launch > 0) {
            b->launch -= dt;
            float nx = b->x + b->vx * dt;
            if (bubble_front_blocked(g, nx, b->y, b->radius, b->vx >= 0 ? 1.0f : -1.0f)) {
                if (b->type == SS_BOMB) {
                    b->launch = 0;
                    b->vx = 0;
                    continue;
                }
                if (catch_near(g, i))
                    continue;
                b->launch = 0;
                if (b->type == SS_FIRE || b->type == SS_ICE || b->type == SS_WATERB) {
                    struct ss_orb copy = *b;
                    REMOVE(g->orbs, g->norbs, i);
                    if (copy.type == SS_FIRE)
                        fire_burst(g, copy.x, copy.y, copy.owner);
                    else if (copy.type == SS_WATERB)
                        water_burst(g, copy.x, copy.y, copy.vx >= 0 ? -1 : 1, copy.owner);
                    else {
                        frost_wave(g, copy.x, copy.y);
                        ice_ledge(g, copy.x, copy.y);
                    }
                    continue;
                }
                if (b->ntrapped == 0) {
                    struct ss_orb copy = *b;
                    REMOVE(g->orbs, g->norbs, i);
                    ev(g, SS_EV_POP, 1);
                    burst(g, copy.x, copy.y, k_rim[copy.type], 5);
                    if (copy.type == SS_ZAP)
                        chain_lightning(g, copy.x, copy.y, copy.owner, SS_ZAP_REACH);
                    continue;
                }
                b->vx = 0;
            } else
                b->x = nx;
            if (b->launch > 0 && b->launch < 0.09f)
                b->vx *= ss_pow(0.02f, dt);

            if (b->type != SS_BOMB && catch_near(g, i))
                continue;
            b = &g->orbs[i];
        } else {
            if (b->type == SS_BOMB && !b->env)
                hang_bomb(g, b, dt);
            else
                float_orb(g, b, dt);
            sea_push_orb(g, b, dt);
            if (b->type == SS_GIANT && b->ntrapped > 0 && b->ntrapped < SS_MAX_TRAPPED)
                for (int k = g->nenemies - 1; k >= 0; k--) {
                    struct ss_enemy const *e = &g->enemies[k];
                    if (!e->boss && !inert(e) && e->frozen <= 0 && !e->sliding && !(e->kind == SS_SHELL && e->cool <= 0) &&
                        ss_hypot(e->x + e->w / 2 - b->x, e->y + e->h / 2 - b->y) < b->radius + 4) {
                        float keep = b->trap_time;
                        trap_enemy(g, b, k);
                        b->trap_time = keep;
                        break;
                    }
                }
        }

        if (b->ntrapped > 0) {
            b->trap_time += dt;
            if (b->trap_time >= g->level.trap_time) {
                struct ss_orb copy = *b;
                REMOVE(g->orbs, g->norbs, i);
                for (int m = 0; m < copy.ntrapped; m++) {
                    struct ss_enemy f = new_enemy(g, copy.trapped[m], copy.x - 8 + m * 6, copy.y - 8, m % 2 == 0 ? 1 : -1);
                    f.angry = true;
                    add_enemy(g, f);
                }
                burst(g, copy.x, copy.y, C_RED, 12);
                ev(g, SS_EV_POP, 1);
                continue;
            }
        } else if (b->life >= b->max_life && b->type == SS_BOMB && !b->env && g->state != SS_ST_STAGE_CLEAR) {
            struct ss_orb copy = *b;
            REMOVE(g->orbs, g->norbs, i);
            bomb_burst(g, copy.x, copy.y, copy.owner);
            continue;
        } else if (b->life >= b->max_life) {
            burst(g, b->x, b->y, b->env ? C_PALE : k_rim[b->type], 4);
            if (b->type == SS_ICE && !b->env) {
                frost_wave(g, b->x, b->y);
                ice_ledge(g, b->x, b->y);
            }
            REMOVE(g->orbs, g->norbs, i);
            continue;
        }

        for (int n = 0; n < 2; n++) {
            struct ss_player *p = &g->players[n];
            if (!p->active || p->dead > 0 || p->lives <= 0 || p->carried)
                continue;
            float px = p->x + p->w / 2, py = p->y + p->h / 2;
            if (ss_hypot(px - b->x, py - b->y) >= b->radius + 8)
                continue;
            bool on_top = p->vy >= 0 && p->y + p->h <= b->y + 2;
            if (on_top && g->in[n].jump_held && b->launch <= 0 && !b->env) {
                p->vy = SS_JUMP * 0.97f;
                p->on_ground = false;
                b->vy = 40;
                ev(g, SS_EV_BOUNCE, 0);
                burst(g, b->x, b->y - b->radius, C_PALE, 4);
                break;
            }
            if (b->env == SS_ENV_LETTER) {
                g->letters |= 1 << b->letter;
                ev(g, SS_EV_LETTER, b->letter);
                static char const *const names[SS_LETTERS] = {"W!", "I!", "Z!", "A!", "R!", "D!"};
                floating(g, b->x, b->y - 8, names[b->letter], C_PINK, true);
                add_score(g, n, 2000);
                pop(g, i, n);
                if (g->letters == SS_ALL_LETTERS && !g->pending_treasury) {
                    g->pending_treasury = true;
                    if (p->lives < 9)
                        p->lives++;
                    award(g, SS_TR_WIZARD);
                    ev(g, SS_EV_EXTRA_LIFE, 0);
                    banner(g, 2.6f, "WIZARD! THE TREASURY OPENS");
                    for (int k = g->nenemies - 1; k >= 0; k--)
                        if (k < g->nenemies && !g->enemies[k].boss) {
                            struct ss_enemy e = g->enemies[k];
                            REMOVE(g->enemies, g->nenemies, k);
                            corpse(g, e.kind, e.x + 7, e.y + 8, n, 5);
                        }
                }
                break;
            }
            if (b->type == SS_BOMB && !b->env) {
                if (b->launch <= 0 && b->life > 0.3f)
                    b->vx = b->x >= px ? 90.0f : -90.0f;
                continue;
            }
            if (b->launch > 0 && b->ntrapped == 0)
                continue;
            if (b->ntrapped == 0 && b->life < 0.3f)
                continue;
            if (b->ntrapped > 0) {
                if (b->life < 0.15f)
                    continue;
                if (p->vy > -60)
                    p->vy = -130;
            }
            g->chain[n] = 0;
            pop(g, i, n);
            break;
        }
    }
    separate(g);
}

static void
calm(struct ss_game *g)
{
    g->pm.active = g->skull.active = false;
    g->hurry = false;
    g->stage_t = ss_min(g->stage_t, SS_HURRY_AT - 16);
    g->nshots = 0;
    ev(g, SS_EV_HURRY_MODE, 0);
}

static void
hurt_player(struct ss_game *g, int id)
{
    struct ss_player *p = &g->players[id];
    if (p->invuln > 0 || p->dead > 0 || p->lives <= 0 || p->carried || g->state != SS_ST_PLAYING)
        return;
    if (p->shield) {
        p->shield = false;
        p->invuln = 1.8f;
        g->hitstop = 0.07f;
        g->shake = 5;
        ev(g, SS_EV_BOUNCE, 0);
        ev2(g, SS_EV_RUMBLE, id, 160);
        wave(g, p->x + p->w / 2, p->y + p->h / 2, 8, 40, C_ICE, 0.35f);
        floating(g, p->x + 7, p->y - 8, "SHIELD!", C_ICE, true);
        calm(g);
        return;
    }
    g->stage_damaged = true;
    g->combo[id] = 0;
    g->combo_t[id] = 0;
    if (p->hits > 1) {
        p->hits--;
        p->invuln = SS_HIT_SAFE;
        p->anim = SS_AN_HURT;
        p->anim_t = 0;
        p->anim_lock = 0.4f;
        p->vy = -150;
        p->on_ground = false;
        p->burst = 0;
        p->winded = 0;
        p->blow_cooldown = ss_min(p->blow_cooldown, SS_BLOW_WAIT);
        g->hitstop = 0.07f;
        g->shake = 5;
        ev(g, SS_EV_BOUNCE, 0);
        ev2(g, SS_EV_RUMBLE, id, 190);
        burst(g, p->x + p->w / 2, p->y + p->h / 2, C_ROSE, 10);
        floating(g, p->x + 7, p->y - 8, "OUCH! ONE MORE...", C_ROSE, true);
        if (g->skull.active || g->pm.active)
            calm(g);
        return;
    }
    p->hits = SS_HITS;
    p->lives--;
    p->dead = 1.2f;
    p->anim = SS_AN_HURT;
    p->anim_t = 0;
    p->vx = (float)(-p->facing * 60);
    p->vy = -170;
    {
        bool *const power[4] = {&p->range, &p->fast, &p->rapid, &p->shoe};
        int held[4], n = 0;
        for (int i = 0; i < 4; i++)
            if (*power[i])
                held[n++] = i;
        int keep = n ? held[irand(g, n)] : -1;
        strip_powers(p);
        if (keep >= 0)
            *power[keep] = true;
    }
    g->hitstop = 0.09f;
    g->shake = 7;
    ev(g, SS_EV_HURT, 0);
    ev2(g, SS_EV_RUMBLE, id, 230);
    burst(g, p->x + p->w / 2, p->y + p->h / 2, C_ROSE, 18);

    if (g->lava_speed > 0) {
        g->lava_y = SS_RISE_FLOOR;
        g->lava_wait = SS_RISE_AGAIN;
    }

    for (int i = 0; i < g->nenemies; i++)
        g->enemies[i].angry = false;
    calm(g);
}

static void
burn_wizard(struct ss_game *g, int id)
{
    struct ss_player *p = &g->players[id];
    int row = ss_ifloor((p->y + p->h + 1) / SS_TILE), mid = ss_ifloor((p->x + p->w / 2) / SS_TILE), left = -1, right = -1;
    for (int k = 1; k < SS_COLS; k++) {
        if (left < 0 && floor_ok(g, mid - k, row))
            left = k;
        if (right < 0 && floor_ok(g, mid + k, row))
            right = k;
    }
    int dir = right < 0 ? -1 : left < 0 ? 1 : left <= right ? -1 : 1;
    g->lava_hit = true;
    hurt_player(g, id);
    if (p->dead > 0)
        return;
    p->vy = SS_LAVA_LEAP;
    p->vx = (float)dir * 100;
    p->y -= 2;
    p->on_ground = false;
    p->anim = SS_AN_HURT;
    p->anim_t = 0;
    p->anim_lock = 0.4f;
    burst(g, p->x + p->w / 2, p->y + p->h, C_FIRE, 10);
    burst(g, p->x + p->w / 2, p->y + p->h, C_FLAME, 6);
    ev(g, SS_EV_FIRE, 0);
}

static void
update_players(struct ss_game *g, float dt)
{
    for (int id = 0; id < 2; id++) {
        struct ss_player *p = &g->players[id];
        struct ss_input const *in = &g->in[id];
        if (!p->active)
            continue;
        if (p->dead > 0) {
            p->dead -= dt;
            p->anim = SS_AN_HURT;
            p->anim_t += dt * 10;
            p->vy = ss_min(220, p->vy + SS_GRAVITY * dt);
            p->x = ss_clamp(p->x + p->vx * dt, SS_TILE, SS_LW - SS_TILE - p->w);
            p->y += p->vy * dt;
            if (p->dead <= 0 && p->lives > 0) {
                place_player(g, id);
                ev(g, SS_EV_RESPAWN, id);
                p->invuln = 2.2f;
                burst(g, p->x + 7, p->y + 10, C_VIOLET, 14);
            }
            continue;
        }
        if (p->lives <= 0)
            continue;
        if (p->invuln > 0) p->invuln = ss_max(0, p->invuln - dt);
        if (p->magnet_t > 0) p->magnet_t = ss_max(0, p->magnet_t - dt);
        if (p->double_t > 0) p->double_t = ss_max(0, p->double_t - dt);
        if (p->blow_cooldown > 0) p->blow_cooldown = ss_max(0, p->blow_cooldown - dt);
        if (p->winded > 0) p->winded = ss_max(0, p->winded - dt);
        if (p->dry_t > 0) p->dry_t = ss_max(0, p->dry_t - dt);
        if (p->burst > 0 && (p->burst_t -= dt) <= 0) {
            p->burst--;
            p->burst_t += SS_BURST_BACK;
        }
        if (p->anim_lock > 0) p->anim_lock = ss_max(0, p->anim_lock - dt);
        p->scale_x += (1 - p->scale_x) * ss_min(1, dt * 14);
        p->scale_y += (1 - p->scale_y) * ss_min(1, dt * 14);

        float speed = p->shoe || (g->bonus && g->bonus_kind == SS_TREASURY) ? SS_RUN_SHOE : SS_RUN;
        bool glass = p->on_ground && on_glass(g, p->x, p->w, p->y + p->h);
        float grip = glass ? ss_min(1, dt * 3.2f) : 1;
        if (in->left && !in->right) {
            p->vx += (-speed - p->vx) * grip;
            p->facing = -1;
        } else if (in->right && !in->left) {
            p->vx += (speed - p->vx) * grip;
            p->facing = 1;
        } else {
            p->vx *= ss_pow(glass ? 0.12f : 0.0001f, dt);
            if (ss_fabs(p->vx) < 4)
                p->vx = 0;
        }

        bool const press = in->blow_pressed || in->special_pressed;
        if (p->dry_off > 0)
            p->dry_off -= dt;
        if (press && p->carried)
            ;
        else if (press && p->blow_cooldown <= 0)
            blow(g, id, in->special_pressed);
        else if (press && p->winded > 0) {
            p->dry_t = 0.3f;
            ev(g, SS_EV_DRY, 0);
        }
        if (p->carried)
            continue;

        p->coyote = p->on_ground ? 0.085f : ss_max(0, p->coyote - dt);
        p->jump_buffer = in->jump_pressed ? 0.11f : ss_max(0, p->jump_buffer - dt);
        if (p->jump_buffer > 0 && p->coyote > 0) {
            p->vy = SS_JUMP;
            p->on_ground = false;
            p->coyote = p->jump_buffer = 0;
            p->scale_x = 0.9f;
            p->scale_y = 1.1f;
            ev(g, SS_EV_JUMP, 0);
        }
        if (!in->jump_held && p->vy < -100)
            p->vy *= 0.91f;

        p->vy = ss_min(SS_FALL_MAX, p->vy + SS_GRAVITY * dt);
        p->x += p->vx * dt;
        collide_x(g, &p->x, p->y, p->w, p->h, &p->vx);
        float pb = p->y + p->h;
        bool was = p->on_ground;
        p->y += p->vy * dt;
        collide_y(g, p->x, &p->y, p->w, p->h, &p->vy, &p->on_ground, pb);
        if (!was && p->on_ground) {
            p->scale_x = 1.1f;
            p->scale_y = 0.9f;
        }
        wrap(&p->y, p->h);
        if (p->on_ground && over_lava(g, p->x, p->w, p->y + p->h))
            burn_wizard(g, id);

        if (p->anim_lock <= 0) {
            if (!p->on_ground) {
                p->anim = SS_AN_JUMP;
                p->anim_t = p->vy < -170 ? 2 : p->vy < -60 ? 3 : p->vy < 60 ? 4 : p->vy < 150 ? 5 : 6;
            } else if (ss_fabs(p->vx) > 12) {
                if (p->anim != SS_AN_RUN)
                    p->anim_t = 0;
                p->anim = SS_AN_RUN;
                p->anim_t += dt * (p->shoe ? 20 : 15);
            } else {
                if (p->anim != SS_AN_IDLE)
                    p->anim_t = 0;
                p->anim = SS_AN_IDLE;
                p->anim_t += dt * 7;
            }
        } else
            p->anim_t += dt * 28;
    }
}

static void
update_sea(struct ss_game *g, float dt)
{
    if (g->level.flip && (g->cur_t += dt) > 6.0f) {
        g->cur_t = 0;
        g->cur_dir = -g->cur_dir;
    }
    if (g->ink_t > 0)
        g->ink_t -= dt;
    if (g->level.tentacles && (g->tent_t -= dt) <= 0) {
        g->tent_t = 4.2f;
        int who = g->players[1].active && g->players[1].lives > 0 && (g->players[0].lives <= 0 || frand(g) < 0.5f) ? 1 : 0;
        for (int k = 0; k < 2; k++)
            if (g->tent[k].t <= 0 && g->tent[k].up <= 0) {
                g->tent[k].x = ss_clamp(g->players[who].x + 7, SS_TILE + 12, SS_LW - SS_TILE - 12);
                g->tent[k].t = 1.2f;
                break;
            }
    }
    for (int id = 0; id < 2; id++) {
        struct ss_player *p = &g->players[id];
        if (!p->active || p->dead > 0 || p->lives <= 0 || p->carried)
            continue;
        float cv = current_at(g, p->x + p->w / 2, p->y + p->h / 2) * 0.55f;
        if (cv != 0) {
            p->x += cv * dt;
            collide_x(g, &p->x, p->y, p->w, p->h, &cv);
        }
        if (in_vent(g, p->x + p->w / 2, p->y + p->h)) {
            p->vy = ss_max(-165.0f, p->vy - 1300 * dt);
            p->on_ground = false;
        }
        for (int i = 0; i < g->level.nclam; i++) {
            float cx = g->level.clam[i].x, cy = g->level.clam[i].y;
            if (ss_clam_open(g, i) && p->x + p->w > cx && p->x < cx + 26 && p->y + p->h > cy - 24 && p->y < cy) {
                g->clam[i].got = true;
                add_score(g, id, 3000);
                ev(g, SS_EV_PICKUP, 0);
                floating(g, cx + 4, cy - 30, "PEARL! 3000", C_WHITE, true);
                burst(g, cx + 13, cy - 12, C_WHITE, 14);
            }
        }
    }
    for (int i = 0; i < g->level.nclam; i++)
        g->clam[i].t += dt;
    for (int k = 0; k < 2; k++) {
        if (g->tent[k].t > 0) {
            if ((g->tent[k].t -= dt) <= 0) {
                g->tent[k].up = 0.6f;
                shake(g, 5);
                burst(g, g->tent[k].x, SS_LH - SS_TILE, C_ROSE, 10);
            }
        } else if (g->tent[k].up > 0) {
            g->tent[k].up -= dt;
            float tall = 110 * ss_max(0, ss_min(ss_min(1, (0.6f - g->tent[k].up) / 0.12f), g->tent[k].up / 0.15f));
            for (int id = 0; id < 2; id++) {
                struct ss_player const *p = &g->players[id];
                if (p->active && p->x + p->w > g->tent[k].x - 11 && p->x < g->tent[k].x + 11 && p->y + p->h > SS_LH - SS_TILE - tall)
                    hurt_player(g, id);
            }
        }
    }
}

static int
geyser_state(struct ss_game const *g, int i)
{
    if (g->geyser[i].off > 0)
        return 0;
    float at = ss_mod(g->geyser[i].t, SS_GEYSER_PERIOD);
    return at < SS_GEYSER_QUIET ? 0 : at < SS_GEYSER_QUIET + SS_GEYSER_WARN ? 1 : 2;
}

int
ss_geyser_state(struct ss_game const *g, int i)
{
    return g->level.geysers && i < g->level.nvent ? geyser_state(g, i) : 0;
}

static void
shut_geysers(struct ss_game *g, float x, float y)
{
    if (!g->level.geysers)
        return;
    for (int i = 0; i < g->level.nvent; i++)
        if (ss_fabs(x - g->level.vent[i].x) < 40 && y < g->level.vent[i].y + 8 && y > g->level.vent[i].y - SS_GEYSER_H - 24 && g->geyser[i].off <= 0) {
            g->geyser[i].off = SS_GEYSER_OFF;
            burst(g, g->level.vent[i].x, g->level.vent[i].y - 10, C_PALE, 14);
            wave(g, g->level.vent[i].x, g->level.vent[i].y - 8, 6, 36, C_WATER, 0.3f);
            floating(g, g->level.vent[i].x, g->level.vent[i].y - 36, "PUT OUT", C_PALE, false);
        }
}

static struct ss_player const *target(struct ss_game const *g, float x, float y);

static void
update_geysers(struct ss_game *g, float dt)
{
    if (!g->level.geysers)
        return;
    for (int i = 0; i < g->level.nvent; i++) {
        if (g->geyser[i].off > 0) {
            g->geyser[i].off -= dt;
            if (g->geyser[i].off <= 0)
                g->geyser[i].t = 0;
            continue;
        }
        if (g->lava_speed > 0 && g->level.vent[i].y > g->lava_y + 4)
            continue;
        int before = (int)geyser_state(g, i);
        g->geyser[i].t += dt;
        int now = geyser_state(g, i);
        float x = g->level.vent[i].x, base = g->level.vent[i].y;
        if (now == 1 && before == 0)
            ev(g, SS_EV_HISS, 0);
        if (now == 1 && ((int)(g->geyser[i].t * 30)) % 3 == 0)
            burst(g, x + (frand(g) - 0.5f) * 10, base - 2, C_FIRE, 1);
        if (now != 2)
            continue;
        if (before != 2) {
            ev(g, SS_EV_FIRE, 0);
            shake(g, 3);
        }
        float const at = ss_mod(g->geyser[i].t, SS_GEYSER_PERIOD) - (SS_GEYSER_QUIET + SS_GEYSER_WARN),
                    span = SS_GEYSER_PERIOD - SS_GEYSER_QUIET - SS_GEYSER_WARN;
        float const h = SS_GEYSER_H * ss_clamp(at / 0.18f, 0, 1) * (0.55f + 0.45f * ss_clamp((span - at) / 0.25f, 0, 1));
        if (((int)(g->geyser[i].t * 40)) % 2 == 0)
            burst(g, x + (frand(g) - 0.5f) * 14, base - frand(g) * h, C_FLAME, 1);
        for (int id = 0; id < 2; id++) {
            struct ss_player *p = &g->players[id];
            if (p->active && p->dead <= 0 && p->lives > 0 && ss_fabs(p->x + p->w / 2 - x) < 10 && p->y + p->h > base - h && p->y < base) {
                bool const open = p->invuln <= 0;
                if (open)
                    hurt_player(g, id);
                if (open && p->dead <= 0) {
                    p->vy = SS_LAVA_LEAP;
                    p->on_ground = false;
                }
            }
        }
        for (int k = g->nenemies - 1; k >= 0; k--) {
            struct ss_enemy const *e = &g->enemies[k];
            if (!e->boss && !inert(e) && !immune(e, SS_EL_FIRE) && ss_fabs(e->x + e->w / 2 - x) < 11 && e->y + e->h > base - h && e->y < base)
                kill_enemy(g, k, (int)(target(g, e->x, e->y) - g->players), C_FIRE);
        }
        for (int k = 0; k < g->norbs; k++) {
            struct ss_orb *b = &g->orbs[k];
            if (ss_fabs(b->x - x) < 14 && b->y > base - h - 10 && b->y < base + 4 && b->type != SS_BOMB) {
                float ny = b->y - 150 * dt;
                if (ny > SS_TILE + b->radius + 3 && !solid(g, ss_ifloor(b->x / SS_TILE), ss_ifloor((ny - b->radius) / SS_TILE)))
                    b->y = ny;
            }
        }
    }
}

static void
update_icicles(struct ss_game *g, float dt)
{
    for (int i = 0; i < g->level.nicicle; i++) {
        float x = g->level.icicle[i].x, top = g->level.icicle[i].y;
        if (g->icicle[i].gone > 0) {
            g->icicle[i].gone -= dt;
            continue;
        }
        if (g->icicle[i].shake > 0) {
            g->icicle[i].shake = ss_max(0, g->icicle[i].shake - dt);
            if (g->icicle[i].shake <= 0)
                g->icicle[i].v = 40;
            continue;
        }
        if (g->icicle[i].v <= 0) {
            for (int id = 0; id < 2; id++) {
                struct ss_player const *p = &g->players[id];
                if (p->active && p->dead <= 0 && p->lives > 0 && ss_fabs(p->x + p->w / 2 - x) < 14 && p->y > top &&
                    p->y - top < 170) {
                    bool clear = true;
                    for (int r = ss_ifloor(top / SS_TILE); r <= ss_ifloor(p->y / SS_TILE); r++)
                        clear &= !tile(g, ss_ifloor(x / SS_TILE), r);
                    if (clear) {
                        g->icicle[i].shake = SS_ICICLE_WARN;
                        g->icicle[i].who = id;
                    }
                }
            }
            continue;
        }
        g->icicle[i].v = ss_min(260, g->icicle[i].v + SS_GRAVITY * dt);
        g->icicle[i].drop += g->icicle[i].v * dt;
        float tip = top + 22 + g->icicle[i].drop;
        for (int id = 0; id < 2; id++) {
            struct ss_player const *p = &g->players[id];
            if (p->active && p->dead <= 0 && p->lives > 0 && ss_fabs(p->x + p->w / 2 - x) < 10 && tip > p->y && tip - 18 < p->y + p->h)
                hurt_player(g, id);
        }
        for (int k = g->nenemies - 1; k >= 0; k--) {
            struct ss_enemy const *e = &g->enemies[k];
            if (!e->boss && !inert(e) && ss_fabs(e->x + e->w / 2 - x) < 11 && tip > e->y && tip - 18 < e->y + e->h)
                kill_enemy(g, k, g->icicle[i].who, C_WHITE);
        }
        int row = ss_ifloor(tip / SS_TILE);
        if (tile(g, ss_ifloor(x / SS_TILE), row) != 0 || tip > SS_LH) {
            burst(g, x, ss_min(tip, (float)SS_LH), g->level.world == 3 || g->level.geysers ? C_FLAME : C_SKY, 12);
            ev(g, SS_EV_ICE, 0);
            g->icicle[i].v = g->icicle[i].drop = 0;
            g->icicle[i].gone = g->level.boss ? 1e9f : SS_ICICLE_BACK;
        }
    }
}

int
ss_gust(struct ss_game const *g, bool *blowing)
{
    float const calm = g->level.blizzard ? 3.0f : SS_GUST_CALM, blow = g->level.blizzard ? 2.8f : SS_GUST_BLOW;
    float const period = calm + SS_GUST_WARN + blow;
    float at = ss_mod(g->stage_t, period);
    *blowing = false;
    if (!g->level.gust || g->bonus || at < calm)
        return 0;
    *blowing = at >= calm + SS_GUST_WARN;
    return (int)(g->stage_t / period) % 2 ? -1 : 1;
}

static void
update_frost(struct ss_game *g, float dt)
{
    for (int id = 0; id < 2; id++) {
        struct ss_player const *p = &g->players[id];
        if (!p->active || p->dead > 0 || p->lives <= 0 || !p->on_ground)
            continue;
        int row = ss_ifloor((p->y + p->h + 1) / SS_TILE);
        for (int c = ss_ifloor((p->x + 2) / SS_TILE); c <= ss_ifloor((p->x + p->w - 2) / SS_TILE); c++)
            if (tile(g, c, row) == 4 && g->crack[row][c] == 0) {
                g->crack[row][c] = SS_CRACK_TIME;
                burst(g, (float)(c * SS_TILE + 8), (float)(row * SS_TILE + 4), C_WHITE, 3);
            }
    }
    for (int r = 0; r < SS_ROWS; r++)
        for (int c = 0; c < SS_COLS; c++) {
            if (g->crack[r][c] > 0) {
                g->crack[r][c] -= dt;
                if (g->crack[r][c] <= 0) {
                    g->grid[r][c] = 0;
                    g->crack[r][c] = -SS_CRACK_BACK;
                    burst(g, (float)(c * SS_TILE + 8), (float)(r * SS_TILE + 6), g->level.world == 3 || g->level.geysers ? C_FLAME : C_SKY, 5);
                    ev(g, g->level.world >= 3 ? SS_EV_BOUNCE : SS_EV_ICE, 0);
                }
            } else if (g->crack[r][c] < 0) {
                g->crack[r][c] += dt;
                if (g->crack[r][c] >= 0) {
                    if (g->grid[r][c] == 0 && !tile_occupied(g, c, r)) {
                        g->grid[r][c] = 4;
                        g->crack[r][c] = 0;
                    } else
                        g->crack[r][c] = -0.2f;
                }
            }
            if (g->frost[r][c] > 0 && (g->frost[r][c] -= dt) <= 0 && g->grid[r][c] == 3)
                g->grid[r][c] = 2;
        }
    bool blowing;
    int dir = ss_gust(g, &blowing);
    if (!dir || !blowing)
        return;
    for (int id = 0; id < 2; id++) {
        struct ss_player *p = &g->players[id];
        if (!p->active || p->dead > 0 || p->lives <= 0 || p->carried)
            continue;
        float v = (float)dir * (g->level.blizzard ? 46.0f : 34.0f);
        p->x += v * dt;
        collide_x(g, &p->x, p->y, p->w, p->h, &v);
    }
    for (int i = 0; i < g->norbs; i++) {
        struct ss_orb *b = &g->orbs[i];
        float nx = b->x + (float)dir * (g->level.blizzard ? 96.0f : 70.0f) * dt;
        if (!solid(g, ss_ifloor((nx + (float)dir * b->radius * 0.8f) / SS_TILE), ss_ifloor(b->y / SS_TILE)))
            b->x = nx;
    }
}

static bool
touches(struct ss_player const *p, struct ss_enemy const *e)
{
    float pad = e->boss ? 7 : 3;
    return p->x + 2 < e->x + e->w - pad && p->x + p->w - 2 > e->x + pad && p->y + 3 < e->y + e->h - pad &&
           p->y + p->h - 2 > e->y + pad;
}

static struct ss_player const *
target(struct ss_game const *g, float x, float y)
{
    struct ss_player const *best = &g->players[0];
    float d = 1e9f;
    for (int i = 0; i < 2; i++) {
        struct ss_player const *p = &g->players[i];
        if (!p->active || p->lives <= 0 || p->dead > 0)
            continue;
        float k = ss_fabs(p->x - x) + ss_fabs(p->y - y) * 1.5f;
        if (k < d) {
            d = k;
            best = p;
        }
    }
    return best;
}

static bool
ledge_above(struct ss_game const *g, struct ss_enemy const *e)
{
    int col = ss_ifloor((e->x + e->w / 2) / SS_TILE), feet = ss_ifloor((e->y + e->h + 1) / SS_TILE);
    return feet >= 4 && walkable(g, col, feet - 3) && !solid(g, col, feet - 1) && !solid(g, col, feet - 2);
}

static bool
landing_ahead(struct ss_game const *g, struct ss_enemy const *e)
{
    int col = ss_ifloor((e->x + e->w / 2) / SS_TILE), feet = ss_ifloor((e->y + e->h + 1) / SS_TILE);
    for (int k = 2; k <= 5; k++)
        if (floor_ok(g, col + e->facing * k, feet))
            return true;
    return false;
}

static float
dash(struct ss_enemy const *e, float speed)
{
    return ss_min(speed, e->angry ? SS_DASH_ANGRY : SS_DASH_CALM);
}

static void
walker(struct ss_game *g, struct ss_enemy *e, float dt, struct ss_player const *t, float mult)
{
    float speed = k_speed[e->kind] * mult;
    float dx = t->x - e->x, dy = t->y + 20 - (e->y + e->h);
    float was_vx = e->vx;
    e->ai_t -= dt;
    e->attack_t -= dt;

    if (e->kind == SS_IMP && e->on_ground && e->attack_t <= 0 && ss_fabs(e->vx) > 12) {
        e->attack_t = e->angry ? 0.32f : 0.5f;
        if (g->nember < SS_MAX_EMBERS)
            g->ember[g->nember++] = (typeof(g->ember[0])){e->x + e->w / 2 - (float)e->facing * 3, e->y + e->h, SS_EMBER_TIME};
    }

    if (e->kind == SS_SPITTER) {
        if (e->telegraph > 0) {
            e->telegraph -= dt;
            e->vx = 0;
            if (e->telegraph <= 0) {
                e->telegraph = 0;
                ev(g, SS_EV_SPIT, 0);
                shoot(g, e->x + e->w / 2 + e->facing * 9, e->y + 8, (float)e->facing * 140 * (e->angry ? 1.35f : 1), 0, 5, 2.6f,
                      true, SS_SHOT_FIREBALL, 0);
            }
            goto physics;
        }
        if (e->on_ground && e->attack_t <= 0 && ss_fabs(dy) < 14 && ss_fabs(dx) < 260) {
            e->facing = dx >= 0 ? 1 : -1;
            e->telegraph = e->angry ? 0.34f : 0.5f;
            e->attack_t = e->angry ? 1.5f : 2.5f;
            goto physics;
        }
    }
    if (e->kind == SS_EEL) {
        if (e->telegraph > 0) {
            e->telegraph -= dt;
            e->vx = 0;
            if (((int)(e->telegraph * 40)) % 3 == 0)
                burst(g, e->x + e->w / 2 + (frand(g) - 0.5f) * 90, e->y + e->h - 1, C_GOLD, 1);
            if (e->telegraph <= 0) {
                e->telegraph = 0;
                e->charge = SS_EEL_SHOCK;
                ev(g, SS_EV_ZAP, 0);
                shake(g, 3);
            }
            goto physics;
        }
        if (e->charge > 0) {
            e->charge -= dt;
            e->vx = 0;
            if (((int)(e->charge * 50)) % 2 == 0)
                burst(g, e->x + e->w / 2 + (frand(g) - 0.5f) * 110, e->y + e->h - 1, C_WHITE, 1);
            goto physics;
        }
        if (e->on_ground && e->attack_t <= 0 && ss_fabs(dy) < 14 && ss_fabs(dx) < 110) {
            e->facing = dx >= 0 ? 1 : -1;
            e->telegraph = e->angry ? SS_EEL_WARN * 0.7f : SS_EEL_WARN;
            e->attack_t = e->angry ? 2.6f : 3.6f;
            goto physics;
        }
    }
    if (e->kind == SS_SNOWLING || e->kind == SS_PENGUIN) {
        if (e->telegraph > 0) {
            e->telegraph -= dt;
            e->vx = 0;
            if (e->telegraph <= 0) {
                e->telegraph = 0;
                e->charge = e->kind == SS_SNOWLING ? 1.2f : 2.5f;
            }
            goto physics;
        }
        if (e->charge > 0) {
            e->charge -= dt;
            e->vx = (float)e->facing * dash(e, speed * (e->kind == SS_SNOWLING ? 2.5f : 2.9f));
            int ahead = ss_ifloor((e->x + e->w / 2 + e->facing * 9) / SS_TILE), feet = ss_ifloor((e->y + e->h + 1) / SS_TILE);
            if (e->kind == SS_PENGUIN && e->on_ground && !floor_ok(g, ahead, feet)) {
                e->charge = 0;
                e->facing = -e->facing;
                e->vx = 0;
            }
            goto physics;
        }
        if (e->on_ground && e->attack_t <= 0 && ss_fabs(dy) < 12 && ss_fabs(dx) < (e->kind == SS_SNOWLING ? 150 : 260)) {
            e->facing = dx >= 0 ? 1 : -1;
            e->telegraph = e->angry ? 0.35f : 0.55f;
            e->attack_t = e->angry ? 2.4f : 3.4f;
            goto physics;
        }
    }
    if (e->kind == SS_CRAB) {
        if (e->charge > 0) {
            e->charge -= dt;
            speed = e->charge > SS_CRAB_RUSH ? 0 : dash(e, speed * 2.7f);
        } else if (e->on_ground && e->attack_t <= 0 && ss_fabs(dy) < 12 && ss_fabs(dx) < 220) {
            e->facing = dx >= 0 ? 1 : -1;
            e->charge = SS_CRAB_CHARGE;
            e->attack_t = 2.95f;
        }
    }

    if (e->on_ground) {
        e->leaping = false;
        if (e->kind == SS_SHROOM) {
            if (e->ai_t <= 0) {
                if (frand(g) < 0.65f)
                    e->facing = dx >= 0 ? 1 : -1;
                bool high = dy < -20 && ledge_above(g, e);
                e->vy = high ? SS_JUMP * 1.02f : -190.0f - frand(g) * 40;
                e->on_ground = false;
                e->leaping = true;
                e->ai_t = e->angry ? 0.08f : 0.3f;
            }
            e->vx = 0;
        } else {
            if (e->ai_t <= 0 && e->charge <= 0) {
                e->ai_t = (e->angry ? 0.35f : 0.65f) + frand(g) * 0.7f;
                if (dy < -20 && ledge_above(g, e)) {
                    e->vy = SS_JUMP;
                    e->on_ground = false;
                } else if (dy > 24) {
                    int col = ss_ifloor((e->x + e->w / 2) / SS_TILE), feet = ss_ifloor((e->y + e->h + 1) / SS_TILE);
                    float roll = frand(g);
                    if (tile(g, col, feet) >= 2 && tile(g, col, feet) <= 4 && roll < 0.24f) {
                        e->y += 5.5f;
                        e->on_ground = false;
                    } else if (ledge_above(g, e) && roll > 0.84f) {
                        e->vy = SS_JUMP;
                        e->on_ground = false;
                    }
                } else if (dy < -20 ? frand(g) < 0.45f : frand(g) < 0.8f)
                    e->facing = dx >= 0 ? 1 : -1;
            }
            e->vx = e->on_ground ? (float)e->facing * speed : 0;
            int ahead = ss_ifloor((e->x + e->w / 2 + e->facing * 9) / SS_TILE), feet = ss_ifloor((e->y + e->h + 1) / SS_TILE);
            if (e->on_ground && !floor_ok(g, ahead, feet)) {
                if (dy < 10 && landing_ahead(g, e) && frand(g) < 0.75f) {
                    e->vy = -185;
                    e->leaping = true;
                    e->on_ground = false;
                    e->vx = (float)e->facing * dash(e, speed * 2.1f);
                } else if (dy <= 10 && frand(g) < 0.5f) {
                    e->facing = -e->facing;
                    e->vx = -e->vx;
                    was_vx = e->vx;
                    e->x += (float)e->facing * 1.5f;
                }
            }
        }
    } else if (e->leaping)
        e->vx = (float)e->facing * (e->kind == SS_SHROOM ? speed : dash(e, speed * 2.1f));
    else
        e->vx = 0;

    if (e->on_ground && on_glass(g, e->x, e->w, e->y + e->h))
        e->vx = was_vx + (e->vx - was_vx) * ss_min(1, dt * 3.2f);
    else if (e->kind == SS_SNOWLING && e->on_ground && e->charge <= 0) {
        float beat = ss_mod(e->phase, 4);
        e->vx = beat >= 1 && beat < 2 ? 0 : (float)e->facing * speed * 4 / 3;
    }
physics:
    e->vy = ss_min(e->leaping && e->vy < 0 ? 400.0f : 112.0f * mult, e->vy + SS_GRAVITY * dt);
    if (e->vx != 0) {
        e->x += e->vx * dt;
        if (collide_x(g, &e->x, e->y, e->w, e->h, &e->vx)) {
            e->facing = -e->facing;
            e->charge = 0;
        }
    }
    float pb = e->y + e->h;
    e->y += e->vy * dt;
    collide_y(g, e->x, &e->y, e->w, e->h, &e->vy, &e->on_ground, pb);
    if (e->y > SS_LH + 4) {
        e->facing = t->x > e->x ? 1 : -1;
        e->leaping = true;
    }
    wrap(&e->y, e->h);
}

static bool in_stone(struct ss_game const *g, struct ss_enemy const *e, float y);

static void
frost_wisp(struct ss_game *g, struct ss_enemy *e, float dt, struct ss_player const *t, float mult)
{
    float s = k_speed[SS_WISP] * mult;
    e->attack_t -= dt;
    if (e->telegraph > 0) {
        e->telegraph -= dt;
        if (e->telegraph <= 0) {
            e->telegraph = 0;
            int col = ss_ifloor((e->x + e->w / 2) / SS_TILE);
            for (int row = ss_ifloor((e->y + e->h) / SS_TILE); row < SS_ROWS - 1; row++) {
                if (!tile(g, col, row))
                    continue;
                bool iced = false;
                for (int c = col - 2; c <= col + 2; c++)
                    if (c >= 0 && c < SS_COLS && (tile(g, c, row) == 2 || (g->frost[row][c] > 0 && g->grid[row][c] == 3))) {
                        iced = true;
                        g->grid[row][c] = 3;
                        g->frost[row][c] = SS_FROST_TIME;
                        burst(g, (float)(c * SS_TILE + 8), (float)(row * SS_TILE), C_ICE, 4);
                    }
                if (iced)
                    ev(g, SS_EV_ICE, 0);
                break;
            }
        }
        return;
    }
    if (e->attack_t <= 0) {
        e->telegraph = e->angry ? 0.4f : 0.6f;
        e->attack_t = e->angry ? 3.0f : 4.5f;
    }
    float dx = t->x - e->x, dy = t->y - e->y, d = ss_max(1, ss_hypot(dx, dy));
    e->facing = dx >= 0 ? 1 : -1;
    e->vx = dx / d * s;
    float nx = e->x + e->vx * dt;
    if (!solid(g, ss_ifloor((nx + (e->vx > 0 ? e->w : 0)) / SS_TILE), ss_ifloor((e->y + 8) / SS_TILE)))
        e->x = nx;
    float ny = ss_clamp(e->y + (dy / d * s + ss_sin(e->phase * 0.6f) * 18) * dt, SS_TILE + 2, SS_LH - SS_TILE - e->h - 1);
    if (!in_stone(g, e, ny))
        e->y = ny;
}

static void
leaper(struct ss_game *g, struct ss_enemy *e, float dt, struct ss_player const *t, float mult)
{
    int home_row = ss_ifloor((e->home_y + 1) / SS_TILE), col = ss_ifloor((e->x + e->w / 2) / SS_TILE);
    int l = col, r = col;
    while (l > 1 && tile(g, l - 1, home_row) == 6)
        l--;
    while (r < SS_COLS - 2 && tile(g, r + 1, home_row) == 6)
        r++;
    float const min_x = (float)(l * SS_TILE) + 1, max_x = (float)((r + 1) * SS_TILE) - e->w - 1;
    if (e->hidden) {
        if (tile(g, col, home_row) != 6) {
            e->hidden = false;
            e->leaping = false;
            e->vy = 0;
            return;
        }
        e->y = e->home_y - e->h;
        if (e->telegraph > 0) {
            e->telegraph -= dt;
            if (e->telegraph <= 0) {
                e->telegraph = 0;
                e->hidden = false;
                e->leaping = true;
                e->vy = (-205.0f - frand(g) * 40) * 0.71f;
                if (!g->hinted_leaper) {
                    g->hinted_leaper = true;
                    floating(g, e->x + e->w / 2, e->home_y - 70, "BUBBLE IT, THEN POP IT!", C_PALE, true);
                }
                float want = (t->x - e->x) * 0.7f;
                e->vx = ss_clamp(want, -95.0f, 95.0f);
                e->facing = e->vx >= 0 ? 1 : -1;
                burst(g, e->x + e->w / 2, e->home_y, C_FIRE, 10);
                ev(g, SS_EV_FIRE, 0);
            }
            return;
        }
        e->attack_t -= dt;
        if (e->attack_t <= 0) {
            e->telegraph = e->angry ? SS_LEAP_WARN * 0.7f : SS_LEAP_WARN;
            e->attack_t = (e->angry ? 1.6f : 2.6f) + frand(g) * 0.9f;
        }
        return;
    }
    if (e->leaping) {
        e->vy += SS_GRAVITY * 0.5f * dt;
        e->x = ss_clamp(e->x + e->vx * dt, min_x, max_x);
        e->y += e->vy * dt;
        if (e->vy > 0 && e->y + e->h >= e->home_y && tile(g, ss_ifloor((e->x + e->w / 2) / SS_TILE), home_row) == 6) {
            e->hidden = true;
            e->leaping = false;
            e->vx = e->vy = 0;
            e->y = e->home_y - e->h;
            burst(g, e->x + e->w / 2, e->home_y, C_FIRE, 8);
            return;
        }
        if (e->vy > 0 && e->y + e->h >= e->home_y + 4) {
            e->leaping = false;
            e->vx = 0;
        }
        return;
    }
    e->vx = 0;
    e->vy = ss_min(112.0f * mult, e->vy + SS_GRAVITY * dt);
    float pb = e->y + e->h;
    e->y += e->vy * dt;
    collide_y(g, e->x, &e->y, e->w, e->h, &e->vy, &e->on_ground, pb);
    if (e->vy >= 0 && over_lava(g, e->x, e->w, e->y + e->h)) {
        e->home_y = (float)(ss_ifloor((e->y + e->h + 1) / SS_TILE) * SS_TILE);
        e->y = e->home_y - e->h;
        e->hidden = true;
        e->on_ground = false;
        e->vy = 0;
        e->attack_t = 1.6f;
        burst(g, e->x + e->w / 2, e->home_y, C_FIRE, 8);
        return;
    }
    wrap(&e->y, e->h);
}

static void
update_embers(struct ss_game *g, float dt)
{
    for (int i = g->nember - 1; i >= 0; i--) {
        g->ember[i].t -= dt;
        if (g->ember[i].t <= 0) {
            REMOVE(g->ember, g->nember, i);
            continue;
        }
        bool doused = false;
        for (int k = 0; k < g->norbs; k++) {
            struct ss_orb const *b = &g->orbs[k];
            bool cold = b->env ? b->env == SS_ENV_ICE || b->env == SS_ENV_WATER : b->type == SS_ICE || b->type == SS_WATERB;
            doused |= cold && ss_hypot(b->x - g->ember[i].x, b->y - (g->ember[i].y - 5)) < b->radius + 5;
        }
        if (doused) {
            burst(g, g->ember[i].x, g->ember[i].y - 4, C_PALE, 5);
            REMOVE(g->ember, g->nember, i);
            continue;
        }
        if (g->ember[i].t <= 0.2f)
            continue;
        for (int n = 0; n < 2; n++) {
            struct ss_player const *p = &g->players[n];
            if (!p->active || p->dead > 0 || p->lives <= 0 || p->carried)
                continue;
            if (p->x + p->w - 3 > g->ember[i].x - 5 && p->x + 3 < g->ember[i].x + 5 && p->y + p->h > g->ember[i].y - 9 &&
                p->y + 4 < g->ember[i].y)
                hurt_player(g, n);
        }
    }
}

static void
burn_monsters(struct ss_game *g)
{
    for (int i = g->nenemies - 1; i >= 0; i--) {
        struct ss_enemy const *e = &g->enemies[i];
        if (e->boss || e->hidden || e->enter > 0 || e->kind == SS_BATWING || e->kind == SS_WISP || e->kind == SS_JELLY ||
            e->kind == SS_PUFFER || e->kind == SS_ANGLER || ss_element(e->kind) == SS_EL_FIRE || e->leaping || e->vy < 0 || !over_lava(g, e->x, e->w, e->y + e->h))
            continue;
        struct ss_player const *t = target(g, e->x, e->y);
        floating(g, e->x + e->w / 2, e->y - 6, "BURNED!", C_FIRE, false);
        kill_enemy(g, i, (int)(t - g->players), C_FIRE);
    }
}

static void
bat(struct ss_game *g, struct ss_enemy *e, float dt, struct ss_player const *t, float mult)
{
    float s = k_speed[SS_BATWING] * mult;
    e->ai_t -= dt;
    if (e->angry && e->ai_t <= 0) {
        e->ai_t = 1.1f;
        e->vy = (t->y > e->y ? 1.0f : -1.0f);
        e->facing = t->x > e->x ? 1 : -1;
    }
    float vx = (float)e->facing * s * 0.9f, vy = (e->vy >= 0 ? 1.0f : -1.0f) * s * 0.72f;
    float nx = e->x + vx * dt, ny = e->y + vy * dt;
    int cx = ss_ifloor((nx + (vx > 0 ? e->w : 0)) / SS_TILE);
    if (solid(g, cx, ss_ifloor((e->y + e->h / 2) / SS_TILE)))
        e->facing = -e->facing;
    else
        e->x = nx;
    int row_now = ss_ifloor((e->y + (vy > 0 ? e->h : 0)) / SS_TILE), row = ss_ifloor((ny + (vy > 0 ? e->h : 0)) / SS_TILE);
    int mid = ss_ifloor((e->x + e->w / 2) / SS_TILE);
    if (row != row_now && walkable(g, mid, row))
        vy = -vy;
    else
        e->y = ny;
    e->vy = vy;
    e->vx = vx;
    if (e->y < SS_TILE + 2) { e->y = SS_TILE + 2; e->vy = 1; }
    if (e->y > SS_LH - SS_TILE - e->h) { e->y = SS_LH - SS_TILE - e->h; e->vy = -1; }
}

static void
jellyfish(struct ss_game *g, struct ss_enemy *e, float dt, struct ss_player const *t, float mult)
{
    e->vx = (float)e->facing * k_speed[SS_JELLY] * mult;
    float want = (t->y > e->y ? 1.0f : -1.0f) * 24 * mult;
    e->vy += (want - e->vy) * ss_min(1, dt * 1.6f);
    float nx = e->x + e->vx * dt;
    if (solid(g, ss_ifloor((nx + (e->vx > 0 ? e->w : 0)) / SS_TILE), ss_ifloor((e->y + 8) / SS_TILE)))
        e->facing = -e->facing;
    else
        e->x = nx;
    e->y = ss_clamp(e->y + (e->vy + ss_sin(e->phase) * 34) * dt, SS_TILE + 2, SS_LH - SS_TILE - e->h - 1);
}

bool
ss_eel_reaches(struct ss_game const *g, struct ss_enemy const *e, float x)
{
    int from = ss_ifloor((e->x + e->w / 2) / SS_TILE), to = ss_ifloor(x / SS_TILE);
    int feet = ss_ifloor((e->y + e->h + 1) / SS_TILE), step = to > from ? 1 : -1;
    for (int c = from; c != to;) {
        c += step;
        if (!walkable(g, c, feet))
            return false;
    }
    return true;
}

static bool
in_stone(struct ss_game const *g, struct ss_enemy const *e, float y)
{
    int l = ss_ifloor((e->x + 1) / SS_TILE), r = ss_ifloor((e->x + e->w - 1) / SS_TILE);
    int top = ss_ifloor(y / SS_TILE), bottom = ss_ifloor((y + e->h - 0.1f) / SS_TILE);
    return solid(g, l, top) || solid(g, r, top) || solid(g, l, bottom) || solid(g, r, bottom);
}

static void
angler(struct ss_game *g, struct ss_enemy *e, float dt, struct ss_player const *t, float mult)
{
    e->attack_t -= dt;
    if (e->charge > 0) {
        e->charge -= dt;
        float nx = e->x + e->vx * dt, ny = e->y + e->vy * dt;
        if (solid(g, ss_ifloor((nx + (e->vx > 0 ? e->w : 0)) / SS_TILE), ss_ifloor((e->y + 8) / SS_TILE)))
            e->charge = 0;
        else
            e->x = nx;
        ny = ss_clamp(ny, SS_TILE + 2, SS_LH - SS_TILE - e->h - 1);
        if (in_stone(g, e, ny) && !in_stone(g, e, e->y))
            e->charge = 0;
        else
            e->y = ny;
        return;
    }
    if (e->telegraph > 0) {
        e->telegraph -= dt;
        if (e->telegraph <= 0) {
            e->telegraph = 0;
            float dx = t->x + 7 - (e->x + e->w / 2), dy = t->y + 10 - (e->y + e->h / 2), d = ss_max(1, ss_hypot(dx, dy));
            float s = e->angry ? SS_DASH_ANGRY : 175.0f;
            e->vx = dx / d * s;
            e->vy = dy / d * s;
            e->facing = dx >= 0 ? 1 : -1;
            e->charge = 0.65f;
            e->attack_t = e->angry ? 2.2f : 3.2f;
            ev(g, SS_EV_SPIT, 1);
        }
        return;
    }
    float dx = t->x - e->x, dy = t->y - e->y;
    if (e->attack_t <= 0 && ss_hypot(dx, dy) < 190) {
        e->telegraph = 0.7f;
        e->facing = dx >= 0 ? 1 : -1;
        return;
    }
    float s = k_speed[SS_ANGLER] * mult;
    float nx = e->x + (float)e->facing * s * dt;
    if (solid(g, ss_ifloor((nx + (e->facing > 0 ? e->w : 0)) / SS_TILE), ss_ifloor((e->y + 8) / SS_TILE)))
        e->facing = -e->facing;
    else
        e->x = nx;
    if (frand(g) < dt * 0.5f)
        e->facing = dx >= 0 ? 1 : -1;
    float want = (dy > 0 ? 1.0f : -1.0f) * s * 0.45f;
    float ny = ss_clamp(e->y + (want + ss_sin(e->phase * 0.6f) * 16) * dt, SS_TILE + 2, SS_LH - SS_TILE - e->h - 1);
    if (!in_stone(g, e, ny) || in_stone(g, e, e->y))
        e->y = ny;
}

static void
puffer(struct ss_game *g, struct ss_enemy *e, float dt, struct ss_player const *t, float mult)
{
    e->attack_t -= dt;
    float s = k_speed[SS_PUFFER] * mult;
    if (e->telegraph > 0) {
        e->telegraph -= dt;
        if (e->telegraph <= 0) {
            e->telegraph = 0;
            float x = e->x + 7, y = e->y + 8, dx = t->x + 7 - x, dy = t->y + 10 - y, d = ss_max(1, ss_hypot(dx, dy));
            ev(g, SS_EV_SPIT, 1);
            float v = ss_min(105 * mult, e->angry ? SS_SPINE_ANGRY : SS_SPINE_CALM);
            shoot(g, x, y, dx / d * v, dy / d * v, 4, 3.0f, true, SS_SHOT_SPINE, 0);
        }
        return;
    }
    if (e->attack_t <= 0) {
        e->attack_t = (e->angry ? 2.0f : 3.4f) + frand(g);
        e->telegraph = 0.55f;
        e->facing = t->x > e->x ? 1 : -1;
        return;
    }
    float nx = e->x + (float)e->facing * s * dt;
    if (solid(g, ss_ifloor((nx + (e->facing > 0 ? e->w : 0)) / SS_TILE), ss_ifloor((e->y + 8) / SS_TILE)))
        e->facing = -e->facing;
    else
        e->x = nx;
    float want = (t->y - e->y > 0 ? 1.0f : -1.0f) * s * 0.55f;
    e->y = ss_clamp(e->y + (want + ss_sin(e->phase * 0.6f) * 22) * dt, SS_TILE + 2, SS_LH - SS_TILE - e->h - 1);
}

static void
stamp(struct ss_game *g, struct ss_player const *t)
{
    g->level.nicicle = 3;
    for (int k = 0; k < 3; k++) {
        float x = k == 0 ? t->x + t->w / 2 : 40 + frand(g) * (SS_LW - 80);
        g->level.icicle[k].x = ss_clamp(x, SS_TILE + 12, SS_LW - SS_TILE - 12);
        g->level.icicle[k].y = SS_TILE;
        memset(&g->icicle[k], 0, sizeof(g->icicle[k]));
        g->icicle[k].shake = SS_STAMP_WARN;
    }
    shake(g, 8);
    ev(g, SS_EV_ICE, 0);
}

static void
snowball(struct ss_game *g, struct ss_enemy const *b, struct ss_player const *t)
{
    float x = b->x + b->w / 2 + b->facing * 26, feet = b->y + b->h;
    if (ss_fabs(t->y + t->h - feet) < 24)
        shoot(g, x, feet - 10, (float)b->facing * (g->yeti.down ? 138.0f : 108.0f), 0, 10, 4.5f, true, SS_SHOT_SNOWBALL, 0);
    else {
        float const air = 0.9f;
        float hand = b->y + 12, vx = ss_clamp((t->x + t->w / 2 - x) / air, -190, 190);
        float vy = ss_clamp((t->y + t->h - 10 - hand - 0.5f * SS_SNOW_G * air * air) / air, -220, 120);
        shoot(g, x, hand, vx, vy, 10, 6.0f, true, SS_SHOT_SNOWBALL, (int)feet + 8);
    }
    ev(g, SS_EV_SPIT, 0);
}

static void
yeti_do(struct ss_game *g, int act)
{
    g->yeti.act = act;
    g->yeti.t = 0;
    g->yeti.threw = false;
}

static void
yeti(struct ss_game *g, struct ss_enemy *b, float dt, struct ss_player const *t, bool mad)
{
    float const floor_y = SS_LH - SS_TILE;
    float const mid = b->x + b->w / 2, to = t->x + t->w / 2 - mid;
    if (mad && !g->yeti.down) {
        g->yeti.down = true;
        yeti_do(g, SS_YETI_JUMP);
        g->yeti.moves = 0;
        g->yeti.stamp_t = 5.0f;
        g->yeti.leap = ss_clamp(to, -70, 70);
        b->vy = -220;
        b->on_ground = false;
        banner(g, 1.8f, "HERE HE COMES!");
    }
    g->yeti.t += dt;
    b->vx = 0;
    b->telegraph = 0;
    switch (g->yeti.act) {
    case SS_YETI_WALK:
        b->facing = to > 0 ? 1 : -1;
        if (!g->yeti.down) {
            b->vx = ss_fabs(to) > 20 ? (float)b->facing * 22 : 0;
            if (g->yeti.t >= 1.3f)
                yeti_do(g, ++g->yeti.moves % 3 == 0 ? SS_YETI_CROUCH : SS_YETI_THROW);
        } else {
            b->vx = (float)b->facing * 62;
            if ((g->yeti.stamp_t -= dt) <= 0) {
                g->yeti.stamp_t = 6.0f;
                stamp(g, t);
            }
            if (g->yeti.t >= 0.8f) {
                static int const k_next[3] = {SS_YETI_THROW, SS_YETI_WINDUP, SS_YETI_CROUCH};
                yeti_do(g, k_next[g->yeti.moves++ % 3]);
            }
        }
        break;
    case SS_YETI_THROW: {
        float const len = g->yeti.down ? 0.9f : 1.35f;
        if (!g->yeti.threw && g->yeti.t >= len * 0.75f) {
            g->yeti.threw = true;
            snowball(g, b, t);
        }
        if (g->yeti.t >= len)
            yeti_do(g, SS_YETI_WALK);
        break;
    }
    case SS_YETI_CROUCH:
        b->telegraph = 0.1f;
        if (g->yeti.t >= 0.5f) {
            yeti_do(g, SS_YETI_JUMP);
            g->yeti.leap = g->yeti.down ? ss_clamp(to / 1.1f, -125, 125) : 0;
            b->vy = g->yeti.down ? -320 : -210;
            b->on_ground = false;
            ev(g, SS_EV_JUMP, 0);
        }
        break;
    case SS_YETI_JUMP:
        b->vx = g->yeti.leap;
        break;
    case SS_YETI_WINDUP:
        b->telegraph = 0.1f;
        if (g->yeti.t >= 0.75f) {
            b->facing = to > 0 ? 1 : -1;
            yeti_do(g, SS_YETI_CHARGE);
        }
        break;
    case SS_YETI_CHARGE:
        b->vx = (float)b->facing * 160;
        if (g->yeti.t >= 1.6f)
            yeti_do(g, SS_YETI_REST);
        break;
    default:
        if (g->yeti.t >= 1.1f)
            yeti_do(g, SS_YETI_WALK);
        break;
    }
    b->vy = ss_min(260, b->vy + SS_GRAVITY * dt);
    b->x += b->vx * dt;
    if (collide_x(g, &b->x, b->y, b->w, b->h, &b->vx) && g->yeti.act == SS_YETI_CHARGE) {
        yeti_do(g, SS_YETI_REST);
        shake(g, 9);
    }
    if (!g->yeti.down)
        b->x = ss_clamp(b->x, SS_PERCH_L, SS_PERCH_R - b->w);
    float pb = b->y + b->h;
    b->y += b->vy * dt;
    if (g->yeti.down && !g->yeti.landed) {
        if (b->y + b->h < floor_y || b->vy < 0) {
            b->on_ground = false;
            return;
        }
        b->y = floor_y - b->h;
        b->vy = 0;
        b->on_ground = true;
        g->yeti.landed = g->yeti.iced = true;
        yeti_do(g, SS_YETI_REST);
        banner(g, 1.8f, "THE FLOOR FREEZES!");
        shake(g, 12);
        ev(g, SS_EV_ICE, 0);
        return;
    }
    collide_y(g, b->x, &b->y, b->w, b->h, &b->vy, &b->on_ground, pb);
    if (g->yeti.act == SS_YETI_JUMP && b->on_ground && g->yeti.t > 0.15f) {
        yeti_do(g, SS_YETI_WALK);
        shake(g, 8);
        if (!g->yeti.down)
            stamp(g, t);
        else
            for (int side = -1; side <= 1; side += 2)
                shoot(g, b->x + b->w / 2 + side * 24, b->y + b->h - 5, (float)side * 100, 0, 5, 1.0f, true, SS_SHOT_QUAKE, 0);
    }
    wrap(&b->y, b->h);
}

static void
boulder(struct ss_game *g, struct ss_enemy const *b, struct ss_player const *t, bool mad)
{
    float x = b->x + b->w / 2 + b->facing * 24, feet = b->y + b->h;
    if (ss_fabs(t->y + t->h - feet) < 26)
        shoot(g, x, feet - 10, (float)b->facing * (mad ? 122.0f : 100.0f), 0, 9, 4.5f, true, SS_SHOT_BOULDER, 0);
    else {
        float const air = 1.0f;
        float hand = b->y + 8, vx = ss_clamp((t->x + t->w / 2 - x) / air, -190, 190);
        float vy = ss_clamp((t->y + t->h - 10 - hand - 0.5f * SS_SNOW_G * air * air) / air, -240, 120);
        shoot(g, x, hand, vx, vy, 9, 6.0f, true, SS_SHOT_BOULDER, (int)hand + 40);
    }
    ev(g, SS_EV_SPIT, 0);
}

static void
slam(struct ss_game *g, struct ss_player const *t)
{
    for (int k = 0; k < SS_MAX_ERUPTS; k++) {
        float x = k == 0 ? t->x + t->w / 2 : t->x + t->w / 2 + (k == 1 ? -1.0f : 1.0f) * (56 + frand(g) * 40);
        x = ss_clamp(x, SS_TILE + 12, SS_LW - SS_TILE - 12);
        int c = ss_ifloor(x / SS_TILE), r = ss_ifloor((t->y + t->h - 1) / SS_TILE);
        while (r < SS_ROWS - 1 && !tile(g, c, r))
            r++;
        g->erupt[k].x = x;
        g->erupt[k].y = (float)(r * SS_TILE);
        g->erupt[k].t = SS_ERUPT_WARN + SS_ERUPT_TIME;
    }
    shake(g, 8);
    ev2(g, SS_EV_RUMBLE, 0, 180);
    ev2(g, SS_EV_RUMBLE, 1, 180);
    ev(g, SS_EV_HISS, 0);
}

static void
golem(struct ss_game *g, struct ss_enemy *b, float dt, struct ss_player const *t)
{
    int const phase = b->hp <= b->max_hp / 3 ? 3 : b->hp <= b->max_hp * 2 / 3 ? 2 : 1;
    float const mid = b->x + b->w / 2, to = t->x + t->w / 2 - mid;
    bool const grey = b->cool > 0;
    b->angry = phase > 1 && !grey;
    if (phase > g->octo_phase) {
        g->octo_phase = phase;
        shake(g, 10);
        if (phase == 2) {
            banner(g, 1.8f, "THE GOLEM IS FURIOUS!");
            for (int k = -1; k <= 1; k += 2) {
                struct ss_enemy m = new_enemy(g, SS_IMP, ss_clamp(mid + k * 40 - 8, SS_TILE + 2, SS_LW - SS_TILE - 18), b->y, k);
                m.enter = 0.8f;
                add_enemy(g, m);
            }
            return;
        }
        banner(g, 2.0f, "THE FLOOR FLOODS!");
        g->lava_speed = 8.0f;
        g->lava_top = SS_FLOOD_TOP;
        g->lava_wait = 2.0f;
    }
    b->facing = to > 0 ? 1 : -1;
    b->vx = b->attack_t > 0.7f && ss_fabs(to) > 30 ? (float)b->facing * (grey ? 14.0f : 26.0f) : 0;
    b->telegraph = b->attack_t <= 0.7f && b->attack_t > 0 ? 0.1f : 0;
    if (b->attack_t <= 0) {
        b->attack_t = (phase > 1 ? 2.8f : 3.4f) * (grey ? 1.4f : 1.0f);
        if (++g->golem.moves % 3 == 0)
            slam(g, t);
        else {
            boulder(g, b, t, phase > 1);
            if (phase > 1)
                g->golem.second = 0.55f;
        }
    }
    if (g->golem.second > 0 && (g->golem.second -= dt) <= 0)
        boulder(g, b, t, true);
    b->vy = ss_min(260, b->vy + SS_GRAVITY * dt);
    b->x += b->vx * dt;
    collide_x(g, &b->x, b->y, b->w, b->h, &b->vx);
    float pb = b->y + b->h;
    b->y += b->vy * dt;
    collide_y(g, b->x, &b->y, b->w, b->h, &b->vy, &b->on_ground, pb);
}

static void
update_erupts(struct ss_game *g, float dt)
{
    for (int k = 0; k < SS_MAX_ERUPTS; k++) {
        if (g->erupt[k].t <= 0)
            continue;
        float before = g->erupt[k].t;
        g->erupt[k].t -= dt;
        float x = g->erupt[k].x, y = g->erupt[k].y;
        if (g->erupt[k].t > SS_ERUPT_TIME) {
            if (((int)(g->erupt[k].t * 30)) % 3 == 0)
                burst(g, x + (frand(g) - 0.5f) * 14, y - 2, C_FIRE, 1);
            continue;
        }
        if (before > SS_ERUPT_TIME) {
            ev(g, SS_EV_FIRE, 0);
            shake(g, 4);
        }
        for (int n = 0; n < 2; n++) {
            struct ss_player const *p = &g->players[n];
            if (p->active && p->dead <= 0 && p->lives > 0 && ss_fabs(p->x + p->w / 2 - x) < 10 && p->y + p->h > y - SS_ERUPT_H && p->y < y - 2)
                hurt_player(g, n);
        }
    }
}

static void
update_flood(struct ss_game *g, float dt)
{
    if (g->lava_speed <= 0)
        return;
    if (g->lava_wait > 0) {
        if (g->freeze_t <= 0 && (g->lava_wait -= dt) <= 0) {
            banner(g, 1.8f, "THE LAVA IS RISING!");
            shake(g, 6);
            ev(g, SS_EV_HURRY, 0);
        }
        return;
    }
    if (g->freeze_t <= 0)
        g->lava_y = ss_max(g->lava_top, g->lava_y - g->lava_speed * dt);
    float const top = g->lava_y;
    if (top >= SS_RISE_FLOOR - 2)
        return;
    for (int n = 0; n < 2; n++) {
        struct ss_player *p = &g->players[n];
        if (!p->active || p->dead > 0 || p->lives <= 0 || p->carried || p->y + p->h <= top + 3 || p->vy < -200)
            continue;
        hurt_player(g, n);
        if (p->dead <= 0) {
            p->vy = -310;
            p->on_ground = false;
            burst(g, p->x + p->w / 2, top, C_FIRE, 10);
        }
    }
    for (int i = g->nenemies - 1; i >= 0; i--) {
        struct ss_enemy *e = &g->enemies[i];
        if (e->boss || inert(e) || e->y + e->h <= top + 6)
            continue;
        if (e->frozen > 0) {
            e->frozen = 0;
            e->sliding = false;
        }
        if (e->kind == SS_BATWING || e->kind == SS_WISP || e->kind == SS_JELLY || e->kind == SS_PUFFER || e->kind == SS_ANGLER) {
            e->y = top - e->h;
            e->vy = -ss_fabs(e->vy);
        } else if (e->vy >= 0 && e->frozen <= 0) {
            e->vy = -300;
            e->leaping = true;
            e->on_ground = false;
            burst(g, e->x + e->w / 2, top, C_FIRE, 4);
        }
    }
    for (int k = 0; k < g->norbs; k++)
        g->orbs[k].y = ss_min(g->orbs[k].y, top - g->orbs[k].radius);
    for (int i = 0; i < g->ndrops; i++) {
        struct ss_drop *c = &g->drops[i];
        float s = c->giant ? SS_GIANT_SIZE : 16;
        if (c->y + s > top) {
            c->y = top - s;
            c->vy = 0;
            c->on_ground = true;
        }
    }
    if (g->cat.active && !g->cat.leaping && g->cat.y + g->cat.h > top + 4) {
        g->cat.vy = -300;
        g->cat.on_ground = false;
    }
}

static void
mark(struct ss_game *g, int kind, float x, float y)
{
    for (int k = 0; k < SS_MAX_MARKS; k++)
        if (g->mark[k].t <= 0) {
            g->mark[k] = (typeof(g->mark[0])){x, y, SS_GRUBBLE_WARN + (kind == 2 ? SS_STRIKE_TIME : 0), kind};
            return;
        }
}

static void
update_marks(struct ss_game *g, float dt)
{
    for (int k = 0; k < SS_MAX_MARKS; k++) {
        if (g->mark[k].t <= 0)
            continue;
        float const before = g->mark[k].t, x = g->mark[k].x, y = g->mark[k].y;
        int const kind = g->mark[k].kind;
        g->mark[k].t -= dt;
        if (kind == 0 && g->mark[k].t <= 0) {
            shoot(g, x, SS_TILE + 6, 0, 165, 5, 3.0f, true, SS_SHOT_SHARD, 0);
            ev(g, SS_EV_ICE, 0);
        } else if (kind == 1 && g->mark[k].t <= 0) {
            shoot(g, x, y - 6, x < SS_LW / 2 ? 112.0f : -112.0f, 0, 6, 5.0f, true, SS_SHOT_WAVE, 0);
            ev(g, SS_EV_WATER, 0);
        } else if (kind == 2 && g->mark[k].t <= SS_STRIKE_TIME) {
            if (before > SS_STRIKE_TIME) {
                ev(g, SS_EV_ZAP, 0);
                shake(g, 5);
            }
            for (int n = 0; n < 2; n++) {
                struct ss_player const *p = &g->players[n];
                if (p->active && p->dead <= 0 && p->lives > 0 && ss_fabs(p->x + p->w / 2 - x) < 10 && p->y + p->h > y - SS_STRIKE_H && p->y < y - 2)
                    hurt_player(g, n);
            }
        }
    }
}

static float
surface_under(struct ss_game const *g, float x, float feet)
{
    int c = ss_ifloor(x / SS_TILE), r = ss_ifloor((feet - 1) / SS_TILE);
    while (r < SS_ROWS - 1 && !tile(g, c, r))
        r++;
    return (float)(r * SS_TILE);
}

static void
grubble_spell(struct ss_game *g, struct ss_enemy const *b, struct ss_player const *t, int stage)
{
    float const x = b->x + b->w / 2, y = b->y + 18, tx = t->x + t->w / 2;
    float const feet = surface_under(g, tx, t->y + t->h);
    if (stage == 1) {
        float dx = tx - x, dy = t->y + 10 - y, d = ss_max(1, ss_hypot(dx, dy));
        for (int k = -1; k <= 1; k++) {
            float cs = ss_cos(0.34f * k), sn = ss_sin(0.34f * k);
            shoot(g, x, y, (dx / d * cs - dy / d * sn) * 108, (dx / d * sn + dy / d * cs) * 108, 5, 3.6f, true, SS_SHOT_FIREBALL, 0);
        }
        ev(g, SS_EV_FIRE, 0);
    } else if (stage == 2)
        mark(g, 1, tx > SS_LW / 2 ? 24.0f : SS_LW - 24.0f, feet);
    else if (stage == 3)
        for (int k = -1; k <= 1; k++)
            mark(g, 0, ss_clamp(tx + k * 56, SS_TILE + 10, SS_LW - SS_TILE - 10), SS_TILE);
    else if (stage == 4)
        for (int k = -1; k <= 1; k++) {
            float sx = ss_clamp(tx + k * (44 + frand(g) * 30), SS_TILE + 12, SS_LW - SS_TILE - 12);
            mark(g, 2, sx, surface_under(g, sx, t->y + t->h));
        }
}

static void
grubble(struct ss_game *g, struct ss_enemy *b, float dt, struct ss_player const *t)
{
    int const stage = g->wiz.stage;
    bool const open = stage >= 5 || b->cool > 0;
    float const mid = b->x + b->w / 2;
    b->angry = stage >= 5;
    b->telegraph = 0;
    b->facing = t->x + t->w / 2 > mid ? 1 : -1;
    if (b->enter > 0)
        return;

    if (stage >= 5) {
        if (g->wiz.swoop_t > 0) {
            float const before = g->wiz.swoop_t;
            g->wiz.swoop_t -= dt;
            if (g->wiz.swoop_t > 0.75f) {
                b->telegraph = 0.1f;
                return;
            }
            if (before > 0.75f) {
                float dx = t->x + t->w / 2 - mid, dy = t->y + t->h / 2 - (b->y + b->h / 2), d = ss_max(1, ss_hypot(dx, dy));
                b->vx = dx / d * 150;
                b->vy = dy / d * 150;
                ev(g, SS_EV_HISS, 0);
            }
            b->x = ss_clamp(b->x + b->vx * dt, SS_TILE + 2, SS_LW - SS_TILE - 2 - b->w);
            b->y = ss_clamp(b->y + b->vy * dt, SS_TILE + 2, SS_LH - SS_TILE - b->h);
            return;
        }
        if (b->attack_t <= 0) {
            b->attack_t = 3.0f;
            g->wiz.swoop_t = 0.75f + 0.9f;
        }
    }

    g->wiz.move_t -= dt;
    if (g->wiz.move_t <= 0) {
        g->wiz.move_t = 3.4f;
        float side = t->x < SS_LW / 2 ? 1.0f : -1.0f;
        g->wiz.tx = ss_clamp(t->x + side * (90 + frand(g) * 110), SS_TILE + 8, SS_LW - SS_TILE - 8 - b->w);
        g->wiz.ty = 40 + frand(g) * 150;
    }
    float want_x = g->wiz.tx, want_y = g->wiz.ty, speed = 62;
    if (open) {
        want_y = ss_clamp(t->y + t->h - b->h - 2, SS_TILE + 2, SS_LH - SS_TILE - b->h);
        speed = stage >= 5 ? 48.0f : 34.0f;
        want_x = stage >= 5 ? want_x : b->x;
    }
    b->x += ss_clamp(want_x - b->x, -speed * dt, speed * dt);
    b->y += ss_clamp(want_y - b->y, -speed * dt, speed * dt) + ss_sin(b->phase * 0.6f) * 9 * dt;

    if (open)
        return;

    int const counter = ss_grubble_counter(stage);
    int const item = counter == SS_EL_WATER ? SS_ORB_WATER : counter == SS_EL_ZAP ? SS_ORB_ZAP : counter == SS_EL_FIRE ? SS_ORB_FIRE : SS_ORB_ICE;
    bool have = false;
    for (int n = 0; n < 2; n++)
        have |= g->players[n].active && g->players[n].ammo > 0 && ss_bubble_element(g->players[n].special) == counter;
    for (int k = 0; k < g->ndrops; k++)
        have |= g->drops[k].kind == item;
    if (!have && (g->wiz.drop_t -= dt) <= 0) {
        g->wiz.drop_t = 3.0f;
        float x = ss_clamp(t->x + (t->x < SS_LW / 2 ? 1 : -1) * (30 + frand(g) * 60), SS_TILE + 6, SS_LW - SS_TILE - 22);
        if (g->ndrops < SS_MAX_DROPS) {
            add_drop(g, item, x, ss_max(24, t->y - 68), 0, 0);
            g->drops[g->ndrops - 1].life = 16;
        }
    }

    if (g->wiz.cast_t > 0) {
        g->wiz.cast_t -= dt;
        b->telegraph = 0.1f;
        if (g->wiz.cast_t <= 0)
            grubble_spell(g, b, t, stage);
    } else if (b->attack_t <= 0) {
        b->attack_t = 3.3f - 0.15f * stage;
        g->wiz.cast_t = SS_GRUBBLE_WARN;
    }
}

static void
boss(struct ss_game *g, int i, float dt, struct ss_player const *t)
{
    struct ss_enemy *b = &g->enemies[i];
    bool mad = b->kind == SS_OCTO ? b->hp <= b->max_hp * 2 / 3 : b->hp <= b->max_hp / 2;
    b->angry = mad;
    b->ai_t -= dt;
    b->attack_t -= dt;
    b->charge -= dt;
    if (b->burn_t > 0) b->burn_t -= dt;

    if (b->kind == SS_KING) {
        bool was = b->on_ground;
        if (b->on_ground) {
            b->vx = 0;
            if (b->ai_t <= 0) {
                bool up = t->y + 20 < b->y + b->h - 30;
                b->vy = up ? -320 : -235;
                b->on_ground = false;
                b->facing = t->x > b->x + 15 ? 1 : -1;
                b->leaping = true;
            }
        }
        if (!b->on_ground)
            b->vx = (float)b->facing * (mad ? SS_KING_LEAP_MAD : SS_KING_LEAP);
        b->vy = ss_min(240, b->vy + SS_GRAVITY * dt);
        b->x += b->vx * dt;
        if (collide_x(g, &b->x, b->y, b->w, b->h, &b->vx))
            b->facing = -b->facing;
        float pb = b->y + b->h;
        b->y += b->vy * dt;
        collide_y(g, b->x, &b->y, b->w, b->h, &b->vy, &b->on_ground, pb);
        if (!was && b->on_ground && b->leaping) {
            b->leaping = false;
            b->ai_t = mad ? SS_KING_REST_MAD : SS_KING_REST;
            shake(g, 6);
            for (int side = -1; side <= 1; side += 2)
                shoot(g, b->x + b->w / 2 + side * 20, b->y + b->h - 5, (float)side * (mad ? SS_KING_WAVE_MAD : SS_KING_WAVE), 0, 5, 1.5f, true, SS_SHOT_QUAKE, 0);
        }
        if (b->attack_t <= 0) {
            b->attack_t = mad ? SS_KING_SPIT_MAD : SS_KING_SPIT;
            float x = b->x + b->w / 2, y = b->y + 20;
            int n = mad ? SS_KING_BALLS_MAD : 1;
            for (int k = 0; k < n; k++) {
                float dx = t->x + 7 - x, dy = t->y + 10 - y, d = ss_max(1, ss_hypot(dx, dy));
                float turn = ((float)k - (float)(n - 1) * 0.5f) * 0.5f, cs = ss_cos(turn), sn = ss_sin(turn);
                shoot(g, x, y, (dx / d * cs - dy / d * sn) * SS_KING_BALL_SPEED, (dx / d * sn + dy / d * cs) * SS_KING_BALL_SPEED, 5, 3.4f, true, SS_SHOT_FIREBALL, 0);
            }
            ev(g, SS_EV_SPIT, 0);
        }
    } else if (b->kind == SS_YETI) {
        yeti(g, b, dt, t, mad);
    } else if (b->kind == SS_GOLEM) {
        golem(g, b, dt, t);
        b = &g->enemies[i];
    } else if (b->kind == SS_GRUBBLE) {
        grubble(g, b, dt, t);
    } else {
        int phase = b->hp <= b->max_hp / 3 ? 3 : b->hp <= b->max_hp * 2 / 3 ? 2 : 1;
        if (phase != g->octo_phase) {
            g->octo_phase = phase;
            shake(g, 6);
            ev(g, SS_EV_SPIT, 1);
            if (phase == 3) {
                g->ink_t = 12.0f;
                g->level.flip = true;
                g->level.ncur = 1;
                g->level.cur[0] = (typeof(g->level.cur[0])){2 * SS_TILE, 8 * SS_TILE, 28 * SS_TILE, 8 * SS_TILE, 46.0f};
                banner(g, 1.6f, "THE INK CLOUD!");
            } else if (phase == 2)
                banner(g, 1.6f, "OCTOBUB IS FURIOUS!");
        }
        if (phase == 3 && g->ink_t < 2.0f)
            g->ink_t = 4.0f;
        float speed = mad ? 88.0f : 60.0f;
        b->x += (float)b->facing * speed * dt;
        if (b->x < SS_TILE + 4) { b->x = SS_TILE + 4; b->facing = 1; }
        if (b->x > SS_LW - SS_TILE - 4 - b->w) { b->x = SS_LW - SS_TILE - 4 - b->w; b->facing = -1; }
        float want = ss_clamp(t->y - 14, 30, SS_LH - SS_TILE - b->h - 4);
        b->y += ss_clamp(want - b->y, -(mad ? 52.0f : 34.0f), mad ? 52.0f : 34.0f) * dt + ss_sin(b->phase * 0.5f) * 40 * dt;
        b->y = ss_clamp(b->y, 22, SS_LH - SS_TILE - b->h - 2);
        if (b->attack_t <= 0.55f && b->attack_t > 0)
            b->telegraph = 0.1f;
        else
            b->telegraph = 0;
        if (b->attack_t <= 0) {
            b->attack_t = g->octo_phase == 3 ? 1.5f : mad ? 1.8f : 2.7f;
            float x = b->x + b->w / 2, y = b->y + 28;
            float dx = t->x + 7 - x, dy = t->y + 10 - y, d = ss_max(1, ss_hypot(dx, dy));
            int n = mad ? 5 : 3;
            for (int k = 0; k < n; k++) {
                float turn = (float)(k - n / 2) * 0.3f, cs = ss_cos(turn), sn = ss_sin(turn);
                shoot(g, x, y, (dx / d * cs - dy / d * sn) * 112, (dx / d * sn + dy / d * cs) * 112, 5, 3.6f, true, SS_SHOT_INK, 0);
            }
            ev(g, SS_EV_SPIT, 1);
        }
    }
    if (b->charge <= 0) {
        b->charge = mad ? 5.0f : 6.5f;
        int helpers = 0;
        for (int k = 0; k < g->nenemies; k++)
            helpers += !g->enemies[k].boss;
        for (int k = 0; k < g->norbs; k++)
            helpers += g->orbs[k].ntrapped;
        if (helpers < (b->kind == SS_GOLEM || b->kind == SS_GRUBBLE ? 2 : 3)) {
            struct ss_enemy m = new_enemy(g, b->kind == SS_KING ? SS_BLOBBER : b->kind == SS_YETI ? SS_SNOWLING : b->kind == SS_GOLEM ? SS_IMP : b->kind == SS_GRUBBLE ? (frand(g) < 0.5f ? SS_BLOBBER : SS_SPITTER) : SS_JELLY, b->x + 15, b->y + 4, -b->facing);
            m.enter = 0.5f;
            add_enemy(g, m);
        }
    }
}

static void
fall(struct ss_game *g, struct ss_enemy *e, float dt)
{
    e->drop_v = ss_min(SS_FALL_MAX, e->drop_v + SS_GRAVITY * dt);
    float pb = e->y + e->h;
    bool on = false;
    e->y += e->drop_v * dt;
    collide_y(g, e->x, &e->y, e->w, e->h, &e->drop_v, &on, pb);
    e->on_ground = on;
    wrap(&e->y, e->h);
}

static void
kick(struct ss_game *g, struct ss_enemy *e, int who)
{
    struct ss_player const *p = &g->players[who];
    e->sliding = true;
    e->slide_v = p->x + p->w / 2 <= e->x + e->w / 2 ? SS_SLIDE_SPEED : -SS_SLIDE_SPEED;
    e->slide_t = 0;
    e->grace = SS_SLIDE_GRACE;
    e->kicker = who;
    e->hits = 0;
    ev(g, SS_EV_ICE, 0);
    ev2(g, SS_EV_RUMBLE, who, 120);
    burst(g, e->x + e->w / 2, e->y + e->h / 2, C_ICE, 8);
}

static int
find_enemy(struct ss_game const *g, int id)
{
    for (int i = 0; i < g->nenemies; i++)
        if (g->enemies[i].id == id)
            return i;
    return -1;
}

static void
smash(struct ss_game *g, int i)
{
    struct ss_enemy e = g->enemies[i];
    REMOVE(g->enemies, g->nenemies, i);
    float cx = e.x + e.w / 2, cy = e.y + e.h / 2;
    add_score(g, e.kicker, 500);
    shake(g, 3);
    ev(g, SS_EV_ICE, 0);
    burst(g, cx, cy, C_ICE, 18);
    burst(g, cx, cy, C_WHITE, 8);
    corpse(g, e.kind, cx, cy, e.kicker, 1 + (e.hits < 4 ? e.hits : 4));
}

static void
update_blocks(struct ss_game *g, float dt)
{
    int ids[SS_MAX_ENEMIES], n = 0;
    for (int i = 0; i < g->nenemies; i++)
        if (g->enemies[i].sliding)
            ids[n++] = g->enemies[i].id;
    for (int b = 0; b < n; b++) {
        int i = find_enemy(g, ids[b]);
        if (i < 0)
            continue;
        struct ss_enemy *e = &g->enemies[i];
        e->slide_t += dt;
        if (e->grace > 0)
            e->grace -= dt;
        fall(g, e, dt);
        e->x += e->slide_v * dt;
        if (collide_x(g, &e->x, e->y, e->w, e->h, &e->slide_v) || e->slide_t > SS_SLIDE_MAX) {
            smash(g, i);
            continue;
        }
        if (((int)(e->slide_t * 60) & 3) == 0)
            burst(g, e->x + e->w / 2, e->y + e->h - 2, C_PALE, 1);
        for (int k = 0; k < 2; k++) {
            struct ss_player const *p = &g->players[k];
            if (p->active && p->dead <= 0 && p->lives > 0 && e->grace <= 0 && touches(p, e))
                hurt_player(g, k);
        }
        for (int k = g->nenemies - 1; k >= 0; k--) {
            i = find_enemy(g, ids[b]);
            if (i < 0)
                break;
            e = &g->enemies[i];
            if (k >= g->nenemies || k == i)
                continue;
            struct ss_enemy *o = &g->enemies[k];
            if (inert(o) || o->x >= e->x + e->w || o->x + o->w <= e->x || o->y >= e->y + e->h || o->y + o->h <= e->y)
                continue;
            if (o->boss) {
                e->hits++;
                if (!damage_boss(g, k, 1, e->kicker)) {
                    i = find_enemy(g, ids[b]);
                    if (i >= 0)
                        smash(g, i);
                }
                break;
            }
            if (immune(o, SS_EL_ICE) && !o->sliding) {
                if (o->dazed <= 0 && o->frozen <= 0) {
                    o->dazed = SS_DAZE_TIME;
                    o->drop_v = 0;
                    floating(g, o->x + o->w / 2, o->y - 4, "DAZED!", C_ICE, false);
                    ev(g, SS_EV_BOUNCE, 0);
                }
                continue;
            }
            struct ss_enemy hit = *o;
            int who = e->kicker, run = ++e->hits;
            REMOVE(g->enemies, g->nenemies, k);
            add_score(g, who, 500 * run);
            burst(g, hit.x + hit.w / 2, hit.y + hit.h / 2, C_ICE, 10);
            corpse(g, hit.kind, hit.x + hit.w / 2, hit.y + hit.h / 2, who, 1 + (run < 4 ? run : 4));
        }
    }
}

static bool
cat_near(struct ss_game const *g, struct ss_enemy const *e)
{
    return g->cat.active && !g->cat.leaving && ss_hypot(e->x + e->w / 2 - (g->cat.x + g->cat.w / 2),
                                                        e->y + e->h / 2 - (g->cat.y + g->cat.h / 2)) < SS_CAT_SCARE;
}

static struct ss_player const *
flee(struct ss_game *g, struct ss_enemy *e, struct ss_player *away, float dt)
{
    int dir = e->x + e->w / 2 >= g->cat.x + g->cat.w / 2 ? 1 : -1;
    int col = ss_ifloor((e->x + e->w / 2) / SS_TILE) + dir * 2, row = ss_ifloor((e->y + e->h / 2) / SS_TILE);
    bool cornered = col <= 0 || col >= SS_COLS - 1 || solid(g, col, row);
    if (!cornered && (e->on_ground || e->kind == SS_BATWING))
        e->facing = dir;
    if (e->kind == SS_JELLY || e->kind == SS_PUFFER) {
        float vx = (float)dir * 26;
        e->x += vx * dt;
        collide_x(g, &e->x, e->y, e->w, e->h, &vx);
    }
    e->charge = 0;
    e->telegraph = 0;
    e->attack_t = ss_max(e->attack_t, 0.8f);
    away->x = e->x + (float)dir * 170;
    return away;
}

static void
call_cat(struct ss_game *g, int who)
{
    struct ss_player const *p = &g->players[who];
    memset(&g->cat, 0, sizeof(g->cat));
    g->cat.active = true;
    g->cat.owner = who;
    g->cat.w = 18 * SS_CAT_SCALE;
    g->cat.h = 15 * SS_CAT_SCALE;
    g->cat.x = ss_clamp(p->x - 2, SS_TILE + 1, SS_LW - SS_TILE - 1 - g->cat.w);
    g->cat.y = p->y + 5;
    g->cat.facing = p->facing;
    g->cat.rest = SS_CAT_FIRST;
    g->paws = 0;
    g->cat_used = true;
    g->card_t = SS_CAT_CARD;
    g->card_kind = 0;
    ev(g, SS_EV_CAT, 0);
    ev2(g, SS_EV_RUMBLE, who, 120);
}

static void
cat_leap(struct ss_game *g, float tx, float feet)
{
    float dx = tx - (g->cat.x + g->cat.w / 2), dy = feet - (g->cat.y + g->cat.h);
    float t = ss_min(0.95f, 0.5f + ss_fabs(dx) / 700 + ss_fabs(dy) / 700);
    g->cat.vx = dx / t;
    g->cat.vy = (dy - 0.5f * SS_GRAVITY * t * t) / t;
    g->cat.land_y = ss_min(feet, SS_LH - SS_TILE);
    g->cat.air = t;
    g->cat.leaping = true;
    g->cat.on_ground = false;
    g->cat.facing = dx >= 0 ? 1 : -1;
}

static void
frost_paws(struct ss_game *g)
{
    float const cx = g->cat.x + g->cat.w / 2, cy = g->cat.y + g->cat.h / 2;
    if (g->cat.on_ground) {
        int under = ss_ifloor((g->cat.y + g->cat.h + 1) / SS_TILE), col = ss_ifloor(cx / SS_TILE);
        if (tile(g, col - 1, under) == 6 || tile(g, col, under) == 6 || tile(g, col + 1, under) == 6)
            touch_lava(g, cx, g->cat.y + g->cat.h - 2, 1);
    }
    for (int i = 0; i < g->nenemies; i++) {
        struct ss_enemy *e = &g->enemies[i];
        if (inert(e) || e->cool > 0.5f || ss_hypot(e->x + e->w / 2 - cx, e->y + e->h / 2 - cy) > 48)
            continue;
        if (e->kind == SS_SHELL) {
            e->cool = SS_SHELL_COOL;
            floating(g, e->x + e->w / 2, e->y - 6, "COOLED", C_PALE, false);
        } else if (e->kind == SS_GOLEM)
            golem_cool(g, e);
    }
}

static void
update_cat(struct ss_game *g, float dt)
{
    if (!g->cat.active)
        return;
    g->cat.phase += dt;
    g->cat.hunt += dt;
    if (g->cat.leaping && (g->cat.air -= dt) < -0.6f)
        g->cat.leaping = false;
    if (g->cat.pounce > 0)
        g->cat.pounce -= dt;
    if (g->cat.rest > 0)
        g->cat.rest -= dt;
    if (g->cat.think > 0)
        g->cat.think -= dt;
    if (g->cat.leaving && (g->cat.leave_t -= dt) <= 0) {
        burst(g, g->cat.x + g->cat.w / 2, g->cat.y + g->cat.h / 2, C_WHITE, 16);
        g->cat.active = false;
        return;
    }

    frost_paws(g);

    float cx = g->cat.x + g->cat.w / 2, cy = g->cat.y + g->cat.h / 2;
    int best = -1;
    float near = 1e9f;
    for (int pass = 0; pass < 2 && best < 0; pass++)
        for (int i = 0; i < g->nenemies && !g->cat.leaving; i++) {
            struct ss_enemy const *e = &g->enemies[i];
            if (inert(e) || e->sliding || (pass == 0 && e->frozen > 0))
                continue;
            if (e->kind == SS_GRUBBLE && g->wiz.stage < 5 && e->cool <= 0)
                continue;
            float ex = e->x + e->w / 2, ey = e->y + e->h / 2;
            float d = ss_fabs(ex - cx) + ss_fabs(ey - cy) * 1.5f;
            if (d < near) {
                near = d;
                best = i;
            }
        }

    if (best >= 0 && g->cat.rest <= 0) {
        struct ss_enemy *e = &g->enemies[best];
        float dx = e->x + e->w / 2 - cx, dy = e->y + e->h / 2 - cy;
        if (ss_fabs(dx) < SS_CAT_REACH + e->w / 2 && ss_fabs(dy) < SS_CAT_REACH + e->h / 4 && !(e->kind == SS_GOLEM && e->cool <= 0)) {
            g->cat.facing = dx >= 0 ? 1 : -1;
            g->cat.pounce = SS_CAT_POUNCE;
            g->cat.rest = SS_CAT_REST;
            g->cat.hunt = 0;
            float ex = e->x + e->w / 2, ey = e->y;
            ev(g, SS_EV_SWIPE, 0);
            floating(g, ex, ey - 4, "SWIPE!", C_PINK, true);
            burst(g, ex, ey + e->h / 2, C_PINK, 10);
            if (e->boss) {
                g->cat.vx = (float)-g->cat.facing * 120;
                g->cat.vy = -190;
                g->cat.leaping = false;
                g->cat.on_ground = false;
                if (++g->cat.swipes >= SS_CAT_BOSS_SWIPES) {
                    g->cat.leaving = true;
                    g->cat.leave_t = 0.9f;
                }
                damage_boss(g, best, 1, g->cat.owner);
            } else
                kill_enemy(g, best, g->cat.owner, C_PINK);
            return;
        }
    }

    if (best >= 0 && g->cat.hunt > SS_CAT_REST + 3 && g->cat.think <= 0 && g->cat.on_ground) {
        struct ss_enemy const *e = &g->enemies[best];
        g->cat.think = 1.1f;
        cat_leap(g, e->x + e->w / 2, e->y + e->h);
    }

    if (g->cat.on_ground && g->cat.vy >= 0) {
        g->cat.leaping = false;
        float speed = SS_CAT_RUN * (g->cat.rest > 0 ? 0.6f : 1.0f);
        if (g->cat.leaving || best < 0) {
            g->cat.vx = (float)g->cat.facing * speed;
        } else {
            struct ss_enemy const *e = &g->enemies[best];
            float tx = e->x + e->w / 2, feet = e->y + e->h;
            float dx = tx - cx, dy = feet - (g->cat.y + g->cat.h);
            if (ss_fabs(dy) > 18) {
                if (g->cat.think <= 0) {
                    g->cat.think = 0.7f;
                    cat_leap(g, ss_clamp(tx, SS_TILE + 12, SS_LW - SS_TILE - 12), feet);
                }
                if (!g->cat.leaping)
                    g->cat.vx = dx > 8 ? speed * 0.6f : dx < -8 ? -speed * 0.6f : 0;
            } else if (ss_fabs(dx) > 10) {
                g->cat.facing = dx >= 0 ? 1 : -1;
                g->cat.vx = (float)g->cat.facing * speed;
                int ahead = ss_ifloor((cx + g->cat.facing * 14) / SS_TILE), under = ss_ifloor((g->cat.y + g->cat.h + 1) / SS_TILE);
                if (!walkable(g, ahead, under))
                    cat_leap(g, ss_clamp(tx, SS_TILE + 12, SS_LW - SS_TILE - 12), feet);
            } else
                g->cat.vx = 0;
        }
    }

    g->cat.vy = ss_min(g->cat.leaping ? 420.0f : 220.0f, g->cat.vy + SS_GRAVITY * dt);
    float vx = g->cat.vx;
    g->cat.x += g->cat.vx * dt;
    if (!g->cat.leaping && collide_x(g, &g->cat.x, g->cat.y, g->cat.w, g->cat.h, &vx)) {
        if (g->cat.on_ground && g->cat.think <= 0) {
            g->cat.think = 0.7f;
            cat_leap(g, ss_clamp(g->cat.x + g->cat.w / 2 + g->cat.facing * 48, SS_TILE + 12, SS_LW - SS_TILE - 12),
                     g->cat.y + g->cat.h - 40);
        } else
            g->cat.facing = -g->cat.facing;
    }
    if (g->cat.x < SS_TILE) { g->cat.x = SS_TILE; g->cat.facing = 1; }
    if (g->cat.x > SS_LW - SS_TILE - g->cat.w) { g->cat.x = SS_LW - SS_TILE - g->cat.w; g->cat.facing = -1; }
    float pb = g->cat.y + g->cat.h;
    g->cat.y += g->cat.vy * dt;
    if (!g->cat.leaping || (g->cat.vy > 0 && (g->cat.y + g->cat.h >= g->cat.land_y - 6 || g->cat.air <= 0)))
        collide_y(g, g->cat.x, &g->cat.y, g->cat.w, g->cat.h, &g->cat.vy, &g->cat.on_ground, pb);
    else
        g->cat.on_ground = false;
    if (g->cat.vy < 0 && g->cat.y < SS_TILE) {
        g->cat.y = SS_TILE;
        g->cat.vy = 0;
    }
    wrap(&g->cat.y, g->cat.h);
}

static void
update_enemies(struct ss_game *g, float dt)
{
    bool last = ss_game_enemies_left(g) == 1;
    for (int i = g->nenemies - 1; i >= 0; i--) {
        if (i >= g->nenemies)
            continue;
        struct ss_enemy *e = &g->enemies[i];
        e->phase += dt * (e->angry ? 10 : 6.5f);
        if (e->flash > 0) e->flash = ss_max(0, e->flash - dt);
        if (e->enter > 0) {
            e->enter = ss_max(0, e->enter - dt);
            continue;
        }
        if (g->hurry || (last && !e->boss))
            e->angry = true;

        if (e->nope_t > 0)
            e->nope_t -= dt;
        if (e->cool > 0)
            e->cool -= dt;
        if (e->sliding)
            continue;
        if (e->frozen > 0) {
            e->frozen = ss_max(0, e->frozen - dt);
            fall(g, e, dt);
            for (int n = 0; n < 2; n++) {
                struct ss_player const *p = &g->players[n];
                if (p->active && p->dead <= 0 && p->lives > 0 && !p->carried && touches(p, e)) {
                    kick(g, e, n);
                    break;
                }
            }
            continue;
        }
        if (e->dazed > 0) {
            e->dazed = ss_max(0, e->dazed - dt);
            fall(g, e, dt);
            continue;
        }

        if (g->freeze_t <= 0) {
            struct ss_player const *t = target(g, e->x, e->y);
            float mult = round_pace(g) * (e->angry ? SS_ANGRY : 1.0f);
            struct ss_player scared;
            if (!e->boss && cat_near(g, e)) {
                scared = *t;
                t = flee(g, e, &scared, dt);
                mult *= 1.2f;
            }
            mult = ss_min(mult, SS_MAX_MULT);
            if (e->boss)
                boss(g, i, dt, t);
            else if (e->kind == SS_BATWING)
                bat(g, e, dt, t, mult);
            else if (e->kind == SS_WISP)
                frost_wisp(g, e, dt, t, mult);
            else if (e->kind == SS_LEAPER)
                leaper(g, e, dt, t, mult);
            else if (e->kind == SS_JELLY)
                jellyfish(g, e, dt, t, mult);
            else if (e->kind == SS_PUFFER)
                puffer(g, e, dt, t, mult);
            else if (e->kind == SS_ANGLER)
                angler(g, e, dt, t, mult);
            else {
                s_swim = ss_element(e->kind) == SS_EL_FIRE;
                walker(g, e, dt, t, mult);
                s_swim = false;
            }
        }
        e = &g->enemies[i];
        for (int n = 0; n < 2; n++) {
            struct ss_player const *p = &g->players[n];
            if (!p->active || p->dead > 0 || p->lives <= 0)
                continue;
            if (e->hidden)
                continue;
            if (touches(p, e))
                hurt_player(g, n);
            else if (e->kind == SS_EEL && e->charge > 0 && g->freeze_t <= 0 && p->on_ground &&
                     ss_fabs(p->x + p->w / 2 - (e->x + e->w / 2)) < 58 && ss_fabs(p->y + p->h - (e->y + e->h)) < 6 &&
                     ss_eel_reaches(g, e, p->x + p->w / 2 > e->x + e->w / 2 ? p->x + 2 : p->x + p->w - 2))
                hurt_player(g, n);
        }
    }
    burn_monsters(g);
}

static void
update_skull(struct ss_game *g, float dt)
{
    if (!g->skull.active)
        return;
    g->skull.phase += dt * 6;
    struct ss_player const *t = target(g, g->skull.x, g->skull.y);
    if (t->lives <= 0)
        return;
    g->skull.speed = ss_min(132, g->skull.speed + 5.5f * dt);
    g->skull.turn_t -= dt;
    float dx = t->x + 7 - g->skull.x, dy = t->y + 10 - g->skull.y;
    if (g->skull.turn_t <= 0) {
        g->skull.turn_t = 0.55f;
        bool horizontal = ss_fabs(dx) > ss_fabs(dy);
        g->skull.vx = horizontal ? (dx > 0 ? 1.0f : -1.0f) : 0;
        g->skull.vy = horizontal ? 0 : (dy > 0 ? 1.0f : -1.0f);
    }
    if (ss_fabs(dx) > 6)
        g->skull.facing = dx > 0 ? 1 : -1;
    g->skull.x += g->skull.vx * g->skull.speed * dt;
    g->skull.y += g->skull.vy * g->skull.speed * dt;
    if ((t->x + 7 - g->skull.x) * g->skull.vx < 0 || (t->y + 10 - g->skull.y) * g->skull.vy < 0)
        g->skull.turn_t = 0;
    for (int n = 0; n < 2; n++) {
        struct ss_player const *p = &g->players[n];
        if (!p->active || p->dead > 0 || p->lives <= 0)
            continue;
        if (ss_hypot(p->x + 7 - g->skull.x, p->y + 10 - g->skull.y) < 14)
            hurt_player(g, n);
        if (!g->skull.active)
            return;
    }
}

static void
call_skull(struct ss_game *g)
{
    memset(&g->skull, 0, sizeof(g->skull));
    g->skull.active = true;
    g->skull.x = SS_LW / 2.0f;
    g->skull.y = 30;
    g->skull.speed = 46;
    g->skull.turn_t = 0.8f;
    g->skull.facing = 1;
    ev(g, SS_EV_SKULL, 0);
    floating(g, SS_LW / 2.0f, 60, "GRUBBLE!", C_RED, true);
}

static bool
standable(struct ss_game const *g, int col, int row)
{
    return col > 0 && col < SS_COLS - 1 && row > 1 && row < SS_ROWS && g->grid[row][col] && !g->grid[row - 1][col];
}

static bool
ground_under(struct ss_game const *g, float x, float feet)
{
    int col = (int)(x / SS_TILE), row = (int)((feet + 2) / SS_TILE);
    return col >= 0 && col < SS_COLS && row >= 0 && row < SS_ROWS && g->grid[row][col];
}

static float
floor_below(struct ss_game const *g, float x, float y)
{
    int col = (int)(x / SS_TILE);
    for (int row = (int)(y / SS_TILE); col >= 0 && col < SS_COLS && row < SS_ROWS; row++)
        if (row > 0 && g->grid[row][col] && !g->grid[row - 1][col])
            return (float)row * SS_TILE;
    return y;
}

static void
open_door(struct ss_game *g)
{
    float best = -1, bx = SS_LW / 2.0f, by = SS_LH - SS_TILE;
    for (int row = 4; row < SS_ROWS; row++)
        for (int col = 2; col < SS_COLS - 2; col++) {
            bool room = true;
            for (int c = col - 1; c <= col + 1; c++)
                room = room && standable(g, c, row) && !g->grid[row - 2][c] && !g->grid[row - 3][c];
            if (!room)
                continue;
            float x = (col + 0.5f) * SS_TILE, y = (float)row * SS_TILE, near = 1e9f;
            for (int i = 0; i < 2; i++) {
                struct ss_player const *p = &g->players[i];
                if (p->active && p->lives > 0)
                    near = ss_min(near, ss_fabs(p->x + 7 - x) + ss_fabs(p->y + p->h - y));
            }
            if (near > best) {
                best = near;
                bx = x;
                by = y;
            }
        }
    memset(&g->pm, 0, sizeof(g->pm));
    g->pm.active = true;
    g->pm.state = SS_PM_DOOR;
    g->pm.x = g->pm.door_x = bx;
    g->pm.y = g->pm.door_y = by;
    g->pm.speed = SS_PM_SPEED;
    g->pm.facing = bx > SS_LW / 2.0f ? -1 : 1;
    ev(g, SS_EV_CHASER, 0);
    ev2(g, SS_EV_RUMBLE, 0, 150);
    ev2(g, SS_EV_RUMBLE, 1, 150);
    banner(g, 2.0f, "SOMEONE'S AT THE DOOR...");
}

static void
leap(struct ss_game *g, float tx, float ty)
{
    float x = g->pm.x, y = g->pm.y;
    float now = ss_fabs(tx - x) + ss_fabs(ty - y) * 1.4f, best = now - 10, bx = 0, by = 0;
    bool found = false;
    for (int row = 2; row < SS_ROWS; row++)
        for (int col = 1; col < SS_COLS - 1; col++) {
            if (!standable(g, col, row))
                continue;
            float cx = (col + 0.5f) * SS_TILE, cy = (float)row * SS_TILE;
            if (ss_fabs(cx - x) > 112 || cy - y < -84 || cy - y > 150)
                continue;
            float k = ss_fabs(tx - cx) + ss_fabs(ty - cy) * 1.4f;
            if (ss_fabs(ty - cy) < 10)
                k += ss_max(0, 60 - ss_fabs(tx - cx)) * 1.7f;
            if (k < best) {
                best = k;
                bx = cx;
                by = cy;
                found = true;
            }
        }
    if (!found) {
        bx = x + ss_clamp(tx - x, -96, 96);
        by = y + ss_clamp(ty - y, -64, 96);
    }
    g->pm.state = SS_PM_LEAP;
    g->pm.t = 0;
    g->pm.from_x = x;
    g->pm.from_y = y;
    g->pm.to_x = bx;
    g->pm.to_y = by;
    g->pm.dur = ss_clamp(ss_hypot(bx - x, by - y) / (g->pm.speed * 1.5f), 0.36f, 0.85f);
    if (ss_fabs(bx - x) > 2)
        g->pm.facing = bx > x ? 1 : -1;
}

static bool
in_reach(struct ss_game const *g, struct ss_player const *p, float across, float updown)
{
    return ss_fabs(p->x + 7 - g->pm.x) < across && ss_fabs(p->y + p->h - g->pm.y) < updown;
}

static void
update_pm(struct ss_game *g, float dt)
{
    if (!g->pm.active)
        return;
    g->pm.phase += dt;
    g->pm.t += dt;
    if (g->pm.state == SS_PM_DOOR) {
        if (g->pm.t >= SS_DOOR_TIME) {
            g->pm.state = SS_PM_STARE;
            g->pm.t = 0;
            g->pm.phase = 0;
            shake(g, 5);
            floating(g, g->pm.x, ss_max(40, g->pm.y - 46), "THE PRIME MINISTER!", C_RED, true);
        }
        return;
    }
    struct ss_player const *q = target(g, g->pm.x, g->pm.y - 18);
    if (g->pm.state == SS_PM_STARE) {
        g->pm.facing = q->x + 7 > g->pm.x ? 1 : -1;
        if (g->pm.t >= SS_STARE_TIME) {
            g->pm.state = SS_PM_RUN;
            g->pm.t = 0;
            g->pm.tax_t = SS_TAX_FIRST;
        }
        return;
    }
    g->pm.tax_t -= dt;
    if (g->pm.state == SS_PM_THROW) {
        if (!g->pm.hit && g->pm.t >= SS_PM_HIT) {
            g->pm.hit = true;
            float x = g->pm.x + (float)g->pm.facing * 12, y = g->pm.y - 22;
            float dx = q->x + 7 - x, dy = q->y + 10 - y, d = ss_max(1, ss_hypot(dx, dy));
            shoot(g, x, y, dx / d * SS_TAX_SPEED, dy / d * SS_TAX_SPEED, 6, 3.4f, true, SS_SHOT_TAX, 0);
            ev(g, SS_EV_SPIT, 0);
        }
        if (g->pm.t >= SS_PM_PUNCH) {
            g->pm.state = SS_PM_RUN;
            g->pm.t = 0;
            g->pm.wait = 0.12f;
        }
        return;
    }
    g->pm.speed = ss_min(SS_PM_SPEED_MAX, g->pm.speed + SS_PM_SPEED_UP * dt);
    if (g->pm.state == SS_PM_ATTACK) {
        if (!g->pm.hit && g->pm.t >= SS_PM_HIT) {
            g->pm.hit = true;
            for (int n = 0; n < 2; n++) {
                struct ss_player const *p = &g->players[n];
                if (p->active && p->dead <= 0 && p->lives > 0 && in_reach(g, p, 26, 30) &&
                    (p->x + 7 - g->pm.x) * (float)g->pm.facing > -8)
                    hurt_player(g, n);
                if (!g->pm.active)
                    return;
            }
        }
        if (g->pm.t >= SS_PM_PUNCH) {
            g->pm.state = SS_PM_RUN;
            g->pm.t = 0;
            g->pm.wait = 0.15f;
        }
        return;
    }
    if (g->pm.state == SS_PM_LEAP) {
        float f = ss_min(1, g->pm.t / g->pm.dur);
        g->pm.x = g->pm.from_x + (g->pm.to_x - g->pm.from_x) * f;
        g->pm.y = g->pm.from_y + (g->pm.to_y - g->pm.from_y) * f - 4 * f * (1 - f) * 22;
        if (f >= 1) {
            g->pm.state = SS_PM_RUN;
            g->pm.t = 0;
            g->pm.wait = 0.16f;
        }
        return;
    }
    if (q->lives <= 0 || q->dead > 0)
        return;
    if (g->pm.wait > 0) {
        g->pm.wait -= dt;
        return;
    }
    if (q->invuln <= 0 && in_reach(g, q, 19, 22)) {
        g->pm.state = SS_PM_ATTACK;
        g->pm.t = 0;
        g->pm.hit = false;
        g->pm.facing = q->x + 7 > g->pm.x ? 1 : -1;
        float beside = q->x + 7 - (float)g->pm.facing * 16;
        if (ss_fabs(q->x + 7 - g->pm.x) < 15) {
            if (!ground_under(g, beside, g->pm.y) && ground_under(g, q->x + 7 + (float)g->pm.facing * 16, g->pm.y)) {
                beside = q->x + 7 + (float)g->pm.facing * 16;
                g->pm.facing = -g->pm.facing;
            }
            g->pm.x = ss_clamp(beside, SS_TILE + 6, SS_LW - SS_TILE - 6);
            g->pm.facing = q->x + 7 > g->pm.x ? 1 : -1;
        }
        return;
    }
    float away = ss_fabs(q->x + 7 - g->pm.x), off = ss_fabs(q->y + q->h - g->pm.y);
    if (g->pm.tax_t <= 0 && q->invuln <= 0 && away < SS_TAX_FAR && off < 100 && (away > SS_TAX_NEAR || off > 34)) {
        g->pm.state = SS_PM_THROW;
        g->pm.t = 0;
        g->pm.hit = false;
        g->pm.tax_t = SS_TAX_EVERY;
        g->pm.facing = q->x + 7 > g->pm.x ? 1 : -1;
        return;
    }
    float tx = q->x + 7, ty = floor_below(g, tx, q->y + q->h - 2), dx = tx - g->pm.x;
    if (ss_fabs(ty - g->pm.y) < 10 && ss_fabs(dx) > 4) {
        float step = (dx > 0 ? 1.0f : -1.0f) * g->pm.speed * dt;
        g->pm.facing = dx > 0 ? 1 : -1;
        if (ground_under(g, g->pm.x + step * 2, g->pm.y) || !ground_under(g, g->pm.x, g->pm.y))
            g->pm.x += step;
        else
            leap(g, tx, ty);
    } else if (ss_fabs(ty - g->pm.y) >= 10)
        leap(g, tx, ty);
}

static void
update_shots(struct ss_game *g, float dt)
{
    for (int i = g->nshots - 1; i >= 0; i--) {
        if (i >= g->nshots)
            continue;
        struct ss_shot *s = &g->shots[i];
        s->life -= dt;
        float was = s->y + s->radius;
        bool const heavy = s->kind == SS_SHOT_SNOWBALL || s->kind == SS_SHOT_BOULDER;
        if (heavy)
            s->vy = ss_min(220, s->vy + SS_SNOW_G * dt);
        s->x += s->vx * dt;
        s->y += s->vy * dt;
        if (heavy && s->vy > 0) {
            float under = s->y + s->radius;
            int row = ss_ifloor(under / SS_TILE);
            if (under > (float)s->owner && was <= (float)(row * SS_TILE) + 1 && tile(g, ss_ifloor(s->x / SS_TILE), row) != 0) {
                s->y = (float)(row * SS_TILE) - s->radius;
                s->vy = 0;
                if (s->owner) {
                    s->owner = 0;
                    s->vx = s->vx < 0 ? -SS_SNOW_ROLL : SS_SNOW_ROLL;
                    burst(g, s->x, s->y + s->radius, C_WHITE, 6);
                }
            }
        }
        bool wall = solid(g, ss_ifloor(s->x / SS_TILE), ss_ifloor(s->y / SS_TILE));
        if (s->life <= 0 || s->x < 4 || s->x > SS_LW - 4 || s->y > SS_LH + 10 || s->y < -10 ||
            (wall && (s->kind == SS_SHOT_FIREBALL || s->kind == SS_SHOT_QUAKE || s->kind == SS_SHOT_WAVE || heavy))) {
            REMOVE(g->shots, g->nshots, i);
            continue;
        }
        if (s->from_enemy) {
            for (int n = 0; n < 2; n++) {
                struct ss_player const *p = &g->players[n];
                if (!p->active || p->dead > 0 || p->lives <= 0)
                    continue;
                if (ss_hypot(p->x + 7 - s->x, p->y + 10 - s->y) < s->radius + 5) {
                    hurt_player(g, n);
                    break;
                }
            }
        } else {
            int who = s->owner;
            float x = s->x, y = s->y, r = s->radius;
            for (int k = g->nenemies - 1; k >= 0; k--) {
                if (k >= g->nenemies)
                    continue;
                struct ss_enemy const *e = &g->enemies[k];
                if (inert(e) || immune(e, SS_EL_ZAP) || ss_fabs(e->x + e->w / 2 - x) > e->w / 2 + r ||
                    ss_fabs(e->y + e->h / 2 - y) > e->h / 2 + r)
                    continue;
                if (e->boss) {
                    grubble_break(g, k, SS_EL_ZAP);
                    damage_boss(g, k, 8, who);
                    if (i < g->nshots)
                        REMOVE(g->shots, g->nshots, i);
                    break;
                }
                kill_enemy(g, k, who, C_GOLD);
            }
        }
    }
}

static void
update_corpses(struct ss_game *g, float dt)
{
    for (int i = g->ncorpses - 1; i >= 0; i--) {
        struct ss_corpse *c = &g->corpses[i];
        c->t += dt;
        c->vy = ss_min(230, c->vy + SS_GRAVITY * 0.8f * dt);
        c->x += c->vx * dt;
        float vx = c->vx;
        if (collide_x(g, &c->x, c->y, 16, 16, &vx))
            c->vx = -c->vx * 0.9f;
        float pb = c->y + 16;
        c->y += c->vy * dt;
        bool on = false;
        if (c->t > 0.75f && c->vy > 0)
            collide_y(g, c->x, &c->y, 16, 16, &c->vy, &on, pb);
        if (c->y < 2) {
            c->y = 2;
            c->vy = ss_fabs(c->vy) * 0.5f;
        }
        wrap(&c->y, 16);
        if (on || c->t > 6) {
            struct ss_corpse k = *c;
            REMOVE(g->corpses, g->ncorpses, i);
            add_drop(g, k.item, k.x, k.y, 0, 0);
            ev(g, SS_EV_LAND_FOOD, SS_IS_POWER(k.item));
            burst(g, k.x + 8, k.y + 8, SS_IS_POWER(k.item) ? C_GOLD : C_PALE, SS_IS_POWER(k.item) ? 12 : 5);
        }
    }
}

static void
collect(struct ss_game *g, int id, struct ss_drop const *c)
{
    struct ss_player *p = &g->players[id];
    add_score(g, id, c->points);
    if (++g->treasures >= 40)
        award(g, SS_TR_TREASURE);
    char const *name = NULL;
    uint32_t col = C_GOLD;
    switch (c->kind) {
    case SS_HEART:
        if (p->lives < 9)
            p->lives++;
        name = "1UP!";
        col = C_ROSE;
        break;
    case SS_CANDY_RANGE: p->range = true; name = "LONG SHOT"; col = C_PINK; break;
    case SS_CANDY_SPEED: p->fast = true; name = "FAST BUBBLES"; col = C_SKY; break;
    case SS_CANDY_RAPID: p->rapid = true; name = "RAPID FIRE"; break;
    case SS_SHOE: p->shoe = true; name = "SPEEDY BOOTS"; col = C_ROSE; break;
    case SS_PAW:
        name = "PAW PRINT";
        col = C_PINK;
        ev(g, SS_EV_PAW, 0);
        break;
    case SS_ORB_FIRE: p->special = SS_FIRE; p->ammo = SS_LOAD; name = "FIRE x5"; col = C_FIRE; break;
    case SS_ORB_ICE: p->special = SS_ICE; p->ammo = SS_LOAD; name = "ICE x5"; col = C_ICE; break;
    case SS_ORB_ZAP: p->special = SS_ZAP; p->ammo = SS_LOAD; name = "LIGHTNING x5"; break;
    case SS_ORB_GIANT: p->special = SS_GIANT; p->ammo = SS_LOAD; name = "GIANT x5"; col = C_VIOLET; break;
    case SS_ORB_WATER: p->special = SS_WATERB; p->ammo = SS_LOAD; name = "WATER x5"; col = C_WATER; break;
    case SS_ORB_BOMB: p->special = SS_BOMB; p->ammo = SS_LOAD; name = "BOMB x5"; col = C_ROSE; break;
    case SS_SHARD_ZAP:
    case SS_SHARD_WATER:
    case SS_SHARD_ICE:
    case SS_SHARD_FIRE: {
        static char const *const won[SS_SHARDS] = {"THE LIGHTNING SHARD IS YOURS!", "THE WATER SHARD IS YOURS!",
                                                   "THE ICE SHARD IS YOURS!", "THE FIRE SHARD IS YOURS!"};
        int w = c->kind - SS_SHARD_ZAP;
        g->shard_won |= 1 << w;
        (void)won;
        g->card_t = SS_SHARD_CARD;
        g->card_kind = 1;
        g->card_world = w;
        ev(g, SS_EV_SHARD, w);
        shake(g, 5);
        name = "SOAPSTONE SHARD";
        col = C_CREAM;
        break;
    }
    case SS_CLOCK:
        g->freeze_t = 5.0f;
        name = "TIME STOPS!";
        col = C_ICE;
        break;
    case SS_STAR:
        name = "STARFALL!";
        shake(g, 8);
        for (int k = g->nenemies - 1; k >= 0; k--)
            if (k < g->nenemies) {
                if (g->enemies[k].boss)
                    damage_boss(g, k, 6, id);
                else
                    kill_enemy(g, k, id, C_FLAME);
            }
        break;
    case SS_SHIELD: p->shield = true; name = "BUBBLE SHIELD"; col = C_ICE; break;
    case SS_MAGNET: p->magnet_t = 20.0f; name = "TREAT MAGNET"; col = C_ROSE; break;
    case SS_POTION: p->double_t = 20.0f; name = "DOUBLE POINTS"; break;
    case SS_CHEST:
        name = "TREASURE!";
        shake(g, 4);
        for (int k = 0; k < 8; k++)
            add_drop(g, SS_RUBY + irand(g, SS_DIAMOND - SS_RUBY + 1), 28.0f + (float)k * 56.0f + frand(g) * 20, 18, 0, 20 + frand(g) * 50);
        break;
    default:
        break;
    }
    if (c->giant) {
        ev(g, SS_EV_PICKUP, 1);
        ev2(g, SS_EV_RUMBLE, id, 180);
        shake(g, 6);
        g->hitstop = 0.07f;
        char t[16];
        snprintf(t, sizeof(t), "%d", p->double_t > 0 ? c->points * 2 : c->points);
        float cx = c->x + SS_GIANT_SIZE / 2, cy = c->y + SS_GIANT_SIZE / 2;
        floating(g, cx, cy - 12, t, C_GOLD, true);
        wave(g, cx, cy, 10, 60, C_GOLD, 0.4f);
        burst(g, cx, cy, C_CREAM, 24);
        for (int k = 0; k < 6; k++) {
            add_drop(g, c->kind, ss_clamp(cx - 8 + ((float)k - 2.5f) * 24, SS_TILE + 2, SS_LW - SS_TILE - 18), c->y + 8, 0,
                     -150 - frand(g) * 90);
            if (g->ndrops)
                g->drops[g->ndrops - 1].wait = 0.7f;
        }
        return;
    }
    if (name) {
        award(g, SS_TR_POWER);
        ev(g, c->kind == SS_HEART ? SS_EV_EXTRA_LIFE : SS_EV_POWER, 0);
        floating(g, c->x + 8, c->y, name, col, true);
    } else {
        bool major = c->points >= 3000;
        ev(g, SS_EV_PICKUP, major);
        char t[16];
        snprintf(t, sizeof(t), "%d", c->points);
        floating(g, c->x + 8, c->y, t, major ? C_GOLD : C_MINT, false);
    }
    burst(g, c->x + 8, c->y + 8, C_CREAM, 7);
}

static void
update_drops(struct ss_game *g, float dt)
{
    for (int i = g->ndrops - 1; i >= 0; i--) {
        if (i >= g->ndrops)
            continue;
        struct ss_drop *c = &g->drops[i];
        float s = c->giant ? SS_GIANT_SIZE : 16;
        bool gather = g->state == SS_ST_STAGE_CLEAR && g->clear_len - g->clear_t > SS_GATHER_AFTER;
        if (c->wait > 0)
            c->wait -= dt;
        if (!gather)
            c->life -= dt;
        if (c->life <= 0) {
            REMOVE(g->drops, g->ndrops, i);
            continue;
        }
        struct ss_player const *to = NULL;
        float near = 1e9f;
        for (int n = 0; n < 2; n++) {
            struct ss_player const *p = &g->players[n];
            if (!p->active || p->dead > 0 || p->lives <= 0 || (!gather && p->magnet_t <= 0))
                continue;
            float d = ss_hypot(p->x + 7 - (c->x + s / 2), p->y + 10 - (c->y + s / 2));
            if (d < near) {
                near = d;
                to = p;
            }
        }
        if (to && c->wait <= 0 && near > 1) {
            float step = ss_min(near, (gather ? 340.0f : 150.0f) * dt);
            c->x += (to->x + 7 - (c->x + s / 2)) / near * step;
            c->y += (to->y + 10 - (c->y + s / 2)) / near * step;
            c->vy = 0;
            c->on_ground = false;
        } else {
            if (c->vx != 0) {
                c->x = ss_clamp(c->x + c->vx * dt, SS_TILE, SS_LW - SS_TILE - s);
                c->vx = c->on_ground ? 0 : c->vx;
            }
            c->vy = ss_min(150, c->vy + SS_GRAVITY * 0.7f * dt);
            float pb = c->y + s;
            c->y += c->vy * dt;
            collide_y(g, c->x, &c->y, s, s, &c->vy, &c->on_ground, pb);
            wrap(&c->y, s);
        }
        if (c->wait > 0)
            continue;
        for (int n = 0; n < 2; n++) {
            struct ss_player const *p = &g->players[n];
            if (!p->active || p->dead > 0 || p->lives <= 0)
                continue;
            if (ss_hypot(p->x + 7 - (c->x + s / 2), p->y + 10 - (c->y + s / 2)) < (c->giant ? 26 : 14)) {
                struct ss_drop copy = *c;
                REMOVE(g->drops, g->ndrops, i);
                collect(g, n, &copy);
                break;
            }
        }
    }
}

static void
update_effects(struct ss_game *g, float dt)
{
    int n = 0;
    for (int i = 0; i < g->nparticles; i++) {
        struct ss_particle p = g->particles[i];
        p.life -= dt;
        if (p.life <= 0)
            continue;
        p.vy += p.gravity * dt;
        p.x += p.vx * dt;
        p.y += p.vy * dt;
        g->particles[n++] = p;
    }
    g->nparticles = n;
    for (int i = g->nwaves - 1; i >= 0; i--) {
        struct ss_wave *w = &g->waves[i];
        w->life -= dt;
        if (w->life <= 0) {
            REMOVE(g->waves, g->nwaves, i);
            continue;
        }
        w->radius = w->max_radius * (1 - w->life / w->max_life);
    }
    for (int i = g->nbolts - 1; i >= 0; i--) {
        g->bolts[i].life -= dt;
        if (g->bolts[i].life <= 0)
            REMOVE(g->bolts, g->nbolts, i);
    }
    for (int i = g->ntexts - 1; i >= 0; i--) {
        struct ss_text *t = &g->texts[i];
        t->life -= dt;
        if (t->life <= 0) {
            REMOVE(g->texts, g->ntexts, i);
            continue;
        }
        t->y += t->vy * dt;
    }
}

static void
update_env(struct ss_game *g, float dt)
{
    static int const k_kinds[5] = {SS_ENV_ZAP, SS_ENV_FIRE, SS_ENV_WATER, SS_ENV_BOMB, SS_ENV_ICE};
    int earned = 0;
    if (holds(g, SS_EL_ZAP))
        earned |= 1 << SS_ENV_ZAP;
    if (holds(g, SS_EL_WATER))
        earned |= 1 << SS_ENV_WATER;
    if (holds(g, SS_EL_FIRE))
        earned |= 1 << SS_ENV_FIRE;
    if (holds(g, SS_EL_ICE))
        earned |= 1 << SS_ENV_ICE;
    int own = g->level.env & earned;
    if (g->level.env & ~earned)
        own |= earned ? earned : 1 << SS_ENV_BOMB;
    int mix = own;
    if (g->level.boss)
        own = mix |= 1 << SS_ENV_BOMB;
    else
        mix |= earned;
    if (!mix || (g->lesson && g->lesson_step < 2))
        return;
    g->env_t -= dt;
    if (g->env_t > 0)
        return;
    g->env_t = g->level.boss ? 4.5f : 5.5f + frand(g) * 2;
    if (!own)
        g->env_t *= SS_SHARD_DRIFT_SLOW;
    int there = 0, extra = 0;
    for (int i = 0; i < g->norbs; i++) {
        int k = g->orbs[i].env;
        there += k && k != SS_ENV_LETTER;
        extra += k && k != SS_ENV_LETTER && !(own & (1 << k));
    }
    if (there >= 3)
        return;
    int kinds[12], n = 0, other = 0;
    for (int i = 0; i < 5; i++) {
        int k = k_kinds[i];
        if ((mix & (1 << k)) && ((own & (1 << k)) || !extra))
            other += k != g->env_last;
    }
    for (int i = 0; i < 5; i++) {
        int k = k_kinds[i];
        bool mine = own & (1 << k);
        if (!(mix & (1 << k)) || (!mine && extra) || (other && k == g->env_last))
            continue;
        kinds[n++] = k;
        if (mine)
            kinds[n++] = k;
    }
    int gaps[SS_COLS], ng = 0;
    for (int c = 1; c < SS_COLS - 1; c++)
        if (!g->grid[SS_ROWS - 1][c])
            gaps[ng++] = c;
    float x = ng ? (float)(gaps[irand(g, ng)] * SS_TILE + 8) : (frand(g) < 0.5f ? 30.0f + frand(g) * 40 : SS_LW - 70.0f + frand(g) * 40);
    if (n) {
        g->env_last = kinds[irand(g, n)];
        env_orb(g, g->env_last, 0, x, SS_LH - 30);
    }
}

static void
victory(struct ss_game *g)
{
    g->state = SS_ST_VICTORY;
    ev(g, SS_EV_MUSIC, SS_TRK_NONE);
    ev(g, SS_EV_VICTORY, 0);
}

static void
stage_clear(struct ss_game *g)
{
    g->state = SS_ST_STAGE_CLEAR;
    g->clear_t = g->clear_len = !g->level.boss ? SS_CLEAR_TIME : g->level.world == 4 ? SS_ENDING_TIME : SS_CLEAR_TIME_BOSS;
    g->pm.active = g->skull.active = false;
    g->nshots = 0;
    g->freeze_t = 0;
    for (int i = g->norbs - 1; i >= 0; i--)
        g->orbs[i].max_life = ss_min(g->orbs[i].max_life, g->orbs[i].life + 0.2f + frand(g) * 0.5f);
    ev(g, SS_EV_HURRY_MODE, 0);
    ev(g, SS_EV_STAGE_CLEAR, 0);
    if (g->level.boss)
        g->clear_bonus = 20000;
    else {
        float b = (45 - ss_min(40, g->stage_t)) * 200;
        g->clear_bonus = (int)ss_max(1000, ss_round(b));
    }
    add_score(g, 0, g->clear_bonus);
    if (g->players[1].active)
        add_score(g, 1, g->clear_bonus);
    if (!g->stage_damaged)
        award(g, SS_TR_UNTOUCHABLE);
    if (g->level.boss)
        award(g, g->level.world == 4 ? SS_TR_SOAPSTONE : g->level.world == 3 ? SS_TR_EMBER : g->level.world == 2 ? SS_TR_FROST : g->level.world ? SS_TR_SEA : SS_TR_WOODS);
    static uint32_t const colors[5] = {C_GOLD, C_SKY, C_VIOLET, C_GREEN, C_ROSE};
    for (int i = 0; i < 40; i++) {
        float x = 60 + frand(g) * (SS_LW - 120), y = 30 + frand(g) * 70;
        float vx = (frand(g) - 0.5f) * 90, vy = -40 - frand(g) * 70;
        particle(g, (struct ss_particle){x, y, vx, vy, 3, 1.6f + frand(g) * 0.6f, 2.2f, 130, colors[i % 5]});
    }
    if (g->cat.active) {
        burst(g, g->cat.x + g->cat.w / 2, g->cat.y + g->cat.h / 2, C_WHITE, 14);
        g->cat.active = false;
    }
    if (!g->level.boss && !g->was_hurried && g->stage_t < SS_PAW_TIME && g->round_combo >= SS_PAW_COMBO && !g->cat_used &&
        g->paws < SS_PAWS) {
        g->paw_due = true;
        add_drop(g, SS_PAW, SS_LW / 2 - 8, 48, 0, -60);
    }
    char b[64];
    if (!g->level.boss && !g->stage_damaged)
        g->pieces_due++;
    if (g->pending_treasury)
        snprintf(b, sizeof(b), "CLEAR! TO THE WIZARD'S TREASURY");
    else if (g->pending_bonus)
        snprintf(b, sizeof(b), "CLEAR! TO THE SECRET VAULT");
    else if (!g->level.boss && !g->stage_damaged)
        snprintf(b, sizeof(b), "FLAWLESS! HEART PIECE");
    else
        snprintf(b, sizeof(b), "CLEAR! TIME BONUS %d", g->clear_bonus);
    banner(g, 2.0f, b);
}

static void next_level(struct ss_game *g);

static void
onward(struct ss_game *g)
{
    if (g->level.boss && g->level.world < SS_SHARDS)
        g->shard_won |= 1 << g->level.world;
    bool ready = false;
    if (g->paw_due && g->paws < SS_PAWS)
        ready = ++g->paws == SS_PAWS;
    g->paw_due = false;
    g->pieces += g->pieces_due;
    g->pieces_due = 0;
    bool whole = g->pieces >= SS_HEART_PIECES;
    if (whole) {
        g->pieces -= SS_HEART_PIECES;
        int who = 0;
        if (g->players[1].active && g->players[1].lives < g->players[0].lives)
            who = 1;
        if (g->players[who].lives < 9)
            g->players[who].lives++;
        ev(g, SS_EV_EXTRA_LIFE, 0);
    }
    if (g->pending_treasury)
        enter_bonus(g, SS_TREASURY);
    else if (g->pending_bonus)
        enter_bonus(g, SS_VAULT);
    else
        next_level(g);
    if (whole && g->state != SS_ST_VICTORY)
        banner(g, 2.4f, "HEART COMPLETE! EXTRA LIFE");
    if (ready && g->state != SS_ST_VICTORY) {
        banner(g, 2.8f, "YOUR CAT IS READY! PRESS TRIANGLE");
        ev(g, SS_EV_PAW, 1);
    }
}

static void
next_level(struct ss_game *g)
{
    if (g->level_index + 1 >= SS_LEVELS) {
        victory(g);
        return;
    }
    g->state = SS_ST_PLAYING;
    load_level(g, g->level_index + 1);
}

static bool
anyone_alive(struct ss_game const *g)
{
    for (int i = 0; i < 2; i++) {
        struct ss_player const *p = &g->players[i];
        if (p->active && (p->lives > 0 || p->dead > 0))
            return true;
    }
    return false;
}

static bool
carrying_on(struct ss_game const *g)
{
    for (int i = 0; i < 2; i++)
        if (g->players[i].active && g->players[i].lives > 0)
            return true;
    return false;
}

bool
ss_game_step(struct ss_game *g, struct ss_input const in[2])
{
    float const dt = SS_STEP;
    g->tick += dt;
    if (g->state == SS_ST_GAME_OVER || g->state == SS_ST_VICTORY)
        return true;
    g->in[0] = in[0];
    g->in[1] = in[1];

    if (g->card_t > 0) {
        g->card_t = ss_max(0, g->card_t - dt);
        if (g->card_kind == 1 && SS_SHARD_CARD - g->card_t > 1.0f && g->card_t > 0.35f && (in[0].jump_pressed || in[1].jump_pressed))
            g->card_t = 0.35f;
        return false;
    }
    if (g->state == SS_ST_PLAYING && !g->cat.active && g->paws >= SS_PAWS && !(g->lesson && g->lesson_step < 2))
        for (int n = 0; n < 2; n++) {
            struct ss_player const *p = &g->players[n];
            if (in[n].cat_pressed && p->active && p->lives > 0 && p->dead <= 0) {
                call_cat(g, n);
                return true;
            }
        }

    if (g->banner_t > 0) g->banner_t = ss_max(0, g->banner_t - dt);
    for (int i = 0; i < 2; i++)
        if (g->combo_t[i] > 0 && g->state == SS_ST_PLAYING && g->hitstop <= 0 && (g->combo_t[i] -= dt) <= 0)
            g->combo[i] = 0;
    if (g->shake > 0) g->shake = ss_max(0, g->shake - dt * 28);

    if (g->hitstop > 0) {
        g->hitstop = ss_max(0, g->hitstop - dt);
        return false;
    }

    for (int i = g->nice - 1; i >= 0; i--) {
        g->ice[i].t -= dt;
        if (g->ice[i].t <= 0) {
            int c = g->ice[i].col, r = g->ice[i].row;
            if (g->ice[i].kind == 2) {
                if (g->grid[r][c] == 0 && tile_occupied(g, c, r)) {
                    g->ice[i].t = 0.25f;
                    continue;
                }
                g->grid[r][c] = 6;
                burst(g, (float)(c * SS_TILE + 8), (float)(r * SS_TILE + 8), C_FIRE, 5);
            } else if (g->grid[r][c] == 5) {
                for (int n = 0; g->ice[i].kind == 1 && n < 2; n++) {
                    struct ss_player *p = &g->players[n];
                    if (p->active && p->dead <= 0 && p->on_ground && ss_fabs(p->y + p->h - (float)(r * SS_TILE)) < 3 &&
                        p->x < (float)((c + 1) * SS_TILE) && p->x + p->w > (float)(c * SS_TILE)) {
                        p->vy = -190;
                        p->on_ground = false;
                    }
                }
                g->grid[r][c] = g->ice[i].kind == 1 ? 6 : 0;
                burst(g, (float)(c * SS_TILE + 8), (float)(r * SS_TILE + 8), g->ice[i].kind == 1 ? C_FIRE : C_ICE, 5);
            }
            REMOVE(g->ice, g->nice, i);
        }
    }

    if (g->sandbox) {
        update_players(g, dt);
        return true;
    }

    if (g->state == SS_ST_BONUS) {
        bool treasury = g->bonus_kind == SS_TREASURY;
        g->bonus_t -= dt;
        g->bonus_spawn_t -= dt;
        if (g->bonus_spawn_t <= 0 && g->bonus_t > 1.5f) {
            static int const pool[8] = {SS_CHERRY, SS_BANANA, SS_CAKE, SS_RUBY, SS_SAPPHIRE, SS_EMERALD, SS_CROWN, SS_DIAMOND};
            g->bonus_spawn_t = treasury ? 0.7f : 0.26f;
            int kind = pool[irand(g, 8)];
            add_drop(g, kind, 24 + frand(g) * (SS_LW - 64), 18, 0, 20 + frand(g) * 40);
        }
        if (g->giant_t > 0) {
            g->giant_t -= dt;
            if (g->giant_t <= 0) {
                add_giant(g, SS_TILE + frand(g) * (SS_LW - 2 * SS_TILE - SS_GIANT_SIZE), 18, 0);
                g->giant_t = g->bonus_t > 9 ? 7.0f : 0;
            }
        }
        update_players(g, dt);
        update_orbs(g, dt);
        update_drops(g, dt);
        update_effects(g, dt);
        if (treasury && g->prizes_left > 0) {
            int left = 0;
            for (int i = 0; i < g->ndrops; i++)
                left += g->drops[i].prize;
            g->prizes_left = left;
            if (!left) {
                for (int n = 0; n < 2; n++)
                    if (g->players[n].active)
                        add_score(g, n, SS_PERFECT_BONUS);
                banner(g, 2.8f, "PERFECT! 100,000 BONUS");
                ev(g, SS_EV_EXTRA_LIFE, 0);
                g->bonus_t = ss_min(g->bonus_t, 3.0f);
            }
        }
        if (g->bonus_t <= 0) {
            g->bonus = false;
            g->state = SS_ST_PLAYING;
            onward(g);
        }
        return true;
    }

    if (g->state == SS_ST_STAGE_CLEAR) {
        g->clear_t -= dt;
        update_players(g, dt);
        update_orbs(g, dt);
        update_corpses(g, dt);
        update_drops(g, dt);
        update_effects(g, dt);
        if (g->clear_len - g->clear_t > SS_GATHER_AFTER + 0.5f && !g->ndrops && !g->ncorpses && g->clear_len != SS_ENDING_TIME)
            g->clear_t = ss_min(g->clear_t, 0.6f);
        if (g->clear_t <= 0)
            onward(g);
        return true;
    }

    if (g->stage_t < 1000)
        g->stage_t += dt;
    if (!g->level.boss) {
        if (!g->hurry && g->stage_t >= SS_HURRY_AT) {
            g->hurry = g->was_hurried = true;
            ev(g, SS_EV_HURRY, 0);
            ev(g, SS_EV_HURRY_MODE, 1);
            banner(g, 2.0f, "HURRY UP!");
            shake(g, 4);
        }
        if (g->level.minister) {
            if (!g->pm.active && g->stage_t >= SS_HURRY_AT + SS_CHASER_AFTER)
                open_door(g);
        } else if (!g->skull.active && g->stage_t >= SS_HURRY_AT + SS_SKULL_AFTER)
            call_skull(g);
    }
    teach(g, dt);
    if (g->freeze_t > 0)
        g->freeze_t -= dt;
    if (g->letter_t > 0 && (g->letter_t -= dt) <= 0)
        send_letter(g, 60 + frand(g) * (SS_LW - 120), SS_LH - 60);
    if (g->giant_t > 0 && (g->giant_t -= dt) <= 0)
        add_giant(g, SS_TILE + frand(g) * (SS_LW - 2 * SS_TILE - SS_GIANT_SIZE), 18, 0);

    update_players(g, dt);
    update_sea(g, dt);
    update_icicles(g, dt);
    update_geysers(g, dt);
    update_frost(g, dt);
    update_flood(g, dt);
    update_env(g, dt);
    update_streams(g, dt);
    update_enemies(g, dt);
    update_blocks(g, dt);
    update_cat(g, dt);
    update_orbs(g, dt);
    update_flames(g, dt);
    if (g->freeze_t <= 0) {
        update_erupts(g, dt);
        update_marks(g, dt);
        update_embers(g, dt);
        update_shots(g, dt);
        update_skull(g, dt);
        update_pm(g, dt);
    }
    update_corpses(g, dt);
    update_drops(g, dt);
    update_effects(g, dt);

    if (!anyone_alive(g)) {
        g->state = SS_ST_GAME_OVER;
        ev(g, SS_EV_MUSIC, SS_TRK_NONE);
        ev(g, SS_EV_GAME_OVER, 0);
    } else if (g->level.boss && g->level.world == 4 && g->end_x > 0 && ss_game_enemies_left(g) > 0) {
        for (int i = 0; i < g->nenemies; i++)
            burst(g, g->enemies[i].x + g->enemies[i].w / 2, g->enemies[i].y + g->enemies[i].h / 2, C_PALE, 12);
        g->nenemies = 0;
        for (int i = 0; i < SS_STREAMS; i++)
            g->streams[i].ncarried = 0;
        for (int i = g->norbs - 1; i >= 0; i--)
            if (g->orbs[i].ntrapped)
                REMOVE(g->orbs, g->norbs, i);
    } else if (ss_game_enemies_left(g) == 0 && carrying_on(g)) {
        bool airborne = g->ncorpses > 0;
        if (!airborne)
            stage_clear(g);
    }
    return true;
}

void
ss_game_restore(struct ss_game *g, int const lives[2], int const score[2])
{
    for (int i = 0; i < 2; i++) {
        struct ss_player *p = &g->players[i];
        if (!p->active)
            continue;
        p->lives = lives[i] < 1 ? 1 : lives[i] > 9 ? 9 : lives[i];
        p->score = score[i] < 0 ? 0 : score[i];
        while (p->score >= p->next_life)
            p->next_life = next_life(p->next_life);
    }
}

void
ss_game_set_pieces(struct ss_game *g, int pieces)
{
    g->pieces = pieces < 0 ? 0 : pieces >= SS_HEART_PIECES ? SS_HEART_PIECES - 1 : pieces;
}

void
ss_game_set_paws(struct ss_game *g, int paws)
{
    g->paws = paws < 0 ? 0 : paws > SS_PAWS ? SS_PAWS : paws;
}

void
ss_game_set_letters(struct ss_game *g, int letters)
{
    g->letters = letters & SS_ALL_LETTERS;
    g->pending_treasury = g->letters == SS_ALL_LETTERS;
}
