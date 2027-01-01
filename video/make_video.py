#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Riyaz authors
"""Render Riyaz's demo from the simulator: the firmware's own screen and sound, performed by scenes.json, with captions
and a keyboard that shows what is pressed. No voice-over.

  ./build.sh --host && python3 video/make_video.py OUT_DIR [--draft]      (needs Pillow, numpy, imageio-ffmpeg)

Writes OUT_DIR/riyaz.mp4."""
import json, subprocess, sys, textwrap
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
import imageio_ffmpeg
from PIL import Image, ImageDraw, ImageFont

ROOT = Path(__file__).resolve().parents[1]
FF = imageio_ffmpeg.get_ffmpeg_exe()
FPS = 25
INK = "#ececec"

# "before": simulator commands run before the recording starts. Each scene: title, colour, caption, length in seconds,
# and what the hands do: [seconds from the scene's start, control, label]. Controls: a button's name (a tap),
# "hold:PLAY", "turn:ALGO:+20:2.0" (detents over seconds), "key:w1" or "key:w1:0.4" (down for 0.4 s), and "note:PLAY"
# (only shows the label: the press was in the scene before). "fade" on a card: seconds it takes to fade in over the scene
# before it.
SCRIPT = json.loads((Path(__file__).parent / "scenes.json").read_text())
SCENES = SCRIPT["scenes"]


def plan():
    """the timeline: scene starts, and every hand movement as (time, simulator command, label, lit keys)"""
    t, scenes, ev = 0.0, [], []
    for s in SCENES:
        scenes.append({**s, "t": t})
        for when, what, label in s["do"]:
            w = t + when
            kind, *a = what.split(":")
            if kind == "turn":
                k, over = int(a[1]), float(a[2])
                for i in range(abs(k)):
                    ev.append((w + over * i / abs(k), f"spin {a[0]} {1 if k > 0 else -1}"))
                ev.append((w, ("show", a[0], label, over + .6)))
            elif kind == "key":
                d = float(a[1]) if len(a) > 1 else .18
                ev += [(w, f"key {a[0]} down 105"), (w + d, f"key {a[0]} up"), (w, ("show", a[0], label, max(d, .9)))]
            elif kind == "note":
                ev.append((w, ("show", a[0], label, 1.6)))
            else:
                b, d = (a[0], .9) if kind == "hold" else (kind, .1)
                ev += [(w, f"press {b}"), (w + d, f"release {b}"), (w, ("show", b, label, max(d, 1.1)))]
        t += s["len"]
    return scenes, sorted(ev, key=lambda e: e[0]), t


