# SPDX-License-Identifier: GPL-3.0-or-later
"""Render stereo audio through installed AU or VST3 bundles with Pedalboard."""
import platform
import sys
from pathlib import Path

import numpy as np
from pedalboard import load_plugin


def check(path):
    plugin = load_plugin(str(path.resolve()))
    print(f"{platform.machine()} {path.name} — {plugin.name}", flush=True)
    params = {p.name: p for p in plugin.parameters.values()}

    def render(signal, rate, mix, exciter):
        params["Mix"].raw_value = mix
        params["Exciter"].raw_value = exciter
        output = plugin(signal.copy(), rate, buffer_size=256, reset=True)
        if output.shape != signal.shape or not np.isfinite(output).all():
            raise ValueError("Invalid stereo output")
        np.testing.assert_allclose(output[1], 0, atol=1e-7)
        return output[0, -rate//10:]

    for rate in (44100, 48000, 96000):
        for feed, orders in ((5000, (2, 3)), (2500, (4,))):
            signal = np.zeros((2, rate//4), dtype=np.float32)
            signal[0] = 0.2 * np.sin(2 * np.pi * feed * np.arange(rate//4) / rate)
            dry = render(signal, rate, 0, 1)
            np.testing.assert_allclose(dry, signal[0, -len(dry):], atol=1e-6)
            clean = render(signal, rate, 1, 0)
            delta = np.sqrt(np.mean((clean - dry)**2))
            if not delta > .001:
                raise ValueError(f"{rate} Hz, {feed} Hz feed, no band processing")
            print(f"{rate} Hz, {feed} Hz feed, bands vs dry {20*np.log10(delta):.2f} dBFS RMS")
            wet = render(signal, rate, 1, 1)
            spectrum = 2 * np.abs(np.fft.rfft(wet - clean)) / len(wet)
            for order in orders:
                level = spectrum[feed * order // 10]
                if not level > 0.0001:
                    raise ValueError(f"{rate} Hz, {feed} Hz feed, H{order} missing ({level})")
        print(f"PASS {rate} Hz: dry mix, channel isolation, H2, H3, H4", flush=True)


if __name__ == "__main__":
    if len(sys.argv) < 2:
        raise SystemExit("Pass at least one .vst3 or .component path")
    for bundle in sys.argv[1:]:
        check(Path(bundle))
