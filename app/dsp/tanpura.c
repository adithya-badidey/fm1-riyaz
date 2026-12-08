/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Riyaz authors */
#include "tanpura.h"

#define CHUNK 128u                        /* partial targets & phasor steps refresh every ~2.9 ms */

/* Per-harmonic octave emphasis (powers of 2: +1, +2, +3, +4 octaves sing out cleanly) */
static const float H_OCT[TP_HARM] = {
    1.0f, 2.4f, 1.0f, 2.3f, 1.0f, 1.0f, 1.0f, 1.8f,
    1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 2.0f,
    1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f
};

/* Acoustic tanpura body resonance curve (fixed in Hz so transposing Sa preserves the gourd/bridge timbre):
 * warm low-mid, resonant formants near ~980 Hz, ~2350 Hz and ~3750 Hz, subtle bridge dip near ~3180 Hz, and a
 * smooth rolloff above roll_hz (4200 Hz at BRIGHT 0.55). */
static float body_gain(float hz, float body, float roll_hz, float roll_slope)
{
    float b = 0.25f + 1.5f * body;        /* 1.0 at default BODY 0.5 */
    float g = 0.42f;
    float d0, d1, d2, d3, dn;
    if (hz > 14000.0f)
        return 0.0f;
    d0 = (hz - 320.0f) * (1.0f / 220.0f);
    g += 0.22f * b * fm_expf(-d0 * d0);
    d1 = (hz - 980.0f) * (1.0f / 280.0f);
    g += 0.58f * b * fm_expf(-d1 * d1);
    d2 = (hz - 2350.0f) * (1.0f / 560.0f);
    g += 0.72f * b * fm_expf(-d2 * d2);
    d3 = (hz - 3750.0f) * (1.0f / 480.0f);
    g += 1.05f * b * fm_expf(-d3 * d3);
    dn = (hz - 3180.0f) * (1.0f / 220.0f);
    g *= 1.0f - (0.60f * fm_minf(b, 1.25f)) * fm_expf(-dn * dn);
    if (hz > roll_hz) {
        float r = (hz - roll_hz) * (1.0f / 1700.0f);
        g *= fm_expf(-roll_slope * r);
    }
    return g;
}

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
    uint32_t i, h;
    t->rng.s = seed ? seed : 1u;
    for (i = 0; i < TP_MAX_STR; i++) {
        tp_string_t *s = &t->s[i];
        for (h = 0; h < TP_HARM; h++) {
            /* random initial phase per partial: translucent halo, never a sawtooth impulse */
            float ph = rng_uni(&t->rng);
            s->re[h] = fm_cosf(ph * TWO_PI);
            s->im[h] = fm_sinf(ph * TWO_PI);
            s->cr[h] = 1.0f;
            s->ci[h] = 0.0f;
            s->amp[h] = 0.0f;
            s->damp[h] = 0.0f;
            s->h_env[h] = 0.0f;
        }
        s->p_drive = s->env = 0.0f;
        s->j_drive = s->jenv = 0.0f;
        s->hz = 100.0f;
        s->drift_c = s->drift_target = s->drift_t = 0.0f;
        s->glow = 0.0f;
    }
    t->gain = 0.0f;
    t->time_s = 0.0f;
    t->filt_l.ic1 = t->filt_l.ic2 = 0.0f;
    t->filt_r.ic1 = t->filt_r.ic2 = 0.0f;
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
    uint32_t i;
    t->phase = 0.0f;
    t->slot = 0;
    t->fresh = 1;
    for (i = 0; i < TP_MAX_STR; i++) {
        t->next_at[i] = (float)i / (float)TP_MAX_STR;
        t->next_vel[i] = 1.0f;
    }
}

/* subtle natural beating on unison string pairs (Jodi Sa strings), scaled by DRIFT (0 when DRIFT == 0) */
static float unison_offset_cents(const tp_params_t *p, uint32_t i, float drift)
{
    uint32_t j;
    if (drift <= 0.0f)
        return 0.0f;
    for (j = 0; j < i; j++) {
        if (p->swara[j] == p->swara[i] && p->octave[j] == p->octave[i] &&
            fm_fabsf(p->cents[j] - p->cents[i]) < 0.25f)
            return 6.0f * drift;          /* +1.8 cents at default DRIFT 0.3 */
    }
    return 0.0f;
}

/* pluck: pour energy into continuous attack & bloom reservoirs — never truncates a still-ringing string */
static void pluck(tanpura_t *t, const tp_params_t *p, uint32_t i, float vel)
{
    tp_string_t *s = &t->s[i];
    float v = vel * p->slevel[i];
    s->p_drive += v;
    s->j_drive += v;
    s->glow = v > 0.001f ? 1.0f : 0.0f;
    t->plucks++;
    t->last_string = (uint8_t)i;
}

