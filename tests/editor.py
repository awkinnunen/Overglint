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

if os.environ.get("RUNNER_ENVIRONMENT") != "github-hosted":
    raise SystemExit("Only run this screen test on a dedicated GitHub-hosted desktop")

bundle = Path(sys.argv[1])
plugin = load_plugin(str(bundle.resolve()))
if sys.platform == "linux":
    # JUCE may query a property of the absent active window on a new Xvfb
    # display. Log that query and keep the default handler for other errors.
    import ctypes as C

    class XError(C.Structure):
        _fields_ = [("type", C.c_int), ("display", C.c_void_p), ("resource", C.c_ulong),
                    ("serial", C.c_ulong), ("error", C.c_ubyte), ("request", C.c_ubyte)]

    Handler = C.CFUNCTYPE(C.c_int, C.c_void_p, C.POINTER(XError))
    x11 = C.CDLL("libX11.so.6")
    x11.XSetErrorHandler.argtypes = [Handler]
    x11.XSetErrorHandler.restype = Handler

    @Handler
    def handle(display, event):
        e = event.contents
        if (e.error, e.request, e.resource) == (3, 20, 0):
            print("Xvfb: X_GetProperty on an absent window", flush=True)
            return 0
        return previous(display, event)

    previous = x11.XSetErrorHandler(handle)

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
            right, bottom = round(left+640*scale), round(top+486*scale)
            if left < -3 or top < -3 or right > image.width+3 or bottom > image.height+3:
                continue
            crop = image.crop((left, top, right, bottom))
            data = np.asarray(crop.resize((640, 486)), dtype=np.int16)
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
                dest = Path("build/previews")
                dest.mkdir(parents=True, exist_ok=True)
                crop.save(dest / (bundle.name + ".png"))
                # Exercise host automation via the actual X11 child window.
                for x, y in ((444, 47), (398, 152), (535, 246), (425, 435)):
                    subprocess.run(["xdotool", "mousemove", str(round(left+x*scale)),
                                    str(round(top+y*scale)), "click", "1"], check=True)
                    time.sleep(.15)
                results.append(crop.size)
                return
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
    for key, target in (("Mode", 0), ("Mix", .25), ("Exciter", .75), ("Presence threshold offset", .75)):
        if abs(params[key]-target) > .025:
            raise RuntimeError(f"{key} did not reach the host: {params[key]} vs {target}")
    print("PASS Mode, Mix, Exciter and individual threshold gestures reached the host")
print("Editor closed", bundle.name, results)
