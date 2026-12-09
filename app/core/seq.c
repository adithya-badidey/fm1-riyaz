/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Riyaz authors */
#include "seq.h"
#include "dsp.h"

#define QMAX 96u
#define CMDS 16u
#define LOOKAHEAD 0.35f                   /* a matra is made this far ahead of the playhead (humanise reaches back) */

/* musical time: whole matras and a fraction. The FM-1 has no double-precision floats, and one float alone would lose
 * precision over a long session; this keeps a fraction's precision at any length */
typedef struct { uint32_t m; float f; } mt_t;
static mt_t mt(uint32_t m, float f)
{
    while (f < 0.0f) { f += 1.0f; m--; }
    while (f >= 1.0f) { f -= 1.0f; m++; }
    mt_t t = {m, f};
    return t;
}
static float mt_diff(mt_t a, mt_t b) { return (float)(int32_t)(a.m - b.m) + (a.f - b.f); }   /* a - b, matras */

typedef struct { mt_t t; uint8_t bol, vel; } qev_t;

/* the frame side posts, the render takes: a single-producer, single-consumer ring */
static struct { uint8_t cmd; int16_t arg; } cmdq[CMDS];
static volatile uint32_t cmd_w, cmd_r;

static struct {
    const taal_t *t;
    uint8_t ti, vi, laya;
    int8_t pend_var, pend_taal;
    uint8_t playing, stopping, gen_stopped;
    uint32_t stop_at;
    uint32_t pos_m, pos_q;                /* the playhead: whole matras since the start, and the fraction in 2^-32 (an
                                             integer: adding a block's step never drifts) */
    uint32_t gen_upto;                    /* the next matra to make (absolute) */
    uint32_t cyc_start, prev_cyc_start, next_sam, cycle;
    /* a fill or tihai: its pattern, where it starts (absolute matra), what it is */
    const pattern_t *ph;
    uint32_t ph_start;
    uint8_t ph_kind;
    /* a build-up: from the sam bu_s0, intensity rises to 100 by bu_ts, where the tihai starts */
    uint8_t bu_on;
    uint32_t bu_s0, bu_ts;
    qev_t q[QMAX];
    uint32_t nq;
    mt_t last_t;
    uint8_t have_last;
    rng_t rng;
    uint32_t auto_count;
    uint8_t fo[32];                       /* this cycle's fill order */
    uint8_t counts[32];
    uint8_t last_bol, eff_int;
    uint32_t bols;
    float tempo;
} S;

static uint8_t bol_dha;

void seq_init(uint32_t seed)
{
    uint32_t i;
    S.rng.s = seed ? seed : 0xC0FFEEu;
    S.t = &TAALS[0];
    S.ti = S.vi = 0;
    S.laya = LAYA_MADHYA;
    S.pend_var = S.pend_taal = -1;
    S.playing = 0;
    S.nq = 0;
    for (i = 0; i < NBOLS; i++)
        if (BOLS[i].name[0] == 'D' && BOLS[i].name[1] == 'H' && BOLS[i].name[2] == 'A' && !BOLS[i].name[3])
            bol_dha = (uint8_t)i;
    cmd_w = cmd_r = 0;
}

void seq_post(uint8_t cmd, int16_t arg)
{
    uint32_t w = cmd_w;
    if (w - cmd_r >= CMDS)
        return;                           /* (full: the oldest are still waiting; this one is dropped) */
    cmdq[w % CMDS].cmd = cmd;
    cmdq[w % CMDS].arg = arg;
    cmd_w = w + 1u;
}

int seq_laya_for(const taal_t *t, float tempo, int current)
{
    float vb = (float)t->vilambit_below, da = (float)t->drut_above;
    if (tempo < vb * 0.95f)
        return LAYA_VILAMBIT;
    if (tempo > da * 1.05f)
        return LAYA_DRUT;
    if (tempo > vb * 1.05f && tempo < da * 0.95f)
        return LAYA_MADHYA;
    if (current < 0)                      /* (no current one: no hysteresis) */
        return tempo < vb ? LAYA_VILAMBIT : tempo > da ? LAYA_DRUT : LAYA_MADHYA;
    return current;
}

