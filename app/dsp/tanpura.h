/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Riyaz authors */
/* A synthesised tanpura (DESIGN.md G-6, FR-22 to FR-26), made to be a curtain of sound rather than plucks:
 * - strings: 4 to 6 waveguides with a loss filter, plucked in a humanised cycle;
 * - jawari: a one-sided bridge contact in the loop whose depth follows the string's own amplitude, so the buzz is
 *   regenerated for the whole decay (not only at the pluck); then an asymmetric waveshaper on normalised drive (even
 *   and odd harmonics) and a narrow formant band that rides down the harmonics as the string quietens;
 * - sympathetic resonance: three resonators tuned to the tanpura's own notes (Sa, Pa, Sa'), fed by the strings,
 *   keep a sustained bed between plucks;
 * - shimmer: a slowly modulated delay per side, for the beating and width of a real instrument.
 * Pure C: the render adds into float buffers. */
#pragma once
#include <stdint.h>
#include "dsp.h"
#include "tuning.h"

#define TP_MAX_STR 6
#define TP_BUF 1024u                      /* the longest string: low Sa of G#2 is 52 Hz, 848 samples */
#define TP_SYMP 3                         /* sympathetic resonators: Sa, Pa, Sa' */
#define TP_CHO 1024u                      /* the shimmer's delay line, per side */

typedef struct {                          /* what the player sets (the params registry fills it) */
    uint8_t on;
    uint8_t nstrings;                     /* 4..6 */
    int8_t swara[TP_MAX_STR];             /* SW_* */
    int8_t octave[TP_MAX_STR];            /* -2..+1 relative to Sa's octave (low Sa: -1) */
    float cents[TP_MAX_STR];              /* -50..+50 */
    float slevel[TP_MAX_STR];             /* 0..1 */
    uint8_t order[TP_MAX_STR];            /* pluck order: string indices */
    float cycle_s;                        /* one whole pluck cycle, 2..12 s */
    float pause;                          /* 0..0.6 of the cycle silent before it repeats */
    float humanise;                       /* 0..1 */
    float offset;                         /* 0..1 of a cycle, against the cycle clock */
    float jawari;                         /* 0..1 */
    float settle_s;                       /* 0.3..6 s: how long the buzz takes to slide down */
    float bright;                         /* 0..1 */
    float decay_s;                        /* T60 of a string, 2..20 s */
    float body;                           /* 0..1 body resonance */
    float cutoff_hz;                      /* 300..12000 */
    float reso;                           /* 0..1 */
    float drift;                          /* 0..1: slow pitch wander, up to 6 cents */
    float detune;                         /* -20..+20 cents for the whole tanpura */
    float level;                          /* 0..1 */
    float pan;                            /* -1..1 */
    float width;                          /* 0..1: strings spread around pan */
    float send;                           /* 0..1 to the space (reverb) */
} tp_params_t;

typedef struct {
    float buf[TP_BUF];
    uint32_t w;
    float lp;                             /* loop filter state */
    float dly;                            /* loop length in samples */
    float g;                              /* loss per pass */
    float a;                              /* loop low-pass coefficient */
    float since;                          /* seconds since the last pluck */
    float hz;
    float drift_c, drift_target, drift_t; /* cents */
    svf_t band;                           /* the sweeping jawari band */
    svf_coef_t bandc;
    float env;                            /* a follower of the string's amplitude, for the meters */
    float amp;                            /* the loop's peak, falling slowly: the bridge's contact follows it */
    float amp0;                           /* that peak just after the last pluck: the formant rides amp / amp0 */
    float dc;                             /* the waveshaper's DC blocker */
    float bloom;                          /* 0 at a pluck, rising to 1 in about 0.1 s: the buzz blooms after it */
    uint8_t armed;                        /* ready to buzz: the string has swung back up since its last contact */
    float click;                          /* the impact softened to a short pulse (a 4.5 kHz low-pass) */
    float glow;                           /* 1 at a pluck, falling: the screen's picture */
} tp_string_t;

typedef struct {
    tp_string_t s[TP_MAX_STR];
    float phase;                          /* 0..1 in the pluck cycle */
    float next_at[TP_MAX_STR];            /* each slot's place in the cycle, humanised once a cycle */
    float next_vel[TP_MAX_STR];
    uint8_t slot;                         /* the next slot to pluck */
    uint8_t fresh;                        /* a new start: find the slot from where the clock is */
    float gain;                           /* smoothed on / off */
    svf_t body_s, filt_l, filt_r;
    svf_t nose;                           /* the nasal formant: the metallic sheen of the jawari, near 2.5 kHz */
    float symp[TP_SYMP][TP_BUF];          /* sympathetic resonators: comb delay lines tuned to the drone's notes */
    float symp_lp[TP_SYMP];
    uint32_t symp_w;
    float cho[2][TP_CHO];                 /* the shimmer */
    uint32_t cho_w;
    float cho_ph;
    rng_t rng;
    uint32_t plucks;                      /* plucks since start (tests) */
    float harm[16];                       /* the ringing string's harmonics, 0..1, for the jawari picture */
    uint8_t last_string;
} tanpura_t;

void tanpura_init(tanpura_t *t, uint32_t seed);
/* add n frames into l, r and the reverb send (mono); sa_hz from tuning */
void tanpura_render(tanpura_t *t, const tp_params_t *p, const tuning_t *tu, float *l, float *r, float *send,
                    uint32_t n);
/* restart the cycle at its first slot (both tanpuras together, or a new string count) */
void tanpura_reset_cycle(tanpura_t *t);
/* the defaults: Pa Sa Sa low-Sa, a 5 s cycle, a concert sound */
void tanpura_defaults(tp_params_t *p, int which);
