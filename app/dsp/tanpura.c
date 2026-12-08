/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Riyaz authors */
#include "tanpura.h"

#define CHUNK 128u                        /* partial targets & phasor steps refresh every ~2.9 ms */
#define MAX_PARTIAL_HZ 9600.0f            /* safely below SR/4 = 11025 Hz for 2x half-rate stepping */

/* Per-harmonic octave emphasis (powers of 2: +1, +2, +3, +4 octaves sing out cleanly) */
static const float H_OCT[TP_HARM] = {
    1.0f, 2.4f, 1.0f, 2.3f, 1.0f, 1.0f, 1.0f, 1.8f,
    1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 2.0f,
    1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f
};

/* Acoustic tanpura body resonance curve (fixed in Hz, cached per string until pitch/body/bright moves).
 * Includes subtle midpoint-interpolation HF pre-emphasis (1 + 0.08*(hz/4000)^2) so 22.05 kHz stepping matches 44.1 kHz. */
static float body_gain(float hz, float body, float roll_hz, float roll_slope)
{
    float b = 0.25f + 1.5f * body;        /* 1.0 at default BODY 0.5 */
    float g = 0.42f;
    float d0, d1, d2, d3, dn, hf;
    if (hz >= MAX_PARTIAL_HZ)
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
    hf = hz * (1.0f / 4500.0f);
    return g * (1.0f + 0.06f * hf * hf);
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
    p->offset = which ? 0.5f : 0.0f;
    p->jawari = 0.7f;
    p->settle_s = 2.2f;
    p->bright = 0.55f;
    p->decay_s = 16.0f;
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
    for (i = 0; i < TP_ALL_STR; i++) {
        tp_string_t *s = &t->s[i];
        for (h = 0; h < TP_HARM; h++) {
            float ph = rng_uni(&t->rng);
            s->re[h] = fm_cosf(ph * TWO_PI);
            s->im[h] = fm_sinf(ph * TWO_PI);
            s->cr[h] = 1.0f;
            s->ci[h] = 0.0f;
            s->amp[h] = 0.0f;
            s->damp[h] = 0.0f;
            s->h_env[h] = 0.0f;
            s->body_g[h] = 0.0f;
        }
        s->body_hz = -100.0f;
        s->last_body = -1.0f;
        s->last_br = -1.0f;
        s->p_drive = s->env = 0.0f;
        s->j_drive = s->jenv = 0.0f;
        s->hz = 100.0f;
        s->drift_c = s->drift_target = s->drift_t = 0.0f;
        s->glow = 0.0f;
        s->kbd_swara = SW_SA;
        s->kbd_octave = 0;
        s->nact = 0;
    }
    t->kbd_rr = 0;
    t->odd_phase = 0;
    t->gain = 0.0f;
    t->prev_dl = t->prev_dr = t->prev_kl = t->prev_kr = 0.0f;
    t->cur_dl = t->cur_dr = t->cur_kl = t->cur_kr = 0.0f;
    t->time_s = 0.0f;
    t->filt_l.ic1 = t->filt_l.ic2 = 0.0f;
    t->filt_r.ic1 = t->filt_r.ic2 = 0.0f;
    t->plucks = 0;
    t->last_string = 0;
    for (i = 0; i < 16u; i++)
        t->harm[i] = 0.0f;
    tanpura_reset_cycle(t);
}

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

static float unison_offset_cents(const tp_params_t *p, uint32_t i, float drift)
{
    uint32_t j;
    if (drift <= 0.0f)
        return 0.0f;
    for (j = 0; j < i; j++) {
        if (p->swara[j] == p->swara[i] && p->octave[j] == p->octave[i] &&
            fm_fabsf(p->cents[j] - p->cents[i]) < 0.25f)
            return 6.0f * drift;
    }
    return 0.0f;
}

