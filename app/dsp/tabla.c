/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Riyaz authors */
#include "tabla.h"

/* Concert Dayan natural pitch window: F#3..F#4 (185..370 Hz, centered at C4 = 261.63 Hz).
 * C#3 (138.6 Hz) folds cleanly to C#4 (277.2 Hz); C#4 stays C#4; G#3 stays G#3. */
#define DAYAN_REF_HZ 261.6256f
#define CTL_STRIDE 32u

static int closed(int s) { return s == ST_TE || s == ST_RE || s == ST_KE || s == ST_KAT; }

/* Fast Padé soft-clip approximating tanh(x) with zero expf calls */
static inline float fast_tanh(float x)
{
    float x2;
    if (x > 2.5f) return 1.0f;
    if (x < -2.5f) return -1.0f;
    x2 = x * x;
    return x * (27.0f + x2) / (27.0f + 9.0f * x2);
}

/* Per-stroke modal recipe calibrated to both real spectrograms and acoustic ear tests:
 * up to 8 circular-membrane modes (ratio, amplitude, decay tau in s) + impact pitch arch
 * (drop_cents/drop_ms, optional rise_ms for Ge's rise-then-fall) + dual-band skin exciter + drive. */
typedef struct {
    uint8_t nmodes;
    float ratio[TB_MODES];
    float amp[TB_MODES];
    float tau[TB_MODES];
    float drop_cents, drop_ms, rise_ms;   /* rise_ms > 0 => arch (rises then falls); 0 => immediate drop */
    float exc1_hz, exc1_q, exc1_amp, exc1_ms;
    float exc2_hz, exc2_q, exc2_amp, exc2_ms;
    float atk_ms;
    float drive;                          /* membrane saturation drive (>1.0 adds warm growl) */
    float gain;
} stroke_spec_t;

