/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Riyaz authors */
#include "params.h"
#include "tuning.h"

#define G(label, mn, mx, d, st, f) {label, mn, mx, d, st, f, 0}
#define T(label, mn, mx, d, st, f) {label, mn, mx, d, st, f, PF_NOSAVE}

const param_def_t PARAMS[P_COUNT] = {
    [P_SA] = G("SA", 40, 76, 61, 1, F_NOTE),     /* C#4 by default (MIDI 61), E2..E5 */
    [P_SA_CENTS] = G("CENTS", -50, 50, 0, 1, F_CENTS),
    [P_A4] = G("A4", 415, 466, 440, 1, F_HZ),
    [P_SCHEME] = G("SHRUTI", 0, 1, 1, 1, F_SCHEME),
    [P_TEMPO] = G("TEMPO", 10, 360, 160, 1, F_MPM),
    [P_INTENSITY] = G("INTENS", 1, 100, 50, 1, F_INT),
    [P_DAYAN] = G("DAYAN", -100, 100, 0, 1, F_CENTS),
    [P_MASTER_TRIM] = G("TRIM", 0, 1, 0.8f, 0.01f, F_PCT),
    [P_TABLA_ON] = T("TABLA", 0, 1, 0, 1, F_ONOFF),
    [P_TABLA_LEVEL] = G("TABLA", 0, 1, 0.8f, 0.01f, F_PCT),
    [P_TABLA_SEND] = G("SPACE", 0, 1, 0.15f, 0.01f, F_PCT),
    [P_HUMAN_T] = G("HUMAN T", 0, 10, 3, 0.5f, F_INT),
    [P_HUMAN_V] = G("HUMAN V", 0, 30, 8, 1, F_INT),   /* percent */
    [P_AUTO] = G("AUTO", 0, 16, 0, 1, F_INT),
    [P_LANDS] = G("LANDS", 0, 1, 0, 1, F_INT),
    [P_TAAL] = G("TAAL", 0, 31, 0, 1, F_INT),
    [P_VAR] = G("VAR", 0, 15, 0, 1, F_INT),
    [P_EMPHASIS] = G("EMPHASIS", 0, 100, 60, 1, F_INT),   /* 60: the emphasis as designed (seq.c emphasis_db) */
    [P_TP_LINK] = G("LINK", 0, 1, 1, 1, F_ONOFF),
    [P_SP_SIZE] = G("SIZE", 0, 1, 0.6f, 0.01f, F_PCT),
    [P_SP_DAMP] = G("DAMP", 0, 1, 0.45f, 0.01f, F_PCT),
    [P_SP_WIDTH] = G("WIDTH", 0, 1, 0.9f, 0.01f, F_PCT),
    [P_SP_LEVEL] = G("SPACE", 0, 1, 0.35f, 0.01f, F_PCT),
    [P_SH_ON] = G("ON", 0, 1, 0, 1, F_ONOFF),
    [P_SH_LEVEL] = G("LEVEL", 0, 1, 0.5f, 0.01f, F_PCT),
    [P_SH_BREATH] = G("BREATH", 0, 1, 0.4f, 0.01f, F_PCT),
    [P_SH_RATE] = G("RATE", 2, 16, 6, 0.1f, F_SEC),
    [P_SH_BRIGHT] = G("BRIGHT", 0, 1, 0.45f, 0.01f, F_PCT),
    [P_SH_BEAT] = G("BEAT", 0, 12, 3, 0.5f, F_CENTS),
    [P_SH_NASAL] = G("NASAL", 0, 1, 0.3f, 0.01f, F_PCT),
    [P_SH_ATTACK] = G("ATTACK", 0.05f, 4, 0.6f, 0.05f, F_SEC),
    [P_SH_RELEASE] = G("RELEASE", 0.05f, 4, 1.2f, 0.05f, F_SEC),
    [P_SH_DRIFT] = G("DRIFT", 0, 1, 0.2f, 0.01f, F_PCT),
    [P_SH_PAN] = G("PAN", -1, 1, 0, 0.02f, F_PAN),
    [P_SH_SEND] = G("SPACE", 0, 1, 0.25f, 0.01f, F_PCT),
#define R(i) [P_SH_OPEN0 + i] = G("REED", 0, 1, 0, 1, F_ONOFF), [P_SH_CENTS0 + i] = G("CENTS", -50, 50, 0, 0.5f, F_CENTS)
    R(0), R(1), R(2), R(3), R(4), R(5), R(6), R(7), R(8), R(9), R(10), R(11), R(12),
    R(13), R(14), R(15), R(16), R(17), R(18), R(19), R(20), R(21), R(22), R(23), R(24),
#undef R
#define X(name, label, mn, mx, d, st, f, fl) [P_TP1_##name] = {label, mn, mx, d, st, f, fl},
    TP_LIST(X)
#undef X
#define X(name, label, mn, mx, d, st, f, fl) [P_TP2_##name] = {label, mn, mx, d, st, f, fl},
    TP_LIST(X)
#undef X
    [P_AUTO_ACT] = G("ACTION", 0, 7, 0, 1, F_AUTO_ACT),
    [P_AUTO_LIFT] = G("LIFT", -50, 100, 30, 5, F_SIGNED),
    [P_AUTO_ORDER] = G("ORDER", 0, 1, 0, 1, F_AUTO_ORD),
    [P_AUTO_VAR] = G("VAR SW", 0, 1, 0, 0.05f, F_PCT),
    [P_AUTO_REST] = G("REST", 0, 16, 0, 1, F_INT),
};

