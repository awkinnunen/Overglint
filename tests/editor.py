# SPDX-License-Identifier: GPL-3.0-or-later
"""Check that the packaged editor displays Overglint artwork on a clean CI desktop."""
import os
from pathlib import Path
import sys
import threading
import time

import numpy as np
from pedalboard import load_plugin
from PIL import ImageGrab

if os.environ.get("RUNNER_ENVIRONMENT") != "github-hosted":
    raise SystemExit("Only run this screen test on a dedicated GitHub-hosted desktop")

bundle = Path(sys.argv[1])
plugin = load_plugin(str(bundle.resolve()))
stop = threading.Event()
results = []


def panel():
    # The long turquoise rule over the threshold and the orange arc distinguish
    # the editor from a generic host parameter list. Only retain the panel crop.
    image = ImageGrab.grab().convert("RGB")
    pixels = np.asarray(image, dtype=np.int16)
    mint = np.max(np.abs(pixels - [112, 214, 206]), axis=2) < 15
    for y in np.flatnonzero(mint.sum(axis=1) > 230):
        runs = np.flatnonzero(np.diff(np.r_[False, mint[y], False]))
        for x, end in runs.reshape(-1, 2):
            if end-x < 230:
                continue
            scale = (end-x)/269
            left, top = round(x-28*scale), round(y-98*scale)
            right, bottom = round(left+640*scale), round(top+486*scale)
            if left < -3 or top < -3 or right > image.width+3 or bottom > image.height+3:
                continue
            crop = image.crop((left, top, right, bottom))
            data = np.asarray(crop.resize((640, 486)), dtype=np.int16)
            gold = np.max(np.abs(data[130:265, 90:230] - [240, 183, 101]), axis=2) < 26
            if gold.sum() > 90:
                return crop
    return None


def inspect():
    try:
        for _ in range(8):
            time.sleep(.65)
            crop = panel()
            if crop is not None:
                dest = Path("build/previews")
                dest.mkdir(parents=True, exist_ok=True)
                crop.save(dest / (bundle.name + ".png"))
                results.append(crop.size)
                return
    finally:
        stop.set()


worker = threading.Thread(target=inspect, daemon=True)
worker.start()
plugin.show_editor(stop)
worker.join(timeout=12)
if not results:
    raise RuntimeError(f"No Overglint panel detected for {bundle.name}")
print("PASS", bundle.name, "custom editor", results[0])
