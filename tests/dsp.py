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


def render(samples, rate, controls=None, block=257, meters=None):
    api = descriptor.contents
    instance = api.new(descriptor, rate, b"", None)
    if not instance:
        raise ValueError("LV2 instantiate failed")
    try:
        ports = {port: Float(value) for port, value in (controls or {}).items()}
        for port, value in ports.items():
            api.connect(instance, port, C.byref(value))
        if meters is not None:
            for i in range(33,37):
                ports[i] = Float(-72)
                api.connect(instance, i, C.byref(ports[i]))
        api.activate(instance)
        arrays = [(Float * len(samples))() for _ in range(4)]
        arrays[0][:] = samples
        for start in range(0, len(samples), block):
            for port, buf in enumerate(arrays):
                api.connect(instance, port, C.byref(buf, start * C.sizeof(Float)))
            api.run(instance, min(block, len(samples)-start))
        if meters is not None:
            meters[:] = [ports[i].value for i in range(33,37)]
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

    def test_dyno_meters(self):
        for route in range(3):
            for band, freq in enumerate((40,750,4400,11000)):
                signal = tone(freq,48000)
                settings = {29+j:int(j==band) for j in range(4)}
                settings.update({4:0,22:80,23:-24,24:route})
                meters = []
                wet = render(signal,48000,settings,meters=meters)
                self.assertEqual(wet,render(signal,48000,settings))
                self.assertTrue(-72 < meters[band] < 0)
                self.assertEqual([x for i,x in enumerate(meters) if i!=band],[-72]*3)
                lower = []
                render(signal,48000,{**settings,7:-6},meters=lower)
                self.assertEqual(meters,lower)  # Relative to band, independent of trim
                render(signal,48000,{**settings,22:0},meters=lower)
                self.assertEqual(lower,[-72]*4)

    def test_dyno_thresholds(self):
        for i, freq in enumerate((40, 750, 4400, 11000)):
            signal = tone(freq,48000)
            off = {29+j:0 for j in range(4)}
            dry = render(signal,48000,{6:0})
            self.assertEqual(dry,render(signal,48000,{6:0,22:80,**off}))
            knobs = {**off,29+i:1,6:0,22:80,23:-18}
            wet,right = render(signal,48000,knobs)
            self.assertEqual(max(map(abs,right)),0)
            self.assertGreater(max(abs(a-b) for a,b in zip(wet,dry[0])),.003)
            self.assertEqual(wet,render(signal,48000,{**knobs,23:-24,25+i:6})[0])
            self.assertEqual(wet,render(signal,48000,{**knobs,25+(i+1)%4:12})[0])
            clean = render(signal,48000,{**knobs,23:0,25+i:24})[0]
            rms = lambda y: sum((a-b)**2 for a,b in zip(y[-4800:],dry[0][-4800:]))
            self.assertLess(rms(clean),.1*rms(wet))

    def test_extra_mid_range(self):
        x = tone(500,48000)
        options = {6:0,22:100,23:-24,29:0,31:0,32:0}
        def third(offset):
            return magnitude(render(x,48000,{**options,26:offset})[0],1500,48000)
        self.assertTrue(third(24)>third(30)>third(36)>0)
        self.assertEqual(third(36),third(37))

    def test_gain_compensation(self):
        signal = tone(500,48000)
        for peak in (.05,.2,.6):
            x = [v*peak/.2 for v in signal]
            previous = 0
            for master in (0,-12,-24,-42,-60):
                y,_ = render(x,48000,{6:0,22:80,23:master,29:0,31:0,32:0})
                self.assertLess(abs(20*math.log10(magnitude(y,500,48000)/peak)),.03)
                harmonic = magnitude(y,1500,48000)
                self.assertGreater(harmonic,previous)
                previous = harmonic

    def test_exciter_extension(self):
        x = tone(5000,48000)
        dry,_ = render(x,48000)
        full,_ = render(x,48000,{21:110})
        extra,_ = render(x,48000,{21:120})
        self.assertLess(max(abs((a-d)-1.1*(b-d)) for a,b,d in zip(extra,full,dry)),1e-6)

    def test_high_band_alias_and_burst(self):
        # The 33 kHz third harmonic of 11 kHz folds to 15 kHz without filtering.
        for rate in (44100,48000,96000):
            x = tone(11000,rate)
            y,_ = render(x,rate,{6:0,22:100,23:-60,29:0,30:0,31:0})
            self.assertLess(max(map(abs,y)),.35)
            if rate<=48000:
                self.assertLess(magnitude(y,rate-33000,rate),.001)
            else:
                self.assertGreater(magnitude(y,33000,rate),.01)

    def test_dyno_routing(self):
        signal = tone(750,48000)
        paths = []
        for route in range(3):
            knobs = {4:0,22:75,23:-15,24:route,21:45}
            out, right = render(signal,48000,knobs)
            self.assertEqual(out,render(signal,48000,knobs,31)[0])
            self.assertEqual(max(map(abs,right)),0)
            for other in paths:
                self.assertGreater(max(abs(a-b) for a,b in zip(out,other)),1e-5)
            paths.append(out)
            self.assertEqual(render(signal,48000,{**knobs,22:0}),
                             render(signal,48000,{4:0,21:45}))
            for master in (-60,0):
                extreme = render(signal,48000,{**knobs,23:master,22:100})[0]
                self.assertTrue(all(math.isfinite(x) for x in extreme))

    def test_invalid_sample_recovers(self):
        valid = tone(5000, 48000)
        a, _ = render([float("nan"), float("inf")] + valid, 48000, {6: float("nan")})
        b, _ = render([0, 0] + valid, 48000)
        self.assertEqual(a, b)


if __name__ == "__main__":
    unittest.main()