/* ------------------------------------------------------------------------------------------ the queue --- */
static void push(mt_t t, uint8_t bol, uint8_t vel)
{
    uint32_t i;
    if (S.nq >= QMAX)
        return;
    if (S.have_last && mt_diff(t, S.last_t) <= 0.0f)
        t = mt(S.last_t.m, S.last_t.f + 1e-6f);   /* never before the stroke before it */
    S.last_t = t;
    S.have_last = 1;
    i = S.nq++;
    while (i && mt_diff(S.q[i - 1].t, t) > 0.0f) {   /* (almost always appended in order) */
        S.q[i] = S.q[i - 1];
        i--;
    }
    S.q[i].t = t;
    S.q[i].bol = bol;
    S.q[i].vel = vel;
}

/* ---------------------------------------------------------------------------------------- emphasis --- */
/* how much louder or softer a stroke is than the beat's middle, in dB, before the EMPHASIS knob scales it: the taal's
 * shape (sam strongest, a tali's start lifted, khali lighter, the matra before sam leaning in), where in the matra
 * (off-beats softer, quarter-beats softer still), and the stroke (an open bayan full, the dayan alone a little lighter,
 * closed strokes clearly lighter) */
static float emphasis_db(uint32_t m, uint32_t k, uint32_t div, uint8_t bol)
{
    const taal_t *t = S.t;
    int starts, vib = lib_vibhag_of(t, (int)m, &starts);
    int mark = t->vibhag_mark[vib];
    const bol_t *b = &BOLS[bol];
    float d = 0.0f;
    if (k == 0) {
        if (m == 0)
            d += mark == MARK_SAM_KHALI ? 2.5f : 3.5f;
        else if (starts)
            d += mark == MARK_KHALI ? -0.5f : 2.0f;
        if (m + 1u == t->matras)
            d += 1.0f;
    } else {
        d += 2u * k == div ? -3.5f : -5.5f;
    }
    if (m && mark == MARK_KHALI)
        d -= 1.5f;
    if (b->bayan == ST_GE || b->bayan == ST_GHE)
        d += 0.5f;
    else if (b->dayan == ST_TE || b->dayan == ST_RE || b->bayan == ST_KE || b->bayan == ST_KAT)
        d -= 3.0f;
    else
        d -= 1.0f;
    return d;
}

/* dB to the voice's velocity: its gain goes as velocity^1.5 (tabla.c), so +3 dB is a factor 10^(3/30); the middle of
 * the beat sits at 88, which leaves about 5 dB above it for sam and a tihai's landing */
static uint8_t velocity_for(float db, const seq_in_t *in)
{
    float f = 88.0f * fm_exp2f(db * 0.110730936f);       /* 10^(db / 30) */
    f *= 1.0f + in->human_vel * rng_bi(&S.rng);
    return (uint8_t)(f < 4.0f ? 4.0f : f > 127.0f ? 127.0f : f);
}

/* one stroke at matra am, part k of div; timing wanders by the humanise amount, but sam never comes early and no
 * stroke leaves its own part of the matra. accent: the slot's own (library.h: 100 none, 4 a dB); beat: whether the
 * beat's emphasis applies (a theka) or the phrase carries its own shape (a fill, a tihai) */
