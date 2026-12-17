# SPDX-License-Identifier: GPL-3.0-or-later
"""Render Overglint's scalable faceplate, or resize a complete editor preview."""
import argparse
import math
from pathlib import Path

import cairo

ROOT = Path(__file__).resolve().parents[1]
PAPER = "#f5f2e7"
MUTED = "#a3b8c2"
LINE = "#39505e"
GOLD = "#f0b765"
TEAL = "#70d6ce"


def rgb(value):
    return tuple(int(value[i:i + 2], 16) / 255 for i in (1, 3, 5))


def panel():
    surface = cairo.ImageSurface(cairo.FORMAT_RGB24, 1280, 1280)
    cr = cairo.Context(surface)
    cr.scale(2, 2)

    def ink(color):
        cr.set_source_rgb(*rgb(color))

    def rect(x, y, width, height, color):
        ink(color)
        cr.rectangle(x, y, width, height)
        cr.fill()

    def line(x1, y1, x2, y2, color, width=1):
        ink(color)
        cr.set_line_width(width)
        cr.move_to(x1, y1)
        cr.line_to(x2, y2)
        cr.stroke()

    def circle(x, y, radius, color):
        ink(color)
        cr.arc(x, y, radius, 0, math.tau)
        cr.fill()

    def text(x, y, words, size, color=PAPER, bold=False, align="left"):
        cr.select_font_face("Liberation Sans", cairo.FONT_SLANT_NORMAL,
                            cairo.FONT_WEIGHT_BOLD if bold else cairo.FONT_WEIGHT_NORMAL)
        cr.set_font_size(size)
        extent = cr.text_extents(words)
        if align == "right":
            x -= extent.x_advance
        elif align == "center":
            x -= extent.x_advance / 2
        ink(color)
        cr.move_to(x, y)
        cr.show_text(words)

    bg = cairo.LinearGradient(0, 0, 590, 640)
    bg.add_color_stop_rgb(0, *rgb("#203745"))
    bg.add_color_stop_rgb(0.52, *rgb("#14232e"))
    bg.add_color_stop_rgb(1, *rgb("#101d26"))
    cr.set_source(bg)
    cr.paint()
    # Four rising partials form the mark.
    for i, height in enumerate((12, 21, 32, 43)):
        x = 26 + 8*i
        line(x, 58, x+8, 58-height, TEAL if i < 2 else GOLD, 3)
    text(73, 49, "Overglint", 36, bold=True)
    text(75, 69, "Audio Enhancer", 13, MUTED)
    line(28, 84, 612, 84, LINE)
    rect(28, 99, 269, 181, "#1c303c")
    line(28, 99, 297, 99, TEAL, 2)
    text(44, 125, "MASTER THRESHOLD", 13, bold=True)
    cx, cy = 162, 197
    for i in range(37):
        a = math.radians(135 + 7.5*i)
        r = 65 if i % 6 == 0 else 68
        line(cx+r*math.cos(a), cy+r*math.sin(a),
             cx+71*math.cos(a), cy+71*math.sin(a), MUTED if i % 6 == 0 else LINE)
    circle(cx, cy+2, 55, "#0b151d")
    circle(cx, cy, 55, "#466070")
    circle(cx, cy, 53, "#223743")
    circle(cx, cy, 48, "#203440")
    text(103, 266, "−58", 10, MUTED, align="center")
    text(220, 266, "−22", 10, MUTED, align="center")
    for title, top in (("Mix", 100), ("Exciter", 194)):
        text(327, top+29, title, 22, bold=True)
        line(330, top+52, 603, top+52, LINE, 5)
        text(330, top+73, "0%" if title=="Mix" else "0", 11, MUTED)
        text(604, top+73, "100%" if title=="Mix" else "11", 11, MUTED, align="right")
    line(326, 186, 606, 186, LINE)
    line(28, 295, 612, 295, LINE)
    text(30, 317, "UPWARD COMP", 12, TEAL, True)
    text(611, 317, "PEAK  /  −72 … 0 dBFS", 10, MUTED, align="right")
    for i, name in enumerate(("Low  ·  <80 Hz", "Mid  ·  80 Hz–3 kHz",
                              "Presence  ·  >3 kHz", "Air  ·  >9 kHz")):
        x = 30 + 148*i
        text(x+34, 346, name, 11)
        rect(x, 357, 132, 6, "#354651")
        line(x, 435, x+132, 435, LINE, 3)
    line(28, 379, 612, 379, LINE)
    text(30, 402, "BAND THRESHOLD", 12, TEAL, True)
    text(611, 402, "dBFS", 11, MUTED, align="right")
    line(28, 450, 612, 450, LINE)
    rect(0, 451, 640, 189, "#172732")
    text(30, 478, "DYNO", 16, GOLD, True)
    text(611, 478, "RELATIVE COLOUR  /  dB", 10, MUTED, align="right")
    for x, name in ((30, "Master · dBFS"), (230, "Amount"), (430, "Output · dB")):
        text(x, 507, name, 12, PAPER, bold=True)
        line(x, 521, x+176, 521, LINE, 4)
    for i, name in enumerate(("Low", "Mid", "Presence", "Air")):
        x = 30 + 148*i
        text(x+37, 553, name, 12, PAPER, bold=True)
        rect(x, 566, 132, 6, "#354651")
        line(x, 607, x+132, 607, LINE, 3)
    text(30, 630, "Effective thresholds in dBFS", 10, MUTED)
    text(611, 630, "Shift for fine adjustment  ·  Double-click to reset", 10, MUTED, align="right")
    for folder in ("jsfx", "modgui"):
        (ROOT / folder).mkdir(exist_ok=True)
        surface.write_to_png(str(ROOT / folder / "panel.png"))


def thumbnail():
    source = cairo.ImageSurface.create_from_png(str(ROOT / "modgui/screenshot.png"))
    out = cairo.ImageSurface(cairo.FORMAT_RGB24, 320, 243)
    cr = cairo.Context(out)
    cr.scale(320/source.get_width(), 243/source.get_height())
    cr.set_source_surface(source)
    cr.get_source().set_filter(cairo.FILTER_BEST)
    cr.paint()
    out.write_to_png(str(ROOT / "modgui/thumbnail.png"))


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--thumbnail", action="store_true")
    args = parser.parse_args()
    thumbnail() if args.thumbnail else panel()
