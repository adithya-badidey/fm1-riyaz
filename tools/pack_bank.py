#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Riyaz authors
"""Pack the tabla's recordings (app/sounds/manifest.txt) into the sample bank the firmware reads from the resource
region (DESIGN.md Sections 5.5 and 8): each take trimmed, faded, resampled to 32 kHz and coded as 4-bit IMA ADPCM;
the ringing dayan strokes' pitch measured so the voice can tune the dayan to Sa. If a stroke has no recording on disk,
the packer synthesises a stand-in for it (and marks the bank), so the firmware always builds and plays.

  tools/pack_bank.py OUT.bank          (fm1.toml gen: run by every build) the bank into OUT
  tools/pack_bank.py OUT.bank --force  packed again even if nothing changed
  tools/pack_bank.py OUT.bank --wav DIR   also write each take as decoded, for listening
  tools/pack_bank.py --check           exit 1 if app/sounds/tabla.bank is not what its inputs make (CI)

The packed bank is committed (app/sounds/tabla.bank, with the hash of what made it in tabla.bank.sha256), so a build
needs no numpy: when the recordings, the manifest and this script are unchanged it copies the committed bank; when
they change, a machine with numpy packs it again and updates the committed copy.

Bank layout (little-endian; app/core/bank.h reads it):
  header 32 B   magic "TBK1", u16 version 1, u16 rate, u16 strokes, u16 takes, u16 flags (1: stand-ins), u16 0,
                u32 data offset, u32 data length, 8 B zero
  strokes       per stroke: u16 first take, u16 takes
  takes 16 B    u32 offset in data, u32 frames, i16 predictor, u8 step index, u8 0, u16 root Hz x10 (0: none),
                u16 gain (4096 = 1)
  data          ADPCM, two samples a byte, low nibble first
"""
import math
import re
import struct
import zlib
import sys
import wave
from pathlib import Path

import hashlib
import shutil

try:
    import numpy as np
except ImportError:                         # (a build only copies the committed bank; packing needs numpy)
    np = None

ROOT = Path(__file__).resolve().parents[1]
SOUNDS = ROOT / "app" / "sounds"
STROKES = ["NA", "TIN", "TUN", "TE", "RE", "TAS", "GE", "GHE", "KE", "KAT"]   # app/core/library.h ST_*
RINGING_DAYAN = {"NA", "TIN", "TUN"}
DAYAN = {"NA", "TIN", "TUN", "TE", "RE", "TAS"}
RATE = 32000
BUDGET = 69 * 4096 - 32                     # app.h APP_RES_SECTORS, less the region's header
MAGIC = 0x314B4254                          # "TBK1"

STEP = [7, 8, 9, 10, 11, 12, 13, 14, 16, 17, 19, 21, 23, 25, 28, 31, 34, 37, 41, 45, 50, 55, 60, 66, 73, 80, 88, 97,
        107, 118, 130, 143, 157, 173, 190, 209, 230, 253, 279, 307, 337, 371, 408, 449, 494, 544, 598, 658, 724, 796,
        876, 963, 1060, 1166, 1282, 1411, 1552, 1707, 1878, 2066, 2272, 2499, 2749, 3024, 3327, 3660, 4026, 4428,
        4871, 5358, 5894, 6484, 7132, 7845, 8630, 9493, 10442, 11487, 12635, 13899, 15289, 16818, 18500, 20350,
        22385, 24623, 27086, 29794, 32767]
INDEX = [-1, -1, -1, -1, 2, 4, 6, 8]