static void stroke(uint32_t am, uint32_t k, uint32_t div, uint8_t bol, uint8_t accent, const seq_in_t *in, int on_sam,
                   int beat)
{
    float f = (float)k / (float)div;
    float db = ((float)accent - (float)ACCENT_NONE) * 0.25f;
    uint32_t m = am - S.cyc_start;
    if (beat)
        db += emphasis_db(m < S.t->matras ? m : 0u, k, div, bol);
    else if (k)
        db -= 2u * k == div ? 0.8f : 1.4f;    /* (inside a phrase: half-beats a touch lighter, quarters under them) */
    db *= in->emphasis;
    if (in->human_ms > 0.0f) {
        float j = in->human_ms * 0.001f * in->tempo / 60.0f * rng_bi(&S.rng);
        float lim = 0.3f / (float)div;
        if (j > lim) j = lim;
        if (j < -lim) j = -lim;
        if (on_sam && k == 0 && j < 0.0f)
            j = -j;
        f += j;
    }
    push(mt(am, f), bol, velocity_for(db, in));
}

/* ---------------------------------------------------------------------------------------- intensity --- */
/* how many of a version's strokes play at intensity i (below 50): 2 at 1, the vibhag starts at 25, all at 50 */
static uint32_t keep_count(const version_t *v, int i)
{
    int32_t n = v->nstrokes, k1 = n < 2 ? n : 2, k25 = S.t->nvibhag, k;
    if (k25 < k1) k25 = k1;
    if (k25 > n) k25 = n;
    if (i <= 25)
        k = k1 + ((k25 - k1) * (i - 1) + 12) / 24;
    else
        k = k25 + ((n - k25) * (i - 25) + 12) / 25;
    return (uint32_t)(k < 1 ? 1 : k > n ? n : k);
}

static int intensity_at(uint32_t am, int dial)
{
    if (S.bu_on && am >= S.bu_s0) {
        uint32_t span = S.bu_ts > S.bu_s0 ? S.bu_ts - S.bu_s0 : 1u;
        if (am >= S.bu_ts)
            return 100;
        return dial + ((100 - dial) * (int)(am - S.bu_s0 + 1u) + (int)span / 2) / (int)span;
    }
    return dial;
}

/* ------------------------------------------------------------------------------------------- at sam --- */
static void on_sam(uint32_t am, const seq_in_t *in)
{
    uint32_t i, M;
    if (S.pend_taal >= 0) {               /* another taal: from its sam, its first variation; anything queued goes */
        S.ti = (uint8_t)S.pend_taal;
        S.t = &TAALS[S.ti];
        S.vi = 0;
        S.pend_taal = -1;
        S.pend_var = -1;
        S.ph = 0;
        S.bu_on = 0;
    }
    if (S.pend_var >= 0) {
        S.vi = (uint8_t)S.pend_var;
        S.pend_var = -1;
    }
    S.laya = (uint8_t)seq_laya_for(S.t, in->tempo, am == 0 ? -1 : S.laya);
    M = S.t->matras;
    S.prev_cyc_start = S.cyc_start;
    S.cyc_start = am;
    S.next_sam = am + M;
    if (am)
        S.cycle++;
    /* this cycle's fill order: the taal's, a few neighbours swapped so filling never sounds the same twice */
    for (i = 0; i < M; i++)
        S.fo[i] = S.t->fill_order[i];
    if (in->human_ms > 0.0f || in->human_vel > 0.0f)
        for (i = 0; i + 1u < M; i++)
            if (rng_uni(&S.rng) < 0.25f) {
                uint8_t x = S.fo[i];
                S.fo[i] = S.fo[i + 1u];
                S.fo[i + 1u] = x;
            }
    /* auto mode: now and then a fill into the next sam, or another variation from it */
    if (in->auto_cycles > 0 && am && !S.ph && !S.bu_on && ++S.auto_count >= (uint32_t)in->auto_cycles) {
        const variation_t *v = &S.t->vars[S.vi];
        S.auto_count = 0;
        if (S.t->nvar > 1 && rng_uni(&S.rng) < 0.4f) {
            uint32_t nv = (S.vi + 1u + rng_u32(&S.rng) % (S.t->nvar - 1u)) % S.t->nvar;
            S.pend_var = (int8_t)nv;
        } else if (v->nfill && v->fills[0].matras - 1u <= M) {
            S.ph = &v->fills[rng_u32(&S.rng) % v->nfill];
            S.ph_start = S.next_sam - (S.ph->matras - 1u);
            S.ph_kind = 1;
        }
    }
}

