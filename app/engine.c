/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Riyaz authors */
#include "plat.h"
#include "engine.h"
#include "params.h"
#include "space.h"
#include "seq.h"

#define MAXB 256u                         /* app.h APP_BLOCK */

static tanpura_t *tp;                    /* both in the RAM pool, kept by app.c */
static shruti_t sh;
static space_t sp;
static float tl[MAXB], tr[MAXB], ts[MAXB];   /* the second core's: the tanpuras */
static float ml[MAXB], mr[MAXB], ms[MAXB];   /* the first core's: everything else */
static tp_params_t tpp[2];
static sh_params_t shp;
static sp_params_t spp;
static tuning_t tun;
static int cores2;
static float gain_now, peak;
static uint32_t job_n;
static uint32_t strokes;
static seq_ev_t evs[48];
static tabla_t tb;
static bank_t bank;
static int bank_ok;
static tb_params_t tbp;
/* auditions: the frame side posts, the render takes (single producer, single consumer) */
static struct { uint8_t bol, vel; uint32_t delay; } aud[16];
static volatile uint32_t aud_w, aud_r;
static struct { uint8_t which, vel; int8_t swara, octave; } tp_aud[16];
static volatile uint32_t tp_aud_w, tp_aud_r;

void engine_audition(uint8_t bol, uint8_t vel, uint32_t delay)
{
    uint32_t w = aud_w;
    if (w - aud_r >= 16u)
        return;
    aud[w & 15u].bol = bol;
    aud[w & 15u].vel = vel;
    aud[w & 15u].delay = delay;
    aud_w = w + 1u;
}

void engine_tanpura_key(uint8_t which, int8_t swara, int8_t octave, uint8_t vel)
{
    uint32_t w = tp_aud_w;
    if (w - tp_aud_r >= 16u)
        return;
    tp_aud[w & 15u].which = which & 1u;
    tp_aud[w & 15u].swara = swara;
    tp_aud[w & 15u].octave = octave;
    tp_aud[w & 15u].vel = vel;
    tp_aud_w = w + 1u;
}

/* the params, once a block, into each instrument's own struct */
static void read_params(void)
{
    int w, i;
    tun.sa_semi = pgeti(P_SA);
    tun.sa_cents = pget(P_SA_CENTS);
    tun.a4_hz = pget(P_A4);
    tun.scheme = (uint8_t)pgeti(P_SCHEME);
    for (w = 0; w < 2; w++) {
        tp_params_t *p = &tpp[w];
        static const uint8_t ORD[4][6] = {{0, 1, 2, 3, 4, 5}, {1, 2, 3, 0, 4, 5}, {0, 2, 1, 3, 4, 5}, {3, 0, 1, 2, 4, 5}};
        int o = pgeti(P_TP(w, ORDER)) & 3;
        p->on = (uint8_t)pgeti(P_TP(w, ON));
        p->nstrings = (uint8_t)pgeti(P_TP(w, NSTR));
        for (i = 0; i < TP_MAX_STR; i++) {
            int b = P_TP(w, S1_SW) + 4 * i;
            p->swara[i] = (int8_t)pgeti(b);
            p->octave[i] = (int8_t)pgeti(b + 1);
            p->cents[i] = pget(b + 2);
            p->slevel[i] = pget(b + 3);
            p->order[i] = ORD[o][i];
        }
        if (p->nstrings > 4)                  /* a 5th and 6th string join the order at its end */
            for (i = 4; i < TP_MAX_STR; i++)
                p->order[i] = (uint8_t)i;
        p->cycle_s = pget(P_TP(w, CYCLE));
        p->pause = pget(P_TP(w, PAUSE));
        p->humanise = pget(P_TP(w, HUMAN));
        p->offset = pget(P_TP(w, OFFSET));
        p->jawari = pget(P_TP(w, JAWARI));
        p->settle_s = pget(P_TP(w, SETTLE));
        p->bright = pget(P_TP(w, BRIGHT));
        p->decay_s = pget(P_TP(w, DECAY));
        p->body = pget(P_TP(w, BODY));
        p->cutoff_hz = pget(P_TP(w, CUTOFF));
        p->reso = pget(P_TP(w, RESO));
        p->drift = pget(P_TP(w, DRIFT));
        p->detune = pget(P_TP(w, DETUNE));
        p->level = pget(P_TP(w, LEVEL)) * 0.60f;   /* 50% dial = old 30% loudness */
        p->pan = pget(P_TP(w, PAN));
        p->width = pget(P_TP(w, WIDTH));
        p->send = pget(P_TP(w, SEND));
    }
    shp.on = (uint8_t)pgeti(P_SH_ON);
    for (i = 0; i < SH_REEDS; i++) {
        shp.open[i] = (uint8_t)pgeti(P_SH_OPEN0 + i);
        shp.cents[i] = pget(P_SH_CENTS0 + i);
    }
    shp.breath = pget(P_SH_BREATH);
    shp.rate_s = pget(P_SH_RATE);
    shp.bright = pget(P_SH_BRIGHT);
    shp.beat = pget(P_SH_BEAT);
    shp.nasal = pget(P_SH_NASAL);
    shp.attack_s = pget(P_SH_ATTACK);
    shp.release_s = pget(P_SH_RELEASE);
    shp.drift = pget(P_SH_DRIFT);
    shp.level = pget(P_SH_LEVEL) * 0.60f;          /* 50% dial = old 30% loudness */
    shp.pan = pget(P_SH_PAN);
    shp.send = pget(P_SH_SEND);
    spp.size = pget(P_SP_SIZE);
    spp.damp = pget(P_SP_DAMP);
    spp.width = pget(P_SP_WIDTH);
    spp.level = pget(P_SP_LEVEL);
}

