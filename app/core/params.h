/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Riyaz authors */
/* The params registry (DESIGN.md Section 5.1): every value the player can set, with its range, default, label and
 * how it is shown. The UI writes values, the render reads them; saves are (id, value) lists. Ids are never
 * renumbered: new params go at the end of their list. Tanpura 1 and 2 have identical blocks at a fixed offset, and
 * while Link is on a shared tanpura param written to one is written to the other (FR-53). */
#pragma once
#include <stdint.h>

enum {                                    /* how a value is shown */
    F_INT, F_PCT, F_SEC, F_CENTS, F_HZ, F_ONOFF, F_NOTE, F_SWARA, F_OCT, F_PAN, F_MPM, F_ORDER, F_SCHEME, F_LAYA,
    F_SIGNED, F_AUTO_ACT, F_AUTO_ORD
};
#define PF_SHARED 1u                      /* a tanpura param Link mirrors */
#define PF_NOSAVE 2u                      /* not kept in a session (transient) */

typedef struct {
    const char *label;                    /* the knob strip's label, at most 7 characters */
    float min, max, def, step;            /* step: one encoder detent */
    uint8_t fmt, flags;
} param_def_t;

/* one tanpura's block: name, label, min, max, default, step, format, flags */
#define TP_LIST(X)                                                                         \
    X(ON, "ON", 0, 1, 0, 1, F_ONOFF, 0)                                                    \
    X(LEVEL, "LEVEL", 0, 1, 0.62f, 0.01f, F_PCT, 0)                                        \
    X(PAN, "PAN", -1, 1, -0.6f, 0.02f, F_PAN, 0)                                           \
    X(DETUNE, "DETUNE", -20, 20, 0, 0.5f, F_CENTS, 0)                                      \
    X(OFFSET, "OFFSET", 0, 1, 0, 0.01f, F_PCT, 0)                                          \
    X(WIDTH, "WIDTH", 0, 1, 0.3f, 0.01f, F_PCT, 0)                                         \
    X(SEND, "SPACE", 0, 1, 0.3f, 0.01f, F_PCT, 0)                                          \
    X(NSTR, "STRINGS", 4, 6, 4, 1, F_INT, PF_SHARED)                                       \
    X(S1_SW, "NOTE", 0, 11, 7, 1, F_SWARA, PF_SHARED)                                      \
    X(S1_OC, "OCTAVE", -2, 1, -1, 1, F_OCT, PF_SHARED)                                     \
    X(S1_CT, "CENTS", -50, 50, 0, 0.5f, F_CENTS, PF_SHARED)                                \
    X(S1_LV, "LEVEL", 0, 1, 0.85f, 0.01f, F_PCT, PF_SHARED)                                \
    X(S2_SW, "NOTE", 0, 11, 0, 1, F_SWARA, PF_SHARED)                                      \
    X(S2_OC, "OCTAVE", -2, 1, 0, 1, F_OCT, PF_SHARED)                                      \
    X(S2_CT, "CENTS", -50, 50, 0, 0.5f, F_CENTS, PF_SHARED)                                \
    X(S2_LV, "LEVEL", 0, 1, 0.85f, 0.01f, F_PCT, PF_SHARED)                                \
    X(S3_SW, "NOTE", 0, 11, 0, 1, F_SWARA, PF_SHARED)                                      \
    X(S3_OC, "OCTAVE", -2, 1, 0, 1, F_OCT, PF_SHARED)                                      \
    X(S3_CT, "CENTS", -50, 50, 0, 0.5f, F_CENTS, PF_SHARED)                                \
    X(S3_LV, "LEVEL", 0, 1, 0.85f, 0.01f, F_PCT, PF_SHARED)                                \
    X(S4_SW, "NOTE", 0, 11, 0, 1, F_SWARA, PF_SHARED)                                      \
    X(S4_OC, "OCTAVE", -2, 1, -1, 1, F_OCT, PF_SHARED)                                     \
    X(S4_CT, "CENTS", -50, 50, 0, 0.5f, F_CENTS, PF_SHARED)                                \
    X(S4_LV, "LEVEL", 0, 1, 1, 0.01f, F_PCT, PF_SHARED)                                    \
    X(S5_SW, "NOTE", 0, 11, 0, 1, F_SWARA, PF_SHARED)                                      \
    X(S5_OC, "OCTAVE", -2, 1, 1, 1, F_OCT, PF_SHARED)                                      \
    X(S5_CT, "CENTS", -50, 50, 0, 0.5f, F_CENTS, PF_SHARED)                                \
    X(S5_LV, "LEVEL", 0, 1, 0.85f, 0.01f, F_PCT, PF_SHARED)                                \
    X(S6_SW, "NOTE", 0, 11, 7, 1, F_SWARA, PF_SHARED)                                      \
    X(S6_OC, "OCTAVE", -2, 1, 0, 1, F_OCT, PF_SHARED)                                      \
    X(S6_CT, "CENTS", -50, 50, 0, 0.5f, F_CENTS, PF_SHARED)                                \
    X(S6_LV, "LEVEL", 0, 1, 0.85f, 0.01f, F_PCT, PF_SHARED)                                \
    X(ORDER, "ORDER", 0, 3, 0, 1, F_ORDER, PF_SHARED)                                      \
    X(CYCLE, "CYCLE", 2, 12, 5, 0.1f, F_SEC, PF_SHARED)                                    \
    X(PAUSE, "PAUSE", 0, 0.6f, 0.25f, 0.01f, F_PCT, PF_SHARED)                             \
    X(HUMAN, "HUMAN", 0, 1, 0.3f, 0.01f, F_PCT, PF_SHARED)                                 \
    X(JAWARI, "JAWARI", 0, 1, 0.7f, 0.01f, F_PCT, PF_SHARED)                               \
    X(SETTLE, "SETTLE", 0.3f, 6, 2.2f, 0.1f, F_SEC, PF_SHARED)                             \
    X(BRIGHT, "BRIGHT", 0, 1, 0.55f, 0.01f, F_PCT, PF_SHARED)                              \
    X(DECAY, "DECAY", 2, 20, 16, 0.5f, F_SEC, PF_SHARED)                                    \
    X(BODY, "BODY", 0, 1, 0.5f, 0.01f, F_PCT, PF_SHARED)                                   \
    X(CUTOFF, "FILTER", 300, 16000, 11000, 100, F_HZ, PF_SHARED)                            \
    X(RESO, "RESO", 0, 1, 0.1f, 0.01f, F_PCT, PF_SHARED)                                   \
    X(DRIFT, "DRIFT", 0, 1, 0.3f, 0.01f, F_PCT, PF_SHARED)

