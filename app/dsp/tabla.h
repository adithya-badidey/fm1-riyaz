/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Riyaz authors */
/* Synthesized tabla voice: real-time physical/modal membrane synthesis for all 10 Dayan & Bayan strokes,
 * calibrated directly against the spectral modes, decay curves, and attack transients of real tabla recordings.
 * Uses decay-baked 2-pole complex resonators with automatic dead-mode compaction + 3-band formant exciter
 * (drum-synth CPU footprint, zero sample memory). */
#pragma once
#include <stdint.h>
#include "dsp.h"
#include "library.h"

#define TB_VOICES 8
#define TB_PENDING 32
#define TB_MODES 10
#define TB_EXCS 3

typedef struct {
    float sa_hz;                          /* Sa (dayan folds into concert range 185..370 Hz, + dayan_cents) */
    float dayan_cents;                    /* -100..+100 */
    float level, send;
    float meend_cents;                    /* how far Ghe glides up, 0..300 */
    float bayan_bias;                     /* -1..+0.5 relative to unity (0 = 100% Bayan) */
    float width;                          /* 0..1 stereo spread between Bayan (L) and Dayan (R) */
} tb_params_t;

typedef struct {
    uint8_t on, stroke, drum, nmodes;     /* drum 0 dayan, 1 bayan; nmodes shrinks as fast modes die */
    uint8_t ctl_cnt;                      /* control-rate divider (every 32 samples) */
    float base_hz;                        /* resting fundamental frequency */
    float re[TB_MODES], im[TB_MODES];     /* amplitude-scaled rotating phasors (decay baked into cr/ci) */
    float cr[TB_MODES], ci[TB_MODES];     /* dec * cos(w), dec * sin(w) per mode */
    float dec[TB_MODES], ratio[TB_MODES]; /* per-sample decay and frequency ratio (used on pitch updates) */
    float drop, drop_k;                   /* strike impact tension drop (pitch ratio offset, decays to 0) */
    float rise, rise_k;                   /* optional upward pitch arch (drop - rise: rises then falls on Ge) */
    float meend, meend_tgt, meend_k;      /* Ghe wrist-pressure upward pitch glide (1.0 -> target ratio) */
    float meend_delay;                    /* brief hold after attack before meend rises */
    /* 3-band formant skin/finger/palm transient exciter (0 CPU once decayed) */
    float exc_amp[TB_EXCS], exc_dec[TB_EXCS];
    svf_t exc_f[TB_EXCS];
    svf_coef_t exc_c[TB_EXCS];
    float drive;                          /* per-stroke membrane nonlinearity (warm growl on Ghe) */
    float gain, fade;                     /* voice velocity gain and choke factor */
    float atk, atk_inc;                   /* click-free short attack ramp */
    uint32_t age, gate_frames;            /* optional palm-mute gate (0 = none) */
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
