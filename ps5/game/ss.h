/*
 * Copyright (C) 2026 RedHotBallBag
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#pragma once

#include <stdbool.h>
#include <stdint.h>

#define SS_VERSION "0.23.0"
#define SS_BUILD 45
#define SS_GRUBBLE_HP 40
#define SS_GRUBBLE_STAGE 8
#define SS_GRUBBLE_OPEN 7.0f
#define SS_GRUBBLE_WARN 0.9f
#define SS_STRIKE_TIME 0.45f
#define SS_STRIKE_H 96.0f
#define SS_ENDING_TIME 9.0f
#define SS_MAX_MARKS 4
#define SS_SWIM_STUCK 0.8f
#define SS_SWIM_MAX 1.7f

#define SS_COLS 32
#define SS_ROWS 20
#define SS_TILE 16
#define SS_LW (SS_COLS * SS_TILE)
#define SS_LH (SS_ROWS * SS_TILE)

#define SS_LEVELS 68
#define SS_GOLEM_HP 36
#define SS_GOLEM_COOL 5.5f
#define SS_ERUPT_WARN 1.0f
#define SS_ERUPT_TIME 0.6f
#define SS_ERUPT_H 52.0f
#define SS_RISE_WAIT 9.0f
#define SS_RISE_AGAIN 5.0f
#define SS_RISE_FLOOR 304.0f
#define SS_RISE_TOP 96.0f
#define SS_FLOOD_TOP 288.0f
#define SS_MAX_ERUPTS 3
#define SS_PER_WORLD 15
#define SS_STEP (1.0f / 120.0f)

#define SS_GRAVITY 560.0f
#define SS_JUMP (-258.0f)
#define SS_FALL_MAX 165.0f
#define SS_RUN 116.0f
#define SS_RUN_SHOE 152.0f
#define SS_BLOW_WAIT 0.36f
#define SS_BLOW_WAIT_RAPID 0.19f
#define SS_BURST 5
#define SS_BURST_PAUSE 0.75f
#define SS_BURST_PAUSE_RAPID 0.5f
#define SS_BURST_BACK 0.42f
#define SS_RANGE_TIME 0.36f
#define SS_RANGE_TIME_CANDY 0.56f
#define SS_BOMB_TIME 0.30f
#define SS_BOMB_TIME_CANDY 0.50f
#define SS_BOMB_CHAIN_FUSE 0.6f
#define SS_ANGRY 1.35f
#define SS_MAX_MULT 1.8f
#define SS_DASH_CALM 145.0f
#define SS_DASH_ANGRY 180.0f
#define SS_SPINE_CALM 130.0f
#define SS_SPINE_ANGRY 160.0f
#define SS_CRAB_CHARGE 1.5f
#define SS_CRAB_RUSH 1.0f
#define SS_FROST_WAVE 64.0f
#define SS_BUBBLE_SPEED 225.0f
#define SS_BUBBLE_SPEED_CANDY 320.0f
#define SS_HURRY_AT 34.0f
#define SS_ZAP_HOPS 3
#define SS_ZAP_REACH 64.0f
#define SS_KING_HP 24
#define SS_YETI_HP 30
#define SS_STAMP_WARN 1.0f
#define SS_PERCH_Y (7 * SS_TILE)
#define SS_PERCH_L (11 * SS_TILE)
#define SS_PERCH_R (21 * SS_TILE)
#define SS_SNOW_G 380.0f
#define SS_SNOW_ROLL 95.0f
#define SS_LOAD 5
#define SS_BOMB_FUSE 3.0f
#define SS_BOMB_LIT 1.8f
#define SS_BOMB_REACH 52.0f
#define SS_BOMB_HURT 36.0f
#define SS_BOMB_BOSS 6
#define SS_OCTO_HP 36
#define SS_VENT_H 96.0f
#define SS_EEL_WARN 0.9f
#define SS_EEL_SHOCK 0.5f
#define SS_KING_REST 1.4f
#define SS_KING_REST_MAD 0.9f
#define SS_KING_LEAP 62.0f
#define SS_KING_LEAP_MAD 80.0f
#define SS_KING_WAVE 95.0f
#define SS_KING_WAVE_MAD 120.0f
#define SS_KING_SPIT 3.8f
#define SS_KING_SPIT_MAD 3.0f
#define SS_KING_BALLS_MAD 2
#define SS_KING_BALL_SPEED 92.0f
#define SS_SKULL_AFTER 8.0f
#define SS_FROZEN_TIME 6.0f
#define SS_SLIDE_SPEED 230.0f
#define SS_SHARD_WEIGHT 12
#define SS_SHARD_DRIFT_SLOW 2.5f
#define SS_COMBO_TIME 3.0f
#define SS_COMBO_STEP 500
#define SS_COMBO_TOP 10
#define SS_COMBO_PIECE 9
#define SS_HEART_PIECES 10
#define SS_HEART_WEIGHT 2
#define SS_EXTRA_MONSTERS 2
#define SS_EXTRA_EVERY 4
#define SS_MAX_CROWD 12
#define SS_LIFE_FIRST 70000
#define SS_LIFE_SECOND 200000
#define SS_LIFE_EVERY 250000
#define SS_PAWS 6
#define SS_PAW_COMBO 5
#define SS_PAW_TIME 22.0f
#define SS_CAT_SCALE 1.4f
#define SS_SHARD_CARD 4.2f
#define SS_CAT_CARD 1.5f
#define SS_CAT_RUN 150.0f
#define SS_CAT_FIRST 1.0f
#define SS_CAT_REST 3.2f
#define SS_CAT_REACH 24.0f
#define SS_CAT_SCARE 110.0f
#define SS_CAT_BOSS_SWIPES 4
#define SS_CAT_POUNCE 0.55f
#define SS_SLIDE_GRACE 0.45f
#define SS_SLIDE_MAX 7.0f
#define SS_DAZE_TIME 3.5f
#define SS_CHASER_AFTER 6.0f
#define SS_DOOR_TIME 2.5f
#define SS_STARE_TIME 0.6f
#define SS_DOOR_LINGER 1.3f
#define SS_PM_SPEED 60.0f
#define SS_PM_SPEED_UP 4.5f
#define SS_PM_SPEED_MAX 126.0f
#define SS_PM_PUNCH 0.62f
#define SS_PM_HIT 0.36f
#define SS_TAX_FIRST 1.0f
#define SS_TAX_EVERY 3.2f
#define SS_TAX_NEAR 52.0f
#define SS_TAX_FAR 230.0f
#define SS_TAX_SPEED 104.0f
#define SS_HITS 2
#define SS_HIT_SAFE 2.2f
#define SS_START_LIVES 3
#define SS_ENTER_TIME 0.95f
#define SS_CONTINUES 1
#define SS_CLEAR_TIME 3.6f
#define SS_CLEAR_TIME_BOSS 6.0f
#define SS_GATHER_AFTER 0.9f
#define SS_RARE_ODDS 28
#define SS_GIANT_ODDS 0.14f
#define SS_BOSS_GIANT_ODDS 0.5f
#define SS_GIANT_POINTS 20000
#define SS_GIANT_SIZE 40
#define SS_LETTER_ODDS 0.33f
#define SS_VAULT_TIME 18.0f
#define SS_TREASURY_TIME 35.0f
#define SS_PERFECT_BONUS 100000

enum ss_state { SS_ST_PLAYING, SS_ST_STAGE_CLEAR, SS_ST_BONUS, SS_ST_GAME_OVER, SS_ST_VICTORY };

enum ss_pm_state { SS_PM_DOOR, SS_PM_STARE, SS_PM_RUN, SS_PM_LEAP, SS_PM_ATTACK, SS_PM_THROW };
enum ss_bonus_kind { SS_VAULT, SS_TREASURY };

enum ss_bubble { SS_BLUE, SS_FIRE, SS_ICE, SS_ZAP, SS_GIANT, SS_WATERB, SS_BOMB, SS_BUBBLES };

enum ss_elem { SS_EL_NONE, SS_EL_FIRE, SS_EL_WATER, SS_EL_ZAP, SS_EL_ICE };

enum ss_env { SS_ENV_NONE, SS_ENV_ZAP, SS_ENV_FIRE, SS_ENV_WATER, SS_ENV_LETTER, SS_ENV_BOMB, SS_ENV_ICE };

enum ss_anim { SS_AN_IDLE, SS_AN_RUN, SS_AN_JUMP, SS_AN_BLOW, SS_AN_HURT, SS_AN_VICTORY };

enum ss_yeti_act { SS_YETI_WALK, SS_YETI_THROW, SS_YETI_WINDUP, SS_YETI_CHARGE, SS_YETI_REST, SS_YETI_CROUCH, SS_YETI_JUMP };
enum ss_enemy_kind { SS_BLOBBER, SS_SPITTER, SS_BATWING, SS_SHROOM, SS_CRAB, SS_JELLY, SS_PUFFER, SS_EEL, SS_ANGLER, SS_SNOWLING, SS_PENGUIN, SS_WISP, SS_IMP, SS_LEAPER, SS_SHELL, SS_KING, SS_OCTO, SS_YETI, SS_GOLEM, SS_GRUBBLE, SS_ENEMY_KINDS };

enum ss_item {
    SS_CHERRY, SS_BANANA, SS_APPLE, SS_ORANGE, SS_GRAPES, SS_MELON, SS_CAKE, SS_RUBY, SS_EMERALD, SS_SAPPHIRE,
    SS_CROWN, SS_DIAMOND, SS_HEART, SS_CANDY_RANGE, SS_CANDY_SPEED, SS_CANDY_RAPID, SS_SHOE,
    SS_ORB_FIRE, SS_ORB_ICE, SS_ORB_ZAP, SS_ORB_GIANT, SS_ORB_WATER, SS_CLOCK, SS_STAR,
    SS_SHIELD, SS_MAGNET, SS_CHEST, SS_POTION,
    SS_SHARD_ZAP, SS_SHARD_WATER, SS_SHARD_ICE, SS_SHARD_FIRE,
    SS_PAW,
    SS_ORB_BOMB,
    SS_ITEMS
};
#define SS_SHARDS 4
#define SS_IS_POWER(k) ((k) >= SS_HEART)

enum ss_shot_kind { SS_SHOT_FIREBALL, SS_SHOT_SPINE, SS_SHOT_INK, SS_SHOT_QUAKE, SS_SHOT_ZAP, SS_SHOT_TAX, SS_SHOT_SNOWBALL, SS_SHOT_BOULDER, SS_SHOT_WAVE, SS_SHOT_SHARD };

#define SS_LETTERS 6
#define SS_ALL_LETTERS ((1 << SS_LETTERS) - 1)

#define SS_GEYSER_PERIOD 4.4f
#define SS_GEYSER_QUIET 2.2f
#define SS_GEYSER_WARN 1.0f
#define SS_GEYSER_H 112.0f
#define SS_GEYSER_OFF 6.0f
#define SS_SHELL_COOL 6.0f
#define SS_LAVA_FROZEN 5.0f
#define SS_LAVA_GONE 8.0f
#define SS_LAVA_REACH 2
#define SS_LAVA_DEPTH 8
#define SS_LAVA_LEAP (-250.0f)
#define SS_EMBER_TIME 1.5f
#define SS_LEAP_WARN 0.9f
#define SS_CRACK_TIME 0.8f
#define SS_CRACK_BACK 3.5f
#define SS_FROST_TIME 8.0f
#define SS_GUST_CALM 5.0f
#define SS_GUST_WARN 1.0f
#define SS_GUST_BLOW 1.8f
#define SS_ICICLE_WARN 0.7f
#define SS_ICICLE_BACK 6.0f

enum ss_trophy {
    SS_TR_FIRST_POP, SS_TR_CHAIN3, SS_TR_CHAIN5, SS_TR_POWER, SS_TR_WOODS, SS_TR_WIZARD, SS_TR_COOP,
    SS_TR_TREASURE, SS_TR_UNTOUCHABLE, SS_TR_SEA, SS_TR_FROST, SS_TR_EMBER, SS_TR_SOAPSTONE, SS_TROPHIES
};

enum ss_ev {
    SS_EV_JUMP, SS_EV_BLOW, SS_EV_TRAP, SS_EV_POP, SS_EV_ZAP, SS_EV_FIRE, SS_EV_ICE, SS_EV_WATER, SS_EV_PICKUP,
    SS_EV_POWER, SS_EV_LETTER, SS_EV_BOUNCE, SS_EV_HURT, SS_EV_BOSS_HIT, SS_EV_LAND_FOOD, SS_EV_STAGE_CLEAR,
    SS_EV_EXTRA_LIFE, SS_EV_HURRY, SS_EV_SKULL, SS_EV_CHASER, SS_EV_SHARD, SS_EV_CAT, SS_EV_SWIPE, SS_EV_PAW, SS_EV_SPIT, SS_EV_GAME_OVER, SS_EV_VICTORY, SS_EV_TROPHY, SS_EV_DRY , SS_EV_RESPAWN ,
    SS_EV_MUSIC , SS_EV_HURRY_MODE , SS_EV_LEVEL ,
    SS_EV_RUMBLE , SS_EV_HISS
};

enum ss_track { SS_TRK_NONE, SS_TRK_TITLE, SS_TRK_WOODS, SS_TRK_SEA, SS_TRK_BOSS, SS_TRK_BONUS, SS_TRK_ICE, SS_TRK_EMBER, SS_TRK_CASTLE, SS_TRK_ENDING };

struct ss_event {
    uint8_t type;
    int16_t arg, arg2;
};

struct ss_input {
    bool left, right, jump_held, jump_pressed, blow_pressed, special_pressed, cat_pressed;
};

struct ss_spawn {
    uint8_t kind;
    int8_t tx, ty, facing;
};

#define SS_MAX_SPAWNS 18
#define SS_MAX_CUR 3
#define SS_MAX_VENTS 4
#define SS_MAX_CLAMS 2
#define SS_MAX_DECO 8
#define SS_MAX_ICICLES 10
#define SS_MAX_EMBERS 24

struct ss_level {
    int number;
    char const *name;
    int world;
    bool geysers;
    bool minister;
    bool boss;
    bool gather_sides;
    int env;
    float trap_time;
    uint8_t grid[SS_ROWS][SS_COLS];
    float p1x, p1y, p2x, p2y;
    int nspawns;
    struct ss_spawn spawns[SS_MAX_SPAWNS];
    bool tentacles;
    bool dark, flip;
    bool gust;
    bool blizzard;
    float rise;
    int ncur, nvent, nclam, ndeco;
    struct { float x, y, w, h, vx; } cur[SS_MAX_CUR];
    struct { float x, y; } vent[SS_MAX_VENTS];
    struct { float x, y; } clam[SS_MAX_CLAMS];
    struct { float x, y; uint8_t kind; } deco[SS_MAX_DECO];
    int nicicle;
    struct { float x, y; } icicle[SS_MAX_ICICLES];
};

extern char const *const ss_stage_names[SS_LEVELS];
void ss_level_build(struct ss_level *out, int index);
void ss_level_bonus(struct ss_level *out, int world);
void ss_level_treasury(struct ss_level *out, int world);

struct ss_player {
    bool active;
    float x, y, w, h, vx, vy;
    int facing;
    bool on_ground;
    float coyote, jump_buffer, blow_cooldown;
    int burst;
    float dry_t;
    float burst_t, winded, winded_len;
    int anim;
    float anim_t, anim_lock;
    float scale_x, scale_y;
    float invuln, dead;
    int score, next_life;
    int lives, hits;
    bool range, fast, rapid, shoe;
    int special, ammo;
    bool shield;
    float magnet_t, double_t;
    int carried;
    float swim_t, dry_off;
};

struct ss_enemy {
    int id, kind;
    bool boss;
    float x, y, w, h, vx, vy;
    int facing;
    int hp, max_hp;
    float frozen, enter;
    bool sliding;
    float drop_v, slide_v, slide_t, grace, dazed, nope_t;
    int kicker, hits;
    bool angry, on_ground, leaping;
    bool hidden;
    float home_y;
    float ai_t, attack_t, telegraph, flash, phase, charge, burn_t;
    float cool;
};

#define SS_MAX_TRAPPED 3

struct ss_orb {
    int owner, type, env, letter;
    float x, y, vx, vy, radius;
    float launch, life, max_life;
    int ntrapped;
    uint8_t trapped[SS_MAX_TRAPPED];
    float trap_time, wobble, chain_t;
    int chain_owner;
};

struct ss_corpse {
    float x, y, vx, vy, t;
    int kind, item, owner;
};

struct ss_shot {
    float x, y, vx, vy, radius, life;
    bool from_enemy;
    int kind, owner;
};

struct ss_drop {
    int id, kind;
    float x, y, vx, vy, life;
    int points;
    bool on_ground;
    bool giant;
    bool prize;
    float wait;
};

struct ss_flame { float x, y, vy, t, spread_t; int spread_left, spread_right, owner; bool grounded; };

#define SS_TRAIL 22
struct ss_stream {
    bool active;
    float x, y, t, trail_t;
    int dir, bounces, owner, ntrail, ncarried;
    float tx[SS_TRAIL], ty[SS_TRAIL];
    uint8_t carried[8];
    bool hit_boss;
};

struct ss_particle { float x, y, vx, vy, size, life, max_life, gravity; uint32_t color; };
struct ss_wave { float x, y, radius, max_radius, life, max_life; uint32_t color; };
struct ss_bolt { float x[7], y[7], life, max_life; };
struct ss_text { float x, y, vy, life, max_life; bool big; uint32_t color; char text[40]; };

#define SS_MAX_ENEMIES 24
#define SS_MAX_ORBS 48
#define SS_MAX_SHOTS 64
#define SS_MAX_DROPS 96
#define SS_MAX_CORPSES 32
#define SS_MAX_FLAMES 48
#define SS_STREAMS 3
#define SS_MAX_PARTICLES 600
#define SS_MAX_WAVES 16
#define SS_MAX_BOLTS 24
#define SS_MAX_TEXTS 32
#define SS_MAX_ICE 96
#define SS_MAX_EVENTS 96

struct ss_game {
    int state;
    bool two_players;
    int level_index;
    struct ss_level level;
    uint8_t grid[SS_ROWS][SS_COLS];
    struct { int col, row; float t; int kind; } ice[SS_MAX_ICE];
    int nice;

    bool bonus, pending_bonus, pending_treasury;
    int bonus_kind, prizes_left;
    int letters;
    bool letter_sent, rare_sent;
    float letter_t, giant_t, clear_len;
    float bonus_t, bonus_spawn_t;
    float stage_t, clear_t;
    int clear_bonus;
    bool stage_damaged, hurry;
    struct {
        bool active, hit;
        int state, facing;
        float x, y, t, wait, speed, phase, tax_t;
        float from_x, from_y, to_x, to_y, dur;
        float door_x, door_y;
    } pm;
    struct { bool active; float x, y, vx, vy, turn_t, speed, phase; int facing; } skull;
    int shard_won;
    int env_last;
    int combo[2], best_combo;
    float combo_t[2];
    int pieces, pieces_due;
    bool combo_piece;
    struct {
        bool active, on_ground, leaping, leaving;
        float x, y, w, h, vx, vy, land_y;
        int facing, owner, swipes;
        float rest, think, pounce, leave_t, phase, air, hunt;
    } cat;
    struct { float x, y, t; } ember[SS_MAX_EMBERS];
    int nember;
    float cur_t;
    int cur_dir;
    struct { float t; bool got; } clam[SS_MAX_CLAMS];
    float tent_t;
    bool hinted_leaper, hinted_shell;
    struct { float t, off; } geyser[SS_MAX_VENTS];
    struct { float shake, drop, v, gone; int who; } icicle[SS_MAX_ICICLES];
    float crack[SS_ROWS][SS_COLS];
    float lava_y, lava_speed, lava_top, lava_wait;
    struct { float x, y, t; } erupt[SS_MAX_ERUPTS];
    struct { int moves; float second; } golem;
    struct { int stage, casts; float cast_t, move_t, drop_t, swoop_t, tx, ty; } wiz;
    struct { float x, y, t; int kind; } mark[SS_MAX_MARKS];
    float end_x, end_y;
    float frost[SS_ROWS][SS_COLS];
    float ink_t;
    struct { float x, t, up; } tent[2];
    int octo_phase;
    struct { int act, moves; float t, stamp_t, leap; bool threw, iced, down, landed; } yeti;
    bool lessons;
    int lesson, lesson_step;
    float lesson_t;
    int paws;
    bool paw_due, cat_used, was_hurried, boss_heart;
    int round_combo;
    float card_t;
    int card_kind, card_world;
    float tick, env_t, freeze_t;
    int power_meter, power_need;
    int chain[2];

    struct ss_player players[2];
    struct ss_enemy enemies[SS_MAX_ENEMIES];
    int nenemies;
    struct ss_orb orbs[SS_MAX_ORBS];
    int norbs;
    struct ss_shot shots[SS_MAX_SHOTS];
    int nshots;
    struct ss_drop drops[SS_MAX_DROPS];
    int ndrops;
    struct ss_corpse corpses[SS_MAX_CORPSES];
    int ncorpses;
    struct ss_flame flames[SS_MAX_FLAMES];
    int nflames;
    struct ss_stream streams[SS_STREAMS];
    struct ss_particle particles[SS_MAX_PARTICLES];
    int nparticles;
    struct ss_wave waves[SS_MAX_WAVES];
    int nwaves;
    struct ss_bolt bolts[SS_MAX_BOLTS];
    int nbolts;
    struct ss_text texts[SS_MAX_TEXTS];
    int ntexts;

    int next_id;
    uint32_t trophies_run;
    int max_chain, total_popped, treasures;
    char banner[64];
    float banner_t;
    float hitstop, shake;
    uint32_t rng;
    bool sandbox;
    bool lava_hit;

    struct ss_input in[2];
    struct ss_event events[SS_MAX_EVENTS];
    int nevents;
};

void ss_game_start(struct ss_game *g, bool two_players, int level_number, uint32_t seed);
bool ss_game_step(struct ss_game *g, struct ss_input const in[2]);
void ss_game_restore(struct ss_game *g, int const lives[2], int const score[2]);
void ss_game_set_letters(struct ss_game *g, int letters);
void ss_game_set_pieces(struct ss_game *g, int pieces);
void ss_game_set_paws(struct ss_game *g, int paws);
bool ss_unlocked(struct ss_game const *g, int type);
void ss_game_lessons(struct ss_game *g);
int ss_game_score(struct ss_game const *g);
int ss_game_enemies_left(struct ss_game const *g);
int ss_game_shards(struct ss_game const *g);

static inline int
ss_grubble_counter(int stage)
{
    static int const k[5] = {SS_EL_WATER, SS_EL_ZAP, SS_EL_FIRE, SS_EL_ICE, SS_EL_NONE};
    return k[stage < 1 ? 0 : stage > 5 ? 4 : stage - 1];
}

static inline int
ss_element(int kind)
{
    static unsigned char const of[SS_ENEMY_KINDS] = {SS_EL_WATER, SS_EL_FIRE, SS_EL_ZAP, SS_EL_ICE, SS_EL_WATER,
                                                     SS_EL_ZAP, SS_EL_ICE, SS_EL_ZAP, SS_EL_FIRE,
                                                     SS_EL_ICE, SS_EL_WATER, SS_EL_ICE, SS_EL_FIRE, SS_EL_FIRE, SS_EL_FIRE,
                                                     SS_EL_FIRE, SS_EL_WATER, SS_EL_ICE, SS_EL_FIRE, SS_EL_NONE};
    return of[kind];
}

static inline int
ss_bubble_element(int type)
{
    return type == SS_FIRE ? SS_EL_FIRE : type == SS_WATERB ? SS_EL_WATER : type == SS_ZAP ? SS_EL_ZAP
           : type == SS_ICE ? SS_EL_ICE : SS_EL_NONE;
}

static inline int
ss_element_shard(int el)
{
    return el == SS_EL_ZAP ? SS_SHARD_ZAP : el == SS_EL_WATER ? SS_SHARD_WATER : el == SS_EL_ICE ? SS_SHARD_ICE : SS_SHARD_FIRE;
}
struct ss_enemy const *ss_game_boss(struct ss_game const *g);

int ss_geyser_state(struct ss_game const *g, int i);
int ss_gust(struct ss_game const *g, bool *blowing);
bool ss_eel_reaches(struct ss_game const *g, struct ss_enemy const *e, float x);

static inline bool
ss_clam_open(struct ss_game const *g, int i)
{
    return !g->clam[i].got && (int)(g->clam[i].t * 10 + (float)i * 22) % 44 < 22;
}
