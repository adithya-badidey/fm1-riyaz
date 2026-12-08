/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Riyaz authors */
/* Unit tests for the drone DSP (DESIGN.md Section 9): tuning, the pitch of every string and reed against Sa
 * (FR-3, FR-23, FR-27: within 3 cents), and that the instruments stay bounded with no NaN. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "tuning.h"
#include "tanpura.h"
#include "shruti.h"
#include "space.h"

static int fails;
#define CHECK(c, ...) do { if (!(c)) { fails++; printf("FAIL %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

/* the fundamental of x by autocorrelation, with parabolic interpolation; lo..hi Hz */
static double pitch(const float *x, int n, double lo, double hi)
{
    int lmin = (int)(SR / hi), lmax = (int)(SR / lo), lag, best = lmin;
    double bv = -1e30, *ac = calloc((size_t)lmax + 2, sizeof(double));
    for (lag = lmin - 1; lag <= lmax + 1; lag++) {
        double s = 0, e1 = 0, e2 = 0;
        int i;
        for (i = 0; i + lag < n; i++) {
            s += (double)x[i] * x[i + lag];
            e1 += (double)x[i] * x[i];
            e2 += (double)x[i + lag] * x[i + lag];
        }
        ac[lag] = s / sqrt(e1 * e2 + 1e-20);
    }
    /* the first lag that comes within 2 % of the best: avoids octave errors from a strong second harmonic */
    for (lag = lmin; lag <= lmax; lag++)
        if (ac[lag] > bv)
            bv = ac[lag];
    for (lag = lmin; lag <= lmax; lag++)
        if (ac[lag] > bv * 0.98 && ac[lag] >= ac[lag - 1] && ac[lag] >= ac[lag + 1]) {
            best = lag;
            break;
        }
    {
        double a = ac[best - 1], b = ac[best], c = ac[best + 1], d = a - 2 * b + c;
        double off = fabs(d) > 1e-12 ? 0.5 * (a - c) / d : 0.0;
        free(ac);
        return SR / ((double)best + off);
    }
}
static double cents_off(double got, double want) { return 1200.0 * log2(got / want); }

static void test_tuning(void)
{
    tuning_t t = {49, 0.0f, 440.0f, SCHEME_JUST};
    CHECK(fabs(tuning_sa_hz(&t) - 138.591) < 0.01, "Sa C#3 = %f", tuning_sa_hz(&t));
    CHECK(fabs(tuning_hz(&t, SW_PA, 0, 0) / tuning_sa_hz(&t) - 1.5) < 1e-4, "just Pa is 3/2");
    CHECK(fabs(tuning_hz(&t, SW_SA, -1, 0) * 2.0 - tuning_sa_hz(&t)) < 1e-3, "low Sa an octave down");
    t.a4_hz = 415.0f;
    CHECK(fabs(cents_off(tuning_sa_hz(&t), 138.591) + 101.0) < 1.0, "A4 415 is about a semitone down");
    t.a4_hz = 440.0f;
    t.sa_cents = 12.0f;
    CHECK(fabs(cents_off(tuning_sa_hz(&t), 138.591) - 12.0) < 0.05, "Sa +12 cents");
    CHECK(!strcmp(tuning_sa_name(&t), "C#"), "name C#");
}

/* one string alone, ringing; its pitch after the attack */
static void test_tanpura_pitch(void)
{
    static tanpura_t tp;
    static const int sas[] = {44, 49, 56, 68, 73};      /* G#2 .. C#5 */
    static const float jaw[] = {0.0f, 0.7f};
    int si, st, ji, n = (int)SR * 2;
    float *l = malloc(sizeof(float) * (size_t)n), *r = malloc(sizeof(float) * (size_t)n);
    for (si = 0; si < 5; si++)
        for (ji = 0; ji < 2; ji++)
            for (st = 0; st < 4; st++) {
                tuning_t t = {sas[si], 0.0f, 440.0f, SCHEME_JUST};
                tp_params_t p;
                int i;
                double want, got;
                tanpura_defaults(&p, 0);
                p.drift = 0.0f;
                p.humanise = 0.0f;
                p.jawari = jaw[ji];
                p.cycle_s = 20.0f;                     /* one pluck per string in the window */
                p.pause = 0.0f;
                for (i = 0; i < TP_MAX_STR; i++)
                    p.slevel[i] = i == st ? 1.0f : 0.0f;
                /* make this string first in the order, so it is plucked at once */
                p.order[0] = (uint8_t)st;
                p.order[st] = 0;
                tanpura_init(&tp, 1);
                memset(l, 0, sizeof(float) * (size_t)n);
                memset(r, 0, sizeof(float) * (size_t)n);
                for (i = 0; i < n; i += 256)
                    tanpura_render(&tp, &p, &t, l + i, r + i, 0, (uint32_t)(n - i < 256 ? n - i : 256));
                want = tuning_hz(&t, p.swara[st], p.octave[st], 0);
                got = pitch(l + (int)(SR * 0.6), (int)(SR * 0.5), want * 0.7, want * 1.4);
                CHECK(fabs(cents_off(got, want)) < 3.0, "tanpura Sa %d jawari %.1f string %d: %.2f Hz, want %.2f (%.1f c)",
                      sas[si], jaw[ji], st, got, want, cents_off(got, want));
            }
    free(l);
    free(r);
}

