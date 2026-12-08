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
                 "ALGO intensity, SELECT tempo"},
    [PG_TP_STRINGS] = {"STRINGS", INST_TP1, {{SEL_STRING + 0, SEL_STRING + 2, SEL_STRING + 3, P_TP1_CYCLE},
                                             {SEL_STRING + 1, P_TP1_NSTR, -1, -1}},
                       "ALGO string, PLAY on/off"},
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
                   "GLO: MIDI page"},
    [PG_GLOBAL_MIDI] = {"MIDI", INST_NONE, {{-1, -1, -1, -1}, {-1, -1, -1, -1}}, "GLO: back to Sa and laya"},
};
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
} ui;

static int two_cores;
static tanpura_t tanpura_mem[2] PLAT_POOL;   /* the engine's big buffers, in the RAM pool on the device */
static float space_mem[ENGINE_SPACE_FLOATS] PLAT_POOL;

/* -------------------------------------------------------------------------------------------- session --- */
/* the session: (id, value) pairs (DESIGN.md Section 8), so any later Riyaz reads it */
#define SESSION_MAGIC 0x315A5952u          /* "RYZ1" */
typedef struct __attribute__((packed)) { uint16_t id; float v; } pv_t;
typedef struct __attribute__((packed)) { uint32_t magic; uint16_t n; uint8_t armed, rsv; pv_t pv[P_COUNT]; } session_t;
static session_t ses;

static int session_save(void)
{
    int i, n = 0;
    ses.magic = SESSION_MAGIC;
    for (i = 0; i < P_COUNT; i++)
        if (!(PARAMS[i].flags & PF_NOSAVE)) {
            ses.pv[n].id = (uint16_t)i;
            ses.pv[n].v = live[i];
            n++;
        }
    ses.n = (uint16_t)n;
    ses.armed = ui.armed;
    return plat_store_save(OBJ_SETTINGS, &ses, (uint32_t)(8 + 6 * n));
}

static void session_load(void)
{
    int got = plat_store_load(OBJ_SETTINGS, &ses, sizeof ses), i;
    params_defaults();
    ui.armed = 1u << INST_TABLA | 1u << INST_TP1 | 1u << INST_TP2;
    if (got >= 8 && ses.magic == SESSION_MAGIC && 8 + 6 * (int)ses.n <= got) {
        for (i = 0; i < ses.n; i++)
            if (ses.pv[i].id < P_COUNT && ses.pv[i].v == ses.pv[i].v)   /* (unknown ids and NaN skipped) */
                params_set(ses.pv[i].id, ses.pv[i].v);
        ui.armed = ses.armed;
    }
    /* power-on: everything stopped (FR-1) */
    live[P_TP1_ON] = live[P_TP2_ON] = live[P_SH_ON] = live[P_TABLA_ON] = 0.0f;
}

/* ------------------------------------------------------------------------------------------- platform --- */
void app_init(void)
{
    memset(&ui, 0, sizeof ui);               /* (a restart starts on Home: the simulator's reboot keeps RAM) */
    session_load();
    two_cores = plat_cpu2_set(1) == 0;
    engine_init(two_cores, tanpura_mem, space_mem);
}

void app_render(int32_t *lr, uint32_t n, uint32_t master_q12) { engine_render(lr, n, master_q12); }
void app_panic(void) { engine_panic(); }

int app_file_busy(void) { return pgeti(P_TP1_ON) || pgeti(P_TP2_ON) || pgeti(P_SH_ON) || pgeti(P_TABLA_ON); }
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
    case B_GLO: go(ui.page == PG_GLOBAL ? PG_GLOBAL_MIDI : PG_GLOBAL); break;
    default: break;
    }
}

static void set_inst(int inst, int on)
{
    static const char *const NAME[4] = {"TABLA", "TANPURA 1", "TANPURA 2", "SHRUTI BOX"};
    if (inst >= INST_NONE)
        return;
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
    set_inst(inst, !pgeti(inst_on_param(inst)));
}

/* PLAY held: everything that was armed starts, or everything stops */
static void play_hold(void)
{
    int i, any = 0;
    for (i = 0; i < INST_NONE; i++)
        any |= pgeti(inst_on_param(i));
    for (i = 0; i < INST_NONE; i++)
        params_set(inst_on_param(i), (float)(!any && (ui.armed >> i & 1u)));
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
    if (ui.page == PG_SHRUTI && ui.set == 0) {          /* SEL opens or closes the outlined reed */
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
    }
    ui.redraw = 1;
}

