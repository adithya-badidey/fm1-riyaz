/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Riyaz authors */
#include "tanpura.h"

#define CHUNK 32u                         /* coefficients are refreshed every CHUNK samples */

void tanpura_defaults(tp_params_t *p, int which)
{
    static const int8_t SW[TP_MAX_STR] = {SW_PA, SW_SA, SW_SA, SW_SA, SW_SA, SW_PA};
    static const int8_t OC[TP_MAX_STR] = {-1, 0, 0, -1, 1, 0};
    int i;
    p->on = which == 0;
    p->nstrings = 4;
    for (i = 0; i < TP_MAX_STR; i++) {
        p->swara[i] = SW[i];
        p->octave[i] = OC[i];
        p->cents[i] = 0.0f;
        p->slevel[i] = i == 3 ? 1.0f : 0.85f;
        p->order[i] = (uint8_t)i;
    }
    p->cycle_s = 5.0f;
    p->pause = 0.25f;
    p->humanise = 0.3f;
    p->offset = which ? 0.5f : 0.0f;      /* the second plucks between the first's strings */
    p->jawari = 0.7f;
    p->settle_s = 2.2f;
    p->bright = 0.55f;
    p->decay_s = 9.0f;
    p->body = 0.5f;
    p->cutoff_hz = 7000.0f;
    p->reso = 0.1f;
    p->drift = 0.3f;
    p->detune = which ? 3.0f : 0.0f;
    p->level = 0.62f;
    p->pan = which ? 0.6f : -0.6f;
    p->width = 0.3f;
    p->send = 0.3f;
}

void tanpura_init(tanpura_t *t, uint32_t seed)
{
    uint32_t i, k;
    for (i = 0; i < TP_MAX_STR; i++) {
        for (k = 0; k < TP_BUF; k++)
            t->s[i].buf[k] = 0.0f;
        t->s[i].w = 0;
        t->s[i].lp = 0.0f;
        t->s[i].since = 100.0f;
        t->s[i].band.ic1 = t->s[i].band.ic2 = 0.0f;
        t->s[i].drift_c = t->s[i].drift_target = 0.0f;
        t->s[i].drift_t = 0.0f;
        t->s[i].env = t->s[i].glow = 0.0f;
        t->s[i].hz = 100.0f;
    }
    t->rng.s = seed ? seed : 1u;
    t->gain = 0.0f;
    t->body_s.ic1 = t->body_s.ic2 = 0.0f;
    t->filt_l.ic1 = t->filt_l.ic2 = 0.0f;
    t->plucks = 0;
    t->last_string = 0;
    for (i = 0; i < 16u; i++)
        t->harm[i] = 0.0f;
    tanpura_reset_cycle(t);
}

/* each slot's place in the cycle: equally spaced over (1 - pause), then the pause; humanised */
static void plan_cycle(tanpura_t *t, const tp_params_t *p)
{
    uint32_t i, n = p->nstrings < 1 ? 1u : p->nstrings;
    float span = (1.0f - fm_clampf(p->pause, 0.0f, 0.8f)) / (float)n;
    for (i = 0; i < n; i++) {
        float j = p->humanise * 0.12f * span * rng_bi(&t->rng);
        t->next_at[i] = fm_clampf((float)i * span + j, 0.0f, 0.999f);
        t->next_vel[i] = 1.0f - p->humanise * 0.25f * rng_uni(&t->rng);
    }
}

void tanpura_reset_cycle(tanpura_t *t)
{
    t->phase = 0.0f;
    t->slot = 0;
    t->fresh = 1;
    {
        uint32_t i;
        for (i = 0; i < TP_MAX_STR; i++) {
            t->next_at[i] = (float)i / (float)TP_MAX_STR;
            t->next_vel[i] = 1.0f;
        }
    }
}

static float string_hz(const tp_params_t *p, const tuning_t *tu, int i)
{
    return tuning_hz(tu, p->swara[i], p->octave[i], p->cents[i] + p->detune);
}

/* the loop's length and loss for a string at hz: the loop low-pass delays by about (1 - a) / a samples, which comes
 * off the delay so the string stays in tune */
