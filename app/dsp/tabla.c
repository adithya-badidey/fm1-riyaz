/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Riyaz authors */
#include "tabla.h"

/* a stroke with no takes in the bank plays its nearest relative */
static const int8_t STAND_IN[NSTROKES] = {ST_TIN, ST_NA, ST_TIN, ST_RE, ST_TE, ST_NA, ST_GHE, ST_GE, ST_KAT, ST_KE};
static int closed(int s) { return s == ST_TE || s == ST_RE || s == ST_KE || s == ST_KAT; }

void tabla_init(tabla_t *t, uint32_t seed)
{
    uint32_t i;
    for (i = 0; i < TB_VOICES; i++)
        t->v[i].on = 0;
    for (i = 0; i < NSTROKES; i++)
        t->rr[i] = 0;
    t->npend = 0;
    t->rng.s = seed ? seed : 0x7AB1Au;
    t->clock = 0;
    t->drum[0] = t->drum[1] = 0.0f;
    t->strikes = 0;
}

void tabla_silence(tabla_t *t)
{
    uint32_t i;
    for (i = 0; i < TB_VOICES; i++)
        t->v[i].on = 0;
    t->npend = 0;
}

void tabla_strike(tabla_t *t, uint8_t bol, uint8_t vel, uint32_t offset)
{
    uint32_t i;
    if (t->npend >= TB_PENDING || bol >= NBOLS)
        return;
    i = t->npend++;
    while (i && t->pend[i - 1].at > t->clock + offset) {
        t->pend[i] = t->pend[i - 1];
        i--;
    }
    t->pend[i].at = t->clock + offset;
    t->pend[i].bol = bol;
    t->pend[i].vel = vel;
}

/* the dayan's ratio: Sa in the octave nearest the recording's own pitch, plus the offset */
static float dayan_ratio(float root, const tb_params_t *p)
{
    float r;
    if (root <= 0.0f || p->sa_hz <= 0.0f)
        return 1.0f;
    r = p->sa_hz / root;
    while (r > 1.4142f) r *= 0.5f;
    while (r < 0.7071f) r *= 2.0f;
    return r * cents_ratio(p->dayan_cents);
}

static void start_stroke(tabla_t *t, const bank_t *b, int s, float vel, const tb_params_t *p)
{
    uint32_t n, i, best = 0, k;
    int drum;
    take_t tk;
    tb_voice_t *v;
    if (s < 0)
        return;
    if (!bank_takes(b, s))
        s = STAND_IN[s];
    n = bank_takes(b, s);
    if (!n)
        return;
    drum = ST_IS_BAYAN(s);
    /* the drum's other voices: a closed stroke chokes them at once; a ringing one shortens what still rings */
    for (i = 0; i < TB_VOICES; i++)
        if (t->v[i].on && t->v[i].drum == drum)
            t->v[i].fade = closed(s) ? 0.9965f : 0.99965f;
    /* a free voice, else the oldest */
    for (i = 0; i < TB_VOICES; i++) {
        if (!t->v[i].on) {
            best = i;
            break;
        }
        if (t->v[i].age > t->v[best].age)
            best = i;
    }
    v = &t->v[best];
    /* the next take, now and then one further, so a run of the same bol never repeats exactly */
    k = t->rr[s] % n;
    if (n > 2u && rng_uni(&t->rng) < 0.3f)
        k = (k + 1u) % n;
    t->rr[s] = (uint8_t)(k + 1u);
    bank_take(b, s, k, &tk);
    adpcm_start(&v->dec, &tk);
    v->on = 1;
    v->stroke = (uint8_t)s;
    v->drum = (uint8_t)drum;
    v->s0 = 0.0f;
    v->s1 = (float)adpcm_next(&v->dec) * (1.0f / 32768.0f);
    v->ph = 1.0f;
    v->inc = (float)b->rate * INV_SR * (drum ? 1.0f : dayan_ratio(tk.root_hz, p));
    v->gain = tk.gain * fm_powf(vel, 1.5f);
    v->fade = 1.0f;
    v->bend = 1.0f;
    v->glide = s == ST_GHE ? cents_ratio(p->meend_cents * (0.85f + 0.3f * rng_uni(&t->rng))) : 1.0f;
    v->glide_k = 1.0f / (0.18f * SR);
    v->age = 0;
    if (vel > t->drum[drum])
        t->drum[drum] = vel;
}

void tabla_render(tabla_t *t, const bank_t *b, const tb_params_t *p, float *l, float *r, float *send, uint32_t n)
{
    uint32_t k, i;
    float gd_l, gd_r, gb_l, gb_r;
    float sp = p->width > 0.0f ? p->width * 0.5f : 0.0f;
    pan_gains(sp, &gd_l, &gd_r);          /* the dayan right, the bayan left by stereo width */
    pan_gains(-sp, &gb_l, &gb_r);
    for (k = 0; k < n; k++) {
        float dl = 0.0f, bl = 0.0f;
        while (t->npend && t->pend[0].at <= t->clock) {   /* the strikes due now: a bol is one or two strokes */
            const bol_t *bo = &BOLS[t->pend[0].bol];
            float vel = (float)t->pend[0].vel * (1.0f / 127.0f);
            if (b->ntakes) {
                start_stroke(t, b, bo->dayan, vel, p);
                start_stroke(t, b, bo->bayan, vel, p);
            }
            t->strikes++;
            for (i = 1; i < t->npend; i++)
                t->pend[i - 1] = t->pend[i];
            t->npend--;
        }
        for (i = 0; i < TB_VOICES; i++) {
            tb_voice_t *v = &t->v[i];
            float x;
            if (!v->on)
                continue;
            if (v->glide != 1.0f)
                v->bend += (v->glide - v->bend) * v->glide_k;
            v->ph += v->inc * v->bend;
            while (v->ph >= 1.0f) {
                v->ph -= 1.0f;
                v->s0 = v->s1;
                v->s1 = (float)adpcm_next(&v->dec) * (1.0f / 32768.0f);
            }
            x = (v->s0 + v->ph * (v->s1 - v->s0)) * v->gain;
            if (v->fade < 1.0f)
                v->gain *= v->fade;
            v->age++;
            if (adpcm_done(&v->dec) || v->gain < 1e-4f) {
                v->on = 0;
                continue;
            }
            if (v->drum)
                bl += x;
            else
                dl += x;
        }
        {
            float lv = p->level, bg = 1.0f + p->bayan_bias;
            if (bg < 0.0f) bg = 0.0f;
            bl *= bg;
            l[k] += (dl * gd_l + bl * gb_l) * lv;
            r[k] += (dl * gd_r + bl * gb_r) * lv;
            if (send)
                send[k] += (dl + bl) * lv * p->send;
        }
        t->clock++;
    }
    t->drum[0] *= fm_expf(-(float)n * INV_SR * 5.0f);
    t->drum[1] *= fm_expf(-(float)n * INV_SR * 3.0f);
}
