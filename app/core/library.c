/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Riyaz authors */
#include "library.h"

const version_t *lib_version(const variation_t *v, int laya)
{
    static const int8_t NEAR[NLAYA][NLAYA] = {{LAYA_VILAMBIT, LAYA_MADHYA, LAYA_DRUT},
                                              {LAYA_MADHYA, LAYA_VILAMBIT, LAYA_DRUT},
                                              {LAYA_DRUT, LAYA_MADHYA, LAYA_VILAMBIT}};
    int i;
    if (laya < 0 || laya >= NLAYA)
        laya = LAYA_MADHYA;
    for (i = 0; i < NLAYA; i++)
        if (v->laya[NEAR[laya][i]].theka.matras)
            return &v->laya[NEAR[laya][i]];
    return &v->laya[LAYA_MADHYA];
}

int lib_vibhag_of(const taal_t *t, int matra, int *starts)
{
    int i, s = 0;
    for (i = 0; i < t->nvibhag; i++) {
        if (matra < s + t->vibhag_len[i]) {
            if (starts)
                *starts = matra == s;
            return i;
        }
        s += t->vibhag_len[i];
    }
    if (starts)
        *starts = 0;
    return t->nvibhag - 1;
}
