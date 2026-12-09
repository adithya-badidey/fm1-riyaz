/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Riyaz authors */
/* Riyaz: the UI side (DESIGN.md Section 7). Input, pages and drawing; the sound is engine.c and the instruments in
 * dsp/. Part of fm1-base's unity build, after the platform: gfx.c and announce.c are in scope. */
#include "fastmath.h"
#include "params.h"
#include "engine.h"

/* ---------------------------------------------------------------------------------------------- colours --- */
#define COL_TABLA RGB(232, 160, 48)
#define COL_TP1 RGB(60, 199, 180)
#define COL_TP2 RGB(123, 156, 255)
#define COL_SHRUTI RGB(231, 122, 181)
#define COL_PLAY RGB(91, 209, 106)
#define COL_TEXT RGB(236, 236, 236)
#define COL_LABEL RGB(138, 138, 146)
#define COL_SOFT RGB(166, 166, 173)
#define COL_RULE RGB(42, 42, 48)
#define COL_CELL RGB(28, 28, 32)
#define COL_FOOT RGB(23, 23, 26)
#define COL_BG RGB(11, 11, 13)

/* ------------------------------------------------------------------------------------------------ pages --- */
enum { INST_TABLA, INST_TP1, INST_TP2, INST_SHRUTI, INST_NONE };
enum {
    PG_HOME,
    PG_TP_STRINGS, PG_TP_PLUCK, PG_TP_JAWARI, PG_TP_SPACE,     /* for the tanpura in ui.tp */
    PG_SHRUTI, PG_SHRUTI_TONE,
    PG_SPACE,
    PG_GLOBAL, PG_GLOBAL_MIDI,
    PG_TAAL,
    PG_TABLA,
    PG_TAAL_AUTO,
    NPAGES
};
/* each page: its title, instrument, two sets of four knobs (-1 none); string and reed knobs are relative to the
 * selected one (S1 / reed 0 here, shifted when drawn and turned) */
typedef struct {
    const char *title;
    uint8_t inst;
    int16_t k[2][4];
    const char *hint;
} page_t;
#define SEL_STRING 1000                   /* knob codes for the selected string's note / octave / cents / level */
#define SEL_REED 2000                     /* the selected reed's cents, open */
static const page_t PAGES[NPAGES] = {
    [PG_HOME] = {"HOME", INST_NONE, {{P_TABLA_LEVEL, P_TP1_LEVEL, P_TP2_LEVEL, P_SH_LEVEL}, {-1, -1, -1, -1}},
                 "Hold key: edit, ARP: tabla"},
    [PG_TP_STRINGS] = {"STRINGS", INST_TP1, {{SEL_STRING + 0, SEL_STRING + 2, SEL_STRING + 3, P_TP1_CYCLE},
                                             {SEL_STRING + 1, P_TP1_NSTR, -1, -1}},
                       "Keys play note, ALGO string"},
    [PG_TP_PLUCK] = {"PLUCK", INST_TP1, {{P_TP1_ORDER, P_TP1_PAUSE, P_TP1_HUMAN, P_TP1_OFFSET}, {-1, -1, -1, -1}},
                     "ENV: next page, PLAY on/off"},
    [PG_TP_JAWARI] = {"JAWARI", INST_TP1, {{P_TP1_JAWARI, P_TP1_SETTLE, P_TP1_BRIGHT, P_TP1_DECAY},
                                           {P_TP1_BODY, P_TP1_CUTOFF, P_TP1_RESO, P_TP1_DRIFT}},
                      "SEL: body, filter, drift"},
    [PG_TP_SPACE] = {"SPACE", INST_TP1, {{P_TP1_PAN, P_TP1_WIDTH, P_TP1_SEND, P_TP1_DETUNE}, {P_TP_LINK, P_TP1_LEVEL, -1, -1}},
                     "SEL: link, level"},
    [PG_SHRUTI] = {"SHRUTI BOX", INST_SHRUTI, {{P_SH_BREATH, P_SH_RATE, P_SH_BRIGHT, P_SH_BEAT},
                                               {P_SH_LEVEL, P_SH_PAN, P_SH_SEND, SEL_REED}},
                   "ALGO reed, SEL open/close"},
    [PG_SHRUTI_TONE] = {"SHRUTI TONE", INST_SHRUTI, {{P_SH_NASAL, P_SH_ATTACK, P_SH_RELEASE, P_SH_DRIFT}, {-1, -1, -1, -1}},
                        "EDIT: next page, PLAY on/off"},
    [PG_SPACE] = {"SPACE", INST_NONE, {{P_SP_SIZE, P_SP_DAMP, P_SP_WIDTH, P_SP_LEVEL}, {P_TABLA_SEND, -1, -1, -1}},
                  "FX: reverb for every instrument"},
    [PG_GLOBAL] = {"GLOBAL", INST_NONE, {{P_SA, P_SA_CENTS, P_TEMPO, P_DAYAN}, {P_A4, P_SCHEME, P_MASTER_TRIM, -1}},
                   "REC tap tempo, GLO MIDI page"},
    [PG_GLOBAL_MIDI] = {"MIDI", INST_NONE, {{-1, -1, -1, -1}, {-1, -1, -1, -1}}, "GLO: back to Sa and tempo"},
    [PG_TAAL] = {"TAAL", INST_TABLA, {{P_HUMAN_T, P_HUMAN_V, P_EMPHASIS, P_AUTO}, {P_TABLA_LEVEL, P_TABLA_SEND, -1, -1}},
                 "SEQ: auto seq, ALGO var"},
    [PG_TABLA] = {"TABLA", INST_TABLA, {{P_TABLA_LEVEL, P_DAYAN, P_TABLA_SEND, P_EMPHASIS}, {-1, -1, -1, -1}},
                  "Keys play bols, PLAY start/stop"},
    [PG_TAAL_AUTO] = {"AUTO SEQ", INST_TABLA, {{P_AUTO, P_AUTO_ACT, P_AUTO_LIFT, P_AUTO_ORDER}, {P_AUTO_VAR, P_AUTO_REST, -1, -1}},
                      "SEQ: taal, SEL: var sw & rest"},
};

/* ------------------------------------------------------------------------------- programmable home keys --- */
enum {
    HK_NONE, HK_THEKA, HK_PRAKAR, HK_TIHAI, HK_BEDAM, HK_BUILDUP, HK_FILL,
    HK_LAGGI, HK_RELA, HK_SILENCE, HK_SAM_ONLY, HK_TEMPO, HK_AUTO, HK_CANCEL,
    NHK_ACT
};
static const char *const HK_NAME[NHK_ACT] = {
    "NONE", "THEKA", "PRAKAR", "TIHAI", "BEDAM", "BUILDUP", "MUKHDA",
    "LAGGI", "RELA", "SILENCE", "SAM ONLY", "TEMPO", "AUTO", "CANCEL"
};
typedef struct {
    uint8_t act;                          /* HK_* */
    uint8_t dur;                          /* cycles (1..8) or beats (1..16 for SILENCE) */
    uint8_t rest;                         /* post-action silence beats after Sam (0..16) */
    int8_t param;                         /* PRAKAR var 1..5, BUILDUP/TIHAI/BEDAM delta -100..+100, TEMPO 0=half 1=double */
} home_key_t;
_Static_assert(sizeof(home_key_t) == 4, "home_key_t must be 4 bytes");
static home_key_t hk[NKEYS];

static void home_keys_defaults(void)
{
    static const uint8_t W[16] = PLAT_WHITE_KEYS, B[11] = PLAT_BLACK_KEYS;
    int i;
    memset(hk, 0, sizeof hk);
    /* White keys 1..4: Damdar Tihai in 1..4 cycles (with +50 build-up on 2..4) */
    for (i = 0; i < 4; i++) {
        hk[W[i]].act = HK_TIHAI;
        hk[W[i]].dur = (uint8_t)(i + 1);
        hk[W[i]].param = 50;
    }
    /* White keys 5..16: dynamics (buildup/drop), grooves (laggi/rela), cadences (bedam/silence/sam-only) */
    hk[W[4]]  = (home_key_t){HK_BUILDUP,  1, 0,  30};  /* 1-cycle intensity lift +30 (no tihai) */
    hk[W[5]]  = (home_key_t){HK_BUILDUP,  2, 0,  50};  /* 2-cycle intensity lift +50 (no tihai) */
    hk[W[6]]  = (home_key_t){HK_BUILDUP,  2, 0, -30};  /* 2-cycle intensity drop -30 (cool-down) */
    hk[W[7]]  = (home_key_t){HK_LAGGI,    1, 0,   0};  /* 1-cycle driving laggi */
    hk[W[8]]  = (home_key_t){HK_LAGGI,    2, 0,   0};  /* 2-cycle driving laggi */
    hk[W[9]]  = (home_key_t){HK_RELA,     1, 0,   0};  /* 1-cycle flowing TiRaKiTa rela */
    hk[W[10]] = (home_key_t){HK_RELA,     2, 0,   0};  /* 2-cycle flowing TiRaKiTa rela */
    hk[W[11]] = (home_key_t){HK_BEDAM,    1, 0,  50};  /* breathless Bedam Tihai into Sam */
    hk[W[12]] = (home_key_t){HK_BEDAM,    2, 0,  50};  /* 2-cycle build into Bedam Tihai */
    hk[W[13]] = (home_key_t){HK_SILENCE,  4, 0,   0};  /* 4-beat dropout (dam) */
    hk[W[14]] = (home_key_t){HK_SAM_ONLY, 1, 0,   0};  /* 1-cycle Sam + Khali anchor */
    hk[W[15]] = (home_key_t){HK_TIHAI,    1, 4,  50};  /* Tihai landing on Sam + 4 beats silence after */
    /* Black keys 1..5: Theka & Prakars 2..5 */
    hk[B[0]] = (home_key_t){HK_THEKA, 1, 0, 0};
    for (i = 1; i < 5; i++)
        hk[B[i]] = (home_key_t){HK_PRAKAR, 1, 0, (int8_t)(i + 1)};
    /* Black keys 6..11: Mukhda fill, 8-beat Silence, Cancel, Half/Double tempo, Auto */
    hk[B[5]]  = (home_key_t){HK_FILL,     1, 0, 0};
    hk[B[6]]  = (home_key_t){HK_SILENCE,  8, 0, 0};    /* 8-beat dropout (half-cycle dam) */
    hk[B[7]]  = (home_key_t){HK_CANCEL,   1, 0, 0};
    hk[B[8]]  = (home_key_t){HK_TEMPO,    1, 0, 0};    /* 1/2x at Sam */
    hk[B[9]]  = (home_key_t){HK_TEMPO,    1, 0, 1};    /* 2x at Sam */
    hk[B[10]] = (home_key_t){HK_AUTO,     1, 0, 0};    /* toggle Auto (last black key) */
}
static const uint16_t INST_COL[5] = {COL_TABLA, COL_TP1, COL_TP2, COL_SHRUTI, COL_TEXT};

