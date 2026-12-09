#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Riyaz authors
"""Build the standalone GitHub Pages manual site (docs/index.html, docs/img/*, docs/.nojekyll) from app/docs/MANUAL.md
using fm1-base's manual_html engine, styled with Riyaz's instrument swatches and clean section navigation so the site
can be served directly by GitHub Pages (from /docs or via .github/workflows/pages.yml) without dead links."""
import html
import shutil
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "base" / "tools"))
import manual_html as mh  # noqa: E402
from build import read_conf  # noqa: E402


def main():
    out = Path(sys.argv[1]).resolve() if len(sys.argv) > 1 else (ROOT / "docs")
    app = ROOT / "app"
    conf = read_conf(app / "fm1.toml")
    src = app / "docs" / "MANUAL.md"

    mh.NAME = conf.get("name", "RIYAZ")
    mh.REPO = conf.get("repo", "")
    mh.TAGLINE = conf.get("tagline", "")
    mh.HOME = False
    mh.EMBED = False
    mh.IMG_BASE = src.parent
    mh.PART_COLOURS.update({
        "Tabla": "#e8a030",
        "Tanpura 1": "#3cc7b4",
        "Tanpura 2": "#7b9cff",
        "Shruti Box": "#e77ab5",
    })

    emu_src = app / "build" / "emu"
    has_emu = (emu_src / "app.wasm").exists()

    def pages_header():
        links = []
        if has_emu:
            links.append(("emu/", "Simulator"))
        links += [
            ("#s1", "Quick Start"),
            ("#s2", "Controls"),
            ("#s3", "Tabla & Tihais"),
            ("#s5", "Tanpuras"),
            ("#s6", "Shruti Box"),
            ("#s8", "Install"),
        ]
        if mh.REPO:
            links.append((mh.REPO, "GitHub"))
        nav = "".join(f'<a href="{h}">{html.escape(t)}</a>' for h, t in links)
        home = f'<a class="home" href="./" aria-current="page">{html.escape(mh.NAME)} · Manual</a>'
        return f'<header class="site">{home}<nav>{nav}</nav></header>'

    mh.site_header = pages_header

    body = mh.convert(src.read_text(encoding="utf-8"))
    # Give the hero H1 the firmware name + tagline instead of generic "Manual"
    body = body.replace("<h1>Manual</h1>", "<h1>Riyaz User Manual</h1>", 1)

    title = f"{mh.NAME} Manual · {mh.TAGLINE}" if mh.TAGLINE else f"{mh.NAME} Manual"
    desc = f"User manual for {mh.NAME} ({mh.TAGLINE}), an Indian classical accompaniment firmware for the M-VAVE FM-1."

    extra_css = """
figure.wide img { border-radius: 10px; box-shadow: 0 6px 24px rgba(30, 43, 90, 0.12); }
figure.shot img { width: 240px; }
@media (min-width: 640px) { figure.shot img { width: 280px; } }
"""
    head = (
        f"<title>{html.escape(title)}</title>\n"
        f'<meta name="description" content="{html.escape(desc)}">\n'
        f"<style>{mh.CSS}{extra_css}</style>\n"
    )
    site_hdr = ""
    if body.startswith('<header class="site">'):
        site_hdr, _, body = body.partition("\n")
        site_hdr += "\n"

    page = (
        '<!doctype html>\n<html lang="en">\n<head>\n<meta charset="utf-8">\n'
        '<meta name="viewport" content="width=device-width, initial-scale=1">\n'
        + head
        + '</head>\n<body>\n<a class="skip" href="#content">Skip to content</a>\n<div class="page">\n'
        + site_hdr
        + '<main id="content" tabindex="-1">\n'
        + body.rstrip()
        + "\n</main>\n</div>\n</body>\n</html>\n"
    )

    if out.exists():
        shutil.rmtree(out)
    (out / "img").mkdir(parents=True, exist_ok=True)
    (out / "index.html").write_text(page, encoding="utf-8")
    (out / ".nojekyll").write_text("", encoding="utf-8")
    for img in sorted((app / "docs" / "img").iterdir()):
        if img.suffix.lower() in (".png", ".svg"):
            shutil.copy2(img, out / "img" / img.name)
    if has_emu:
        shutil.copytree(emu_src, out / "emu")
        fonts_src = ROOT / "base" / "web" / "fonts"
        if fonts_src.is_dir():
            shutil.copytree(fonts_src, out / "fonts", dirs_exist_ok=True)
        words_src = app / "web" / "words"
        if words_src.is_dir():
            shutil.copytree(words_src, out / "words", dirs_exist_ok=True)
    print(f"build_docs: {out / 'index.html'} ({len(page)} B) + {len(list((out / 'img').iterdir()))} images"
          f"{' + emu/' if has_emu else ''}")


if __name__ == "__main__":
    main()
