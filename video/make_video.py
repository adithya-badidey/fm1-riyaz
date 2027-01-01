#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Riyaz authors
"""Render Riyaz's video from the simulator: the firmware's own screen and sound, performed by SCENES below, with titles,
a keyboard that shows what is pressed, and a voice.

  ./build.sh --host && python3 video/make_video.py OUT_DIR [--voice DIR]      (needs Pillow, numpy, imageio-ffmpeg)

The narration is macOS's `say` as a placeholder; --voice DIR uses DIR/01.wav, 02.wav ... (your own recording) instead,
and every scene stretches to fit it. Writes riyaz.mp4 and riyaz.srt."""
import json, subprocess, sys, textwrap, wave
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
import imageio_ffmpeg
from PIL import Image, ImageDraw, ImageFont

ROOT = Path(__file__).resolve().parents[1]
FF = imageio_ffmpeg.get_ffmpeg_exe()
FPS = 25
TABLA, TP1, TP2, SHRUTI, INK = "#e8a030", "#3cc7b4", "#7b9cff", "#e77ab5", "#ececec"
VOICE, RATE = "Aman", "160"

# Each scene: title, colour, narration, when the voice starts, seconds kept after it, and what the hands do:
# (seconds from the scene's start, control, label). "@v+1" is a second after the voice ends. Controls: a button name
# (a tap), "hold:PLAY", "turn:ALGO:+20:2.0" (detents over seconds), "key:w1" or "key:w1:0.4" (down for 0.4 s).
SCENES = json.loads((Path(__file__).parent / "scenes.json").read_text())


def dur(p):
    with wave.open(str(p)) as w:
        return w.getnframes() / w.getframerate()


def voices(out, own):
    paths = []
    for i, s in enumerate(SCENES, 1):
        p = out / f"vo{i:02d}.wav"
        if not s["say"]:
            paths.append(None)
            continue
        src = (own / f"{i:02d}.wav") if own else out / f"vo{i:02d}.aiff"
        if not own:
            subprocess.run(["say", "-v", VOICE, "-r", RATE, "-o", str(src), s.get("speak", s["say"])], check=True)
        subprocess.run([FF, "-y", "-loglevel", "error", "-i", str(src), "-ar", "44100", "-ac", "2", str(p)], check=True)
        paths.append(p)
    return paths


def plan(vo):
    """the timeline: scene starts, and every hand movement as (time, simulator command, label, lit keys)"""
    t, scenes, ev = 0.0, [], []
    for s, v in zip(SCENES, vo):
        ve = s["at"] + (dur(v) if v else 0)
        n = max(ve + s["tail"], s.get("min", 0))
        scenes.append({**s, "t": t, "len": n, "ve": ve})
        for when, what, label in s["do"]:
            w = t + (ve + float(when[2:]) if isinstance(when, str) else when)
            kind, *a = what.split(":")
            if kind == "turn":
                k, over = int(a[1]), float(a[2])
                for i in range(abs(k)):
                    ev.append((w + over * i / abs(k), f"spin {a[0]} {1 if k > 0 else -1}"))
                ev.append((w, ("show", a[0], label, over + .6)))
            elif kind == "key":
                d = float(a[1]) if len(a) > 1 else .18
                ev += [(w, f"key {a[0]} down 105"), (w + d, f"key {a[0]} up"), (w, ("show", a[0], label, max(d, .9)))]
            else:
                b, d = (a[0], .9) if kind == "hold" else (kind, .1)
                ev += [(w, f"press {b}"), (w + d, f"release {b}"), (w, ("show", b, label, max(d, 1.1)))]
        t += n
    return scenes, sorted(ev, key=lambda e: e[0]), t


def perform(out, ev, total):
    fr = out / "frames"
    fr.mkdir(exist_ok=True)
    for f in fr.glob("*.png"):
        f.unlink()
    lines, cmds, i = ["wait 900", "master 4096", "wait 40", "wav sim.wav"], [e for e in ev if isinstance(e[1], str)], 0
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
    for line in textwrap.wrap(s["say"], 41):
        d.text((960, y), line, font=font("Medium", 44), fill="#d0d0d6")
        y += 56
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


def render(out, scenes, ev, vo, total):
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
    says = [(s, v) for s, v in zip(scenes, vo) if v]
    for _, v in says:
        cmd += ["-i", str(v)]
    fc = [f"[1:v]scale=720:720:flags=neighbor[s];[0:v]fps={FPS}[c];[c][s]overlay=120:180:enable='not({'+'.join(full) or 0})'"
          f",fade=t=in:d=0.6,fade=t=out:st={total - 1}:d=1,format=yuv420p[v]"]
    for k, (s, _) in enumerate(says):
        fc.append(f"[{k + 3}:a]adelay={int((s['t'] + s['at']) * 1000)}:all=1,volume=1.5[a{k}]")
    fc.append("".join(f"[a{k}]" for k in range(len(says))) + f"amix=inputs={len(says)}:normalize=0,apad,asplit[v1][v2]")
    fc.append("[2:a]volume=1.7[m];[m][v1]sidechaincompress=threshold=0.02:ratio=5:attack=60:release=500[md]")
    fc.append(f"[md][v2]amix=inputs=2:normalize=0,alimiter=limit=0.9,afade=t=out:st={total - 2}:d=2[a]")
    cmd += ["-filter_complex", ";".join(fc), "-map", "[v]", "-map", "[a]", "-t", str(total), "-c:v", "libx264", "-crf", "19",
            "-preset", "ultrafast" if "--draft" in sys.argv else "medium", "-c:a", "aac", "-b:a", "192k", "-movflags", "+faststart", str(out / "riyaz.mp4")]
    subprocess.run(cmd, check=True)
    ts = lambda x: f"{int(x // 3600):02d}:{int(x // 60 % 60):02d}:{int(x % 60):02d},{int(x % 1 * 1000):03d}"
    (out / "riyaz.srt").write_text("".join(f"{i}\n{ts(s['t'] + s['at'])} --> {ts(s['t'] + s['ve'])}\n{s['say']}\n\n"
                                           for i, (s, _) in enumerate(says, 1)))


def main():
    if len(sys.argv) < 2:
        raise SystemExit(__doc__)
    out = Path(sys.argv[1]).resolve()
    out.mkdir(parents=True, exist_ok=True)
    own = Path(sys.argv[sys.argv.index("--voice") + 1]).resolve() if "--voice" in sys.argv else None
    vo = voices(out, own)
    scenes, ev, total = plan(vo)
    for s in scenes:
        print(f"{s['t']:6.1f}  {s['len']:5.1f}s  {s['title']}")
    perform(out, ev, total)
    render(out, scenes, ev, vo, total)
    print(f"{out / 'riyaz.mp4'}: {total:.0f} s")


if __name__ == "__main__":
    main()