/* ----------------------------------------------------------------------------------- one matra made --- */
static void make_matra(uint32_t am, const seq_in_t *in)
{
    const version_t *ver;
    uint32_t m, k, s0 = 0, div, n0 = S.nq;
    int sam_here = 0, inten;
    if (am == S.next_sam) {
        if (S.stopping && am == S.stop_at) {     /* the stop: Dha on sam, and nothing after it */
            push(mt(am, 0.0f), bol_dha, velocity_for(4.0f * in->emphasis, in));
            S.gen_stopped = 1;
            return;
        }
        sam_here = 1;
        on_sam(am, in);
    }
    m = am - S.cyc_start;
    ver = lib_version(&S.t->vars[S.vi], S.laya);
    inten = intensity_at(am, in->intensity);
    /* a fill or tihai covering this matra plays at or above the current intensity (subdivision density & dynamics) */
    if (S.ph && am >= S.ph_start && am < S.ph_start + S.ph->matras) {
        uint32_t j = am - S.ph_start, off = 0;
        int ph_int = inten < 50 ? 50 : inten, on_last = (j + 1u == S.ph->matras);
        if (ver->nstrokes >= 2u * S.t->matras && ph_int < 75)
            ph_int = 75;
        S.eff_int = (uint8_t)ph_int;
        for (k = 0; k < j; k++)
            off += S.ph->div[k];
        div = S.ph->div[j];
        if (on_last) {                         /* the final bol on sam: one decisive landing stroke */
            int lift = 8 + (ph_int > 50 ? (ph_int - 50) * 12 / 50 : 0);   /* +2 dB, up to +5 at 100 */
            for (k = 0; k < div; k++) {
                const slot_t *sl = &S.ph->slots[off + k];
                int v = sl->vel + lift;
                if (sl->bol >= 2)
                    stroke(am, k, div, sl->bol, (uint8_t)(v > 250 ? 250 : v), in, sam_here, 0);
            }
            S.ph = 0;
            S.bu_on = 0;
        } else if (div == 1u && S.ph->slots[off].bol < 2) {
            /* a gap ('-'): the breath that makes a tihai a tihai. Silent, or at high intensity a ghost roll well
             * under the phrase (-7 dB) so the groove's density holds while the landings still stand out */
            if (ph_int > 75 && FILLERS[bol_dha].in4[0]) {
                stroke(am, 1, 4, FILLERS[bol_dha].in4[1], ACCENT_NONE - 28, in, sam_here, 0);
                stroke(am, 2, 4, FILLERS[bol_dha].in4[2], ACCENT_NONE - 28, in, sam_here, 0);
                stroke(am, 3, 4, FILLERS[bol_dha].in4[3], ACCENT_NONE - 24, in, sam_here, 0);
            }
        } else if (div == 1u && S.ph->slots[off].bol >= 2 && S.ph_kind == 2) {
            /* a tihai phrase's landing bol (Dha, Dhi, Tin): one stroke, +1 dB over its written shape so even the first
             * repeat stands over the theka's loudest beat, held under 4.5 dB so the three still grow into sam */
            int v = S.ph->slots[off].vel + 4;
            stroke(am, 0, 1, S.ph->slots[off].bol, (uint8_t)(v > ACCENT_NONE + 18 ? ACCENT_NONE + 18 : v), in, sam_here, 0);
        } else if (div == 1u && S.ph->slots[off].bol >= 2) {
            uint8_t b0 = S.ph->slots[off].bol, v0 = S.ph->slots[off].vel;
            uint8_t vsub = v0 > 4u ? (uint8_t)(v0 - 4u) : v0;
            if (ph_int > 65 && FILLERS[b0].in4[0]) {
                for (k = 0; k < 4u; k++)
                    stroke(am, k, 4, FILLERS[b0].in4[k], k ? vsub : v0, in, sam_here, 0);
            } else if (S.ph_kind == 2 && FILLERS[b0].in2[0]) {
                stroke(am, 0, 2, FILLERS[b0].in2[0], v0, in, sam_here, 0);
                stroke(am, 1, 2, FILLERS[b0].in2[1], vsub, in, sam_here, 0);
            } else {
                stroke(am, 0, 1, b0, v0, in, sam_here, 0);
            }
        } else if (div == 2u && ph_int > 65 && S.ph->slots[off].bol >= 2 && S.ph->slots[off + 1u].bol >= 2) {
            uint8_t b0 = S.ph->slots[off].bol, b1 = S.ph->slots[off + 1u].bol;
            uint8_t v0 = S.ph->slots[off].vel, v1 = S.ph->slots[off + 1u].vel;
            if (FILLERS[b0].in4[0] && b1 == FILLERS[b0].in4[3]) {
                /* e.g. Ki/Ta -> Ki/Ta/Ki/Ta (keeps the closing Ta into Dha / Sam) */
                stroke(am, 0, 4, b0, v0, in, sam_here, 0);
                stroke(am, 1, 4, b1, v1, in, sam_here, 0);
                stroke(am, 2, 4, b0, v0, in, sam_here, 0);
                stroke(am, 3, 4, b1, v1, in, sam_here, 0);
            } else if (FILLERS[b0].in4[0]) {
                /* e.g. Ti/Ra -> Ti/Ra/Ki/Ta, Dha/Ti -> Dha/Ra/Ki/Ta */
                for (k = 0; k < 4u; k++)
                    stroke(am, k, 4, FILLERS[b0].in4[k], k ? v1 : v0, in, sam_here, 0);
            } else {
                stroke(am, 0, 2, b0, v0, in, sam_here, 0);
                stroke(am, 1, 2, b1, v1, in, sam_here, 0);
            }
        } else {
            for (k = 0; k < div; k++) {
                const slot_t *sl = &S.ph->slots[off + k];
                if (sl->bol >= 2)
                    stroke(am, k, div, sl->bol, sl->vel, in, sam_here, 0);
            }
        }
        S.counts[m & 31u] = (uint8_t)(S.nq - n0);
        return;
    }
    for (k = 0; k < m; k++)
        s0 += ver->theka.div[k];
    div = ver->theka.div[m];
    S.eff_int = (uint8_t)inten;
    if (inten <= 50) {                     /* thinning: the highest-ranked strokes stay */
        uint32_t keep = inten >= 50 ? 0xFFFFu : keep_count(ver, inten);
        uint16_t floor_rank = keep >= 0xFFFFu ? 1u : (uint16_t)(65536u - keep);
        for (k = 0; k < div; k++) {
            const slot_t *sl = &ver->theka.slots[s0 + k];
            if (sl->bol >= 2 && ver->rank[s0 + k] >= floor_rank)
                stroke(am, k, div, sl->bol, sl->vel, in, sam_here, 1);
        }
    } else {                                /* filling: matras into the next vibhag first, split in 2, then in 4 */
        uint32_t M = S.t->matras, p = 0, target = 1;
        uint8_t first = 0, fvel = ACCENT_NONE;
        float x = (float)(inten - 50) / 50.0f;
        while (p < M && S.fo[p] != m)
            p++;
        if ((float)p < x * (float)M)
            target = 2;
        if ((float)p < (x - 0.5f) * 2.0f * (float)M)
            target = 4;
        for (k = 0; k < div && !first; k++)
            if (ver->theka.slots[s0 + k].bol >= 2) {
                first = ver->theka.slots[s0 + k].bol;
                fvel = ver->theka.slots[s0 + k].vel;
            }
        if (target <= div || !first || !FILLERS[first].in2[0]) {
            for (k = 0; k < div; k++) {
                const slot_t *sl = &ver->theka.slots[s0 + k];
                if (sl->bol >= 2)
                    stroke(am, k, div, sl->bol, sl->vel, in, sam_here, 1);
            }
        } else if (target == 2) {             /* (the fillers take the beat's emphasis for their places) */
            stroke(am, 0, 2, FILLERS[first].in2[0], fvel, in, sam_here, 1);
            stroke(am, 1, 2, FILLERS[first].in2[1], ACCENT_NONE, in, sam_here, 1);
        } else {
            for (k = 0; k < 4u; k++)
                stroke(am, k, 4, FILLERS[first].in4[k], k ? ACCENT_NONE : fvel, in, sam_here, 1);
        }
    }
    S.counts[m & 31u] = (uint8_t)(S.nq - n0);
}

