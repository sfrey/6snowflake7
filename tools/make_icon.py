#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""The app icon: the crystal from the FM-1's splash screen (sf_draw_splash_frame, its last frame), drawn larger.
python3 tools/make_icon.py  ->  web/icons/icon.svg, icon-192.png, icon-512.png, apple-touch-icon.png"""
import math
from pathlib import Path
from PIL import Image, ImageDraw

BG, ICE, CYAN = "#0b1628", "#ecf6ff", "#96d6ff"
LEN, STEP = 75, 14                      # the splash's last frame: arms 75 px, a side branch every 14 px
DIRS = [(math.cos(math.radians(60 * k)), math.sin(math.radians(60 * k))) for k in range(6)]
VIEW = 200                              # the crystal is centred in a 200 x 200 box


def segments():
    """(colour, x0, y0, x1, y1) around (0, 0), as the splash draws them"""
    out = []
    for k, (dx, dy) in enumerate(DIRS):
        out.append((ICE, 0, 0, dx * LEN, dy * LEN))
        b = 1
        while b * STEP < LEN:
            bx, by, bl = dx * b * STEP, dy * b * STEP, (LEN - b * STEP) / 3
            for kk in ((k + 1) % 6, (k + 5) % 6):
                ex, ey = DIRS[kk]
                out.append((CYAN, bx, by, bx + ex * bl, by + ey * bl))
            b += 1
    return out


def svg():
    h = VIEW / 2
    lines = "".join(f'<line x1="{x0:.1f}" y1="{y0:.1f}" x2="{x1:.1f}" y2="{y1:.1f}" stroke="{c}"/>'
                    for c, x0, y0, x1, y1 in segments())
    return (f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="{-h} {-h} {VIEW} {VIEW}" role="img" '
            f'aria-label="6 Snowflake 7: a snow crystal">\n<title>6 Snowflake 7</title>\n'
            f'<rect x="{-h}" y="{-h}" width="{VIEW}" height="{VIEW}" rx="36" fill="{BG}"/>\n'
            f'<g stroke-width="5" stroke-linecap="round">{lines}</g>\n'
            f'<rect x="-6" y="-6" width="12" height="12" fill="{ICE}"/>\n</svg>\n')


def png(size, rounded=True):
    ss = 4
    S = size * ss
    im = Image.new("RGBA", (S, S), (0, 0, 0, 0))
    d = ImageDraw.Draw(im)
    sc = S / VIEW
    if rounded:
        d.rounded_rectangle([0, 0, S - 1, S - 1], radius=int(36 * sc), fill=BG)
    else:
        d.rectangle([0, 0, S, S], fill=BG)
    c = S / 2
    for col, x0, y0, x1, y1 in segments():
        d.line([c + x0 * sc, c + y0 * sc, c + x1 * sc, c + y1 * sc], fill=col, width=max(1, int(5 * sc)))
        for x, y in ((x0, y0), (x1, y1)):   # round caps
            r = 2.5 * sc
            d.ellipse([c + x * sc - r, c + y * sc - r, c + x * sc + r, c + y * sc + r], fill=col)
    d.rectangle([c - 6 * sc, c - 6 * sc, c + 6 * sc, c + 6 * sc], fill=ICE)
    return im.resize((size, size), Image.LANCZOS)


def social(fonts="/usr/share/fonts/opentype/inter"):
    """the link preview (Open Graph / Twitter card), 1200 x 630: the crystal and the name (Inter, OFL)"""
    from PIL import ImageFont
    im = Image.new("RGB", (1200, 630), BG)
    im.paste(png(440, rounded=False).convert("RGB"), (50, 95))
    d = ImageDraw.Draw(im)
    bold = ImageFont.truetype(f"{fonts}/Inter-Bold.otf", 78)
    reg = ImageFont.truetype(f"{fonts}/Inter-Regular.otf", 36)
    big = ImageFont.truetype(f"{fonts}/Inter-Bold.otf", 120)
    x, y = 540, 150                        # "6❄7": the snowflake is the crystal itself (Inter has no U+2744)
    d.text((x, y), "6", font=big, fill=ICE)
    w6 = d.textlength("6", font=big)
    r = 46                                 # a simple six-armed flake, glyph-sized, drawn 4x and scaled down
    g = Image.new("RGBA", (4 * (2 * r + 20), 4 * (2 * r + 20)), (0, 0, 0, 0))
    gd, o = ImageDraw.Draw(g), 4 * (r + 10)
    def seg(xa, ya, xb, yb):
        gd.line([o + 4 * xa, o + 4 * ya, o + 4 * xb, o + 4 * yb], fill=ICE, width=36)
        for px, py in ((xa, ya), (xb, yb)):
            gd.ellipse([o + 4 * px - 18, o + 4 * py - 18, o + 4 * px + 18, o + 4 * py + 18], fill=ICE)
    for k, (dx, dy) in enumerate(DIRS):
        seg(0, 0, dx * r, dy * r)
        for kk in ((k + 1) % 6, (k + 5) % 6):
            ex, ey = DIRS[kk]
            seg(dx * r * 0.55, dy * r * 0.55, dx * r * 0.55 + ex * r * 0.32, dy * r * 0.55 + ey * r * 0.32)
    g = g.resize((2 * r + 20, 2 * r + 20), Image.LANCZOS)
    cx, cy = int(x + w6 + 22 + r), y + 86
    im.paste(g, (cx - r - 10, cy - r - 10), g)
    d.text((cx + r + 22, y), "7", font=big, fill=ICE)
    d.text((544, 305), "Every song is a snow crystal.", font=reg, fill=CYAN)
    d.text((544, 365), "Firmware for the M-VAVE FM-1", font=reg, fill=ICE)
    d.text((544, 412), "and a studio in your browser.", font=reg, fill=ICE)
    return im


if __name__ == "__main__":
    out = Path(__file__).resolve().parent.parent / "web" / "icons"
    (out / "icon.svg").write_text(svg(), encoding="utf-8")
    png(192).save(out / "icon-192.png")
    png(512).save(out / "icon-512.png")
    png(180, rounded=False).convert("RGB").save(out / "apple-touch-icon.png")   # iOS rounds it itself
    social().save(out / "social-card.png", optimize=True)
    print("icons ->", out)