float live[P_COUNT];

void params_defaults(void)
{
    int i;
    for (i = 0; i < P_COUNT; i++)
        live[i] = PARAMS[i].def;
    /* the defaults that differ between the two tanpuras, and the shruti box's Sa-Pa-Sa' */
    live[P_TP1_ON] = 1;
    live[P_TP2_PAN] = 0.6f;
    live[P_TP2_OFFSET] = 0.5f;
    live[P_TP2_DETUNE] = 3.0f;
    live[P_SH_OPEN0 + SW_SA] = 1;
    live[P_SH_OPEN0 + SW_PA] = 1;
    live[P_SH_OPEN0 + 12] = 1;
}

int params_shared(int id)
{
    return id >= P_TP1_ON && id < P_COUNT && (PARAMS[id].flags & PF_SHARED);
}

static float clampf(float v, float lo, float hi) { return v < lo ? lo : v > hi ? hi : v; }

void params_set(int id, float v)
{
    if (id < 0 || id >= P_COUNT)
        return;
    v = clampf(v, PARAMS[id].min, PARAMS[id].max);
    if (PARAMS[id].step >= 1.0f)              /* whole-number params stay whole */
        v = (float)(int)(v + (v >= 0 ? 0.5f : -0.5f));
    live[id] = v;
    if (live[P_TP_LINK] > 0.5f && params_shared(id))
        live[id < P_TP2_ON ? id + TP_BLOCK : id - TP_BLOCK] = v;
}

void params_turn(int id, int32_t n, int fine)
{
    float st;
    if (id < 0 || id >= P_COUNT)
        return;
    st = PARAMS[id].step;
    if (fine && st < 1.0f)
        st *= 0.1f;
    params_set(id, live[id] + st * (float)n);
}

void params_link_copy(int from)
{
    int i;
    for (i = P_TP1_ON; i < P_TP2_ON; i++)
        if (PARAMS[i].flags & PF_SHARED) {
            if (from == 0)
                live[i + TP_BLOCK] = live[i];
            else
                live[i] = live[i + TP_BLOCK];
        }
}

/* ---------------------------------------------------------------------------------------------- text --- */
static char *put(char *d, const char *s)
{
    while (*s)
        *d++ = *s++;
    *d = 0;
    return d;
}
static char *put_int(char *d, int32_t v, int sign)
{
    char t[12];
    int n = 0;
    uint32_t u = (uint32_t)(v < 0 ? -v : v);
    if (v < 0)
        *d++ = '-';
    else if (sign && v > 0)
        *d++ = '+';
    do
        t[n++] = (char)('0' + u % 10u);
    while ((u /= 10u) && n < 11);
    while (n)
        *d++ = t[--n];
    *d = 0;
    return d;
}
/* one decimal when under 10, else whole */
static char *put_dec(char *d, float v)
{
    int32_t t = (int32_t)(v * 10.0f + (v >= 0 ? 0.5f : -0.5f));
    if (t >= 100 || t <= -100)
        return put_int(d, (t + (t >= 0 ? 5 : -5)) / 10, 0);
    d = put_int(d, t / 10, 0);
    *d++ = '.';
    *d++ = (char)('0' + (t < 0 ? -t : t) % 10);
    *d = 0;
    return d;
}

void params_text(int id, char *out)
{
    static const char *const NOTE[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
    static const char *const ORDER[4] = {"1234", "2341", "1324", "4123"};
    static const char *const LAYA[3] = {"VILAMBIT", "MADHYA", "DRUT"};
    static const char *const AACT[8] = {"MIX", "BUILDUP", "MUKHDA", "TIHAI", "BEDAM", "LAGGI", "RELA", "PRAKAR"};
    static const char *const AORD[2] = {"FIXED", "RANDOM"};
    float v = live[id];
    int iv = pgeti(id);
    char *d = out;
    switch (PARAMS[id].fmt) {
    case F_PCT: put_int(d, (int32_t)(v * 100.0f + 0.5f), 0); break;
    case F_SEC: d = put_dec(d, v); put(d, " s"); break;
    case F_CENTS: d = put_dec(d, v); break;
    case F_HZ: put_int(d, (int32_t)(v + 0.5f), 0); break;
    case F_ONOFF: put(d, iv ? "ON" : "OFF"); break;
    case F_NOTE: put(d, NOTE[((iv % 12) + 12) % 12]); break;
    case F_SWARA: put(d, SWARA_NAME[((iv % 12) + 12) % 12]); break;
    case F_OCT: put_int(d, iv, 1); break;
    case F_PAN:
        if (iv == 0 && v > -0.02f && v < 0.02f)
            put(d, "C");
        else {
            d = put(d, v < 0 ? "L" : "R");
            put_int(d, (int32_t)((v < 0 ? -v : v) * 100.0f + 0.5f), 0);
        }
        break;
    case F_MPM: put_int(d, iv, 0); break;
    case F_ORDER: put(d, ORDER[iv & 3]); break;
    case F_SCHEME: put(d, iv ? "JUST" : "EQUAL"); break;
    case F_LAYA: put(d, LAYA[iv % 3]); break;
    case F_SIGNED: put_int(d, iv, 1); break;
    case F_AUTO_ACT: put(d, AACT[iv & 7]); break;
    case F_AUTO_ORD: put(d, AORD[iv & 1]); break;
    default: put_int(d, iv, 0); break;
    }
}