/* ------------------------------------------------------------------------------------------ commands --- */
/* the first sam at or after `from` that a phrase of L matras (its last on sam) can end on */
static uint32_t sam_that_fits(uint32_t L, uint32_t from)
{
    uint32_t e = S.next_sam;
    while (e < from + (L - 1u))
        e += S.t->matras;
    return e;
}

static void command(uint8_t c, int16_t a, const seq_in_t *in)
{
    const variation_t *v = &S.t->vars[S.vi];
    switch (c) {
    case SQ_START:
        if (S.playing)
            break;
        S.playing = 1;
        S.stopping = S.gen_stopped = 0;
        S.pos_m = S.pos_q = 0;
        S.gen_upto = 0;
        S.next_sam = 0;
        S.cyc_start = S.prev_cyc_start = 0;
        S.cycle = 0;
        S.nq = 0;
        S.have_last = 0;
        S.ph = 0;
        S.bu_on = 0;
        S.auto_count = 0;
        break;
    case SQ_STOP:
        if (!S.playing)
            break;
        if (S.stopping) {
            S.playing = 0;
            S.nq = 0;
            break;
        }
        S.stopping = 1;
        S.stop_at = S.next_sam >= S.gen_upto ? S.next_sam : S.next_sam + S.t->matras;
        break;
    case SQ_STOP_NOW:
        S.playing = 0;
        S.nq = 0;
        break;
    case SQ_TAAL:
        if (a < 0 || a >= NTAALS)
            break;
        if (S.playing)
            S.pend_taal = (int8_t)a;
        else {
            S.ti = (uint8_t)a;
            S.t = &TAALS[a];
            S.vi = 0;
        }
        break;
    case SQ_VAR:
        if (a < 0 || a >= (S.pend_taal >= 0 ? TAALS[S.pend_taal].nvar : S.t->nvar))
            break;
        if (S.playing)
            S.pend_var = (int8_t)a;
        else
            S.vi = (uint8_t)a;
        break;
    case SQ_FILL:
        if (!S.playing || !v->nfill)
            break;
        S.ph = &v->fills[rng_u32(&S.rng) % v->nfill];
        S.ph_start = sam_that_fits(S.ph->matras, S.gen_upto) - (S.ph->matras - 1u);
        S.ph_kind = 1;
        S.bu_on = 0;
        break;
    case SQ_TIHAI_IN:
        if (!S.playing)
            break;
        if (a <= 0) {
            S.ph = 0;
            S.bu_on = 0;
            break;
        }
        S.ph = &v->tihais[rng_u32(&S.rng) % v->ntihai];
        S.ph_kind = 2;
        if (a == 1) {
            S.ph_start = sam_that_fits(S.ph->matras, S.gen_upto) - (S.ph->matras - 1u);
            S.bu_on = 0;
        } else {
            uint32_t s0 = S.next_sam, e = s0 + (uint32_t)a * S.t->matras;
            while (e - (S.ph->matras - 1u) < s0)
                e += S.t->matras;
            S.ph_start = e - (S.ph->matras - 1u);
            S.bu_on = 1;
            S.bu_s0 = s0;
            S.bu_ts = S.ph_start;
        }
        break;
    case SQ_CANCEL:
        S.pend_var = -1;
        if (S.ph && S.ph_start >= S.gen_upto)
            S.ph = 0;
        S.bu_on = 0;
        break;
    default:
        break;
    }
    (void)in;
}

