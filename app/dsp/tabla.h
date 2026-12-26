/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Riyaz authors */
/* Synthesized tabla voice: real-time physical/modal membrane synthesis for all 10 Dayan & Bayan strokes.
 * The dayan uses C.V. Raman's harmonic syahi-loaded membrane modes tuned directly to Sa (+ dayan_cents); the bayan
 * models the asymmetric bass membrane with continuous wrist-pressure pitch glide (meend) on Ghe; closed strokes
 * choke ringing voices on the same drum. 12 voices, zero sample memory. */
#pragma once
#include <stdint.h>
#include "dsp.h"
#include "library.h"

#define TB_VOICES 12
#define TB_PENDING 32
#define TB_MODES 6

typedef struct {
    float sa_hz;                          /* Sa (dayan folds into concert range 185..370 Hz, + dayan_cents) */
    float dayan_cents;                    /* -100..+100 */
    float level, send;
    float meend_cents;                    /* how far Ghe glides up, 0..300 */
    float bayan_bias;                     /* -1..+0.5 relative to unity (0 = 100% Bayan) */
    float width;                          /* 0..1 stereo spread between Bayan (L) and Dayan (R) */
} tb_params_t;

typedef struct {
    uint8_t on, stroke, drum, nmodes;     /* drum 0 dayan, 1 bayan */
    uint8_t ctl_cnt;                      /* control-rate pitch update divider (every 16 samples) */
    float base_hz;                        /* resting fundamental frequency */
    float re[TB_MODES], im[TB_MODES];     /* unit-radius coupled-form modal phasors */
    float cr[TB_MODES], ci[TB_MODES];     /* cos(w), sin(w) per mode */
    float ratio[TB_MODES];                /* mode frequency ratios relative to base_hz */
    float amp[TB_MODES], dec[TB_MODES];   /* mode envelopes and per-sample decays */
    float drop, drop_k;                   /* strike impact tension drop (in pitch ratio offset, decays to 0) */
    float meend, meend_tgt, meend_k;      /* Ghe wrist-pressure upward pitch glide (1.0 -> target ratio) */
    float meend_delay;                    /* brief hold after attack before meend rises */
    float exc_amp, exc_dec;               /* skin/finger transient noise burst */
    svf_t exc_f;
    svf_coef_t exc_c;
    float gain, fade;                     /* voice velocity gain and choke factor */
    float atk, atk_inc;                   /* click-free short attack ramp */
    uint32_t age;
} tb_voice_t;

typedef struct {
    tb_voice_t v[TB_VOICES];
    struct { uint32_t at; uint8_t bol, vel; } pend[TB_PENDING];   /* strikes waiting for their frame */
    uint32_t npend;
    rng_t rng;
    uint32_t clock;                       /* frames rendered */
    float drum[2];                        /* last strike's strength on each drum, falling: screen meters */
    uint32_t strikes;
} tabla_t;

void tabla_init(tabla_t *t, uint32_t seed);
/* a bol at frame `offset` of the next block (or `delay` frames on, for an audition's group) */
void tabla_strike(tabla_t *t, uint8_t bol, uint8_t vel, uint32_t offset);
/* render n frames, adding into l, r and the send */
void tabla_render(tabla_t *t, const tb_params_t *p, float *l, float *r, float *send, uint32_t n);
void tabla_silence(tabla_t *t);