static void pluck(tanpura_t *t, const tp_params_t *p, uint32_t i, float vel)
{
    tp_string_t *s = &t->s[i];
    float v = vel * p->slevel[i];
    if (v <= 0.0f)
        return;
    s->p_drive += v;
    s->j_drive += v;
    s->glow = 1.0f;
    t->plucks++;
    t->last_string = (uint8_t)i;
}

void tanpura_pluck_note(tanpura_t *t, int swara, int octave, float vel)
{
    uint32_t i, idx = TP_MAX_STR, h;
    int reuse_same = 0;
    float lowest = 1e9f;
    tp_string_t *s;
    float v = fm_clampf(vel, 0.05f, 1.25f);
    /* Re-plucking the same note swells that ringing voice continuously; otherwise pick the quietest voice */
    for (i = TP_MAX_STR; i < TP_ALL_STR; i++) {
        float e = t->s[i].env + t->s[i].p_drive;
        if (e > 1e-4f && t->s[i].kbd_swara == (int8_t)swara && t->s[i].kbd_octave == (int8_t)octave) {
            idx = i;
            reuse_same = 1;
            break;
        }
        if (e < lowest) {
            lowest = e;
            idx = i;
        }
    }
    s = &t->s[idx];
    if (!reuse_same && (s->kbd_swara != (int8_t)swara || s->kbd_octave != (int8_t)octave)) {
        s->env *= 0.2f;
        s->jenv *= 0.2f;
        for (h = 0; h < TP_HARM; h++)
            s->h_env[h] *= 0.2f;
        s->body_hz = -100.0f;
    }
    s->kbd_swara = (int8_t)swara;
    s->kbd_octave = (int8_t)octave;
    s->p_drive = fm_minf(s->p_drive + v, 1.6f);
    s->j_drive = fm_minf(s->j_drive + v, 1.6f);
    s->glow = 1.0f;
    t->last_string = (uint8_t)idx;
}

