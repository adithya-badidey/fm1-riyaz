#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Riyaz authors
"""Compile the taal library (app/taals/*.txt, Bhatkhande plain text: DESIGN.md decision D-2) into C tables
(app/core/taals_gen.c), checking it on the way: vibhags add up, bars fall on vibhag boundaries, every variation has a
version, a fill and a tihai, every fill and tihai ends on sam, every tihai is three equal phrases with equal gaps, every
bol exists.

  tools/gen_taals.py           write app/core/taals_gen.c
  tools/gen_taals.py --check   exit 1 if the committed file differs from what the text makes (CI)
"""
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
SRC = ROOT / "app" / "taals"
OUT = ROOT / "app" / "core" / "taals_gen.c"

STROKES = ["NA", "TIN", "TUN", "TE", "RE", "TAS", "GE", "GHE", "KE", "KAT"]
# bol -> (dayan stroke, bayan stroke); 0 and 1 are the rest and the hold
BOLS = [
    ("-", None, None), ("S", None, None),
    ("DHA", "NA", "GE"), ("DHIN", "TIN", "GE"), ("DHI", "TUN", "GE"), ("DHET", "TE", "GE"), ("DHIT", "TE", "GE"),
    ("TA", "NA", None), ("NA", "NA", None), ("TIN", "TIN", None), ("TUN", "TUN", None), ("TU", "TUN", None),
    ("TI", "TE", None), ("TE", "TE", None), ("TIT", "TE", None), ("RA", "RE", None), ("RE", "RE", None),
    ("TAS", "TAS", None),
    ("GE", None, "GE"), ("GHE", None, "GHE"), ("GIN", None, "GE"), ("GHEN", None, "GHE"),
    ("KE", None, "KE"), ("KA", None, "KE"), ("KI", None, "KE"), ("KAT", None, "KAT"),
    ("KRAN", "NA", "KE"),
]
BOL_ID = {n: i for i, (n, _, _) in enumerate(BOLS)}
OPEN_BAYAN = {"DHA", "DHIN", "DHI", "DHET", "DHIT", "GE", "GHE", "GIN", "GHEN"}


def die(f, line, msg):
    raise SystemExit(f"gen_taals: {f.name}:{line}: {msg}")


ACCENTS = {}                                 # (file, line, matra, slot) -> +dB, from "Dha!"


def parse_matras(f, ln, text):
    """'Dha Dhin/Dha | Tin' -> ([[bol ids], ...], [index of the first matra after each bar]); "Dha!" accents a bol"""
    matras, bars = [], []
    for tok in text.split():
        if tok == "|":
            bars.append(len(matras))
            continue
        parts = tok.split("/")
        if not 1 <= len(parts) <= 8:
            die(f, ln, f"'{tok}': 1 to 8 bols in a matra")
        ids = []
        for p in parts:
            if p.endswith("!"):
                ACCENTS[(f.name, ln, len(matras), len(ids))] = 3.0
                p = p[:-1]
            elif p.endswith("~~"):
                ACCENTS[(f.name, ln, len(matras), len(ids))] = -9.0
                p = p[:-2]
            elif p.endswith("~"):
                ACCENTS[(f.name, ln, len(matras), len(ids))] = -5.0
                p = p[:-1]
            u = p.upper()
            if u not in BOL_ID:
                die(f, ln, f"unknown bol '{p}' (add it to BOLS in tools/gen_taals.py)")
            ids.append(BOL_ID[u])
        matras.append(ids)
    return matras, bars


