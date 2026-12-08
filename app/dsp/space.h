/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Riyaz authors */
/* The space (FX page): a small stereo reverb fed by every instrument's send. Four damped combs and two all-passes
 * per side, after Schroeder and Moorer (the Freeverb layout), sized for 44.1 kHz. */
#pragma once
#include <stdint.h>
#include "dsp.h"

#define SP_COMBS 4
#define SP_APS 2

typedef struct {
    float size;                           /* 0..1: room size (the combs' feedback) */
    float damp;                           /* 0..1: how fast the highs die */
    float width;                          /* 0..1 */
    float level;                          /* 0..1 of the wet signal in the mix */
} sp_params_t;

typedef struct {
    float *cb[2][SP_COMBS];
    float *ab[2][SP_APS];
    uint32_t cn[2][SP_COMBS], an[2][SP_APS];
    uint32_t ci[2][SP_COMBS], ai[2][SP_APS];
    float cf[2][SP_COMBS];                /* the combs' damping state */
} space_t;

/* mem: space_mem_floats() floats, kept by the caller (the RAM pool) */
uint32_t space_mem_floats(void);
void space_init(space_t *s, float *mem);
/* reads the mono send, adds the wet stereo into l, r */
void space_render(space_t *s, const sp_params_t *p, const float *send, float *l, float *r, uint32_t n);
void space_defaults(sp_params_t *p);