void tanpura_render(tanpura_t *t, const tp_params_t *p, const tuning_t *tu, float *l, float *r, float *send,
                    uint32_t n)
{
    uint32_t done = 0, ns = p->nstrings < 4 ? 4u : p->nstrings > TP_MAX_STR ? TP_MAX_STR : p->nstrings;
    uint32_t i, h;
    float gl[TP_MAX_STR], gr[TP_MAX_STR];
    float target = p->on ? p->level : 0.0f;
    float gk = time_coef(p->on ? 0.05f : 0.6f);
    float step = 1.0f / (fm_clampf(p->cycle_s, 1.0f, 20.0f) * SR);
    float jaw = fm_clampf(p->jawari, 0.0f, 1.0f);
    float br = fm_clampf(p->bright, 0.0f, 1.0f);
    float body = fm_clampf(p->body, 0.0f, 1.0f);
    float drift = fm_clampf(p->drift, 0.0f, 1.0f);
    float width = fm_clampf(p->width, 0.0f, 1.0f);
    float decay_s = fm_clampf(p->decay_s, 2.0f, 20.0f);
    float settle_s = fm_clampf(p->settle_s, 0.3f, 6.0f);
    /* BRIGHT shapes the upper rolloff knee & slope (4200 Hz, 0.78 at default 0.55) */
    float roll_hz = 1800.0f + 4363.6f * br;
    float roll_slope = 1.35f - 1.036f * br;
    float br_hi = 0.45f + br;             /* 1.0 at default BRIGHT 0.55 */
    /* JAWARI scales upper-harmonic opening smoothly from closed (0) to open buzz (1); 1.0 at default 0.7 */
    float jaw_open = fm_clampf(jaw * (1.0f / 0.7f), 0.0f, 1.35f);
    /* Independent per-partial shimmer depth: 0.30 at default DRIFT 0.3, gentle even at DRIFT 0 */
    float lfo_depth = fm_clampf(0.06f + 0.80f * drift, 0.06f, 0.40f);
    /* Odd/even harmonic stereo halo weights around each string's pan */
    float halo_same = 0.50f + 0.50f * width;       /* 0.65 at default WIDTH 0.3 */
    float halo_other = 1.0f - halo_same;
    float halo_cross = 0.25f * fm_minf(width * (1.0f / 0.3f), 1.2f);
    svf_coef_t tonec = svf_coef(p->cutoff_hz, 0.6f + 4.0f * p->reso);

    for (i = 0; i < ns; i++) {
        float sp = p->pan + width * ((float)i / (float)(ns - 1u) - 0.5f) * 1.4f;
        pan_gains(sp, &gl[i], &gr[i]);
    }

    while (done < n) {
        uint32_t m = n - done < CHUNK ? n - done : CHUNK, k;
        float dt = (float)m * INV_SR;
        float inv_m = 1.0f / (float)m;
        /* Decay constants scaled from DECAY (5.2 s at default 16 s) and SETTLE (2.2 s default) */
        float env_tau = decay_s * (5.2f / 16.0f);
        float dec_env = fm_expf(-dt / env_tau);
        float dec_j = fm_expf(-dt / settle_s);
        float h_rate_scale = 16.0f / decay_s;

        t->time_s += dt;
        if (t->time_s >= 100.0f)          /* 100 s is an exact integer cycle for every LFO rate (0.28 + 0.17*k) */
            t->time_s -= 100.0f;

        for (i = 0; i < ns; i++) {
            tp_string_t *s = &t->s[i];
            float hz, atk_rate, pour, bloom_rate, jpour, sweep_h, lobe_w;
            int is_low = p->octave[i] < 0;

            s->glow *= fm_expf(-dt * 1.6f);
            s->drift_t -= dt;
            if (s->drift_t <= 0.0f) {
                s->drift_target = 4.0f * drift * rng_bi(&t->rng);   /* ±1.2 cents at default DRIFT 0.3 */
                s->drift_t = 2.5f + 3.5f * rng_uni(&t->rng);
            }
            s->drift_c += (s->drift_target - s->drift_c) * dt * 0.35f;
            if (drift <= 0.0f)
                s->drift_c = 0.0f;

            hz = tuning_hz(tu, p->swara[i], p->octave[i],
                           p->cents[i] + p->detune + unison_offset_cents(p, i, drift) + s->drift_c);
            s->hz = hz;

            /* Continuous two-stage attack and bloom reservoirs */
            atk_rate = 1.0f - fm_expf(-dt / (is_low ? 0.16f : 0.05f));
            pour = s->p_drive * atk_rate;
            s->p_drive -= pour;
            s->env = fm_flush(s->env * dec_env + pour);

            bloom_rate = 1.0f - fm_expf(-dt / 0.18f);
            jpour = s->j_drive * bloom_rate;
            s->j_drive -= jpour;
            s->jenv = fm_flush(s->jenv * dec_j + jpour);

            sweep_h = 3.5f + (14.5f * jaw) * fm_minf(s->jenv, 1.0f);
            lobe_w = 1.0f / (3.8f + 2.5f * jaw);

            for (h = 0; h < TP_HARM; h++) {
                float kh = (float)(h + 1u);
                /* Measured steel-string stiffness dispersion B = 5e-6 */
                float fk = kh * hz * fm_sqrtf(1.0f + 5e-6f * kh * kh);
                float tg = 0.0f;
                if (fk < 16000.0f) {
                    float w = TWO_PI * fk * INV_SR;
                    float norm, h_dec, h_pour, dh, jaw_lobe, lfo, warm, e_h, hi_mix;
                    s->cr[h] = fm_cosf(w);
                    s->ci[h] = fm_sinf(w);
                    norm = fm_rsqrtf(s->re[h] * s->re[h] + s->im[h] * s->im[h] + 1e-12f);
                    s->re[h] *= norm;
                    s->im[h] *= norm;

                    h_dec = fm_expf(-dt * h_rate_scale * (0.12f + 0.0014f * kh * kh));
                    h_pour = h < 4u ? pour : jpour;
                    s->h_env[h] = fm_flush(s->h_env[h] * h_dec + h_pour);

                    dh = (kh - sweep_h) * lobe_w;
                    jaw_lobe = 0.32f + 1.10f * jaw * fm_expf(-dh * dh);
                    lfo = (1.0f - lfo_depth) +
                          lfo_depth * fm_sin_turns(t->time_s * (0.28f + 0.17f * kh) + 0.37f * (float)(i * 7u + h));
                    warm = (is_low && kh > 10.0f) ? fm_expf(-0.14f * (kh - 10.0f)) : 1.0f;
                    /* At JAWARI 0, harmonics above the 2nd stay gentle and closed; at 0.7, full open voice */
                    hi_mix = h < 2u ? 1.0f : (0.12f + 0.88f * jaw_open) * br_hi;
                    e_h = 0.25f * s->env + 0.75f * s->h_env[h];
                    tg = e_h * jaw_lobe * lfo * warm * hi_mix * H_OCT[h] * body_gain(fk, body, roll_hz, roll_slope);
                } else {
                    s->h_env[h] = 0.0f;
                }
                s->damp[h] = (tg - s->amp[h]) * inv_m;
            }
        }

        for (k = 0; k < m; k++) {
            float ol = 0.0f, or_ = 0.0f;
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
                float yo = 0.0f, ye = 0.0f;
                float *re = s->re, *im = s->im, *am = s->amp;
                const float *cr = s->cr, *ci = s->ci, *da = s->damp;
                for (h = 0; h < TP_HARM; h += 2u) {
                    float nr0 = cr[h] * re[h] - ci[h] * im[h];
                    float nr1 = cr[h + 1u] * re[h + 1u] - ci[h + 1u] * im[h + 1u];
                    im[h] = ci[h] * re[h] + cr[h] * im[h];
                    re[h] = nr0;
                    am[h] += da[h];
                    yo += am[h] * im[h];

                    im[h + 1u] = ci[h + 1u] * re[h + 1u] + cr[h + 1u] * im[h + 1u];
                    re[h + 1u] = nr1;
                    am[h + 1u] += da[h + 1u];
                    ye += am[h + 1u] * im[h + 1u];
                }
                ol += (yo * halo_same + ye * halo_other) * gl[i] +
                      (ye * halo_same + yo * halo_other) * gr[i] * halo_cross;
                or_ += (ye * halo_same + yo * halo_other) * gr[i] +
                       (yo * halo_same + ye * halo_other) * gl[i] * halo_cross;
            }

            svf_run(&t->filt_l, &tonec, ol, &ol, 0, 0);
            svf_run(&t->filt_r, &tonec, or_, &or_, 0, 0);
            t->gain += gk * (target - t->gain);
            {
                /* Gain calibrated so default level (0.62) sits at ~0.06 RMS with clean headroom in the full mix */
                float g = t->gain * 0.065f;
                l[done + k] += ol * g;
                r[done + k] += or_ * g;
                if (send)
                    send[done + k] += (ol + or_) * 0.5f * g * p->send;
            }
        }
        done += m;
    }

    /* Live 16-bar harmonic display from the last plucked string's actual partial amplitudes */
    {
        const tp_string_t *s = &t->s[t->last_string];
        float peak = 0.05f;
        for (i = 0; i < 16u; i++)
            if (s->amp[i] > peak)
                peak = s->amp[i];
        {
            float scale = fm_minf(1.0f / peak, 2.5f);
            for (i = 0; i < 16u; i++)
                t->harm[i] = fm_clampf(s->amp[i] * scale, 0.0f, 1.0f);
        }
    }
}