static struct {
    uint8_t page, tp, set;                /* the page, which tanpura its pages show, the knob set (SEL) */
    uint8_t string, reed;                 /* selected on the strings and shruti pages */
    uint32_t keys, btn;
    uint32_t play_t;                      /* PLAY went down (for the hold) */
    uint8_t play_held_acted;
    char msg[2][24];
    uint32_t msg_until;
    uint32_t last_draw;
    uint8_t redraw;
    uint8_t armed;                        /* which instruments a held PLAY starts: bit INST_* */
    uint8_t tihai_key;                    /* active tihai/mode key + 1 (0 = none) */
    uint32_t tihai_at;
    int8_t edit_key;                      /* Home key editor: 0..26 when editing while stopped, -1 off */
    uint8_t auto_len;                     /* remembered non-zero auto sequence length (default 4) */
    float tempo_mul;                      /* half or double tempo, waiting for the next sam (0 none) */
    uint32_t mul_cycle;
    uint32_t taps[8];                     /* REC: tap tempo */
    uint8_t ntaps;
    const char *aud_name;                 /* the bol auditioned with the tabla stopped, shown for a moment */
    uint8_t aud_bol;
    uint32_t aud_until;
    seq_state_t sq;                       /* the sequencer as of this frame */
} ui;

static int two_cores;
static tanpura_t tanpura_mem[2] PLAT_POOL;   /* the engine's big buffers, in the RAM pool on the device */
static float space_mem[ENGINE_SPACE_FLOATS] PLAT_POOL;

/* -------------------------------------------------------------------------------------------- session --- */
/* the session: (id, value) pairs (DESIGN.md Section 8), so any later Riyaz reads it */
#define SESSION_MAGIC_V1 0x315A5952u       /* "RYZ1" (171 saved params, before P_EMPHASIS at 17) */
#define SESSION_MAGIC_V2 0x325A5952u       /* "RYZ2" (172 saved params, before programmable home keys) */
#define SESSION_MAGIC 0x345A5952u          /* "RYZ4" (aligned 8-byte pv_t + 27 programmable home keys) */
typedef struct { uint16_t id, pad; float v; } pv_t;
_Static_assert(sizeof(pv_t) == 8, "pv_t must be 8 bytes");
typedef struct {
    uint32_t magic;
    uint16_t n;
    uint8_t armed, rsv;
    pv_t pv[P_COUNT];
    home_key_t hk[NKEYS];
} session_t;
static session_t ses;

static int session_save(void)
{
    int i, n = 0;
    uint32_t pv_bytes;
    ses.magic = SESSION_MAGIC;
    for (i = 0; i < P_COUNT; i++)
        if (!(PARAMS[i].flags & PF_NOSAVE)) {
            ses.pv[n].id = (uint16_t)i;
            ses.pv[n].pad = 0;
            ses.pv[n].v = live[i];
            n++;
        }
    ses.n = (uint16_t)n;
    ses.armed = ui.armed;
    pv_bytes = (uint32_t)(8 + (uint32_t)sizeof(pv_t) * (uint32_t)n);
    memcpy(((uint8_t *)&ses) + pv_bytes, hk, sizeof hk);
    return plat_store_save(OBJ_SETTINGS, &ses, pv_bytes + (uint32_t)sizeof hk);
}

static void session_load(void)
{
    int got = plat_store_load(OBJ_SETTINGS, &ses, sizeof ses), i;
    params_defaults();
    home_keys_defaults();
    ui.armed = 1u << INST_TABLA | 1u << INST_TP1 | 1u << INST_TP2;
    if (got >= 8 &&
        (ses.magic == SESSION_MAGIC || ses.magic == SESSION_MAGIC_V2 ||
         (ses.magic == SESSION_MAGIC_V1 && ses.n == 171u)) &&
        8 + (int)sizeof(pv_t) * (int)ses.n <= got) {
        int v1 = ses.magic == SESSION_MAGIC_V1;
        int pv_bytes = 8 + (int)sizeof(pv_t) * (int)ses.n;
        for (i = 0; i < ses.n; i++) {
            uint16_t id = ses.pv[i].id;
            if (v1 && id >= 17u)
                id++;
            if (id < P_COUNT && ses.pv[i].v == ses.pv[i].v)   /* (unknown ids and NaN skipped) */
                params_set(id, ses.pv[i].v);
        }
        ui.armed = ses.armed;
        if (ses.magic == SESSION_MAGIC && pv_bytes + (int)sizeof hk <= got) {
            memcpy(hk, ((const uint8_t *)&ses) + pv_bytes, sizeof hk);
            for (i = 0; i < NKEYS; i++)
                if (hk[i].act >= NHK_ACT)
                    hk[i].act = HK_NONE;
        }
    }
    /* power-on: everything stopped (FR-1) */
    live[P_TP1_ON] = live[P_TP2_ON] = live[P_SH_ON] = live[P_TABLA_ON] = 0.0f;
}

/* ------------------------------------------------------------------------------------------- platform --- */
void app_init(void)
{
    memset(&ui, 0, sizeof ui);               /* (a restart starts on Home: the simulator's reboot keeps RAM) */
    ui.edit_key = -1;
    ui.auto_len = 4;
    session_load();
    if (pgeti(P_AUTO) > 0)
        ui.auto_len = (uint8_t)pgeti(P_AUTO);
    two_cores = plat_cpu2_set(1) == 0;
    {
        uint32_t len = 0;
        const uint8_t *res = plat_res(&len);
        engine_init(two_cores, tanpura_mem, space_mem, res, len);
    }
    seq_post(SQ_TAAL, (int16_t)(pgeti(P_TAAL) % NTAALS));
    seq_post(SQ_VAR, (int16_t)pgeti(P_VAR));
}

void app_render(int32_t *lr, uint32_t n, uint32_t master_q12) { engine_render(lr, n, master_q12); }
void app_panic(void) { engine_panic(); }

int app_file_busy(void) { return pgeti(P_TP1_ON) || pgeti(P_TP2_ON) || pgeti(P_SH_ON) || pgeti(P_TABLA_ON); }
int app_backup_playing(void) { return app_file_busy(); }
void app_backup_flush(void) { session_save(); }
void app_backup_hold(int on) { (void)on; }   /* (the session is saved only when SAVE is pressed) */
void app_backup_restored(void)
{
    session_load();
    seq_post(SQ_TAAL, (int16_t)(pgeti(P_TAAL) % NTAALS));
    seq_post(SQ_VAR, (int16_t)pgeti(P_VAR));
    ui.redraw = 1;
}

void app_file_changed(uint32_t obj)
{
    if (obj == OBJ_SETTINGS) {
        session_load();
        ui.redraw = 1;
    }
}

/* ---------------------------------------------------------------------------------------------- text --- */
static void text_cat(char *d, const char *s)
{
    while (*d)
        d++;
    while (*s)
        *d++ = *s++;
    *d = 0;
}

static void text_cat_u32(char *d, uint32_t v)
{
    char t[12];
    int n = 0;
    while (*d)
        d++;
    do
        t[n++] = (char)('0' + v % 10u);
    while ((v /= 10u) && n < 11);
    while (n)
        *d++ = t[--n];
    *d = 0;
}

void app_say(const char *a, const char *b)
{
    uint32_t i;
    char t[48];
    for (i = 0; i < 23u && a && a[i]; i++)
        ui.msg[0][i] = a[i];
    ui.msg[0][i] = 0;
    for (i = 0; i < 23u && b && b[i]; i++)
        ui.msg[1][i] = b[i];
    ui.msg[1][i] = 0;
    ui.msg_until = plat_ms() + 1300u;
    ui.redraw = 1;
    if (ann_on()) {
        t[0] = 0;
        text_cat(t, ui.msg[0]);
        if (ui.msg[1][0]) {
            text_cat(t, " ");
            text_cat(t, ui.msg[1]);
        }
        ann_say(t, 0, ANN_NOW);
    }
}

/* ---------------------------------------------------------------------------------------------- knobs --- */
static int page_tp_shift(void) { return ui.tp * TP_BLOCK; }

/* the param a knob turns on this page (-1 none) */
static int knob_param(int k)
{
    const page_t *p = &PAGES[ui.page];
    int code = p->k[ui.set][k];
    if (code < 0)
        return -1;
    if (code >= SEL_REED)
        return P_SH_CENTS0 + ui.reed;
    if (code >= SEL_STRING)
        return P_TP(ui.tp, S1_SW) + 4 * ui.string + (code - SEL_STRING);
    if (code >= P_TP1_ON && code < P_TP2_ON)
        return code + page_tp_shift();
    return code;
}

static int inst_of_page(void)
{
    int i = PAGES[ui.page].inst;
    return i == INST_TP1 ? INST_TP1 + ui.tp : i;
}
static int inst_on_param(int inst)
{
    return inst == INST_TP1 ? P_TP1_ON : inst == INST_TP2 ? P_TP2_ON : inst == INST_SHRUTI ? P_SH_ON : P_TABLA_ON;
}

/* -------------------------------------------------------------------------------------------- actions --- */
static void go(int page)
{
    ui.page = (uint8_t)page;
    ui.set = 0;
    ui.edit_key = -1;
    ui.redraw = 1;
}

/* a page button: open its first page, or the next one if already there */
static void page_button(int b)
{
    switch (b) {
    case B_HOME: go(PG_HOME); break;
    case B_ENV:
    case B_LFO: {
        int w = b == B_LFO;
        if (ui.tp == w && ui.page >= PG_TP_STRINGS && ui.page <= PG_TP_SPACE)
            go(ui.page == PG_TP_SPACE ? PG_TP_STRINGS : ui.page + 1);
        else {
            ui.tp = (uint8_t)w;
            if (ui.string >= pgeti(P_TP(w, NSTR)))
                ui.string = 0;
            go(PG_TP_STRINGS);
        }
        break;
    }
    case B_EDIT: go(ui.page == PG_SHRUTI ? PG_SHRUTI_TONE : PG_SHRUTI); break;
    case B_FX: go(PG_SPACE); break;
    case B_GLO:
        if (ui.page == PG_GLOBAL) {
            char m[24] = "";
            go(PG_GLOBAL_MIDI);
            text_cat_u32(m, plat_cpu_pct());
            text_cat(m, "% XRUN ");
            text_cat_u32(m, plat_xruns());
            app_say("CPU", m);
        } else {
            go(PG_GLOBAL);
        }
        break;
    case B_SEQ: go(ui.page == PG_TAAL ? PG_TAAL_AUTO : PG_TAAL); break;
    case B_ARP: go(PG_TABLA); break;
    default: break;
    }
}

static void set_inst(int inst, int on)
{
    static const char *const NAME[4] = {"TABLA", "TANPURA 1", "TANPURA 2", "SHRUTI BOX"};
    if (inst >= INST_NONE)
        return;
    if (inst == INST_TABLA) {             /* the tabla is the sequencer: a start begins on sam, a stop ends on it */
        if (on) {
            seq_post(SQ_START, 0);
            ui.armed |= 1u << INST_TABLA;
            app_say("TABLA", "FROM SAM");
        } else {
            seq_post(SQ_STOP, 0);
            app_say("TABLA", ui.sq.stopping ? "STOPPED" : "ENDS ON SAM");
        }
        return;
    }
    params_set(inst_on_param(inst), (float)on);
    if (on)
        ui.armed |= (uint8_t)(1u << inst);
    app_say(NAME[inst], on ? "ON" : "OFF");
}

static void play_press(void)
{
    int inst = inst_of_page();
    if (inst == INST_NONE)
        inst = INST_TABLA;
    if (inst == INST_TABLA)               /* playing: one press ends on sam, two stop at once (seq.c) */
        set_inst(INST_TABLA, !ui.sq.playing);
    else
        set_inst(inst, !pgeti(inst_on_param(inst)));
}

/* PLAY held: everything that was armed starts, or everything stops */
static void play_hold(void)
{
    int i, any = 0;
    for (i = 0; i < INST_NONE; i++)
        any |= pgeti(inst_on_param(i));
    any |= ui.sq.playing;
    for (i = 1; i < INST_NONE; i++)
        params_set(inst_on_param(i), (float)(!any && (ui.armed >> i & 1u)));
    if (any)
        seq_post(SQ_STOP_NOW, 0);
    else if (ui.armed & 1u)
        seq_post(SQ_START, 0);
    app_say(any ? "ALL" : "START", any ? "STOPPED" : "ALL");
}

