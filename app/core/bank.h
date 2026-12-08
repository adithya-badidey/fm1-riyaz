/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Riyaz authors */
/* The tabla's sample bank (DESIGN.md Section 5.5): read in place from the resource region, as tools/pack_bank.py
 * wrote it. Each stroke has takes; each take is 4-bit IMA ADPCM at the bank's rate, with the pitch it was measured at
 * (ringing dayan strokes) so the voice can tune the dayan to Sa. */
#pragma once
#include <stdint.h>

#define BANK_MAGIC 0x314B4254u            /* "TBK1" */
#define BANK_STAND_IN 1u                  /* flags: synthesised stand-ins, no recordings */

typedef struct {
    const uint8_t *data;                  /* the take's ADPCM */
    uint32_t frames;
    int16_t pred;
    uint8_t idx;
    float root_hz;                        /* 0: unpitched */
    float gain;
} take_t;

typedef struct {
    const uint8_t *strokes, *takes, *data;
    uint32_t data_len;
    uint16_t rate, nstrokes, ntakes, flags;
} bank_t;

/* 0: the bank is good; < 0: missing, damaged or another layout (the tabla stays silent) */
int bank_open(bank_t *b, const uint8_t *p, uint32_t len);
uint32_t bank_takes(const bank_t *b, int stroke);
void bank_take(const bank_t *b, int stroke, uint32_t i, take_t *t);

/* the decoder: one sample at a time, from a take's start */
typedef struct { const uint8_t *p; uint32_t n, frames; int32_t pred, idx; } adpcm_t;
void adpcm_start(adpcm_t *d, const take_t *t);
static inline int adpcm_done(const adpcm_t *d) { return d->n >= d->frames; }
int16_t adpcm_next(adpcm_t *d);
