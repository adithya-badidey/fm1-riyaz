/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Riyaz authors */
/* A synthesised tanpura (DESIGN.md G-6, FR-22 to FR-26), built as a pure additive sine bank (modal synthesis) so the
 * drone is a silky, continuous curtain of singing overtones with zero sawtooth harshness and tiny RAM/CPU:
 * - strings: 4 to 6 drone strings plus 2 polyphonic keyboard audition strings, each a bank of 22 pure sine partials
 *   (complex phasors stepped at SR/2 with linear midpoint interpolation, random initial phases, slight stiffness
 *   dispersion B = 5e-6);
 * - zero-truncation envelopes: each pluck pours into continuous two-stage attack/bloom reservoirs, so re-plucking
 *   swells smoothly on top of the still-ringing string;
 * - jawari: a traveling formant window riding down the harmonic series as each string settles, independent
 *   per-partial shimmer LFOs, strong octave harmonic lift (2x, 4x, 8x, 16x), and cached fixed-Hz body resonances;
 * - stereo halo: odd and even harmonics spread subtly around each string's pan, with no chorus delay buffer.
 * Pure C (no libm): the render adds into float buffers. */
#pragma once
#include <stdint.h>
#include "dsp.h"
#include "tuning.h"

#define TP_MAX_STR 6
#define TP_KBD_STR 4                      /* 4-voice polyphonic keyboard voices on the tanpura screens (0 CPU idle) */
#define TP_ALL_STR (TP_MAX_STR + TP_KBD_STR)
#define TP_HARM 22                        /* pure sine partials per string (even, for unrolled odd/even loop) */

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
    float decay_s;                        /* T60-like sustain of a string, 2..20 s */
    float body;                           /* 0..1 body resonance */
    float cutoff_hz;                      /* 300..16000 */
    float reso;                           /* 0..1 */
    float drift;                          /* 0..1: slow pitch wander & unison beating */
    float detune;                         /* -20..+20 cents for the whole tanpura */
    float level;                          /* 0..1 */
    float pan;                            /* -1..1 */
    float width;                          /* 0..1: strings spread around pan */
    float send;                           /* 0..1 to the space (reverb) */
} tp_params_t;

typedef struct {
    float re[TP_HARM], im[TP_HARM];       /* unit-circle complex phasors (pure sine oscillators) */
    float cr[TP_HARM], ci[TP_HARM];       /* per-half-rate-step rotation (cos 2w, sin 2w) */
    float amp[TP_HARM];                   /* current per-partial amplitude */
    float damp[TP_HARM];                  /* linear ramp per half-rate step across a chunk */
    float h_env[TP_HARM];                 /* continuous per-partial decay energy */
    float body_g[TP_HARM];                /* cached fixed-Hz acoustic body + octave gain */
    float body_hz, last_body, last_br;    /* cache key for body_g */
    float p_drive;                        /* smooth pluck attack reservoir (pours into env) */
    float env;                            /* continuous string body energy */
    float j_drive;                        /* smooth jawari bloom reservoir (pours into jenv) */
    float jenv;                           /* continuous jawari bloom/sweep envelope */
    float hz;
    float drift_c, drift_target, drift_t; /* slow pitch drift in cents */
    float glow;                           /* 1 at a pluck, falling: the screen's picture */
    int8_t kbd_swara, kbd_octave;         /* note played on a keyboard audition voice */
    uint8_t nact;                         /* active partial count (even, 0..TP_HARM; 0 = idle string) */
} tp_string_t;

typedef struct {
    tp_string_t s[TP_ALL_STR];            /* 0..TP_MAX_STR-1: drone strings; TP_MAX_STR..: keyboard voices */
    float phase;                          /* 0..1 in the pluck cycle */
    float next_at[TP_MAX_STR];            /* each slot's place in the cycle, humanised once a cycle */
    float next_vel[TP_MAX_STR];
    uint8_t slot;                         /* the next slot to pluck */
    uint8_t fresh;                        /* a new start: find the slot from where the clock is */
    uint8_t kbd_rr;                       /* round-robin index for keyboard voices */
    uint8_t odd_phase;                    /* half-rate phase across odd-sized render calls */
    float gain;                           /* smoothed on / off for the drone strings */
    float prev_dl, prev_dr;               /* previous half-rate drone sample for 2x linear interpolation */
    float prev_kl, prev_kr;               /* previous half-rate keyboard sample for 2x linear interpolation */
    float cur_dl, cur_dr, cur_kl, cur_kr; /* current half-rate target sample */
    float time_s;                         /* wrapped LFO clock [0, 100) s */
    svf_t filt_l, filt_r;                 /* stereo tone filter (FILTER / RESO) */
    rng_t rng;
    uint32_t plucks;                      /* plucks since start (tests) */
    float harm[16];                       /* the ringing string's harmonics, 0..1, for the jawari picture */
    uint8_t last_string;
} tanpura_t;

void tanpura_init(tanpura_t *t, uint32_t seed);
/* trigger a keyboard note on this tanpura (sounds even when p->on == 0; call from render before tanpura_render) */
void tanpura_pluck_note(tanpura_t *t, int swara, int octave, float vel);
/* add n frames into l, r and the reverb send (mono); sa_hz from tuning */
void tanpura_render(tanpura_t *t, const tp_params_t *p, const tuning_t *tu, float *l, float *r, float *send,
                    uint32_t n);
/* restart the cycle at its first slot (both tanpuras together, or a new string count) */
void tanpura_reset_cycle(tanpura_t *t);
/* the defaults: Pa Sa Sa low-Sa, a 5 s cycle, a concert sound */
void tanpura_defaults(tp_params_t *p, int which);