static void sa_step(int d)
{
    char t[12];
    params_turn(P_SA, d, 0);
    params_text(P_SA, t);
    app_say("SA", t);
}

static void sel_press(void)
{
    if (ui.page == PG_HOME && ui.edit_key >= 0) {
        ui.edit_key = -1;
    } else if (ui.page == PG_SHRUTI && ui.set == 0) {          /* SEL opens or closes the outlined reed */
        int id = P_SH_OPEN0 + ui.reed;
        params_set(id, (float)!pgeti(id));
    } else if (PAGES[ui.page].k[1][0] >= 0) {
        ui.set ^= 1u;
    }
    ui.redraw = 1;
}

static void algo_turn(int32_t e)
{
    if (ui.page == PG_TP_STRINGS) {
        int ns = pgeti(P_TP(ui.tp, NSTR));
        ui.string = (uint8_t)clamp((int32_t)ui.string + e, 0, ns - 1);
    } else if (ui.page == PG_SHRUTI) {
        ui.reed = (uint8_t)clamp((int32_t)ui.reed + e, 0, 24);
    } else if (ui.page == PG_HOME) {
        params_turn(P_INTENSITY, e, 0);
    } else if (ui.page == PG_TAAL) {
        int nv = TAALS[pgeti(P_TAAL) % NTAALS].nvar;
        params_set(P_VAR, (float)clamp(pgeti(P_VAR) + e, 0, nv - 1));
        seq_post(SQ_VAR, (int16_t)pgeti(P_VAR));
    }
    ui.redraw = 1;
}

static void preset_turn(int32_t e)
{
    if (ui.page == PG_TAAL) {             /* another taal: from its sam if playing (Q-30: only on this page) */
        params_set(P_TAAL, (float)clamp(pgeti(P_TAAL) + e, 0, NTAALS - 1));
        params_set(P_VAR, 0);
        seq_post(SQ_TAAL, (int16_t)pgeti(P_TAAL));
        ui.redraw = 1;
    }
}

/* ------------------------------------------------------------------------------------- the live keys --- */
static const uint8_t WK[16] = PLAT_WHITE_KEYS, BK[11] = PLAT_BLACK_KEYS;
static int white_index(uint32_t k) { int i; for (i = 0; i < 16; i++) if (WK[i] == k) return i; return -1; }
static int black_index(uint32_t k) { int i; for (i = 0; i < 11; i++) if (BK[i] == k) return i; return -1; }

/* the bol palette when stopped (Q-20): black keys the core eleven, white keys the rest and groups */
static const char *const PAL_BLACK[11] = {"DHA", "DHIN", "DHI", "TA", "TIN", "TUN", "GE", "GHE", "KE", "TI", "RE"};
static const char *const PAL_WHITE[16] = {"DHET", "KAT", "TIT", "TA", "NA", "TE", "GE", "GIN", "KRAN", "DHAGE",
                                          "TITA", "TIRAKITA", "KITATAKA", "DHATI", "GHEN", "TAS"};
static int bol_named(const char *n)
{
    int i, j;
    for (i = 0; i < NBOLS; i++) {
        for (j = 0; n[j] && BOLS[i].name[j] == n[j]; j++)
            ;
        if (!BOLS[i].name[j] && (!n[j] || j >= 2))   /* a group shows its first bol (DHAGE: DHA) */
            return i;
    }
    return 2;
}

static void text_cat_s32(char *d, int32_t v)
{
    if (v > 0) text_cat(d, "+");
    else if (v < 0) { text_cat(d, "-"); v = -v; }
    text_cat_u32(d, (uint32_t)v);
}

static void hk_turn(home_key_t *h, int knob, int32_t e)
{
    if (knob == 0) {
        int old = h->act, a = clamp((int32_t)h->act + e, 0, NHK_ACT - 1);
        h->act = (uint8_t)a;
        if (h->act == HK_SILENCE && h->dur == 0) h->dur = 4;
        else if (h->act != HK_SILENCE && (h->dur < 1 || h->dur > 8)) h->dur = 1;
        if (h->act == HK_PRAKAR && (h->param < 1 || h->param > 5)) h->param = 2;
        if ((h->act == HK_BUILDUP || h->act == HK_TIHAI || h->act == HK_BEDAM) &&
            old != HK_BUILDUP && old != HK_TIHAI && old != HK_BEDAM)
            h->param = 50;
        if (h->act == HK_TEMPO && (h->param < 0 || h->param > 1)) h->param = 0;
    } else if (knob == 1) {
        int hi = h->act == HK_SILENCE ? 16 : 8;
        h->dur = (uint8_t)clamp((int32_t)(h->dur ? h->dur : 1) + e, 1, hi);
    } else if (knob == 2) {
        h->rest = (uint8_t)clamp((int32_t)h->rest + e, 0, 16);
    } else if (knob == 3) {
        if (h->act == HK_PRAKAR)
            h->param = (int8_t)clamp((int32_t)(h->param ? h->param : 1) + e, 1, 5);
        else if (h->act == HK_BUILDUP || h->act == HK_TIHAI || h->act == HK_BEDAM)
            h->param = (int8_t)clamp((int32_t)h->param + e * 5, -100, 100);
        else if (h->act == HK_TEMPO)
            h->param = (int8_t)clamp((int32_t)h->param + e, 0, 1);
    }
}

static void live_key(uint32_t k)          /* tabla playing: trigger this key's configured accompaniment action */
{
    const home_key_t *h;
    char t[20];
    if (k >= NKEYS)
        return;
    h = &hk[k];
    t[0] = 0;
    switch (h->act) {
    case HK_NONE:
        return;
    case HK_THEKA:
    case HK_PRAKAR: {
        const taal_t *ta = &TAALS[ui.sq.taal % NTAALS];
        int v = h->act == HK_THEKA ? 0 : (h->param > 0 ? (int)h->param - 1 : 1);
        if (v < ta->nvar) {
            params_set(P_VAR, (float)v);
            seq_post(SQ_VAR, (int16_t)v);
            seq_post(SQ_POST_REST, (int16_t)h->rest);
            app_say(ta->vars[v].name, "AT SAM");
        } else {
            app_say("NO VARIATION", "");
        }
        break;
    }
    case HK_TIHAI:
    case HK_BEDAM: {
        int n = h->dur < 1 ? 1 : h->dur > 8 ? 8 : h->dur;
        int enc = (int)clamp((int32_t)h->param, -100, 100) + 128;
        if (ui.tihai_key == k + 1u) {
            seq_post(SQ_CANCEL, 0);
            ui.tihai_key = 0;
            app_say(HK_NAME[h->act], "CANCELLED");
        } else {
            seq_post(h->act == HK_BEDAM ? SQ_BEDAM_IN : SQ_TIHAI_IN, (int16_t)((enc << 8) | n));
            seq_post(SQ_POST_REST, (int16_t)h->rest);
            ui.tihai_key = (uint8_t)(k + 1u);
            ui.tihai_at = plat_ms();
            if (n == 1)
                text_cat(t, "AT SAM");
            else {
                text_cat(t, "IN ");
                text_cat_u32(t, (uint32_t)n);
            }
            app_say(HK_NAME[h->act], t);
        }
        break;
    }
    case HK_BUILDUP: {
        int n = h->dur < 1 ? 1 : h->dur > 8 ? 8 : h->dur;
        int enc = (int)clamp((int32_t)h->param, -100, 100) + 128;
        if (ui.tihai_key == k + 1u) {
            seq_post(SQ_CANCEL, 0);
            ui.tihai_key = 0;
            app_say("BUILDUP", "CANCELLED");
        } else {
            seq_post(SQ_BUILDUP, (int16_t)((n << 8) | enc));
            seq_post(SQ_POST_REST, (int16_t)h->rest);
            ui.tihai_key = (uint8_t)(k + 1u);
            ui.tihai_at = plat_ms();
            text_cat_u32(t, (uint32_t)n);
            text_cat(t, n == 1 ? " CYCLE" : " CYCLES");
            app_say("BUILDUP", t);
        }
        break;
    }
    case HK_FILL:
        seq_post(SQ_FILL, 0);
        seq_post(SQ_POST_REST, (int16_t)h->rest);
        app_say("MUKHDA", "INTO SAM");
        break;
    case HK_LAGGI:
    case HK_RELA:
    case HK_SAM_ONLY: {
        int n = h->dur < 1 ? 1 : h->dur > 8 ? 8 : h->dur;
        uint8_t cmd = h->act == HK_LAGGI ? SQ_LAGGI : h->act == HK_RELA ? SQ_RELA : SQ_SAM_ONLY;
        if (ui.tihai_key == k + 1u) {
            seq_post(SQ_CANCEL, 0);
            ui.tihai_key = 0;
            app_say(HK_NAME[h->act], "CANCELLED");
        } else {
            seq_post(cmd, (int16_t)n);
            seq_post(SQ_POST_REST, (int16_t)h->rest);
            ui.tihai_key = (uint8_t)(k + 1u);
            ui.tihai_at = plat_ms();
            text_cat_u32(t, (uint32_t)n);
            text_cat(t, n == 1 ? " CYCLE" : " CYCLES");
            app_say(HK_NAME[h->act], t);
        }
        break;
    }
    case HK_SILENCE: {
        int b = h->dur < 1 ? 4 : h->dur > 16 ? 16 : h->dur;
        seq_post(SQ_SILENCE, (int16_t)b);
        text_cat_u32(t, (uint32_t)b);
        text_cat(t, b == 1 ? " BEAT" : " BEATS");
        app_say("SILENCE", t);
        break;
    }
    case HK_TEMPO:
        ui.tempo_mul = h->param ? 2.0f : 0.5f;
        ui.mul_cycle = ui.sq.cycle;
        app_say(h->param ? "DOUBLE TEMPO" : "HALF TEMPO", "AT SAM");
        break;
    case HK_AUTO:
        if (pgeti(P_AUTO)) {
            ui.auto_len = (uint8_t)pgeti(P_AUTO);
            params_set(P_AUTO, 0.0f);
            app_say("AUTO", "OFF");
        } else {
            int n = ui.auto_len >= 1 && ui.auto_len <= 16 ? ui.auto_len : 4;
            params_set(P_AUTO, (float)n);
            text_cat(t, "EVERY ");
            text_cat_u32(t, (uint32_t)n);
            app_say("AUTO", t);
        }
        break;
    case HK_CANCEL:
        seq_post(SQ_CANCEL, 0);
        ui.tihai_key = 0;
        ui.tempo_mul = 0.0f;
        app_say("CANCELLED", "");
        break;
    default:
        break;
    }
}

static int ryz_str_eq(const char *a, const char *b)   /* (no C library on the FM-1) */
{
    while (*a && *a == *b)
        a++, b++;
    return *a == *b;
}

/* a group plays as one matra at the current tempo, its bols evenly inside it */
static const struct { const char *name; const char *bols[4]; } GROUPS[] = {
    {"DHAGE", {"DHA", "GE"}}, {"TITA", {"TI", "TA"}}, {"TIRAKITA", {"TI", "RA", "KI", "TA"}},
    {"KITATAKA", {"KI", "TA", "TA", "KA"}}, {"DHATI", {"DHA", "TI"}}};

