# SPDX-License-Identifier: GPL-3.0-or-later
"""Embed the existing panel and the editor's dynamic glyphs in one texture."""
import sys
from io import BytesIO
from pathlib import Path

from PIL import Image, ImageDraw, ImageFont

panel, font, dest = map(Path, sys.argv[1:])
atlas = Image.new("RGBA", (2048, 2048))
with Image.open(panel) as face:
    if face.size != (1280, 1280):
        raise ValueError("Unexpected panel size")
    atlas.paste(face, (0, 0))

draw = ImageDraw.Draw(atlas)
for i, char in enumerate("0123456789-.%"):
    draw.text((1320 + i*56, 48), char, font=ImageFont.truetype(str(font), 64),
              fill="white", anchor="mm", stroke_width=1)
for i, label in enumerate(("All Bands", "Upper Bands", "ON", "OFF", "dBFS", "Pre", "Parallel", "Post")):
    draw.text((1512, 144 + 80*i), label, font=ImageFont.truetype(str(font), 40),
              fill="white", anchor="mm", stroke_width=1)
png = BytesIO()
atlas.save(png, format="PNG")
data = png.getvalue()
with dest.open("w", encoding="ascii") as output:
    output.write("static const unsigned char embeddedAtlas[] = {\n")
    for start in range(0, len(data), 24):
        output.write(",".join(str(b) for b in data[start:start+24]) + ",\n")
    output.write("};\n")
