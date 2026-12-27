#!/usr/bin/env python3
# Copyright (C) 2026 Robert Amstadt
# SPDX-License-Identifier: GPL-3.0-only
"""Render modgui/screenshot-stereo-repeat.png and modgui/thumbnail-stereo-repeat.png.

The live pedal UI is drawn by the browser from stylesheet-stereo-repeat.css - these
two PNGs are only what mod-ui shows in the plugin browser and the pedalboard
constructor, which cannot run CSS. They are composited from the same assets the
stylesheet uses (pedal body, knob filmstrip, footswitch), with the geometry
below kept in step with the stylesheet.

If they go missing mod-ui falls back to its own default pedal image, so a stale
image here is a cosmetic bug, never a broken plugin.

    python3 tools/make-modgui-images.py

Needs Pillow on the HOST only; nothing generated here is built or run on device.
"""

import os
import sys

from PIL import Image, ImageDraw, ImageFont

HERE = os.path.dirname(os.path.abspath(__file__))
MODGUI = os.path.join(HERE, "..", "modgui")

W, H = 230, 431
KNOB = 60
KNOB_CELL = 66          # 60px knob + inline-block gap
KNOB_ROW_H = 73
GROUP_TOP = 20
BRAND_TOP = 200
LIGHT_TOP = 253
NAME_TOP = 350
FOOTSWITCH = 66
FOOTSWITCH_TOP = 285

# (label, normalised default) - the filmstrip frame follows the TTL default.
KNOBS = [
    [("FREQ", 0.594), ("REPEATS", 3 / 23.0), ("FEEDBACK", 0.9)],   # 4 Hz on a log 0.1-50
    [("SKEW", 0.5), ("LIMITER", None)],                            # None: the toggle, off
]


def font(size, bold=False):
    names = ["DejaVuSans-Bold.ttf" if bold else "DejaVuSans.ttf"]
    for d in ("/usr/share/fonts/truetype/dejavu", "/usr/share/fonts/TTF"):
        for n in names:
            p = os.path.join(d, n)
            if os.path.exists(p):
                return ImageFont.truetype(p, size)
    return ImageFont.load_default()


def knob_frame(strip, value):
    frames = strip.width // strip.height
    i = min(frames - 1, max(0, round(value * (frames - 1))))
    s = strip.height
    return strip.crop((i * s, 0, (i + 1) * s, s)).resize((KNOB, KNOB), Image.LANCZOS)


def centred_text(draw, y, text, f, fill="black"):
    w = draw.textlength(text, font=f)
    draw.text(((W - w) / 2, y), text, font=f, fill=fill)
    return w


def main():
    body = Image.open(os.path.join(MODGUI, "pedals/boxy/cyan.png")).convert("RGBA")
    strip = Image.open(os.path.join(MODGUI, "knobs/boxy/black.png")).convert("RGBA")
    fsw = Image.open(os.path.join(MODGUI, "pedals/footswitch.png")).convert("RGBA")

    toggle = Image.open(os.path.join(MODGUI, "assets/toggle.png")).convert("RGBA")
    lamp = Image.open(os.path.join(MODGUI, "assets/red-light-off.png")).convert("RGBA")

    img = body.resize((W, H))
    draw = ImageDraw.Draw(img)
    label = font(11, bold=True)

    for row, knobs in enumerate(KNOBS):
        x0 = (W - KNOB_CELL * len(knobs)) // 2
        y = GROUP_TOP + row * KNOB_ROW_H
        for col, (name, value) in enumerate(knobs):
            cx = x0 + col * KNOB_CELL + (KNOB_CELL - KNOB) // 2
            if value is None:
                # The bottom half of the sprite is "off". 33x48, centred, with its lamp.
                sw = toggle.crop((0, toggle.height // 2, toggle.width, toggle.height))
                img.alpha_composite(sw.resize((33, 48), Image.LANCZOS), (cx + 13, y + 6))
                img.alpha_composite(lamp.resize((20, 20), Image.LANCZOS), (cx + 45, y + 20))
            else:
                img.alpha_composite(knob_frame(strip, value), (cx, y))
            tw = draw.textlength(name, font=label)
            draw.text((cx + (KNOB - tw) / 2, y + KNOB_ROW_H - 12), name, font=label, fill="black")

    brand = font(18, bold=True)
    tw = draw.textlength("LOOPERLATIVE", font=brand)
    bx = (W - tw) / 2
    draw.rounded_rectangle((bx - 10, BRAND_TOP, bx + tw + 10, BRAND_TOP + 30),
                           radius=12, outline="black", width=4)
    draw.text((bx, BRAND_TOP + 5), "LOOPERLATIVE", font=brand, fill="black")

    draw.ellipse((W / 2 - 5, LIGHT_TOP + 11, W / 2 + 5, LIGHT_TOP + 21), fill=(180, 20, 10))

    # Footswitch sprite is two 88x88 states stacked; the top one is "on".
    sw = fsw.crop((0, 0, fsw.width, fsw.width)).resize((FOOTSWITCH, FOOTSWITCH), Image.LANCZOS)
    img.alpha_composite(sw, ((W - FOOTSWITCH) // 2, FOOTSWITCH_TOP))

    centred_text(draw, NAME_TOP, "Stereo Repeat", font(21))

    img.save(os.path.join(MODGUI, "screenshot-stereo-repeat.png"))
    img.resize((39, 73), Image.LANCZOS).save(os.path.join(MODGUI, "thumbnail-stereo-repeat.png"))
    print("wrote modgui/screenshot-stereo-repeat.png and modgui/thumbnail-stereo-repeat.png")
    return 0


if __name__ == "__main__":
    sys.exit(main())
