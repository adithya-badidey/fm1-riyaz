/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Riyaz authors */
#include "tuning.h"
#include "dsp.h"

const char *const SWARA_NAME[NSWARA] = {"SA", "re", "RE", "ga", "GA", "MA", "Ma", "PA", "dha", "DHA", "ni", "NI"};

/* just intonation, the ratios most tanpuras and harmoniums are tuned to: 1, 16/15, 9/8, 6/5, 5/4, 4/3, 45/32, 3/2,
 * 8/5, 5/3, 9/5, 15/8, in cents */
static const float JUST[NSWARA] = {0.0f,   111.73f, 203.91f, 315.64f, 386.31f,  498.04f,
                                   590.22f, 701.96f, 813.69f, 884.36f, 1017.60f, 1088.27f};

float tuning_sa_hz(const tuning_t *t)
{
    float semis = (float)(t->sa_semi - 69) + t->sa_cents * 0.01f;
    return t->a4_hz * fm_exp2f(semis * (1.0f / 12.0f));
}

float tuning_swara_cents(const tuning_t *t, int swara)
{
    swara = ((swara % NSWARA) + NSWARA) % NSWARA;
    return t->scheme == SCHEME_JUST ? JUST[swara] : 100.0f * (float)swara;
}

float tuning_hz(const tuning_t *t, int swara, int octave, float cents)
{
    float c = tuning_swara_cents(t, swara) + 1200.0f * (float)octave + cents;
    return tuning_sa_hz(t) * cents_ratio(c);
}

const char *tuning_sa_name(const tuning_t *t)
{
    static const char *const N[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
    return N[((t->sa_semi % 12) + 12) % 12];
}
