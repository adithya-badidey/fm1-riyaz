#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Riyaz authors
"""The wordmark as outlines: "Riy\u00e3z" in Rozha One (Indian Type Foundry, SIL OFL 1.1).

  tools/make_wordmark.py RozhaOne-Regular.ttf      (needs fontTools and Pillow)

Writes app/site/wordmark.svg (for dark pages), wordmark-light.svg (for light ones) and video/wordmark.png."""
import sys
from pathlib import Path
from fontTools.pens.svgPathPen import SVGPathPen
from fontTools.pens.transformPen import TransformPen
from fontTools.ttLib import TTFont
from PIL import Image, ImageDraw, ImageFont

ROOT = Path(__file__).resolve().parents[1]
NAME = "Riy\u00e3z"                         # (for display; the name in text is Riyaz)


def main():
    path, font = sys.argv[1], TTFont(sys.argv[1])
    gs, cmap, k, x = font.getGlyphSet(), font.getBestCmap(), 200 / font["head"].unitsPerEm, 0
    pen = SVGPathPen(gs, ntos=lambda v: f"{v:.1f}".rstrip("0").rstrip("."))
    for ch in NAME:
        gs[cmap[ord(ch)]].draw(TransformPen(pen, (k, 0, 0, -k, x, 0)))
        x += gs[cmap[ord(ch)]].width * k
    f = ImageFont.truetype(path, 800)                     # (four times the size, for the video)
    x0, y0, x1, y1 = ImageDraw.Draw(Image.new("L", (1, 1))).textbbox((0, 0), NAME, font=f, anchor="ls")
    box = f"{x0 / 4 - 2:.0f} {y0 / 4 - 2:.0f} {(x1 - x0) / 4 + 4:.0f} {(y1 - y0) / 4 + 4:.0f}"
    for name, colour in (("wordmark", "#e8a030"), ("wordmark-light", "#b86a00")):
        (ROOT / f"app/site/{name}.svg").write_text(
            f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="{box}" role="img" aria-label="Riyaz">'
            f'<path fill="{colour}" d="{pen.getCommands()}"/></svg>\n')
    im = Image.new("RGBA", (x1 - x0, y1 - y0))
    ImageDraw.Draw(im).text((-x0, -y0), NAME, font=f, fill="#e8a030", anchor="ls")
    im.save(ROOT / "video/wordmark.png", optimize=True)


if __name__ == "__main__":
    main()
