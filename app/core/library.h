/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Riyaz authors */
/* The taal library (DESIGN.md Section 5.2): read-only tables compiled at build time from Bhatkhande plain text
 * (the .txt files in app/taals, decision D-2) by tools/gen_taals.py, which also checks them (vibhags add up, every fill and tihai
 * ends on sam, every bol exists). */
#pragma once
#include <stdint.h>

/* strokes: one hand action on one drum (DESIGN.md Section 3.1) */
enum { ST_NONE = -1, ST_NA, ST_TIN, ST_TUN, ST_TE, ST_RE, ST_TAS, ST_GE, ST_GHE, ST_KE, ST_KAT, NSTROKES };
#define ST_IS_BAYAN(s) ((s) >= ST_GE)

enum { BOL_REST, BOL_HOLD };              /* slot bols 0 and 1; real bols from 2 */
enum { MARK_SAM, MARK_TALI, MARK_KHALI, MARK_SAM_KHALI };
enum { LAYA_VILAMBIT, LAYA_MADHYA, LAYA_DRUT, NLAYA };

/* vel: the slot's own accent, 100 = none, 4 a dB (a fill's rise, a tihai's shape, "Dha!" in the text); the sequencer
 * adds the beat's emphasis (seq.c emphasis_db) */
#define ACCENT_NONE 100
typedef struct { uint8_t bol, vel; } slot_t;
typedef struct {
    uint16_t matras;                      /* how many matras the pattern covers */
    const uint8_t *div;                   /* slots in each matra, 1..8 */
    const slot_t *slots;                  /* in order */
} pattern_t;
typedef struct {
    pattern_t theka;                      /* matras 0 = this laya has no version */
    const uint16_t *rank;                 /* per slot: unique, higher = kept longer when intensity thins (sam highest) */
    uint16_t nstrokes;                    /* slots that sound (not rests or holds) */
} version_t;
typedef struct {
    const char *name;
    version_t laya[NLAYA];
    uint8_t nfill, ntihai;
    const pattern_t *fills, *tihais;      /* each ends with the bol on sam: its last matra is the next cycle's sam */
} variation_t;
typedef struct {
    const char *name;
    uint8_t matras, nvibhag;
    const uint8_t *vibhag_len, *vibhag_mark, *tali_no;
    const uint8_t *fill_order;            /* matras in the order intensity fills them (into the next vibhag first) */
    uint16_t vilambit_below, drut_above;  /* matras per minute (FR-52) */
    uint8_t nvar;
    const variation_t *vars;
} taal_t;
typedef struct { const char *name; int8_t dayan, bayan; } bol_t;
/* what a matra holding a bol becomes when intensity fills it: 2 or 4 strokes, the bol first */
typedef struct { uint8_t in2[2], in4[4]; } filler_t;

extern const taal_t TAALS[];
extern const uint8_t NTAALS;
extern const bol_t BOLS[];
extern const uint8_t NBOLS;
extern const filler_t FILLERS[];          /* indexed by bol */
extern const char *const STROKE_NAME[NSTROKES];

/* the version that plays at a laya: that laya's, else the nearest that exists */
const version_t *lib_version(const variation_t *v, int laya);
/* the vibhag a matra is in, and whether it starts there */
int lib_vibhag_of(const taal_t *t, int matra, int *starts);
