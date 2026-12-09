/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Riyaz authors */
/* The transport and the sequencer (DESIGN.md Sections 5.3, 5.4 and 6.2 to 6.4): musical time, and the strokes of the
 * taal at sample offsets. Runs in the audio render; the UI only posts commands (seq_post) and reads a snapshot
 * (seq_state). Every change lands on sam: a variation starts there, a fill or tihai ends there, a stop plays on to
 * it. Intensity (FR-50), tihai keys with their build-up (FR-51) and the laya version picked by tempo (FR-52). */
#pragma once
#include <stdint.h>
#include "library.h"

typedef struct { uint32_t offset; uint8_t bol, vel; } seq_ev_t;

enum {
    SQ_START, SQ_STOP,                    /* STOP: plays on to sam and ends with Dha there; a second STOP: at once */
    SQ_STOP_NOW,
    SQ_TAAL,                              /* arg: taal index (at sam while playing) */
    SQ_VAR,                               /* arg: variation index, at the next sam */
    SQ_FILL,                              /* the variation's fill (mukhda), ending on the next sam it fits before */
    SQ_TIHAI_IN,                          /* arg 1: a damdar tihai on the next sam it fits; 2..8: build-up + tihai; 0 cancels */
    SQ_CANCEL,                            /* whatever is queued */
    SQ_BEDAM_IN,                          /* arg 1..8: breathless bedam tihai (+ build-up for 2..8) into sam */
    SQ_BUILDUP,                           /* arg: (cycles << 8) | peak (1..100) — intensity ramp with NO tihai */
    SQ_LAGGI,                             /* arg: cycles (1..8) — driving cyclical laggi acceleration */
    SQ_RELA,                              /* arg: cycles (1..8) — flowing rapid TiRaKiTa rela stream */
    SQ_SILENCE,                           /* arg: beats (1..16) — immediate tabla dropout / dam */
    SQ_SAM_ONLY,                          /* arg: cycles (1..8) — bare-bones Sam + Khali anchor */
    SQ_POST_REST                          /* arg: beats (0..16) — silence beats after the active/queued action lands on sam */
};

enum {
    SQM_NONE, SQM_BUILDUP, SQM_LAGGI, SQM_RELA, SQM_SILENCE, SQM_SAM_ONLY, SQM_BEDAM
};

typedef struct {                          /* what the render reads from the params each block */
    float tempo;                          /* matras per minute */
    int intensity;                        /* the dial, 1..100 */
    float human_ms;                       /* timing wander, 0..10 ms */
    float human_vel;                      /* velocity wander, 0..0.3 */
    int auto_cycles;                      /* 0 off, else sequence length in cycles */
    int auto_act;                         /* 0 MIX, 1 BUILDUP, 2 MUKHDA, 3 TIHAI, 4 BEDAM, 5 LAGGI, 6 RELA, 7 PRAKAR */
    int auto_lift;                        /* -50..+100 relative intensity lift on the last cycle of each sequence */
    int auto_order;                       /* 0 FIXED, 1 RANDOM */
    float auto_var;                       /* 0..1 chance/rotation to switch variation at end of sequence */
    int auto_rest;                        /* 0..16 silence beats after sequence climax lands on Sam */
    float emphasis;                       /* how strongly beats are shaped: 0 flat, 1 as designed, up to 1.67 */
} seq_in_t;

typedef struct {                          /* a snapshot for the screen */
    uint8_t playing, stopping;
    uint8_t taal, var, laya;
    int8_t queued_var;                    /* -1 none */
    uint16_t matra;                       /* in the cycle, 0 = sam */
    float frac;                           /* through the matra, 0..1 */
    uint32_t cycle;                       /* cycles since the start */
    uint8_t last_bol;                     /* the last bol that sounded */
    uint32_t bols;                        /* how many have sounded since boot */
    uint8_t intensity;                    /* in effect now (a build-up raises it) */
    int8_t tihai_left;                    /* cycles until a tihai lands: 0 in its last cycle, -1 none */
    uint8_t phrase;                       /* 0 none, 1 a fill, 2 a tihai playing now */
    uint8_t mode;                         /* SQM_* active accompanist mode */
    int8_t mode_left;                     /* cycles (or beats for silence) remaining in mode; -1 none */
    uint8_t auto_pos;                     /* current cycle index (0..N-1) within the auto sequence */
    uint8_t strokes[32];                  /* strokes in each matra of this cycle, as last made */
} seq_state_t;

void seq_init(uint32_t seed);
void seq_post(uint8_t cmd, int16_t arg);  /* the frame side: a command for the next block */
/* the render: the bols falling in these n frames, in time order */
uint32_t seq_block(uint32_t n, const seq_in_t *in, seq_ev_t *out, uint32_t max);
void seq_state(seq_state_t *s);
/* the laya the tempo picks for a taal (with 5 % hysteresis around the current one) */
int seq_laya_for(const taal_t *t, float tempo, int current);
