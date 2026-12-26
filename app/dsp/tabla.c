/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Riyaz authors */
#include "tabla.h"

/* Concert Dayan natural pitch window: F#3..F#4 (185..370 Hz, centered at C4 = 261.63 Hz).
 * C#3 (138.6 Hz) folds cleanly to C#4 (277.2 Hz); C#4 stays C#4; G#3 stays G#3. */
#define DAYAN_REF_HZ 261.6256f
#define CTL_STRIDE 16u

static int closed(int s) { return s == ST_TE || s == ST_RE || s == ST_KE || s == ST_KAT; }

/* Per-stroke modal recipe: up to 6 circular-membrane eigenmodes (ratios, relative amplitudes, decay times in s)
 * plus attack tension drop, transient exciter filter, and overall voice trim. */
typedef struct {
    uint8_t nmodes;
    float ratio[TB_MODES];
    float amp[TB_MODES];
    float tau[TB_MODES];
    float drop_cents;                     /* initial upward pitch tension on finger impact */
    float drop_ms;                        /* how fast impact tension settles */
    float exc_hz, exc_q, exc_amp, exc_ms; /* bandpass skin/finger transient */
    float atk_ms;                         /* soft onset ramp */
    float gain;                           /* stroke loudness calibration */
} stroke_spec_t;

static const stroke_spec_t SPEC[NSTROKES] = {
    /* ST_NA: Chanti / Rim — crisp, singing goat-skin tonic with snappy tension attack */
    [ST_NA] = {
        6,
        {0.9984f, 1.0016f, 2.001f, 3.005f, 4.014f, 5.028f},
        {0.56f,   0.24f,   0.46f,  0.26f,  0.14f,  0.070f},
        {0.24f,   0.19f,   0.14f,  0.080f, 0.042f, 0.022f},
        48.0f, 7.5f, 2400.0f, 0.85f, 0.78f, 4.2f, 0.35f, 0.58f
    },
    /* ST_TIN: Sur / Maidan — sweeter, rounder, warmer skin ring */
    [ST_TIN] = {
        6,
        {0.506f, 0.9985f, 1.0015f, 2.001f, 3.004f, 4.012f},
        {0.15f,  0.64f,   0.22f,   0.30f,  0.14f,  0.055f},
        {0.085f, 0.29f,   0.23f,   0.15f,  0.075f, 0.036f},
        36.0f, 8.5f, 1650.0f, 0.75f, 0.62f, 5.2f, 0.45f, 0.56f
    },
    /* ST_TUN: Open Syahi — deep, hollow, woody open ring */
    [ST_TUN] = {
        6,
        {0.514f, 0.9986f, 1.0014f, 1.988f, 2.972f, 3.955f},
        {0.34f,  0.68f,   0.20f,   0.22f,  0.095f, 0.035f},
        {0.18f,  0.38f,   0.30f,   0.13f,  0.065f, 0.030f},
        42.0f, 9.0f, 1100.0f, 0.70f, 0.50f, 6.5f, 0.60f, 0.56f
    },
    /* ST_TE: Closed Syahi (middle/ring fingers) — tight, dry, punchy woody knock */
    [ST_TE] = {
        6,
        {0.84f, 1.12f, 1.74f, 2.58f, 3.62f, 4.95f},
        {0.32f, 0.48f, 0.38f, 0.28f, 0.16f, 0.08f},
        {0.022f, 0.019f, 0.014f, 0.010f, 0.007f, 0.0045f},
        55.0f, 4.5f, 2200.0f, 0.72f, 1.05f, 4.5f, 0.25f, 0.58f
    },
    /* ST_RE: Closed Syahi (index finger) — lighter, higher, snappier counterpart to TE */
    [ST_RE] = {
        6,
        {0.92f, 1.24f, 1.94f, 2.88f, 4.08f, 5.45f},
        {0.26f, 0.44f, 0.38f, 0.28f, 0.18f, 0.09f},
        {0.018f, 0.015f, 0.012f, 0.009f, 0.0065f, 0.004f},
        50.0f, 4.0f, 3100.0f, 0.80f, 1.00f, 3.6f, 0.22f, 0.55f
    },
    /* ST_TAS: Sharp Chanti Edge Flick */
    [ST_TAS] = {
        6,
        {1.000f, 2.006f, 3.018f, 4.038f, 5.070f, 6.140f},
        {0.16f,  0.42f,  0.38f,  0.26f,  0.16f,  0.09f},
        {0.075f, 0.095f, 0.068f, 0.044f, 0.028f, 0.018f},
        45.0f, 3.5f, 4200.0f, 1.10f, 0.90f, 2.8f, 0.22f, 0.52f
    },
    /* ST_GE: Open Bayan — warm copper/brass bass bloom with elastic strike settle */
    [ST_GE] = {
        5,
        {1.000f, 1.560f, 2.140f, 2.960f, 3.880f, 0.0f},
        {0.82f,  0.34f,  0.20f,  0.10f,  0.045f, 0.0f},
        {0.38f,  0.16f,  0.090f, 0.045f, 0.022f, 0.0f},
        240.0f, 18.0f, 540.0f, 0.70f, 0.52f, 7.5f, 1.0f, 0.62f
    },
    /* ST_GHE: Gliding Bayan with Meend — deep warm bass climbing expressively under wrist pressure */
    [ST_GHE] = {
        5,
        {1.000f, 1.550f, 2.120f, 2.940f, 3.820f, 0.0f},
        {0.84f,  0.34f,  0.20f,  0.10f,  0.045f, 0.0f},
        {0.46f,  0.19f,  0.105f, 0.052f, 0.025f, 0.0f},
        195.0f, 15.0f, 520.0f, 0.70f, 0.48f, 7.5f, 1.0f, 0.62f
    },
    /* ST_KE: Closed Flat-Palm Bayan — dry hollow palm thud */
    [ST_KE] = {
        4,
        {1.00f, 1.78f, 2.85f, 4.20f, 0.0f, 0.0f},
        {0.46f, 0.36f, 0.26f, 0.14f, 0.0f, 0.0f},
        {0.024f, 0.017f, 0.012f, 0.008f, 0.0f, 0.0f},
        65.0f, 6.0f, 1200.0f, 0.60f, 1.05f, 6.5f, 0.35f, 0.56f
    },
    /* ST_KAT: Sharp Bayan Slap — crisp dry rim/palm crack */
    [ST_KAT] = {
        4,
        {1.00f, 1.88f, 3.12f, 4.65f, 0.0f, 0.0f},
        {0.34f, 0.38f, 0.28f, 0.18f, 0.0f, 0.0f},
        {0.018f, 0.013f, 0.009f, 0.006f, 0.0f, 0.0f},
        60.0f, 4.5f, 2800.0f, 0.85f, 1.10f, 4.2f, 0.28f, 0.56f
    },
};