/* ---------------------------------------------------------------------------------------- the block --- */
uint32_t seq_block(uint32_t n, const seq_in_t *in, seq_ev_t *out, uint32_t max)
{
    uint32_t got = 0, i, drop = 0, step, eq, em;
    float rate;
    mt_t end, pos;
    while (cmd_r != cmd_w) {
        command(cmdq[cmd_r % CMDS].cmd, cmdq[cmd_r % CMDS].arg, in);
        cmd_r++;
    }
    S.tempo = in->tempo;
    if (!S.playing)
        return 0;
    rate = in->tempo * (1.0f / (60.0f * 44100.0f));
    step = (uint32_t)(int32_t)(rate * 4294967296.0f * (float)n + 0.5f);   /* the block's advance, 2^-32 matras
                                                                             (< 2^31 up to 720 a minute) */
    eq = S.pos_q + step;
    em = S.pos_m + (eq < S.pos_q);
    pos = mt(S.pos_m, (float)(S.pos_q >> 8) * (1.0f / 16777216.0f));
    end = mt(em, (float)(eq >> 8) * (1.0f / 16777216.0f));
    while (!S.gen_stopped && (float)(int32_t)(S.gen_upto - end.m) < end.f + LOOKAHEAD)
        make_matra(S.gen_upto++, in);
    for (i = 0; i < S.nq && mt_diff(S.q[i].t, end) < 0.0f; i++) {
        float off = mt_diff(S.q[i].t, pos) / rate;
        if (got < max) {
            out[got].offset = off <= 0.0f ? 0u : off >= (float)(n - 1u) ? n - 1u : (uint32_t)(off + 0.5f);
            out[got].bol = S.q[i].bol;
            out[got].vel = S.q[i].vel;
            got++;
            S.last_bol = S.q[i].bol;
            S.bols++;
        }
        drop++;
    }
    for (i = drop; i < S.nq; i++)
        S.q[i - drop] = S.q[i];
    S.nq -= drop;
    S.pos_m = em;
    S.pos_q = eq;
    if (S.gen_stopped && S.nq == 0 && mt_diff(end, mt(S.stop_at, 0.0f)) > 0.0f)
        S.playing = 0;
    return got;
}

void seq_state(seq_state_t *s)
{
    uint32_t i, cur = S.pos_m, start = cur >= S.cyc_start ? S.cyc_start : S.prev_cyc_start;
    s->playing = S.playing;
    s->stopping = S.stopping;
    s->taal = S.ti;
    s->var = S.vi;
    s->laya = S.laya;
    s->queued_var = S.pend_var;
    s->matra = S.playing ? (uint16_t)((cur - start) % S.t->matras) : 0;
    s->frac = S.playing ? (float)(S.pos_q >> 8) * (1.0f / 16777216.0f) : 0.0f;
    s->cycle = S.cycle;
    s->last_bol = S.last_bol;
    s->bols = S.bols;
    s->intensity = S.eff_int;
    s->phrase = S.ph && cur >= S.ph_start ? S.ph_kind : 0;
    if (S.ph && S.ph_kind == 2) {
        uint32_t land = S.ph_start + S.ph->matras - 1u;
        s->tihai_left = (int8_t)(land > cur ? (land - 1u - start) / S.t->matras : 0);
    } else {
        s->tihai_left = -1;
    }
    for (i = 0; i < 32u; i++)
        s->strokes[i] = S.counts[i];
}