def adpcm_encode(x):
    """int16 samples -> (bytes, first predictor, first index); the decoder (app/core/bank.c) mirrors this exactly"""
    pred, idx = int(x[0]) if len(x) else 0, 0
    p0, i0 = pred, idx
    out = bytearray((len(x) + 1) // 2)
    for n, s in enumerate(x):
        step = STEP[idx]
        diff = int(s) - pred
        code = 0
        if diff < 0:
            code, diff = 8, -diff
        d = step >> 3
        if diff >= step:
            code |= 4
            diff -= step
            d += step
        if diff >= step >> 1:
            code |= 2
            diff -= step >> 1
            d += step >> 1
        if diff >= step >> 2:
            code |= 1
            d += step >> 2
        pred = pred - d if code & 8 else pred + d
        pred = -32768 if pred < -32768 else 32767 if pred > 32767 else pred
        idx = min(88, max(0, idx + INDEX[code & 7]))
        if n & 1:
            out[n >> 1] |= code << 4
        else:
            out[n >> 1] = code
    return bytes(out), p0, i0


def adpcm_decode(data, frames, pred, idx):
    out = np.zeros(frames, dtype=np.int16)
    for n in range(frames):
        code = (data[n >> 1] >> 4) if n & 1 else (data[n >> 1] & 15)
        step = STEP[idx]
        d = step >> 3
        if code & 4: d += step
        if code & 2: d += step >> 1
        if code & 1: d += step >> 2
        pred = pred - d if code & 8 else pred + d
        pred = -32768 if pred < -32768 else 32767 if pred > 32767 else pred
        idx = min(88, max(0, idx + INDEX[code & 7]))
        out[n] = pred
    return out


def read_wav(path):
    with wave.open(str(path)) as w:
        ch, width, rate, n = w.getnchannels(), w.getsampwidth(), w.getframerate(), w.getnframes()
        raw = w.readframes(n)
    if width == 2:
        a = np.frombuffer(raw, dtype="<i2").astype(np.float64) / 32768.0
    elif width == 3:
        b = np.frombuffer(raw, dtype=np.uint8).reshape(-1, 3)
        v = (b[:, 0].astype(np.int32) | (b[:, 1].astype(np.int32) << 8) | (b[:, 2].astype(np.int32) << 16))
        a = np.where(v >= 1 << 23, v - (1 << 24), v).astype(np.float64) / 8388608.0
    elif width == 4:
        a = np.frombuffer(raw, dtype="<i4").astype(np.float64) / 2147483648.0
    elif width == 1:
        a = (np.frombuffer(raw, dtype=np.uint8).astype(np.float64) - 128.0) / 128.0
    else:
        raise SystemExit(f"pack_bank: {path}: {width * 8}-bit WAV not supported")
    return a.reshape(-1, ch).mean(axis=1), rate


def resample(x, src, dst):
    """windowed-sinc resampling (16 taps a side, Kaiser), anti-aliased below the new Nyquist"""
    if src == dst:
        return x.copy()
    n_out = int(len(x) * dst / src)
    t = np.arange(n_out) * (src / dst)
    cut = min(1.0, dst / src) * 0.94
    half = 16
    out = np.zeros(n_out)
    base = np.floor(t).astype(np.int64)
    frac = t - base
    for k in range(-half + 1, half + 1):
        i = base + k
        valid = (i >= 0) & (i < len(x))
        d = k - frac
        w = cut * np.sinc(cut * d) * np.kaiser(2 * half + 1, 8.0)[np.clip((k + half), 0, 2 * half)]
        out += np.where(valid, x[np.clip(i, 0, len(x) - 1)], 0.0) * w
    return out


def trim(x, rate, max_len):
    """from just before the attack to where it has died away (or max_len), with a short fade at the end"""
    a = np.abs(x)
    peak = a.max() if len(a) else 0.0
    if peak <= 1e-6:
        return x[:1]
    start = int(np.argmax(a > peak * 0.02))
    start = max(0, start - int(0.001 * rate))
    env = np.convolve(a, np.ones(int(0.01 * rate)) / int(0.01 * rate), mode="same")
    alive = np.nonzero(env > peak * 10 ** (-55 / 20))[0]
    end = alive[-1] + 1 if len(alive) else len(x)
    end = min(end, start + int(max_len * rate))
    y = x[start:end].copy()
    fade = min(len(y) // 4, int(0.04 * rate))
    if fade > 1:
        y[-fade:] *= np.linspace(1.0, 0.0, fade) ** 2
    return y


def pitch(x, rate, lo=120.0, hi=800.0):
    """the fundamental of a ringing stroke, by autocorrelation over its first steady part"""
    seg = x[int(0.03 * rate):int(0.33 * rate)]
    if len(seg) < rate // 20:
        return 0.0
    seg = seg - seg.mean()
    ac = np.correlate(seg, seg, mode="full")[len(seg) - 1:]
    lmin, lmax = int(rate / hi), min(int(rate / lo), len(ac) - 2)
    if lmax <= lmin:
        return 0.0
    best = lmin + int(np.argmax(ac[lmin:lmax]))
    a, b, c = ac[best - 1], ac[best], ac[best + 1]
    den = a - 2 * b + c
    off = 0.5 * (a - c) / den if den else 0.0
    if not -1.0 < off < 1.0:
        off = 0.0
    f = rate / (best + off)
    return f if lo <= f <= hi else 0.0


# ------------------------------------------------------------------------------------------- stand-ins ---
def synth(stroke, take, rate=44100):
    """a stand-in stroke, modal synthesis: damped partials (the dayan's near-harmonic modes, the bayan's low boom)
    and a struck noise; good enough to hear the taal, not a tabla"""
    rng = np.random.default_rng(zlib.crc32(f"{stroke}{take}".encode()))   # (the same every run)
    dur = {"NA": 1.0, "TIN": 1.3, "TUN": 1.3, "TE": 0.18, "RE": 0.15, "TAS": 0.6, "GE": 1.0, "GHE": 1.2,
           "KE": 0.15, "KAT": 0.2}[stroke]
    n = int(dur * rate)
    t = np.arange(n) / rate
    f0 = 280.0 * (1 + 0.004 * take)
    y = np.zeros(n)
    if stroke in ("NA", "TIN", "TUN", "TAS"):
        modes = {"NA": [(1, 0.5, 2.2), (2, 1.0, 3.0), (3, 0.7, 4.0), (4, 0.45, 5.5), (5, 0.3, 7.0)],
                 "TIN": [(1, 1.0, 2.0), (2, 0.6, 3.0), (3, 0.35, 4.5), (4, 0.2, 6.0)],
                 "TUN": [(1, 1.0, 1.6), (2, 0.3, 4.0), (3, 0.12, 6.0)],
                 "TAS": [(2, 0.8, 4.0), (3, 0.8, 5.0), (5, 0.5, 8.0), (7, 0.3, 10.0)]}[stroke]
        for h, a, d in modes:
            y += a * np.sin(2 * np.pi * f0 * h * t + rng.uniform(0, 6.28)) * np.exp(-d * t)
        y += 0.4 * rng.standard_normal(n) * np.exp(-t * 120)
    elif stroke in ("TE", "RE", "KE", "KAT"):
        y = rng.standard_normal(n) * np.exp(-t * (60 if stroke != "KAT" else 40))
        lp = 0.15 if stroke in ("KE", "KAT") else 0.45
        for i in range(1, n):
            y[i] = y[i - 1] + lp * (y[i] - y[i - 1])
        y += (0.6 if stroke in ("KE", "KAT") else 0.3) * np.sin(2 * np.pi * (90 if stroke in ("KE", "KAT") else f0) * t) * np.exp(-t * 40)
    else:                                            # GE and GHE: the bayan's boom; Ghe glides up (the voice adds meend)
        fb = 92.0 * (1 + 0.006 * take)
        ph = 2 * np.pi * np.cumsum(fb * (1 + (0.08 if stroke == "GHE" else 0.0) * (1 - np.exp(-t * 6)))) / rate
        y = np.sin(ph) * np.exp(-t * 2.5) + 0.25 * np.sin(2 * ph) * np.exp(-t * 4)
        y += 0.3 * rng.standard_normal(n) * np.exp(-t * 90)
    y *= 0.8 / np.abs(y).max()
    return y, rate


# ---------------------------------------------------------------------------------------------- manifest ---
def parse_manifest():
    out = {}
    for ln, raw in enumerate((SOUNDS / "manifest.txt").read_text().splitlines(), 1):
        line = raw.split("#")[0].split()
        if not line:
            continue
        st, opts, files = line[0].upper(), {"len": 1.0, "gain": 0.0, "takes": 3}, []
        if st not in STROKES:
            raise SystemExit(f"pack_bank: manifest.txt:{ln}: unknown stroke {st}")
        for tok in line[1:]:
            if "=" in tok:
                k, v = tok.split("=", 1)
                opts[k] = float(v) if k != "takes" else int(v)
            else:
                files.append(tok)
        out[st] = (opts, files)
    for st in STROKES:
        out.setdefault(st, ({"len": 1.0, "gain": 0.0, "takes": 2}, []))
    return out


def find_files():
    """every recording under app/sounds by the name the manifest uses: Freesound's downloads are named
    ID__USER__NAME.wav (130430__mmiron__tas_3.wav), and a pack may unzip into a folder of its own"""
    found = {}
    for p in sorted(SOUNDS.rglob("*.wav")):
        rel = p.relative_to(SOUNDS)
        bare = re.sub(r"^\d+__[^_]+(?:_[^_]+)*?__", "", p.name)
        found.setdefault(f"{rel.parts[0]}/{bare}" if len(rel.parts) > 1 else bare, p)
        found.setdefault(str(rel), p)
    return found


def build(force_wav_dir=None):
    man = parse_manifest()
    files_on_disk = find_files()
    takes, notes, stand_in = {}, [], False
    for st in STROKES:
        opts, files = man[st]
        got = []
        for f in files:
            p = files_on_disk.get(f)
            if p and p not in [g[0] for g in got]:
                got.append((p, *read_wav(p)))
            if len(got) >= opts["takes"]:
                break
        if not got:
            stand_in = True
            got = [(None, *synth(st, k)) for k in range(min(2, opts["takes"]))]
            notes.append(st)
        takes[st] = [(src, x, r, opts) for src, x, r in got]
    # trim and resample; if the whole does not fit the region, the ringing strokes get shorter until it does
    scale = 1.0
    while True:
        prepared = {}
        total = 0
        for st in STROKES:
            prepared[st] = []
            for src, x, r, opts in takes[st]:
                y = trim(x, r, opts["len"] * (scale if opts["len"] > 0.5 else 1.0))
                z = resample(y, r, RATE)
                peak = np.abs(z).max() or 1.0
                z = z / peak * 0.89 * 10 ** (opts["gain"] / 20)
                prepared[st].append((src, z, r, y))
                total += (len(z) + 1) // 2
        if total + 32 + 4 * len(STROKES) + 16 * sum(len(v) for v in prepared.values()) <= BUDGET or scale < 0.3:
            break
        scale *= 0.9
    if scale < 0.3:
        raise SystemExit("pack_bank: the recordings do not fit the resource region even shortened")
    # the dayan's tuning: the ringing strokes' measured pitch (each take its own)
    head_strokes, take_rows, data = [], [], bytearray()
    for st in STROKES:
        head_strokes.append((len(take_rows), len(prepared[st])))
        for src, z, r, y in prepared[st]:
            pcm = np.clip(np.round(z * 32767), -32768, 32767).astype(np.int16)
            enc, p0, i0 = adpcm_encode(pcm)
            root = pitch(y, r) if st == "NA" else 0.0     # the drum's pitch: its Na
            take_rows.append((len(data), len(pcm), p0, i0, int(round(root * 10)), 4096))
            if force_wav_dir:
                dec = adpcm_decode(enc, len(pcm), p0, i0)
                d = Path(force_wav_dir)
                d.mkdir(parents=True, exist_ok=True)
                with wave.open(str(d / f"{st}_{len(take_rows)}.wav"), "wb") as w:
                    w.setnchannels(1); w.setsampwidth(2); w.setframerate(RATE); w.writeframes(dec.tobytes())
            data += enc
    # the dayan's tuning comes from its Na: each Na take lands on Sa by its own measured pitch (FR-3), and every other
    # dayan stroke moves by the Na's median, so Tun stays where it sits against Na (the drum's own modes)
    roots = [t[4] for t, s in zip(take_rows, [s for s in STROKES for _ in prepared[s]]) if s == "NA" and t[4]]
    med = int(np.median(roots)) if roots else 0
    rows = []
    flat = [s for s in STROKES for _ in prepared[s]]
    for (off, fr, p0, i0, root, gain), s in zip(take_rows, flat):
        if s in DAYAN and not (s == "NA" and root):   # each Na on Sa by its own pitch; the rest follow Na's
            root = med
        rows.append(struct.pack("<IIhBBHH", off, fr, p0, i0, 0, min(root, 65535), gain))
    hdr_len = 32 + 4 * len(STROKES) + 16 * len(rows)
    header = struct.pack("<IHHHHHHII8x", MAGIC, 1, RATE, len(STROKES), len(rows), 1 if stand_in else 0, 0,
                         hdr_len, len(data))
    blob = header + b"".join(struct.pack("<HH", a, b) for a, b in head_strokes) + b"".join(rows) + bytes(data)
    return blob, notes, scale, med


COMMITTED = SOUNDS / "tabla.bank"
STAMP = SOUNDS / "tabla.bank.sha256"


def inputs_hash():
    """what makes the bank: this script, the manifest, every recording (name and bytes)"""
    h = hashlib.sha256()
    for p in [Path(__file__).resolve(), SOUNDS / "manifest.txt", *sorted(SOUNDS.rglob("*.wav"))]:
        h.update(str(p.relative_to(ROOT)).encode())
        h.update(p.read_bytes())
    return h.hexdigest()


def main():
    if len(sys.argv) < 2:
        raise SystemExit(__doc__)
    want = inputs_hash()
    current = COMMITTED.exists() and STAMP.exists() and STAMP.read_text().split()[0] == want
    if sys.argv[1] == "--check":
        if not current:
            raise SystemExit("pack_bank: app/sounds/tabla.bank is out of date: run tools/pack_bank.py OUT.bank")
        print("pack_bank: app/sounds/tabla.bank up to date")
        return
    out = Path(sys.argv[1])
    wav_dir = sys.argv[sys.argv.index("--wav") + 1] if "--wav" in sys.argv else None
    if current and "--force" not in sys.argv and not wav_dir:
        out.parent.mkdir(parents=True, exist_ok=True)
        if not out.exists() or out.read_bytes() != COMMITTED.read_bytes():
            shutil.copyfile(COMMITTED, out)
        print(f"pack_bank: {out.name} ({COMMITTED.stat().st_size} B, as committed)")
        return
    if np is None:
        raise SystemExit("pack_bank: the recordings or the manifest changed, and packing them needs numpy "
                         "(pip install numpy, or uv sync --group extras in base/)")
    blob, notes, scale, med = build(wav_dir)
    out.parent.mkdir(parents=True, exist_ok=True)
    out.write_bytes(blob)
    COMMITTED.write_bytes(blob)
    STAMP.write_text(want + "\n")
    msg = f"pack_bank: {len(blob)} B of {BUDGET} ({100 * len(blob) // BUDGET} %), dayan at {med / 10:.1f} Hz"
    if scale < 1.0:
        msg += f", ringing strokes shortened to {scale:.0%}"
    if notes:
        msg += f"; stand-ins for {' '.join(notes)} (no recordings in app/sounds)"
    print(msg)


if __name__ == "__main__":
    main()
