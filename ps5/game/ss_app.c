/*
 * Copyright (C) 2026 RedHotBallBag
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "app.h"
#include "ss_audio.h"
#include "ss_draw.h"
#include "ss_math.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_JPEG
#define STBI_ONLY_PNG
#define STBI_NO_STDIO
#define STBI_NO_HDR
#define STBI_NO_LINEAR
#define STBI_ASSERT(x) ((void)0)
#include "../gfx/third_party/stb_image.h"

#define FX 192.0f
#define FY 96.0f
#define FW (SS_LW * 3.0f)
#define FH (SS_LH * 3.0f)

#define NSCORES 10
#define TITLE_ORBS 9

struct score { char name[4]; int score, level, two; };

struct trophy { char const *name, *text; int tier; };
static struct trophy const k_trophies[SS_TROPHIES] = {
    [SS_TR_FIRST_POP] = {"First Pop!", "Trap and pop your first monster.", 0},
    [SS_TR_CHAIN3] = {"Shockwave Apprentice", "Pop 3 or more monsters in one chain.", 0},
    [SS_TR_CHAIN5] = {"Chain Reaction Master", "Pop 5 in one chain to open the secret vault.", 2},
    [SS_TR_POWER] = {"Finders Keepers", "Grab a power-up that a monster dropped.", 0},
    [SS_TR_WOODS] = {"Guardian of Bubble Woods", "Beat King Blobber.", 1},
    [SS_TR_WIZARD] = {"Spell It Out", "Collect all the letters of WIZARD.", 2},
    [SS_TR_COOP] = {"Double Bubble", "Start a two player game.", 0},
    [SS_TR_TREASURE] = {"Sweet Tooth", "Collect 40 treats in one run.", 1},
    [SS_TR_UNTOUCHABLE] = {"Flawless Apprentice", "Clear a round without being hurt.", 1},
    [SS_TR_SEA] = {"Admiral of the Deep", "Beat Captain Octobub.", 3},
    [SS_TR_FROST] = {"Conqueror of Frostpeak", "Beat the Great Frost Yeti.", 3},
    [SS_TR_EMBER] = {"Conqueror of Emberpeak", "Beat the Magma Golem.", 3},
    [SS_TR_SOAPSTONE] = {"Soapstone Restored", "Bottle Grubble in his own castle.", 3},
};
static char const *const k_tier[4] = {"BRONZE", "SILVER", "GOLD", "PLATINUM"};
static uint32_t const k_tier_col[4] = {0xF59E0B, 0xCBD5E1, 0xFDE047, 0x67E8F9};
static char const *const k_letters[SS_LETTERS] = {"W", "I", "Z", "A", "R", "D"};
static char const *const k_special[SS_BUBBLES] = {"BUBBLES", "FIRE", "ICE", "LIGHTNING", "GIANT", "WATER", "BOMB"};
static char const *const k_shard_names[SS_SHARDS] = {"LIGHTNING", "WATER", "ICE", "FIRE"};

struct title_orb { float x, y, vy, r, wobble; int type, trapped; };

struct saved_run { int round, two, continues, lives[2], score[2], letters, pieces, paws; };

struct app {
    struct app_env env;
    struct ss_game game;
    struct ss_art art;
    int screen, back;
    int sel, page;
    bool exit;
    double last_now;
    float t, acc, screen_t, end_wait;
    bool two, test_run;
    struct ss_input pend[2];

    int crt, music_vol, sfx_vol, rumble;
    char last_name[4];
    struct saved_run saved;
    int continues;
    int letters;
    float card_t;
    float intro_t;
    bool intro_off, intro_retry;
    int story_page, story_next;
    int outro_page;
    bool outro_only;
    float roll, egg_t;
    int egg_count;
    struct { float x, y, t; } puff[16];
    bool resume;
    char trophy_date[SS_TROPHIES][11];
    struct score scores[NSCORES];
    int nscores;

    bool victory, entering;
    bool beaten;
    char entry[4];
    int entry_pos, entry_rank;

    int toast;
    float toast_t;
    float rumble_t[2];
    int rumble_str[2];

    bool art_tried;
    struct title_orb orbs[TITLE_ORBS];
    uint32_t rng;
};

static void
logf_(struct app const *a, char const *fmt, ...)
{
    char b[256];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(b, sizeof(b), fmt, ap);
    va_end(ap);
    if (a->env.log)
        a->env.log("%s", b);
}

static void
default_scores(struct app *a)
{
    static struct score const d[8] = {{"PIP", 200000, 16, 0}, {"PUF", 150000, 13, 1}, {"WIZ", 110000, 11, 0}, {"POP", 80000, 9, 0},
                                      {"ARC", 60000, 7, 1}, {"SLM", 40000, 6, 0}, {"SUD", 25000, 4, 0}, {"PS5", 12000, 3, 0}};
    memcpy(a->scores, d, sizeof(d));
    a->nscores = 8;
}

static int
clampi(int v, int lo, int hi)
{
    return v < lo ? lo : v > hi ? hi : v;
}

static void
load_save(struct app *a)
{
    char path[300], line[160];
    snprintf(path, sizeof(path), "%s/save2.txt", a->env.data_dir);
    FILE *f = fopen(path, "r");
    if (!f) {
        logf_(a, "save: none yet");
        return;
    }
    int n = 0;
    while (fgets(line, sizeof(line), f)) {
        line[strcspn(line, "\r\n")] = 0;
        char name[8], date[16];
        int v, s, lv, two;
        if (sscanf(line, "crt=%d", &v) == 1) a->crt = !!v;
        else if (sscanf(line, "music=%d", &v) == 1) a->music_vol = clampi(v, 0, 10);
        else if (sscanf(line, "sfx=%d", &v) == 1) a->sfx_vol = clampi(v, 0, 10);
        else if (sscanf(line, "rumble=%d", &v) == 1) a->rumble = !!v;
        else if (sscanf(line, "beaten=%d", &v) == 1) a->beaten = !!v;
        else if (sscanf(line, "run=%d|%d|%d|%d|%d|%d|%d|%d|%d|%d", &a->saved.round, &a->saved.two, &a->saved.continues, &a->saved.lives[0],
                        &a->saved.lives[1], &a->saved.score[0], &a->saved.score[1], &a->saved.letters, &a->saved.pieces,
                        &a->saved.paws) >= 7) {
            a->saved.paws = clampi(a->saved.paws, 0, SS_PAWS);
            a->saved.pieces = clampi(a->saved.pieces, 0, SS_HEART_PIECES - 1);
            a->saved.letters &= SS_ALL_LETTERS;
            a->saved.round = clampi(a->saved.round, 0, SS_LEVELS);
            a->saved.two = !!a->saved.two;
            a->saved.continues = clampi(a->saved.continues, 0, SS_CONTINUES);
        } else if (sscanf(line, "continue=%d|%d", &v, &two) == 2)
            a->saved = (struct saved_run){clampi(v, 0, SS_LEVELS), !!two, SS_CONTINUES, {SS_START_LIVES, SS_START_LIVES}, {0, 0}, 0, 0, 0};
        else if (sscanf(line, "last=%3s", name) == 1) snprintf(a->last_name, sizeof(a->last_name), "%.3s", name);
        else if (sscanf(line, "trophy=%d|%10s", &v, date) == 2) {
            if (v >= 0 && v < SS_TROPHIES)
                snprintf(a->trophy_date[v], sizeof(a->trophy_date[v]), "%.10s", date);
        } else if (sscanf(line, "score=%3[A-Z0-9]|%d|%d|%d", name, &s, &lv, &two) == 4 && n < NSCORES) {
            snprintf(a->scores[n].name, 4, "%.3s", name);
            a->scores[n].score = s;
            a->scores[n].level = clampi(lv, 1, SS_LEVELS);
            a->scores[n].two = !!two;
            n++;
        }
    }
    fclose(f);
    if (n)
        a->nscores = n;
    logf_(a, "save: loaded, %d scores, resume at round %d, %d continues", a->nscores, a->saved.round, a->saved.continues);
}

static void
write_save(struct app *a)
{
    char path[300], tmp[300];
    snprintf(path, sizeof(path), "%s/save2.txt", a->env.data_dir);
    snprintf(tmp, sizeof(tmp), "%s/save2.tmp", a->env.data_dir);
    FILE *f = fopen(tmp, "w");
    if (!f) {
        logf_(a, "save: cannot write %s", tmp);
        return;
    }
    fprintf(f, "suds-save 2\ncrt=%d\nmusic=%d\nsfx=%d\nrumble=%d\nbeaten=%d\nlast=%s\n", a->crt, a->music_vol, a->sfx_vol, a->rumble,
            a->beaten, a->last_name);
    struct saved_run const *k = &a->saved;
    fprintf(f, "run=%d|%d|%d|%d|%d|%d|%d|%d|%d|%d\n", k->round, k->two, k->continues, k->lives[0], k->lives[1], k->score[0],
            k->score[1], k->letters, k->pieces, k->paws);
    for (int i = 0; i < SS_TROPHIES; i++)
        if (a->trophy_date[i][0])
            fprintf(f, "trophy=%d|%s\n", i, a->trophy_date[i]);
    for (int i = 0; i < a->nscores; i++)
        fprintf(f, "score=%s|%d|%d|%d\n", a->scores[i].name, a->scores[i].score, a->scores[i].level, a->scores[i].two);
    bool ok = fflush(f) == 0;
    ok &= fclose(f) == 0;
    if (!ok || rename(tmp, path) != 0)
        logf_(a, "save: write failed");
}

static int
trophy_count(struct app const *a)
{
    int n = 0;
    for (int i = 0; i < SS_TROPHIES; i++)
        n += a->trophy_date[i][0] != 0;
    return n;
}

static int
score_rank(struct app const *a, int score)
{
    if (score <= 0)
        return -1;
    for (int i = 0; i < a->nscores; i++)
        if (score > a->scores[i].score)
            return i;
    return a->nscores < NSCORES ? a->nscores : -1;
}

static void
add_high_score(struct app *a)
{
    int rank = a->entry_rank;
    if (rank < 0)
        return;
    if (a->nscores < NSCORES)
        a->nscores++;
    for (int i = a->nscores - 1; i > rank; i--)
        a->scores[i] = a->scores[i - 1];
    struct score *s = &a->scores[rank];
    memcpy(s->name, a->entry, 4);
    s->score = ss_game_score(&a->game);
    s->level = a->game.level_index + 1;
    s->two = a->game.two_players;
    memcpy(a->last_name, a->entry, 4);
    write_save(a);
}

static void
go(struct app *a, int screen)
{
    a->screen = screen;
    a->sel = 0;
    a->page = 0;
    a->screen_t = 0;
}

static void
to_title(struct app *a)
{
    go(a, APP_SC_TITLE);
    ss_audio_music(SS_TRK_TITLE);
}

#define SS_CAT_PICTURE 99
#define CARD_TIME 6.0f
#define INTRO_TIME 2.4f

static void handle_events(struct app *a);
static void remember_run(struct app *a);
static void run_lost(struct app *a);
static void keep_letters(struct app *a);

static void
begin_run(struct app *a, bool two, int level, bool test, struct saved_run const *from)
{
    struct saved_run keep = from ? *from : (struct saved_run){0};
    a->continues = from ? keep.continues : SS_CONTINUES;
    a->two = two;
    a->test_run = test;
    memset(a->pend, 0, sizeof(a->pend));
    a->acc = a->end_wait = 0;
    a->toast_t = a->card_t = a->intro_t = 0;
    ss_game_start(&a->game, two, level, a->rng ^ (uint32_t)(a->t * 100000.0f) ^ 0x9E3779B9u);
    if (!a->intro_off)
        ss_game_lessons(&a->game);
    if (from) {
        ss_game_restore(&a->game, keep.lives, keep.score);
        ss_game_set_letters(&a->game, keep.letters);
        ss_game_set_pieces(&a->game, keep.pieces);
        ss_game_set_paws(&a->game, keep.paws);
    }
    a->letters = a->game.letters;
    go(a, APP_SC_PLAY);
    logf_(a, "run: %s from round %d%s", two ? "2P" : "1P", level, test ? " (practice, nothing saved)" : "");
    handle_events(a);
}

static void start_run(struct app *a, bool two, int level, bool test) { begin_run(a, two, level, test, NULL); }

enum { STORY_ONE, STORY_TWO, STORY_TITLE };

static void
tell_story(struct app *a, int next)
{
    a->story_page = 0;
    a->story_next = next;
    go(a, APP_SC_STORY);
    ss_audio_music(SS_TRK_TITLE);
}

static void
remember_run(struct app *a)
{
    struct ss_game const *g = &a->game;
    int round = g->level_index + 1;
    a->saved = (struct saved_run){round, g->two_players, a->continues, {g->players[0].lives, g->players[1].lives},
                                  {g->players[0].score, g->players[1].score}, g->letters, g->pieces, g->paws};
    if (round <= 1 && a->continues == SS_CONTINUES && g->players[0].lives == SS_START_LIVES && (!g->two_players || g->players[1].lives == SS_START_LIVES) &&
        !g->letters && !g->pieces && !g->paws)
        a->saved.round = 0;
}

static void
run_lost(struct app *a)
{
    struct ss_game const *g = &a->game;
    if (a->continues > 0 && g->level_index > 0)
        a->saved = (struct saved_run){g->level_index + 1, g->two_players, a->continues - 1, {SS_START_LIVES, SS_START_LIVES}, {0, 0},
                                      g->letters, g->pieces, g->paws};
    else
        a->saved.round = 0;
}

static void
keep_letters(struct app *a)
{
    struct ss_game const *g = &a->game;
    if (a->test_run || a->letters == g->letters)
        return;
    a->letters = g->letters;
    if (g->players[0].lives <= 0 && (!g->players[1].active || g->players[1].lives <= 0))
        return;
    if (a->saved.round)
        a->saved.letters = g->letters;
    else
        remember_run(a);
    write_save(a);
}

static void
handle_events(struct app *a)
{
    struct ss_game *g = &a->game;
    for (int i = 0; i < g->nevents; i++) {
        struct ss_event e = g->events[i];
        switch (e.type) {
        case SS_EV_MUSIC:
            ss_audio_music(e.arg);
            break;
        case SS_EV_HURRY_MODE:
            ss_audio_hurry(e.arg != 0);
            break;
        case SS_EV_LEVEL:
            logf_(a, "round %d, score %d, lives %d/%d", e.arg, ss_game_score(g), g->players[0].lives, g->players[1].lives);
            if (e.arg == SS_PER_WORLD + 1 || e.arg == 2 * SS_PER_WORLD + 1 || e.arg == 3 * SS_PER_WORLD + 1 ||
                e.arg == 4 * SS_PER_WORLD + 1)
                a->card_t = CARD_TIME;
            if (!a->intro_off && a->card_t <= 0) {
                a->intro_t = INTRO_TIME;
                a->intro_retry = false;
            }
            if (!a->test_run) {
                remember_run(a);
                write_save(a);
            }
            break;
        case SS_EV_HURT:
            ss_audio_event(e.type, e.arg);
            if (!a->test_run) {
                if (g->players[0].lives > 0 || (g->players[1].active && g->players[1].lives > 0)) {
                    if (a->saved.round) {
                        a->saved.lives[0] = g->players[0].lives;
                        a->saved.lives[1] = g->players[1].lives;
                    } else
                        remember_run(a);
                } else
                    run_lost(a);
                write_save(a);
            }
            break;
        case SS_EV_RESPAWN:
            if (!a->intro_off && !g->two_players && g->state == SS_ST_PLAYING) {
                a->intro_t = INTRO_TIME;
                a->intro_retry = true;
            }
            break;
        case SS_EV_TROPHY:
            if (!a->test_run && !a->trophy_date[e.arg][0]) {
                time_t now = time(NULL);
                struct tm *tm = gmtime(&now);
                if (tm)
                    strftime(a->trophy_date[e.arg], sizeof(a->trophy_date[e.arg]), "%Y-%m-%d", tm);
                else
                    strcpy(a->trophy_date[e.arg], "unlocked");
                a->toast = e.arg;
                a->toast_t = 4.0f;
                ss_audio_event(SS_EV_TROPHY, 0);
                write_save(a);
            }
            break;
        case SS_EV_RUMBLE:
            if (a->rumble && e.arg >= 0 && e.arg < 2) {
                int s = e.arg2 > 255 ? 255 : e.arg2;
                if (a->rumble_t[e.arg] <= 0 || s >= a->rumble_str[e.arg]) {
                    a->rumble_str[e.arg] = s;
                    a->rumble_t[e.arg] = s > 180 ? 0.3f : 0.12f;
                }
            }
            break;
        default:
            ss_audio_event(e.type, e.arg);
            break;
        }
    }
    g->nevents = 0;
    keep_letters(a);
}

static void tell_ending(struct app *a, bool only);

static void
end_run(struct app *a)
{
    a->victory = a->game.state == SS_ST_VICTORY;
    a->entry_rank = a->test_run ? -1 : score_rank(a, ss_game_score(&a->game));
    a->entering = a->entry_rank >= 0;
    snprintf(a->entry, sizeof(a->entry), "%-3.3s", a->last_name);
    for (int i = 0; i < 3; i++)
        if (a->entry[i] == ' ')
            a->entry[i] = 'A';
    a->entry_pos = 0;
    if (!a->test_run) {
        if (a->victory) {
            a->saved.round = 0;
            a->beaten = true;
        } else
            run_lost(a);
        write_save(a);
    }
    if (a->victory)
        tell_ending(a, false);
    else
        go(a, APP_SC_END);
    logf_(a, "run over: %s, score %d, round %d", a->victory ? "victory" : "game over", ss_game_score(&a->game), a->game.level_index + 1);
}

static void
text(struct vkr *r, int font, float size, float x, float y, uint32_t col, char const *s)
{
    vkr_text(r, (enum vkr_font)font, size, x, y, col, s);
}

static void
ctext(struct vkr *r, int font, float size, float cx, float y, uint32_t col, char const *s)
{
    vkr_text(r, (enum vkr_font)font, size, cx - vkr_text_width(r, (enum vkr_font)font, size, s) / 2, y, col, s);
}

static void
rtext(struct vkr *r, int font, float size, float rx, float y, uint32_t col, char const *s)
{
    vkr_text(r, (enum vkr_font)font, size, rx - vkr_text_width(r, (enum vkr_font)font, size, s), y, col, s);
}

static char const *const k_amp[8] = {"..XXXX..", ".XX..XX.", ".XX..XX.", "..XXXX..", ".XXXX.XX", "XX..XXX.", "XX...XX.", ".XXXX.XX"};

static void
ampersand(struct vkr *r, float x, float y, float cell, uint32_t col)
{
    for (int j = 0; j < 8; j++)
        for (int i = 0; i < 8; i++)
            if (k_amp[j][i] == 'X')
                vkr_rect(r, x + i * cell, y + j * cell, cell + 0.5f, cell + 0.5f, col);
}

static void
logo_pass(struct vkr *r, float size, float cx, float y, uint32_t col, char const *s, bool amp)
{
    float w = vkr_text_width(r, VKR_DISPLAY, size, s), cell = size * 0.082f, gap = size * 0.3f;
    float x = cx - (w + (amp ? gap + cell * 8 : 0)) / 2;
    for (int k = 0; k < 3; k++)
        text(r, VKR_DISPLAY, size, x + k * size * 0.022f, y, col, s);
    if (amp)
        ampersand(r, x + w + gap, y + size * 0.2f, cell, col);
}

static void
logo(struct vkr *r, float size, float cx, float y, uint32_t col, uint32_t edge, char const *s, bool amp)
{
    float o = size * 0.055f;
    logo_pass(r, size, cx, y + o * 2.6f, ss_rgba(0x05030F, 0.75f), s, amp);
    for (int dx = -1; dx <= 1; dx++)
        for (int dy = -1; dy <= 1; dy++)
            if (dx || dy)
                logo_pass(r, size, cx + dx * o, y + dy * o, ss_rgba(edge, 1), s, amp);
    logo_pass(r, size, cx, y, ss_rgba(col, 1), s, amp);
}

static void
number(char *out, size_t n, int v)
{
    char raw[16];
    snprintf(raw, sizeof(raw), "%d", v);
    int len = (int)strlen(raw), o = 0;
    for (int i = 0; i < len && o + 2 < (int)n; i++) {
        out[o++] = raw[i];
        if ((len - i - 1) % 3 == 0 && i != len - 1)
            out[o++] = ',';
    }
    out[o] = 0;
}

static float
glyph(struct vkr *r, uint32_t button, float x, float cy)
{
    float cx = x + 19;
    if (button == PAD_L1 || button == PAD_R1 || button == PAD_OPTIONS) {
        char const *s = button == PAD_L1 ? "L1" : button == PAD_R1 ? "R1" : "OPTIONS";
        float w = vkr_text_width(r, VKR_MONO_BOLD, 18, s) + 20;
        vkr_rrect(r, x, cy - 16, w, 32, 9, ss_rgba(0x2A2154, 1));
        text(r, VKR_MONO_BOLD, 18, x + 10, cy - 12, ss_rgba(0xE9E5FF, 1), s);
        return w;
    }
    vkr_circle(r, cx, cy, 19, ss_rgba(0x1D1740, 1));
    vkr_circle_ring(r, cx, cy, 19, 2, ss_rgba(0x8B7FD0, 0.8f));
    if (button == PAD_TRIANGLE) {
        uint32_t c = ss_rgba(0x5EEAD4, 1);
        vkr_line(r, cx, cy - 10, cx + 10, cy + 7, 3.5f, c);
        vkr_line(r, cx + 10, cy + 7, cx - 10, cy + 7, 3.5f, c);
        vkr_line(r, cx - 10, cy + 7, cx, cy - 10, 3.5f, c);
    } else if (button == PAD_CROSS) {
        vkr_line(r, cx - 8, cy - 8, cx + 8, cy + 8, 3.5f, ss_rgba(0x7DB4FF, 1));
        vkr_line(r, cx - 8, cy + 8, cx + 8, cy - 8, 3.5f, ss_rgba(0x7DB4FF, 1));
    } else if (button == PAD_CIRCLE)
        vkr_circle_ring(r, cx, cy, 10, 3.5f, ss_rgba(0xFF6B7A, 1));
    else if (button == PAD_SQUARE)
        vkr_ring(r, cx - 9, cy - 9, 18, 18, 2, 3.5f, ss_rgba(0xF28AD0, 1));
    return 38;
}

static float
hint(struct vkr *r, float x, float cy, uint32_t button, char const *label)
{
    x += glyph(r, button, x, cy) + 12;
    text(r, VKR_SANS_BOLD, 26, x, cy - 17, ss_rgba(0xD9D4F5, 1), label);
    return x + vkr_text_width(r, VKR_SANS_BOLD, 26, label) + 44;
}

static void
panel(struct vkr *r, float x, float y, float w, float h)
{
    vkr_shadow(r, x, y + 14, w, h, 22, 40, ss_rgba(0x000000, 0.55f));
    vkr_rrect(r, x, y, w, h, 22, ss_rgba(0x120E28, 0.96f));
    vkr_ring(r, x, y, w, h, 22, 2, ss_rgba(0xA78BFA, 0.4f));
}

static void
heading(struct vkr *r, float cx, float y, char const *s)
{
    ctext(r, VKR_DISPLAY, 48, cx + 4, y + 4, ss_rgba(0x05030F, 0.8f), s);
    ctext(r, VKR_DISPLAY, 48, cx, y, ss_rgba(0xFCD34D, 1), s);
}

static void
menu_row(struct app *a, struct vkr *r, float x, float y, float w, float h, bool on, uint32_t accent, char const *label)
{
    if (on) {
        vkr_rrect(r, x, y + 6, w, h, 14, ss_rgba(0x78350F, 1));
        vkr_rrect(r, x, y, w, h, 14, ss_rgba(0x171136, 0.97f));
        vkr_ring(r, x, y, w, h, 14, 4, ss_rgba(0xFCD34D, 1));
        ss_wizard(r, &a->art, 0, SS_AN_RUN, (int)(a->t * 14), x + 52, y + h - 3, 1, 0.82f, 0.82f, 1);
        text(r, VKR_DISPLAY, 32, x + 106, y + h / 2 - 20, ss_rgba(accent, 1), label);
    } else {
        vkr_rrect(r, x, y, w, h, 14, ss_rgba(0x0C091E, 0.8f));
        vkr_ring(r, x, y, w, h, 14, 2, ss_rgba(0xA78BFA, 0.22f));
        text(r, VKR_DISPLAY, 32, x + 106, y + h / 2 - 20, ss_rgba(0xDDD6FE, 0.85f), label);
    }
}

static float
rnd(struct app *a)
{
    a->rng ^= a->rng << 13;
    a->rng ^= a->rng >> 17;
    a->rng ^= a->rng << 5;
    return (float)(a->rng >> 8) / 16777216.0f;
}

static void
title_orb_reset(struct app *a, struct title_orb *o, bool anywhere)
{
    o->x = 60 + rnd(a) * 1260;
    o->y = anywhere ? rnd(a) * 1080 : 1140 + rnd(a) * 200;
    o->vy = 40 + rnd(a) * 55;
    o->r = 14 + rnd(a) * 22;
    o->wobble = rnd(a) * 6.28f;
    o->type = rnd(a) < 0.6f ? SS_BLUE : 1 + (int)(rnd(a) * 4) % 4;
    o->trapped = o->r > 28 && rnd(a) < 0.5f ? (int)(rnd(a) * 7) % 7 : -1;
}

static void
backdrop(struct app *a, struct vkr *r, float dt, float dim)
{
    vkr_rect_grad(r, 0, 0, 1920, 1080, ss_rgba(0x0E0B26, 1), ss_rgba(0x132A2E, 1));
    if (a->art.key >= 0)
        vkr_image(r, a->art.key, -8, 0, 1936, 1080, 0, 0xFFFFFFFFu);
    for (int i = 0; i < TITLE_ORBS; i++) {
        struct title_orb *o = &a->orbs[i];
        o->y -= o->vy * dt;
        o->wobble += dt * 2.2f;
        if (o->y < -120)
            title_orb_reset(a, o, false);
        float x = o->x + ss_sin(o->wobble) * 22;
        if (o->trapped >= 0)
            ss_monster(r, &a->art, o->trapped, (int)(a->t * 7) + i, x, o->y, o->r / 40.0f, 1, false, false, 1);
        ss_bubble(r, &a->art, ss_bubble_colour(o->type), x, o->y, o->r, 0.75f);
    }
    if (dim > 0)
        vkr_rect(r, 0, 0, 1920, 1080, ss_rgba(0x070512, dim));
}

enum { MI_CONTINUE, MI_ONE, MI_TWO, MI_STORY, MI_HELP, MI_SCORES, MI_TROPHIES, MI_SETTINGS, MI_SELECT, MI_EXIT };

static int
title_items(struct app const *a, int *ids)
{
    int n = 0;
    if (a->saved.round > 0)
        ids[n++] = MI_CONTINUE;
    ids[n++] = MI_ONE;
    ids[n++] = MI_TWO;
    ids[n++] = MI_STORY;
    ids[n++] = MI_HELP;
    ids[n++] = MI_SCORES;
    ids[n++] = MI_TROPHIES;
    ids[n++] = MI_SETTINGS;
    if (a->beaten)
        ids[n++] = MI_SELECT;
    ids[n++] = MI_EXIT;
    return n;
}

static void
title_row(struct app *a, struct vkr *r, float x, float y, float w, float h, bool on, char const *label)
{
    float cx = x + w / 2, ty = y + h / 2 - 20;
    if (on) {
        float grow = 8 + ss_sin(a->t * 5) * 3;
        vkr_rrect(r, x - grow, y + 6, w + grow * 2, h, h / 2, ss_rgba(0x78350F, 1));
        vkr_rrect_grad(r, x - grow, y, w + grow * 2, h, h / 2, ss_rgba(0xFDE68A, 1), ss_rgba(0xF59E0B, 1));
        ss_bubble(r, &a->art, ss_bubble_colour(SS_BLUE), x - grow - 34, y + h / 2 + ss_sin(a->t * 3) * 4, 24, 1);
        ctext(r, VKR_DISPLAY, 32, cx, ty, ss_rgba(0x2A1052, 1), label);
    } else {
        vkr_rrect(r, x, y, w, h, h / 2, ss_rgba(0x160C36, 0.82f));
        vkr_ring(r, x, y, w, h, h / 2, 2, ss_rgba(0xFCD34D, 0.35f));
        ctext(r, VKR_DISPLAY, 32, cx, ty, ss_rgba(0xEDE9FE, 0.95f), label);
    }
}

static void
draw_title(struct app *a, struct vkr *r, float dt)
{
    static char const *const labels[] = {"RESUME", "1 PLAYER", "2 PLAYERS", "STORY", "HOW TO PLAY", "HIGH SCORES", "TROPHIES",
                                         "SETTINGS", "ROUND SELECT", "EXIT"};
    backdrop(a, r, dt, 0);
    vkr_rect_gradh(r, 1180, 0, 340, 1080, ss_rgba(0x0B0620, 0), ss_rgba(0x0B0620, 0.72f));
    vkr_rect_gradh(r, 1520, 0, 400, 1080, ss_rgba(0x0B0620, 0.72f), ss_rgba(0x0B0620, 0.9f));
    vkr_rect_grad(r, 0, 960, 1920, 120, ss_rgba(0x070512, 0), ss_rgba(0x070512, 0.7f));

    float glint = 0.5f + 0.5f * ss_sin(a->t * 4);
    vkr_circle(r, 791, 450, 20 + glint * 14, ss_rgba(0xFFFFFF, 0.10f + glint * 0.10f));
    vkr_rect(r, 791 - 2, 450 - 26 - glint * 16, 4, 52 + glint * 32, ss_rgba(0xFFFFFF, 0.25f + glint * 0.3f));
    vkr_rect(r, 791 - 26 - glint * 16, 450 - 2, 52 + glint * 32, 4, ss_rgba(0xFFFFFF, 0.25f + glint * 0.3f));

    float bob = ss_sin(a->t * 1.6f) * 5;
    logo(r, 112, 1640, 26 + bob, 0x7DD3FC, 0x1E1045, "SUDS", true);
    logo(r, 112, 1640, 142 + bob, 0xFACC15, 0x451A03, "SORCERY", false);

    int ids[10], n = title_items(a, ids);
    float h = n > 9 ? 54 : n > 8 ? 58 : 64, step = h + (n > 9 ? 9 : n > 8 ? 10 : 14), y = 306;
    for (int i = 0; i < n; i++) {
        char b[48];
        if (ids[i] == MI_CONTINUE)
            snprintf(b, sizeof(b), "RESUME  R%d", a->saved.round);
        else
            snprintf(b, sizeof(b), "%s", labels[ids[i]]);
        title_row(a, r, 1430, y + i * step, 420, h, i == a->sel, b);
    }

    char s[32], b[64];
    vkr_rrect(r, 24, 24, 336, 108, 18, ss_rgba(0x070512, 0.72f));
    number(s, sizeof(s), a->nscores ? a->scores[0].score : 0);
    snprintf(b, sizeof(b), "HI %s", s);
    text(r, VKR_DISPLAY, 32, 48, 40, ss_rgba(0xFCD34D, 1), b);
    snprintf(b, sizeof(b), "%d/%d trophies", trophy_count(a), SS_TROPHIES);
    text(r, VKR_SANS_BOLD, 26, 48, 88, ss_rgba(0xBBF7D0, 1), b);

    vkr_rrect(r, 1430, 946, 420, 112, 18, ss_rgba(0x070512, 0.76f));
    ctext(r, VKR_DISPLAY, 24, 1640, 962, ss_rgba(0xFCD34D, 1), "A SUPERFURRY GAME");
    char const *handle = "@SuperFurryGames";
    float wide = 34 + 14 + vkr_text_width(r, VKR_SANS_BOLD, 30, handle), left = 1640 - wide / 2;
    ss_sprite(r, &a->art, SPR_X_LOGO, 0, left + 17, 1024, 1.0f, false, false, 0xFFFFFFFFu);
    text(r, VKR_SANS_BOLD, 30, left + 48, 1004, ss_rgba(0xFFFFFF, 1), handle);

    vkr_rrect(r, 946, 946, 468, 112, 18, ss_rgba(0x070512, 0.76f));
    ctext(r, VKR_DISPLAY, 24, 1212, 962, ss_rgba(0xFCD34D, 1), "BUY ME A COFFEE");
    ctext(r, VKR_SANS_BOLD, 24, 1212, 1008, ss_rgba(0xFFFFFF, 1), "buymeacoffee.com/superfurry");
    vkr_ring(r, 992, 963, 22, 20, 10, 4, ss_rgba(0xFCD34D, 1));
    vkr_rrect(r, 968, 958, 32, 30, 7, ss_rgba(0xFCD34D, 1));
    for (int i = 0; i < 2; i++)
        vkr_rrect(r, 975 + i * 12 + ss_sin(a->t * 3 + i * 2) * 2, 940 + ss_sin(a->t * 2 + i) * 2, 5, 14, 2,
                  ss_rgba(0xFFFFFF, 0.55f));

    snprintf(b, sizeof(b), "v%s \xC2\xB7 Build %02d", SS_VERSION, SS_BUILD);
    float pill = ss_max(340, 220 + vkr_text_width(r, VKR_MONO, 18, b) + 28 - 24);
    vkr_rrect(r, 24, 1012, pill, 56, 28, ss_rgba(0x070512, 0.76f));
    hint(r, 60, 1040, PAD_CROSS, "Select");
    text(r, VKR_MONO, 18, 220, 1031, ss_rgba(0xD9D4F5, 0.85f), b);
}

static void
hearts(struct vkr *r, float x, float y, int lives, int hits, int player)
{
    int n = lives < 5 ? lives : 5;
    for (int i = 0; i < n; i++) {
        float hx = x + i * 34;
        uint32_t c = ss_rgba(player ? 0x5EEAD4 : 0xFB7185, 1);
        vkr_circle(r, hx + 8, y + 9, 8, c);
        vkr_circle(r, hx + 20, y + 9, 8, c);
        vkr_tri(r, hx + 0.5f, y + 12, hx + 27.5f, y + 12, hx + 14, y + 28, c);
        if (i == n - 1 && hits < SS_HITS) {
            uint32_t gone = ss_rgba(0x3B2A55, 1);
            vkr_circle(r, hx + 20, y + 9, 8, gone);
            vkr_tri(r, hx + 14, y + 12, hx + 27.5f, y + 12, hx + 14, y + 28, gone);
        }
    }
    if (lives > 5) {
        char b[8];
        snprintf(b, sizeof(b), "+%d", lives - 5);
        text(r, VKR_MONO_BOLD, 24, x + 5 * 34 + 4, y + 1, ss_rgba(0xFECDD3, 1), b);
    }
}

static void
box(struct vkr *r, float x, float y, float w, float h, bool lit)
{
    vkr_rrect(r, x, y, w, h, 14, ss_rgba(lit ? 0x2E2260 : 0x15102C, 1));
    vkr_ring(r, x, y, w, h, 14, 2, ss_rgba(lit ? 0xFCD34D : 0x4C4180, lit ? 0.9f : 0.5f));
}

static void
side_panel(struct app *a, struct vkr *r, int player, float x)
{
    struct ss_game const *g = &a->game;
    struct ss_player const *p = &g->players[player];
    float cx = x + 96;
    ss_wizard(r, &a->art, player, p->lives > 0 ? SS_AN_IDLE : SS_AN_HURT, p->lives > 0 ? (int)(a->t * 7) : 3, cx - 8, 238, player ? -1 : 1,
              1.5f, 1.5f, p->lives > 0 ? 1 : 0.4f);
    ctext(r, VKR_DISPLAY, 24, cx, 246, ss_rgba(player ? 0x5EEAD4 : 0xC4B5FD, 1), player ? "PUFF" : "PIP");

    ctext(r, VKR_SANS_BOLD, 20, cx, 296, ss_rgba(0xA79FD6, 1), "POWER-UPS");
    struct { int spr; bool on; } const pw[4] = {{SPR_CANDY_RANGE, p->range}, {SPR_CANDY_SPEED, p->fast}, {SPR_CANDY_RAPID, p->rapid},
                                                {SPR_SHOE, p->shoe}};
    for (int i = 0; i < 4; i++) {
        float bx = x + 18 + (i % 2) * 82, by = 328 + (i / 2) * 76;
        box(r, bx, by, 74, 68, pw[i].on);
        ss_sprite(r, &a->art, pw[i].spr, 0, bx + 37, by + 34, 1.0f, false, false, ss_rgba(0xFFFFFF, pw[i].on ? 1 : 0.16f));
    }
    int show = p->ammo > 0 ? p->special : SS_BLUE;
    box(r, x + 18, 492, 156, 108, show != SS_BLUE);
    if (show == SS_BLUE)
        ss_bubble(r, &a->art, ss_bubble_colour(SS_BLUE), cx, 532, 28, 0.9f);
    else {
        if (show == SS_BOMB)
            ss_bomb(r, x + 62, 532, 20, a->t);
        else
            ss_sprite(r, &a->art, ss_bubble_icon(show), 0, x + 62, 532, 1.1f, false, false, 0xFFFFFFFFu);
        char b[8];
        snprintf(b, sizeof(b), "x%d", p->ammo);
        text(r, VKR_DISPLAY, 32, x + 98, 512, ss_rgba(0xFFFFFF, 1), b);
        glyph(r, PAD_R1, x + 6, 492);
    }
    ctext(r, VKR_DISPLAY_SEMI, 24, cx, 568, ss_rgba(show != SS_BLUE ? ss_bubble_colour(show) : 0x8B7FD0, 1), k_special[show]);

    ctext(r, VKR_SANS_BOLD, 20, cx, 624, ss_rgba(0xA79FD6, 1), "LETTERS");
    for (int i = 0; i < SS_LETTERS; i++) {
        float bx = x + 18 + (i % 3) * 54, by = 656 + (i / 3) * 56;
        bool got = g->letters & (1 << i);
        box(r, bx, by, 48, 50, got);
        ctext(r, VKR_DISPLAY, 32, bx + 25, by + 5, ss_rgba(got ? 0xFF9AD5 : 0x4C4180, 1), k_letters[i]);
    }

    ctext(r, VKR_SANS_BOLD, 20, cx, 780, ss_rgba(0xA79FD6, 1), "RARE FINDS");
    struct { int spr; bool on; float left; } const rare[3] = {
        {SPR_SHIELD, p->shield, 0}, {SPR_MAGNET, p->magnet_t > 0, p->magnet_t}, {SPR_POTION, p->double_t > 0, p->double_t}};
    for (int i = 0; i < 3; i++) {
        float bx = x + 18 + i * 54, by = 812;
        box(r, bx, by, 48, 50, rare[i].on);
        ss_sprite(r, &a->art, rare[i].spr, 0, bx + 24, by + 25, 0.82f, false, false, ss_rgba(0xFFFFFF, rare[i].on ? 1 : 0.16f));
        if (rare[i].left > 0) {
            char b[8];
            snprintf(b, sizeof(b), "%d", (int)ss_ceil(rare[i].left));
            ctext(r, VKR_SANS_BOLD, 20, bx + 24, by + 54, ss_rgba(0xFFFFFF, 1), b);
        }
    }
}

static void
shard_row(struct app *a, struct vkr *r, float x)
{
    int held = ss_game_shards(&a->game);
    ctext(r, VKR_SANS_BOLD, 20, x + 96, 896, ss_rgba(0xA79FD6, 1), "SHARDS");
    for (int i = 0; i < SS_SHARDS; i++) {
        float bx = x + 17 + i * 40;
        bool got = held & (1 << i);
        box(r, bx, 928, 37, 50, got);
        ss_sprite(r, &a->art, SPR_SHARD_ZAP + i, 0, bx + 18.5f, 953, 0.68f, false, false, ss_rgba(0xFFFFFF, got ? 1 : 0.14f));
    }
}

static void
stat(struct vkr *r, float cx, float y, char const *label, char const *value, uint32_t col)
{
    ctext(r, VKR_SANS_BOLD, 20, cx, y, ss_rgba(0xA79FD6, 1), label);
    ctext(r, VKR_DISPLAY, 32, cx, y + 28, ss_rgba(col, 1), value);
}

static void cat_card(struct app *a, struct vkr *r);
static void shard_card(struct app *a, struct vkr *r);

static void
lesson_panel(struct app *a, struct vkr *r)
{
    struct ss_game const *g = &a->game;
    int type = g->lesson;
    float cx = FX + FW / 2, y = FY + 56, pulse = 0.55f + 0.45f * ss_sin(a->t * 7);
    uint32_t col = ss_bubble_colour(type);
    vkr_rrect(r, cx - 520, y, 1040, 176, 24, ss_rgba(0x120B2E, 0.93f));
    vkr_ring(r, cx - 520, y, 1040, 176, 24, 4, ss_rgba(col, 1));
    char b[96];
    snprintf(b, sizeof(b), "NEW: THE %s BUBBLE", k_special[type]);
    ctext(r, VKR_DISPLAY, 36, cx, y + 20, ss_rgba(col, 1), b);
    if (g->lesson_step == 0) {
        snprintf(b, sizeof(b), "Walk into the falling %s to pick it up", k_special[type]);
        ctext(r, VKR_SANS_BOLD, 28, cx, y + 93, ss_rgba(0xFFFFFF, 1), b);
    } else if (g->lesson_step == 1) {
        glyph(r, PAD_R1, cx - 130, y + 112);
        text(r, VKR_SANS_BOLD, 28, cx - 74, y + 93, ss_rgba(0xFFFFFF, 1), "Now blow it!");
    } else {
        ctext(r, VKR_SANS_BOLD, 28, cx, y + 78, ss_rgba(0xFFFFFF, 1),
              type == SS_BOMB ? "Get clear! It bursts in three seconds and takes monsters with it."
              : type == SS_ZAP ? "Lightning leaps from one monster to the next."
              : type == SS_ICE ? "Freezes a monster solid, or a pool of lava into a crust you can cross."
                               : "A wave runs off and sweeps monsters away.");
        ctext(r, VKR_SANS, 24, cx, y + 124, ss_rgba(0xC9C3EC, 1), "R1 blows it, five for each one you pick up. Square still blows a plain bubble.");
    }
    if (g->lesson_step == 1)
        for (int n = 0; n < 2; n++) {
            struct ss_player const *p = &g->players[n];
            if (p->active && p->ammo > 0 && p->special == type)
                vkr_ring(r, n ? 1920 - 12 - 168 : 12, 486, 168, 120, 14, 5, ss_rgba(0xFDE047, pulse));
        }
}

static void
draw_game(struct app *a, struct vkr *r)
{
    struct ss_game const *g = &a->game;
    float sx = 0, sy = 0;
    if (g->shake > 0.2f && a->screen == APP_SC_PLAY) {
        sx = ss_round((rnd(a) - 0.5f) * g->shake) * 3;
        sy = ss_round((rnd(a) - 0.5f) * g->shake) * 3;
    }
    vkr_rect(r, 0, 0, 1920, 1080, ss_rgba(0x0B0918, 1));
    ss_playfield(r, &a->art, g, FX + sx, FY + sy);
    if (a->crt) {
        vkr_scanlines(r, FX, FY, FW, FH, 3.0f * vkr_scale(r), ss_rgba(0x000000, 1), 0.28f);
        vkr_vignette(r, FX, FY, FW, FH, FX + FW / 2, FY + FH / 2, 520, 960, ss_rgba(0x04020E, 1), 0.65f);
    }
    uint32_t bg = ss_rgba(0x0B0918, 1);
    vkr_rect(r, 0, 0, 1920, FY, bg);
    vkr_rect(r, 0, FY + FH, 1920, 1080 - FY - FH, bg);
    vkr_rect(r, 0, FY, FX, FH, bg);
    vkr_rect(r, FX + FW, FY, 1920 - FX - FW, FH, bg);
    vkr_ring(r, FX - 3, FY - 3, FW + 6, FH + 6, 4, 3, ss_rgba(g->level.world == 4 ? 0xC084FC : g->level.world == 3 ? 0xFF8A3C : g->level.world == 2 ? 0xD8F2FF : g->level.world ? 0x67D8F0 : 0xA78BFA, 0.5f));

    char s[32], b[96];
    text(r, VKR_DISPLAY, 24, 28, 14, ss_rgba(0xC4B5FD, 1), "1P");
    number(s, sizeof(s), g->players[0].score);
    text(r, VKR_DISPLAY, 32, 88, 9, ss_rgba(0xFFFFFF, 1), s);
    hearts(r, 28, 56, g->players[0].lives, g->players[0].hits, 0);
    if (g->two_players) {
        rtext(r, VKR_DISPLAY, 24, 1892, 14, ss_rgba(0x5EEAD4, 1), "2P");
        number(s, sizeof(s), g->players[1].score);
        rtext(r, VKR_DISPLAY, 32, 1832, 9, ss_rgba(0xFFFFFF, 1), s);
        int n = g->players[1].lives < 5 ? g->players[1].lives : 5;
        hearts(r, 1892 - n * 34 - (g->players[1].lives > 5 ? 48 : 0), 56, g->players[1].lives, g->players[1].hits, 1);
    } else {
        int hi = a->nscores ? a->scores[0].score : 0;
        number(s, sizeof(s), ss_game_score(g) > hi ? ss_game_score(g) : hi);
        rtext(r, VKR_DISPLAY, 24, 1892, 14, ss_rgba(0xFCD34D, 1), "HI SCORE");
        rtext(r, VKR_DISPLAY, 32, 1892, 48, ss_rgba(0xFFFFFF, 1), s);
    }

    struct ss_enemy const *boss = ss_game_boss(g);
    if (g->bonus) {
        snprintf(b, sizeof(b), "%s \xC2\xB7 %d", g->bonus_kind == SS_TREASURY ? "WIZARD'S TREASURY" : "SECRET VAULT",
                 (int)ss_ceil(g->bonus_t > 0 ? g->bonus_t : 0));
        ctext(r, VKR_DISPLAY, 32, 960, 28, ss_rgba(0xFCD34D, 1), b);
    } else if (g->level.boss) {
        ctext(r, VKR_DISPLAY, 24, 960, 10, ss_rgba(0xFCD34D, 1), g->level.world == 4 ? "GRUBBLE" : g->level.world == 3 ? "THE MAGMA GOLEM" : g->level.world == 2 ? "THE GREAT FROST YETI" : g->level.world ? "CAPTAIN OCTOBUB" : "KING BLOBBER");
        float f = boss ? (float)boss->hp / (float)boss->max_hp : 0;
        vkr_rrect(r, 660, 52, 600, 26, 8, ss_rgba(0x1F173B, 1));
        if (f > 0)
            vkr_rect_gradh(r, 664, 56, 592 * f, 18, ss_rgba(0xF43F5E, 1), ss_rgba(0xFDE047, 1));
        vkr_ring(r, 660, 52, 600, 26, 8, 2, ss_rgba(0xA78BFA, 0.5f));
    } else {
        snprintf(b, sizeof(b), "ROUND %d  %s", g->level.number, g->level.name);
        ctext(r, VKR_DISPLAY, 32, 960, 14, ss_rgba(0xFCD34D, 1), b);
        float f = 1 - ss_clamp(g->stage_t / SS_HURRY_AT, 0, 1);
        vkr_rrect(r, 760, 62, 400, 18, 7, ss_rgba(0x1F173B, 1));
        if (f > 0)
            vkr_rrect(r, 763, 65, 394 * f, 12, 5, ss_rgba(f > 0.45f ? 0x4ADE80 : f > 0.2f ? 0xFBBF24 : 0xF43F5E, 1));
        if (g->hurry && ((int)(a->t * 4)) % 2 == 0)
            ctext(r, VKR_DISPLAY_SEMI, 24, 960, 56, ss_rgba(0xFB7185, 1), "HURRY UP!");
    }
    if (a->test_run)
        text(r, VKR_MONO_BOLD, 18, 360, 62, ss_rgba(0xFB7185, 1), "TEST RUN");

    for (int i = 0; i < SS_HEART_PIECES; i++) {
        bool got = i < g->pieces + g->pieces_due;
        float pitch = 144.0f / SS_HEART_PIECES;
        vkr_rrect(r, 28 + i * pitch, 91, pitch - 3, 11, 4, ss_rgba(got ? 0xFB7185 : 0x2E2552, 1));
    }
    for (int i = 0; i < (g->two_players ? 2 : 1); i++) {
        if (g->combo[i] < 2 || g->combo_t[i] <= 0 || g->state != SS_ST_PLAYING)
            continue;
        float cx = i ? FX + FW - 190 : FX + 190, y = FY + 62;
        vkr_rrect(r, cx - 118, y, 236, 74, 14, ss_rgba(0x070512, 0.72f));
        snprintf(b, sizeof(b), "COMBO %d", g->combo[i]);
        ctext(r, VKR_DISPLAY, 32, cx, y + 9, ss_rgba(g->combo[i] >= SS_COMBO_PIECE ? 0xFCD34D : 0x6EE7B7, 1), b);
        vkr_rect(r, cx - 100, y + 54, 200 * ss_clamp(g->combo_t[i] / SS_COMBO_TIME, 0, 1), 9, ss_rgba(0xFDE047, 1));
    }
    int paws = g->paws + (g->paw_due && g->paws < SS_PAWS);
    for (int i = 0; i < SS_PAWS; i++)
        ss_sprite(r, &a->art, SPR_PAW, 0, 24 + i * 29, 1046, 0.5f, false, false, ss_rgba(0xFFFFFF, i < paws ? 1 : 0.16f));
    if (g->paws >= SS_PAWS && !g->cat.active) {
        float lit = 0.55f + 0.45f * ss_sin(a->t * 6);
        vkr_rrect(r, 8, 984, 176, 36, 18, ss_rgba(0x2A1052, 0.9f));
        vkr_ring(r, 8, 984, 176, 36, 18, 3, ss_rgba(0xFCD34D, lit));
        glyph(r, PAD_TRIANGLE, 14, 1002);
        text(r, VKR_SANS_BOLD, 20, 62, 991, ss_rgba(0xFDE68A, 1), "CALL CAT");
    }
    side_panel(a, r, 0, 0);
    shard_row(a, r, 0);
    if (g->two_players)
        side_panel(a, r, 1, 1728);
    else {
        snprintf(s, sizeof(s), "%d/%d", g->level_index + 1, SS_LEVELS);
        stat(r, 1824, 140, "ROUND", s, 0xFCD34D);
        snprintf(s, sizeof(s), "%d", ss_game_enemies_left(g));
        stat(r, 1824, 240, "MONSTERS", s, 0xFB7185);
        snprintf(s, sizeof(s), "%d", g->total_popped);
        stat(r, 1824, 340, "POPPED", s, 0x6EE7B7);
        snprintf(s, sizeof(s), "%dx", g->max_chain);
        stat(r, 1824, 440, "BEST CHAIN", s, 0x7DD3FC);
        snprintf(s, sizeof(s), "%d", g->best_combo);
        stat(r, 1824, 540, "BEST COMBO", s, 0xFCD34D);
        struct { uint32_t b; char const *l; } const k[4] = {{PAD_CROSS, "Jump"}, {PAD_SQUARE, "Bubble"}, {PAD_R1, "Special"}, {PAD_OPTIONS, "Pause"}};
        for (int i = 0; i < 4; i++) {
            float y = 680 + i * 90, w = k[i].b == PAD_OPTIONS ? 112 : k[i].b == PAD_R1 ? 42 : 38;
            glyph(r, k[i].b, 1824 - w / 2, y);
            ctext(r, VKR_SANS_BOLD, 20, 1824, y + 26, ss_rgba(0xA79FD6, 1), k[i].l);
        }
    }
    if (g->lesson && g->card_t <= 0 && g->state == SS_ST_PLAYING)
        lesson_panel(a, r);
    if (g->card_t > 0) {
        if (g->card_kind == 1)
            shard_card(a, r);
        else
            cat_card(a, r);
    }
}

static void
cat_card(struct app *a, struct vkr *r)
{
    float t = SS_CAT_CARD - a->game.card_t;
    float in = ss_min(1, t / 0.18f), out = ss_min(1, a->game.card_t / 0.2f), k = ss_min(in, out);
    vkr_rect(r, FX, FY, FW, FH, ss_rgba(0x0B0620, 0.66f * k));
    float w = 480, h = 570, grow = 0.7f + 0.3f * k + (in < 1 ? 0 : ss_sin(t * 9) * 0.008f);
    float cx = FX + FW / 2, cy = FY + FH / 2 - 40, x = cx - w * grow / 2, y = cy - h * grow / 2;
    vkr_rrect(r, x - 16, y - 16, w * grow + 32, h * grow + 32, 34, ss_rgba(0xF59E0B, k));
    vkr_rrect(r, x - 8, y - 8, w * grow + 16, h * grow + 16, 28, ss_rgba(0x2A1052, k));
    if (a->art.cat_card >= 0)
        vkr_image(r, a->art.cat_card, x, y, w * grow, h * grow, 20, ss_rgba(0xFFFFFF, k));
    logo(r, 110, cx, cy + h / 2 + 22, 0xFF9AD5, 0x3B0A45, "MEOW!", false);
}

static void
shard_card(struct app *a, struct vkr *r)
{
    static char const *const name[SS_SHARDS] = {"LIGHTNING", "WATER", "ICE", "FIRE"};
    static uint32_t const col[SS_SHARDS] = {0xFDE047, 0x60A5FA, 0x67E8F9, 0xFB923C};
    struct ss_game const *g = &a->game;
    int w = g->card_world < 0 ? 0 : g->card_world >= SS_SHARDS ? SS_SHARDS - 1 : g->card_world;
    float t = SS_SHARD_CARD - g->card_t;
    float in = ss_min(1, t / 0.3f), out = ss_min(1, g->card_t / 0.35f), k = ss_min(in, out);
    float cx = FX + FW / 2, cy = FY + FH / 2;
    vkr_rect(r, FX, FY, FW, FH, ss_rgba(0x070314, 0.78f * k));
    float pw = 900, ph = 640, grow = 0.75f + 0.25f * in, x = cx - pw * grow / 2, y = cy - ph * grow / 2;
    vkr_shadow(r, x, y + 16, pw * grow, ph * grow, 36, 50, ss_rgba(0x000000, 0.6f * k));
    vkr_rrect(r, x - 12, y - 12, pw * grow + 24, ph * grow + 24, 40, ss_rgba(col[w], k));
    vkr_rrect(r, x, y, pw * grow, ph * grow, 30, ss_rgba(0x120A2C, k));
    if (in < 1)
        return;
    float sx = cx, sy = cy - 40;
    for (int i = 0; i < 14; i++) {
        float ang = t * 0.5f + i * (6.2832f / 14), a2 = ang + 0.1f, rr = 250;
        vkr_tri(r, sx, sy, sx + ss_cos(ang) * rr, sy + ss_sin(ang) * rr, sx + ss_cos(a2) * rr, sy + ss_sin(a2) * rr,
                ss_rgba(col[w], 0.16f * k));
    }
    vkr_circle(r, sx, sy, 120 + ss_sin(t * 4) * 6, ss_rgba(col[w], 0.18f * k));
    vkr_circle(r, sx, sy, 80 + ss_sin(t * 4) * 4, ss_rgba(0xFFFFFF, 0.14f * k));
    for (int i = 0; i < 16; i++) {
        float f = ss_mod(t * 0.45f + i * 0.137f, 1), px = sx + ss_sin(i * 2.3f + t * 1.4f) * (150 + i % 4 * 24);
        vkr_circle(r, px, sy + 150 - f * 330, 3 + i % 3 * 2, ss_rgba(0xFFF7D1, (1 - f) * k));
    }
    float bob = ss_sin(t * 3.2f) * 8;
    ss_sprite(r, &a->art, SPR_CHERRY + SS_SHARD_ZAP + w, 0, sx, sy + bob, 5.4f, false, false, ss_rgba(0xFFFFFF, k));
    ctext(r, VKR_DISPLAY_SEMI, 34, cx, y + 40, ss_rgba(0xFFF3D6, k), "SOAPSTONE SHARD");
    logo(r, 92, cx, sy + 150, col[w], 0x2A1052, "COLLECTED!", false);
    char b[64];
    snprintf(b, sizeof(b), "THE %s SHARD IS YOURS", name[w]);
    ctext(r, VKR_DISPLAY, 36, cx, sy + 262, ss_rgba(col[w], k), b);
    snprintf(b, sizeof(b), "%s bubbles now drop: pick one up for five shots.", name[w]);
    ctext(r, VKR_SANS_BOLD, 26, cx, sy + 312, ss_rgba(0xD9D4F5, k), b);
    snprintf(b, sizeof(b), "SHARD %d OF 4", w + 1);
    ctext(r, VKR_MONO, 22, cx, y + 88, ss_rgba(0xA79FD6, k), b);
}

static void
draw_toast(struct app *a, struct vkr *r)
{
    if (a->toast_t <= 0)
        return;
    float in = ss_min(1, (4.0f - a->toast_t) * 5), out = ss_min(1, a->toast_t * 3);
    float y = 108 - (1 - ss_min(in, out)) * 240;
    struct trophy const *t = &k_trophies[a->toast];
    panel(r, 1200, y, 496, 108);
    vkr_circle(r, 1256, y + 54, 30, ss_rgba(k_tier_col[t->tier], 1));
    vkr_circle_ring(r, 1256, y + 54, 20, 4, ss_rgba(0x120E28, 0.8f));
    text(r, VKR_DISPLAY_SEMI, 24, 1308, y + 20, ss_rgba(0xFCD34D, 1), "TROPHY UNLOCKED");
    text(r, VKR_SANS_BOLD, 26, 1308, y + 58, ss_rgba(0xFFFFFF, 1), t->name);
}

static bool
nav(struct app_input const *in, int *sel, int count)
{
    if (in->pressed & PAD_UP) {
        *sel = (*sel + count - 1) % count;
        ss_audio_ui_move();
        return true;
    }
    if (in->pressed & PAD_DOWN) {
        *sel = (*sel + 1) % count;
        ss_audio_ui_move();
        return true;
    }
    return false;
}

static void
frame_title(struct app *a, struct app_input const *in, struct vkr *r, float dt)
{
    int ids[10], n = title_items(a, ids);
    if (a->sel >= n)
        a->sel = 0;
    nav(in, &a->sel, n);
    draw_title(a, r, dt);
    if (!(in->pressed & PAD_CROSS) || a->screen_t < 0.15f)
        return;
    ss_audio_ui_confirm();
    switch (ids[a->sel]) {
    case MI_CONTINUE:
        if (a->saved.two) {
            go(a, APP_SC_JOIN);
            a->page = a->saved.round;
            a->resume = true;
        } else
            begin_run(a, false, a->saved.round, false, &a->saved);
        break;
    case MI_ONE: tell_story(a, STORY_ONE); break;
    case MI_STORY: tell_story(a, STORY_TITLE); break;
    case MI_TWO: go(a, APP_SC_JOIN); a->page = 1; a->resume = false; break;
    case MI_HELP: go(a, APP_SC_HELP); break;
    case MI_SCORES: go(a, APP_SC_SCORES); break;
    case MI_TROPHIES: go(a, APP_SC_TROPHIES); break;
    case MI_SETTINGS: a->back = APP_SC_TITLE; go(a, APP_SC_SETTINGS); break;
    case MI_SELECT: go(a, APP_SC_SELECT); break;
    default: a->exit = true; break;
    }
}

static void
frame_join(struct app *a, struct app_input const pads[2], struct vkr *r, float dt)
{
    int round = a->page > 0 ? a->page : 1;
    backdrop(a, r, dt, 0.6f);
    panel(r, 460, 200, 1000, 680);
    heading(r, 960, 244, "TWO PLAYERS");
    for (int i = 0; i < 2; i++) {
        float cx = 720 + i * 480;
        ss_wizard(r, &a->art, i, pads[i].connected ? SS_AN_RUN : SS_AN_IDLE, (int)(a->t * (pads[i].connected ? 14 : 7)), cx, 590,
                  i ? -1 : 1, 3, 3, pads[i].connected ? 1 : 0.5f);
        ctext(r, VKR_DISPLAY, 32, cx, 610, ss_rgba(i ? 0x5EEAD4 : 0xC4B5FD, 1), i ? "PUFF" : "PIP");
        ctext(r, VKR_SANS_BOLD, 26, cx, 660, ss_rgba(pads[i].connected ? 0x86EFAC : 0xFCA5A5, 1),
              pads[i].connected ? "Controller ready" : "No controller yet");
    }
    if (pads[1].connected)
        hint(r, 720, 760, PAD_CROSS, "Start (either controller)");
    else
        ctext(r, VKR_SANS, 27, 960, 740, ss_rgba(0xD9D4F5, 1), "Turn on a second controller, press its PS button and choose a user.");
    hint(r, 890, 830, PAD_CIRCLE, "Back");
    if ((pads[0].pressed | pads[1].pressed) & PAD_CIRCLE) {
        ss_audio_ui_back();
        to_title(a);
    }
    else if (pads[1].connected && a->screen_t > 0.3f && ((pads[0].pressed | pads[1].pressed) & PAD_CROSS)) {
        ss_audio_ui_confirm();
        if (!a->resume && round == 1)
            tell_story(a, STORY_TWO);
        else
            begin_run(a, true, round, false, a->resume ? &a->saved : NULL);
    }
}

static void
frame_story(struct app *a, struct app_input const pads[2], struct vkr *r)
{
    uint32_t pressed = pads[0].pressed | pads[1].pressed;
    vkr_rect(r, 0, 0, 1920, 1080, ss_rgba(0x07040F, 1));
    int page = a->art.story[a->story_page];
    float in = ss_min(1, a->screen_t / 0.35f);
    if (page >= 0) {
        float shown = 1080.0f / (1920.0f * 1020.0f / 1530.0f);
        vkr_image_uv(r, page, 0, 0, 1920, 1080, 0, 1 - shown, 1, 1, ss_rgba(0xFFFFFF, in));
    }
    bool last = a->story_page == 3;
    char const *label = last ? (a->story_next == STORY_TITLE ? "Back to title" : "Begin the quest") : "Next";
    float card_w = 920, card_x = 960 - card_w / 2, card_y = 20, mid = card_y + 38;
    vkr_shadow(r, card_x, card_y + 6, card_w, 76, 24, 26, ss_rgba(0x000000, 0.5f));
    vkr_rrect(r, card_x, card_y, card_w, 76, 24, ss_rgba(0x000000, 0.94f));
    vkr_ring(r, card_x, card_y, card_w, 76, 24, 2, ss_rgba(0x4C4180, 0.9f));
    for (int i = 0; i < 4; i++)
        vkr_circle(r, 960 - 54 + i * 36, mid, i == a->story_page ? 9 : 6, ss_rgba(i == a->story_page ? 0xFCD34D : 0x4C4180, 1));
    hint(r, card_x + 36, mid, PAD_TRIANGLE, "Skip story");
    hint(r, card_x + card_w - 36 - 50 - vkr_text_width(r, VKR_SANS_BOLD, 26, label), mid, PAD_CROSS, label);
    if (a->screen_t < 0.4f)
        return;
    bool done = (pressed & (PAD_TRIANGLE | PAD_OPTIONS)) != 0;
    if (a->story_next == STORY_TITLE)
        done = done || (pressed & PAD_CIRCLE);
    if (pressed & PAD_CROSS) {
        ss_audio_ui_confirm();
        if (last)
            done = true;
        else {
            a->story_page++;
            a->screen_t = 0;
        }
    }
    if (!done)
        return;
    if (a->story_next == STORY_TITLE)
        go(a, APP_SC_TITLE);
    else
        start_run(a, a->story_next == STORY_TWO, 1, false);
}

static void
draw_world_card(struct app *a, struct vkr *r)
{
    float t = CARD_TIME - a->card_t;
    bool castle = a->game.level.number > 4 * SS_PER_WORLD;
    bool ember = a->game.level.number > 3 * SS_PER_WORLD && !castle, snow = a->game.level.number > 2 * SS_PER_WORLD && !ember;
    int bg = a->art.bg[castle ? 4 : ember ? 3 : snow ? 2 : 1];
    vkr_rect(r, 0, 0, 1920, 1080, ss_rgba(0x04101E, 1));
    if (bg >= 0)
        vkr_image(r, bg, 0, -60 - t * 6, 1920, 1200, 0, 0xFFFFFFFFu);
    if (castle)
        ss_sprite(r, &a->art, SPR_BOSS, (int)(t * 7) % 8, 960, 790 - t * 14, 3.0f, false, false, ss_rgba(0x12041E, 0.85f));
    else if (ember)
        ss_sprite(r, &a->art, SPR_GOLEM, 0, 960, 760 - t * 14, 3.2f, false, false, ss_rgba(0x1A0804, 0.8f));
    else if (snow)
        ss_sprite(r, &a->art, SPR_YETI, 0, 960, 800 - t * 14, 4.6f, false, false, ss_rgba(0x061426, 0.8f));
    else
        ss_sprite(r, &a->art, SPR_OCTO, (int)(t * 5), 960, 800 - t * 22, 3.2f, false, false, ss_rgba(0x061426, 0.8f));
    for (int i = 0; i < 34; i++) {
        float x = ss_mod(i * 257.0f + ss_sin(t * 1.3f + i) * 26, 1920), y = 1100 - ss_mod(i * 149.0f + t * (90 + i % 5 * 34), 1160);
        if (castle)
            vkr_circle(r, x, y, 3 + i % 3 * 2, ss_rgba(i % 3 ? 0xC084FC : 0xFDE047, 0.7f));
        else if (ember)
            vkr_rect(r, x, y, 4 + i % 3 * 3, 4 + i % 3 * 3, ss_rgba(i % 3 ? 0xFF9A30 : 0xFFE070, 0.75f));
        else if (snow)
            vkr_circle(r, x, 1080 - y, 3 + i % 4 * 2, ss_rgba(0xEAF8FF, 0.7f));
        else
            ss_bubble(r, &a->art, 0xA5F3FC, x, y, 8 + i % 4 * 6, 0.45f);
    }
    static int const k_swim[3] = {SS_PUFFER, SS_JELLY, SS_CRAB};
    for (int i = 0; i < 3; i++) {
        float x = -140 + t * 250 + i * 190;
        static int const k_snow[3] = {SS_SNOWLING, SS_PENGUIN, SS_SNOWLING};
        static int const k_ash[3] = {SS_IMP, SS_SHELL, SS_IMP};
        static int const k_court[3] = {SS_BLOBBER, SS_WISP, SS_SPITTER};
        ss_monster(r, &a->art, castle ? k_court[i] : ember ? k_ash[i] : snow ? k_snow[i] : k_swim[i], (int)(t * 7) + i, x, 800 + ss_sin(t * 3 + i * 2) * 28, 1.7f, 1, false, false, 1);
    }
    float in = ss_min(1, t * 2);
    vkr_rect_gradh(r, 0, 210, 960, 330, ss_rgba(0x04101E, 0), ss_rgba(0x04101E, 0.8f * in));
    vkr_rect_gradh(r, 960, 210, 960, 330, ss_rgba(0x04101E, 0.8f * in), ss_rgba(0x04101E, 0));
    ss_label(r, 64, 960, 236, castle ? 0xD8B4FE : ember ? 0xFFB36B : 0x9FE8FF, castle ? "WORLD 5" : ember ? "WORLD 4" : snow ? "WORLD 3" : "WORLD 2", in);
    ss_label(r, 92, 960, 330, 0xFCD34D, castle ? "GRUBBLE'S CASTLE" : ember ? "EMBERPEAK" : snow ? "FROSTPEAK" : "DEEP BUBBLE SEA", in);
    ctext(r, VKR_SANS_BOLD, 34, 960, 470, ss_rgba(0xE0F2FE, in),
          castle ? "He has the whole Soapstone. Go and take it back." : ember ? "The mountain is burning. Fire will not help you here: bring ice and water." : snow ? "Something big is stamping about at the summit." : "Something with eight arms is waiting at the bottom.");
    if (t > 0.6f)
        hint(r, 880, 990, PAD_CROSS, castle || ember ? "Go in" : snow ? "Climb" : "Dive in");
    float dark = ss_max(1 - t / 0.35f, 1 - a->card_t / 0.35f);
    if (dark > 0)
        vkr_rect(r, 0, 0, 1920, 1080, ss_rgba(0x04101E, ss_min(1, dark)));
}

static void
draw_intro(struct app *a, struct vkr *r)
{
    struct ss_game const *g = &a->game;
    int n = g->level.number > 0 ? g->level.number : 1;
    int world = (n - 1) / SS_PER_WORLD + 1, num = (n - 1) % SS_PER_WORLD + 1;
    float t = INTRO_TIME - a->intro_t, in = ss_min(1, t / 0.25f), out = ss_min(1, a->intro_t / 0.2f), k = ss_min(in, out);
    vkr_rect(r, 0, 0, 1920, 1080, ss_rgba(0x000000, 1));
    char b[48];
    snprintf(b, sizeof(b), "WORLD %d - %d", world, num);
    ss_label(r, 92, 960, 330, 0xFFFFFF, b, k);
    ss_label(r, 56, 960, 470, g->level.boss ? 0xFB7185 : 0xFCD34D, g->level.name, k);
    if (g->level.boss)
        ss_label(r, 34, 960, 556, 0xFB7185, "BOSS FIGHT", k);
    int shown = g->two_players ? 2 : 1;
    for (int i = 0; i < shown; i++) {
        float cx = shown == 1 ? 900 : 700 + i * 440;
        ss_wizard(r, &a->art, i, SS_AN_IDLE, (int)(a->t * 7), cx, 790, i ? -1 : 1, 2.6f, 2.6f, k);
        snprintf(b, sizeof(b), "x %d", g->players[i].lives > 0 ? g->players[i].lives : 0);
        ss_label(r, 64, cx + 170, 724, 0xFFFFFF, b, k);
    }
    if (a->intro_retry)
        ctext(r, VKR_SANS_BOLD, 30, 960, 900, ss_rgba(0xA79FD6, k), "Try again");
    if (t > 0.6f)
        hint(r, 880, 1000, PAD_CROSS, "Go");
}

static void
frame_play(struct app *a, struct app_input const pads[2], struct vkr *r, float dt)
{
    struct ss_game *g = &a->game;
    uint32_t pressed = pads[0].pressed | (a->two ? pads[1].pressed : 0);
    bool lost = !pads[0].connected || (a->two && !pads[1].connected);
    if ((pressed & PAD_OPTIONS) || lost) {
        if (g->state != SS_ST_GAME_OVER && g->state != SS_ST_VICTORY) {
            go(a, APP_SC_PAUSE);
            if (a->intro_t > 0)
                draw_intro(a, r);
            else if (a->card_t > 0)
                draw_world_card(a, r);
            else
                draw_game(a, r);
            return;
        }
    }
    for (int i = 0; i < (a->two ? 2 : 1); i++) {
        a->pend[i].jump_pressed |= (pads[i].pressed & PAD_CROSS) != 0;
        a->pend[i].blow_pressed |= (pads[i].pressed & (PAD_SQUARE | PAD_CIRCLE)) != 0;
        a->pend[i].special_pressed |= (pads[i].pressed & PAD_R1) != 0;
        a->pend[i].cat_pressed |= (pads[i].pressed & PAD_TRIANGLE) != 0;
    }
    if (a->card_t > 0) {
        a->card_t -= dt;
        if ((pressed & PAD_CROSS) && a->card_t < CARD_TIME - 0.6f)
            a->card_t = 0;
        memset(a->pend, 0, sizeof(a->pend));
        a->acc = 0;
        draw_world_card(a, r);
        return;
    }
    if (a->intro_t > 0) {
        a->intro_t -= dt;
        if ((pressed & PAD_CROSS) && a->intro_t < INTRO_TIME - 0.6f)
            a->intro_t = 0;
        memset(a->pend, 0, sizeof(a->pend));
        a->acc = 0;
        draw_intro(a, r);
        return;
    }
    a->acc += dt;
    while (a->acc >= SS_STEP && a->card_t <= 0 && a->intro_t <= 0) {
        struct ss_input in[2];
        memset(in, 0, sizeof(in));
        for (int i = 0; i < (a->two ? 2 : 1); i++) {
            in[i] = a->pend[i];
            in[i].left = (pads[i].held & PAD_LEFT) != 0;
            in[i].right = (pads[i].held & PAD_RIGHT) != 0;
            in[i].jump_held = (pads[i].held & PAD_CROSS) != 0;
        }
        if (ss_game_step(g, in))
            memset(a->pend, 0, sizeof(a->pend));
        a->acc -= SS_STEP;
        handle_events(a);
    }
    draw_game(a, r);
    if (g->state == SS_ST_GAME_OVER || g->state == SS_ST_VICTORY) {
        a->end_wait += dt;
        if (a->end_wait > 1.6f)
            end_run(a);
    }
}

static void
frame_pause(struct app *a, struct app_input const pads[2], struct vkr *r)
{
    static char const *const items[3] = {"RESUME", "SETTINGS", "QUIT TO TITLE"};
    struct app_input in = pads[0];
    if (a->two)
        in.pressed |= pads[1].pressed;
    bool lost = !pads[0].connected || (a->two && !pads[1].connected);
    nav(&in, &a->sel, 3);
    if (a->intro_t > 0)
        draw_intro(a, r);
    else if (a->card_t > 0)
        draw_world_card(a, r);
    else
        draw_game(a, r);
    vkr_rect(r, 0, 0, 1920, 1080, ss_rgba(0x070512, 0.78f));
    panel(r, 640, 220, 640, 660);
    heading(r, 960, 262, "PAUSED");
    char b[96];
    snprintf(b, sizeof(b), "Round %d  %s", a->game.level.number, a->game.level.name);
    ctext(r, VKR_SANS, 26, 960, 338, ss_rgba(0xC9C3EC, 1), b);
    for (int i = 0; i < 3; i++)
        menu_row(a, r, 710, 430 + i * 104, 500, 74, i == a->sel, 0xFCD34D, items[i]);
    if (lost)
        ctext(r, VKR_SANS_BOLD, 26, 960, 800, ss_rgba(0xFCA5A5, 1),
              !pads[0].connected ? "Controller 1 disconnected" : "Controller 2 disconnected");
    else if (a->sel == 2)
        ctext(r, VKR_SANS, 22, 960, 806, ss_rgba(0xC9C3EC, 1), "Resume this run from the title: the round starts again, lost lives stay lost.");
    else
        hint(r, 880, 826, PAD_CROSS, "Select");
    if (a->screen_t < 0.15f || lost)
        return;
    bool resume = (in.pressed & (PAD_OPTIONS | PAD_CIRCLE)) != 0;
    if (in.pressed & PAD_CROSS) {
        ss_audio_ui_confirm();
        if (a->sel == 0)
            resume = true;
        else if (a->sel == 1) {
            a->back = APP_SC_PAUSE;
            go(a, APP_SC_SETTINGS);
        } else
            to_title(a);
    }
    if (resume) {
        memset(a->pend, 0, sizeof(a->pend));
        a->acc = 0;
        go(a, APP_SC_PLAY);
    }
}

static void
tell_ending(struct app *a, bool only)
{
    a->outro_page = 0;
    a->outro_only = only;
    go(a, APP_SC_OUTRO);
    ss_audio_music(SS_TRK_TITLE);
}

static void
roll_credits(struct app *a)
{
    a->roll = 0;
    a->egg_count = 0;
    a->egg_t = 0;
    memset(a->puff, 0, sizeof(a->puff));
    go(a, APP_SC_CREDITS);
    ss_audio_music(SS_TRK_ENDING);
}

static void
frame_outro(struct app *a, struct app_input const pads[2], struct vkr *r)
{
    uint32_t pressed = pads[0].pressed | pads[1].pressed;
    vkr_rect(r, 0, 0, 1920, 1080, ss_rgba(0x07040F, 1));
    int page = a->art.ending[a->outro_page];
    if (page >= 0)
        vkr_image_uv(r, page, 0, 0, 1920, 1080, 0, 0, 1, 1, ss_rgba(0xFFFFFF, ss_min(1, a->screen_t / 0.6f)));
    bool last = a->outro_page == 3;
    char const *label = "Next";
    float card_w = 920, card_x = 960 - card_w / 2, card_y = 20, mid = card_y + 38;
    vkr_shadow(r, card_x, card_y + 6, card_w, 76, 24, 26, ss_rgba(0x000000, 0.5f));
    vkr_rrect(r, card_x, card_y, card_w, 76, 24, ss_rgba(0x000000, 0.94f));
    vkr_ring(r, card_x, card_y, card_w, 76, 24, 2, ss_rgba(0x4C4180, 0.9f));
    for (int i = 0; i < 4; i++)
        vkr_circle(r, 960 - 54 + i * 36, mid, i == a->outro_page ? 9 : 6, ss_rgba(i == a->outro_page ? 0xFCD34D : 0x4C4180, 1));
    hint(r, card_x + 36, mid, PAD_TRIANGLE, "Skip to credits");
    hint(r, card_x + card_w - 36 - 50 - vkr_text_width(r, VKR_SANS_BOLD, 26, label), mid, PAD_CROSS, label);
    if (a->screen_t < 0.8f)
        return;
    if (pressed & (PAD_TRIANGLE | PAD_OPTIONS)) {
        roll_credits(a);
    } else if (pressed & PAD_CROSS) {
        ss_audio_ui_confirm();
        if (last)
            roll_credits(a);
        else {
            a->outro_page++;
            a->screen_t = 0;
        }
    }
}

enum { CR_TITLE, CR_HEAD, CR_BIG, CR_LINE, CR_SHARDS, CR_WIZARD, CR_CAT, CR_GRUBBLE, CR_GUARD, CR_MONSTERS, CR_END, CR_GAP };
static struct credit { int what, arg; float h; char const *text; } const k_credits[] = {
    {CR_TITLE, 0, 130, "SUDS & SORCERY"},
    {CR_HEAD, 0, 80, "The Elemental Shards Restored"},
    {CR_SHARDS, 0, 170, ""},
    {CR_BIG, 0, 110, "Congratulations!"},
    {CR_LINE, 0, 46, "Pip's adventure is complete, but many mysteries"},
    {CR_LINE, 0, 46, "still bubble beneath the surface..."},
    {CR_GAP, 0, 200, ""},
    {CR_HEAD, 0, 70, "WRITTEN BY"},
    {CR_BIG, 0, 100, "SuperFurry"},
    {CR_GAP, 0, 160, ""},
    {CR_HEAD, 0, 120, "STARRING"},
    {CR_WIZARD, 0, 320, "Pip, a true wizard at last"},
    {CR_WIZARD, 1, 300, "Puff, partner in bubbles"},
    {CR_CAT, 0, 240, "The Cat, who did most of the work"},
    {CR_GRUBBLE, 0, 260, "Grubble, now on mop duty"},
    {CR_GAP, 0, 80, ""},
    {CR_HEAD, 0, 120, "THE GUARDIANS"},
    {CR_GUARD, SS_KING, 320, "King Blobber"},
    {CR_GUARD, SS_OCTO, 320, "Captain Octobub"},
    {CR_GUARD, SS_YETI, 320, "The Great Frost Yeti"},
    {CR_GUARD, SS_GOLEM, 320, "The Magma Golem"},
    {CR_GAP, 0, 80, ""},
    {CR_HEAD, 0, 110, "AND ALL THE MONSTERS"},
    {CR_MONSTERS, 0, 130, ""},
    {CR_MONSTERS, 5, 130, ""},
    {CR_MONSTERS, 10, 170, ""},
    {CR_LINE, 0, 46, "No monsters were harmed."},
    {CR_LINE, 0, 46, "They are all just very, very clean now."},
    {CR_GAP, 0, 200, ""},
    {CR_BIG, 0, 100, "Thanks for playing"},
    {CR_GAP, 0, 420, ""},
    {CR_END, 0, 160, "THE END"},
};
#define CREDITS ((int)(sizeof(k_credits) / sizeof(k_credits[0])))
#define CREDIT_SPEED 72.0f
#define EGG_BUBBLES 10

static void
sparkle(struct vkr *r, float x, float y, float s, float a)
{
    uint32_t const c = ss_rgba(0xFFF4B0, a);
    vkr_tri(r, x, y - s, x - s * 0.22f, y, x + s * 0.22f, y, c);
    vkr_tri(r, x, y + s, x - s * 0.22f, y, x + s * 0.22f, y, c);
    vkr_tri(r, x - s, y, x, y - s * 0.22f, x, y + s * 0.22f, c);
    vkr_tri(r, x + s, y, x, y - s * 0.22f, x, y + s * 0.22f, c);
}

static float
credits_length(void)
{
    float h = 0;
    for (int i = 0; i < CREDITS - 1; i++)
        h += k_credits[i].h;
    return 1080 + h - 420;
}

static void
frame_credits(struct app *a, struct app_input const pads[2], struct vkr *r, float dt)
{
    uint32_t pressed = pads[0].pressed | pads[1].pressed, held = pads[0].held | pads[1].held;
    float const end = credits_length(), t = a->t;
    bool const done = a->roll >= end;
    a->roll = ss_min(end, a->roll + CREDIT_SPEED * (held & PAD_CROSS ? 6.0f : 1.0f) * dt);

    vkr_rect_grad(r, 0, 0, 1920, 1080, ss_rgba(0x0B0720, 1), ss_rgba(0x1B1046, 1));
    for (int i = 0; i < 40; i++) {
        float x = (float)((i * 397) % 1900) + 10, y = (float)((i * 211) % 1060) + 10;
        sparkle(r, x, y, 5 + i % 3 * 3, 0.2f + 0.5f * (0.5f + 0.5f * ss_sin(t * 2 + i)));
    }

    float y = 1080 - a->roll;
    for (int i = 0; i < CREDITS; y += k_credits[i].h, i++) {
        struct credit const *c = &k_credits[i];
        if (y > 1100 || y + c->h < -60)
            continue;
        switch (c->what) {
        case CR_TITLE:
            ctext(r, VKR_DISPLAY, 96, 965, y + 5, ss_rgba(0x05030F, 1), c->text);
            ctext(r, VKR_DISPLAY, 96, 960, y, ss_rgba(0xFCD34D, 1), c->text);
            break;
        case CR_HEAD: ctext(r, VKR_SANS_BOLD, 34, 960, y, ss_rgba(0xC4B5FD, 1), c->text); break;
        case CR_BIG: ctext(r, VKR_DISPLAY, 60, 960, y, ss_rgba(0xFFFFFF, 1), c->text); break;
        case CR_LINE: ctext(r, VKR_SANS, 30, 960, y, ss_rgba(0xE9E5FF, 1), c->text); break;
        case CR_SHARDS:
            for (int s = 0; s < 4; s++)
                ss_sprite(r, &a->art, SPR_CHERRY + SS_SHARD_ZAP + s, 0, 735 + s * 150, y + 60 + ss_sin(t * 2 + s) * 10, 2.4f,
                          false, false, 0xFFFFFFFFu);
            break;
        case CR_WIZARD:
            ss_wizard(r, &a->art, c->arg, 0, (int)(t * 6), 960, y + 165, 1, 3.0f, 3.0f, 1);
            ctext(r, VKR_SANS, 30, 960, y + 185, ss_rgba(0xE9E5FF, 1), c->text);
            break;
        case CR_CAT:
            ss_sprite(r, &a->art, SPR_CAT_RUN, (int)(t * 12), 960, y + 80, 3.0f, false, false, 0xFFFFFFFFu);
            ctext(r, VKR_SANS, 30, 960, y + 170, ss_rgba(0xE9E5FF, 1), c->text);
            break;
        case CR_GRUBBLE:
            ss_sprite(r, &a->art, SPR_BOSS_SMALL, (int)(t * 7), 960, y + 100, 1.5f, false, false, 0xFFFFFFFFu);
            ctext(r, VKR_SANS, 30, 960, y + 196, ss_rgba(0xE9E5FF, 1), c->text);
            break;
        case CR_GUARD:
            ss_monster(r, &a->art, c->arg, (int)(t * 7), 960, y + 115, 1.2f, 1, false, false, 1);
            ctext(r, VKR_SANS, 30, 960, y + 250, ss_rgba(0xE9E5FF, 1), c->text);
            break;
        case CR_MONSTERS:
            for (int k = 0; k < 5; k++)
                ss_monster(r, &a->art, c->arg + k, (int)(t * 7) + k, 660 + k * 150, y + 50, 1.5f, 1, false, false, 1);
            break;
        case CR_END:
            ctext(r, VKR_DISPLAY, 130, 966, y + 6, ss_rgba(0x05030F, 1), c->text);
            ctext(r, VKR_DISPLAY, 130, 960, y, ss_rgba(0xFCD34D, 1), c->text);
            for (int s = 0; s < 8; s++) {
                float side = s % 2 ? 1.0f : -1.0f;
                sparkle(r, 960 + side * (380 + (s / 2) * 62), y + 72 + ss_sin(t * 3 + s) * 44, 12 + 9 * (0.5f + 0.5f * ss_sin(t * 5 + s * 2)), 1);
            }
            break;
        default: break;
        }
    }

    if ((pressed & PAD_SQUARE) && a->screen_t > 0.3f)
        for (int i = 0; i < 16; i++)
            if (a->puff[i].t <= 0) {
                a->puff[i].t = 9;
                a->puff[i].x = 170 + rnd(a) * 180;
                a->puff[i].y = 940;
                a->egg_count++;
                ss_audio_ui_move();
                break;
            }
    if (a->egg_count > 0) {
        ss_wizard(r, &a->art, 0, pads[0].held & PAD_SQUARE ? 2 : 0, (int)(t * 8), 150, 1050, 1, 3.0f, 3.0f, 1);
        for (int i = 0; i < 16; i++) {
            if (a->puff[i].t <= 0)
                continue;
            a->puff[i].t -= dt;
            a->puff[i].y -= 130 * dt;
            ss_bubble(r, &a->art, ss_bubble_colour(SS_BLUE), a->puff[i].x + ss_sin(t * 2 + i) * 26, a->puff[i].y, 34, 0.85f);
        }
    }
    if (a->egg_count >= EGG_BUBBLES) {
        a->egg_t += dt;
        float const up = ss_min(1, a->egg_t / 2.5f), gy = 1220 - 540 * up * (2 - up) + ss_sin(t * 2) * 10, gx = 1620;
        ss_sprite(r, &a->art, SPR_BOSS_SMALL, (int)(t * 6), gx + ss_sin(t * 3) * 5, gy, 1.3f, false, false, 0xFFFFFFFFu);
        ss_bubble(r, &a->art, 0xBDF3FF, gx, gy, 130, 0.85f);
        ss_sprite(r, &a->art, SPR_CAT_RUN, 0, gx, gy - 176, 2.4f, false, false, 0xFFFFFFFFu);
        if (up >= 1) {
            ctext(r, VKR_SANS_BOLD, 30, gx, gy + 168, ss_rgba(0xFCD34D, 1), "\"Only 4,000 bubbles");
            ctext(r, VKR_SANS_BOLD, 30, gx, gy + 208, ss_rgba(0xFCD34D, 1), "left to mop up...\"");
        }
    }

    if (done)
        hint(r, 870, 1010, PAD_CROSS, "Continue");
    if (a->screen_t > 0.5f && ((pressed & (PAD_TRIANGLE | PAD_OPTIONS)) || (done && (pressed & PAD_CROSS)))) {
        ss_audio_ui_confirm();
        if (a->outro_only)
            to_title(a);
        else
            go(a, APP_SC_END);
    }
}

static void
frame_end(struct app *a, struct app_input const pads[2], struct vkr *r)
{
    static char const k_chars[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789";
    struct ss_game const *g = &a->game;
    struct app_input in = pads[0];
    if (a->two)
        in.pressed |= pads[1].pressed;
    draw_game(a, r);
    vkr_rect(r, 0, 0, 1920, 1080, ss_rgba(0x070512, 0.84f));
    panel(r, 510, 120, 900, 840);
    ctext(r, VKR_DISPLAY, 64, 964, 166, ss_rgba(0x05030F, 1), a->victory ? "SOAPSTONE SAVED!" : "GAME OVER");
    ctext(r, VKR_DISPLAY, 64, 960, 162, ss_rgba(a->victory ? 0xFCD34D : 0xFB7185, 1), a->victory ? "SOAPSTONE SAVED!" : "GAME OVER");
    char b[128], s[32];
    if (a->victory)
        snprintf(b, sizeof(b), "Grubble is mopping up, the cat is very pleased, and Pip is a true wizard.");
    else
        snprintf(b, sizeof(b), "Reached round %d, %s", g->level_index + 1, ss_stage_names[g->level_index]);
    ctext(r, VKR_SANS, 27, 960, 266, ss_rgba(0xD9D4F5, 1), b);
    number(s, sizeof(s), ss_game_score(g));
    stat(r, 690, 336, "FINAL SCORE", s, 0xFCD34D);
    snprintf(s, sizeof(s), "%dx", g->max_chain);
    stat(r, 960, 336, "BEST CHAIN", s, 0x7DD3FC);
    snprintf(s, sizeof(s), "%d", g->total_popped);
    stat(r, 1230, 336, "POPPED", s, 0x6EE7B7);

    if (a->entering) {
        ctext(r, VKR_DISPLAY, 32, 960, 460, ss_rgba(0xFFFFFF, 1), "NEW HIGH SCORE!");
        for (int i = 0; i < 3; i++) {
            float x = 780 + i * 130;
            bool on = i == a->entry_pos;
            vkr_rrect(r, x, 546, 100, 130, 16, ss_rgba(on ? 0x2E2160 : 0x0B0918, 1));
            vkr_ring(r, x, 546, 100, 130, 16, on ? 4 : 2, ss_rgba(on ? 0xFCD34D : 0x8B7FD0, 1));
            char c[2] = {a->entry[i], 0};
            ctext(r, VKR_DISPLAY, 64, x + 50, 570, ss_rgba(0xFFFFFF, 1), c);
            if (on) {
                vkr_tri(r, x + 36, 536, x + 64, 536, x + 50, 518, ss_rgba(0xFCD34D, 1));
                vkr_tri(r, x + 36, 686, x + 64, 686, x + 50, 704, ss_rgba(0xFCD34D, 1));
            }
        }
        ctext(r, VKR_SANS, 22, 960, 730, ss_rgba(0xA79FD6, 1), "Up and down change the letter, left and right move.");
        hint(r, 890, 870, PAD_CROSS, "Save");
        if (a->screen_t < 0.5f)
            return;
        char const *at = strchr(k_chars, a->entry[a->entry_pos]);
        int n = (int)sizeof(k_chars) - 1, i = at ? (int)(at - k_chars) : 0;
        if (in.pressed & (PAD_UP | PAD_DOWN)) {
            i = (i + ((in.pressed & PAD_UP) ? 1 : n - 1)) % n;
            a->entry[a->entry_pos] = k_chars[i];
            ss_audio_ui_move();
        }
        if (in.pressed & PAD_LEFT) { a->entry_pos = (a->entry_pos + 2) % 3; ss_audio_ui_move(); }
        if (in.pressed & PAD_RIGHT) { a->entry_pos = (a->entry_pos + 1) % 3; ss_audio_ui_move(); }
        if (in.pressed & PAD_CROSS) {
            ss_audio_ui_confirm();
            add_high_score(a);
            a->entering = false;
            a->screen_t = 0;
        }
        return;
    }
    if (a->entry_rank >= 0) {
        snprintf(b, sizeof(b), "Saved at number %d on the table.", a->entry_rank + 1);
        ctext(r, VKR_SANS_BOLD, 27, 960, 462, ss_rgba(0x6EE7B7, 1), b);
    }
    bool can = !a->victory && g->level_index > 0 && a->continues > 0;
    int n = can ? 3 : 2;
    if (a->sel >= n)
        a->sel = 0;
    nav(&in, &a->sel, n);
    float y = 540;
    if (can) {
        snprintf(b, sizeof(b), "CONTINUE  R%d  (%d)", g->level_index + 1, a->continues);
        menu_row(a, r, 700, y, 520, 80, a->sel == 0, 0xFCD34D, b);
        y += 104;
    }
    menu_row(a, r, 700, y, 520, 80, a->sel == n - 2, 0xFCD34D, "NEW GAME");
    menu_row(a, r, 700, y + 104, 520, 80, a->sel == n - 1, 0xFCD34D, "TITLE SCREEN");
    if (can && a->sel == 0)
        ctext(r, VKR_SANS, 22, 960, 862, ss_rgba(0xC9C3EC, 1), "Your only continue this game. Your score starts again from nought.");
    else if (!can && !a->victory && a->continues <= 0)
        ctext(r, VKR_SANS_BOLD, 22, 960, 862, ss_rgba(0xFCA5A5, 1), "No continues left. A new game starts from round 1.");
    hint(r, 880, 920, PAD_CROSS, "Select");
    if (a->screen_t > 0.5f && (in.pressed & PAD_CROSS)) {
        ss_audio_ui_confirm();
        if (can && a->sel == 0) {
            struct saved_run const on = {g->level_index + 1, a->two, a->continues - 1, {SS_START_LIVES, SS_START_LIVES}, {0, 0},
                                         g->letters, g->pieces, g->paws};
            begin_run(a, a->two, on.round, a->test_run, &on);
        } else if (a->sel == n - 2 && !a->test_run)
            tell_story(a, a->two ? STORY_TWO : STORY_ONE);
        else if (a->sel == n - 2)
            start_run(a, a->two, 1, true);
        else
            to_title(a);
    }
}

static void
frame_scores(struct app *a, struct app_input const *in, struct vkr *r, float dt)
{
    backdrop(a, r, dt, 0.62f);
    panel(r, 460, 90, 1000, 880);
    heading(r, 960, 128, "HIGH SCORES");
    uint32_t dim = ss_rgba(0xA79FD6, 1);
    text(r, VKR_SANS_BOLD, 26, 540, 228, dim, "Rank");
    text(r, VKR_SANS_BOLD, 26, 690, 228, dim, "Name");
    text(r, VKR_SANS_BOLD, 26, 880, 228, dim, "Round");
    text(r, VKR_SANS_BOLD, 26, 1060, 228, dim, "Players");
    rtext(r, VKR_SANS_BOLD, 26, 1380, 228, dim, "Score");
    vkr_rect(r, 530, 270, 860, 2, ss_rgba(0xA78BFA, 0.3f));
    for (int i = 0; i < a->nscores; i++) {
        float y = 292 + i * 64;
        char b[32];
        snprintf(b, sizeof(b), "#%02d", i + 1);
        text(r, VKR_MONO_BOLD, 32, 540, y, ss_rgba(0xFCD34D, 1), b);
        text(r, VKR_DISPLAY, 32, 690, y - 3, ss_rgba(0xFFFFFF, 1), a->scores[i].name);
        snprintf(b, sizeof(b), "%d", a->scores[i].level);
        text(r, VKR_MONO, 29, 880, y + 2, ss_rgba(0xDDD6FE, 1), b);
        text(r, VKR_MONO, 29, 1060, y + 2, ss_rgba(0xDDD6FE, 1), a->scores[i].two ? "2" : "1");
        number(b, sizeof(b), a->scores[i].score);
        rtext(r, VKR_MONO_BOLD, 32, 1380, y, ss_rgba(0x7DD3FC, 1), b);
    }
    hint(r, 890, 1020, PAD_CIRCLE, "Back");
    if (in->pressed & (PAD_CIRCLE | PAD_CROSS) && a->screen_t > 0.15f) {
        ss_audio_ui_back();
        go(a, APP_SC_TITLE);
    }
}

static void
frame_trophies(struct app *a, struct app_input const *in, struct vkr *r, float dt)
{
    backdrop(a, r, dt, 0.62f);
    panel(r, 410, 60, 1100, 920);
    heading(r, 960, 92, "TROPHIES");
    char b[64];
    snprintf(b, sizeof(b), "%d of %d unlocked", trophy_count(a), SS_TROPHIES);
    ctext(r, VKR_SANS, 22, 960, 164, ss_rgba(0xC9C3EC, 1), b);
    for (int i = 0; i < SS_TROPHIES; i++) {
        struct trophy const *t = &k_trophies[i];
        bool got = a->trophy_date[i][0] != 0;
        float const step = SS_TROPHIES > 11 ? 748.0f / SS_TROPHIES : 68, y = 204 + i * step;
        vkr_circle(r, 486, y + 32, 22, ss_rgba(got ? k_tier_col[t->tier] : 0x3B3266, 1));
        vkr_circle_ring(r, 486, y + 32, 14, 3, ss_rgba(0x120E28, 0.8f));
        text(r, VKR_SANS_BOLD, 26, 534, y + 4, ss_rgba(0xFFFFFF, got ? 1 : 0.55f), t->name);
        text(r, VKR_SANS, 22, 534, y + 36, ss_rgba(0xC9C3EC, got ? 1 : 0.55f), t->text);
        rtext(r, VKR_DISPLAY_SEMI, 24, 1450, y + 6, ss_rgba(k_tier_col[t->tier], got ? 1 : 0.5f), k_tier[t->tier]);
        rtext(r, VKR_MONO, 18, 1450, y + 40, ss_rgba(0xA79FD6, 1), got ? a->trophy_date[i] : "locked");
    }
    hint(r, 890, 1030, PAD_CIRCLE, "Back");
    if (in->pressed & (PAD_CIRCLE | PAD_CROSS) && a->screen_t > 0.15f) {
        ss_audio_ui_back();
        go(a, APP_SC_TITLE);
    }
}

static void
frame_settings(struct app *a, struct app_input const *in, struct vkr *r, float dt)
{
    static char const *const items[5] = {"MUSIC", "SOUND", "CRT FILTER", "RUMBLE", "BACK"};
    if (a->back == APP_SC_PAUSE) {
        draw_game(a, r);
        vkr_rect(r, 0, 0, 1920, 1080, ss_rgba(0x070512, 0.8f));
    } else
        backdrop(a, r, dt, 0.62f);
    nav(in, &a->sel, 5);
    panel(r, 530, 200, 860, 680);
    heading(r, 960, 240, "SETTINGS");
    for (int i = 0; i < 5; i++) {
        float y = 346 + i * 96;
        menu_row(a, r, 600, y, 720, 74, i == a->sel, 0xFCD34D, items[i]);
        char b[16] = "";
        if (i == 0 || i == 1) {
            int v = i == 0 ? a->music_vol : a->sfx_vol;
            for (int k = 0; k < 10; k++)
                vkr_rrect(r, 1050 + k * 24, y + 22, 18, 30, 4, ss_rgba(k < v ? 0xFCD34D : 0x3B3266, 1));
        } else if (i == 2)
            snprintf(b, sizeof(b), "%s", a->crt ? "ON" : "OFF");
        else if (i == 3)
            snprintf(b, sizeof(b), "%s", a->rumble ? "ON" : "OFF");
        rtext(r, VKR_DISPLAY, 32, 1286, y + 17, ss_rgba(0xFFFFFF, 1), b);
    }
    if (a->sel == 0 || a->sel == 1)
        ctext(r, VKR_SANS_BOLD, 26, 960, 812, ss_rgba(0xA79FD6, 1), "Left / Right to adjust");
    hint(r, 880, 856, PAD_CIRCLE, "Back");
    int step = (in->pressed & PAD_RIGHT) ? 1 : (in->pressed & PAD_LEFT) ? -1 : 0;
    bool cross = (in->pressed & PAD_CROSS) != 0 && a->screen_t > 0.15f;
    if ((a->sel == 0 || a->sel == 1) && step) {
        int *v = a->sel == 0 ? &a->music_vol : &a->sfx_vol;
        *v = clampi(*v + step, 0, 10);
        ss_audio_volumes(a->music_vol, a->sfx_vol);
        ss_audio_ui_move();
    } else if (a->sel == 2 && (step || cross)) {
        a->crt = !a->crt;
        ss_audio_ui_confirm();
    } else if (a->sel == 3 && (step || cross)) {
        a->rumble = !a->rumble;
        if (a->rumble) {
            a->rumble_str[0] = 160;
            a->rumble_t[0] = 0.2f;
        }
        ss_audio_ui_confirm();
    }
    if ((a->screen_t > 0.15f && (in->pressed & PAD_CIRCLE)) || (a->sel == 4 && cross)) {
        ss_audio_ui_back();
        write_save(a);
        int back = a->back;
        go(a, back);
        if (back == APP_SC_PAUSE)
            a->sel = 1;
    }
}

static void
help_line(struct vkr *r, float x, float y, char const *s)
{
    text(r, VKR_SANS, 27, x, y, ss_rgba(0xE9E5FF, 1), s);
}

static void
help_row(struct vkr *r, float y, char const *name, uint32_t col, char const *s)
{
    text(r, VKR_DISPLAY_SEMI, 24, 520, y - 14, ss_rgba(col, 1), name);
    help_line(r, 920, y - 17, s);
}

static void
frame_help(struct app *a, struct app_input const *in, struct vkr *r, float dt)
{
    static char const *const titles[10] = {"HOW TO PLAY", "POWER-UPS", "RARE FINDS", "DRIFTERS", "MONSTERS", "FROSTPEAK", "ELEMENTS", "YOUR BUBBLES", "EMBERPEAK", "THE CASTLE"};
    int page = a->page == 1 ? 7 : a->page == 7 ? 8 : a->page == 8 ? 9 : a->page == 9 ? 6 : a->page > 1 ? a->page - 1 : a->page;
    backdrop(a, r, dt, 0.68f);
    panel(r, 260, 70, 1400, 900);
    heading(r, 960, 100, titles[page]);
    if (page == 0) {
        ss_wizard(r, &a->art, 0, SS_AN_BLOW, (int)(a->t * 10) % 10, 430, 400, 1, 2.4f, 2.4f, 1);
        ss_monster(r, &a->art, SS_BLOBBER, (int)(a->t * 7), 650 + ss_sin(a->t * 2) * 10, 306, 0.95f, 1, false, false, 1);
        ss_bubble(r, &a->art, ss_bubble_colour(SS_BLUE), 650 + ss_sin(a->t * 2) * 10, 306, 52, 1);
        help_line(r, 770, 236, "Blow a bubble straight into a monster to trap it.");
        help_line(r, 770, 282, "Touch the bubble to pop it. Dawdle and it breaks out, red and angry.");
        help_line(r, 770, 328, "Bubbles that touch pop together: bigger chains, better treats.");
        help_line(r, 770, 374, "A chain of five opens the secret vault.");
        help_line(r, 380, 480, "Hold jump as you come down on a bubble to bounce off it.");
        help_line(r, 380, 526, "Drop through a gap in the floor and you come back in at the top.");
        help_line(r, 380, 572, "When the clock runs out the monsters turn angry, then Grubble himself comes.");
        help_line(r, 380, 618, "The last monster standing is always angry.");
        help_line(r, 380, 664, "It takes two hits to lose a life, and each new round heals you. One continue a game.");
        hint(r, 900, 856, PAD_TRIANGLE, "Call your cat: 6 paws, from very quick rounds with a combo of 5");
        char hp[160];
        snprintf(hp, sizeof(hp), "Beat monsters quickly for combos. Heart pieces: take no hit in a round, or reach combo %d. %d make a life.",
                 SS_COMBO_PIECE, SS_HEART_PIECES);
        help_line(r, 380, 892, hp);
        float y = 736;
        float x = glyph(r, PAD_CROSS, 380, y) + 396;
        text(r, VKR_SANS_BOLD, 26, x, y - 17, ss_rgba(0xFFFFFF, 1), "Jump (hold for higher)");
        x = glyph(r, PAD_SQUARE, 900, y) + 916;
        text(r, VKR_SANS_BOLD, 26, x, y - 17, ss_rgba(0xFFFFFF, 1), "Blow a plain bubble (circle too)");
        y = 804;
        x = glyph(r, PAD_OPTIONS, 380, y) + 396;
        text(r, VKR_SANS_BOLD, 26, x, y - 17, ss_rgba(0xFFFFFF, 1), "Pause");
        x = glyph(r, PAD_R1, 900, y) + 916;
        text(r, VKR_SANS_BOLD, 26, x, y - 17, ss_rgba(0xFFFFFF, 1), "Blow your special bubble");
        help_line(r, 380, 852, "Move with the left stick or the D-pad.");
    } else if (page == 1) {
        static struct { int spr; char const *name; uint32_t col; char const *s; } const p[8] = {
            {SPR_CANDY_RANGE, "PINK CANDY", 0xF472B6, "Bubbles fly much further."},
            {SPR_CANDY_SPEED, "BLUE CANDY", 0x60A5FA, "Bubbles fly faster."},
            {SPR_CANDY_RAPID, "GOLD CANDY", 0xFACC15, "Blow twice as often."},
            {SPR_SHOE, "RED BOOTS", 0xFB7185, "Run faster."},
            {SPR_ORB_GIANT, "ORBS", 0xFB923C, "A load of giant bubbles, or of a kind you have earned."},
            {SPR_CLOCK, "POCKET WATCH", 0x67E8F9, "Everything but you stops for five seconds."},
            {SPR_STAR, "FALLING STAR", 0xFDE047, "Sweeps the whole room."},
            {SPR_HEART, "HEART", 0xFB7185, "An extra life."},
        };
        help_line(r, 520, 190, "Beaten monsters sometimes drop one. Lose a life and you keep only one candy or your boots.");
        for (int i = 0; i < 8; i++) {
            float y = 276 + i * 78;
            ss_sprite(r, &a->art, p[i].spr, 0, 440, y, 1.2f, false, false, 0xFFFFFFFFu);
            help_row(r, y, p[i].name, p[i].col, p[i].s);
        }
    } else if (page == 2) {
        static struct { int spr; char const *name; uint32_t col; char const *s; } const p[6] = {
            {SPR_SHIELD, "BUBBLE SHIELD", 0x67E8F9, "Takes the next hit for you."},
            {SPR_MAGNET, "TREAT MAGNET", 0xFB7185, "Treats fly to you for a while."},
            {SPR_CHEST, "TREASURE CHEST", 0xFCD34D, "A shower of gems."},
            {SPR_POTION, "GOLDEN POTION", 0xFACC15, "Double points for a while."},
            {SPR_MELON, "GIANT FRUIT", 0x4ADE80, "Very rare, worth 20,000. Bosses sometimes leave one."},
            {SPR_STAR, "LETTERS", 0xFF9AD5, "Spell WIZARD to open the Wizard's Treasury."},
        };
        help_line(r, 520, 190, "You will not see these often.");
        for (int i = 0; i < 6; i++) {
            float y = 290 + i * 100;
            if (i == 5) {
                ss_bubble(r, &a->art, ss_env_colour(SS_ENV_LETTER), 440, y, 40, 1);
                ss_label(r, 40, 443, y - 22, 0xFFFFFF, "W", 1);
            } else
                ss_sprite(r, &a->art, p[i].spr, 0, 440, y, i == 4 ? 1.8f : 1.3f, false, false, 0xFFFFFFFFu);
            help_row(r, y, p[i].name, p[i].col, p[i].s);
        }
        help_line(r, 520, 872, "Letters last for one game. Your continue keeps them; a new game starts afresh.");
    } else if (page == 3) {
        help_line(r, 440, 196, "Some bubbles drift in on their own. Pop them to set them loose.");
        help_line(r, 440, 880, "Only kinds you have earned drift in, and bombs: touch one and its fuse is lit.");
        struct { int env; char const *name, *s, *s2; } const e[5] = {
            {SS_ENV_ZAP, "LIGHTNING", "A bolt shoots off behind you,", "so face away from your target."},
            {SS_ENV_FIRE, "FIRE", "Drops flames that spread", "along the ledges."},
            {SS_ENV_WATER, "WATER", "A torrent runs off behind you and sweeps", "monsters away. Ride it; jump to get off."},
            {SS_ENV_ICE, "ICE", "Freezes what is near and leaves a ledge.", "Over lava it makes a crust."},
            {SS_ENV_LETTER, "LETTERS", "Rare; a chain of four brings one. Spell WIZARD", "for an extra life and the treasury."},
        };
        for (int i = 0; i < 5; i++) {
            float y = 300 + i * 120;
            uint32_t col = ss_env_colour(e[i].env);
            if (e[i].env == SS_ENV_ZAP) ss_sprite(r, &a->art, SPR_ORB_ZAP, 0, 450, y, 1.1f, false, false, 0xFFFFFFFFu);
            else if (e[i].env == SS_ENV_FIRE) ss_sprite(r, &a->art, SPR_FLAME, (int)(a->t * 9), 450, y, 1.1f, false, false, 0xFFFFFFFFu);
            else if (e[i].env == SS_ENV_WATER) ss_sprite(r, &a->art, SPR_WATER, 0, 450, y, 1.1f, false, false, 0xFFFFFFFFu);
            else if (e[i].env == SS_ENV_ICE) ss_sprite(r, &a->art, SPR_ORB_ICE, 0, 450, y, 1.1f, false, false, 0xFFFFFFFFu);
            ss_bubble(r, &a->art, col, 450, y, 48, 1);
            if (e[i].env == SS_ENV_LETTER)
                ss_label(r, 48, 453, y - 26, 0xFFFFFF, "W", 1);
            text(r, VKR_DISPLAY, 32, 540, y - 20, ss_rgba(col, 1), e[i].name);
            help_line(r, 920, y - 36, e[i].s);
            help_line(r, 920, y + 4, e[i].s2);
        }
    } else if (page == 4) {
        static struct { int kind; char const *name, *s; } const m[9] = {
            {SS_BLOBBER, "BLOBBER", "Walks, leaps gaps and climbs after you."},
            {SS_SPITTER, "SPITTER", "Spits fire along its row."},
            {SS_BATWING, "BATWING", "Bounces about on the diagonal."},
            {SS_SHROOM, "BOINGSHROOM", "Never stops hopping."},
            {SS_CRAB, "PINCHER", "Rears up, then charges."},
            {SS_JELLY, "ZIPJELLY", "Rushes sideways, straight through ledges."},
            {SS_PUFFER, "PUFFER", "Floats, and fires spines at you."},
            {SS_EEL, "ZAPPER EEL", "Its ledge crackles, then shocks: jump off."},
            {SS_ANGLER, "LANTERN ANGLER", "Only its lamp shows in the dark. Then it lunges."},
        };
        for (int i = 0; i < 9; i++) {
            float y = 226 + i * 68;
            ss_monster(r, &a->art, m[i].kind, (int)(a->t * 7), 440, y, 1.05f, 1, false, false, 1);
            help_row(r, y, m[i].name, 0xFFFFFF, m[i].s);
        }
        help_line(r, 380, 838, "The deep sea has currents that carry bubbles, vents that lift you, and clams with pearls.");
        help_line(r, 380, 882, "Bosses are too big to trap. Use the drifting bubbles, or pop full ones beside them.");
    } else if (page == 5) {
        ss_monster(r, &a->art, SS_SNOWLING, (int)(a->t * 7), 440, 232, 1.0f, 1, false, false, 1);
        help_row(r, 232, "SNOWLING", 0xFFFFFF, "Shivers, curls into a snowball and rolls at you.");
        ss_monster(r, &a->art, SS_PENGUIN, (int)(a->t * 7), 440, 328, 1.1f, 1, false, false, 1);
        help_row(r, 328, "SKATING PENGUIN", 0xFFFFFF, "Belly slides the length of its ledge.");
        ss_monster(r, &a->art, SS_WISP, (int)(a->t * 7) & 3, 440, 424, 1.1f, 1, false, false, 1);
        help_row(r, 424, "FROST WISP", 0xFFFFFF, "Drifts through ledges and ices them over.");
        for (int i = 0; i < 3; i++)
            ss_sprite(r, &a->art, SPR_LEDGE_GLASS, i, 392 + i * 48, 528, 1.0f, false, false, 0xFFFFFFFFu);
        help_row(r, 520, "GLASSY ICE", 0x9BE7FF, "You slide before you stop. So do they.");
        for (int i = 0; i < 3; i++)
            ss_sprite(r, &a->art, SPR_LEDGE_CRACK, i, 392 + i * 48, 624, 1.0f, false, false, 0xFFFFFFFFu);
        help_row(r, 616, "THIN ICE", 0x9BE7FF, "Gives way soon after you tread on it. It freezes back.");
        ss_sprite(r, &a->art, SPR_ICICLE, 0, 440, 712, 1.0f, false, false, 0xFFFFFFFFu);
        help_row(r, 712, "ICICLES", 0x9BE7FF, "Walk under one and it shakes, then drops.");
        help_line(r, 380, 790, "A falling icicle flattens any monster under it, so lead them there.");
        help_line(r, 380, 834, "Snow streaks mean a gust is coming: it shoves you and your bubbles.");
        help_line(r, 380, 878, "The cold ones shrug off ice. Use bombs, lightning and water.");
    } else if (page == 6) {
        help_line(r, 380, 190, "Every monster has an element, and its own element cannot hurt it.");
        static struct { int item, orb; char const *name; uint32_t col; int kinds[7], n; } const e[4] = {
            {SS_SHARD_ZAP, SPR_ORB_ZAP, "LIGHTNING", 0xFDE047, {SS_BATWING, SS_JELLY, SS_EEL}, 3},
            {SS_SHARD_WATER, SPR_ORB_WATER, "WATER", 0x60A5FA, {SS_BLOBBER, SS_CRAB, SS_PENGUIN, SS_OCTO}, 4},
            {SS_SHARD_ICE, SPR_ORB_ICE, "ICE", 0x67E8F9, {SS_SHROOM, SS_PUFFER, SS_SNOWLING, SS_WISP, SS_YETI}, 5},
            {SS_SHARD_FIRE, SPR_ORB_FIRE, "FIRE", 0xFB923C, {SS_SPITTER, SS_ANGLER, SS_IMP, SS_LEAPER, SS_SHELL, SS_KING, SS_GOLEM}, 7},
        };
        for (int i = 0; i < 4; i++) {
            float y = 292 + i * 112;
            ss_sprite(r, &a->art, SPR_CHERRY + e[i].item, 0, 410, y, 1.2f, false, false, 0xFFFFFFFFu);
            ss_sprite(r, &a->art, e[i].orb, 0, 490, y, 1.1f, false, false, 0xFFFFFFFFu);
            text(r, VKR_DISPLAY, 32, 560, y - 20, ss_rgba(e[i].col, 1), e[i].name);
            help_line(r, 860, y - 17, "Cannot hurt:");
            for (int k = 0; k < e[i].n; k++) {
                bool boss = e[i].kinds[k] >= SS_KING;
                ss_monster(r, &a->art, e[i].kinds[k], (int)(a->t * 7), 1100 + k * (e[i].n > 4 ? 420 / (e[i].n - 1) : 150), y, boss ? 0.55f : 1.0f, 1, false, false, 1);
            }
        }
        help_line(r, 380, 734, "A beaten boss drops a shard of the Soapstone, and you can blow that bubble from then on.");
        help_line(r, 380, 782, "A frozen monster drops to the floor. Walk into the block and it slides, flattening");
        help_line(r, 380, 826, "whatever it meets until it hits a wall. If it comes back round, it flattens you too.");
        help_line(r, 380, 870, "Shards last for one game. Your continue keeps them; a new game starts afresh.");
    } else if (page == 8) {
        static struct { int kind, spr; char const *name, *s; } const p[7] = {
            {SS_IMP, 0, "CINDER IMP", "Leaves small flames behind. They go out, or ice and water douse them."},
            {SS_LEAPER, 0, "LAVA LEAPER", "Leaps from its pool. Catch it in the air."},
            {SS_SHELL, 0, "SHELL COOKER", "Too hot to trap. Cool it with ice or water first."},
            {-1, SPR_GEYSER, "GEYSER", "Glows, then erupts. Water shuts it for a while."},
            {-1, SPR_FALLROCK, "FALLING ROCK", "Shakes, then drops. It flattens monsters too."},
            {-1, SPR_GOLDBLOCK, "CRACKED ROCK", "A bomb breaks it, and there is treasure inside."},
            {SS_CAT_PICTURE, 0, "FROST PAWS", "Your cat now freezes lava underfoot and cools what is hot."},
        };
        help_line(r, 380, 189, "Fire will not help you here. Lava costs a hit: ice makes it a crust, water clears it.");
        for (int i = 0; i < 7; i++) {
            float y = 280 + i * 84;
            if (p[i].kind >= 0 && p[i].kind < SS_ENEMY_KINDS)
                ss_monster(r, &a->art, p[i].kind, (int)(a->t * 7), 440, y, 1.0f, 1, false, false, 1);
            else if (p[i].spr)
                ss_sprite(r, &a->art, p[i].spr, 0, 440, y, 0.7f, false, false, 0xFFFFFFFFu);
            else
                glyph(r, PAD_TRIANGLE, 421, y);
            help_row(r, y, p[i].name, 0xFFB36B, p[i].s);
        }
        help_line(r, 380, 878, "Some rooms flood from the bottom. Clear them, and stay above it.");
    } else if (page == 9) {
        static struct { int orb; char const *name, *s; uint32_t col; } const p[4] = {
            {SPR_ORB_WATER, "FIRE SHIELD", "He throws three fireballs. Break it with water.", 0xFF9A4C},
            {SPR_ORB_ZAP, "WATER SHIELD", "A wave comes along your ledge: jump it. Break it with lightning.", 0x6FB4FF},
            {SPR_ORB_FIRE, "ICE SHIELD", "Ice falls where the lines are. Break it with fire.", 0xA5F3FC},
            {SPR_ORB_ICE, "LIGHTNING SHIELD", "Strikes hit the marked spots. Break it with ice.", 0xFDE047},
        };
        help_line(r, 380, 189, "Grubble wears one element at a time. The bubble that breaks it drops into the hall.");
        for (int i = 0; i < 4; i++) {
            float y = 300 + i * 112;
            ss_bubble(r, &a->art, p[i].col, 440, y, 40, 1);
            ss_sprite(r, &a->art, p[i].orb, 0, 440, y, 0.9f, false, false, 0xFFFFFFFFu);
            help_row(r, y, p[i].name, p[i].col, p[i].s);
        }
        help_line(r, 380, 778, "While the shield is down, anything you blow hurts him.");
        help_line(r, 380, 826, "With all four gone he swoops at you: watch for the shiver, and keep blowing.");
    } else {
        help_line(r, 380, 189, "Square blows plain bubbles, for ever. Pick up a special one and R1 blows five of it.");
        static struct { int type; char const *name, *s, *how; } const k[6] = {
            {SS_BLUE, "PLAIN", "Traps a monster. Touch the bubble to pop it.", "Yours from the start"},
            {SS_BOMB, "BOMB", "Bursts after three seconds. Stand clear of your own.", "Drops from the start"},
            {SS_ZAP, "LIGHTNING", "Leaps from one monster to the next.", "Beat the first boss"},
            {SS_WATERB, "WATER", "A wave that sweeps monsters away. In it? Jump out.", "Beat the second boss"},
            {SS_ICE, "ICE", "Freezes a monster. Kick the block.", "Beat the third boss"},
            {SS_FIRE, "FIRE", "Burns, and spreads along the ledges.", "Beat the fourth boss"},
        };
        for (int i = 0; i < 6; i++) {
            float y = 294 + i * 90;
            if (k[i].type == SS_BOMB)
                ss_bomb(r, 440, y, 18, a->t);
            else if (k[i].type != SS_BLUE)
                ss_sprite(r, &a->art, ss_bubble_icon(k[i].type), 0, 440, y, 0.8f, false, false, 0xFFFFFFFFu);
            ss_bubble(r, &a->art, ss_bubble_colour(k[i].type), 440, y, 40, 1);
            text(r, VKR_DISPLAY_SEMI, 24, 520, y - 14, ss_rgba(ss_bubble_colour(k[i].type), 1), k[i].name);
            help_line(r, 740, y - 17, k[i].s);
            text(r, VKR_SANS, 22, 1360, y - 14, ss_rgba(0xA79FD6, 1), k[i].how);
        }
        help_line(r, 380, 850, "Walk into your bomb to push it towards them, then get clear.");
    }
    char b[16];
    snprintf(b, sizeof(b), "%d / 10", a->page + 1);
    ctext(r, VKR_MONO, 23, 960, 924, ss_rgba(0xA79FD6, 1), b);
    float x = hint(r, 660, 1024, PAD_L1, "Page back");
    x = hint(r, x, 1024, PAD_R1, "Next page");
    hint(r, x, 1024, PAD_CIRCLE, "Back");
    if (in->pressed & (PAD_R1 | PAD_RIGHT | PAD_CROSS) && a->screen_t > 0.15f) { a->page = (a->page + 1) % 10; ss_audio_ui_move(); }
    if (in->pressed & (PAD_L1 | PAD_LEFT)) { a->page = (a->page + 9) % 10; ss_audio_ui_move(); }
    if (in->pressed & PAD_CIRCLE) {
        ss_audio_ui_back();
        go(a, APP_SC_TITLE);
    }
}

static void
frame_select(struct app *a, struct app_input const pads[2], struct vkr *r, float dt)
{
    int const count = SS_LEVELS;
    backdrop(a, r, dt, 0.62f);
    nav(&pads[0], &a->sel, count);
    if (pads[0].pressed & (PAD_L1 | PAD_R1 | PAD_LEFT | PAD_RIGHT)) {
        int worlds = (count + SS_PER_WORLD - 1) / SS_PER_WORLD;
        int w = (a->sel / SS_PER_WORLD + ((pads[0].pressed & (PAD_R1 | PAD_RIGHT)) ? 1 : worlds - 1)) % worlds;
        a->sel = clampi(w * SS_PER_WORLD + a->sel % SS_PER_WORLD, 0, count - 1);
        if (a->sel >= count)
            a->sel = count - 1;
        ss_audio_ui_move();
    }
    int world = a->sel / SS_PER_WORLD;
    panel(r, 560, 70, 800, 900);
    heading(r, 960, 100, "ROUND SELECT");
    ctext(r, VKR_SANS, 22, 960, 166, ss_rgba(0xFCA5A5, 1), "Start from any round. Nothing from these runs is saved.");
    static char const *const k_world[5] = {"BUBBLE WOODS", "DEEP BUBBLE SEA", "FROSTPEAK", "EMBERPEAK", "GRUBBLE'S CASTLE"};
    char tab[64];
    snprintf(tab, sizeof(tab), "L1   WORLD %d  %s   R1", world + 1, k_world[world]);
    ctext(r, VKR_SANS_BOLD, 28, 960, 210, ss_rgba(0xFCD34D, 1), tab);
    for (int i = world * SS_PER_WORLD; i < count && i < (world + 1) * SS_PER_WORLD; i++) {
        float x = 650, y = 262 + (i % SS_PER_WORLD) * 45;
        bool on = i == a->sel;
        vkr_rrect(r, x, y, 620, 41, 10, ss_rgba(on ? 0x3B2A72 : 0x15102C, 1));
        if (on)
            vkr_ring(r, x, y, 620, 41, 10, 3, ss_rgba(0xFCD34D, 1));
        char b[64];
        snprintf(b, sizeof(b), "%2d  %s", i + 1, ss_stage_names[i]);
        text(r, VKR_SANS_BOLD, 27, x + 28, y + 5, ss_rgba(0xFFFFFF, 1), b);
    }
    float wide = vkr_text_width(r, VKR_SANS_BOLD, 26, "One player") + vkr_text_width(r, VKR_SANS_BOLD, 26, "Back") + vkr_text_width(r, VKR_SANS_BOLD, 26, "Ending") + 330 +
                 (pads[1].connected ? vkr_text_width(r, VKR_SANS_BOLD, 26, "Two players") + 50
                                    : vkr_text_width(r, VKR_SANS, 24, "Square: connect controller 2 for two players"));
    vkr_rrect(r, 616, 1002, wide, 56, 28, ss_rgba(0x0B0720, 0.85f));
    float x = hint(r, 640, 1030, PAD_CROSS, "One player");
    if (pads[1].connected)
        x = hint(r, x, 1030, PAD_SQUARE, "Two players");
    else {
        char const *need = "Square: connect controller 2 for two players";
        text(r, VKR_SANS, 24, x, 1030 - 15, ss_rgba(0x8B83B8, 1), need);
        x += vkr_text_width(r, VKR_SANS, 24, need) + 44;
    }
    x = hint(r, x, 1030, PAD_CIRCLE, "Back");
    hint(r, x, 1030, PAD_TRIANGLE, "Ending");
    if (a->screen_t > 0.15f && (pads[0].pressed & PAD_TRIANGLE)) {
        tell_ending(a, true);
    } else if (pads[0].pressed & PAD_CIRCLE) {
        ss_audio_ui_back();
        go(a, APP_SC_TITLE);
    } else if (a->screen_t > 0.15f && (pads[0].pressed & (PAD_CROSS | PAD_SQUARE))) {
        bool two = (pads[0].pressed & PAD_SQUARE) != 0 && pads[1].connected;
        int s = a->sel;
        start_run(a, two, s + 1, true);
        ss_game_set_paws(&a->game, SS_PAWS);
    }
}

static int
load_image(struct app *a, struct vkr *r, char const *name, bool pixels)
{
    char p[300];
    snprintf(p, sizeof(p), "%s/art/%s", a->env.asset_dir, name);
    FILE *f = fopen(p, "rb");
    if (!f) {
        logf_(a, "art: cannot open %s", p);
        return -1;
    }
    fseek(f, 0, SEEK_END);
    long len = ftell(f);
    fseek(f, 0, SEEK_SET);
    unsigned char *data = len > 0 ? malloc((size_t)len) : NULL;
    int id = -1;
    if (data && fread(data, 1, (size_t)len, f) == (size_t)len) {
        int w, h, comp;
        unsigned char *pix = stbi_load_from_memory(data, (int)len, &w, &h, &comp, 4);
        if (pix) {
            id = vkr_image_create(r, (uint32_t)w, (uint32_t)h, (uint32_t const *)pix);
            if (id >= 0 && pixels)
                vkr_image_nearest(r, id);
            logf_(a, "art: %s %dx%d -> texture %d", name, w, h, id);
            stbi_image_free(pix);
        } else
            logf_(a, "art: decode failed %s", name);
    }
    free(data);
    fclose(f);
    return id;
}

static void
load_art(struct app *a, struct vkr *r)
{
    if (a->art_tried)
        return;
    a->art_tried = true;
    a->art.key = load_image(a, r, "key.jpg", false);
    a->art.atlas = load_image(a, r, "atlas.png", true);
    a->art.bg[0] = load_image(a, r, "bg_woods.jpg", false);
    a->art.bg[1] = load_image(a, r, "bg_sea.jpg", false);
    a->art.bg[2] = load_image(a, r, "bg_snow.jpg", false);
    a->art.bg[3] = load_image(a, r, "bg_ember.jpg", false);
    a->art.bg[4] = load_image(a, r, "bg_castle.jpg", false);
    for (int i = 0; i < 4; i++) {
        char name[16];
        snprintf(name, sizeof(name), "story%d.jpg", i + 1);
        a->art.story[i] = load_image(a, r, name, false);
    }
    for (int i = 0; i < 4; i++) {
        char name[16];
        snprintf(name, sizeof(name), "ending%d.jpg", i + 1);
        a->art.ending[i] = load_image(a, r, name, false);
    }
    a->art.cat_card = load_image(a, r, "cat_card.jpg", false);
}

struct app *
app_create(struct app_env const *env)
{
    struct app *a = calloc(1, sizeof(*a));
    if (!a)
        return NULL;
    a->env = *env;
    a->music_vol = a->sfx_vol = 8;
    a->rumble = 1;
    strcpy(a->last_name, "PIP");
    a->art.atlas = a->art.bg[0] = a->art.bg[1] = a->art.bg[2] = a->art.bg[3] = a->art.bg[4] = a->art.key = a->art.cat_card = -1;
    for (int i = 0; i < 4; i++)
        a->art.story[i] = a->art.ending[i] = -1;
    a->rng = (uint32_t)time(NULL) | 1;
    default_scores(a);
    load_save(a);
    for (int i = 0; i < TITLE_ORBS; i++)
        title_orb_reset(a, &a->orbs[i], true);
    ss_audio_init();
    ss_audio_volumes(a->music_vol, a->sfx_vol);
    static struct { int track; char const *file, *name; } const tunes[8] = {
        {SS_TRK_TITLE, "TitleMusic.ogg", "title"}, {SS_TRK_WOODS, "world1music.ogg", "world 1"}, {SS_TRK_SEA, "world2music.ogg", "world 2"}, {SS_TRK_BOSS, "bossfight1.ogg", "boss"}, {SS_TRK_ICE, "world3music.ogg", "world 3"}, {SS_TRK_EMBER, "world4music.ogg", "world 4"}, {SS_TRK_CASTLE, "world5music.ogg", "world 5"}, {SS_TRK_ENDING, "endingmusic.ogg", "ending"}};
    for (int i = 0; i < 8; i++) {
        char tune[300];
        snprintf(tune, sizeof(tune), "%s/sounds/%s", a->env.asset_dir, tunes[i].file);
        logf_(a, "audio: %s music %s", tunes[i].name, ss_audio_load_tune(tunes[i].track, tune) ? "loaded" : "missing, using the synthesiser");
    }
    to_title(a);
    return a;
}

void
app_frame(struct app *a, struct app_input const pads[2], double now, struct vkr *r)
{
    float dt = a->last_now > 0 ? (float)(now - a->last_now) : 1.0f / 60.0f;
    a->last_now = now;
    dt = ss_clamp(dt, 0, 0.05f);
    a->t += dt;
    a->screen_t += dt;
    if (a->toast_t > 0)
        a->toast_t -= dt;
    for (int i = 0; i < 2; i++)
        if (a->rumble_t[i] > 0)
            a->rumble_t[i] -= dt;

    load_art(a, r);
    vkr_begin_frame(r);
    switch (a->screen) {
    case APP_SC_TITLE: frame_title(a, &pads[0], r, dt); break;
    case APP_SC_JOIN: frame_join(a, pads, r, dt); break;
    case APP_SC_PLAY: frame_play(a, pads, r, dt); break;
    case APP_SC_PAUSE: frame_pause(a, pads, r); break;
    case APP_SC_END: frame_end(a, pads, r); break;
    case APP_SC_SCORES: frame_scores(a, &pads[0], r, dt); break;
    case APP_SC_TROPHIES: frame_trophies(a, &pads[0], r, dt); break;
    case APP_SC_SETTINGS: frame_settings(a, &pads[0], r, dt); break;
    case APP_SC_HELP: frame_help(a, &pads[0], r, dt); break;
    case APP_SC_SELECT: frame_select(a, pads, r, dt); break;
    case APP_SC_STORY: frame_story(a, pads, r); break;
    case APP_SC_OUTRO: frame_outro(a, pads, r); break;
    case APP_SC_CREDITS: frame_credits(a, pads, r, dt); break;
    default: to_title(a); break;
    }
    draw_toast(a, r);
}

void app_audio_pull(struct app *a, int16_t *lr, size_t frames) { (void)a; ss_audio_pull(lr, frames); }

void
app_rumble(struct app const *a, int player, uint8_t *large, uint8_t *small)
{
    *large = *small = 0;
    if (a->screen == APP_SC_PAUSE || a->rumble_t[player] <= 0)
        return;
    *large = (uint8_t)a->rumble_str[player];
    *small = (uint8_t)(a->rumble_str[player] / 2);
}

bool app_wants_exit(struct app const *a) { return a->exit; }

void
app_shutdown(struct app *a)
{
    ss_audio_music(SS_TRK_NONE);
    write_save(a);
}