enum {
    /* global */
    P_SA, P_SA_CENTS, P_A4, P_SCHEME, P_TEMPO, P_INTENSITY, P_DAYAN, P_MASTER_TRIM,
    /* tabla */
    P_TABLA_ON, P_TABLA_LEVEL, P_TABLA_SEND, P_HUMAN_T, P_HUMAN_V, P_AUTO, P_LANDS, P_TAAL, P_VAR, P_EMPHASIS,
    P_TP_LINK,
    /* the space */
    P_SP_SIZE, P_SP_DAMP, P_SP_WIDTH, P_SP_LEVEL,
    /* the shruti box (the reeds' open state and cents are in their own list below) */
    P_SH_ON, P_SH_LEVEL, P_SH_BREATH, P_SH_RATE, P_SH_BRIGHT, P_SH_BEAT, P_SH_NASAL, P_SH_ATTACK, P_SH_RELEASE,
    P_SH_DRIFT, P_SH_PAN, P_SH_SEND,
    P_SH_OPEN0, P_SH_OPEN_LAST = P_SH_OPEN0 + 24,
    P_SH_CENTS0, P_SH_CENTS_LAST = P_SH_CENTS0 + 24,
    /* the two tanpuras */
#define X(name, ...) P_TP1_##name,
    TP_LIST(X)
#undef X
#define X(name, ...) P_TP2_##name,
    TP_LIST(X)
#undef X
    /* append any new parameters here (never insert in the middle without migrating session_load in app.c) */
    P_AUTO_ACT, P_AUTO_LIFT, P_AUTO_ORDER, P_AUTO_VAR, P_AUTO_REST,
    P_COUNT
};
#define TP_BLOCK (P_TP2_ON - P_TP1_ON)
#define P_TP(which, name) (P_TP1_##name + (which) * TP_BLOCK)

extern const param_def_t PARAMS[P_COUNT];
extern float live[P_COUNT];               /* the current values: the frame side writes, the render reads */

void params_defaults(void);
/* set a value: clamped, and mirrored to the other tanpura when Link is on and the param is shared */
void params_set(int id, float v);
/* turn by n detents (fine: a tenth of a step) */
void params_turn(int id, int32_t n, int fine);
static inline float pget(int id) { return live[id]; }
static inline int pgeti(int id) { return (int)(live[id] + (live[id] >= 0 ? 0.5f : -0.5f)); }
/* the value as the screen shows it, in at most 11 characters */
void params_text(int id, char *out);
/* is a tanpura param shared under Link (0 for anything else) */
int params_shared(int id);
/* copy one tanpura's shared params onto the other (Link switched on while editing `from`) */
void params_link_copy(int from);