def is_tihai(tokens):
    """three equal phrases with two equal gaps: P g P g P"""
    n = len(tokens)
    for p in range(1, n // 3 + 1):
        if (n - 3 * p) % 2:
            continue
        g = (n - 3 * p) // 2
        a, b, c = tokens[:p], tokens[p + g:2 * p + g], tokens[2 * p + 2 * g:]
        gap1, gap2 = tokens[p:p + g], tokens[2 * p + g:2 * p + 2 * g]
        if a == b == c and gap1 == gap2:
            return True
    return False


def parse(f):
    t = {"file": f, "vars": [], "laya": (60, 200)}
    var = None
    for ln, raw in enumerate(f.read_text().splitlines(), 1):
        line = raw.split("#")[0].strip()
        if not line:
            continue
        key, _, rest = line.partition(" ")
        rest = rest.strip()
        if key == "taal":
            t["name"] = rest.upper()
        elif key == "vibhags":
            t["vibhags"] = [int(x) for x in rest.split()]
        elif key == "marks":
            t["marks"] = rest.split()
        elif key == "laya":
            lo, hi = (int(x) for x in rest.split())
            t["laya"] = (lo, hi)
        elif key == "variation":
            var = {"name": rest.upper(), "versions": {}, "fills": [], "tihais": [], "line": ln}
            t["vars"].append(var)
        elif key in ("vilambit", "madhya", "drut", "fill", "tihai"):
            if var is None:
                die(f, ln, f"'{key}' before any 'variation'")
            matras, bars = parse_matras(f, ln, rest)
            if key in ("fill", "tihai"):
                var[key + "s"].append((matras, ln))
            else:
                var["versions"][key] = (matras, bars, ln)
        else:
            die(f, ln, f"unknown line '{key}'")
    for k in ("name", "vibhags", "marks"):
        if k not in t:
            die(f, 1, f"no '{k}' line")
    if len(t["marks"]) != len(t["vibhags"]):
        die(f, 1, "one mark per vibhag")
    if t["marks"][0] not in ("X", "X0"):
        die(f, 1, "the first vibhag is sam (X, or X0 when it is also khali)")
    t["matras"] = sum(t["vibhags"])
    if not 1 <= t["matras"] <= 32:
        die(f, 1, "1 to 32 matras")
    starts, acc = [], 0
    for v in t["vibhags"]:
        starts.append(acc)
        acc += v
    t["starts"] = starts
    M = t["matras"]
    if not t["vars"]:
        die(f, 1, "no variation")
    for v in t["vars"]:
        if not v["versions"]:
            die(f, v["line"], f"variation {v['name']}: no version (madhya, vilambit or drut)")
        for lname, (matras, bars, ln) in v["versions"].items():
            if len(matras) != M:
                die(f, ln, f"{lname}: {len(matras)} matras, the taal has {M}")
            for b in bars:
                if b not in starts:
                    die(f, ln, f"{lname}: a bar after matra {b}, not on a vibhag boundary")
            if matras[0][0] < 2:
                die(f, ln, f"{lname}: sam must sound (not a rest or a hold)")
        if not v["fills"] or not v["tihais"]:
            die(f, v["line"], f"variation {v['name']}: needs a fill and a tihai (FR-6)")
        for kind in ("fills", "tihais"):
            for matras, ln in v[kind]:
                L = len(matras)
                if L < 2:
                    die(f, ln, f"{kind[:-1]}: at least two matras (its last is the sam)")
                if L - 1 > 4 * M:
                    die(f, ln, f"{kind[:-1]}: longer than four cycles")
                last = matras[-1]
                if len(last) != 1 or last[0] < 2:
                    die(f, ln, f"{kind[:-1]}: must end with one bol on sam")
                if kind == "tihais" and not is_tihai(["/".join(map(str, m)) for m in matras]):
                    die(f, ln, "tihai: not three equal phrases with equal gaps")
    return t


def ranks(t, matras):
    """a unique rank per slot: sam, then khali's start (the first tali when sam is khali), the other vibhag starts,
    the beats (second beats of each vibhag first), then the half-beats and the rest"""
    M = t["matras"]
    marks = t["marks"]
    order = [0]
    khali = [t["starts"][i] for i, m in enumerate(marks) if m == "0"]
    if marks[0] == "X0":
        khali = [t["starts"][i] for i, m in enumerate(marks) if m not in ("X", "X0", "0")]
    order += khali[:1]
    order += [s for s in t["starts"] if s not in order]
    for d in range(1, max(t["vibhags"])):
        for s, n in zip(t["starts"], t["vibhags"]):
            if d < n:
                order.append(s + d)
    beat_rank = {m: i for i, m in enumerate(order)}
    keys = []
    for m, slots in enumerate(matras):
        n = len(slots)
        for k, b in enumerate(slots):
            sound = b >= 2
            # position within the matra: 0 first, then 1/2, then 1/4 and 3/4, ...
            frac = k / n
            depth = next((d for d in range(4) if abs(frac * (1 << d) - round(frac * (1 << d))) < 1e-9), 4)
            keys.append((0 if sound else 1, 0 if k == 0 else 1, depth, beat_rank[m], k, m))
    idx = sorted(range(len(keys)), key=lambda i: keys[i])
    r = [0] * len(keys)
    for pos, i in enumerate(idx):
        r[i] = 65535 - pos if keys[i][0] == 0 else 0
    return r


def fill_order(t):
    """matras leading into the next vibhag first, the one into sam before the others"""
    out = []
    vib = list(zip(t["starts"], t["vibhags"]))
    vib = vib[-1:] + vib[:-1]
    for d in range(max(t["vibhags"])):
        for s, n in vib:
            if d < n:
                out.append(s + n - 1 - d)
    return out


def c_slots(matras, vels):
    return ", ".join(f"{{{b}, {v}}}" for ms, vs in zip(matras, vels) for b, v in zip(ms, vs))


def accent(db):
    """a slot's accent as stored: 100 is none, 4 a dB (library.h); the sequencer adds the beat's own emphasis"""
    return max(4, min(250, int(round(100 + 4 * db))))


def tihai_shape(matras):
    """dB per slot of a tihai: its three phrases start at or above a full beat and grow (+0.5, +1.75, +3.0 dB), each
    phrase's last bol leans (+1.25), and the landing on sam is the strongest (+5.0)"""
    toks = ["/".join(map(str, m)) for m in matras]
    n = len(toks)
    for p in range(1, n // 3 + 1):
        if (n - 3 * p) % 2:
            continue
        g = (n - 3 * p) // 2
        if toks[:p] == toks[p + g:2 * p + g] == toks[2 * p + 2 * g:] and toks[p:p + g] == toks[2 * p + g:2 * p + 2 * g]:
            break
    else:
        p, g = n, 0
    out = []
    for m, slots in enumerate(matras):
        rep_i = 0 if m < p + g else 1 if m < 2 * p + 2 * g else 2
        in_p = m - rep_i * (p + g)
        row = []
        for k, b in enumerate(slots):
            db = (0.75, 2.0, 3.25)[rep_i]
            if in_p == p - 1 and k == len(slots) - 1:
                db += 1.25
            if m == n - 1:
                db = 5.25
            row.append(db)
        out.append(row)
    return out


def velocities(t, matras, kind="theka", f=None, ln=None):
    """theka: none but the author's own ("Dha!"); a fill rises into sam; a tihai is shaped (tihai_shape)"""
    shape = tihai_shape(matras) if kind == "tihai" else None
    n = len(matras)
    out = []
    for m, slots in enumerate(matras):
        row = []
        for k, b in enumerate(slots):
            if kind == "tihai":
                db = shape[m][k]
            elif kind == "fill":
                db = 4.0 if m == n - 1 else -2.0 + 3.5 * m / max(1, n - 2)
            else:
                db = 0.0
            db += ACCENTS.get((f.name, ln, m, k), 0.0) if f else 0.0
            row.append(accent(db) if b >= 2 else 0)
        out.append(row)
    return out


def fillers():
    rows = []
    for name, d, b in BOLS:
        if name in ("-", "S"):
            rows.append(((0, 0), (0, 0, 0, 0)))
            continue
        me = BOL_ID[name]
        second = BOL_ID["GE"] if name in OPEN_BAYAN else BOL_ID["KE"]
        rows.append(((me, second), (me, BOL_ID["RA"], BOL_ID["KI"], BOL_ID["TA"])))
    return rows


def generate():
    taals = [parse(f) for f in sorted(SRC.glob("*.txt"))]
    order = [
        "TEENTAAL", "EKTAAL", "JHAPTAAL", "RUPAK", "KEHERWA", "DADRA",
        "DEEPCHANDI", "BHAJANI", "SITARKHANI", "JHUMRA", "TILWADA",
        "ADA CHAUTAAL", "DHAMAR", "PASHTO", "ARDHA JHAP",
    ]
    taals.sort(key=lambda t: (order.index(t["name"]) if t["name"] in order else 99, t["name"]))
    L = ["/* generated by tools/gen_taals.py from the .txt files in app/taals: do not edit */", '#include "library.h"', ""]
    L.append("const char *const STROKE_NAME[NSTROKES] = {" + ", ".join(f'"{s}"' for s in STROKES) + "};")
    st = lambda s: "ST_" + s if s else "ST_NONE"
    L.append("const bol_t BOLS[] = {" + ", ".join(f'{{"{n}", {st(d)}, {st(b)}}}' for n, d, b in BOLS) + "};")
    L.append(f"const uint8_t NBOLS = {len(BOLS)};")
    L.append("const filler_t FILLERS[] = {" + ", ".join(
        f"{{{{{a[0]}, {a[1]}}}, {{{b[0]}, {b[1]}, {b[2]}, {b[3]}}}}}" for a, b in fillers()) + "};")
    L.append("")
    names = []
    for ti, t in enumerate(taals):
        p = f"t{ti}"
        M = t["matras"]
        mark_c = {"X": "MARK_SAM", "X0": "MARK_SAM_KHALI", "0": "MARK_KHALI"}
        tali, n = [], 0
        for m in t["marks"]:
            if m not in ("0",):
                n += 1
            tali.append(int(m) if m.isdigit() and m != "0" else (1 if m.startswith("X") else 0))
        L.append(f"static const uint8_t {p}_vl[] = {{{', '.join(map(str, t['vibhags']))}}};")
        L.append(f"static const uint8_t {p}_vm[] = {{{', '.join(mark_c.get(m, 'MARK_TALI') for m in t['marks'])}}};")
        L.append(f"static const uint8_t {p}_tn[] = {{{', '.join(map(str, tali))}}};")
        L.append(f"static const uint8_t {p}_fo[] = {{{', '.join(map(str, fill_order(t)))}}};")
        vnames = []
        for vi, v in enumerate(t["vars"]):
            q = f"{p}v{vi}"
            ver = []
            for li, lname in enumerate(("vilambit", "madhya", "drut")):
                if lname not in v["versions"]:
                    ver.append("{{0, 0, 0}, 0, 0}")
                    continue
                matras, _, vln = v["versions"][lname]
                r = ranks(t, matras)
                L.append(f"static const uint8_t {q}l{li}_d[] = {{{', '.join(str(len(m)) for m in matras)}}};")
                L.append(f"static const slot_t {q}l{li}_s[] = {{{c_slots(matras, velocities(t, matras, 'theka', t['file'], vln))}}};")
                L.append(f"static const uint16_t {q}l{li}_r[] = {{{', '.join(map(str, r))}}};")
                ns = sum(1 for m in matras for b in m if b >= 2)
                ver.append(f"{{{{{M}, {q}l{li}_d, {q}l{li}_s}}, {q}l{li}_r, {ns}}}")
            for kind in ("fills", "tihais"):
                pats = []
                for k, (matras, pln) in enumerate(v[kind]):
                    nm = f"{q}{kind[0]}{k}"
                    L.append(f"static const uint8_t {nm}_d[] = {{{', '.join(str(len(m)) for m in matras)}}};")
                    L.append(f"static const slot_t {nm}_s[] = {{{c_slots(matras, velocities(t, matras, kind[:-1], t['file'], pln))}}};")
                    pats.append(f"{{{len(matras)}, {nm}_d, {nm}_s}}")
                L.append(f"static const pattern_t {q}_{kind}[] = {{{', '.join(pats)}}};")
            vnames.append(f'{{"{v["name"]}", {{{", ".join(ver)}}}, {len(v["fills"])}, {len(v["tihais"])}, '
                          f"{q}_fills, {q}_tihais}}")
        L.append(f"static const variation_t {p}_vars[] = {{{', '.join(vnames)}}};")
        lo, hi = t["laya"]
        names.append(f'{{"{t["name"]}", {M}, {len(t["vibhags"])}, {p}_vl, {p}_vm, {p}_tn, {p}_fo, {lo}, {hi}, '
                     f"{len(t['vars'])}, {p}_vars}}")
        L.append("")
    L.append("const taal_t TAALS[] = {" + ",\n    ".join(names) + "};")
    L.append(f"const uint8_t NTAALS = {len(taals)};")
    return "\n".join(L) + "\n", taals


def main():
    text, taals = generate()
    if "--check" in sys.argv:
        if not OUT.exists() or OUT.read_text() != text:
            raise SystemExit("gen_taals: app/core/taals_gen.c is out of date: run tools/gen_taals.py")
        print(f"gen_taals: {len(taals)} taals, up to date")
        return
    OUT.write_text(text)
    print(f"gen_taals: {len(taals)} taals, {sum(len(t['vars']) for t in taals)} variations -> {OUT.relative_to(ROOT)}")


if __name__ == "__main__":
    main()
