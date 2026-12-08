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
    p->decay_s = 16.0f;                   /* long: each string still rings through the pause (the curtain) */
    p->body = 0.5f;
    p->cutoff_hz = 11000.0f;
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
    t->filt_r.ic1 = t->filt_r.ic2 = 0.0f;
    t->nose.ic1 = t->nose.ic2 = 0.0f;
    for (i = 0; i < TP_MAX_STR; i++)
        t->s[i].amp = t->s[i].amp0 = t->s[i].dc = 0.0f;
        t->s[i].armed = 1;
        t->s[i].click = 0.0f;
    for (i = 0; i < TP_SYMP; i++) {
        for (k = 0; k < TP_BUF; k++)
            t->symp[i][k] = 0.0f;
        t->symp_lp[i] = 0.0f;
    }
    for (k = 0; k < TP_CHO; k++)
        t->cho[0][k] = t->cho[1][k] = 0.0f;
    t->symp_w = t->cho_w = 0;
    t->cho_ph = 0.0f;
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
    s->a = 0.45f + 0.53f * fm_clampf(p->bright, 0.0f, 1.0f);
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
    float amp = 0.5f * vel * p->slevel[i], f = 0.0f;
    float a = 0.15f + 0.55f * p->bright;              /* the burst's own brightness: the finger's pad, not a pick */
    float at = 0.18f + 0.08f * rng_uni(&t->rng);      /* where along the string it is plucked */
    for (k = 0; k < n; k++) {
        float x = (float)k / (float)n;
        float tri = x < at ? x / at : (1.0f - x) / (1.0f - at);
        float e = (tri - 0.5f) * 1.6f + 0.5f * rng_bi(&t->rng);
        f += a * (e - f);
        s->buf[(s->w - n + k) & mask] = s->buf[(s->w - n + k) & mask] * 0.35f + amp * f;
    }
    s->since = 0.0f;
    s->amp0 = 0.0f;                                   /* (measured again over the attack) */
    s->glow = 1.0f;
    t->plucks++;
    t->last_string = (uint8_t)i;
}

/* the formant's place, in harmonics of the string: high while the string is loud, riding down as it quietens; settle
 * sets how slowly (a long settle keeps it high through most of the decay) */
static float formant_h(const tp_string_t *s, const tp_params_t *p, float jaw)
{
    float r = s->amp0 > 1e-5f ? fm_clampf(s->amp / s->amp0, 1e-4f, 1.0f) : 0.0f;
    float e = 0.6f / fm_clampf(p->settle_s, 0.3f, 6.0f);
    return 4.0f + (8.0f + 26.0f * jaw) * fm_powf(r, e);
}

