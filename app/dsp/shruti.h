/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Riyaz authors */
/* A synthesised shruti box (DESIGN.md G-7, FR-27 to FR-29): free reeds over two octaves from Sa, each a band-limited
 * pulse; bellows that breathe (push and pull); reed character, brightness, beating between reeds, drift. */
#pragma once
#include <stdint.h>
#include "dsp.h"
#include "tuning.h"

#define SH_REEDS 25                       /* Sa .. Sa'' : two octaves and the top Sa */

typedef struct {
    uint8_t on;
    uint8_t open[SH_REEDS];               /* 1 = the stop is open */
    float cents[SH_REEDS];                /* -50..+50 each */
    float breath;                         /* 0..1: how deep the bellows' swell is */
    float rate_s;                         /* 2..16 s: one push and one pull */
    float bright;                         /* 0..1 */
    float beat;                           /* 0..12 cents: the spread between reeds */
    float nasal;                          /* 0 soft .. 1 nasal (the reed's shape) */
    float attack_s, release_s;            /* 0.05..4 s */
    float drift;                          /* 0..1 */
    float level, pan, send;
} sh_params_t;

typedef struct {
    float ph[SH_REEDS];
    float gain[SH_REEDS];                 /* each reed eases in and out as its stop opens or closes */
    float detune[SH_REEDS];               /* cents, fixed per reed (beat spreads them) */
    float bphase;                         /* the bellows, 0..1 */
    float env;                            /* on / off */
    svf_t tone, nose;
    float drift_c, drift_target, drift_t;
    rng_t rng;
    float level;                          /* the bellows' swell now, 0..1: the screen's picture */
} shruti_t;

void shruti_init(shruti_t *s, uint32_t seed);
void shruti_render(shruti_t *s, const sh_params_t *p, const tuning_t *tu, float *l, float *r, float *send,
                   uint32_t n);
void shruti_defaults(sh_params_t *p);
/* the reed's swara and octave (0 = Sa's octave) */
static inline int shruti_reed_swara(int i) { return i % 12; }
static inline int shruti_reed_octave(int i) { return i / 12; }
/* quick chords: 0 Sa-Pa, 1 Sa-Ma, 2 Sa-Pa-Sa' */
void shruti_chord(sh_params_t *p, int chord);
