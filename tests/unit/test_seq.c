/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Riyaz authors */
/* Unit tests for the taal engine (DESIGN.md Section 9): the library's tables, stroke timing against the grid (QR-2),
 * tempo changes (FR-19), intensity (FR-50), tihai keys and their build-up (FR-51), the laya version picked by tempo
 * (FR-52), stopping on sam, and humanise never making sam early. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "seq.h"

static int fails;
#define CHECK(c, ...) do { if (!(c)) { fails++; printf("FAIL %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

#define MAXEV 20000
static struct { double s; uint8_t bol; } ev[MAXEV];
static int nev;
static double now_s;                      /* samples since the start of the run */

static seq_in_t in_default(float tempo, int intensity)
{
    seq_in_t in = {tempo, intensity, 0.0f, 0.0f, 0};
    return in;
}

/* run for `samples`, at a fixed input */
static void run(const seq_in_t *in, double samples)
{
    seq_ev_t out[64];
    double end = now_s + samples;
    while (now_s < end) {
        uint32_t n = 256, i, got = seq_block(n, in, out, 64);
        for (i = 0; i < got && nev < MAXEV; i++) {
            ev[nev].s = now_s + out[i].offset;
            ev[nev].bol = out[i].bol;
            nev++;
        }
        now_s += n;
    }
}

static void start(int taal, int var)
{
    seq_init(7);
    nev = 0;
    now_s = 0;
    seq_post(SQ_TAAL, (int16_t)taal);
    seq_post(SQ_VAR, (int16_t)var);
    seq_post(SQ_START, 0);
}

static int bol_id(const char *n)
{
    int i;
    for (i = 0; i < NBOLS; i++)
        if (!strcmp(BOLS[i].name, n))
            return i;
    return -1;
}
static double spm(float tempo) { return 44100.0 * 60.0 / tempo; }   /* samples per matra */
/* strokes in cycle c (0-based) for a taal of M matras at a fixed tempo */
static int count_cycle(int c, int M, float tempo)
{
    int i, n = 0;
    double a = (double)c * M * spm(tempo) - 0.5, b = (double)(c + 1) * M * spm(tempo) - 0.5;
    for (i = 0; i < nev; i++)
        if (ev[i].s >= a && ev[i].s < b)
            n++;
    return n;
}

static void test_library(void)
{
    int t, v, l;
    CHECK(NTAALS >= 3, "%d taals", NTAALS);
    CHECK(!strcmp(TAALS[0].name, "TEENTAAL") && TAALS[0].matras == 16, "Teentaal first, 16 matras");
    for (t = 0; t < NTAALS; t++) {
        int sum = 0, i;
        for (i = 0; i < TAALS[t].nvibhag; i++)
            sum += TAALS[t].vibhag_len[i];
        CHECK(sum == TAALS[t].matras, "%s vibhags add up", TAALS[t].name);
        for (v = 0; v < TAALS[t].nvar; v++) {
            const variation_t *va = &TAALS[t].vars[v];
            CHECK(va->nfill >= 1 && va->ntihai >= 1, "%s %s has a fill and a tihai", TAALS[t].name, va->name);
            for (l = 0; l < NLAYA; l++) {
                const version_t *ve = &va->laya[l];
                if (!ve->theka.matras)
                    continue;
                CHECK(ve->theka.matras == TAALS[t].matras, "%s %s laya %d covers the cycle", TAALS[t].name, va->name, l);
                CHECK(ve->rank[0] == 65535, "%s %s laya %d: sam ranks first", TAALS[t].name, va->name, l);
            }
            CHECK(lib_version(va, LAYA_MADHYA)->theka.matras, "%s %s plays at madhya", TAALS[t].name, va->name);
        }
    }
}

/* QR-2: at humanise 0, every stroke within 1 ms of its place on the grid; the theka's bols in order */
static void test_timing(void)
{
    static const char *const TK[16] = {"DHA", "DHIN", "DHIN", "DHA", "DHA", "DHIN", "DHIN", "DHA",
                                       "DHA", "TIN", "TIN", "TA", "TA", "DHIN", "DHIN", "DHA"};
    seq_in_t in = in_default(160, 50);
    int i, worst_i = 0;
    double worst = 0;
    start(0, 0);
    run(&in, 3 * 16 * spm(160));
    while (nev && ev[nev - 1].s > 48 * spm(160) - 0.5)
        nev--;                              /* (the run's last block may reach the fourth sam) */
    CHECK(nev == 48, "3 cycles of Teentaal: %d strokes, want 48", nev);
    for (i = 0; i < nev && i < 48; i++) {
        double want = i * spm(160), err = fabs(ev[i].s - want);
        if (err > worst) { worst = err; worst_i = i; }
        CHECK(ev[i].bol == bol_id(TK[i % 16]), "stroke %d is %s, want %s", i, BOLS[ev[i].bol].name, TK[i % 16]);
    }
    CHECK(worst <= 44.1, "worst timing error %.2f samples at stroke %d (1 ms = 44.1)", worst, worst_i);
    printf("  timing: worst error %.2f samples (%.3f ms)\n", worst, worst / 44.1);
}

