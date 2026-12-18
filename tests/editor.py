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


MINT, GOLD, PAPER = (104,224,205), (255,179,108), (232,232,219)


def panel():
    """Find the default panel by the four orange Dyno switches on Xvfb."""
    image = ImageGrab.grab().convert("RGB")
    pixels = np.asarray(image, dtype=np.int16)
    orange = np.max(np.abs(pixels - GOLD),axis=2) < 20
    # Four switches, each ~30 px high, with gaps for the labels.
    columns = np.flatnonzero(orange.sum(axis=0)>85)
    if len(columns)<6:
        return None
    x = columns[0]+3
    rows = np.flatnonzero(orange[:,x])
    if len(rows)<85:
        return None
    blocks = [r for r in np.split(rows,np.flatnonzero(np.diff(rows)>1)+1) if len(r)>19]
    if len(blocks)!=4:
        return None
    scale = (blocks[-1].mean()-blocks[0].mean())/228
    left, top = round(columns[0]-573*scale), round(blocks[0].mean()+.5-231*scale)
    return left, top, scale


def inspect():
    try:
        if sys.platform != "linux":
            time.sleep(2)
            return
        for _ in range(18):
            time.sleep(.5)
            view = panel()
            if view is not None:
                break
        if view is None:
            subprocess.run(["xwininfo", "-root", "-tree"], check=False)
            return
        left, top, scale = view
        def frame():
            crop=ImageGrab.grab(bbox=(left,top,left+round(884*scale),top+round(656*scale)))
            return crop.convert("RGB").resize((884,656))

        def colour(image, x, y, expected):
            actual = image.getpixel((x,y))
            if max(abs(a-b) for a,b in zip(actual,expected))>25:
                raise RuntimeError(f"Panel pixel at {x},{y} is {actual}, expected {expected}")
        def move(x,y):
            return ["mousemove",str(round(left+x*scale)),str(round(top+y*scale))]
        def click(x,y,dy=None):
            events = ["click","1"] if dy is None else [
                "mousedown","1","sleep","0.1",*move(x,y+dy),"sleep","0.1","mouseup","1"]
            subprocess.run(["xdotool",*move(x,y),*events],check=True)
            time.sleep(.22)

        crop=frame()
        colour(crop,370,145,PAPER)
        colour(crop,579,230,GOLD)
        colour(crop,27,382,MINT)
        dest=Path("build/previews")
        dest.mkdir(parents=True,exist_ok=True)
        crop.save(dest/(bundle.name+".png"))
        click(240,129)  # Upward Comp All
        click(502,548,-70)
        colour(frame(),407,230,MINT)
        colour(frame(),407,250,GOLD)
        click(441,122)
        colour(frame(),361,240,GOLD)
        colour(frame(),453,240,MINT)
        click(441,171)
        colour(frame(),361,240,MINT)
        colour(frame(),453,240,GOLD)
        click(842,130)  # Dyno None
        colour(frame(),407,240,MINT)
        click(791,130)
        colour(frame(),579,230,GOLD)
        click(79,548,70)
        click(287,548,-70)
        click(738,548,35)
        click(120,167)
        click(755,167)
        click(202,383)
        click(754,307)
        click(592,231)
        results.append(crop.size)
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
    for key, target in (("Mode",0),("Mix",.5),("Exciter",60.5/120),("Output",5/12),
                        ("Detector trim",.75),("Presence threshold offset",.75),
                        ("Dyno routing",1),("Dyno amount",.5),("Dyno master threshold",.75),
                        ("Dyno Mid threshold offset",.75),("Dyno Low enable",0)):
        if abs(params[key]-target) > .025:
            raise RuntimeError(f"{key} did not reach the host: {params[key]} vs {target}")
    print("PASS dynamic routing, group switches, dials, masters and band thresholds")
print("Editor closed", bundle.name, results)