static void audition(uint32_t k)
{
    int b = black_index(k), w = white_index(k), g, i;
    ui.aud_name = b >= 0 ? PAL_BLACK[b] : PAL_WHITE[w < 0 ? 0 : w];
    ui.aud_bol = (uint8_t)bol_named(ui.aud_name);
    for (g = 0; g < (int)(sizeof GROUPS / sizeof GROUPS[0]); g++)
        if (ryz_str_eq(GROUPS[g].name, ui.aud_name))
            break;
    if (g < (int)(sizeof GROUPS / sizeof GROUPS[0])) {
        int n = 0;
        uint32_t spm = (uint32_t)(44100.0f * 60.0f / pget(P_TEMPO));
        while (n < 4 && GROUPS[g].bols[n])
            n++;
        for (i = 0; i < n; i++)
            engine_audition((uint8_t)bol_named(GROUPS[g].bols[i]), i ? 90 : 110, spm * (uint32_t)i / (uint32_t)n);
    } else {
        engine_audition(ui.aud_bol, 110, 0);
    }
    ui.aud_until = plat_ms() + 1000u;
    ui.redraw = 1;
}

static void tap_tempo(void)
{
    uint32_t now = plat_ms();
    if (ui.ntaps) {
        uint32_t dt = now - ui.taps[(ui.ntaps - 1u) & 7u];
        if (dt < 140u)                        /* ignore switch bounce */
            return;
        if (dt > 3500u)                       /* start a fresh tap train (supports slow vilambit too) */
            ui.ntaps = 0;
    }
    ui.taps[ui.ntaps & 7u] = now;
    ui.ntaps++;
    if (ui.ntaps == 1u) {
        app_say("TAP TEMPO", "TAP AGAIN");
    } else {
        uint32_t n = ui.ntaps < 5u ? ui.ntaps : 5u, first = ui.taps[(ui.ntaps - n) & 7u];
        float ms = (float)(now - first) / (float)(n - 1u);
        char t[12];
        params_set(P_TEMPO, 60000.0f / ms);
        params_text(P_TEMPO, t);
        app_say("TAP TEMPO", t);
    }
}