/* FR-19: the tempo swept from 10 to 360 while playing: each matra's stroke once, none skipped or doubled */
static void test_tempo_sweep(void)
{
    seq_ev_t out[64];
    seq_in_t in = in_default(10, 50);
    int blocks = 0, strokes = 0;
    double matras = 0;
    start(4, 0);                            /* Keherwa: one stroke a matra */
    while (in.tempo < 360 && blocks < 200000) {
        strokes += (int)seq_block(256, &in, out, 64);
        matras += 256.0 * in.tempo / 60.0 / 44100.0;
        in.tempo += 0.05f;
        blocks++;
    }
    CHECK(abs(strokes - (int)ceil(matras)) <= 1, "swept 10..360: %d strokes for %.1f matras", strokes, matras);
}

/* FR-50: intensity 1, 25, 50, 100 on Teentaal */
static void test_intensity(void)
{
    static const int I[4] = {1, 25, 50, 100}, WANT[4] = {2, 4, 16, 64};
    int k;
    for (k = 0; k < 4; k++) {
        seq_in_t in = in_default(120, I[k]);
        int c;
        start(0, 0);
        run(&in, 2 * 16 * spm(120));
        c = count_cycle(1, 16, 120);
        CHECK(c == WANT[k], "intensity %d: %d strokes a cycle, want %d", I[k], c, WANT[k]);
        if (I[k] == 1) {                    /* sam and khali's start (matra 9) */
            int i, sam = 0, khali = 0;
            for (i = 0; i < nev; i++) {
                double m = ev[i].s / spm(120);
                if (fabs(m - 16) < 0.01) sam = 1;
                if (fabs(m - 24) < 0.01) khali = 1;
            }
            CHECK(sam && khali, "intensity 1: sam and khali's first matra (sam %d khali %d)", sam, khali);
        }
    }
    {                                        /* 75: about half the matras doubled */
        seq_in_t in = in_default(120, 75);
        int c;
        start(0, 0);
        run(&in, 2 * 16 * spm(120));
        c = count_cycle(1, 16, 120);
        CHECK(c >= 22 && c <= 26, "intensity 75: %d strokes a cycle, want about 24", c);
    }
}

/* the matra (in matras from the start) of the last stroke of the run whose bol is `b` */
static double last_of(int b)
{
    int i;
    for (i = nev - 1; i >= 0; i--)
        if (ev[i].bol == b)
            return ev[i].s / spm(120);
    return -1;
}

/* FR-51: key 1 lands a tihai on the next sam it fits; key 4 builds up over four cycles from the next sam */
static void test_tihai_keys(void)
{
    seq_in_t in = in_default(120, 50);
    seq_state_t st;
    int ta = bol_id("TA"), dha = bol_id("DHA"), i, ti_seen = 0;
    double land;
    /* key 1, pressed at matra 3 of the first cycle: Teentaal's tihai is 11 matras, its last on sam; it can start at
     * matra 6, so it lands on the next sam (matra 16) */
    start(0, 0);
    run(&in, 3 * spm(120));
    seq_post(SQ_TIHAI_IN, 1);
    run(&in, 40 * spm(120));
    for (i = 0; i < nev; i++)
        if (ev[i].bol == bol_id("KI")) ti_seen++;
    CHECK(ti_seen == 3, "the tihai's three phrases played: %d", ti_seen);
    land = -1;
    for (i = 0; i < nev; i++)                /* the Dha just after the third Ki/Ta */
        if (ev[i].bol == ta && i + 1 < nev && ev[i + 1].bol == dha && fabs(ev[i].s / spm(120) - (ev[i + 1].s / spm(120) - 0.5)) < 0.01)
            land = ev[i + 1].s / spm(120);
    CHECK(fabs(land - 16.0) < 1e-3, "key 1: the tihai's last Dha on matra %.3f, want the sam at 16", land);

    /* key 4 at matra 5: the build-up starts at the next sam (16), four cycles: the tihai lands at 16 + 64 = 80 */
    start(0, 0);
    run(&in, 5 * spm(120));
    seq_post(SQ_TIHAI_IN, 4);
    run(&in, 2 * spm(120));
    seq_state(&st);
    CHECK(st.tihai_left == 4, "tihai left %d cycles at matra 7, want 4 (counting from the next sam)", st.tihai_left);
    run(&in, 96 * spm(120));
    {
        int c1 = count_cycle(1, 16, 120), c2 = count_cycle(2, 16, 120), c3 = count_cycle(3, 16, 120);
        int c6 = count_cycle(5, 16, 120);
        CHECK(c1 > 16 && c2 > c1 && c3 > c2, "the build-up rises: %d %d %d strokes in cycles 2..4", c1, c2, c3);
        CHECK(c6 == 16, "after the tihai, intensity back at the dial: %d strokes, want 16", c6);
    }
    land = -1;
    for (i = 0; i < nev; i++)
        if (ev[i].bol == ta && i + 1 < nev && ev[i + 1].bol == dha) {
            double m = ev[i + 1].s / spm(120);
            if (fabs(m - floor(m + 0.5)) < 1e-3 && fabs(fmod(m, 16.0)) < 1e-3 && m > 40)
                land = m;
        }
    CHECK(fabs(land - 80.0) < 1e-3, "key 4: the tihai lands on matra %.3f, want the sam at 80", land);
}