static void key_down(uint32_t k)
{
    /* the shruti box's page: keys open and close reeds (Q-33); the 27 keys from F3, the first 25 are the reeds */
    if ((ui.page == PG_SHRUTI || ui.page == PG_SHRUTI_TONE) && k < 25u) {
        int id = P_SH_OPEN0 + (int)k;
        params_set(id, (float)!pgeti(id));
        ui.reed = (uint8_t)k;
        ui.redraw = 1;
    }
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
    fine = (btn >> B_SEL) & 1u;
    for (k = 0; k < NB; k++) {
        uint32_t bit = 1u << k;
        if (!(btn & bit) || (ui.btn & bit))
            continue;
        switch (k) {
        case B_HOME: case B_ENV: case B_LFO: case B_EDIT: case B_FX: case B_GLO: case B_SEQ:
            page_button((int)k);
            break;
        case B_PLAY:
            ui.play_t = now;
            ui.play_held_acted = 0;
            break;
        case B_OCTDN: sa_step(-1); break;
        case B_OCTUP: sa_step(1); break;
        case B_SEL: sel_press(); break;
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
        if (k == EN_SELECT)
            params_turn(P_TEMPO, e, 0);
        else if (k == EN_ALGO)
            algo_turn(e);
        else if (k >= EN_K1) {
            int id = knob_param((int)(k - EN_K1));
            if (id >= 0)
                params_turn(id, e, fine);
            if (id == P_TP1_NSTR || id == P_TP2_NSTR)
                ui.string = (uint8_t)clamp(ui.string, 0, pgeti(id) - 1);
            if (id == P_TP_LINK && pgeti(P_TP_LINK))
                params_link_copy(ui.tp);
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
        if (ui.page == PG_SHRUTI || ui.page == PG_SHRUTI_TONE)
            for (k = 0; k < 25u; k++)
                if (pgeti(P_SH_OPEN0 + (int)k))
                    lk |= 1u << k;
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
static void ring(int32_t cx, int32_t cy, int32_t r, uint16_t c)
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
static void pic_home(void)
{
    char t[16];
    int i;
    static const char *const NAME[4] = {"TABLA", "TANPURA 1", "TANPURA 2", "SHRUTI BOX"};
    for (i = 0; i < 4; i++) {
        int32_t y = 36 + i * 34;
        int on = pgeti(inst_on_param(i));
        if (on)
            cv_rect(8, y, 10, 22, INST_COL[i]);
        else
            box(8, y, 10, 22, INST_COL[i]);
        txt(26, y, &FONT_B, NAME[i], on ? COL_TEXT : COL_SOFT);
        txt(26, y + 15, &FONT_XS, on ? "PLAYING" : "OFF", on ? INST_COL[i] : COL_LABEL);
    }
    txt_r(232, 36, &FONT_XS, "SA", COL_LABEL);
    params_text(P_SA, t);
    txt_r(232, 50, &FONT_L, t, COL_TEXT);
    txt_r(232, 100, &FONT_XS, "TEMPO", COL_LABEL);
    params_text(P_TEMPO, t);
    txt_r(232, 114, &FONT_M, t, COL_TEXT);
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
    txt_c(180, 30, &FONT_XS, "LAYA", COL_LABEL);
    params_text(P_TEMPO, t);
    txt_c(180, 44, &FONT_L, t, COL_TEXT);
    {
        int tempo = pgeti(P_TEMPO);
        txt_c(180, 80, &FONT_XS, tempo < 60 ? "VILAMBIT" : tempo > 200 ? "DRUT" : "MADHYA", COL_TABLA);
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
    txt(10, 40, &FONT_B, "MIDI", COL_TEXT);
    txt(10, 62, &FONT_XS, "Clock sync comes with the taal engine.", COL_SOFT);
    txt(10, 78, &FONT_XS, two_cores ? "Second core: running" : "Second core: off (one core)", COL_LABEL);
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
        char r[16];
        params_text(P_TEMPO, r);
        header("RIYAZ", COL_TABLA, 0);
        txt_r(232 - 50, 6, &FONT_XS, r, COL_TEXT);
        chips(232);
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

void app_frame(void)
{
    uint32_t now = plat_ms();
    input();
    ann_tick(now);
    if (ui.msg_until && now >= ui.msg_until) {
        ui.msg_until = 0;
        ui.redraw = 1;
    }
    /* the pictures move with the sound: about 30 frames a second while anything plays */
    if (app_file_busy() && now - ui.last_draw >= 33u)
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
    else if (!strncmp(what, "p.", 2))
        *got = (int)(live[atoi(what + 2) % P_COUNT] * 100.0f + (live[atoi(what + 2) % P_COUNT] >= 0 ? 0.5f : -0.5f));
    else
        return 0;
    return 1;
}
#endif