static void key_down(uint32_t k)
{
    /* TABLA page (ARP): all 27 keys always play tabla bols & phrases */
    if (ui.page == PG_TABLA) {
        audition(k);
        return;
    }
    /* tanpura pages: the 27 keys (F3..G5) play the tanpura at the pressed note */
    if (ui.page >= PG_TP_STRINGS && ui.page <= PG_TP_SPACE) {
        static const char *const NOTE[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
        int midi = 53 + (int)k, diff = midi - pgeti(P_SA);
        int sw = ((diff % 12) + 12) % 12, oc = (diff - sw) / 12;
        uint8_t vel = touch_vel(k);
        char nt[8] = "", swt[8] = "";
        char oct_ch[2] = {(char)('0' + (midi / 12 - 1)), 0};
        engine_tanpura_key(ui.tp, (int8_t)sw, (int8_t)oc, vel ? vel : 100u);
        text_cat(nt, NOTE[midi % 12]);
        text_cat(nt, oct_ch);
        text_cat(swt, SWARA_NAME[sw]);
        if (oc < 0)
            text_cat(swt, ".");
        else if (oc > 0)
            text_cat(swt, "'");
        app_say(nt, swt);
        return;
    }
    /* the shruti box's page: keys open and close reeds (Q-33); the 27 keys from F3, the first 25 are the reeds */
    if ((ui.page == PG_SHRUTI || ui.page == PG_SHRUTI_TONE) && k < 25u) {
        int id = P_SH_OPEN0 + (int)k;
        params_set(id, (float)!pgeti(id));
        ui.reed = (uint8_t)k;
        ui.redraw = 1;
        return;
    }
    if (ui.sq.playing) {
        live_key(k);
        return;
    }
    /* HOME while stopped: pressing any key selects it for editing its live action */
    if (ui.page == PG_HOME) {
        ui.edit_key = (int8_t)k;
        ui.redraw = 1;
        return;
    }
    audition(k);
}

static void input(void)
{
    uint32_t keys, btn = plat_buttons(), k, now = plat_ms();
    int32_t e;
    int fine;
    touch_poll();
    keys = touch_keys();
    for (k = 0; k < NKEYS; k++)
        if ((keys >> k & 1u) && !(ui.keys >> k & 1u))
            key_down(k);
    /* Home key editor: active only while holding a key on Home with the tabla stopped */
    if (ui.page == PG_HOME && !ui.sq.playing) {
        if (ui.edit_key >= 0 && !(keys >> (uint32_t)ui.edit_key & 1u)) {
            ui.edit_key = -1;
            for (k = 0; k < NKEYS; k++)
                if (keys >> k & 1u) {
                    ui.edit_key = (int8_t)k;
                    break;
                }
            ui.redraw = 1;
        }
    } else if (ui.edit_key >= 0) {
        ui.edit_key = -1;
        ui.redraw = 1;
    }
    fine = (btn >> B_SEL) & 1u;
    for (k = 0; k < NB; k++) {
        uint32_t bit = 1u << k;
        if (!(btn & bit) || (ui.btn & bit))
            continue;
        switch (k) {
        case B_HOME: case B_ENV: case B_LFO: case B_EDIT: case B_FX: case B_GLO: case B_SEQ: case B_ARP:
            page_button((int)k);
            break;
        case B_PLAY:
            ui.play_t = now;
            ui.play_held_acted = 0;
            break;
        case B_OCTDN: sa_step(-1); break;
        case B_OCTUP: sa_step(1); break;
        case B_SEL: sel_press(); break;
        case B_REC: tap_tempo(); break;
        case B_SAVE:
            app_say("SAVE", session_save() == 0 ? "DONE" : "FAILED");
            break;
        default: break;
        }
    }
    /* PLAY: a press acts on release; held 600 ms, everything */
    if (btn >> B_PLAY & 1u) {
        if (!ui.play_held_acted && now - ui.play_t >= 600u) {
            ui.play_held_acted = 1;
            play_hold();
        }
    } else if (ui.btn >> B_PLAY & 1u) {
        if (!ui.play_held_acted)
            play_press();
    }
    for (k = 0; k < NE; k++) {
        if ((e = plat_enc((int)k)) == 0)
            continue;
        ui.redraw = 1;
        if (k == EN_SELECT) {
            params_turn(P_TEMPO, e, 0);
            if (ui.page != PG_HOME && ui.page != PG_TAAL && ui.page != PG_GLOBAL) {
                char t[12];
                params_text(P_TEMPO, t);
                app_say("TEMPO", t);
            }
        }
        else if (k == EN_ALGO)
            algo_turn(e);
        else if (k == EN_PRESET)
            preset_turn(e);
        else if (k >= EN_K1) {
            if (ui.page == PG_HOME && !ui.sq.playing && ui.edit_key >= 0) {
                hk_turn(&hk[ui.edit_key], (int)(k - EN_K1), e);
            } else {
                int id = knob_param((int)(k - EN_K1));
                if (id >= 0)
                    params_turn(id, e, fine);
                if (id == P_TP1_NSTR || id == P_TP2_NSTR)
                    ui.string = (uint8_t)clamp(ui.string, 0, pgeti(id) - 1);
                if (id == P_TP_LINK && pgeti(P_TP_LINK))
                    params_link_copy(ui.tp);
                if (id == P_AUTO && pgeti(P_AUTO) > 0)
                    ui.auto_len = (uint8_t)pgeti(P_AUTO);
            }
        }
    }
    if (keys != ui.keys || btn != ui.btn)
        ui.redraw = 1;
    ui.keys = keys;
    ui.btn = btn;
    {
        uint32_t lit = 0, lk = 0;
        int inst = inst_of_page();
        if (inst != INST_NONE && pgeti(inst_on_param(inst)))
            lit |= 1u << B_PLAY;
        else if ((inst == INST_NONE || inst == INST_TABLA) && ui.sq.playing)
            lit |= 1u << B_PLAY;
        if ((ui.ntaps && now - ui.taps[(ui.ntaps - 1u) & 7u] < 2500u) || (ui.sq.playing && ui.sq.frac < 0.15f))
            lit |= 1u << B_REC;
        if (ui.page >= PG_TP_STRINGS && ui.page <= PG_TP_SPACE) {
            int sa = pgeti(P_SA);
            for (k = 0; k < NKEYS; k++)
                if ((((53 + (int)k - sa) % 12) + 12) % 12 == 0)
                    lk |= 1u << k;
        } else if (ui.page == PG_SHRUTI || ui.page == PG_SHRUTI_TONE) {
            for (k = 0; k < 25u; k++)
                if (pgeti(P_SH_OPEN0 + (int)k))
                    lk |= 1u << k;
        } else if (ui.page == PG_HOME && !ui.sq.playing && ui.edit_key >= 0) {
            lk |= 1u << (uint32_t)ui.edit_key;
        } else if (ui.page == PG_TABLA) {
            lk = 0;
        } else if (ui.sq.playing) {
            if (ui.tihai_key > 0 && ui.tihai_key <= NKEYS)
                lk |= 1u << (uint32_t)(ui.tihai_key - 1u);
            lk |= 1u << WK[ui.sq.matra % 16u];      /* all 16 white keys: beat playhead (1..16) */
            if (ui.sq.var < 5u)
                lk |= 1u << BK[ui.sq.var];
            if (pgeti(P_AUTO))
                for (k = 0; k < NKEYS; k++)
                    if (hk[k].act == HK_AUTO)
                        lk |= 1u << k;
        }
        plat_glow(1);
        plat_leds(btn | lit, keys | lk);
    }
}

void app_input_only(void) { input(); }

/* ----------------------------------------------------------------------------------------------- drawing --- */
/* the screen is drawn in two bands of 120 rows (the canvas holds 240 x 144) */
#define BAND 120

static void txt(int32_t x, int32_t y, const felucca_font_t *f, const char *s, uint16_t c) { cv_text(x, y, f, s, c); }
static void txt_r(int32_t xr, int32_t y, const felucca_font_t *f, const char *s, uint16_t c)
{
    cv_text(xr - text_w(f, s), y, f, s, c);
}
static void txt_c(int32_t xc, int32_t y, const felucca_font_t *f, const char *s, uint16_t c)
{
    cv_text(xc - text_w(f, s) / 2, y, f, s, c);
}
static void box(int32_t x, int32_t y, int32_t w, int32_t h, uint16_t c)   /* an outline */
{
    cv_rect(x, y, w, 1, c);
    cv_rect(x, y + h - 1, w, 1, c);
    cv_rect(x, y, 1, h, c);
    cv_rect(x + w - 1, y, 1, h, c);
}
static void disc(int32_t cx, int32_t cy, int32_t r, uint16_t c)
{
    int32_t y;
    for (y = -r; y <= r; y++) {
        int32_t w = (int32_t)fm_sqrtf((float)(r * r - y * y));
        cv_rect(cx - w, cy + y, 2 * w + 1, 1, c);
    }
}
static void draw_ring(int32_t cx, int32_t cy, int32_t r, uint16_t c)
{
    int32_t i;
    for (i = 0; i < 8 * r; i++) {
        float a = (float)i * (6.2831853f / (8.0f * (float)r));
        cv_pset(cx + (int32_t)(fm_cosf(a) * (float)r + 0.5f), cy + (int32_t)(fm_sinf(a) * (float)r + 0.5f), c);
    }
}
static uint16_t dim(uint16_t c, float k)   /* a colour toward black */
{
    uint32_t r = (c >> 11) & 31u, g = (c >> 5) & 63u, b = c & 31u;
    k = fm_clampf(k, 0.0f, 1.0f);
    return (uint16_t)(((uint32_t)((float)r * k) << 11) | ((uint32_t)((float)g * k) << 5) | (uint32_t)((float)b * k));
}

static void chips(int32_t xr)            /* one per instrument: filled when playing, an outline when off */
{
    int i;
    for (i = 3; i >= 0; i--) {
        int32_t x = xr - 8 - (3 - i) * 12;
        if (pgeti(inst_on_param(i)))
            cv_rect(x, 8, 8, 8, INST_COL[i]);
        else
            box(x, 8, 8, 8, INST_COL[i]);
    }
}

static void header(const char *title, uint16_t col, const char *right)
{
    uint32_t now = plat_ms();
    if (now < ui.msg_until) {
        int32_t x = cv_text(8, 4, &FONT_B, ui.msg[0], COL_TEXT);
        cv_text(x + 8, 4, &FONT_B, ui.msg[1], col == COL_TEXT ? COL_TABLA : col);
    } else {
        txt(8, 4, &FONT_B, title, col);
        if (right)
            txt_r(232, 6, &FONT_XS, right, COL_LABEL);
    }
    cv_rect(0, 24, 240, 1, COL_RULE);
}

/* the knob strip (y 182..219) and the footer (222..239), in the lower band's coordinates */
static void strip_and_footer(uint16_t col)
{
    int k;
    const page_t *p = &PAGES[ui.page];
    if (ui.page == PG_HOME && !ui.sq.playing && ui.edit_key >= 0) {
        const home_key_t *h = &hk[ui.edit_key];
        for (k = 0; k < 4; k++) {
            int32_t x = k * 60 + 5, bar = 0;
            const char *lab = "";
            char val[16] = "";
            if (k == 0) {
                lab = "ACTION";
                text_cat(val, HK_NAME[h->act % NHK_ACT]);
                bar = (int32_t)(50u * h->act / (NHK_ACT - 1u));
            } else if (k == 1 && (h->act == HK_TIHAI || h->act == HK_BEDAM || h->act == HK_BUILDUP ||
                                  h->act == HK_LAGGI || h->act == HK_RELA || h->act == HK_SAM_ONLY ||
                                  h->act == HK_SILENCE)) {
                int hi = h->act == HK_SILENCE ? 16 : 8;
                int v = h->dur < 1 ? 1 : h->dur > hi ? hi : h->dur;
                lab = h->act == HK_SILENCE ? "BEATS" : "CYCLES";
                text_cat_u32(val, (uint32_t)v);
                bar = (int32_t)(50 * v / hi);
            } else if (k == 2 && h->act != HK_NONE && h->act != HK_SILENCE && h->act != HK_TEMPO &&
                       h->act != HK_AUTO && h->act != HK_CANCEL) {
                lab = "SILENCE";
                text_cat_u32(val, h->rest);
                if (h->rest) text_cat(val, " b");
                bar = (int32_t)(50u * h->rest / 16u);
            } else if (k == 3) {
                if (h->act == HK_PRAKAR) {
                    int v = h->param < 1 ? 1 : h->param > 5 ? 5 : h->param;
                    lab = "VAR";
                    text_cat_u32(val, (uint32_t)v);
                    bar = (int32_t)(50 * v / 5);
                } else if (h->act == HK_BUILDUP || ((h->act == HK_TIHAI || h->act == HK_BEDAM) && h->dur >= 2)) {
                    int dl = (int)clamp((int32_t)h->param, -100, 100);
                    lab = "INTENS";
                    text_cat_s32(val, dl);
                    bar = (int32_t)(50 * (dl + 100) / 200);
                } else if (h->act == HK_TEMPO) {
                    lab = "SHIFT";
                    text_cat(val, h->param ? "2x" : "1/2x");
                    bar = h->param ? 50 : 25;
                }
            }
            if (!lab[0])
                continue;
            txt(x, 182 - BAND, &FONT_XS, lab, COL_LABEL);
            txt(x, 195 - BAND, &FONT_B, val, COL_TEXT);
            cv_rect(x, 214 - BAND, 50, 3, COL_RULE);
            cv_rect(x, 214 - BAND, bar, 3, COL_TABLA);
        }
        cv_rect(0, 222 - BAND, 240, 18, COL_FOOT);
        txt(8, 225 - BAND, &FONT_XS, "Release key when done", COL_LABEL);
        return;
    }
    for (k = 0; k < 4; k++) {
        int id = knob_param(k);
        int32_t x = k * 60 + 5;
        char t[16];
        if (id < 0)
            continue;
        {
            static const char *const HOME_LABEL[4] = {"TABLA", "TANP 1", "TANP 2", "SHRUTI"};
            txt(x, 182 - BAND, &FONT_XS, ui.page == PG_HOME ? HOME_LABEL[k] : PARAMS[id].label, COL_LABEL);
        }
        params_text(id, t);
        txt(x, 195 - BAND, &FONT_B, t, COL_TEXT);
        cv_rect(x, 214 - BAND, 50, 3, COL_RULE);
        cv_rect(x, 214 - BAND, (int32_t)(50.0f * (live[id] - PARAMS[id].min) / (PARAMS[id].max - PARAMS[id].min)), 3,
                col);
    }
    cv_rect(0, 222 - BAND, 240, 18, COL_FOOT);
    txt(8, 225 - BAND, &FONT_XS, p->hint, COL_LABEL);
    if (p->k[1][0] >= 0) {                    /* two dots: the knob set */
        cv_rect(222, 229 - BAND, 5, 5, ui.set == 0 ? COL_TEXT : RGB(74, 74, 82));
        cv_rect(229, 229 - BAND, 5, 5, ui.set == 1 ? COL_TEXT : RGB(74, 74, 82));
    }
}

static void title_for(char *t)
{
    const page_t *p = &PAGES[ui.page];
    t[0] = 0;
    if (p->inst == INST_TP1)
        text_cat(t, ui.tp ? "TANPURA 2" : "TANPURA 1");
    else
        text_cat(t, p->title);
}

/* ---- the pictures, page by page; y in screen rows, drawn into whichever band is current (cv_band) ---- */
/* the bol's name as written in Bhatkhande text: "Dha", "Tin" */
static void bol_title(int bol, char *out)
{
    const char *n = BOLS[bol].name;
    int i;
    for (i = 0; n[i] && i < 7; i++)
        out[i] = i ? (char)(n[i] >= 'A' && n[i] <= 'Z' ? n[i] + 32 : n[i]) : n[i];
    out[i] = 0;
}

static void two_digit(char *d, int v)    /* "10/16" pieces */
{
    char t[8];
    int n = 0;
    do t[n++] = (char)('0' + v % 10); while ((v /= 10) && n < 6);
    while (n) *d++ = t[--n];
    *d = 0;
}

/* Home (DESIGN.md Section 7.3, screens 1 and 2): the taal chakra; intensity top left, the tihai's countdown top right;
 * the drums; a bol auditioned with the tabla stopped shows for a moment over it */
static void pic_home(void)
{
    const seq_state_t *q = &ui.sq;
    const taal_t *t = &TAALS[(q->playing ? q->taal : pgeti(P_TAAL)) % NTAALS];
    int N = t->matras, i, v, start = 0;
    int cur = q->playing ? q->matra : -1;
    const int32_t cx = 120, cy = 103, r = 54, rl = 69;
    char s[24];
    float pulse = engine_drum(0) > engine_drum(1) ? engine_drum(0) : engine_drum(1);
    /* Home key editor while stopped: clean full panel with no chakra peeking behind it */
    if (!q->playing && ui.edit_key >= 0) {
        static const char *const NOTE[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
        const home_key_t *h = &hk[ui.edit_key];
        int w = white_index((uint32_t)ui.edit_key), b = black_index((uint32_t)ui.edit_key);
        int midi = 53 + ui.edit_key;
        char kname[24] = "", sub[32] = "";
        char oct_ch[2] = {(char)('0' + (midi / 12 - 1)), 0};
        if (w >= 0) {
            text_cat(kname, "WHITE ");
            text_cat_u32(kname, (uint32_t)(w + 1));
        } else {
            text_cat(kname, "BLACK ");
            text_cat_u32(kname, (uint32_t)(b + 1));
        }
        text_cat(kname, "  ");
        text_cat(kname, NOTE[midi % 12]);
        text_cat(kname, oct_ch);
        cv_rect(10, 32, 220, 140, COL_CELL);
        box(10, 32, 220, 140, COL_TABLA);
        txt_c(120, 42, &FONT_XS, kname, COL_LABEL);
        txt_c(120, 68, &FONT_L, HK_NAME[h->act % NHK_ACT], COL_TEXT);
        if (h->act == HK_PRAKAR) {
            text_cat(sub, "VARIATION ");
            text_cat_u32(sub, h->param ? h->param : 2u);
        } else if (h->act == HK_BUILDUP) {
            text_cat_u32(sub, h->dur ? h->dur : 1u);
            text_cat(sub, " CYC, ");
            text_cat_s32(sub, clamp((int32_t)h->param, -100, 100));
        } else if (h->act == HK_SILENCE) {
            text_cat(sub, "DROP OUT ");
            text_cat_u32(sub, h->dur ? h->dur : 4u);
            text_cat(sub, " BEATS");
        } else if (h->act == HK_TEMPO) {
            text_cat(sub, h->param ? "DOUBLE (2x) AT SAM" : "HALF (1/2x) AT SAM");
        } else if (h->act == HK_TIHAI || h->act == HK_BEDAM) {
            text_cat_u32(sub, h->dur ? h->dur : 1u);
            text_cat(sub, (h->dur <= 1) ? " CYCLE" : " CYC, ");
            if (h->dur >= 2)
                text_cat_s32(sub, clamp((int32_t)h->param, -100, 100));
        } else if (h->act == HK_LAGGI || h->act == HK_RELA || h->act == HK_SAM_ONLY) {
            text_cat_u32(sub, h->dur ? h->dur : 1u);
            text_cat(sub, (h->dur <= 1) ? " CYCLE" : " CYCLES");
        }
        if (h->rest && h->act != HK_NONE && h->act != HK_SILENCE && h->act != HK_TEMPO &&
            h->act != HK_AUTO && h->act != HK_CANCEL) {
            if (sub[0]) text_cat(sub, " + ");
            text_cat_u32(sub, h->rest);
            text_cat(sub, "b REST");
        }
        if (sub[0])
            txt_c(120, 112, &FONT_XS, sub, COL_TABLA);
        txt_c(120, 148, &FONT_XS, "HOLD KEY + TURN K1-K4", COL_SOFT);
        return;
    }
    /* intensity, top left */
    txt(8, 30, &FONT_XS, "INTENSITY", COL_LABEL);
    two_digit(s, q->playing && q->intensity ? q->intensity : pgeti(P_INTENSITY));
    txt(8, 44, &FONT_M, s, COL_TEXT);
    cv_rect(8, 71, 44, 4, COL_RULE);
    cv_rect(8, 71, (pgeti(P_INTENSITY) * 44) / 100, 4, COL_TABLA);
    /* top right: a tihai, active accompanist mode, or queued variation */
    if (q->playing && q->mode == SQM_SILENCE) {
        txt_r(232, 30, &FONT_XS, "SILENCE", COL_LABEL);
        two_digit(s, q->mode_left > 0 ? q->mode_left : 0);
        txt_r(232, 44, &FONT_M, s, COL_TABLA);
    } else if (q->playing && q->tihai_left >= 0) {
        txt_r(232, 30, &FONT_XS, q->mode == SQM_BEDAM ? "BEDAM IN" : "TIHAI IN", COL_LABEL);
        if (q->tihai_left > 0) {
            two_digit(s, q->tihai_left);
            txt_r(232, 44, &FONT_M, s, COL_TABLA);
        } else {
            txt_r(232, 48, &FONT_B, "THIS CYCLE", COL_TABLA);
        }
        for (i = 0; i < 8; i++)
            cv_rect(232 - 8 * 5 + i * 5, 71, 4, 5, i <= q->tihai_left ? COL_TABLA : RGB(44, 44, 50));
    } else if (q->playing && q->mode != SQM_NONE) {
        static const char *const MNAME[7] = {"", "BUILDUP", "LAGGI", "RELA", "SILENCE", "SAM ONLY", "BEDAM"};
        txt_r(232, 30, &FONT_XS, MNAME[q->mode % 7], COL_LABEL);
        two_digit(s, q->mode_left > 0 ? q->mode_left : 0);
        txt_r(232, 44, &FONT_M, s, COL_TABLA);
    } else if (q->playing && q->queued_var >= 0) {
        txt_r(232, 30, &FONT_XS, "NEXT", COL_LABEL);
        txt_r(232, 46, &FONT_XS, t->vars[q->queued_var % t->nvar].name, COL_TABLA);
    }
    /* the chakra: a dot per matra, sam at the top; the strokes in each matra as small dots inside */
    if (pulse > 0.05f && q->playing)
        draw_ring(cx, cy, 40, dim(COL_TABLA, 0.25f + 0.6f * pulse));
    else
        draw_ring(cx, cy, 40, q->playing ? dim(COL_TABLA, 0.3f) : RGB(42, 42, 48));
    for (i = 0; i < N; i++) {
        float a = (-90.0f + (float)i * 360.0f / (float)N) * 0.0174533f;
        int32_t x = cx + (int32_t)(fm_cosf(a) * (float)r), y = cy + (int32_t)(fm_sinf(a) * (float)r);
        int vs, vib = lib_vibhag_of(t, i, &vs), khali = t->vibhag_mark[vib] == MARK_KHALI;
        int32_t rad = i == cur ? 6 : vs ? 4 : 3;
        uint16_t c;
        int k, ns = q->playing ? q->strokes[i & 31] : 0;
        if (!q->playing)
            c = RGB(52, 52, 58);
        else if (i == cur)
            c = RGB(245, 196, 106);
        else if (i < cur)
            c = khali ? RGB(58, 58, 64) : COL_SOFT;
        else
            c = khali ? RGB(107, 107, 115) : COL_LABEL;
        if (i == cur)
            disc(x, y, rad, COL_TABLA);
        else if (i < cur && q->playing)
            disc(x, y, rad, c);
        else
            draw_ring(x, y, rad, c);
        for (k = 0; k < ns && k < 4; k++) {   /* this matra's strokes, inside the ring */
            float off = (ns == 1 ? 0.0f : ((float)k - (float)(ns - 1) * 0.5f) * 5.0f) * 0.0174533f;
            int32_t sx = cx + (int32_t)(fm_cosf(a + off) * 45.0f), sy = cy + (int32_t)(fm_sinf(a + off) * 45.0f);
            cv_rect(sx - 1, sy - 1, 2, 2, i < cur ? COL_TABLA : i == cur ? RGB(245, 196, 106) : RGB(85, 85, 92));
        }
    }
    for (v = 0, start = 0; v < t->nvibhag; start += t->vibhag_len[v], v++) {   /* X, the tali numbers, 0 */
        float a = (-90.0f + (float)start * 360.0f / (float)N) * 0.0174533f;
        int32_t x = cx + (int32_t)(fm_cosf(a) * (float)rl), y = cy + (int32_t)(fm_sinf(a) * (float)rl);
        int m = t->vibhag_mark[v];
        char mk[4];
        if (m == MARK_SAM) { mk[0] = 'X'; mk[1] = 0; }
        else if (m == MARK_SAM_KHALI) { mk[0] = 'X'; mk[1] = '0'; mk[2] = 0; }
        else if (m == MARK_KHALI) { mk[0] = '0'; mk[1] = 0; }
        else two_digit(mk, t->tali_no[v]);
        txt_c(x, y - 7, &FONT_XS, mk, !q->playing ? RGB(58, 58, 64) : v == 0 ? COL_TABLA : m == MARK_KHALI ? COL_LABEL : COL_TEXT);
    }
    /* the centre: the bol now, the matra and the variation */
    if (q->playing) {
        bol_title(q->last_bol, s);
        for (i = 0; s[i]; i++)
            if (s[i] >= 'a' && s[i] <= 'z') s[i] = (char)(s[i] - 32);   /* (the big font is capitals) */
        txt_c(cx, cy - 21, &FONT_L, s, COL_TEXT);
        two_digit(s, cur + 1);
        text_cat(s, "/");
        {
            char d[6];
            two_digit(d, N);
            text_cat(s, d);
        }
        text_cat(s, "  ");
        text_cat(s, t->vars[q->var % t->nvar].name);
        txt_c(cx, cy + 13, &FONT_XS, s, COL_SOFT);
    } else {
        txt_c(cx, cy - 15, &FONT_XS, "PLAY:", COL_SOFT);
        txt_c(cx, cy + 1, &FONT_XS, "FROM SAM", COL_LABEL);
    }
    if (engine_bank() != 2)               /* no recordings yet: say so, quietly */
        txt_c(cx, cy + 28, &FONT_XS, engine_bank() ? "STAND-IN TABLA" : "NO TABLA SOUNDS", RGB(107, 107, 115));
    /* the drums' meters */
    txt(8, 148, &FONT_XS, "BAYAN", COL_LABEL);
    cv_rect(8, 164, 40, 5, COL_RULE);
    cv_rect(8, 164, (int32_t)(40.0f * engine_drum(1)), 5, COL_TABLA);
    txt_r(232, 148, &FONT_XS, "DAYAN", COL_LABEL);
    cv_rect(192, 164, 40, 5, COL_RULE);
    cv_rect(192, 164, (int32_t)(40.0f * engine_drum(0)), 5, COL_TABLA);
}

/* the dedicated TABLA pad screen (ARP): all 27 keys play tabla bols & phrases */
static void pic_tabla(void)
{
    int active = ui.aud_name && plat_ms() < ui.aud_until;
    const bol_t *b = ui.aud_name ? &BOLS[ui.aud_bol] : 0;
    disc(74, 72, 34, RGB(20, 20, 22));
    draw_ring(74, 72, 34, (active && b && b->bayan >= 0) ? COL_TABLA : COL_LABEL);
    disc(74, 72, 15, RGB(44, 44, 50));
    disc(166, 72, 27, RGB(20, 20, 22));
    draw_ring(166, 72, 27, (active && b && b->dayan >= 0) ? COL_TABLA : COL_LABEL);
    if (active && b && b->dayan >= 0)
        draw_ring(166, 72, 25, RGB(245, 196, 106));
    disc(166, 72, 11, RGB(44, 44, 50));
    txt_c(74, 112, &FONT_XS, (b && b->bayan >= 0) ? STROKE_NAME[b->bayan] : "BAYAN",
          (active && b && b->bayan >= 0) ? COL_TABLA : COL_LABEL);
    txt_c(166, 112, &FONT_XS, (b && b->dayan >= 0) ? STROKE_NAME[b->dayan] : "DAYAN",
          (active && b && b->dayan >= 0) ? COL_TABLA : COL_LABEL);
    txt_c(120, 132, &FONT_L, ui.aud_name ? ui.aud_name : "TABLA", ui.aud_name ? COL_TEXT : COL_SOFT);
    /* live drum meters */
    cv_rect(12, 168, 72, 4, COL_RULE);
    cv_rect(12, 168, (int32_t)(72.0f * engine_drum(1)), 4, COL_TABLA);
    cv_rect(156, 168, 72, 4, COL_RULE);
    cv_rect(156, 168, (int32_t)(72.0f * engine_drum(0)), 4, COL_TABLA);
}

/* the Taal page (screen 3): the taals, the vibhags, the theka in Bhatkhande text, the variations and their layas */
static void pic_taal(void)
{
    int ti = pgeti(P_TAAL) % NTAALS, vi = pgeti(P_VAR), i, first = ti > 7 ? ti - 7 : 0;
    const taal_t *t = &TAALS[ti];
    const variation_t *var = &t->vars[vi % t->nvar];
    int laya = seq_laya_for(t, pget(P_TEMPO), -1);
    const version_t *ver = lib_version(var, laya);
    char s[24];
    for (i = first; i < NTAALS && i < first + 9; i++) {
        int32_t y = 28 + (i - first) * 16;
        if (i == ti)
            cv_rect(4, y, 102, 16, COL_TABLA);
        txt(9, y + 1, &FONT_XS, TAALS[i].name, i == ti ? COL_BG : RGB(201, 201, 207));
        two_digit(s, TAALS[i].matras);
        txt_r(101, y + 1, &FONT_XS, s, i == ti ? COL_BG : COL_LABEL);
    }
    cv_rect(109, 28, 1, 148, COL_RULE);
    txt(114, 28, &FONT_B, t->name, COL_TEXT);
    {   /* the vibhags as blocks, khali hollow, with their marks */
        int32_t x = 114;
        int v;
        int32_t cell = t->matras > 12 ? 6 : 9;
        for (v = 0; v < t->nvibhag; v++) {
            int m, kh = t->vibhag_mark[v] == MARK_KHALI || t->vibhag_mark[v] == MARK_SAM_KHALI;
            char mk[4];
            for (m = 0; m < t->vibhag_len[v]; m++) {
                if (kh)
                    box(x + m * (cell + 1), 49, cell, cell, COL_LABEL);
                else
                    cv_rect(x + m * (cell + 1), 49, cell, cell, RGB(58, 58, 64));
            }
            if (t->vibhag_mark[v] == MARK_SAM) { mk[0] = 'X'; mk[1] = 0; }
            else if (t->vibhag_mark[v] == MARK_SAM_KHALI) { mk[0] = 'X'; mk[1] = '0'; mk[2] = 0; }
            else if (t->vibhag_mark[v] == MARK_KHALI) { mk[0] = '0'; mk[1] = 0; }
            else two_digit(mk, t->tali_no[v]);
            txt(x, 49 + cell + 1, &FONT_XS, mk, kh ? COL_TABLA : COL_TEXT);
            x += t->vibhag_len[v] * (cell + 1) + 4;
        }
    }
    {   /* the theka, wrapped */
        int32_t x = 114, y = 76;
        int m, k, slot = 0, v = 0, vstart = 0;
        for (m = 0; m < ver->theka.matras && y < 125; m++) {
            char w[40] = "";
            if (m == vstart + t->vibhag_len[v] && m) {
                vstart += t->vibhag_len[v];
                v++;
                text_cat(w, "|  ");
            }
            for (k = 0; k < ver->theka.div[m]; k++) {
                char b[8];
                int bol = ver->theka.slots[slot + k].bol;
                if (k)
                    text_cat(w, "/");
                if (bol == 0) text_cat(w, "-");
                else if (bol == 1) text_cat(w, "S");
                else { bol_title(bol, b); text_cat(w, b); }
            }
            slot += ver->theka.div[m];
            if (x + text_w(&FONT_XS, w) > 236) {
                x = 114;
                y += 13;
                if (y >= 125)
                    break;
            }
            x = cv_text(x, y, &FONT_XS, w, COL_SOFT) + 4;
        }
    }
    {   /* the variations: the letters of the laya versions each has; the one playing marked */
        int first_v = vi > 2 ? vi - 2 : 0;
        for (i = first_v; i < t->nvar && i < first_v + 3; i++) {
            int32_t y = 130 + (i - first_v) * 16;
            char l[8] = "";
            static const char *const LAYA_L[3] = {"V", "M", "D"};
            int k;
            if (i == vi)
                cv_rect(112, y, 124, 16, RGB(44, 44, 50));
            txt(116, y + 1, &FONT_XS, t->vars[i].name, i == vi ? RGB(245, 196, 106) : COL_SOFT);
            for (k = 0; k < 3; k++)
                if (t->vars[i].laya[k].theka.matras) {
                    if (l[0]) text_cat(l, " ");
                    text_cat(l, LAYA_L[k]);
                }
            txt_r(232, y + 1, &FONT_XS, l, i == vi ? RGB(245, 196, 106) : COL_LABEL);
        }
    }
}

static void pic_strings(void)
{
    const tanpura_t *t = engine_tanpura(ui.tp);
    uint16_t col = ui.tp ? COL_TP2 : COL_TP1;
    int ns = pgeti(P_TP(ui.tp, NSTR)), i;
    cv_rect(40, 32, 160, 5, RGB(58, 58, 64));
    cv_rect(40, 116, 160, 8, RGB(90, 74, 54));
    for (i = 0; i < ns; i++) {
        int32_t x = 40 + (160 * (2 * i + 1)) / (2 * ns);
        float g = t->s[i].glow;
        int b = P_TP(ui.tp, S1_SW) + 4 * i, oc = pgeti(b + 1);
        int32_t w = 2 + (int32_t)(3.0f * g);
        char lab[8], ct[12];
        uint16_t c = g > 0.05f ? col : RGB(184, 184, 190);
        if (g > 0.1f)
            cv_rect(x - 9, 46, 18, 64, dim(col, 0.25f * g));
        cv_rect(x - w / 2, 37, w, 79, c);
        lab[0] = 0;
        text_cat(lab, SWARA_NAME[pgeti(b)]);
        if (oc < 0)
            text_cat(lab, ".");
        else if (oc > 0)
            text_cat(lab, "'");
        txt_c(x, 131, &FONT_B, lab, i == ui.string ? col : COL_TEXT);
        if (i == ui.string)
            box(x - 17, 129, 34, 20, col);
        params_text(b + 2, ct);
        text_cat(ct, " c");
        txt_c(x, 154, &FONT_XS, ct, COL_LABEL);
    }
}

static void pic_pluck(void)
{
    const tanpura_t *t = engine_tanpura(ui.tp);
    uint16_t col = ui.tp ? COL_TP2 : COL_TP1;
    int ns = pgeti(P_TP(ui.tp, NSTR)), i;
    float pause = pget(P_TP(ui.tp, PAUSE)), off = pget(P_TP(ui.tp, OFFSET));
    float local = t->phase - off;
    local -= fm_floorf(local);
    txt(10, 34, &FONT_XS, "ONE CYCLE", COL_LABEL);
    cv_rect(14, 96, 212, 2, COL_RULE);
    for (i = 0; i < ns; i++) {
        float at = (float)i * (1.0f - pause) / (float)ns;
        int32_t x = 14 + (int32_t)(212.0f * at);
        int done = local >= at;
        cv_rect(x - 1, 70, 3, 26, done ? col : RGB(74, 74, 82));
        {
            char n[4] = {(char)('1' + i), 0};
            txt_c(x, 104, &FONT_XS, n, COL_SOFT);
        }
    }
    {
        int32_t x = 14 + (int32_t)(212.0f * (1.0f - pause));
        cv_rect(x, 84, 226 - x, 12, dim(col, 0.2f));
        txt_c((x + 226) / 2, 120, &FONT_XS, "PAUSE", COL_LABEL);
    }
    cv_rect(14 + (int32_t)(212.0f * local), 60, 2, 40, COL_TEXT);
}

static void pic_jawari(void)
{
    const tanpura_t *t = engine_tanpura(ui.tp);
    uint16_t col = ui.tp ? COL_TP2 : COL_TP1;
    int i;
    for (i = 0; i < 16; i++) {
        int32_t h = (int32_t)(t->harm[i] * 110.0f);
        float band = t->harm[i] - fm_powf(0.85f, (float)i) * t->harm[0];
        if (h < 2)
            h = 2;
        cv_rect(14 + i * 13, 150 - h, 9, h, band > 0.15f ? col : RGB(107, 107, 115));
    }
    cv_rect(10, 150, 220, 1, COL_RULE);
    txt(10, 155, &FONT_XS, "HARMONICS", COL_LABEL);
    txt_r(230, 155, &FONT_XS, "BUZZ BAND", col);
}

static void pic_tp_space(void)
{
    int w;
    cv_rect(20, 90, 200, 2, COL_RULE);
    txt(14, 98, &FONT_XS, "L", COL_LABEL);
    txt_r(226, 98, &FONT_XS, "R", COL_LABEL);
    for (w = 0; w < 2; w++) {
        float pan = pget(P_TP(w, PAN));
        int32_t x = 120 + (int32_t)(pan * 96.0f);
        uint16_t c = w ? COL_TP2 : COL_TP1;
        disc(x, 76 - w * 22, w == ui.tp ? 8 : 6, pgeti(P_TP(w, ON)) ? c : dim(c, 0.35f));
        txt_c(x, 118 - 0, &FONT_XS, w ? "2" : "1", c);
    }
    txt(10, 140, &FONT_XS, "LINK", COL_LABEL);
    txt(46, 140, &FONT_XS, pgeti(P_TP_LINK) ? "ON: strings and sound shared" : "OFF", COL_SOFT);
}

static void pic_shruti(void)
{
    const shruti_t *s = engine_shruti();
    int i, k;
    float lv = s->level;
    int32_t gap = 3 + (int32_t)(4.0f * lv);
    cv_rect(40, 30, 160, 8, RGB(58, 58, 64));
    for (k = 0; k < 4; k++)
        cv_rect(44, 40 + k * gap, 152, 2, dim(COL_SHRUTI, 0.4f + 0.15f * (float)k));
    cv_rect(40, 42 + 4 * gap, 160, 8, RGB(58, 58, 64));
    for (i = 0; i < 25; i++) {
        int row = i < 13 ? 0 : 1, col = i < 13 ? i : i - 12;
        int32_t x = 4 + col * 18, y = 82 + row * 30;
        int open = pgeti(P_SH_OPEN0 + i);
        const char *n = SWARA_NAME[i % 12];
        char one[2] = {n[0], 0};
        if (row == 1 && col == 0)
            continue;                         /* (Sa' is shown once, at the end of the first row) */
        cv_rect(x, y, 17, 26, open ? COL_SHRUTI : COL_CELL);
        if (i == ui.reed)
            box(x, y, 17, 26, COL_TEXT);
        txt_c(x + 9, y + 11, &FONT_XS, one, open ? COL_BG : COL_SOFT);
    }
    txt(8, 146, &FONT_XS, "OPEN", COL_LABEL);
    {
        char t[40] = "";
        int n = 0;
        for (i = 0; i < 25 && n < 5; i++)
            if (pgeti(P_SH_OPEN0 + i)) {
                text_cat(t, SWARA_NAME[i % 12]);
                if (i >= 12)
                    text_cat(t, "'");
                text_cat(t, " ");
                n++;
            }
        txt(44, 146, &FONT_XS, t, COL_SHRUTI);
    }
}

static void pic_global(void)
{
    char t[24];
    int i;
    txt_c(60, 30, &FONT_XS, "SA", COL_LABEL);
    params_text(P_SA, t);
    txt_c(60, 44, &FONT_L, t, COL_TEXT);
    {
        tuning_t tu = {pgeti(P_SA), pget(P_SA_CENTS), pget(P_A4), (uint8_t)pgeti(P_SCHEME)};
        int32_t hz10 = (int32_t)(tuning_sa_hz(&tu) * 10.0f + 0.5f);
        char c[12];
        params_text(P_SA_CENTS, c);
        t[0] = 0;
        text_cat(t, c);
        text_cat(t, " c  ");
        {
            char h[12];
            int n = 0;
            int32_t v = hz10;
            char r[12];
            do r[n++] = (char)('0' + v % 10); while ((v /= 10) && n < 10);
            if (n < 2) r[n++] = '0';
            {
                int j = 0;
                while (n > 1) h[j++] = r[--n];
                h[j++] = '.';
                h[j++] = r[0];
                h[j] = 0;
            }
            text_cat(t, h);
            text_cat(t, " Hz");
        }
        txt_c(60, 80, &FONT_XS, t, COL_TABLA);
    }
    cv_rect(120, 32, 1, 58, COL_RULE);
    txt_c(180, 30, &FONT_XS, "TEMPO", COL_LABEL);
    params_text(P_TEMPO, t);
    txt_c(180, 44, &FONT_L, t, COL_TEXT);
    {
        static const char *const LNAME[3] = {"VILAMBIT", "MADHYA", "DRUT"};
        int ly = seq_laya_for(&TAALS[pgeti(P_TAAL) % NTAALS], pget(P_TEMPO), -1);
        txt_c(180, 80, &FONT_XS, LNAME[ly % 3], COL_TABLA);
    }
    {
        static const int ROWS[3] = {P_A4, P_SCHEME, P_MASTER_TRIM};
        static const char *const NAME[3] = {"A4", "SHRUTI", "TRIM"};
        for (i = 0; i < 3; i++) {
            int32_t y = 100 + i * 19;
            cv_rect(8, y, 224, 17, COL_FOOT);
            txt(14, y + 2, &FONT_XS, NAME[i], COL_SOFT);
            params_text(ROWS[i], t);
            if (ROWS[i] == P_A4)
                text_cat(t, " Hz");
            txt_r(226, y + 2, &FONT_XS, t, COL_TEXT);
        }
    }
}

static void pic_midi(void)
{
    char line[40] = "Audio CPU: ";
    int bk = engine_bank(), gu = plat_cpu2_gave_up();
    txt(10, 36, &FONT_B, "MIDI & SYSTEM", COL_TEXT);
    txt(10, 58, &FONT_XS, "Clock sync comes with the taal engine.", COL_SOFT);
    text_cat_u32(line, plat_cpu_pct());
    text_cat(line, "%   XRUN: ");
    text_cat_u32(line, plat_xruns());
    txt(10, 82, &FONT_XS, line, plat_xruns() ? COL_TABLA : COL_TEXT);
    line[0] = 0;
    text_cat(line, "Second core: ");
    if (engine_two_cores())
        text_cat(line, "running");
    else if (gu) {
        text_cat(line, "off (gave up ");
        text_cat_u32(line, (uint32_t)gu);
        text_cat(line, ")");
    } else
        text_cat(line, "off (one core)");
    txt(10, 98, &FONT_XS, line, COL_LABEL);
    txt(10, 114, &FONT_XS, bk == 2 ? "Tabla bank: recordings" : bk == 1 ? "Tabla bank: stand-in" : "Tabla bank: none",
        COL_LABEL);
}

static void pic_space(void)
{
    int i;
    float size = pget(P_SP_SIZE), damp = pget(P_SP_DAMP);
    for (i = 0; i < 40; i++) {
        float t = (float)i / 40.0f;
        float h = 100.0f * fm_expf(-t * (5.0f - 4.0f * size)) * (1.0f - 0.5f * damp * t);
        cv_rect(14 + i * 5, 150 - (int32_t)h, 4, (int32_t)h, i == 0 ? COL_TEXT : RGB(107, 107, 115));
    }
    cv_rect(10, 150, 220, 1, COL_RULE);
    txt(10, 155, &FONT_XS, "DECAY OF THE ROOM", COL_LABEL);
}

/* Auto Sequence page (SEQ twice): configure sequence length and last-cycle intensity lift / modification */
static void pic_taal_auto(void)
{
    int n = pgeti(P_AUTO), i;
    char t[32] = "", a[16], l[16], o[16], vs[16], rs[16];
    params_text(P_AUTO_ACT, a);
    params_text(P_AUTO_LIFT, l);
    params_text(P_AUTO_ORDER, o);
    params_text(P_AUTO_VAR, vs);
    params_text(P_AUTO_REST, rs);
    if (n <= 0) {
        txt(10, 34, &FONT_B, "SEQUENCE: OFF", COL_LABEL);
        txt(10, 56, &FONT_XS, "Turn K1 (AUTO) to set length (1-16)", COL_SOFT);
    } else {
        int cols = n <= 8 ? n : 8;
        int cw = (220 - (cols - 1) * 4) / cols;
        int cur = ui.sq.playing ? (int)(ui.sq.auto_pos % (uint32_t)n) : -1;
        text_cat(t, "EVERY ");
        text_cat_u32(t, (uint32_t)n);
        text_cat(t, n == 1 ? " CYCLE" : " CYCLES");
        txt(10, 32, &FONT_B, t, COL_TEXT);
        if (ui.sq.playing) {
            char p[12] = "";
            text_cat_u32(p, (uint32_t)(cur + 1));
            text_cat(p, "/");
            text_cat_u32(p, (uint32_t)n);
            txt_r(230, 34, &FONT_XS, p, COL_TABLA);
        }
        for (i = 0; i < n; i++) {
            int row = i / 8, col = i % 8;
            int32_t bx = 10 + col * (cw + 4);
            int32_t by = 54 + row * 24;
            int last = (i == n - 1), active = (i == cur);
            uint16_t fill = active ? COL_TABLA : last ? RGB(64, 44, 16) : COL_CELL;
            uint16_t bord = last ? COL_TABLA : active ? COL_TEXT : COL_RULE;
            char num[6] = "";
            cv_rect(bx, by, cw, 20, fill);
            box(bx, by, cw, 20, bord);
            text_cat_u32(num, (uint32_t)(i + 1));
            txt_c(bx + cw / 2, by + 3, &FONT_XS, num, active ? COL_BG : last ? COL_TABLA : COL_SOFT);
        }
    }
    /* rule summary rows */
    {
        int32_t y0 = (n > 8) ? 108 : 96;
        cv_rect(10, y0, 220, 18, COL_FOOT);
        txt(16, y0 + 2, &FONT_XS, "LAST CYCLE", COL_SOFT);
        t[0] = 0;
        text_cat(t, a);
        text_cat(t, "  ");
        text_cat(t, l);
        txt_r(224, y0 + 2, &FONT_XS, t, COL_TABLA);

        cv_rect(10, y0 + 21, 220, 18, COL_FOOT);
        txt(16, y0 + 23, &FONT_XS, "ORDER", COL_SOFT);
        txt_r(224, y0 + 23, &FONT_XS, o, COL_TEXT);

        cv_rect(10, y0 + 42, 220, 18, COL_FOOT);
        txt(16, y0 + 44, &FONT_XS, "VAR SW / REST", COL_SOFT);
        t[0] = 0;
        text_cat(t, vs);
        text_cat(t, "%  /  ");
        text_cat(t, rs);
        text_cat(t, "b");
        txt_r(224, y0 + 44, &FONT_XS, t, COL_TEXT);
    }
}

static void draw_page(void)
{
    switch (ui.page) {
    case PG_HOME: pic_home(); break;
    case PG_TP_STRINGS: pic_strings(); break;
    case PG_TP_PLUCK: pic_pluck(); break;
    case PG_TP_JAWARI: pic_jawari(); break;
    case PG_TP_SPACE: pic_tp_space(); break;
    case PG_SHRUTI: case PG_SHRUTI_TONE: pic_shruti(); break;
    case PG_SPACE: pic_space(); break;
    case PG_GLOBAL: pic_global(); break;
    case PG_GLOBAL_MIDI: pic_midi(); break;
    case PG_TAAL: pic_taal(); break;
    case PG_TABLA: pic_tabla(); break;
    case PG_TAAL_AUTO: pic_taal_auto(); break;
    default: break;
    }
}

static void draw(void)
{
    char title[24], right[24] = "";
    int inst = inst_of_page();
    uint16_t col = inst == INST_NONE ? COL_TEXT : INST_COL[inst];
    title_for(title);
    if (PAGES[ui.page].inst != INST_NONE && PAGES[ui.page].inst != INST_TABLA) {
        text_cat(right, PAGES[ui.page].inst == INST_TP1 ? PAGES[ui.page].title : "");
        if (PAGES[ui.page].inst == INST_TP1 && pgeti(P_TP_LINK))
            text_cat(right, "  LINK");
        text_cat(right, pgeti(inst_on_param(inst)) ? "  ON" : "  OFF");
    }
    /* the top band: header and the upper page */
    cv_begin(240, BAND, COL_BG);
    if (ui.page == PG_HOME) {
        char r[24], n[8];
        const taal_t *t = &TAALS[(ui.sq.playing ? ui.sq.taal : pgeti(P_TAAL)) % NTAALS];
        params_text(P_TEMPO, r);
        params_text(P_SA, n);
        text_cat(r, "  ");
        text_cat(r, n);
        header(t->name, COL_TABLA, 0);
        if (plat_ms() >= ui.msg_until) {
            txt_r(232 - 50, 6, &FONT_XS, r, COL_TEXT);
            chips(232);
        }
    } else if (ui.page == PG_TAAL || ui.page == PG_TAAL_AUTO) {
        char r[24];
        params_text(P_TEMPO, r);
        text_cat(r, "  ");
        {
            char n[8];
            params_text(P_SA, n);
            text_cat(r, n);
        }
        header(ui.page == PG_TAAL_AUTO ? "AUTO SEQ" : "TAAL", COL_TABLA, r);
    } else {
        header(title, col, right[0] ? right : 0);
    }
    draw_page();
    cv_blit(0, 0);
    /* the lower band: the rest of the page, the strip and the footer */
    cv_begin(240, BAND, COL_BG);
    cv_oy = -(int32_t)BAND;                   /* screen rows 120..239 drawn with their own y, clipped to the canvas */
    cv_y0 = 0;
    cv_y1 = BAND;
    draw_page();
    cv_oy = 0;
    strip_and_footer(col);
    cv_blit(0, BAND);
}

void app_ui_init(void)
{
    touch_on(1);
    lcd_fill(0, 0, 240, 240, COL_BG);
    ui.redraw = 1;
}

/* each frame: the sequencer's state; the tabla's on/off, a landed tihai's key, half or double tempo at sam */
static void follow_seq(uint32_t now)
{
    seq_state(&ui.sq);
    if (pgeti(P_TABLA_ON) != ui.sq.playing)
        live[P_TABLA_ON] = (float)ui.sq.playing;
    if (ui.sq.playing)
        ui.edit_key = -1;
    if (ui.tihai_key && now - ui.tihai_at > 300u && ui.sq.tihai_left < 0 && ui.sq.phrase != 2 && ui.sq.mode == SQM_NONE)
        ui.tihai_key = 0;
    if (!ui.sq.playing)
        ui.tihai_key = 0;
    if (ui.tempo_mul > 0.0f && ui.sq.cycle != ui.mul_cycle) {
        params_set(P_TEMPO, pget(P_TEMPO) * ui.tempo_mul);
        ui.tempo_mul = 0.0f;
    }
}

void app_frame(void)
{
    uint32_t now = plat_ms();
    follow_seq(now);
    input();
    ann_tick(now);
    if (ui.msg_until && now >= ui.msg_until) {
        ui.msg_until = 0;
        ui.redraw = 1;
    }
    /* the pictures move with the sound: about 30 frames a second while anything plays */
    if ((app_file_busy() && now - ui.last_draw >= 33u) || (ui.page == PG_GLOBAL_MIDI && now - ui.last_draw >= 250u))
        ui.redraw = 1;
    if (ui.redraw) {
        ui.redraw = 0;
        ui.last_draw = now;
        draw();
    }
}

#ifdef PLAT_HOST
/* the host simulator's checks: page, tp, string, reed, plucks0/1, peak (0..100), p.ID (value x 100) */
int app_expect(const char *what, int *got)
{
    if (!strcmp(what, "page"))
        *got = ui.page;
    else if (!strcmp(what, "tp"))
        *got = ui.tp;
    else if (!strcmp(what, "string"))
        *got = ui.string;
    else if (!strcmp(what, "reed"))
        *got = ui.reed;
    else if (!strcmp(what, "plucks0"))
        *got = (int)engine_tanpura(0)->plucks;
    else if (!strcmp(what, "plucks1"))
        *got = (int)engine_tanpura(1)->plucks;
    else if (!strcmp(what, "peak"))
        *got = (int)(engine_peak() * 100.0f);
    else if (!strncmp(what, "on", 2) && what[2] >= '0' && what[2] <= '3' && !what[3])   /* on0..on3: INST_* */
        *got = pgeti(inst_on_param(what[2] - '0'));
    else if (!strcmp(what, "sa"))
        *got = pgeti(P_SA);
    else if (!strcmp(what, "set"))
        *got = ui.set;
    else if (!strncmp(what, "tpct.", 5))       /* tpct.W.S: tanpura W's string S cents x 100 */
        *got = (int)(pget(P_TP(what[5] - '0', S1_CT) + 4 * (what[7] - '0')) * 100.0f);
    else if (!strncmp(what, "reedopen.", 9))
        *got = pgeti(P_SH_OPEN0 + atoi(what + 9));
    else if (!strcmp(what, "playing"))
        *got = ui.sq.playing;
    else if (!strcmp(what, "taal"))
        *got = ui.sq.taal;
    else if (!strcmp(what, "taal_set"))
        *got = pgeti(P_TAAL);
    else if (!strcmp(what, "var"))
        *got = ui.sq.var;
    else if (!strcmp(what, "bank"))
        *got = engine_bank();
    else if (!strcmp(what, "strokes"))
        *got = (int)engine_strokes();
    else if (!strcmp(what, "tihai_left"))
        *got = ui.sq.tihai_left;
    else if (!strcmp(what, "intensity"))
        *got = pgeti(P_INTENSITY);
    else if (!strcmp(what, "tempo"))
        *got = pgeti(P_TEMPO);
    else if (!strcmp(what, "auto"))
        *got = pgeti(P_AUTO);
    else if (!strcmp(what, "edit_key"))
        *got = ui.edit_key;
    else if (!strcmp(what, "mode"))
        *got = ui.sq.mode;
    else if (!strncmp(what, "hk.", 3)) {
        int idx = atoi(what + 3);
        const char *dot = strchr(what + 3, '.');
        if (idx >= 0 && idx < NKEYS && dot) {
            if (!strcmp(dot + 1, "act")) *got = hk[idx].act;
            else if (!strcmp(dot + 1, "dur")) *got = hk[idx].dur;
            else if (!strcmp(dot + 1, "rest")) *got = hk[idx].rest;
            else if (!strcmp(dot + 1, "param")) *got = hk[idx].param;
            else return 0;
        } else return 0;
    }
    else if (!strncmp(what, "p.", 2))
        *got = (int)(live[atoi(what + 2) % P_COUNT] * 100.0f + (live[atoi(what + 2) % P_COUNT] >= 0 ? 0.5f : -0.5f));
    else
        return 0;
    return 1;
}
#endif
