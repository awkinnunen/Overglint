# SPDX-License-Identifier: GPL-3.0-or-later
"""Embed the same two-times artwork used by the X11 and JSFX editors."""
from pathlib import Path
import struct
import sys

panel, dest = map(Path, sys.argv[1:])
data = panel.read_bytes()
if data[:8] != b'\x89PNG\r\n\x1a\n' or struct.unpack('>II', data[16:24]) != (2048,2048):
    raise ValueError('Run make artwork to regenerate the matrix sprite sheet')
with dest.open('w', encoding='ascii') as output:
    output.write('static const unsigned char embeddedAtlas[] = {\n')
    for start in range(0,len(data),24):
        output.write(','.join(str(b) for b in data[start:start+24])+',\n')
    output.write('};\n')
