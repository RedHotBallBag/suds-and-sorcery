/*
 * Copyright (C) 2026 RedHotBallBag
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "ss.h"
#include "ss_math.h"

#include <string.h>

static bool
floor_tile(int t)
{
    return t != 0 && t != 6;
}

struct map {
    char const *name;
    bool boss, gather_sides;
    int env;
    float trap_time;
    char const *rows[SS_ROWS];
};

static struct map const k_maps[SS_LEVELS] = {
#include "ss_levels.inc"
#include "ss_levels_w3.inc"
#include "ss_levels_w4.inc"
#include "ss_levels_w5.inc"
};

static struct map const k_vault = {"Secret Bubble Vault", false, false, 0, 8.0f, {
    "################", "#...............", "#...............", "#...............", "#....======.....",
    "#...............", "#...............", "#...........====", "#...............", "#...............",
    "#..======.......", "#...............", "#...............", "#........=======", "#...............",
    "#...............", "#...====........", "#...............", "#...............", "################"}};

static struct map const k_treasury = {"Wizard's Treasury", false, false, 0, 8.0f, {
    "################", "#...............", "#...............", "#...............", "#.....==========",
    "#...............", "#...............", "#.=====.....====", "#...............", "#...............",
    "#.....=====.....", "#...............", "#...............", "#.=====.....====", "#...............",
    "#...............", "#.....==========", "#...............", "#...............", "################"}};

char const *const ss_stage_names[SS_LEVELS] = {
    "First Steps", "Down and Round", "The Staircase", "Four Rooms", "Toadstool", "The Chimney", "Bat Roost",
    "The Cauldron", "Bramble Run", "Mossy Steps", "Pillar Hall", "Zigzag Hollow", "Mushroom Ring", "Thorn Gate",
    "Throne of King Blobber",
    "The Shallows", "Tide Pools", "Jelly Drift", "The Wreck", "The Trench", "Coral Maze", "The Pearl", "Whirlpool",
    "The Abyss", "Kelp Forest", "Sunken Stairs", "Reef Ring", "Pearl Gate", "Deep Currents", "Lair of Captain Octobub",
    "First Frost", "Glass Steps", "Slip and Slide", "Icicle Hall",
    "Frozen Falls", "Thin Ice", "The Ice Cave", "Snowdrift",
    "Crystal Maze", "The Ridge", "Whiteout Stairs", "Frost Ring", "Glacier Gate", "White Out", "The Yeti's Summit",
    "Ash Path", "First Flow", "Crust Crossing", "Leaping Pools",
    "Steam Vents", "The Flue", "Hard Shells", "Rockfall",
    "The Forge", "Hammer Hall", "Rising Heat", "Magma Ring", "Cinder Stairs", "The Eruption", "The Golem's Crater",
    "The Gatehouse", "The Flooded Cellar", "The Frozen Tower", "The Forge Below", "The Armoury", "The Long Gallery",
    "Stair to the Throne", "Grubble",
};

static int
kind_of(char c)
{
    static char const k[] = "BSWMCJFELNGQTRHKOYZU";
    char const *at = strchr(k, c);
    return c && at ? (int)(at - k) : -1;
}

static void
build(struct ss_level *l, struct map const *m)
{
    memset(l, 0, sizeof(*l));
    l->name = m->name;
    l->boss = m->boss;
    l->gather_sides = m->gather_sides;
    l->env = m->env;
    l->trap_time = m->trap_time;
    l->p1x = 3 * SS_TILE;
    l->p2x = 28 * SS_TILE;
    l->p1y = l->p2y = 17 * SS_TILE - 4;
    for (int r = 0; r < SS_ROWS; r++) {
        char const *s = m->rows[r];
        int len = (int)strlen(s);
        for (int c = 0; c < SS_COLS; c++) {
            char ch = len == SS_COLS ? s[c] : s[c < 16 ? c : 31 - c];
            l->grid[r][c] = ch == '#' ? 1 : ch == '=' ? 2 : ch == '~' ? 3 : ch == 'X' ? 4 : ch == 'V' ? 6 : ch == '?' ? 7 : 0;
            if (ch == '^' || ch == '&')
                l->rise = ch == '&' ? 5.5f : 4.0f;
            if (ch == '%' || ch == '*') {
                l->gust = true;
                l->blizzard = ch == '*';
            }
            if (ch == 'g' && l->nvent < SS_MAX_VENTS && (l->geysers = true))
                l->vent[l->nvent++] = (typeof(l->vent[0])){(float)(c * SS_TILE + SS_TILE / 2), (float)((r + 1) * SS_TILE)};
            if (ch == 'I' && l->nicicle < SS_MAX_ICICLES) {
                l->icicle[l->nicicle].x = (float)(c * SS_TILE + SS_TILE / 2);
                l->icicle[l->nicicle++].y = (float)(r * SS_TILE);
            }
            int kind = kind_of(ch);
            if (kind >= 0 && l->nspawns < SS_MAX_SPAWNS) {
                struct ss_spawn *sp = &l->spawns[l->nspawns++];
                sp->kind = (uint8_t)kind;
                sp->tx = (int8_t)c;
                sp->ty = (int8_t)r;
                sp->facing = (int8_t)(c < 16 ? 1 : -1);
            }
            if (ch == 'P') {
                if (c < 16) {
                    l->p1x = (float)(c * SS_TILE);
                    l->p1y = (float)((r + 1) * SS_TILE - 20);
                } else {
                    l->p2x = (float)(c * SS_TILE);
                    l->p2y = (float)((r + 1) * SS_TILE - 20);
                }
            }
        }
        l->grid[r][0] = 1;
        l->grid[r][SS_COLS - 1] = 1;
    }
}

static void
crowd(struct ss_level *l, int index)
{
    int const base = l->nspawns;
    int const round = index % SS_PER_WORLD, target = 8 + round * 6 / 13;
    int const most = target < SS_MAX_CROWD ? target : SS_MAX_CROWD;
    int extra = SS_EXTRA_MONSTERS + round / SS_EXTRA_EVERY;
    if (extra > most - base)
        extra = most - base;
    if (l->boss || base == 0 || extra <= 0)
        return;
    int cr[SS_ROWS * SS_COLS], cc[SS_ROWS * SS_COLS], n = 0;
    for (int r = 2; r < SS_ROWS - 1; r++)
        for (int c = 2; c < SS_COLS - 2; c++) {
            if (l->grid[r][c] || l->grid[r - 1][c] || !floor_tile(l->grid[r + 1][c]))
                continue;
            if (ss_fabs((float)(c * SS_TILE - l->p1x)) < 5 * SS_TILE && ss_fabs((float)((r + 1) * SS_TILE - l->p1y - 20)) < 4 * SS_TILE)
                continue;
            if (ss_fabs((float)(c * SS_TILE - l->p2x)) < 5 * SS_TILE && ss_fabs((float)((r + 1) * SS_TILE - l->p2y - 20)) < 4 * SS_TILE)
                continue;
            cr[n] = r, cc[n++] = c;
        }
    if (!n)
        return;
    int added = 0, at = (index * 7) % n, stride = n / (extra + 1) + 1;
    for (int tries = 0; tries < n * 3 && added < extra && l->nspawns < SS_MAX_SPAWNS; tries++, at = (at + stride + (tries > n ? 1 : 0)) % n) {
        bool crowded = false;
        for (int i = 0; i < l->nspawns; i++)
            if (ss_fabs((float)(l->spawns[i].tx - cc[at])) < 3 && ss_fabs((float)(l->spawns[i].ty - cr[at])) < 2)
                crowded = true;
        if (crowded)
            continue;
        int kind = l->spawns[(added * 2 + index) % base].kind;
        for (int k = 0; kind == SS_LEAPER && k < base; k++)
            kind = l->spawns[k].kind;
        if (kind == SS_LEAPER)
            return;
        struct ss_spawn *sp = &l->spawns[l->nspawns++];
        sp->kind = (uint8_t)kind;
        sp->tx = (int8_t)cc[at];
        sp->ty = (int8_t)cr[at];
        sp->facing = (int8_t)(cc[at] < 16 ? 1 : -1);
        added++;
    }
}

static int
spots(struct ss_level const *l, int *cr, int *cc)
{
    int n = 0;
    for (int r = 4; r < SS_ROWS - 1; r++)
        for (int c = 3; c < SS_COLS - 3; c++) {
            if (l->grid[r][c] || l->grid[r - 1][c] || l->grid[r - 2][c] || !floor_tile(l->grid[r + 1][c]))
                continue;
            if (ss_fabs((float)(c * SS_TILE - l->p1x)) < 5 * SS_TILE && ss_fabs((float)((r + 1) * SS_TILE - l->p1y - 20)) < 4 * SS_TILE)
                continue;
            if (ss_fabs((float)(c * SS_TILE - l->p2x)) < 5 * SS_TILE && ss_fabs((float)((r + 1) * SS_TILE - l->p2y - 20)) < 4 * SS_TILE)
                continue;
            cr[n] = r, cc[n++] = c;
        }
    return n;
}

static bool
taken(struct ss_level const *l, int c, int r)
{
    for (int i = 0; i < l->nspawns; i++)
        if (ss_fabs((float)(l->spawns[i].tx - c)) < 2 && ss_fabs((float)(l->spawns[i].ty - r)) < 2)
            return true;
    return false;
}

static void
swap_in(struct ss_level *l, int kind, int count, bool walkers, int const *cr, int const *cc, int n, int salt)
{
    for (int i = 0; i < l->nspawns && count > 0; i++) {
        int k = l->spawns[i].kind;
        bool w = k == SS_BLOBBER || k == SS_SPITTER || k == SS_SHROOM || k == SS_CRAB;
        bool f = k == SS_BATWING || k == SS_JELLY || k == SS_PUFFER;
        if (walkers ? w : f) {
            l->spawns[i].kind = (uint8_t)kind;
            count--;
        }
    }
    for (int k = 0; k < count && n > 0 && l->nspawns < SS_MAX_SPAWNS; k++) {
        int at = (salt * 11 + k * (n / 3 + 1) + k * 5) % n;
        for (int tries = 0; tries < n && taken(l, cc[at], cr[at]); tries++)
            at = (at + 1) % n;
        if (taken(l, cc[at], cr[at]))
            break;
        struct ss_spawn *sp = &l->spawns[l->nspawns++];
        sp->kind = (uint8_t)kind;
        sp->tx = (int8_t)cc[at];
        sp->ty = (int8_t)cr[at];
        sp->facing = (int8_t)(cc[at] < 16 ? 1 : -1);
    }
}

static void
sea(struct ss_level *l, int index)
{
    static struct { int8_t cur, flip, vents, clams, dark, eels, anglers, tent; } const k[14] = {
        {1, 0, 0, 0, 0, 0, 0, 0},
        {2, 0, 0, 0, 0, 0, 0, 0},
        {0, 0, 1, 0, 0, 0, 0, 0},
        {0, 0, 0, 1, 0, 0, 0, 0},
        {1, 0, 1, 0, 0, 2, 0, 0},
        {1, 0, 2, 0, 0, 2, 0, 1},
        {0, 0, 0, 2, 0, 1, 0, 1},
        {2, 1, 0, 0, 0, 0, 0, 0},
        {0, 0, 0, 0, 0, 0, 2, 0},
        {1, 0, 0, 1, 0, 2, 0, 0},
        {0, 0, 2, 0, 0, 2, 0, 1},
        {0, 0, 1, 0, 0, 0, 2, 0},
        {2, 1, 0, 2, 0, 2, 0, 0},
        {2, 1, 0, 0, 1, 1, 2, 0},
    };
    int round = index - SS_PER_WORLD;
    if (round < 0 || round >= 14 || l->boss)
        return;
    int cr[SS_ROWS * SS_COLS], cc[SS_ROWS * SS_COLS], n = spots(l, cr, cc);
    int used_c[12], used_r[12], nused = 0;
    swap_in(l, SS_EEL, k[round].eels, true, cr, cc, n, index);
    swap_in(l, SS_ANGLER, k[round].anglers, false, cr, cc, n, index);
    l->dark = k[round].dark != 0;
    l->flip = k[round].flip != 0;
    l->tentacles = k[round].tent != 0;
    float const strength = round >= 12 ? 52.0f : 36.0f;
    if (k[round].cur == 1) {
        l->cur[l->ncur++] = (typeof(l->cur[0])){2 * SS_TILE, 7 * SS_TILE, 28 * SS_TILE, 5 * SS_TILE, (round & 1 ? -1 : 1) * strength};
    } else if (k[round].cur >= 2) {
        l->cur[l->ncur++] = (typeof(l->cur[0])){2 * SS_TILE, 3 * SS_TILE, 28 * SS_TILE, 4 * SS_TILE, strength};
        l->cur[l->ncur++] = (typeof(l->cur[0])){2 * SS_TILE, 12 * SS_TILE, 28 * SS_TILE, 4 * SS_TILE, -strength};
    }
    int want = k[round].vents + k[round].clams + 6;
    for (int i = 0, at = (index * 13) % (n ? n : 1); n > 0 && i < n * 2 && nused < want && nused < 12; i++, at = (at + n / 5 + 3) % n) {
        bool near = false;
        for (int j = 0; j < nused; j++)
            if (ss_fabs((float)(used_c[j] - cc[at])) < 5)
                near = true;
        if (!l->grid[cr[at] + 1][cc[at] - 1] && !l->grid[cr[at] + 1][cc[at] + 1])
            near = true;
        if (near || taken(l, cc[at], cr[at]))
            continue;
        bool tall = !l->grid[cr[at] - 3][cc[at]];
        float x = (float)(cc[at] * SS_TILE), y = (float)((cr[at] + 1) * SS_TILE);
        if (l->nvent < k[round].vents && tall) {
            l->vent[l->nvent++] = (typeof(l->vent[0])){x + SS_TILE / 2, y};
        } else if (l->nclam < k[round].clams) {
            l->clam[l->nclam++] = (typeof(l->clam[0])){x - 4, y};
        } else if (l->ndeco < SS_MAX_DECO && l->nvent >= k[round].vents && l->nclam >= k[round].clams) {
            l->deco[l->ndeco++] = (typeof(l->deco[0])){x + 2, y, (uint8_t)(l->ndeco & 1)};
        } else
            continue;
        used_c[nused] = cc[at];
        used_r[nused++] = cr[at];
    }
    (void)used_r;
}

static void
snow(struct ss_level *l, int index)
{
    if (index < 2 * SS_PER_WORLD || index >= 4 * SS_PER_WORLD)
        return;
    int cr[SS_ROWS * SS_COLS], cc[SS_ROWS * SS_COLS], n = spots(l, cr, cc), used[SS_MAX_DECO];
    for (int i = 0, at = (index * 13) % (n ? n : 1); n > 0 && i < n * 2 && l->ndeco < 6; i++, at = (at + n / 5 + 3) % n) {
        bool near = false;
        for (int j = 0; j < l->ndeco; j++)
            if (ss_fabs((float)(used[j] - cc[at])) < 5)
                near = true;
        if (near || (!floor_tile(l->grid[cr[at] + 1][cc[at] - 1]) && !floor_tile(l->grid[cr[at] + 1][cc[at] + 1])) || taken(l, cc[at], cr[at]))
            continue;
        used[l->ndeco] = cc[at];
        l->deco[l->ndeco] = (typeof(l->deco[0])){(float)(cc[at] * SS_TILE + 2), (float)((cr[at] + 1) * SS_TILE), (uint8_t)((l->ndeco + index) % 4)};
        l->ndeco++;
    }
}

static void
thin(struct ss_level *l)
{
    for (int i = l->nspawns - 1; i >= 0 && !l->boss && l->nspawns > SS_MAX_CROWD; i--) {
        if (l->spawns[i].kind == SS_EEL || l->spawns[i].kind == SS_ANGLER)
            continue;
        memmove(&l->spawns[i], &l->spawns[i + 1], (size_t)(l->nspawns - i - 1) * sizeof(l->spawns[0]));
        l->nspawns--;
    }
}

static void
castle(struct ss_level *l, int index)
{
    int const round = index - 4 * SS_PER_WORLD;
    if (round != 1 && round != 5)
        return;
    float const strength = round == 1 ? 38.0f : 46.0f;
    l->cur[l->ncur++] = (typeof(l->cur[0])){2 * SS_TILE, 3 * SS_TILE, 28 * SS_TILE, 4 * SS_TILE, strength};
    l->cur[l->ncur++] = (typeof(l->cur[0])){2 * SS_TILE, 12 * SS_TILE, 28 * SS_TILE, 4 * SS_TILE, -strength};
    if (round == 1)
        for (int k = 0; k < 2; k++)
            l->vent[l->nvent++] = (typeof(l->vent[0])){(float)((k ? 25 : 6) * SS_TILE + SS_TILE / 2), (float)((SS_ROWS - 1) * SS_TILE)};
}

void
ss_level_build(struct ss_level *l, int index)
{
    build(l, &k_maps[index]);
    crowd(l, index);
    sea(l, index);
    castle(l, index);
    thin(l);
    snow(l, index);
    l->number = index + 1;
    l->world = index / SS_PER_WORLD;
}

void
ss_level_bonus(struct ss_level *l, int world)
{
    build(l, &k_vault);
    l->world = world;
}

void
ss_level_treasury(struct ss_level *l, int world)
{
    build(l, &k_treasury);
    l->world = world;
}
