# Dyno in Overglint 1.2.1

[Download and installation](../README.md#download-and-install) · [Routing overview](../README.md#getting-started)

## Setting the thresholds

The four Dyno switches are independent of the upward compressor switches. Both sections share the original filters (Low below 80 Hz, Mid nominally 80 Hz to 3 kHz, Presence above 3 kHz and Air above 9 kHz). Presence and Air overlap. Driving both hard can colour the same peaks twice.

Start with Amount at 20%, Parallel, Mid only and a master threshold of −24 dBFS. Lower the threshold until loud notes change character. Adjust each band's offset within ±24 dB of the master (Mid extends to +36 dB). The custom editors show effective thresholds. Low, Mid, Presence and Air use sensitivity offsets of +6, 0, +18 and +30 dB. With the master at −24 dBFS and all offsets centred, the four thresholds read −30, −24, −42 and −54 dBFS. The threshold is a soft transition. Dyno meters show the peak of the compensated nonlinear return relative to the band peak, with a −72 dBFS reference floor. They estimate colour. Use a spectrum analyser to measure harmonic distortion. Upward Comp meters show absolute added level in dBFS. Double-click to reset a slider. Amount defaults to zero. Mix still controls the original upward and Exciter return. Set both Amount and Mix to zero for dry audio at unity Output.

- **Pre** shapes each band before its upward detector and gain stage.
- **Parallel** shapes each original band independently of upward processing.
- **Post** shapes each original band plus its own mixed upward return.

Only the nonlinear difference is added, so the dry input is never doubled. The existing Exciter remains on its original path. Routing changes fade Dyno down and back up. Reduce Output if necessary.

## Transfer and tests

Dyno uses a cubic curve and estimates the part proportional to the input using a 35 ms moving average of the second and fourth moments. Subtracting this component limits fundamental attenuation. Peak tracking with an 80 ms release normalizes the effect across a wide dynamic range. It does not guarantee equal loudness for complex signals.

Presence and Air oversample the nonlinear return at twice the host rate. Their return is delayed by 15 samples. The dry path has no added latency. Filtering can leave little third harmonic above 8 kHz at 48 kHz, and some aliasing is still possible. The Exciter dial runs from 0 to 11. The host stores 0–120%. The 0–100% range keeps the original response. The dial reads 10 at 110% and 11 at 120%. Moving from 10 to 11 raises the return by another 10% (+0.83 dB). Leave headroom.

## Reading the meters

If Mid stays high, raise its offset toward +36 dB or turn that band off to compare. If the high meters barely move, try a bright attack, check that Dyno is enabled for those bands and lower their offsets. Quiet high-frequency content can remain below the threshold even with plenty of bass energy. Changes to the Upward Comp switches alone do not enable or disable Dyno.

## Dwarf performance

The released ARM64 DSP binary matches development build 2.15. We compared it with development build 2.13 on a MOD Dwarf at 48 kHz with 256-frame blocks. With four Dyno bands active, Amount at 43.5%, Exciter at 95.7% and Mix at 69.5%, the median processing time per frame fell by 8.1% in Pre, 6.2% in Parallel and 7.4% in Post. These are relative changes for Overglint alone in a synthetic stereo benchmark. Whole-board load also depends on the other effects and the input signal.

The optimizations retain separate detectors and double-rate processing on the high bands. In the ARM comparison, 3,017,810 output samples matched build 2.13 exactly across recorded bass, synthetic signals, automation and buffer tests. Other processors and compilers may round differently.

For the LV2 ABI tests, run `python3 tests/dsp.py path/to/overglint.so`. Build the timing host as described in `tests/lv2_compare.c`. Run `compare old.so new.so bench` for all bands or `compare old.so new.so board` for the benchmark settings. Board 2 enables Mid alone in Dyno. Route −1 disables Dyno, 0 selects Pre, 1 Parallel and 2 Post. The benchmark uses a synthetic stereo block and thread CPU time outside JACK.