void engine_init(int two_cores, tanpura_t *tp_mem, float *space_mem, const uint8_t *bank_p, uint32_t bank_len)
{
    bank_ok = bank_open(&bank, bank_p, bank_len) == 0;
    tabla_init(&tb, 0x7AB1Au);
    tp = tp_mem;
    tanpura_init(&tp[0], 0x1234u);
    tanpura_init(&tp[1], 0x8765u);
    shruti_init(&sh, 0x55AAu);
    space_init(&sp, space_mem);
    cores2 = two_cores;
    read_params();
    seq_init(0x5EEDu);
}

static void clear(float *a, uint32_t n)
{
    uint32_t i;
    for (i = 0; i < n; i++)
        a[i] = 0.0f;
}

/* the second core's job: both tanpuras, into their own buffers (nothing the first core writes) */
static void tanpura_job(uint32_t n)
{
    clear(tl, n);
    clear(tr, n);
    clear(ts, n);
    tanpura_render(&tp[0], &tpp[0], &tun, tl, tr, ts, n);
    tanpura_render(&tp[1], &tpp[1], &tun, tl, tr, ts, n);
}

void engine_render(int32_t *lr, uint32_t n, uint32_t master_q12)
{
    uint32_t i;
    int on2;
    float gain = (float)master_q12 / 4096.0f * 8300000.0f * pget(P_MASTER_TRIM), pk = 0.0f;
    if (n > MAXB)
        n = MAXB;
    read_params();
    /* drain keyboard tanpura plucks BEFORE handing tanpura_job to the second core (no shared-state race) */
    while (tp_aud_r != tp_aud_w) {
        uint32_t idx = tp_aud_r & 15u;
        tanpura_pluck_note(&tp[tp_aud[idx].which & 1u], tp_aud[idx].swara, tp_aud[idx].octave,
                           0.45f + (float)tp_aud[idx].vel * (0.65f / 127.0f));
        tp_aud_r++;
    }
    job_n = n;
    on2 = cores2 && plat_cpu2_on() && plat_cpu2_run(tanpura_job, n);
    clear(ml, n);
    clear(mr, n);
    clear(ms, n);
    {
        seq_in_t in;
        uint32_t k, got;
        in.tempo = pget(P_TEMPO);
        in.intensity = pgeti(P_INTENSITY);
        in.human_ms = pget(P_HUMAN_T);
        in.human_vel = pget(P_HUMAN_V) * 0.01f;
        in.emphasis = pget(P_EMPHASIS) * (1.0f / 60.0f);
        in.auto_cycles = 0;                   /* cycle sequencer is driven by app.c using the Home white-key macros */
        in.laya_lock = pgeti(P_LAYA_LOCK);
        got = seq_block(n, &in, evs, 48);
        for (k = 0; k < got; k++)
            tabla_strike(&tb, evs[k].bol, evs[k].vel, evs[k].offset);
        while (aud_r != aud_w) {
            tabla_strike(&tb, aud[aud_r & 15u].bol, aud[aud_r & 15u].vel, aud[aud_r & 15u].delay);
            aud_r++;
        }
        strokes += got;
        tbp.sa_hz = tuning_sa_hz(&tun);
        tbp.dayan_cents = pget(P_DAYAN);
        tbp.level = pget(P_TABLA_LEVEL) * 1.728f;  /* 50% dial = old 80% loudness */
        tbp.send = pget(P_TABLA_SEND);
        tbp.meend_cents = pget(P_MEEND);
        tbp.bayan_bias = pget(P_BAYAN_LEVEL) - 1.0f;
        tbp.width = pget(P_TABLA_WIDTH);
        tabla_render(&tb, &bank, &tbp, ml, mr, ms, n);
    }
    shruti_render(&sh, &shp, &tun, ml, mr, ms, n);
    if (!on2 || plat_cpu2_wait() != 0)
        tanpura_job(n);                       /* one core, or the job was dropped: do it here */
    for (i = 0; i < n; i++) {
        ml[i] += tl[i];
        mr[i] += tr[i];
        ms[i] += ts[i];
    }
    space_render(&sp, &spp, ms, ml, mr, n);
    for (i = 0; i < n; i++) {
        float a, b;
        gain_now += (gain - gain_now) * 0.004f;
        a = fm_tanhf(ml[i]);                   /* a soft ceiling: never a hard clip */
        b = fm_tanhf(mr[i]);
        if (fm_fabsf(a) > pk) pk = fm_fabsf(a);
        if (fm_fabsf(b) > pk) pk = fm_fabsf(b);
        lr[2 * i] = (int32_t)(a * gain_now);
        lr[2 * i + 1] = (int32_t)(b * gain_now);
    }
    peak = pk;
}

void engine_panic(void)
{
    live[P_TP1_ON] = live[P_TP2_ON] = live[P_SH_ON] = 0.0f;
    seq_post(SQ_STOP_NOW, 0);
    tabla_silence(&tb);
    gain_now = 0.0f;
}

const tanpura_t *engine_tanpura(int which) { return &tp[which & 1]; }
const shruti_t *engine_shruti(void) { return &sh; }
int engine_two_cores(void) { return cores2 && plat_cpu2_on(); }
float engine_peak(void) { return peak; }
float engine_drum(int bayan) { return tb.drum[bayan & 1]; }
int engine_bank(void) { return !bank_ok ? 0 : (bank.flags & BANK_STAND_IN) ? 1 : 2; }
uint32_t engine_strokes(void) { return strokes; }