static const stroke_spec_t SPEC[NSTROKES] = {
    /* ST_NA (na.wav): clean linear modal sum (drive=1.0 -> zero fake IM stripes above 1.5 kHz!).
     * Fast low-mid skin knock (1.0f/1.38f, 12-14 ms) + crisp 3 ms rim tap give percussive punch;
     * 2f (557 Hz, 195 ms) carries the tail while 3f (838 Hz, 58 ms) & 4f (1136 Hz, 46 ms) give the snap. */
    [ST_NA] = {
        8,
        {1.000f, 1.380f, 1.996f, 2.004f, 3.000f, 4.020f, 5.180f, 2.380f},
        {0.260f, 0.240f, 0.130f, 0.090f, 0.960f, 0.260f, 0.140f, 0.160f},
        {0.013f, 0.011f, 0.200f, 0.175f, 0.058f, 0.045f, 0.018f, 0.010f},
        42.0f, 6.5f, 0.0f,
        2900.0f, 0.55f, 0.85f, 5.5f,
        1350.0f, 0.50f, 0.45f, 14.0f,
        0.12f, 1.00f, 0.62f
    },
    /* ST_TIN (na-open.wav): clean linear harmonic comb (1.11f + 2f + 3f + 4f + 5f), crisp finger punch. */
    [ST_TIN] = {
        7,
        {1.112f, 1.420f, 1.996f, 2.004f, 3.000f, 4.012f, 5.030f, 0.0f},
        {0.880f, 0.220f, 0.150f, 0.100f, 0.700f, 0.300f, 0.120f, 0.0f},
        {0.185f, 0.012f, 0.300f, 0.250f, 0.056f, 0.048f, 0.018f, 0.0f},
        34.0f, 7.0f, 0.0f,
        2450.0f, 0.55f, 0.72f, 6.0f,
        1200.0f, 0.50f, 0.38f, 15.0f,
        0.14f, 1.00f, 0.58f
    },
    /* ST_TUN (tun.wav): clean linear open-syahi 1.12f ring + fast percussive finger-on-syahi knock. */
    [ST_TUN] = {
        7,
        {1.118f, 1.123f, 1.560f, 2.420f, 1.995f, 3.005f, 0.620f, 0.0f},
        {0.840f, 0.240f, 0.300f, 0.200f, 0.038f, 0.028f, 0.240f, 0.0f},
        {0.290f, 0.235f, 0.013f, 0.009f, 0.210f, 0.028f, 0.015f, 0.0f},
        46.0f, 8.5f, 0.0f,
        1400.0f, 0.55f, 0.75f, 5.0f,
        550.0f,  0.55f, 0.52f, 12.0f,
        0.14f, 1.00f, 0.68f
    },
    /* ST_TE (te.wav): muffled woody low-mid syahi thud + damped mid-band skin tail fading smoothly to ~65 ms. */
    [ST_TE] = {
        7,
        {0.426f, 0.666f, 0.811f, 1.115f, 1.313f, 1.930f, 2.460f, 0.0f},
        {0.620f, 0.780f, 0.540f, 0.440f, 0.420f, 0.280f, 0.220f, 0.0f},
        {0.019f, 0.015f, 0.018f, 0.016f, 0.016f, 0.014f, 0.016f, 0.0f},
        30.0f, 5.0f, 0.0f,
        1650.0f, 0.42f, 0.78f, 13.0f,
        520.0f,  0.48f, 0.68f, 18.0f,
        0.18f, 1.00f, 0.54f
    },
    /* ST_RE (re.wav): muffled low woody knock + broader damped skin-slap wash fading cleanly by ~60 ms. */
    [ST_RE] = {
        6,
        {0.220f, 0.521f, 0.667f, 1.317f, 2.150f, 3.100f, 0.0f, 0.0f},
        {0.520f, 0.720f, 0.840f, 0.200f, 0.140f, 0.100f, 0.0f, 0.0f},
        {0.020f, 0.017f, 0.015f, 0.018f, 0.012f, 0.010f, 0.0f, 0.0f},
        28.0f, 4.5f, 0.0f,
        2100.0f, 0.38f, 0.85f, 12.0f,
        680.0f,  0.45f, 0.62f, 16.0f,
        0.16f, 1.00f, 0.52f
    },
    /* ST_TAS (tas_2.wav): clean linear rim flick (drive=1.0 -> crisp 2f/3f/4f with dark gaps above 1.6 kHz). */
    [ST_TAS] = {
        8,
        {1.000f, 1.320f, 1.996f, 2.004f, 3.012f, 4.035f, 5.080f, 2.450f},
        {0.200f, 0.240f, 0.780f, 0.340f, 0.400f, 0.240f, 0.100f, 0.150f},
        {0.012f, 0.013f, 0.215f, 0.185f, 0.050f, 0.038f, 0.019f, 0.010f},
        44.0f, 5.5f, 0.0f,
        3200.0f, 0.55f, 0.85f, 5.5f,
        1450.0f, 0.50f, 0.42f, 13.0f,
        0.12f, 1.00f, 0.58f
    },
    /* ST_GE (ghe_7.wav): clean linear Bayan (drive=1.0 -> pure 1f + 3f curve, zero fake stacked stripes!)
     * with subtle rise-then-fall pitch arch on fingertip press. */
    [ST_GE] = {
        5,
        {1.000f, 1.840f, 3.020f, 3.820f, 5.000f, 0.0f, 0.0f, 0.0f},
        {1.000f, 0.030f, 0.065f, 0.020f, 0.022f, 0.0f, 0.0f, 0.0f},
        {0.305f, 0.140f, 0.065f, 0.045f, 0.032f, 0.0f, 0.0f, 0.0f},
        400.0f, 52.0f, 14.0f,
        750.0f,  0.50f, 0.36f, 9.0f,
        280.0f,  0.55f, 0.30f, 18.0f,
        0.55f, 1.00f, 0.66f
    },
    /* ST_GHE (ghe_5.wav): copper-kettle odd-harmonic ladder (1f, 3f, 5f, 7f) with gentle acoustic drive (1.35)
     * that preserves the dark spectral gaps between odd modes while adding subtle warmth/growl. */
    [ST_GHE] = {
        8,
        {1.000f, 1.835f, 3.015f, 3.815f, 4.985f, 5.960f, 7.000f, 8.990f},
        {0.940f, 0.055f, 0.320f, 0.080f, 0.175f, 0.035f, 0.058f, 0.032f},
        {0.525f, 0.420f, 0.240f, 0.220f, 0.125f, 0.115f, 0.078f, 0.062f},
        130.0f, 22.0f, 8.0f,
        980.0f,  0.48f, 0.42f, 18.0f,
        360.0f,  0.52f, 0.36f, 32.0f,
        0.55f, 1.35f, 0.62f
    },
    /* ST_KE (ke.wav): unpitched, dry flat-palm leather slap with Bayan cavity formant below 1.2 kHz. */
    [ST_KE] = {
        3,
        {0.720f, 1.180f, 2.350f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f},
        {0.520f, 0.440f, 0.140f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f},
        {0.009f, 0.008f, 0.007f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f},
        30.0f, 4.0f, 0.0f,
        850.0f,  0.40f, 1.40f, 9.0f,
        240.0f,  0.48f, 1.35f, 11.0f,
        0.18f, 1.00f, 0.64f
    },
    /* ST_KAT (ke_3.wav): dry, unpitched low-mid damped palm thud — energy focused below 900 Hz, zero snare buzz. */
    [ST_KAT] = {
        3,
        {0.730f, 1.660f, 2.940f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f},
        {0.680f, 0.340f, 0.110f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f},
        {0.013f, 0.010f, 0.011f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f},
        28.0f, 4.5f, 0.0f,
        520.0f,  0.55f, 1.05f, 9.5f,
        190.0f,  0.55f, 1.25f, 13.5f,
        0.18f, 1.00f, 0.66f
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
            float d = v->dec[m];
            v->cr[m] = d * fm_cosf(w);
            v->ci[m] = d * fm_sinf(w);
        }
    }
}