static void string_tune(tp_string_t *s, const tp_params_t *p, float hz)
{
    float period, lpd;
    s->hz = hz;
    s->a = 0.25f + 0.73f * fm_clampf(p->bright, 0.0f, 1.0f);
    period = SR / hz;
    lpd = (1.0f - s->a) / s->a;
    s->dly = fm_clampf(period - lpd, 2.0f, (float)TP_BUF - 2.0f);
    /* T60 over decay_s: the loss per pass of the loop; the low-pass's own loss at the fundamental is made up */
    {
        float passes = p->decay_s * hz;
        float want = fm_exp2f(-9.96578428f / fm_maxf(passes, 1.0f));      /* 10^(-3/passes) */
        float w = TWO_PI * hz * INV_SR;
        float c = fm_cosf(w);
        float mag = s->a / fm_sqrtf(1.0f - 2.0f * (1.0f - s->a) * c + (1.0f - s->a) * (1.0f - s->a));
        s->g = fm_clampf(want / fm_maxf(mag, 0.5f), 0.0f, 0.99995f);
    }
}

/* a pluck: a shaped burst added over the next period of the loop, so the string sounds on even while it rings */
static void pluck(tanpura_t *t, const tp_params_t *p, uint32_t i, float vel)
{
    tp_string_t *s = &t->s[i];
    uint32_t n = (uint32_t)s->dly, k, mask = TP_BUF - 1u;
    float amp = 0.55f * vel * p->slevel[i], f = 0.0f;
    float a = 0.2f + 0.75f * p->bright;               /* the burst's own brightness */
    float at = 0.18f + 0.08f * rng_uni(&t->rng);      /* where along the string it is plucked */
    for (k = 0; k < n; k++) {
        float x = (float)k / (float)n;
        float tri = x < at ? x / at : (1.0f - x) / (1.0f - at);
        float e = (tri - 0.5f) * 1.6f + 0.5f * rng_bi(&t->rng);
        f += a * (e - f);
        s->buf[(s->w - n + k) & mask] = s->buf[(s->w - n + k) & mask] * 0.35f + amp * f;
    }
    s->since = 0.0f;
    s->glow = 1.0f;
    t->plucks++;
    t->last_string = (uint8_t)i;
}

