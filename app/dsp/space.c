/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Riyaz authors */
#include "space.h"

static const uint16_t COMB[SP_COMBS] = {1116, 1188, 1277, 1356};
static const uint16_t AP[SP_APS] = {556, 441};
#define SPREAD 23u

uint32_t space_mem_floats(void)
{
    uint32_t i, n = 0;
    for (i = 0; i < SP_COMBS; i++)
        n += 2u * COMB[i] + SPREAD;
    for (i = 0; i < SP_APS; i++)
        n += 2u * AP[i] + SPREAD;
    return n;
}

void space_defaults(sp_params_t *p)
{
    p->size = 0.6f;
    p->damp = 0.45f;
    p->width = 0.9f;
    p->level = 0.35f;
}

void space_init(space_t *s, float *mem)
{
    uint32_t c, i, k;
    for (c = 0; c < 2u; c++) {
        for (i = 0; i < SP_COMBS; i++) {
            s->cn[c][i] = COMB[i] + (c ? SPREAD : 0u);
            s->cb[c][i] = mem;
            mem += s->cn[c][i];
            s->ci[c][i] = 0;
            s->cf[c][i] = 0.0f;
            for (k = 0; k < s->cn[c][i]; k++)
                s->cb[c][i][k] = 0.0f;
        }
        for (i = 0; i < SP_APS; i++) {
            s->an[c][i] = AP[i] + (c ? SPREAD : 0u);
            s->ab[c][i] = mem;
            mem += s->an[c][i];
            s->ai[c][i] = 0;
            for (k = 0; k < s->an[c][i]; k++)
                s->ab[c][i][k] = 0.0f;
        }
    }
}

void space_render(space_t *s, const sp_params_t *p, const float *send, float *l, float *r, uint32_t n)
{
    uint32_t k, c, i;
    float fb = 0.7f + 0.28f * fm_clampf(p->size, 0.0f, 1.0f);
    float damp = 0.05f + 0.6f * fm_clampf(p->damp, 0.0f, 1.0f);
    float w1 = p->level * (0.5f + 0.5f * p->width), w2 = p->level * (0.5f - 0.5f * p->width);
    for (k = 0; k < n; k++) {
        float in = send[k] * 0.12f, out[2];
        for (c = 0; c < 2u; c++) {
            float acc = 0.0f;
            for (i = 0; i < SP_COMBS; i++) {
                float *b = s->cb[c][i];
                uint32_t j = s->ci[c][i];
                float y = b[j];
                s->cf[c][i] = fm_flush(y * (1.0f - damp) + s->cf[c][i] * damp);
                b[j] = in + s->cf[c][i] * fb;
                if (++j >= s->cn[c][i])
                    j = 0;
                s->ci[c][i] = j;
                acc += y;
            }
            for (i = 0; i < SP_APS; i++) {
                float *b = s->ab[c][i];
                uint32_t j = s->ai[c][i];
                float bo = b[j];
                b[j] = fm_flush(acc + bo * 0.5f);
                acc = bo - acc;
                if (++j >= s->an[c][i])
                    j = 0;
                s->ai[c][i] = j;
            }
            out[c] = acc;
        }
        l[k] += out[0] * w1 + out[1] * w2;
        r[k] += out[1] * w1 + out[0] * w2;
    }
}