def perform(out, ev, total):
    fr = out / "frames"
    fr.mkdir(exist_ok=True)
    for f in fr.glob("*.png"):
        f.unlink()
    lines, cmds, i = ["wait 900", "master 4096", "wait 40", *SCRIPT["before"], "wav sim.wav"], [e for e in ev if isinstance(e[1], str)], 0
    owed = 0                                   # (a press takes the simulator 2 ms, a detent 1: taken off the next wait)
    for n in range(int(total * FPS)):
        while i < len(cmds) and cmds[i][0] <= n / FPS:
            lines.append(cmds[i][1])
            owed += 1 if cmds[i][1].startswith("spin") else 2
            i += 1
        lines += [f"shot frames/{n:05d}.png", f"wait {max(1, 1000 // FPS - owed)}"]
        owed = max(0, owed - 1000 // FPS + 1)
    (out / "perform.txt").write_text("\n".join(lines + ["wavstop"]) + "\n")
    with open(out / "perform.log", "w") as log:
        subprocess.run([str(ROOT / "app/build/host/riyaz_host"), str(out / "perform.txt"), str(out)], check=True, stdout=log)


F = ROOT / "base/assets/fonts"
font = lambda w, s: ImageFont.truetype(str(F / f"BarlowSemiCondensed-{w}.ttf"), s)
WHITE = [f"w{i}" for i in range(16)]
AFTER = [0, 1, 2, 4, 5, 7, 8, 9, 11, 12, 14]


def card(s, show):
    im = Image.new("RGB", (1920, 1080), "#0b0b0d")
    d = ImageDraw.Draw(im)
    if s.get("card"):
        w = Image.open(ROOT / "video/wordmark.png")
        w = w.resize((760, w.height * 760 // w.width), Image.LANCZOS)
        im.paste(w, (580, 440 - w.height // 2), w)
        for k, line in enumerate(s["card"]):
            d.text((960, 680 + 76 * k), line, font=font("Medium", 56), fill=INK, anchor="mm")
        return im
    d.rounded_rectangle((90, 150, 870, 930), 40, fill="#1d1d22")
    y = 165
    for line in textwrap.wrap(s["title"], 19):
        d.text((960, y), line, font=font("Bold", 92), fill=s["colour"])
        y += 98
    y += 22
    for line in textwrap.wrap(s["text"], 41):
        d.text((960, y), line, font=font("Medium", 44), fill="#d0d0d6")
        y += 56
    for k, name in enumerate(s.get("list", [])):             # (three columns; "now": the one playing)
        d.text((960 + 290 * (k % 3), y + 66 * (k // 3)), name, font=font("SemiBold", 46),
               fill=s["colour"] if name == s.get("now") else "#d0d0d6")
    if show:
        name = show[1] if show[1][0] not in "wb" or not show[1][1:].isdigit() else "KEY"
        f = font("Bold", 46)
        w = d.textlength(name, font=f) + 48
        d.rounded_rectangle((960, 690, 960 + w, 762), 12, fill=s["colour"])
        d.text((960 + w / 2, 726), name, font=f, fill="#0b0b0d", anchor="mm")
        d.text((984 + w, 726), show[2], font=font("SemiBold", 46), fill=INK, anchor="lm")
    lit = show[1] if show else ""
    for k, n in enumerate(WHITE):
        d.rounded_rectangle((960 + k * 54, 800, 1010 + k * 54, 930), 6, fill=s["colour"] if n == lit else "#d9d9dc")
    for k, a in enumerate(AFTER):
        x = 960 + a * 54 + 36
        d.rounded_rectangle((x, 800, x + 32, 880), 5, fill=s["colour"] if f"b{k}" == lit else "#26262c", outline="#0b0b0d", width=3)
    return im


def render(out, scenes, ev, total):
    faded = [s for s in scenes if s.get("fade")]
    scenes = [{**s, "t": s["t"] + s.get("fade", 0)} for s in scenes]   # (the scene before stays under a fade)
    shows = [(t, *c) for t, c in ev if not isinstance(c, str)]
    cuts = sorted({round(x * FPS) for s in scenes for x in (s["t"],)} |
                  {round(t * FPS) for t, *_ in shows} | {round((t + e[3]) * FPS) for t, *e in shows})
    end, lines, full = int(total * FPS), ["ffconcat version 1.0"], []
    cuts = [c for c in cuts if c < end]
    pool, jobs = ThreadPoolExecutor(4), []
    for i, c in enumerate(cuts):
        t = c / FPS + 1e-6
        s = [s for s in scenes if s["t"] <= t + .5 / FPS][-1]
        sh = [x for x in shows if x[0] - .5 / FPS <= t < x[0] + x[4] - .5 / FPS and x[0] >= s["t"] - .01]
        jobs.append(pool.submit(lambda i, s, sh: card(s, sh).save(out / f"card{i:03d}.png", compress_level=1),
                                i, s, sh[-1][0:1] + sh[-1][2:4] if sh else None))
        nxt = cuts[i + 1] if i + 1 < len(cuts) else end
        lines += [f"file card{i:03d}.png", f"duration {(nxt - c) / FPS}"]
        if s.get("card"):
            full.append(f"between(t,{c / FPS},{nxt / FPS - .001})")
    [j.result() for j in jobs]
    (out / "cards.txt").write_text("\n".join(lines + [lines[-2]]) + "\n")
    cmd = [FF, "-y", "-loglevel", "error", "-f", "concat", "-i", str(out / "cards.txt"), "-framerate", str(FPS),
           "-i", str(out / "frames/%05d.png"), "-i", str(out / "sim.wav")]
    for k, s in enumerate(faded):
        card(s, None).save(out / f"fade{k}.png")
        cmd += ["-loop", "1", "-framerate", str(FPS), "-t", str(total), "-i", str(out / f"fade{k}.png")]
    fc = [f"[1:v]scale=720:720:flags=neighbor[s];[0:v]fps={FPS}[c];[c][s]overlay=120:180:enable='not({'+'.join(full) or 0})'[b0]"]
    for k, s in enumerate(faded):
        fc += [f"[{k + 3}:v]format=rgba,fade=t=in:st={s['t']}:d={s['fade']}:alpha=1[f{k}]", f"[b{k}][f{k}]overlay=0:0[b{k + 1}]"]
    fc += [f"[b{len(faded)}]fade=t=in:d=0.6,fade=t=out:st={total - 1}:d=1,format=yuv420p[v]"]
    fc.append(f"[2:a]volume=1.7,alimiter=limit=0.8:level=0,volume=0.8,afade=t=out:st={total - 3}:d=3[a]")
    cmd += ["-filter_complex", ";".join(fc), "-map", "[v]", "-map", "[a]", "-t", str(total), "-c:v", "libx264", "-crf", "19",
            "-preset", "ultrafast" if "--draft" in sys.argv else "medium", "-c:a", "aac", "-b:a", "192k", "-movflags", "+faststart", str(out / "riyaz.mp4")]
    subprocess.run(cmd, check=True)


def main():
    if len(sys.argv) < 2:
        raise SystemExit(__doc__)
    out = Path(sys.argv[1]).resolve()
    out.mkdir(parents=True, exist_ok=True)
    scenes, ev, total = plan()
    for s in scenes:
        print(f"{s['t']:6.1f}  {s['len']:5.1f}s  {s['title']}")
    perform(out, ev, total)
    render(out, scenes, ev, total)
    print(f"{out / 'riyaz.mp4'}: {total:.0f} s")


if __name__ == "__main__":
    main()
