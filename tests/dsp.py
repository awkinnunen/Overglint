# SPDX-License-Identifier: GPL-3.0-or-later
"""Exercise the actual LV2 ABI. Run after make, from the repository root."""
import ctypes as C
import math
from pathlib import Path
import sys
import unittest

LIBRARY = Path(sys.argv.pop(1) if len(sys.argv) > 1 else "build/linux/Overglint.lv2/overglint.so")
plugin = C.CDLL(str(LIBRARY.resolve()))
Handle = C.c_void_p
UInt = C.c_uint32
Float = C.c_float


class Descriptor(C.Structure):
    _fields_ = [
        ("uri", C.c_char_p),
        ("new", C.CFUNCTYPE(Handle, Handle, C.c_double, C.c_char_p, Handle)),
        ("connect", C.CFUNCTYPE(None, Handle, UInt, Handle)),
        ("activate", C.CFUNCTYPE(None, Handle)),
        ("run", C.CFUNCTYPE(None, Handle, UInt)),
        ("deactivate", Handle),
        ("free", C.CFUNCTYPE(None, Handle)),
    ]


plugin.lv2_descriptor.argtypes = [UInt]
plugin.lv2_descriptor.restype = C.POINTER(Descriptor)
descriptor = plugin.lv2_descriptor(0)


def render(samples, rate, controls=None, block=257):
    api = descriptor.contents
    instance = api.new(descriptor, rate, b"", None)
    if not instance:
        raise ValueError("LV2 instantiate failed")
    try:
        ports = {port: Float(value) for port, value in (controls or {}).items()}
        for port, value in ports.items():
            api.connect(instance, port, C.byref(value))
        api.activate(instance)
        arrays = [(Float * len(samples))() for _ in range(4)]
        arrays[0][:] = samples
        for start in range(0, len(samples), block):
            for port, buf in enumerate(arrays):
                api.connect(instance, port, C.byref(buf, start * C.sizeof(Float)))
            api.run(instance, min(block, len(samples)-start))
        return list(arrays[2]), list(arrays[3])
    finally:
        api.free(instance)


def tone(freq, rate):
    return [.2*math.sin(math.tau*freq*n/rate) for n in range(rate//4)]


def magnitude(samples, freq, rate):
    tail = samples[-rate//10:]
    angle = math.tau*freq/rate
    re = sum(v*math.cos(angle*i) for i, v in enumerate(tail))
    im = sum(v*math.sin(angle*i) for i, v in enumerate(tail))
    return 2*math.hypot(re, im)/len(tail)


class DSPTests(unittest.TestCase):
    def test_harmonics_and_channel_isolation(self):
        for rate in (44100, 48000, 96000):
            for freq, orders in ((5000, (2, 3)), (2500, (4,))):
                signal = tone(freq, rate)
                clean, _ = render(signal, rate)
                wet, right = render(signal, rate, {21: 100})
                delta = [a-b for a, b in zip(wet, clean)]
                self.assertEqual(max(map(abs, right)), 0)
                for order in orders:
                    with self.subTest(rate=rate, feed=freq, harmonic=order):
                        self.assertGreater(magnitude(delta, freq*order, rate), .0001)

    def test_block_invariance_and_dry_mix(self):
        signal = tone(5000, 48000)
        for block in (1, 16, 1024):
            self.assertEqual(render(signal, 48000, {21: 80}, block),
                             render(signal, 48000, {21: 80}, 257))
        dry, _ = render(signal, 48000, {21: 100, 6: 0})
        self.assertEqual(dry, [Float(n).value for n in signal])

    def test_low_rate_and_legacy_control(self):
        signal = tone(2500, 24000)
        self.assertEqual(render(signal, 24000), render(signal, 24000, {21: 100}))
        signal = tone(5000, 48000)
        dry, _ = render(signal, 48000)
        old, _ = render(signal, 48000, {20: 100})
        self.assertGreater(magnitude([a-b for a,b in zip(old,dry)], 10000, 48000), .0001)

    def test_invalid_sample_recovers(self):
        valid = tone(5000, 48000)
        a, _ = render([float("nan"), float("inf")] + valid, 48000, {6: float("nan")})
        b, _ = render([0, 0] + valid, 48000)
        self.assertEqual(a, b)


if __name__ == "__main__":
    unittest.main()
