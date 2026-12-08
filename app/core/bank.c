/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Riyaz authors */
#include "bank.h"

static uint32_t rd16(const uint8_t *p) { return (uint32_t)p[0] | (uint32_t)p[1] << 8; }
static uint32_t rd32(const uint8_t *p) { return rd16(p) | rd16(p + 2) << 16; }

int bank_open(bank_t *b, const uint8_t *p, uint32_t len)
{
    uint32_t hl, dl, i;
    b->ntakes = b->nstrokes = 0;
    if (!p || len < 32u || rd32(p) != BANK_MAGIC || rd16(p + 4) != 1u)
        return -1;
    b->rate = (uint16_t)rd16(p + 6);
    b->nstrokes = (uint16_t)rd16(p + 8);
    b->ntakes = (uint16_t)rd16(p + 10);
    b->flags = (uint16_t)rd16(p + 12);
    hl = rd32(p + 16);
    dl = rd32(p + 20);
    if (hl != 32u + 4u * b->nstrokes + 16u * b->ntakes || hl + dl > len || b->rate < 8000u || b->rate > 48000u) {
        b->ntakes = b->nstrokes = 0;
        return -2;
    }
    b->strokes = p + 32;
    b->takes = p + 32 + 4u * b->nstrokes;
    b->data = p + hl;
    b->data_len = dl;
    for (i = 0; i < b->ntakes; i++) {     /* every take inside the data */
        const uint8_t *t = b->takes + 16u * i;
        if (rd32(t) + (rd32(t + 4) + 1u) / 2u > dl) {
            b->ntakes = b->nstrokes = 0;
            return -3;
        }
    }
    for (i = 0; i < b->nstrokes; i++)
        if (rd16(b->strokes + 4u * i) + rd16(b->strokes + 4u * i + 2u) > b->ntakes) {
            b->ntakes = b->nstrokes = 0;
            return -4;
        }
    return 0;
}

uint32_t bank_takes(const bank_t *b, int stroke)
{
    if (stroke < 0 || stroke >= b->nstrokes)
        return 0;
    return rd16(b->strokes + 4u * (uint32_t)stroke + 2u);
}

void bank_take(const bank_t *b, int stroke, uint32_t i, take_t *t)
{
    const uint8_t *r = b->takes + 16u * (rd16(b->strokes + 4u * (uint32_t)stroke) + i);
    t->data = b->data + rd32(r);
    t->frames = rd32(r + 4);
    t->pred = (int16_t)rd16(r + 8);
    t->idx = r[10];
    t->root_hz = (float)rd16(r + 12) * 0.1f;
    t->gain = (float)rd16(r + 14) * (1.0f / 4096.0f);
}

static const int16_t STEP[89] = {
    7, 8, 9, 10, 11, 12, 13, 14, 16, 17, 19, 21, 23, 25, 28, 31, 34, 37, 41, 45, 50, 55, 60, 66, 73, 80, 88, 97,
    107, 118, 130, 143, 157, 173, 190, 209, 230, 253, 279, 307, 337, 371, 408, 449, 494, 544, 598, 658, 724, 796,
    876, 963, 1060, 1166, 1282, 1411, 1552, 1707, 1878, 2066, 2272, 2499, 2749, 3024, 3327, 3660, 4026, 4428,
    4871, 5358, 5894, 6484, 7132, 7845, 8630, 9493, 10442, 11487, 12635, 13899, 15289, 16818, 18500, 20350,
    22385, 24623, 27086, 29794, 32767};
static const int8_t INDEX[8] = {-1, -1, -1, -1, 2, 4, 6, 8};

void adpcm_start(adpcm_t *d, const take_t *t)
{
    d->p = t->data;
    d->n = 0;
    d->frames = t->frames;
    d->pred = t->pred;
    d->idx = t->idx;
}

int16_t adpcm_next(adpcm_t *d)
{
    uint32_t code;
    int32_t step, diff;
    if (d->n >= d->frames)
        return 0;
    code = (d->n & 1u) ? (uint32_t)d->p[d->n >> 1] >> 4 : (uint32_t)d->p[d->n >> 1] & 15u;
    d->n++;
    step = STEP[d->idx];
    diff = step >> 3;
    if (code & 4u) diff += step;
    if (code & 2u) diff += step >> 1;
    if (code & 1u) diff += step >> 2;
    d->pred += (code & 8u) ? -diff : diff;
    if (d->pred > 32767) d->pred = 32767;
    if (d->pred < -32768) d->pred = -32768;
    d->idx += INDEX[code & 7u];
    if (d->idx < 0) d->idx = 0;
    if (d->idx > 88) d->idx = 88;
    return (int16_t)d->pred;
}