void tanpura_render(tanpura_t *t, const tp_params_t *p, const tuning_t *tu, float *l, float *r, float *send,
                    uint32_t n)
{
    uint32_t done = 0, ns = p->nstrings < 4 ? 4u : p->nstrings > TP_MAX_STR ? TP_MAX_STR : p->nstrings;
    const uint32_t mask = TP_BUF - 1u, cmask = TP_CHO - 1u;
    float gl[TP_MAX_STR], gr[TP_MAX_STR], cl, cr;
    float target = p->on ? p->level : 0.0f;
    float gk = time_coef(p->on ? 0.05f : 0.6f);
    float step = 1.0f / (fm_clampf(p->cycle_s, 1.0f, 20.0f) * SR);
    uint32_t i;
    float jaw = fm_clampf(p->jawari, 0.0f, 1.0f);
    float contact = 1.0f - 0.45f * jaw;               /* the bridge touches the top (1 - contact) of each swing */
    float give = 0.65f - 0.35f * jaw;                 /* how far the string still moves into the bridge */
    const float fall = 0.99962f;                      /* the peak follower: about 60 ms to fall by e */
    const float t03 = 0.29131261f;                    /* tanh(0.3) */
    float drive = 1.0f + 3.0f * jaw;
    float flat = 1.0f - 0.6f * jaw;                   /* where the shaper's swing meets the bridge */
    float body = fm_clampf(p->body, 0.0f, 1.0f);
    float symp_per[TP_SYMP], symp_fb[TP_SYMP];
    float shim = 0.25f + 0.45f * fm_clampf(p->drift, 0.0f, 1.0f);
    float shim_inc = (0.17f + 0.25f * p->drift) * INV_SR;
    svf_coef_t bodyc = svf_coef(150.0f + 110.0f * body, 1.0f + 2.0f * body);
    svf_coef_t tonec = svf_coef(p->cutoff_hz, 0.6f + 4.0f * p->reso);
    /* BRIGHT: the loop's highs, the pluck's, and the jawari's buzz: how loud it is and how high it reaches */
    float br = fm_clampf(p->bright, 0.0f, 1.0f);
    float buzz_band = 0.5f + 2.2f * br, buzz_nose = 0.3f + 1.3f * br;
    float kc = onepole_coef(3000.0f + 6000.0f * br), inv_kc = 1.0f / kc;   /* the impact's own brightness */
    float band_top = 3500.0f + 3500.0f * br;
    svf_coef_t nosec = svf_coef(2200.0f + 1000.0f * br, 2.5f);

    for (i = 0; i < ns; i++) {
        float sp = p->pan + p->width * ((float)i / (float)(ns - 1) - 0.5f) * 1.2f;
        pan_gains(sp, &gl[i], &gr[i]);
        string_tune(&t->s[i], p, string_hz(p, tu, (int)i) * cents_ratio(t->s[i].drift_c));
    }
    pan_gains(p->pan, &cl, &cr);
    /* the sympathetic resonators: Sa, Pa and Sa' an octave up, each ringing about 4 s (shorter with less body) */
    {
        static const float RATIO[TP_SYMP] = {1.0f, 1.5f, 2.0f};
        float sa = tuning_hz(tu, SW_SA, 0, p->detune);
        for (i = 0; i < TP_SYMP; i++) {
            float hz = sa * RATIO[i];
            while (SR / hz > (float)TP_BUF - 4.0f)
                hz *= 2.0f;
            symp_per[i] = SR / hz - 0.5f;             /* (the damping's half-sample delay off the loop) */
            symp_fb[i] = fm_exp2f(-9.96578428f * symp_per[i] / ((2.0f + 8.0f * body) * SR));   /* T60 2..10 s */
        }
    }
    while (done < n) {
        uint32_t m = n - done < CHUNK ? n - done : CHUNK, k;
        float dt = (float)m * INV_SR;
        for (i = 0; i < ns; i++) {
            tp_string_t *s = &t->s[i];
            s->bandc = svf_coef(fm_clampf(s->hz * formant_h(s, p, jaw), 500.0f, band_top), 6.0f + 6.0f * jaw);
            s->bloom = 1.0f - fm_expf(-s->since * (1.0f / 0.12f));   /* the buzz blooms just after the pluck */
            if (s->since < 0.04f && s->amp > s->amp0)  /* the attack's peak: what the formant measures from */
                s->amp0 = s->amp;
            s->since += dt;
            s->glow *= fm_expf(-dt * 1.6f);
            s->drift_t -= dt;
            if (s->drift_t <= 0.0f) {
                s->drift_target = 6.0f * p->drift * rng_bi(&t->rng);
                s->drift_t = 2.0f + 3.0f * rng_uni(&t->rng);
            }
            s->drift_c += (s->drift_target - s->drift_c) * dt * 0.4f;
        }
        for (k = 0; k < m; k++) {
            float mono = 0.0f, ol = 0.0f, or_ = 0.0f, bl, sym = 0.0f, shaped = 0.0f, nb;
            /* the cycle: this tanpura's own clock is the shared one less its offset; a new cycle when it wraps */
            {
                float local, prev = t->phase - p->offset;
                prev -= fm_floorf(prev);
                t->phase += step;
                if (t->phase >= 1.0f)
                    t->phase -= 1.0f;
                local = t->phase - p->offset;
                local -= fm_floorf(local);
                if (t->fresh) {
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
                float rp = (float)s->w - s->dly, fr, x, y, ay, thr, nrm, ws, bp, out, rattle = 0.0f;
                uint32_t i0;
                if (rp < 0.0f)
                    rp += (float)TP_BUF;
                i0 = (uint32_t)rp;
                fr = rp - (float)i0;
                x = s->buf[i0 & mask] + fr * (s->buf[(i0 + 1u) & mask] - s->buf[i0 & mask]);
                s->lp += s->a * (x - s->lp);
                y = s->lp * s->g;
                /* the bridge: contact as deep as the swing itself, so it buzzes for the whole decay */
                ay = fm_fabsf(y);
                s->amp = ay > s->amp ? ay : s->amp * fall;
                thr = s->amp * contact;
                if (y < -thr) {
                    /* the string meets the bridge: once a swing, a small impact (broadband, as strong as the swing) */
                    if (s->armed) {
                        rattle = s->amp;
                        s->armed = 0;
                    }
                    y = -thr + (y + thr) * give;
                } else if (y > 0.0f) {
                    s->armed = 1;
                }
                s->click += kc * (rattle * inv_kc - s->click);     /* (a short pulse: as bright as BRIGHT allows) */
                rattle = s->click;
                s->buf[s->w & mask] = fm_flush(y);
                s->w++;
                /* the sound off the bridge: an asymmetric shaper at a steady drive (the swing normalised), then the
                 * formant band riding the harmonics */
                nrm = y / (s->amp + 1e-5f);
                if (nrm < -flat)                      /* the grazing corner: a dense spray of upper harmonics */
                    nrm = -flat + (nrm + flat) * 0.08f;
                ws = (fm_tanhf(drive * nrm + 0.3f) - t03) * s->amp;
                s->dc += 0.0008f * (ws - s->dc);
                ws -= s->dc;
                svf_run(&s->band, &s->bandc, ws * 0.3f + rattle * buzz_band, 0, &bp, 0);
                out = y + jaw * s->bloom * (0.45f * ws + 2.2f * bp);
                shaped += (ws * 0.2f + rattle * buzz_nose) * s->bloom;
                s->env += 0.0005f * (fm_fabsf(out) - s->env);
                mono += out;
                ol += out * gl[i];
                or_ += out * gr[i];
            }
            /* the nasal formant: the shaped bridge signal through a resonance near 2.5 kHz, for every string at once */
            svf_run(&t->nose, &nosec, shaped, 0, &nb, 0);
            nb *= 1.8f * jaw;
            mono += nb;
            ol += nb * cl;
            or_ += nb * cr;
            /* the sympathetic strings: three combs fed by everything, ringing on between the plucks */
            for (i = 0; i < TP_SYMP; i++) {
                float rp = (float)t->symp_w - symp_per[i], fr, x;
                uint32_t i0;
                if (rp < 0.0f)
                    rp += (float)TP_BUF;
                i0 = (uint32_t)rp;
                fr = rp - (float)i0;
                x = t->symp[i][i0 & mask] + fr * (t->symp[i][(i0 + 1u) & mask] - t->symp[i][i0 & mask]);
                t->symp_lp[i] += 0.55f * (x - t->symp_lp[i]);
                t->symp[i][t->symp_w & mask] = fm_flush(mono * 0.03f + t->symp_lp[i] * symp_fb[i]);
                sym += x;
            }
            t->symp_w++;
            sym *= 0.55f * body;
            ol += sym * cl;
            or_ += sym * cr;
            /* the gourd: a low resonance under it all */
            svf_run(&t->body_s, &bodyc, mono, 0, &bl, 0);
            ol += 0.25f * body * bl;
            or_ += 0.25f * body * bl;
            /* the tone filter, then the shimmer: each side through a delay drifting about 10 ms, in quadrature */
            svf_run(&t->filt_l, &tonec, ol, &ol, 0, 0);
            svf_run(&t->filt_r, &tonec, or_, &or_, 0, 0);
            {
                float ph = t->cho_ph, dl, dr, rl, rr, fl, frr, wl, wr;
                uint32_t a0, b0;
                t->cho[0][t->cho_w & cmask] = ol;
                t->cho[1][t->cho_w & cmask] = or_;
                dl = 441.0f + 66.0f * fm_sin_turns(ph);
                dr = 441.0f + 66.0f * fm_sin_turns(ph + 0.25f);
                rl = (float)t->cho_w - dl;
                rr = (float)t->cho_w - dr;
                if (rl < 0.0f) rl += (float)TP_CHO;
                if (rr < 0.0f) rr += (float)TP_CHO;
                a0 = (uint32_t)rl;
                b0 = (uint32_t)rr;
                fl = rl - (float)a0;
                frr = rr - (float)b0;
                wl = t->cho[0][a0 & cmask] + fl * (t->cho[0][(a0 + 1u) & cmask] - t->cho[0][a0 & cmask]);
                wr = t->cho[1][b0 & cmask] + frr * (t->cho[1][(b0 + 1u) & cmask] - t->cho[1][b0 & cmask]);
                t->cho_w++;
                t->cho_ph = ph + shim_inc >= 1.0f ? ph + shim_inc - 1.0f : ph + shim_inc;
                ol = ol * (1.0f - 0.5f * shim) + wr * shim;   /* (each side takes the other's: wider) */
                or_ = or_ * (1.0f - 0.5f * shim) + wl * shim;
            }
            t->gain += gk * (target - t->gain);
            {
                float g = t->gain * 0.55f;             /* (the curtain is dense: about the old level, with headroom) */
                l[done + k] += ol * g;
                r[done + k] += or_ * g;
                if (send)
                    send[done + k] += (ol + or_) * 0.5f * g * p->send;
            }
        }
        done += m;
    }
    /* the ringing string's harmonics for the picture: the formant's place and the string's level shape them */
    {
        tp_string_t *s = &t->s[t->last_string];
        float centre = formant_h(s, p, jaw);
        float lv = fm_clampf(s->env * 6.0f, 0.0f, 1.0f);
        for (i = 0; i < 16u; i++) {
            float hn = (float)(i + 1u);
            float base = fm_powf(0.85f, (float)i);
            float d = (hn - centre) / (1.5f + 2.0f * jaw);
            float band = jaw * fm_expf(-d * d);
            t->harm[i] = fm_clampf(lv * (base + band), 0.0f, 1.0f);
        }
    }
}