/* Remove decayed modes from the active loop so sustaining voices shrink to 1-2 resonators */
static void compact_modes(tb_voice_t *v)
{
    uint8_t m = 0;
    while (m < v->nmodes) {
        float e = v->re[m] * v->re[m] + v->im[m] * v->im[m];
        if (e < 4e-8f) {
            uint8_t last = (uint8_t)(v->nmodes - 1u);
            if (m < last) {
                v->re[m] = v->re[last];
                v->im[m] = v->im[last];
                v->cr[m] = v->cr[last];
                v->ci[m] = v->ci[last];
                v->dec[m] = v->dec[last];
                v->ratio[m] = v->ratio[last];
            }
            v->nmodes = last;
        } else {
            m++;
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
            base *= cents_ratio(rng_bi(&t->rng) * 18.0f);
        else
            base *= cents_ratio(rng_bi(&t->rng) * 0.4f);
    } else {
        base = 92.0f * cents_ratio(rng_bi(&t->rng) * (closed(s) ? 20.0f : 10.0f));
    }

    bright = 0.48f + 0.62f * vel;
    decay_jit = 0.94f + 0.12f * rng_uni(&t->rng);

    v->on = 1;
    v->stroke = (uint8_t)s;
    v->drum = (uint8_t)drum;
    v->nmodes = sp->nmodes;
    v->ctl_cnt = 0;
    v->base_hz = base;

    for (m = 0; m < sp->nmodes; m++) {
        float tilt = (sp->ratio[m] <= 2.1f) ? 1.0f : fm_powf(bright, 0.45f);
        float tau = sp->tau[m] * decay_jit * (0.88f + 0.16f * vel);
        float ph = (m == 0) ? 0.0f : (rng_bi(&t->rng) * 0.45f);
        float a = sp->amp[m] * tilt * (0.94f + 0.12f * rng_uni(&t->rng));
        v->ratio[m] = sp->ratio[m];
        v->re[m] = a * fm_sinf(ph);
        v->im[m] = a * fm_cosf(ph);
        v->dec[m] = fm_expf(-INV_SR / fm_maxf(tau, 0.002f));
    }

    v->drop = cents_ratio(sp->drop_cents * (0.70f + 0.40f * vel)) - 1.0f;
    v->drop_k = fm_expf(-(float)CTL_STRIDE * INV_SR / (sp->drop_ms * 0.001f));
    if (sp->rise_ms > 0.0f) {
        /* Difference of two exponentials: starts at ~base, rises smoothly to peak, then glides down */
        v->rise = v->drop * 0.85f;
        v->rise_k = fm_expf(-(float)CTL_STRIDE * INV_SR / (sp->rise_ms * 0.001f));
    } else {
        v->rise = 0.0f;
        v->rise_k = 0.0f;
    }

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

    set_voice_pitch(v, v->meend + (v->drop - v->rise));

    /* Dual-band skin/finger transient exciter */
    v->exc1_amp = sp->exc1_amp * (0.50f + 0.60f * vel);
    v->exc1_dec = fm_expf(-INV_SR / (sp->exc1_ms * 0.001f));
    v->exc1_f.ic1 = v->exc1_f.ic2 = 0.0f;
    v->exc1_c = svf_coef(sp->exc1_hz * (0.75f + 0.32f * vel), sp->exc1_q);

    v->exc2_amp = sp->exc2_amp * (0.55f + 0.55f * vel);
    v->exc2_dec = fm_expf(-INV_SR / (sp->exc2_ms * 0.001f));
    v->exc2_f.ic1 = v->exc2_f.ic2 = 0.0f;
    v->exc2_c = svf_coef(sp->exc2_hz * (0.80f + 0.28f * vel), sp->exc2_q);

    v->drive = sp->drive;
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
            float x = 0.0f;
            uint8_t m, nm;
            if (!v->on)
                continue;

            /* Control-rate maintenance every 32 samples: drop dead modes + update pitch glide/arch */
            if (++v->ctl_cnt >= CTL_STRIDE) {
                int moved = 0;
                v->ctl_cnt = 0;
                compact_modes(v);
                if (v->drop > 1e-4f || v->rise > 1e-4f) {
                    v->drop *= v->drop_k;
                    if (v->drop <= 1e-4f) v->drop = 0.0f;
                    v->rise *= v->rise_k;
                    if (v->rise <= 1e-4f) v->rise = 0.0f;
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
                    set_voice_pitch(v, v->meend + (v->drop - v->rise));
                if ((v->nmodes == 0 && v->exc1_amp <= 1e-4f && v->exc2_amp <= 1e-4f) || v->gain < 1e-4f) {
                    v->on = 0;
                    continue;
                }
            }

            /* Decay-baked 2-pole complex resonators: 4 muls + 3 adds per live mode, branchless */
            nm = v->nmodes;
            for (m = 0; m < nm; m++) {
                float re = v->re[m], im = v->im[m];
                float nr = v->cr[m] * re - v->ci[m] * im;
                v->im[m] = v->ci[m] * re + v->cr[m] * im;
                v->re[m] = nr;
                x += nr;
            }

            /* Dual-band skin / finger transient burst (zero work once decayed) */
            if (v->exc1_amp > 1e-4f || v->exc2_amp > 1e-4f) {
                float nz = rng_bi(&t->rng);
                if (v->exc1_amp > 1e-4f) {
                    float bp = 0.0f;
                    svf_run(&v->exc1_f, &v->exc1_c, nz, 0, &bp, 0);
                    x += bp * v->exc1_amp;
                    v->exc1_amp *= v->exc1_dec;
                }
                if (v->exc2_amp > 1e-4f) {
                    float bp = 0.0f;
                    svf_run(&v->exc2_f, &v->exc2_c, nz, 0, &bp, 0);
                    x += bp * v->exc2_amp;
                    v->exc2_amp *= v->exc2_dec;
                }
            }

            if (v->atk < 1.0f) {
                v->atk += v->atk_inc;
                if (v->atk > 1.0f) v->atk = 1.0f;
                x *= v->atk;
            }

            /* Per-stroke warm membrane nonlinearity (gives Ghe its acoustic copper-kettle growl) */
            if (v->drive > 1.05f)
                x = fast_tanh(x * v->drive) / v->drive * 1.15f;

            x *= v->gain;
            if (v->fade < 1.0f)
                v->gain *= v->fade;
            v->age++;

            if (v->drum)
                bl += x;
            else
                dl += x;
        }

        if (bl != 0.0f) bl = fast_tanh(bl * bg);
        l[k] += (dl * gd_l + bl * gb_l) * lv;
        r[k] += (dl * gd_r + bl * gb_r) * lv;
        if (send)
            send[k] += (dl + bl) * lv * p->send;
        t->clock++;
    }

    t->drum[0] *= fm_expf(-(float)n * INV_SR * 5.0f);
    t->drum[1] *= fm_expf(-(float)n * INV_SR * 3.0f);
}