static void test_shruti_pitch(void)
{
    static shruti_t sh;
    static const int reeds[] = {0, SW_PA, 12};
    int ri, n = (int)SR * 2, i;
    float *l = malloc(sizeof(float) * (size_t)n), *r = malloc(sizeof(float) * (size_t)n);
    for (ri = 0; ri < 3; ri++) {
        tuning_t t = {49, 0.0f, 440.0f, SCHEME_JUST};
        sh_params_t p;
        double want, got;
        shruti_defaults(&p);
        p.on = 1;
        p.beat = 0.0f;
        p.drift = 0.0f;
        for (i = 0; i < SH_REEDS; i++)
            p.open[i] = i == reeds[ri];
        shruti_init(&sh, 3);
        memset(l, 0, sizeof(float) * (size_t)n);
        memset(r, 0, sizeof(float) * (size_t)n);
        for (i = 0; i < n; i += 256)
            shruti_render(&sh, &p, &t, l + i, r + i, 0, (uint32_t)(n - i < 256 ? n - i : 256));
        want = tuning_hz(&t, shruti_reed_swara(reeds[ri]), shruti_reed_octave(reeds[ri]), 0);
        got = pitch(l + (int)SR, (int)(SR * 0.5), want * 0.7, want * 1.4);
        CHECK(fabs(cents_off(got, want)) < 3.0, "shruti reed %d: %.2f Hz, want %.2f (%.1f c)", reeds[ri], got, want,
              cents_off(got, want));
    }
    free(l);
    free(r);
}

/* everything on, defaults, 20 s: bounded, no NaN, and actually sounding */
static void test_bounded(void)
{
    CHECK(space_mem_floats() == SPACE_MEM_FLOATS, "space memory %u, macro %u", space_mem_floats(), SPACE_MEM_FLOATS);
    static tanpura_t a, b;
    static shruti_t sh;
    static space_t sp;
    float *mem = malloc(sizeof(float) * space_mem_floats());
    tuning_t t = {49, 0.0f, 440.0f, SCHEME_JUST};
    tp_params_t pa, pb;
    sh_params_t ps;
    sp_params_t pp;
    float l[256], r[256], s[256], peak = 0.0f, rms = 0.0f;
    int blocks = (int)(SR * 20 / 256), i, k, nan = 0;
    tanpura_defaults(&pa, 0);
    tanpura_defaults(&pb, 1);
    pb.on = 1;
    shruti_defaults(&ps);
    ps.on = 1;
    space_defaults(&pp);
    tanpura_init(&a, 1);
    tanpura_init(&b, 2);
    shruti_init(&sh, 3);
    space_init(&sp, mem);
    for (i = 0; i < blocks; i++) {
        memset(l, 0, sizeof l);
        memset(r, 0, sizeof r);
        memset(s, 0, sizeof s);
        tanpura_render(&a, &pa, &t, l, r, s, 256);
        tanpura_render(&b, &pb, &t, l, r, s, 256);
        shruti_render(&sh, &ps, &t, l, r, s, 256);
        space_render(&sp, &pp, s, l, r, 256);
        for (k = 0; k < 256; k++) {
            if (l[k] != l[k] || r[k] != r[k])
                nan++;
            if (fabsf(l[k]) > peak) peak = fabsf(l[k]);
            if (fabsf(r[k]) > peak) peak = fabsf(r[k]);
            rms += l[k] * l[k];
        }
    }
    rms = sqrtf(rms / (float)(blocks * 256));
    CHECK(nan == 0, "%d NaN samples", nan);
    CHECK(peak < 1.0f, "peak %.3f (headroom)", peak);
    CHECK(rms > 0.02f, "rms %.4f: too quiet", rms);
    CHECK(a.plucks >= 15 && b.plucks >= 13, "plucks %u %u in 20 s (4 strings, 5 s cycle; the second starts half a cycle late)", a.plucks, b.plucks);
    printf("  mix over 20 s: peak %.3f, rms %.3f, plucks %u + %u\n", peak, rms, a.plucks, b.plucks);
    free(mem);
}

static void test_tanpura_key_pitch(void)
{
    static tanpura_t tp;
    static const int sws[] = {SW_SA, SW_GA, SW_PA, SW_SA};
    static const int ocs[] = {0, 0, -1, 1};
    int ni, n = (int)(SR * 1.4), i;
    float *l = malloc(sizeof(float) * (size_t)n), *r = malloc(sizeof(float) * (size_t)n);
    for (ni = 0; ni < 4; ni++) {
        tuning_t t = {61, 0.0f, 440.0f, SCHEME_JUST};
        tp_params_t p;
        double want, got;
        tanpura_defaults(&p, 0);
        p.on = 0;                              /* drone off: keyboard pluck must still sound cleanly */
        p.drift = 0.0f;
        tanpura_init(&tp, 1);
        tanpura_pluck_note(&tp, sws[ni], ocs[ni], 0.95f);
        memset(l, 0, sizeof(float) * (size_t)n);
        memset(r, 0, sizeof(float) * (size_t)n);
        for (i = 0; i < n; i += 256)
            tanpura_render(&tp, &p, &t, l + i, r + i, 0, (uint32_t)(n - i < 256 ? n - i : 256));
        want = tuning_hz(&t, sws[ni], ocs[ni], 0);
        got = pitch(l + (int)(SR * 0.4), (int)(SR * 0.5), want * 0.7, want * 1.4);
        CHECK(fabs(cents_off(got, want)) < 3.0, "tanpura key sw %d oc %d: %.2f Hz, want %.2f (%.1f c)",
              sws[ni], ocs[ni], got, want, cents_off(got, want));
    }
    free(l);
    free(r);
}

int main(void)
{
    test_tuning();
    test_tanpura_pitch();
    test_tanpura_key_pitch();
    test_shruti_pitch();
    test_bounded();
    printf(fails ? "dsp: %d failed\n" : "dsp: all passed\n", fails);
    return fails != 0;
}
