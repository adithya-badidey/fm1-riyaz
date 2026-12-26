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

/* Per-stroke modal recipe calibrated to real tabla stroke spectrograms:
 * up to 10 circular-membrane modes (ratio, amplitude, decay tau in s) + impact pitch arch
 * + 3-band formant skin/palm exciter + optional palm-mute gate + membrane drive. */
typedef struct {
    uint8_t nmodes;
    float ratio[TB_MODES];
    float amp[TB_MODES];
    float tau[TB_MODES];
    float drop_cents, drop_ms, rise_ms;   /* rise_ms > 0 => arch (rises then falls); 0 => immediate drop */
    float exc_hz[TB_EXCS], exc_q[TB_EXCS], exc_amp[TB_EXCS], exc_ms[TB_EXCS];
    float atk_ms;
    float gate_ms;                        /* > 0: palm-mute cutoff time in ms */
    float drive;                          /* membrane saturation drive (>1.0 adds warm growl) */
    float gain;
} stroke_spec_t;

#ifdef TABLA_FIT_HOOK
static stroke_spec_t SPEC[NSTROKES] = {
#else
static const stroke_spec_t SPEC[NSTROKES] = {
#endif
    [ST_NA] = {
        9,
        {1.1368f, 1.3751f, 1.9960f, 3.0000f, 4.0658f, 5.1713f, 6.4678f, 7.2908f, 11.2162f, 0.0000f},
        {0.1228f, 0.0514f, 0.0467f, 0.8809f, 0.2295f, 0.3145f, 0.0142f, 0.1221f, 0.0196f, 0.0000f},
        {0.0133f, 0.0132f, 0.1622f, 0.0576f, 0.0497f, 0.0226f, 0.0142f, 0.0120f, 0.0213f, 0.0100f},
        1.11f, 3.61f, 0.00f,
        {1789.8f, 1250.2f, 3194.5f}, {0.888f, 3.500f, 0.301f}, {1.4883f, 0.3692f, 0.1423f}, {3.75f, 14.27f, 3.50f},
        0.120f, 0.00f, 1.000f, 0.620f
    },
    [ST_TIN] = {
        10,
        {1.1142f, 1.9745f, 2.0663f, 2.9920f, 4.0267f, 5.1598f, 6.0956f, 7.3472f, 7.8963f, 9.3615f},
        {0.8800f, 0.1251f, 0.0674f, 1.1135f, 0.6009f, 0.5772f, 0.0896f, 0.0488f, 0.0438f, 0.0526f},
        {0.1748f, 0.3108f, 0.0140f, 0.0527f, 0.0493f, 0.0205f, 0.0282f, 0.0239f, 0.0181f, 0.0147f},
        50.20f, 3.30f, 0.00f,
        {1414.2f, 720.2f, 3046.6f}, {1.970f, 0.510f, 3.498f}, {0.7192f, 0.0581f, 0.6476f}, {15.13f, 11.23f, 3.25f},
        0.140f, 0.00f, 1.000f, 0.580f
    },
    [ST_TUN] = {
        9,
        {0.2106f, 1.1156f, 1.1180f, 1.3664f, 1.9843f, 3.0332f, 6.4267f, 7.4569f, 7.9985f, 0.0000f},
        {0.2283f, 0.1443f, 0.8139f, 0.2644f, 0.0401f, 0.0456f, 0.1189f, 0.0140f, 0.0210f, 0.0000f},
        {0.0161f, 0.5083f, 0.3708f, 0.0069f, 0.2331f, 0.0659f, 0.0124f, 0.0170f, 0.0132f, 0.0100f},
        4.60f, 19.30f, 0.00f,
        {1140.4f, 606.6f, 1252.7f}, {1.289f, 0.613f, 3.500f}, {0.6991f, 0.3432f, 1.1873f}, {5.59f, 9.69f, 6.23f},
        0.140f, 0.00f, 1.000f, 0.680f
    },
    [ST_TE] = {
        10,
        {0.2312f, 0.7838f, 0.8110f, 1.1488f, 1.3803f, 1.9276f, 2.4445f, 5.6202f, 6.3960f, 7.0412f},
        {0.4285f, 0.7385f, 0.5221f, 0.3241f, 0.3135f, 0.2470f, 0.1468f, 0.0395f, 0.1110f, 0.0161f},
        {0.0228f, 0.0148f, 0.0172f, 0.0145f, 0.0133f, 0.0136f, 0.0193f, 0.0161f, 0.0149f, 0.0198f},
        35.21f, 4.37f, 0.00f,
        {1172.2f, 593.0f, 1409.4f}, {0.980f, 1.269f, 0.450f}, {1.2267f, 0.7735f, 0.9600f}, {9.68f, 17.91f, 5.51f},
        0.180f, 0.00f, 1.000f, 0.540f
    },
    [ST_RE] = {
        10,
        {0.2060f, 0.6706f, 1.3725f, 1.8442f, 3.0995f, 3.4895f, 5.8234f, 7.6268f, 7.8121f, 8.5390f},
        {0.5864f, 0.6410f, 0.1302f, 0.1727f, 0.0923f, 0.1740f, 0.0213f, 0.1438f, 0.0088f, 0.0120f},
        {0.0294f, 0.0124f, 0.0114f, 0.0053f, 0.0083f, 0.0032f, 0.0177f, 0.0076f, 0.0237f, 0.0125f},
        3.49f, 11.50f, 0.00f,
        {3102.7f, 1348.9f, 261.6f}, {0.835f, 0.762f, 0.389f}, {2.5000f, 0.2768f, 0.5357f}, {8.37f, 15.12f, 21.57f},
        0.160f, 0.00f, 1.000f, 0.520f
    },
    [ST_TAS] = {
        10,
        {1.0172f, 1.3257f, 2.0016f, 2.0129f, 2.3664f, 3.0141f, 4.0601f, 5.1794f, 5.6112f, 6.0503f},
        {0.0491f, 0.3841f, 0.6566f, 0.2338f, 0.2134f, 0.4850f, 0.3630f, 0.3132f, 0.3368f, 0.0715f},
        {0.0792f, 0.0202f, 0.2214f, 0.0432f, 0.0100f, 0.0526f, 0.0386f, 0.0185f, 0.0076f, 0.0379f},
        113.87f, 5.02f, 0.00f,
        {880.8f, 1198.0f, 914.8f}, {0.589f, 2.760f, 1.466f}, {2.5000f, 0.4311f, 0.3907f}, {6.06f, 18.67f, 12.59f},
        0.120f, 0.00f, 1.000f, 0.580f
    },
    [ST_GE] = {
        10,
        {1.0000f, 1.0213f, 3.4369f, 4.3961f, 4.4905f, 6.9978f, 7.7334f, 8.8361f, 10.0285f, 10.9311f},
        {0.9771f, 0.2628f, 0.0848f, 0.0119f, 0.0525f, 0.0517f, 0.0532f, 0.0546f, 0.0143f, 0.0279f},
        {0.3045f, 0.1156f, 0.0582f, 0.0332f, 0.0405f, 0.0229f, 0.0228f, 0.0171f, 0.0222f, 0.0244f},
        484.39f, 106.23f, 8.50f,
        {453.1f, 287.8f, 1923.3f}, {1.195f, 3.447f, 0.300f}, {0.5768f, 0.3872f, 0.0369f}, {10.97f, 17.72f, 8.60f},
        0.550f, 0.00f, 1.000f, 0.660f
    },
    [ST_GHE] = {
        10,
        {1.0000f, 1.8164f, 2.9981f, 3.8150f, 4.9857f, 5.8306f, 7.0000f, 9.1654f, 10.0210f, 10.4030f},
        {0.9694f, 0.0727f, 0.2829f, 0.1074f, 0.2244f, 0.1261f, 0.0412f, 0.0535f, 0.1895f, 0.0380f},
        {0.3796f, 0.3485f, 0.2002f, 0.1743f, 0.1255f, 0.1042f, 0.1066f, 0.0151f, 0.0129f, 0.0704f},
        183.85f, 12.07f, 9.69f,
        {832.8f, 417.1f, 1574.4f}, {0.300f, 1.603f, 0.876f}, {0.0293f, 0.1496f, 0.1936f}, {7.05f, 17.94f, 71.29f},
        0.550f, 0.00f, 1.608f, 0.620f
    },
    [ST_KE] = {
        8,
        {0.5701f, 1.1735f, 2.4526f, 3.5597f, 4.8736f, 6.6598f, 7.9949f, 10.6168f, 0.0000f, 0.0000f},
        {0.3755f, 0.7870f, 0.0975f, 0.0417f, 0.1184f, 0.0478f, 0.0846f, 0.0624f, 0.0000f, 0.0000f},
        {0.0137f, 0.0104f, 0.0115f, 0.0283f, 0.0140f, 0.0113f, 0.0119f, 0.0088f, 0.0100f, 0.0100f},
        1.73f, 7.90f, 0.00f,
        {2090.0f, 454.3f, 131.5f}, {1.064f, 2.061f, 0.300f}, {0.2629f, 0.6798f, 1.8495f}, {8.80f, 12.72f, 12.91f},
        0.180f, 40.53f, 1.000f, 0.640f
    },
    [ST_KAT] = {
        10,
        {0.6314f, 1.7174f, 2.9400f, 3.0789f, 4.0122f, 5.2322f, 5.3596f, 8.3879f, 9.2979f, 9.4016f},
        {0.9743f, 0.4060f, 0.1297f, 0.0098f, 0.2018f, 0.0226f, 0.0848f, 0.0394f, 0.0131f, 0.0182f},
        {0.0165f, 0.0139f, 0.0140f, 0.0398f, 0.0140f, 0.0147f, 0.0109f, 0.0206f, 0.0194f, 0.0118f},
        98.96f, 15.10f, 0.00f,
        {582.8f, 274.8f, 1737.0f}, {2.813f, 1.144f, 0.905f}, {0.3825f, 0.1090f, 0.0000f}, {9.17f, 4.21f, 6.01f},
        0.180f, 72.17f, 1.000f, 0.660f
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
    uint8_t m, e;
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
    v->nmodes = sp->nmodes > TB_MODES ? TB_MODES : sp->nmodes;
    v->ctl_cnt = 0;
    v->base_hz = base;

    for (m = 0; m < v->nmodes; m++) {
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
    v->drop_k = fm_expf(-(float)CTL_STRIDE * INV_SR / fm_maxf(sp->drop_ms * 0.001f, 0.001f));
    if (sp->rise_ms > 0.0f) {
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

    /* 3-band formant skin/finger/palm transient exciter */
    for (e = 0; e < TB_EXCS; e++) {
        v->exc_amp[e] = sp->exc_amp[e] * (0.52f + 0.58f * vel);
        v->exc_dec[e] = fm_expf(-INV_SR / fm_maxf(sp->exc_ms[e] * 0.001f, 0.001f));
        v->exc_f[e].ic1 = v->exc_f[e].ic2 = 0.0f;
        v->exc_c[e] = svf_coef(sp->exc_hz[e] * (0.78f + 0.28f * vel), fm_maxf(sp->exc_q[e], 0.25f));
    }

    v->drive = sp->drive;
    v->gain = sp->gain * fm_powf(vel, 1.35f);
    v->fade = 1.0f;
    v->atk = 0.0f;
    v->atk_inc = 1.0f / fm_maxf(sp->atk_ms * 0.001f * SR, 1.0f);
    v->age = 0;
    v->gate_frames = sp->gate_ms > 0.0f ? (uint32_t)(sp->gate_ms * 0.001f * SR) : 0u;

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
                if (v->gate_frames && v->age >= v->gate_frames && v->fade > 0.992f)
                    v->fade = 0.992f;
                if ((v->nmodes == 0 && v->exc_amp[0] <= 1e-4f && v->exc_amp[1] <= 1e-4f && v->exc_amp[2] <= 1e-4f)
                    || v->gain < 1e-4f) {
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

            /* 3-band formant skin/finger/palm transient burst (zero work once decayed) */
            if (v->exc_amp[0] > 1e-4f || v->exc_amp[1] > 1e-4f || v->exc_amp[2] > 1e-4f) {
                float nz = rng_bi(&t->rng);
                uint8_t e;
                for (e = 0; e < TB_EXCS; e++) {
                    if (v->exc_amp[e] > 1e-4f) {
                        float bp = 0.0f;
                        svf_run(&v->exc_f[e], &v->exc_c[e], nz, 0, &bp, 0);
                        x += bp * v->exc_amp[e];
                        v->exc_amp[e] *= v->exc_dec[e];
                    }
                }
            }

            if (v->atk < 1.0f) {
                v->atk += v->atk_inc;
                if (v->atk > 1.0f) v->atk = 1.0f;
                x *= v->atk;
            }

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
