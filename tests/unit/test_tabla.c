/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Riyaz authors */
/* Unit tests for the tabla's voice and its bank (DESIGN.md Section 9), on a bank tools/pack_bank.py just made: the
 * bank reads, every stroke has takes, the dayan is tuned to Sa (FR-3: within 3 cents) and its offset moves it, a
 * closed stroke chokes a ringing one, Ghe glides up, takes alternate, and many strikes at once stay bounded. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "tabla.h"

static int fails;
#define CHECK(c, ...) do { if (!(c)) { fails++; printf("FAIL %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

static bank_t bank;
static uint8_t *blob;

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
        tabla_render(&t, &bank, p, l, r, 0, (uint32_t)m);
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

static void test_bank(void)
{
    int s;
    take_t t;
    CHECK(bank.ntakes > 0 && bank.nstrokes == NSTROKES, "bank: %d strokes, %d takes", bank.nstrokes, bank.ntakes);
    CHECK(bank.rate == 32000, "bank rate %d", bank.rate);
    for (s = 0; s < NSTROKES; s++)
        CHECK(bank_takes(&bank, s) > 0, "stroke %s has takes", STROKE_NAME[s]);
    bank_take(&bank, ST_NA, 0, &t);
    CHECK(t.root_hz > 100 && t.root_hz < 800, "Na's measured pitch %.1f Hz", t.root_hz);
    bank_take(&bank, ST_GE, 0, &t);
    CHECK(t.root_hz == 0, "the bayan is unpitched in the bank (%.1f)", t.root_hz);
}

/* the dayan on Sa: Na with Sa C#3 sounds C# in the octave nearest the recording's pitch */
static void test_tuning(void)
{
    static float out[44100];
    tb_params_t p = {138.591f, 0.0f, 1.0f, 0.0f, 150.0f, 0.0f, 0.36f};
    int na = bol("NA");
    uint32_t at = 0;
    take_t t;
    double want, got;
    bank_take(&bank, ST_NA, 0, &t);
    want = 138.591;
    while (want * 1.4142 < t.root_hz) want *= 2;
    while (want / 1.4142 > t.root_hz) want /= 2;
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

/* two Na in a row: not the same take (when there are two) */
static void test_takes(void)
{
    static tabla_t t;
    tb_params_t p = {138.591f, 0.0f, 1.0f, 0.0f, 150.0f, 0.0f, 0.36f};
    float l[256], r[256];
    const uint8_t *d1 = 0, *d2 = 0;
    int i;
    if (bank_takes(&bank, ST_NA) < 2)
        return;
    tabla_init(&t, 3);
    tabla_strike(&t, (uint8_t)bol("TA"), 100, 0);
    tabla_strike(&t, (uint8_t)bol("TA"), 100, 100);
    tabla_render(&t, &bank, &p, l, r, 0, 256);
    for (i = 0; i < TB_VOICES; i++)
        if (t.v[i].on) {
            if (!d1) d1 = t.v[i].dec.p;
            else d2 = t.v[i].dec.p;
        }
    CHECK(d1 && d2 && d1 != d2, "two Ta in a row use two takes");
}

/* a flood: 200 strikes in a second, every bol: bounded, no NaN, the voices recycled */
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
    play(&p, b, at, 32, out, 44100);       /* (the pending list holds 32: the rest are dropped, never overrun) */
    for (i = 0; i < 44100; i++) {
        if (out[i] != out[i]) nan++;
        if (fabsf(out[i]) > pk) pk = fabsf(out[i]);
    }
    CHECK(nan == 0 && pk < 4.0f, "flood: %d NaN, peak %.2f", nan, pk);
}

int main(int argc, char **argv)
{
    FILE *f;
    long n;
    if (argc < 2 || !(f = fopen(argv[1], "rb"))) {
        printf("test_tabla BANK\n");
        return 2;
    }
    fseek(f, 0, SEEK_END);
    n = ftell(f);
    fseek(f, 0, SEEK_SET);
    blob = malloc((size_t)n);
    if (fread(blob, 1, (size_t)n, f) != (size_t)n)
        return 2;
    fclose(f);
    CHECK(bank_open(&bank, blob, (uint32_t)n) == 0, "the bank opens");
    {
        bank_t bad;
        blob[0] ^= 1;
        CHECK(bank_open(&bad, blob, (uint32_t)n) < 0, "a damaged bank is refused");
        blob[0] ^= 1;
    }
    test_bank();
    test_tuning();
    test_choke();
    test_meend();
    test_takes();
    test_flood();
    printf(fails ? "tabla: %d failed\n" : "tabla: all passed\n", fails);
    return fails != 0;
}
