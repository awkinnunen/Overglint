# SPDX-License-Identifier: GPL-3.0-or-later
"""Check that the packaged editor displays Overglint artwork on a clean CI desktop."""
import os
from pathlib import Path
import subprocess
import sys
import threading
import time

import numpy as np
from pedalboard import load_plugin
from PIL import ImageGrab

if os.environ.get("RUNNER_ENVIRONMENT") != "github-hosted" and not os.environ.get("OVERGLINT_TEST_XVFB"):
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
    mint = np.max(np.abs(pixels - np.array([112, 214, 206], dtype=np.int16)), axis=2) < 25
    for y in np.flatnonzero(mint.sum(axis=1) > 230):
        runs = np.flatnonzero(np.diff(np.r_[False, mint[y], False]))
        for x, end in runs.reshape(-1, 2):
            if end-x < 230:
                continue
            scale = (end-x)/269
            left, top = round(x-28*scale), round(y-98*scale)
            right, bottom = round(left+640*scale), round(top+640*scale)
            if left < -3 or top < -3 or right > image.width+3 or bottom > image.height+3:
                continue
            crop = image.crop((left, top, right, bottom))
            data = np.asarray(crop.resize((640, 640)), dtype=np.int16)
            gold = np.max(np.abs(data[130:265, 90:230] - [240, 183, 101]), axis=2) < 26
            if gold.sum() > 90:
                return crop, left, top, scale
    return None


def inspect():
    try:
        if sys.platform != "linux":
            time.sleep(2)
            return
        for _ in range(8):
            time.sleep(.65)
            view = panel()
            if view is not None:
                crop, left, top, scale = view
                # This section is a smooth gradient across the two panel textures.
                row = np.asarray(crop, dtype=np.int16)[round(12*scale)]
                seam = round(511*scale)
                if np.abs(np.diff(row[seam-5:seam+6], axis=0)).max() > 3:
                    raise RuntimeError("Visible seam in the panel background")
                dest = Path("build/previews")
                dest.mkdir(parents=True, exist_ok=True)
                crop.save(dest / (bundle.name + ".png"))
                # Exercise host automation via the actual X11 child window.
                for x, y in ((444, 47), (398, 152), (535, 246), (425, 435), (397, 472), (318, 521), (277, 607), (45, 549)):
                    subprocess.run(["xdotool", "mousemove", str(round(left+x*scale)),
                                    str(round(top+y*scale)), "click", "1"], check=True)
                    time.sleep(.15)
                results.append(crop.size)
                return
        subprocess.run(["xwininfo", "-root", "-tree"], check=False)
    finally:
        stop.set()


worker = threading.Thread(target=inspect, daemon=True)
worker.start()
plugin.show_editor(stop)
worker.join(timeout=12)
if sys.platform == "linux" and not results:
    raise RuntimeError(f"No Overglint panel detected for {bundle.name}")
if results:
    params = {p.name: p.raw_value for p in plugin.parameters.values()}
    for key, target in (("Mode", 0), ("Mix", .25), ("Exciter", .75), ("Presence threshold offset", .75), ("Dyno routing", 1), ("Dyno amount", .5), ("Dyno Mid threshold offset", .75), ("Dyno Low enable", 0)):
        if abs(params[key]-target) > .025:
            raise RuntimeError(f"{key} did not reach the host: {params[key]} vs {target}")
    print("PASS Mode, Mix, Exciter, Dyno and individual threshold gestures reached the host")
print("Editor closed", bundle.name, results)
