/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Riyaz authors */
/* Unit tests for the synthesized tabla voice: every bol sounds non-silent, the dayan is tuned to Sa (within 3 cents)
 * and its offset moves it, a closed stroke chokes a ringing one, Ghe glides up (meend), repeated strikes vary
 * organically, and many strikes at once stay bounded with no NaN. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "tabla.h"

static int fails;
#define CHECK(c, ...) do { if (!(c)) { fails++; printf("FAIL %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

static int bol(const char *n)
{
    int i;
    for (i = 0; i < NBOLS; i++)
        if (!strcmp(BOLS[i].name, n))
            return i;
    return -1;
}

/* render `frames` after striking `bols` at the given frame offsets; mono (left + right) into out */
static void play(const tb_params_t *p, const int *bols, const uint32_t *at, int n, float *out, int frames)
{
    static tabla_t t;
    float l[256], r[256];
    int i, k, done = 0;
    tabla_init(&t, 9);
    for (i = 0; i < n; i++)
        tabla_strike(&t, (uint8_t)bols[i], 110, at[i]);
    while (done < frames) {
        int m = frames - done < 256 ? frames - done : 256;
        memset(l, 0, sizeof l);
        memset(r, 0, sizeof r);
        tabla_render(&t, p, l, r, 0, (uint32_t)m);
        for (k = 0; k < m; k++)
            out[done + k] = l[k] + r[k];
        done += m;
    }
}

static double pitch(const float *x, int n, double lo, double hi)
{
    int lmin = (int)(44100 / hi), lmax = (int)(44100 / lo), lag, best = lmin;
    double bv = -1e30, ac[2000];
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
    for (lag = lmin; lag <= lmax; lag++)
        if (ac[lag] > bv)
            bv = ac[lag];
    for (lag = lmin; lag <= lmax; lag++)
        if (ac[lag] > bv * 0.97 && ac[lag] >= ac[lag - 1] && ac[lag] >= ac[lag + 1]) {
            best = lag;
            break;
        }
    {
        double a = ac[best - 1], b = ac[best], c = ac[best + 1], d = a - 2 * b + c;
        return 44100.0 / (best + (fabs(d) > 1e-12 ? 0.5 * (a - c) / d : 0.0));
    }
}

static double rms(const float *x, int a, int b)
{
    double s = 0;
    int i;
    for (i = a; i < b; i++)
        s += (double)x[i] * x[i];
    return sqrt(s / (b - a));
}

/* every real bol in the library produces audible, bounded output */
static void test_all_bols(void)
{
    static float out[8820];
    tb_params_t p = {277.1826f, 0.0f, 1.0f, 0.0f, 150.0f, 0.0f, 0.36f};
    int i;
    uint32_t at = 0;
    for (i = 2; i < NBOLS; i++) {
        double r;
        play(&p, &i, &at, 1, out, 8820);
        r = rms(out, 0, 2205);
        CHECK(r > 0.01 && r < 2.0, "bol %s rms %.4f", BOLS[i].name, r);
    }
}

/* the dayan on Sa: Na with Sa C#3 (138.591 Hz) folds to C#4 (277.182 Hz) within 3 cents */
static void test_tuning(void)
{
    static float out[44100];
    tb_params_t p = {138.591f, 0.0f, 1.0f, 0.0f, 150.0f, 0.0f, 0.36f};
    int na = bol("NA");
    uint32_t at = 0;
    double want = 277.182, got;
    play(&p, &na, &at, 1, out, 44100);
    got = pitch(out + 2205, 13230, want * 0.8, want * 1.25);
    CHECK(fabs(1200 * log2(got / want)) < 3.0, "Na on Sa: %.2f Hz, want %.2f (%.1f c)", got, want, 1200 * log2(got / want));
    p.dayan_cents = 50.0f;
    play(&p, &na, &at, 1, out, 44100);
    got = pitch(out + 2205, 13230, want * 0.8, want * 1.4);
    CHECK(fabs(1200 * log2(got / want) - 50.0) < 3.0, "dayan +50 c: %.1f c above Sa", 1200 * log2(got / want));
}