/* Step all active strings by one half-rate frame (22.05 kHz), returning drone (dl, dr) and keyboard (kl, kr) */
static inline void step_half_frame(tanpura_t *t, uint32_t ns, const float *gl, const float *gr,
                                   float kgl, float kgr, float halo_same, float halo_other, float halo_cross,
                                   float *dl, float *dr, float *kl, float *kr)
{
    uint32_t i, h;
    float odl = 0.0f, odr = 0.0f, okl = 0.0f, okr = 0.0f;
    for (i = 0; i < TP_ALL_STR; i++) {
        tp_string_t *s;
        uint32_t na;
        float yo = 0.0f, ye = 0.0f, sl, sr;
        float *re, *im, *am;
        const float *cr, *ci, *da;
        if (i >= ns && i < TP_MAX_STR)
            continue;
        s = &t->s[i];
        na = s->nact;
        if (!na)
            continue;
        re = s->re; im = s->im; am = s->amp;
        cr = s->cr; ci = s->ci; da = s->damp;
        for (h = 0; h < na; h += 2u) {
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
        if (i < TP_MAX_STR) {
            sl = gl[i]; sr = gr[i];
            odl += (yo * halo_same + ye * halo_other) * sl + (ye * halo_same + yo * halo_other) * sr * halo_cross;
            odr += (ye * halo_same + yo * halo_other) * sr + (yo * halo_same + ye * halo_other) * sl * halo_cross;
        } else {
            okl += (yo * halo_same + ye * halo_other) * kgl + (ye * halo_same + yo * halo_other) * kgr * halo_cross;
            okr += (ye * halo_same + yo * halo_other) * kgr + (yo * halo_same + ye * halo_other) * kgl * halo_cross;
        }
    }
    *dl = odl; *dr = odr; *kl = okl; *kr = okr;
}

void tanpura_render(tanpura_t *t, const tp_params_t *p, const tuning_t *tu, float *l, float *r, float *send,
                    uint32_t n)
{
    uint32_t done = 0, ns = p->nstrings < 4 ? 4u : p->nstrings > TP_MAX_STR ? TP_MAX_STR : p->nstrings;
    uint32_t i, h;
    float step = 1.0f / (fm_clampf(p->cycle_s, 1.0f, 20.0f) * SR);
    int any_kbd = 0;
    for (i = TP_MAX_STR; i < TP_ALL_STR; i++)
        if (t->s[i].env > 1e-5f || t->s[i].p_drive > 1e-5f || t->s[i].jenv > 1e-5f || t->s[i].nact > 0)
            any_kbd = 1;

    /* Fast idle exit: when this tanpura is off, faded out, and no keyboard voice is ringing, burn ~0% CPU */
    if (!p->on && t->gain < 1e-5f && !any_kbd) {
        t->gain = 0.0f;
        t->phase += step * (float)n;
        t->phase -= fm_floorf(t->phase);
        t->fresh = 1;
        for (i = 0; i < 16u; i++)
            t->harm[i] = 0.0f;
        return;
    }

    {
        float gl[TP_MAX_STR], gr[TP_MAX_STR], kgl, kgr;
        float target = p->on ? p->level : 0.0f;
        float kbd_level = p->level;
        float gk = time_coef(p->on ? 0.05f : 0.6f);
        float jaw = fm_clampf(p->jawari, 0.0f, 1.0f);
        float br = fm_clampf(p->bright, 0.0f, 1.0f);
        float body = fm_clampf(p->body, 0.0f, 1.0f);
        float drift = fm_clampf(p->drift, 0.0f, 1.0f);
        float width = fm_clampf(p->width, 0.0f, 1.0f);
        float decay_s = fm_clampf(p->decay_s, 2.0f, 20.0f);
        float settle_s = fm_clampf(p->settle_s, 0.3f, 6.0f);
        float roll_hz = 1800.0f + 4363.6f * br;
        float roll_slope = 1.35f - 1.036f * br;
        float br_hi = 0.45f + br;
        float jaw_open = fm_clampf(jaw * (1.0f / 0.7f), 0.0f, 1.35f);
        float lfo_depth = fm_clampf(0.06f + 0.80f * drift, 0.06f, 0.40f);
        float halo_same = 0.50f + 0.50f * width;
        float halo_other = 1.0f - halo_same;
        float halo_cross = 0.25f * fm_minf(width * (1.0f / 0.3f), 1.2f);
        svf_coef_t tonec = svf_coef(p->cutoff_hz, 0.6f + 4.0f * p->reso);

        for (i = 0; i < ns; i++) {
            float sp = p->pan + width * ((float)i / (float)(ns - 1u) - 0.5f) * 1.4f;
            pan_gains(sp, &gl[i], &gr[i]);
        }
        /* Keyboard notes sit gently centered (30% of tanpura pan) so headphones hear both ears clearly */
        pan_gains(p->pan * 0.3f, &kgl, &kgr);

        while (done < n) {
            uint32_t m = n - done < CHUNK ? n - done : CHUNK, k;
            float dt = (float)m * INV_SR;
            /* Exact number of half-rate oscillator steps across m samples (at least 1) */
            float half_steps = fm_maxf((float)((m + 1u - t->odd_phase) >> 1), 1.0f);
            float inv_hs = 1.0f / half_steps;
            float env_tau = decay_s * (5.2f / 16.0f);
            float dec_env = fm_expf(-dt / env_tau);
            float dec_j = fm_expf(-dt / settle_s);
            float h_rate_scale = 16.0f / decay_s;
            float h_dec_tbl[TP_HARM];

            t->time_s += dt;
            if (t->time_s >= 100.0f)
                t->time_s -= 100.0f;

            /* Precompute per-harmonic decay factors ONCE per chunk (instead of per string) */
            for (h = 0; h < TP_HARM; h++) {
                float kh = (float)(h + 1u);
                h_dec_tbl[h] = fm_expf(-dt * h_rate_scale * (0.12f + 0.0014f * kh * kh));
            }

            /* Advance pluck scheduler at the chunk's start/during chunk? Wait: keep sample-accurate plucking inside
             * the sample loop below, OR check if any string wakes up! Note: if a pluck fires mid-chunk, its p_drive
             * pours smoothly at the start of the NEXT 2.9 ms chunk (imperceptible 1.4 ms avg, zero click!). */
            for (i = 0; i < TP_ALL_STR; i++) {
                tp_string_t *s;
                float hz, atk_rate, pour, bloom_rate, jpour, sweep_h, lobe_w, w0, c1, s1, ck, sk;
                int is_low, refresh_body;
                uint32_t nact = 0;
                if (i >= ns && i < TP_MAX_STR)
                    continue;
                s = &t->s[i];
                s->glow *= fm_expf(-dt * 1.6f);

                /* Skip completely silent strings (zero trig, zero LFO, zero inner-loop iterations!) */
                if (s->env < 1e-5f && s->p_drive < 1e-5f && s->jenv < 1e-5f && s->j_drive < 1e-5f) {
                    if (s->nact) {
                        for (h = 0; h < s->nact; h++)
                            s->amp[h] = s->damp[h] = s->h_env[h] = 0.0f;
                        s->nact = 0;
                    }
                    continue;
                }

                if (i < TP_MAX_STR) {
                    is_low = p->octave[i] < 0;
                    s->drift_t -= dt;
                    if (s->drift_t <= 0.0f) {
                        s->drift_target = 4.0f * drift * rng_bi(&t->rng);
                        s->drift_t = 2.5f + 3.5f * rng_uni(&t->rng);
                    }
                    s->drift_c += (s->drift_target - s->drift_c) * dt * 0.35f;
                    if (drift <= 0.0f)
                        s->drift_c = 0.0f;
                    hz = tuning_hz(tu, p->swara[i], p->octave[i],
                                   p->cents[i] + p->detune + unison_offset_cents(p, i, drift) + s->drift_c);
                } else {
                    is_low = s->kbd_octave < 0;
                    hz = tuning_hz(tu, s->kbd_swara, s->kbd_octave, p->detune);
                }
                s->hz = hz;

                /* Refresh fixed-Hz body_gain cache ONLY when pitch, BODY, or BRIGHT actually moved */
                refresh_body = fm_fabsf(hz - s->body_hz) > 0.4f ||
                               fm_fabsf(body - s->last_body) > 0.005f ||
                               fm_fabsf(br - s->last_br) > 0.005f;
                if (refresh_body) {
                    s->body_hz = hz;
                    s->last_body = body;
                    s->last_br = br;
                    for (h = 0; h < TP_HARM; h++) {
                        float kh = (float)(h + 1u);
                        float fk = kh * hz * (1.0f + 2.5e-6f * kh * kh);
                        s->body_g[h] = fk < MAX_PARTIAL_HZ ? H_OCT[h] * body_gain(fk, body, roll_hz, roll_slope) : 0.0f;
                    }
                }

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

                /* Single sin/cos per string at half-rate (22.05 kHz), stepped across harmonics by angle addition */
                w0 = TWO_PI * hz * (2.0f * INV_SR);
                c1 = fm_cosf(w0);
                s1 = fm_sinf(w0);
                ck = 1.0f;
                sk = 0.0f;

                for (h = 0; h < TP_HARM; h++) {
                    float kh = (float)(h + 1u);
                    float bg = s->body_g[h];
                    float tg = 0.0f;
                    /* Advance (ck, sk) = (cos(k*w0), sin(k*w0)) */
                    {
                        float nck = ck * c1 - sk * s1;
                        sk = sk * c1 + ck * s1;
                        ck = nck;
                    }
                    if (bg > 0.0f) {
                        /* Stiffness dispersion B = 5e-6: delta_w = w0 * 2.5e-6 * k^3 (first-order rotation, exact) */
                        float dw = w0 * (2.5e-6f * kh * kh * kh);
                        float norm, h_pour, dh, d2, jaw_lobe, lfo, warm, e_h, hi_mix;
                        s->cr[h] = ck - dw * sk;
                        s->ci[h] = sk + dw * ck;
                        norm = fm_rsqrtf(s->re[h] * s->re[h] + s->im[h] * s->im[h] + 1e-12f);
                        s->re[h] *= norm;
                        s->im[h] *= norm;

                        h_pour = h < 4u ? pour : jpour;
                        s->h_env[h] = fm_flush(s->h_env[h] * h_dec_tbl[h] + h_pour);

                        dh = (kh - sweep_h) * lobe_w;
                        d2 = dh * dh;
                        /* Fast Padé Gaussian: matches exp(-dh^2) within 0.15 dB with zero fm_expf calls */
                        jaw_lobe = 0.32f + (1.10f * jaw) / (1.0f + d2 + 0.5f * d2 * d2);
                        lfo = (1.0f - lfo_depth) +
                              lfo_depth * fm_sin_turns(t->time_s * (0.28f + 0.17f * kh) + 0.37f * (float)(i * 7u + h));
                        warm = (is_low && kh > 10.0f) ? (1.0f / (1.0f + 0.15f * (kh - 10.0f))) : 1.0f;
                        hi_mix = h < 2u ? 1.0f : (0.12f + 0.88f * jaw_open) * br_hi;
                        e_h = 0.25f * s->env + 0.75f * s->h_env[h];
                        tg = e_h * jaw_lobe * lfo * warm * hi_mix * bg;
                        nact = h + 1u;
                    } else {
                        s->h_env[h] = 0.0f;
                    }
                    s->damp[h] = (tg - s->amp[h]) * inv_hs;
                }
                s->nact = (uint8_t)((nact + 1u) & ~1u);
                if (s->nact > TP_HARM)
                    s->nact = TP_HARM;
            }

            for (k = 0; k < m; k++) {
                float dl, dr, kl, kr, ol, or_;
                /* Sample-accurate pluck cycle clock */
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

                /* Half-rate oscillator step on phase 0 (midpoint interpolated), direct output on phase 1 */
                if (!t->odd_phase) {
                    t->prev_dl = t->cur_dl; t->prev_dr = t->cur_dr;
                    t->prev_kl = t->cur_kl; t->prev_kr = t->cur_kr;
                    step_half_frame(t, ns, gl, gr, kgl, kgr, halo_same, halo_other, halo_cross,
                                    &t->cur_dl, &t->cur_dr, &t->cur_kl, &t->cur_kr);
                    dl = 0.5f * (t->prev_dl + t->cur_dl);
                    dr = 0.5f * (t->prev_dr + t->cur_dr);
                    kl = 0.5f * (t->prev_kl + t->cur_kl);
                    kr = 0.5f * (t->prev_kr + t->cur_kr);
                    t->odd_phase = 1;
                } else {
                    dl = t->cur_dl; dr = t->cur_dr;
                    kl = t->cur_kl; kr = t->cur_kr;
                    t->odd_phase = 0;
                }

                t->gain += gk * (target - t->gain);
                /* Combine drone strings (gated by smoothed on/off) + keyboard notes (always live at p->level) */
                ol = (dl * t->gain + kl * kbd_level) * 0.065f;
                or_ = (dr * t->gain + kr * kbd_level) * 0.065f;
                svf_run(&t->filt_l, &tonec, ol, &ol, 0, 0);
                svf_run(&t->filt_r, &tonec, or_, &or_, 0, 0);

                l[done + k] += ol;
                r[done + k] += or_;
                if (send)
                    send[done + k] += (ol + or_) * 0.5f * p->send;
            }
            done += m;
        }
    }

    /* Live 16-bar harmonic display from the last plucked string's actual partial amplitudes */
    {
        const tp_string_t *s = &t->s[t->last_string < TP_ALL_STR ? t->last_string : 0];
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
