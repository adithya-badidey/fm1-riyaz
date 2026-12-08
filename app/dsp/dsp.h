/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Riyaz authors */
/* Small DSP building blocks shared by the instruments. Pure C (no platform calls), so the same code runs in the
 * firmware, the host simulator and the unit tests. Every block works on float samples at SR. */
#pragma once
#include <stdint.h>
#include "fastmath.h"

#define SR 44100.0f
#define INV_SR (1.0f / 44100.0f)
#define TWO_PI 6.28318531f

#ifndef DSP_POOL                          /* big buffers: the RAM pool on the device (plat.h PLAT_POOL) */
#define DSP_POOL
#endif

/* a small, fast random source (xorshift32); one per instrument so runs are repeatable for a seed */
typedef struct { uint32_t s; } rng_t;
static inline uint32_t rng_u32(rng_t *r)
{
    uint32_t x = r->s ? r->s : 0x9E3779B9u;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    r->s = x;
    return x;
}
static inline float rng_bi(rng_t *r) { return (float)(int32_t)rng_u32(r) * (1.0f / 2147483648.0f); }   /* -1..1 */
static inline float rng_uni(rng_t *r) { return (float)(rng_u32(r) >> 8) * (1.0f / 16777216.0f); }      /* 0..1 */

/* one-pole smoothing / low-pass: y += a (x - y) */
static inline float onepole_coef(float hz) { return fm_clampf(1.0f - fm_expf(-TWO_PI * hz * INV_SR), 0.0f, 1.0f); }
static inline float time_coef(float seconds)            /* reach ~63 % in `seconds` */
{
    return seconds <= 0.0f ? 1.0f : fm_clampf(1.0f - fm_expf(-1.0f / (seconds * SR)), 0.0f, 1.0f);
}

/* state-variable filter (Chamberlin, oversampling-free form by Simper: stable at any cutoff below SR/2) */
typedef struct { float ic1, ic2; } svf_t;
typedef struct { float a1, a2, a3, k; } svf_coef_t;
static inline svf_coef_t svf_coef(float hz, float q)
{
    svf_coef_t c;
    float g = fm_tanf(3.14159265f * fm_clampf(hz, 10.0f, 0.45f * SR) * INV_SR);
    c.k = 1.0f / fm_maxf(q, 0.05f);
    c.a1 = 1.0f / (1.0f + g * (g + c.k));
    c.a2 = g * c.a1;
    c.a3 = g * c.a2;
    return c;
}
/* one sample: low, band and high outputs */
static inline void svf_run(svf_t *s, const svf_coef_t *c, float x, float *lp, float *bp, float *hp)
{
    float v3 = x - s->ic2;
    float v1 = c->a1 * s->ic1 + c->a2 * v3;
    float v2 = s->ic2 + c->a2 * s->ic1 + c->a3 * v3;
    s->ic1 = fm_flush(2.0f * v1 - s->ic1);
    s->ic2 = fm_flush(2.0f * v2 - s->ic2);
    if (lp) *lp = v2;
    if (bp) *bp = v1;
    if (hp) *hp = x - c->k * v1 - v2;
}

/* constant-power pan: p -1 (left) .. +1 (right) */
static inline void pan_gains(float p, float *l, float *r)
{
    float a = (fm_clampf(p, -1.0f, 1.0f) + 1.0f) * 0.25f * 3.14159265f;
    *l = fm_cosf(a);
    *r = fm_sinf(a);
}

/* cents to a frequency ratio */
static inline float cents_ratio(float c) { return fm_exp2f(c * (1.0f / 1200.0f)); }
