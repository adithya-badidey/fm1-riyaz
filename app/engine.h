/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Riyaz authors */
/* The audio engine (DESIGN.md Section 4): reads the params once a block and renders every instrument. The two
 * tanpuras go to the second core when it runs; the shruti box (and the tabla) stay on the first; the space and the
 * master after both. The UI only reads what it shows from here. */
#pragma once
#include <stdint.h>
#include "tanpura.h"
#include "shruti.h"
#include "seq.h"
#include "tabla.h"

#include "space.h"
#define ENGINE_SPACE_FLOATS SPACE_MEM_FLOATS
/* tp_mem: two tanpuras, space_mem: ENGINE_SPACE_FLOATS floats; both big, so the caller puts them in the RAM pool */
void engine_init(int two_cores, tanpura_t *tp_mem, float *space_mem, const uint8_t *bank, uint32_t bank_len);
/* a bol played now (a key with the tabla stopped), `delay` frames from the next block: groups are several */
void engine_audition(uint8_t bol, uint8_t vel, uint32_t delay);
/* a note plucked on a tanpura from the keyboard on the tanpura screens (sounds even while the drone is off) */
void engine_tanpura_key(uint8_t which, int8_t swara, int8_t octave, uint8_t vel);
int engine_bank(void);                    /* 0 no sample bank (silent tabla), 1 stand-in strokes, 2 the recordings */
void engine_render(int32_t *lr, uint32_t n, uint32_t master_q12);
void engine_panic(void);

/* for the screen (read on the frame side; values are snapshots, never written there) */
const tanpura_t *engine_tanpura(int which);
const shruti_t *engine_shruti(void);
int engine_two_cores(void);               /* 1 while the second core takes the tanpuras */
float engine_peak(void);                  /* the output's peak over the last block, 0..1 */
/* the tabla's two drums: how hard each was last struck, falling (0..1), for the meters and the drums picture */
float engine_drum(int bayan);
uint32_t engine_strokes(void);            /* strokes the sequencer has sent since boot */
