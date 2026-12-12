/*
 * Copyright (C) 2026 RedHotBallBag
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#pragma once

#include <stdint.h>
#include <string.h>

#define SS_PI 3.14159265358979323846
#define SS_TAU 6.28318530717958647692

static inline double ss_floor(double x)
{
    if (x >= 4503599627370496.0 || x <= -4503599627370496.0)
        return x;
    long long i = (long long)x;
    return (double)((double)i > x ? i - 1 : i);
}

static inline double ss_ceil(double x) { return -ss_floor(-x); }
static inline float ss_fabs(float x) { return x < 0 ? -x : x; }
static inline float ss_min(float a, float b) { return a < b ? a : b; }
static inline float ss_max(float a, float b) { return a > b ? a : b; }
static inline float ss_clamp(float x, float lo, float hi) { return x < lo ? lo : x > hi ? hi : x; }
static inline float ss_sqrt(float x) { return __builtin_sqrtf(x); }
static inline float ss_hypot(float a, float b) { return __builtin_sqrtf(a * a + b * b); }
static inline int ss_ifloor(float x) { return (int)ss_floor((double)x); }
static inline float ss_round(float x) { return (float)ss_floor((double)x + 0.5); }
static inline float ss_mod(float a, float b) { return (float)(a - ss_floor((double)(a / b)) * b); }

static inline double ss_dsin(double x)
{
    x = x - SS_TAU * ss_floor(x / SS_TAU + 0.5);
    if (x > SS_PI / 2) x = SS_PI - x;
    else if (x < -SS_PI / 2) x = -SS_PI - x;
    double x2 = x * x;
    return x * (1.0 + x2 * (-1.0 / 6 + x2 * (1.0 / 120 + x2 * (-1.0 / 5040 + x2 * (1.0 / 362880 + x2 * (-1.0 / 39916800 + x2 * (1.0 / 6227020800.0)))))));
}

static inline float ss_sin(float x) { return (float)ss_dsin(x); }
static inline float ss_cos(float x) { return (float)ss_dsin((double)x + SS_PI / 2); }

static inline double ss_dexp(double x)
{
    if (x > 700) x = 700;
    if (x < -700) return 0.0;
    double k = ss_floor(x * 1.4426950408889634 + 0.5);
    double f = x - k * 0.6931471805599453;
    double p = 1.0 + f * (1.0 + f * (1.0 / 2 + f * (1.0 / 6 + f * (1.0 / 24 + f * (1.0 / 120 + f * (1.0 / 720 + f * (1.0 / 5040 + f * (1.0 / 40320))))))));
    int64_t bits = (int64_t)((int)k + 1023) << 52;
    double s;
    memcpy(&s, &bits, 8);
    return p * s;
}

static inline double ss_dlog(double x)
{
    if (x <= 0) return -745.0;
    int64_t bits;
    memcpy(&bits, &x, 8);
    int e = (int)((bits >> 52) & 0x7FF) - 1023;
    bits = (bits & 0x000FFFFFFFFFFFFFLL) | 0x3FF0000000000000LL;
    double m;
    memcpy(&m, &bits, 8);
    if (m > 1.4142135623730951) { m *= 0.5; e++; }
    double s = (m - 1.0) / (m + 1.0), s2 = s * s;
    double l = 2.0 * s * (1.0 + s2 * (1.0 / 3 + s2 * (1.0 / 5 + s2 * (1.0 / 7 + s2 * (1.0 / 9 + s2 * (1.0 / 11))))));
    return l + e * 0.6931471805599453;
}

static inline float ss_pow(float a, float b) { return (float)ss_dexp(b * ss_dlog(a)); }
