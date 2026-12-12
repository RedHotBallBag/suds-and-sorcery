/*
 * Copyright (C) 2026 RedHotBallBag
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "ss_audio.h"
#include "ss_math.h"

#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define STB_VORBIS_HEADER_ONLY
#define STB_VORBIS_NO_STDIO
#define STB_VORBIS_NO_PUSHDATA_API
#define STB_VORBIS_NO_INTEGER_CONVERSION
#include "../gfx/third_party/stb_vorbis.c"

#define RATE 48000
#define MASTER 1.3f

enum wave { SINE, SQUARE, TRIANGLE, SAW, NOISE };
enum filt { NONE, LOWPASS, HIGHPASS };

struct voice {
    bool on, music;
    uint8_t wave, filter;
    int delay, age, len;
    float phase;
    float f0, f1, f2;
    int glide1, glide2;
    float gain, attack;
    float cut0, cut1;
    int cut_len;
    float lp, bp;
    float step_f, step_g;
    float freq, amp;
};

#define VOICES 64
#define CHUNK 1024

#define TUNES 8
static struct {
    unsigned char *file;
    stb_vorbis *v;
    char memory[512 * 1024];
    float buf[CHUNK * 2];
    int have, at;
} T[TUNES];

static int tune_slot(int track) { return track == SS_TRK_TITLE ? 0 : track == SS_TRK_WOODS ? 1 : track == SS_TRK_SEA ? 2 : track == SS_TRK_BOSS ? 3 : track == SS_TRK_ICE ? 4 : track == SS_TRK_EMBER ? 5 : track == SS_TRK_CASTLE ? 6 : track == SS_TRK_ENDING ? 7 : -1; }

static struct {
    pthread_mutex_t lock;
    struct voice v[VOICES];
    float music_vol, sfx_vol;
    float duck, duck_t;
    int track, step;
    int next_step;
    bool hurry, chase;
    uint32_t noise;
} A = {.lock = PTHREAD_MUTEX_INITIALIZER, .music_vol = 0.8f, .sfx_vol = 0.8f, .duck = 1.0f, .noise = 0x1234567};

#define _ 0
struct pattern {
    int tempo;
    uint8_t lead[32], harm[32], bass[32];
    char const *drums;
};

static struct pattern const k_tracks[] = {
    [SS_TRK_TITLE] = {132,
        {72,_,76,79,84,_,83,79,81,_,79,76,74,_,_,_,74,_,77,81,86,_,84,81,79,_,76,74,72,_,_,_},
        {64,_,67,72,76,_,74,72,72,_,72,67,67,_,_,_,65,_,69,74,77,_,76,74,71,_,67,65,64,_,_,_},
        {48,_,55,_,48,_,55,_,53,_,60,_,55,_,50,_,50,_,57,_,53,_,60,_,55,_,47,_,48,_,55,_},
        "k.h.s.h.k.h.s.hhk.h.s.h.kkh.s.h."},
    [SS_TRK_WOODS] = {152,
        {76,79,84,_,81,79,76,_,74,76,79,_,76,74,72,_,76,79,84,86,88,_,84,_,81,84,79,76,74,_,_,_},
        {67,72,76,_,72,72,67,_,65,67,71,_,67,65,64,_,67,72,76,77,79,_,76,_,72,76,71,67,67,_,_,_},
        {48,_,55,_,53,_,48,_,50,_,55,_,48,_,55,_,48,_,55,_,57,_,52,_,53,_,55,_,55,50,47,_},
        "k.h.s.h.k.h.s.h.k.h.s.hkk.h.s.s."},
    [SS_TRK_SEA] = {132,
        {74,_,78,81,86,_,85,81,79,_,78,74,76,_,_,_,71,_,74,78,83,_,81,78,76,_,78,79,81,_,_,_},
        {66,69,74,69,66,69,74,69,67,71,74,71,64,69,73,69,62,66,71,66,64,67,71,67,64,67,71,69,66,69,74,_},
        {50,_,_,57,50,_,_,57,55,_,_,50,57,_,52,_,47,_,_,54,52,_,_,55,57,_,52,_,50,_,57,_},
        "k..hs.h.k..hs.h.k..hs.h.k.h.s.h."},
    [SS_TRK_BOSS] = {170,
        {76,79,76,82,76,79,83,82,76,79,76,84,83,82,79,76,74,77,74,80,74,77,81,80,76,79,82,83,88,_,86,_},
        {64,_,67,_,70,_,71,70,64,_,67,_,72,71,70,67,62,_,65,_,68,_,69,68,64,67,70,71,76,_,74,_},
        {40,40,52,40,46,46,52,46,40,40,52,40,48,47,46,43,38,38,50,38,44,44,50,44,40,43,46,47,52,_,47,_},
        "khskkhshkhskksshkhskkhshkkskksss"},
    [SS_TRK_BONUS] = {176,
        {84,88,91,88,86,89,93,89,88,91,96,91,89,86,83,79,84,88,91,96,93,91,88,84,86,89,91,88,84,_,_,_},
        {72,76,79,76,74,77,81,77,76,79,84,79,77,74,71,67,72,76,79,84,81,79,76,72,74,77,79,76,72,_,_,_},
        {48,55,48,55,50,57,50,57,52,59,52,59,53,55,47,55,48,55,48,55,53,60,53,60,55,59,55,59,48,_,55,_},
        "khshkhshkhshkhshkhshkhshkkshksk."},
    [SS_TRK_ICE] = {120,
        {81,_,_,76,84,_,_,83,81,_,_,76,79,_,_,_,77,_,_,81,86,_,_,84,83,_,79,_,81,_,_,_},
        {69,72,76,72,69,72,76,72,67,71,76,71,67,71,74,71,65,69,74,69,65,69,74,69,64,68,71,68,64,69,72,_},
        {45,_,_,_,52,_,_,_,43,_,_,_,50,_,_,_,41,_,_,_,48,_,_,_,40,_,_,_,45,_,_,_},
        "k...h...s...h...k...h...s...h.h."},
    [SS_TRK_EMBER] = {126,
        {69,_,_,72,70,_,_,69,67,_,_,70,69,_,_,_,65,_,_,69,67,_,_,65,64,_,67,_,69,_,_,_},
        {57,60,64,60,57,60,64,60,55,58,62,58,55,58,62,58,53,57,60,57,53,57,60,57,52,55,59,55,52,57,60,_},
        {45,_,45,_,45,_,48,_,43,_,43,_,43,_,46,_,41,_,41,_,41,_,45,_,40,_,40,_,43,_,45,_},
        "k.h.k.hsk.h.k.hsk.h.k.hsk.hkk.s."},
    [SS_TRK_CASTLE] = {138,
        {74,_,77,81,80,_,77,_,74,_,73,74,77,_,_,_,70,_,74,77,76,_,74,_,73,_,76,73,69,_,_,_},
        {62,65,69,65,62,65,69,65,61,64,69,64,61,64,69,64,58,62,65,62,58,62,65,62,57,61,64,61,57,61,64,_},
        {38,_,38,_,45,_,38,_,37,_,37,_,45,_,37,_,34,_,34,_,41,_,34,_,33,_,33,_,40,_,33,_},
        "k..hs..hk.khs..hk..hs..hk.khs.ss"},
};

static struct pattern const k_chase = {164,
    {_,_,_,_,_,_,75,76,_,_,_,_,_,_,_,_,_,_,_,_,_,_,78,79,_,_,_,_,82,81,79,76},
    {52,_,53,_,52,_,53,_,52,_,53,_,52,_,53,_,55,_,56,_,55,_,56,_,55,_,56,_,58,_,56,_},
    {40,40,40,40,41,41,40,40,40,40,40,40,43,43,41,41,40,40,40,40,41,41,40,40,46,46,45,45,44,44,43,41},
    "khkhkhshkhkhkhshkhkhkhshkhkhksss"};
#undef _

static int playing_slot(void) { int s = tune_slot(A.track); return s == 6 && !T[6].v ? 5 : s; }
static bool recorded(void) { int s = playing_slot(); return !A.chase && s >= 0 && T[s].v; }

static void
tune(float *l, float *r)
{
    int s = playing_slot();
    if (T[s].at >= T[s].have) {
        T[s].at = 0;
        T[s].have = stb_vorbis_get_samples_float_interleaved(T[s].v, 2, T[s].buf, CHUNK * 2);
        if (T[s].have <= 0) {
            stb_vorbis_seek_start(T[s].v);
            T[s].have = stb_vorbis_get_samples_float_interleaved(T[s].v, 2, T[s].buf, CHUNK * 2);
        }
        if (T[s].have <= 0) {
            T[s].have = 0;
            *l = *r = 0;
            return;
        }
    }
    *l = T[s].buf[T[s].at * 2];
    *r = T[s].buf[T[s].at * 2 + 1];
    T[s].at++;
}

static float midi_hz(int m) { return 440.0f * ss_pow(2.0f, (float)(m - 69) / 12.0f); }

static struct voice *
grab(void)
{
    struct voice *oldest = &A.v[0];
    for (int i = 0; i < VOICES; i++) {
        if (!A.v[i].on)
            return &A.v[i];
        if (A.v[i].age > oldest->age)
            oldest = &A.v[i];
    }
    return oldest;
}

static struct voice *
voice(bool music, int wave, float at, float dur, float gain, float attack, float f0)
{
    struct voice *v = grab();
    memset(v, 0, sizeof(*v));
    v->on = true;
    v->music = music;
    v->wave = (uint8_t)wave;
    v->delay = (int)(at * RATE);
    v->len = (int)(dur * RATE);
    v->gain = gain;
    v->attack = attack * RATE;
    v->f0 = v->f1 = v->f2 = f0;
    v->glide1 = v->len;
    return v;
}

static void
note(bool music, int wave, float freq, float at, float dur, float gain)
{
    voice(music, wave, at, dur, gain, 0.008f, freq);
}

static void
slide(bool music, int wave, float dur, float gain, float f0, float f1, float t1, float f2)
{
    struct voice *v = voice(music, wave, 0, dur, gain, 0, f0);
    v->f1 = f1;
    v->f2 = f2;
    v->glide1 = (int)(t1 * RATE);
    v->glide2 = v->len - v->glide1;
}

static void
hiss(bool music, float at, float dur, float gain, int filter, float cut0, float cut1)
{
    struct voice *v = voice(music, NOISE, at, dur, gain, 0, 100);
    v->filter = (uint8_t)filter;
    v->cut0 = cut0;
    v->cut1 = cut1;
    v->cut_len = v->len;
}

static void
sequence(void)
{
    struct pattern const *p = A.chase ? &k_chase : &k_tracks[A.track > SS_TRK_CASTLE ? SS_TRK_CASTLE : A.track];
    float six = 60.0f / ((float)p->tempo * (A.hurry ? 1.24f : 1.0f)) / 2.0f;
    int i = A.step % 32, bar = (A.step / 32) % 4;
    int up = A.chase ? 0 : bar == 2 ? 5 : bar == 3 && i >= 24 ? 7 : 0;
    if (p->lead[i]) note(true, SQUARE, midi_hz(p->lead[i] + up), 0, six * 0.85f, 0.18f);
    if (p->harm[i]) note(true, SQUARE, midi_hz(p->harm[i] + up), 0, six * 0.72f, 0.08f);
    if (p->bass[i]) note(true, TRIANGLE, midi_hz(p->bass[i] + (bar == 2 && !A.chase ? 5 : 0)), 0, six * 0.9f, 0.28f);
    switch (p->drums[i]) {
    case 'k': slide(true, TRIANGLE, 0.09f, 0.28f, 150, 42, 0.08f, 42); break;
    case 's': hiss(true, 0, 0.07f, 0.11f, HIGHPASS, 1400, 1400); break;
    case 'h': hiss(true, 0, 0.03f, 0.045f, HIGHPASS, 5500, 5500); break;
    default: break;
    }
    A.step++;
    A.next_step += (int)(six * RATE);
}

static float
blep(float t, float dt)
{
    if (t < dt) { t /= dt; return t + t - t * t - 1; }
    if (t > 1 - dt) { t = (t - 1) / dt; return t * t + t + t + 1; }
    return 0;
}

static float
render(struct voice *v)
{
    if (v->age == 0) {
        v->freq = v->f0;
        v->step_f = v->glide1 > 0 ? ss_pow(v->f1 / v->f0, 1.0f / (float)v->glide1) : 1;
        v->amp = v->attack > 0 ? 0.0001f : v->gain;
        int fade = v->len - (int)v->attack;
        v->step_g = ss_pow(0.001f / (v->gain > 0.001f ? v->gain : 0.002f), 1.0f / (float)(fade > 1 ? fade : 1));
    }
    if (v->age == v->glide1 && v->glide2 > 0)
        v->step_f = ss_pow(v->f2 / v->f1, 1.0f / (float)v->glide2);
    if (v->age < (int)v->attack)
        v->amp = v->gain * (float)(v->age + 1) / v->attack;
    else
        v->amp *= v->step_g;
    v->freq *= v->step_f;

    float dt = v->freq / RATE, s;
    if (v->wave == NOISE) {
        A.noise ^= A.noise << 13;
        A.noise ^= A.noise >> 17;
        A.noise ^= A.noise << 5;
        s = (float)(int32_t)A.noise / 2147483648.0f;
    } else {
        float t = v->phase;
        if (v->wave == SINE)
            s = (float)ss_dsin(t * SS_TAU);
        else if (v->wave == SQUARE) {
            float h = t + 0.5f;
            if (h >= 1) h -= 1;
            s = (t < 0.5f ? 1.0f : -1.0f) + blep(t, dt) - blep(h, dt);
        } else if (v->wave == SAW)
            s = 2 * t - 1 - blep(t, dt);
        else
            s = t < 0.25f ? 4 * t : t < 0.75f ? 2 - 4 * t : 4 * t - 4;
        v->phase += dt;
        while (v->phase >= 1) v->phase -= 1;
    }
    if (v->filter != NONE) {
        float cut = v->cut0 + (v->cut1 - v->cut0) * (float)v->age / (float)(v->cut_len > 0 ? v->cut_len : 1);
        float f = 2.0f * (float)ss_dsin(SS_PI * (cut > 7600 ? 7600 : cut) / RATE);
        float low = v->lp + f * v->bp;
        float high = s - low - 1.41f * v->bp;
        v->bp += f * high;
        v->lp = low;
        s = v->filter == LOWPASS ? low : high;
    }
    s *= v->amp;
    if (++v->age >= v->len)
        v->on = false;
    return s;
}

static int16_t
limit(float out)
{
    if (out > 0.8f) out = 0.8f + (out - 0.8f) / (1 + (out - 0.8f) * 5);
    else if (out < -0.8f) out = -0.8f + (out + 0.8f) / (1 - (out + 0.8f) * 5);
    return (int16_t)(out * 32767.0f);
}

void
ss_audio_pull(int16_t *lr, size_t frames)
{
    pthread_mutex_lock(&A.lock);
    for (size_t n = 0; n < frames; n++) {
        if (A.track != SS_TRK_NONE && !recorded() && --A.next_step <= 0)
            sequence();
        float music = 0, sfx = 0;
        for (int i = 0; i < VOICES; i++) {
            struct voice *v = &A.v[i];
            if (!v->on)
                continue;
            if (v->delay > 0) {
                v->delay--;
                continue;
            }
            bool m = v->music;
            float s = render(v);
            if (m) music += s;
            else sfx += s;
        }
        if (A.duck_t > 0)
            A.duck_t -= 1.0f / RATE;
        A.duck += ((A.duck_t > 0 ? 0.25f : 1.0f) - A.duck) * 0.0006f;
        float out = (music * 0.24f * A.music_vol * A.duck * 1.25f + sfx * 1.0f * A.sfx_vol * 1.25f) * 0.42f * MASTER;
        float l = out, r = out;
        if (recorded()) {
            float tl, tr;
            tune(&tl, &tr);
            float gain = A.track == SS_TRK_TITLE ? 1.15f : 0.3f;
            l += tl * A.music_vol * A.duck * gain;
            r += tr * A.music_vol * A.duck * gain;
        }
        lr[n * 2] = limit(l);
        lr[n * 2 + 1] = limit(r);
    }
    pthread_mutex_unlock(&A.lock);
}

bool
ss_audio_load_tune(int track, char const *path)
{
    int slot = tune_slot(track);
    if (slot < 0)
        return false;
    FILE *f = fopen(path, "rb");
    if (!f)
        return false;
    fseek(f, 0, SEEK_END);
    long len = ftell(f);
    fseek(f, 0, SEEK_SET);
    unsigned char *data = len > 0 && len < 32 * 1024 * 1024 ? malloc((size_t)len) : NULL;
    bool read = data && fread(data, 1, (size_t)len, f) == (size_t)len;
    fclose(f);
    pthread_mutex_lock(&A.lock);
    if (T[slot].v) {
        stb_vorbis_close(T[slot].v);
        T[slot].v = NULL;
    }
    free(T[slot].file);
    T[slot].file = NULL;
    T[slot].have = T[slot].at = 0;
    if (read) {
        int error = 0;
        stb_vorbis_alloc mem = {T[slot].memory, sizeof(T[slot].memory)};
        T[slot].v = stb_vorbis_open_memory(data, (int)len, &error, &mem);
        if (T[slot].v && (stb_vorbis_get_info(T[slot].v).sample_rate != RATE)) {
            stb_vorbis_close(T[slot].v);
            T[slot].v = NULL;
        }
    }
    if (T[slot].v)
        T[slot].file = data;
    else
        free(data);
    bool ok = T[slot].v != NULL;
    pthread_mutex_unlock(&A.lock);
    return ok;
}

void
ss_audio_init(void)
{
    pthread_mutex_lock(&A.lock);
    memset(A.v, 0, sizeof(A.v));
    A.track = SS_TRK_NONE;
    pthread_mutex_unlock(&A.lock);
}

void
ss_audio_volumes(int music, int sfx)
{
    pthread_mutex_lock(&A.lock);
    A.music_vol = (float)music / 10.0f;
    A.sfx_vol = (float)sfx / 10.0f;
    pthread_mutex_unlock(&A.lock);
}

void
ss_audio_music(int track)
{
    pthread_mutex_lock(&A.lock);
    if (track != A.track) {
        A.track = track;
        A.step = 0;
        A.hurry = A.chase = false;
        A.next_step = RATE / 20;
        int slot = playing_slot();
        if (slot >= 0 && T[slot].v) {
            stb_vorbis_seek_start(T[slot].v);
            T[slot].have = T[slot].at = 0;
        }
        for (int i = 0; i < VOICES; i++)
            if (A.v[i].music)
                A.v[i].on = false;
    }
    pthread_mutex_unlock(&A.lock);
}

void
ss_audio_hurry(bool hurry)
{
    pthread_mutex_lock(&A.lock);
    A.hurry = hurry;
    if (!hurry)
        A.chase = false;
    pthread_mutex_unlock(&A.lock);
}

static void
seq_notes(int wave, int const *midi, int n, float spacing, float dur, float last_dur, float gain)
{
    for (int i = 0; i < n; i++)
        note(false, wave, midi_hz(midi[i]), (float)i * spacing, i == n - 1 ? last_dur : dur, gain);
}

#define N(...) (int const[]){__VA_ARGS__}, (int)(sizeof((int const[]){__VA_ARGS__}) / sizeof(int))

static void
sound(int type, int arg)
{
    switch (type) {
    case SS_EV_JUMP:
        slide(false, SQUARE, 0.12f, 0.15f, 220, 560, 0.11f, 560);
        break;
    case SS_EV_BLOW: {
        float base = arg == SS_GIANT ? 190 : arg == SS_FIRE ? 320 : arg == SS_ICE ? 520 : arg == SS_ZAP ? 620 : 340;
        slide(false, arg == SS_ZAP ? SAW : arg == SS_GIANT ? TRIANGLE : SINE, 0.1f, 0.22f, base, base * 2.1f, 0.09f, base * 2.1f);
        break;
    }
    case SS_EV_TRAP:
        slide(false, SINE, 0.14f, 0.26f, 280, 760, 0.07f, 520);
        break;
    case SS_EV_POP: {
        static int const semi[9] = {0, 2, 4, 7, 9, 12, 14, 16, 19};
        int i = arg - 1 < 0 ? 0 : arg - 1 > 8 ? 8 : arg - 1;
        float f = midi_hz(72 + semi[i]);
        slide(false, TRIANGLE, 0.08f, 0.32f, f * 1.4f, f * 0.7f, 0.06f, f * 0.7f);
        hiss(false, 0, 0.035f, 0.1f, HIGHPASS, 3000, 3000);
        if (arg >= 2)
            note(false, SQUARE, f * 2, 0.02f, 0.12f, 0.14f);
        break;
    }
    case SS_EV_FIRE:
        hiss(false, 0, 0.3f, 0.35f, LOWPASS, 1000, 140);
        break;
    case SS_EV_HISS:
        hiss(false, 0, 0.6f, 0.12f, HIGHPASS, 1200, 3200);
        break;
    case SS_EV_ICE:
        seq_notes(SINE, N(88, 92, 95), 0.035f, 0.14f, 0.14f, 0.18f);
        break;
    case SS_EV_ZAP:
        seq_notes(SAW, N(90, 78, 95, 81, 98), 0.025f, 0.05f, 0.05f, 0.16f);
        hiss(false, 0, 0.14f, 0.16f, HIGHPASS, 2500, 6000);
        break;
    case SS_EV_WATER:
        hiss(false, 0, 0.7f, 0.3f, LOWPASS, 2400, 320);
        slide(false, SINE, 0.5f, 0.16f, 700, 240, 0.4f, 200);
        break;
    case SS_EV_PICKUP:
        if (arg)
            seq_notes(SQUARE, N(76, 81, 84, 88), 0.05f, 0.1f, 0.1f, 0.16f);
        else
            seq_notes(SQUARE, N(79, 84), 0.05f, 0.1f, 0.1f, 0.15f);
        break;
    case SS_EV_POWER:
        seq_notes(SQUARE, N(67, 71, 74, 79, 83, 86), 0.045f, 0.09f, 0.22f, 0.18f);
        break;
    case SS_EV_LETTER:
        seq_notes(TRIANGLE, N(84, 91, 96), 0.07f, 0.14f, 0.3f, 0.26f);
        break;
    case SS_EV_LAND_FOOD:
        if (arg)
            seq_notes(SINE, N(79, 86, 91), 0.05f, 0.12f, 0.2f, 0.22f);
        else
            note(false, TRIANGLE, midi_hz(67), 0, 0.06f, 0.14f);
        break;
    case SS_EV_BOUNCE:
        slide(false, SINE, 0.1f, 0.24f, 260, 640, 0.09f, 640);
        break;
    case SS_EV_HURT:
        seq_notes(SAW, N(64, 60, 56, 51, 45), 0.075f, 0.11f, 0.3f, 0.22f);
        break;
    case SS_EV_BOSS_HIT:
        note(false, SAW, 140, 0, 0.12f, 0.24f);
        note(false, SQUARE, 280, 0.04f, 0.1f, 0.16f);
        break;
    case SS_EV_SPIT:
        slide(false, arg ? SINE : SAW, 0.16f, 0.15f, arg ? 520 : 300, arg ? 190 : 110, 0.14f, arg ? 180 : 100);
        break;
    case SS_EV_CHASER: {
        for (int i = 0; i < VOICES; i++)
            if (A.v[i].music)
                A.v[i].on = false;
        A.chase = true;
        A.step = 0;
        A.next_step = (int)(2.7f * RATE);
        for (int k = 0; k < 2; k++) {
            struct voice *v = voice(false, SAW, 0, 2.9f, 0.085f, 1.9f, k ? 87.3f : 82.4f);
            v->f1 = v->f2 = k ? 116.5f : 110.0f;
            v = voice(false, TRIANGLE, 0.6f, 2.2f, 0.07f, 1.6f, k ? 1244.5f : 1174.7f);
        }
        static float const beat[8] = {0, 0.17f, 0.72f, 0.88f, 1.34f, 1.49f, 1.84f, 1.97f};
        for (int i = 0; i < 8; i++)
            voice(false, SINE, beat[i], 0.16f, 0.34f, 0.006f, i % 2 ? 52 : 62);
        static float const knock[3] = {0.55f, 0.99f, 1.43f};
        for (int i = 0; i < 3; i++) {
            voice(false, TRIANGLE, knock[i], 0.09f, 0.42f, 0.002f, 128);
            struct voice *v = voice(false, NOISE, knock[i], 0.05f, 0.3f, 0.002f, 100);
            v->filter = LOWPASS;
            v->cut0 = v->cut1 = 900;
            v->cut_len = v->len;
        }
        static int const sting[4] = {52, 58, 64, 65};
        for (int i = 0; i < 4; i++)
            voice(false, SAW, SS_DOOR_TIME, 0.75f, 0.13f, 0.01f, midi_hz(sting[i]));
        break;
    }
    case SS_EV_STAGE_CLEAR:
    case SS_EV_VICTORY: {
        static float const at[6] = {0, 0.09f, 0.18f, 0.27f, 0.42f, 0.52f};
        static int const m[6] = {72, 76, 79, 84, 79, 84};
        for (int i = 0; i < 6; i++)
            note(false, SQUARE, midi_hz(m[i]), at[i], i == 5 ? 0.35f : 0.11f, 0.2f);
        break;
    }
    case SS_EV_SKULL:
        slide(false, SAW, 0.7f, 0.24f, 330, 110, 0.35f, 220);
        slide(false, SQUARE, 0.7f, 0.12f, 349, 117, 0.35f, 233);
        break;
    case SS_EV_CAT:
        A.duck_t = 1.7f;
        slide(false, TRIANGLE, 0.62f, 0.3f, 560, 1040, 0.2f, 430);
        slide(false, SAW, 0.62f, 0.07f, 1120, 2080, 0.2f, 860);
        note(false, SINE, midi_hz(98), 0.02f, 0.35f, 0.14f);
        note(false, SINE, midi_hz(103), 0.14f, 0.45f, 0.12f);
        break;
    case SS_EV_DRY:
        hiss(false, 0, 0.09f, 0.1f, LOWPASS, 1800, 500);
        slide(false, SINE, 0.07f, 0.06f, 300, 180, 0.05f, 150);
        break;
    case SS_EV_SWIPE:
        hiss(false, 0, 0.12f, 0.2f, HIGHPASS, 1800, 6500);
        slide(false, TRIANGLE, 0.16f, 0.14f, 880, 1180, 0.05f, 700);
        break;
    case SS_EV_PAW:
        seq_notes(TRIANGLE, arg ? (int const[]){84, 88, 91, 96} : (int const[]){88, 95, 88, 95}, 4, 0.07f, 0.12f, 0.2f, 0.2f);
        break;
    case SS_EV_SHARD: {
        A.duck_t = 4.3f;
        static int const horn[5] = {67, 72, 76, 79, 84};
        static float const at[5] = {0.0f, 0.17f, 0.34f, 0.51f, 0.78f};
        for (int i = 0; i < 5; i++) {
            note(false, SAW, midi_hz(horn[i]), at[i], i == 4 ? 1.5f : 0.15f, 0.13f);
            note(false, SQUARE, midi_hz(horn[i] - 12), at[i], i == 4 ? 1.5f : 0.15f, 0.1f);
        }
        static int const chord[3] = {79, 76, 72};
        for (int i = 0; i < 3; i++)
            note(false, TRIANGLE, midi_hz(chord[i]), 0.78f, 1.4f, 0.14f);
        note(false, SINE, midi_hz(48), 0.78f, 1.5f, 0.28f);
        note(false, SINE, midi_hz(55), 1.0f, 1.3f, 0.2f);
        static int const bell[6] = {96, 100, 103, 108, 103, 108};
        for (int i = 0; i < 6; i++)
            note(false, SINE, midi_hz(bell[i]), 1.0f + i * 0.13f, 0.5f, 0.12f);
        hiss(false, 0.78f, 0.7f, 0.08f, HIGHPASS, 5000, 9000);
        break;
    }
    case SS_EV_EXTRA_LIFE:
        seq_notes(SQUARE, N(76, 79, 88, 84, 86, 91), 0.075f, 0.12f, 0.12f, 0.2f);
        break;
    case SS_EV_TROPHY:
        seq_notes(TRIANGLE, N(79, 83, 86, 91), 0.065f, 0.2f, 0.2f, 0.24f);
        break;
    case SS_EV_HURRY:
        seq_notes(SQUARE, N(84, 82, 84, 82, 86, 84, 86, 88), 0.06f, 0.055f, 0.055f, 0.22f);
        break;
    case SS_EV_GAME_OVER:
        seq_notes(SQUARE, N(72, 71, 69, 67, 64, 60), 0.15f, 0.14f, 0.45f, 0.2f);
        break;
    default:
        break;
    }
}

void
ss_audio_event(int type, int arg)
{
    pthread_mutex_lock(&A.lock);
    sound(type, arg);
    pthread_mutex_unlock(&A.lock);
}

void
ss_audio_ui_move(void)
{
    pthread_mutex_lock(&A.lock);
    note(false, SQUARE, midi_hz(81), 0, 0.045f, 0.12f);
    pthread_mutex_unlock(&A.lock);
}

void
ss_audio_ui_back(void)
{
    pthread_mutex_lock(&A.lock);
    note(false, SQUARE, midi_hz(76), 0, 0.05f, 0.13f);
    note(false, SQUARE, midi_hz(69), 0.045f, 0.08f, 0.13f);
    pthread_mutex_unlock(&A.lock);
}

void
ss_audio_ui_confirm(void)
{
    pthread_mutex_lock(&A.lock);
    note(false, SQUARE, midi_hz(76), 0, 0.06f, 0.16f);
    note(false, SQUARE, midi_hz(84), 0.055f, 0.11f, 0.18f);
    pthread_mutex_unlock(&A.lock);
}