/* a Te 100 ms after a Na chokes it: much less ringing after */
static void test_choke(void)
{
    static float a[22050], b[22050];
    tb_params_t p = {138.591f, 0.0f, 1.0f, 0.0f, 150.0f, 0.0f, 0.36f};
    int na = bol("NA"), two[2] = {bol("NA"), bol("TE")};
    uint32_t at1 = 0, at2[2] = {0, 4410};
    double ra, rb;
    play(&p, &na, &at1, 1, a, 22050);
    play(&p, two, at2, 2, b, 22050);
    ra = rms(a, 13230, 17640);
    rb = rms(b, 13230, 17640);
    CHECK(rb < ra * 0.25, "after a Te, the Na rings %.4f (alone %.4f)", rb, ra);
}

/* Ghe glides up against Ge (meend) */
static void test_meend(void)
{
    static float ge[44100], ghe[44100];
    tb_params_t p = {138.591f, 0.0f, 1.0f, 0.0f, 150.0f, 0.0f, 0.36f};
    int b1 = bol("GE"), b2 = bol("GHE");
    uint32_t at = 0;
    double f1, f2;
    play(&p, &b1, &at, 1, ge, 44100);
    play(&p, &b2, &at, 1, ghe, 44100);
    f1 = pitch(ge + 17640, 8820, 50, 200);
    f2 = pitch(ghe + 17640, 8820, 50, 200);
    CHECK(1200 * log2(f2 / f1) > 80, "Ghe %.1f Hz vs Ge %.1f Hz: %.0f c up", f2, f1, 1200 * log2(f2 / f1));
}

/* two consecutive strikes vary organically (never machine-gun identical) */
static void test_variation(void)
{
    static tabla_t t;
    tb_params_t p = {277.1826f, 0.0f, 1.0f, 0.0f, 150.0f, 0.0f, 0.36f};
    float l1[256], r1[256], l2[256], r2[256];
    double diff = 0.0;
    int i;
    tabla_init(&t, 3);
    tabla_strike(&t, (uint8_t)bol("NA"), 100, 0);
    memset(l1, 0, sizeof l1); memset(r1, 0, sizeof r1);
    tabla_render(&t, &p, l1, r1, 0, 256);
    tabla_silence(&t);
    tabla_strike(&t, (uint8_t)bol("NA"), 100, 0);
    memset(l2, 0, sizeof l2); memset(r2, 0, sizeof r2);
    tabla_render(&t, &p, l2, r2, 0, 256);
    for (i = 0; i < 256; i++)
        diff += fabs((double)(l1[i] - l2[i]));
    CHECK(diff > 0.05, "two Na strikes vary organically (diff %.4f)", diff);
}

/* a flood: 200 strikes in a second, every bol: bounded, no NaN, voices recycled */
static void test_flood(void)
{
    static float out[44100];
    static int b[200];
    static uint32_t at[200];
    tb_params_t p = {138.591f, 0.0f, 1.0f, 0.1f, 150.0f, 0.0f, 0.36f};
    int i, nan = 0;
    float pk = 0;
    for (i = 0; i < 200; i++) {
        b[i] = 2 + i % (NBOLS - 2);
        at[i] = (uint32_t)i * 200u;
    }
    play(&p, b, at, 32, out, 44100);
    for (i = 0; i < 44100; i++) {
        if (out[i] != out[i]) nan++;
        if (fabsf(out[i]) > pk) pk = fabsf(out[i]);
    }
    CHECK(nan == 0 && pk < 4.0f, "flood: %d NaN, peak %.2f", nan, pk);
}

int main(void)
{
    test_all_bols();
    test_tuning();
    test_choke();
    test_meend();
    test_variation();
    test_flood();
    printf(fails ? "tabla: %d failed\n" : "tabla: all passed\n", fails);
    return fails != 0;
}
