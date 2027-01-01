#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Riyaz authors
"""Riyaz's website: fm1-base's site (the web installer, the emulator, the manual, the package) with our own front page.

  tools/make_pages.py app/build/riyaz-1.0.fwsc 1.0 OUT_DIR

Needs app/build/emu (./build.sh --web) and a release package (./build.sh --release X.Y, or the release's own)."""
import shutil
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]


def main():
    if len(sys.argv) != 4:
        raise SystemExit(__doc__)
    pkg, version, out = Path(sys.argv[1]).resolve(), sys.argv[2], Path(sys.argv[3]).resolve()
    subprocess.run([sys.executable, str(ROOT / "base/tools/make_site.py"), str(ROOT / "app"), str(pkg), version, str(out)],
                   check=True)
    img = out / "img"
    img.mkdir(exist_ok=True)
    for f in (ROOT / "app/docs/img").glob("screen-*.png"):
        shutil.copy(f, img)
    shutil.copy(ROOT / "app/docs/img/screen-playing.png", img / "card.png")
    shutil.copy(ROOT / "app/site/wordmark.svg", img)
    (out / "video").mkdir(exist_ok=True)
    shutil.copy(ROOT / "app/site/riyaz-demo.mp4", out / "video")
    shutil.copy(ROOT / "app/site/riyaz-demo.jpg", img)
    page = (ROOT / "app/site/index.html").read_text(encoding="utf-8")
    (out / "index.html").write_text(page.replace("{{VERSION}}", version).replace("{{PKG}}", f"riyaz-{version}.fwsc"),
                                    encoding="utf-8")
    (out / ".nojekyll").touch()
    print(f"site: {out}, with Riyaz's front page")


if __name__ == "__main__":
    main()