void tanpura_render(tanpura_t *t, const tp_params_t *p, const tuning_t *tu, float *l, float *r, float *send,
                    uint32_t n)
{
    uint32_t done = 0, ns = p->nstrings < 4 ? 4u : p->nstrings > TP_MAX_STR ? TP_MAX_STR : p->nstrings;
    const uint32_t mask = TP_BUF - 1u;
    float gl[TP_MAX_STR], gr[TP_MAX_STR];
    float target = p->on ? p->level : 0.0f;
    float gk = time_coef(p->on ? 0.05f : 0.6f);
    float step = 1.0f / (fm_clampf(p->cycle_s, 1.0f, 20.0f) * SR);
    uint32_t i;
    float bias = fm_clampf(p->jawari, 0.0f, 1.0f);
    float bridge = 0.32f - 0.26f * bias;               /* contact depth: more jawari, more contact */
    svf_coef_t bodyc = svf_coef(160.0f + 120.0f * p->body, 1.2f + 3.0f * p->body);
    svf_coef_t filtc = svf_coef(p->cutoff_hz, 0.6f + 4.0f * p->reso);

    for (i = 0; i < ns; i++) {
        float sp = p->pan + p->width * ((float)i / (float)(ns - 1) - 0.5f) * 1.2f;
        pan_gains(sp, &gl[i], &gr[i]);
        string_tune(&t->s[i], p, string_hz(p, tu, (int)i) * cents_ratio(t->s[i].drift_c));
    }
    while (done < n) {
        uint32_t m = n - done < CHUNK ? n - done : CHUNK, k;
        float dt = (float)m * INV_SR;
        /* per chunk: the jawari band's centre slides from high harmonics toward the fundamental as the string settles */
        for (i = 0; i < ns; i++) {
            tp_string_t *s = &t->s[i];
            float e = fm_expf(-s->since / fm_maxf(p->settle_s, 0.1f));
            float h = 1.5f + (2.0f + 16.0f * bias) * e;
            s->bandc = svf_coef(s->hz * h, 2.5f + 4.0f * bias);
            s->since += dt;
            s->glow *= fm_expf(-dt * 1.6f);
            /* drift: a new target every few seconds, approached slowly */
            s->drift_t -= dt;
            if (s->drift_t <= 0.0f) {
                s->drift_target = 6.0f * p->drift * rng_bi(&t->rng);
                s->drift_t = 2.0f + 3.0f * rng_uni(&t->rng);
            }
            s->drift_c += (s->drift_target - s->drift_c) * dt * 0.4f;
        }
        for (k = 0; k < m; k++) {
            float mono = 0.0f, ol = 0.0f, or_ = 0.0f, bl, flp;
            /* the cycle: this tanpura's own clock is the shared one less its offset; a new cycle when it wraps */
            {
                float local, prev = t->phase - p->offset;
                prev -= fm_floorf(prev);
                t->phase += step;
                if (t->phase >= 1.0f)
                    t->phase -= 1.0f;
                local = t->phase - p->offset;
                local -= fm_floorf(local);
                if (t->fresh) {                    /* start in this cycle at the slot that comes next */
                    t->fresh = 0;
                    plan_cycle(t, p);
                    for (t->slot = 0; t->slot < ns && t->next_at[t->slot] < prev; t->slot++)
                        ;
                } else if (local < prev) {
                    t->slot = 0;
                    plan_cycle(t, p);
                }
                if (t->slot < ns && local >= t->next_at[t->slot]) {
                    if (p->on)
                        pluck(t, p, p->order[t->slot] % ns, t->next_vel[t->slot]);
                    t->slot++;
                }
            }
            for (i = 0; i < ns; i++) {
                tp_string_t *s = &t->s[i];
                float rp = (float)s->w - s->dly, fr, x, y, bp;
                uint32_t i0;
                if (rp < 0.0f)
                    rp += (float)TP_BUF;
                i0 = (uint32_t)rp;
                fr = rp - (float)i0;
                x = s->buf[i0 & mask] + fr * (s->buf[(i0 + 1u) & mask] - s->buf[i0 & mask]);
                s->lp += s->a * (x - s->lp);
                y = s->lp * s->g;
                /* the bridge: the string touches it on one side; contact flattens that side, which feeds harmonics
                 * back into the loop while the string is loud and stops as it quietens */
                if (y < -bridge)
                    y = -bridge + (y + bridge) * (0.55f - 0.4f * bias);
                s->buf[s->w & mask] = fm_flush(y);
                s->w++;
                svf_run(&s->band, &s->bandc, y, 0, &bp, 0);
                y += bias * 1.6f * bp;
                s->env += 0.0005f * (fm_fabsf(y) - s->env);
                mono += y;
                ol += y * gl[i];
                or_ += y * gr[i];
            }
            /* the body: a low resonance under it, then the tone filter */
            svf_run(&t->body_s, &bodyc, mono, 0, &bl, 0);
            t->gain += gk * (target - t->gain);
            svf_run(&t->filt_l, &filtc, 1.0f, &flp, 0, 0);   /* (keeps the filter's state warm; tone below) */
            {
                float b = 1.0f + 0.8f * p->body * bl / (fm_fabsf(mono) + 0.3f);
                float lo = 0.5f + 0.5f * fm_clampf(p->cutoff_hz / 12000.0f, 0.0f, 1.0f);
                float gg = t->gain * b * lo;
                l[done + k] += ol * gg;
                r[done + k] += or_ * gg;
                if (send)
                    send[done + k] += mono * gg * p->send * 0.7f;
            }
        }
        done += m;
    }
    /* the ringing string's harmonics for the picture: the band's centre and the overall level shape them */
    {
        tp_string_t *s = &t->s[t->last_string];
        float e = fm_expf(-s->since / fm_maxf(p->settle_s, 0.1f));
        float centre = 1.5f + (2.0f + 16.0f * bias) * e;
        float lv = fm_clampf(s->env * 6.0f, 0.0f, 1.0f);
        for (i = 0; i < 16u; i++) {
            float hn = (float)(i + 1u);
            float base = fm_powf(0.85f, (float)i);
            float d = (hn - centre) / (1.5f + 2.0f * bias);
            float band = bias * fm_expf(-d * d);
            t->harm[i] = fm_clampf(lv * (base + band), 0.0f, 1.0f);
        }
    }
}