/* one STOP: plays on to the next sam and ends with Dha there; a second STOP stops at once */
static void test_stop(void)
{
    seq_in_t in = in_default(120, 50);
    seq_state_t st;
    start(0, 0);
    run(&in, 5.5 * spm(120));
    seq_post(SQ_STOP, 0);
    run(&in, 20 * spm(120));
    seq_state(&st);
    CHECK(!st.playing, "stopped");
    CHECK(nev > 0 && ev[nev - 1].bol == bol_id("DHA") && fabs(ev[nev - 1].s / spm(120) - 16.0) < 1e-3,
          "the last stroke is Dha on the next sam: %s at %.3f", nev ? BOLS[ev[nev - 1].bol].name : "-",
          nev ? ev[nev - 1].s / spm(120) : -1.0);
    start(0, 0);
    run(&in, 5.5 * spm(120));
    seq_post(SQ_STOP, 0);
    seq_post(SQ_STOP, 0);
    {
        int before = nev;
        run(&in, 4 * spm(120));
        CHECK(nev == before, "two STOPs: nothing more (%d strokes after)", nev - before);
    }
}

/* FR-52: the tempo picks the version; a change of tempo mid-cycle switches it at the next sam */
static void test_laya(void)
{
    seq_in_t in = in_default(160, 50);
    int c0, c1, vil = TAALS[0].vars[0].laya[LAYA_VILAMBIT].nstrokes;
    CHECK(seq_laya_for(&TAALS[0], 40, LAYA_MADHYA) == LAYA_VILAMBIT, "40 is vilambit");
    CHECK(seq_laya_for(&TAALS[0], 59, LAYA_MADHYA) == LAYA_MADHYA, "59 stays madhya (hysteresis)");
    CHECK(seq_laya_for(&TAALS[0], 59, -1) == LAYA_VILAMBIT, "59 is vilambit from a stop");
    start(0, 0);
    run(&in, 8 * spm(160));
    in.tempo = 40;                          /* half way through the first cycle */
    run(&in, 8 * spm(40) + 16 * spm(40));
    c0 = 0;
    c1 = 0;
    {
        static const char *const TK[16] = {"DHA", "DHIN", "DHIN", "DHA", "DHA", "DHIN", "DHIN", "DHA",
                                           "DHA", "TIN", "TIN", "TA", "TA", "DHIN", "DHIN", "DHA"};
        int i;
        double sam1 = nev > 16 ? ev[16].s : 0;   /* the second cycle's sam: the 17th stroke */
        for (i = 0; i < 16 && i < nev; i++)
            c0 += ev[i].bol == bol_id(TK[i]);
        for (i = 16; i < nev; i++)
            if (ev[i].s < sam1 + 16 * spm(40) - 0.5)
                c1++;
    }
    CHECK(c0 == 16, "the first cycle stays the madhya theka to its end: %d of 16 bols", c0);
    CHECK(c1 == vil, "from the sam, the vilambit version: %d strokes, want %d", c1, vil);
}

/* humanise: strokes wander, but sam is never early */
static void test_humanise(void)
{
    seq_in_t in = in_default(120, 50);
    int i, early = 0, moved = 0;
    in.human_ms = 8.0f;
    in.human_vel = 0.2f;
    start(0, 0);
    run(&in, 10 * 16 * spm(120));
    for (i = 0; i < nev; i++) {
        double m = ev[i].s / spm(120), near = floor(m + 0.5);
        if (fabs(m - near) * spm(120) > 2)
            moved++;
        if (fmod(near, 16.0) == 0 && m < near - 1.0 / spm(120))
            early++;
    }
    CHECK(moved > nev / 3, "humanise moves strokes: %d of %d", moved, nev);
    CHECK(early == 0, "sam early %d times", early);
}

int main(void)
{
    test_library();
    test_timing();
    test_tempo_sweep();
    test_intensity();
    test_tihai_keys();
    test_stop();
    test_laya();
    test_humanise();
    printf(fails ? "seq: %d failed\n" : "seq: all passed\n", fails);
    return fails != 0;
}
