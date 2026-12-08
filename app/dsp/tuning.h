/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Riyaz authors */
/* Sa and the swaras: every pitch in Riyaz is a swara relative to one Sa (DESIGN.md Section 3.2). */
#pragma once
#include <stdint.h>

/* the 12 swaras of an octave, from Sa */
enum { SW_SA, SW_RE_K, SW_RE, SW_GA_K, SW_GA, SW_MA, SW_MA_T, SW_PA, SW_DHA_K, SW_DHA, SW_NI_K, SW_NI, NSWARA };
enum { SCHEME_EQUAL, SCHEME_JUST, NSCHEME };

typedef struct {
    int32_t sa_semi;     /* Sa as a MIDI note (C#3 = 49) */
    float sa_cents;      /* fine tune, -50..+50 */
    float a4_hz;         /* reference, 415..466 */
    uint8_t scheme;      /* SCHEME_*: the default cents of each swara */
} tuning_t;

extern const char *const SWARA_NAME[NSWARA];          /* "SA", "re", "RE", ... (komal in lower case) */
float tuning_sa_hz(const tuning_t *t);
/* cents of a swara above Sa in the scheme (0..1100 equal; just intonation ratios otherwise) */
float tuning_swara_cents(const tuning_t *t, int swara);
/* the frequency of a swara in an octave relative to Sa's (-2..+2), plus extra cents */
float tuning_hz(const tuning_t *t, int swara, int octave, float cents);
/* the note name of Sa ("C#") */
const char *tuning_sa_name(const tuning_t *t);