void tabla_init(tabla_t *t, uint32_t seed)
{
    uint32_t i;
    for (i = 0; i < TB_VOICES; i++)
        t->v[i].on = 0;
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

/* Fold Sa into the concert Dayan octave (185..370 Hz) and apply fine Dayan cents offset */
static float dayan_hz(const tb_params_t *p)
{
    float f = p->sa_hz > 20.0f ? p->sa_hz : 277.1826f;
    while (f * 1.41421356f < DAYAN_REF_HZ) f *= 2.0f;
    while (f > DAYAN_REF_HZ * 1.41421356f) f *= 0.5f;
    return f * cents_ratio(p->dayan_cents);
}

static void set_voice_pitch(tb_voice_t *v, float mult)
{
    uint8_t m;
    float f0 = v->base_hz * mult;
    for (m = 0; m < v->nmodes; m++) {
        float fm = f0 * v->ratio[m];
        if (fm > 0.45f * SR)
            fm = 0.45f * SR;
        {
            float w = TWO_PI * fm * INV_SR;
            v->cr[m] = fm_cosf(w);
            v->ci[m] = fm_sinf(w);
        }
    }
}

static void start_stroke(tabla_t *t, int s, float vel, const tb_params_t *p)
{
    uint32_t i, best = 0;
    uint8_t m;
    int drum;
    const stroke_spec_t *sp;
    tb_voice_t *v;
    float bright, decay_jit, base;

    if (s < 0 || s >= NSTROKES)
        return;
    drum = ST_IS_BAYAN(s);
    sp = &SPEC[s];

    /* Choke ringing voices on the same drum: closed strokes mute crisply, open strokes damp gently */
    for (i = 0; i < TB_VOICES; i++)
        if (t->v[i].on && t->v[i].drum == (uint8_t)drum)
            t->v[i].fade = closed(s) ? 0.9960f : 0.9994f;

    /* Pick a free voice, else steal the oldest */
    for (i = 0; i < TB_VOICES; i++) {
        if (!t->v[i].on) {
            best = i;
            break;
        }
        if (t->v[i].age > t->v[best].age)
            best = i;
    }
    v = &t->v[best];

    /* Organic micro-humanization: keep pitched open Dayan strokes rock-solid (< 0.5c), vary closed/bayan slightly */
    if (!drum) {
        base = dayan_hz(p);
        if (closed(s))
            base *= cents_ratio(rng_bi(&t->rng) * 20.0f);
        else
            base *= cents_ratio(rng_bi(&t->rng) * 0.4f);
    } else if (s == ST_GE || s == ST_GHE) {
        base = 92.0f * cents_ratio(rng_bi(&t->rng) * 12.0f);
    } else if (s == ST_KE) {
        base = 148.0f * cents_ratio(rng_bi(&t->rng) * 30.0f);
    } else {
        base = 185.0f * cents_ratio(rng_bi(&t->rng) * 30.0f);
    }

    /* Velocity-dependent timbre: soft ghost strokes sound genuinely darker & rounder, hard strokes sparkle */
    bright = 0.45f + 0.65f * vel;
    decay_jit = 0.94f + 0.12f * rng_uni(&t->rng);

    v->on = 1;
    v->stroke = (uint8_t)s;
    v->drum = (uint8_t)drum;
    v->nmodes = sp->nmodes;
    v->ctl_cnt = 0;
    v->base_hz = base;

    for (m = 0; m < sp->nmodes; m++) {
        /* Slight organic tilt on upper modes + randomized starting phase for non-fundamental modes */
        float tilt = m <= 1 ? 1.0f : fm_powf(bright, 0.55f * (float)(m - 1));
        float tau = sp->tau[m] * decay_jit * (0.85f + 0.20f * vel);
        float ph = (m == 0) ? 0.0f : (rng_bi(&t->rng) * 0.35f);
        v->ratio[m] = sp->ratio[m];
        v->re[m] = fm_sinf(ph);
        v->im[m] = fm_cosf(ph);
        v->amp[m] = sp->amp[m] * tilt * (0.94f + 0.12f * rng_uni(&t->rng));
        v->dec[m] = fm_expf(-INV_SR / fm_maxf(tau, 0.002f));
    }

    v->drop = cents_ratio(sp->drop_cents * (0.65f + 0.50f * vel)) - 1.0f;
    v->drop_k = fm_expf(-(float)CTL_STRIDE * INV_SR / (sp->drop_ms * 0.001f));

    if (s == ST_GHE && p->meend_cents > 0.5f) {
        float mc = p->meend_cents * (0.88f + 0.24f * rng_uni(&t->rng));
        v->meend = 1.0f;
        v->meend_tgt = cents_ratio(mc);
        v->meend_k = 1.0f - fm_expf(-(float)CTL_STRIDE * INV_SR / 0.11f);
        v->meend_delay = 0.018f * SR;
    } else {
        v->meend = 1.0f;
        v->meend_tgt = 1.0f;
        v->meend_k = 0.0f;
        v->meend_delay = 0.0f;
    }

    set_voice_pitch(v, v->meend + v->drop);

    /* Skin/finger transient exciter: cutoff follows velocity for natural soft-hand feel */
    v->exc_amp = sp->exc_amp * (0.55f + 0.55f * vel);
    v->exc_dec = fm_expf(-INV_SR / (sp->exc_ms * 0.001f));
    v->exc_f.ic1 = v->exc_f.ic2 = 0.0f;
    v->exc_c = svf_coef(sp->exc_hz * (0.72f + 0.36f * vel), sp->exc_q);

    v->gain = sp->gain * fm_powf(vel, 1.35f);
    v->fade = 1.0f;
    v->atk = 0.0f;
    v->atk_inc = 1.0f / fm_maxf(sp->atk_ms * 0.001f * SR, 1.0f);
    v->age = 0;

    if (vel > t->drum[drum])
        t->drum[drum] = vel;
}

void tabla_render(tabla_t *t, const tb_params_t *p, float *l, float *r, float *send, uint32_t n)
{
    uint32_t k, i;
    float gd_l, gd_r, gb_l, gb_r;
    float sp = p->width > 0.0f ? p->width * 0.5f : 0.0f;
    float lv = p->level;
    float bg = 1.0f + p->bayan_bias;
    if (bg < 0.0f) bg = 0.0f;

    pan_gains(sp, &gd_l, &gd_r);          /* Dayan right, Bayan left by stereo width */
    pan_gains(-sp, &gb_l, &gb_r);

    for (k = 0; k < n; k++) {
        float dl = 0.0f, bl = 0.0f;

        while (t->npend && t->pend[0].at <= t->clock) {
            const bol_t *bo = &BOLS[t->pend[0].bol];
            float vel = (float)t->pend[0].vel * (1.0f / 127.0f);
            start_stroke(t, bo->dayan, vel, p);
            start_stroke(t, bo->bayan, vel, p);
            t->strikes++;
            for (i = 1; i < t->npend; i++)
                t->pend[i - 1] = t->pend[i];
            t->npend--;
        }

        for (i = 0; i < TB_VOICES; i++) {
            tb_voice_t *v = &t->v[i];
            float x = 0.0f, peak_a = 0.0f;
            uint8_t m;
            if (!v->on)
                continue;

            /* Control-rate pitch update (strike tension drop + Ghe meend glide) */
            if (++v->ctl_cnt >= CTL_STRIDE) {
                int moved = 0;
                v->ctl_cnt = 0;
                if (v->drop > 1e-4f) {
                    v->drop *= v->drop_k;
                    if (v->drop <= 1e-4f) v->drop = 0.0f;
                    moved = 1;
                }
                if (v->meend_k > 0.0f) {
                    if (v->meend_delay > 0.0f) {
                        v->meend_delay -= (float)CTL_STRIDE;
                    } else if (fm_fabsf(v->meend_tgt - v->meend) > 2e-4f) {
                        v->meend += (v->meend_tgt - v->meend) * v->meend_k;
                        moved = 1;
                    }
                }
                if (moved)
                    set_voice_pitch(v, v->meend + v->drop);
            }

            /* Coupled-form modal resonator bank */
            for (m = 0; m < v->nmodes; m++) {
                float a = v->amp[m];
                if (a > 1e-5f) {
                    float nr = v->cr[m] * v->re[m] - v->ci[m] * v->im[m];
                    v->im[m] = v->ci[m] * v->re[m] + v->cr[m] * v->im[m];
                    v->re[m] = nr;
                    x += nr * a;
                    a *= v->dec[m];
                    v->amp[m] = a;
                    if (a > peak_a) peak_a = a;
                }
            }

            /* Skin / finger transient burst (runs only during the first ~10 ms) */
            if (v->exc_amp > 1e-4f) {
                float bp = 0.0f;
                svf_run(&v->exc_f, &v->exc_c, rng_bi(&t->rng), 0, &bp, 0);
                x += bp * v->exc_amp;
                v->exc_amp *= v->exc_dec;
                if (v->exc_amp > peak_a) peak_a = v->exc_amp;
            }

            if (v->atk < 1.0f) {
                v->atk += v->atk_inc;
                if (v->atk > 1.0f) v->atk = 1.0f;
                x *= v->atk;
            }

            x *= v->gain;
            if (v->fade < 1.0f)
                v->gain *= v->fade;
            v->age++;

            if ((peak_a < 2e-4f && v->exc_amp <= 1e-4f) || v->gain < 1e-4f) {
                v->on = 0;
                continue;
            }

            if (v->drum)
                bl += x;
            else
                dl += x;
        }

        /* Subtle warm drum-head saturation on both drums for organic goat-skin body */
        dl = fm_tanhf(dl * 1.15f) * 0.87f;
        bl = fm_tanhf(bl * bg);
        l[k] += (dl * gd_l + bl * gb_l) * lv;
        r[k] += (dl * gd_r + bl * gb_r) * lv;
        if (send)
            send[k] += (dl + bl) * lv * p->send;
        t->clock++;
    }

    t->drum[0] *= fm_expf(-(float)n * INV_SR * 5.0f);
    t->drum[1] *= fm_expf(-(float)n * INV_SR * 3.0f);
}
