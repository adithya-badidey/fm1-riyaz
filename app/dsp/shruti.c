/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Riyaz authors */
#include "shruti.h"

#define CHUNK 32u

void shruti_chord(sh_params_t *p, int chord)
{
    int i;
    for (i = 0; i < SH_REEDS; i++)
        p->open[i] = 0;
    p->open[0] = 1;
    if (chord == 1)
        p->open[SW_MA] = 1;
    else
        p->open[SW_PA] = 1;
    if (chord == 2)
        p->open[12] = 1;
}

void shruti_defaults(sh_params_t *p)
{
    int i;
    p->on = 0;
    for (i = 0; i < SH_REEDS; i++)
        p->cents[i] = 0.0f;
    shruti_chord(p, 2);
    p->breath = 0.4f;
    p->rate_s = 6.0f;
    p->bright = 0.45f;
    p->beat = 3.0f;
    p->nasal = 0.3f;
    p->attack_s = 0.6f;
    p->release_s = 1.2f;
    p->drift = 0.2f;
    p->level = 0.5f;
    p->pan = 0.0f;
    p->send = 0.25f;
}

void shruti_init(shruti_t *s, uint32_t seed)
{
    int i;
    s->rng.s = seed ? seed : 7u;
    for (i = 0; i < SH_REEDS; i++) {
        s->ph[i] = rng_uni(&s->rng);
        s->gain[i] = 0.0f;
        s->detune[i] = rng_bi(&s->rng);
    }
    s->bphase = 0.0f;
    s->env = 0.0f;
    s->tone.ic1 = s->tone.ic2 = s->nose.ic1 = s->nose.ic2 = 0.0f;
    s->drift_c = s->drift_target = s->drift_t = 0.0f;
    s->level = 0.0f;
}

/* PolyBLEP: the step correction that keeps a pulse from aliasing */
static inline float blep(float t, float dt)
{
    if (t < dt) {
        t /= dt;
        return t + t - t * t - 1.0f;
    }
    if (t > 1.0f - dt) {
        t = (t - 1.0f) / dt;
        return t * t + t + t + 1.0f;
    }
    return 0.0f;
}

void shruti_render(shruti_t *s, const sh_params_t *p, const tuning_t *tu, float *l, float *r, float *send,
                   uint32_t n)
{
    uint32_t done = 0;
    int i, nopen = 0;
    float inc[SH_REEDS], gl, gr, sa, width, ga, ek, bstep;
    if (!p->on && s->env < 1e-5f) {
        s->env = 0.0f;
        s->level = 0.0f;
        for (i = 0; i < SH_REEDS; i++)
            s->gain[i] = p->open[i] ? 1.0f : 0.0f;
        return;
    }
    sa = tuning_sa_hz(tu);
    width = 0.5f - 0.38f * fm_clampf(p->nasal, 0.0f, 1.0f);   /* soft: square-ish; nasal: a narrow pulse */
    ga = time_coef(0.15f);
    ek = p->on ? time_coef(fm_maxf(p->attack_s, 0.02f)) : time_coef(fm_maxf(p->release_s, 0.02f));
    bstep = 1.0f / (fm_clampf(p->rate_s, 1.0f, 30.0f) * SR);
    pan_gains(p->pan, &gl, &gr);
    for (i = 0; i < SH_REEDS; i++) {
        float c = tuning_swara_cents(tu, shruti_reed_swara(i)) + 1200.0f * (float)shruti_reed_octave(i) + p->cents[i]
                + p->beat * s->detune[i] + s->drift_c;
        inc[i] = sa * cents_ratio(c) * INV_SR;
        if (inc[i] > 0.45f)
            inc[i] = 0.45f;
        nopen += p->open[i] != 0;
    }
    while (done < n) {
        uint32_t m = n - done < CHUNK ? n - done : CHUNK, k;
        float dt = (float)m * INV_SR;
        /* the bellows: a slow swell; at each turn (push to pull) the pressure dips for a moment */
        float bp = s->bphase * 2.0f;
        float half = bp - fm_floorf(bp);
        float swell = 0.5f - 0.5f * fm_cosf(TWO_PI * half);            /* 0 at the turn, 1 mid-stroke */
        float press = 1.0f - p->breath * (1.0f - swell) * 0.8f;
        svf_coef_t tc = svf_coef(400.0f + 7000.0f * p->bright * (0.7f + 0.3f * press), 0.7f);
        svf_coef_t nc = svf_coef(1100.0f + 900.0f * p->nasal, 2.0f);
        s->drift_t -= dt;
        if (s->drift_t <= 0.0f) {
            s->drift_target = 4.0f * p->drift * rng_bi(&s->rng);
            s->drift_t = 3.0f + 3.0f * rng_uni(&s->rng);
        }
        s->drift_c += (s->drift_target - s->drift_c) * dt * 0.3f;
        for (k = 0; k < m; k++) {
            float sum = 0.0f, lo, nb;
            s->bphase += bstep;
            if (s->bphase >= 1.0f)
                s->bphase -= 1.0f;
            s->env += ek * ((p->on ? 1.0f : 0.0f) - s->env);
            for (i = 0; i < SH_REEDS; i++) {
                float g = s->gain[i], v, t2;
                g += ga * ((p->open[i] ? 1.0f : 0.0f) - g);
                s->gain[i] = g;
                if (g < 1e-4f)
                    continue;
                s->ph[i] += inc[i];
                if (s->ph[i] >= 1.0f)
                    s->ph[i] -= 1.0f;
                /* a pulse of the reed's width, band-limited */
                v = s->ph[i] < width ? 1.0f : -1.0f;
                v += blep(s->ph[i], inc[i]);
                t2 = s->ph[i] - width;
                if (t2 < 0.0f)
                    t2 += 1.0f;
                v -= blep(t2, inc[i]);
                sum += g * v;
            }
            sum *= 1.0f / (2.0f + 0.6f * (float)nopen);
            svf_run(&s->tone, &tc, sum, &lo, 0, 0);
            svf_run(&s->nose, &nc, lo, 0, &nb, 0);
            lo += p->nasal * 0.8f * nb;
            lo *= s->env * press * p->level * 0.9f;
            l[done + k] += lo * gl;
            r[done + k] += lo * gr;
            if (send)
                send[done + k] += lo * p->send * 0.7f;
        }
        s->level = s->env * press;
        done += m;
    }
}
