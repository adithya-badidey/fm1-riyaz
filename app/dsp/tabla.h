/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Riyaz authors */
/* The tabla's voice (DESIGN.md Section 5.5): plays a bol's strokes from the sample bank. The dayan is tuned to Sa
 * (its nearest octave, plus the dayan offset); Ghe glides up (meend); a closed stroke chokes whatever rings on its
 * drum; takes alternate so repeats never sound the same. 12 voices, the oldest given up first. */
#pragma once
#include <stdint.h>
#include "dsp.h"
#include "bank.h"
#include "library.h"

#define TB_VOICES 12
#define TB_PENDING 32

typedef struct {
    float sa_hz;                          /* Sa (the dayan sits on it, in whichever octave is nearest its own pitch) */
    float dayan_cents;                    /* -100..+100 */
    float level, send;
    float meend_cents;                    /* how far Ghe glides, 0..300 */
    float bayan_bias;                     /* -1..+0.5 relative to unity (0 = 100% Bayan) */
    float width;                          /* 0..1 stereo spread between Bayan (L) and Dayan (R) */
} tb_params_t;

typedef struct {
    uint8_t on, stroke, drum;             /* drum 0 dayan, 1 bayan */
    adpcm_t dec;
    float s0, s1, ph, inc;                /* two decoded samples and the place between them */
    float gain, fade;                     /* fade: 1 while it rings, a per-sample factor once choked */
    float glide, glide_k;                 /* Ghe's meend: the ratio it climbs toward, and how fast */
    float bend;
    uint32_t age;
} tb_voice_t;

typedef struct {
    tb_voice_t v[TB_VOICES];
    struct { uint32_t at; uint8_t bol, vel; } pend[TB_PENDING];   /* strikes waiting for their frame */
    uint32_t npend;
    uint8_t rr[NSTROKES];                 /* the next take of each stroke */
    rng_t rng;
    uint32_t clock;                       /* frames rendered */
    float drum[2];                        /* the last strike's strength on each drum, falling: the screen's meters */
    uint32_t strikes;
} tabla_t;

void tabla_init(tabla_t *t, uint32_t seed);
/* a bol at frame `offset` of the next block (or `delay` frames on, for an audition's group) */
void tabla_strike(tabla_t *t, uint8_t bol, uint8_t vel, uint32_t offset);
/* render n frames, adding into l, r and the send */
void tabla_render(tabla_t *t, const bank_t *b, const tb_params_t *p, float *l, float *r, float *send, uint32_t n);
void tabla_silence(tabla_t *t);
