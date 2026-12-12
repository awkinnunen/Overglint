# Overglint

Overglint is a stereo audio enhancer for bringing out breath, consonants and upper harmonics. Four parallel dynamics bands lift quiet detail. A separate Exciter control blends three harmonics into the return.

![Overglint editor with master threshold, mix, exciter and four band meters](modgui/screenshot.png)

## Download and install

| Format | Package | Installation |
| --- | --- | --- |
| REAPER JSFX · Linux and Windows | [Overglint 1.0.0 JSFX](downloads/Overglint-1.0.0-JSFX.zip) | In REAPER, open **Options → Show REAPER resource path**. Copy the extracted Overglint folder into Effects. Refresh the FX browser. |
| Linux x86-64 · LV2 | [Overglint 1.0.0 LV2](downloads/Overglint-1.0.0-Linux-x86_64-LV2.tar.gz) | Copy Overglint.lv2 into ~/.lv2 and rescan plugins. Includes a scalable X11 editor. |
| Linux x86-64 · VST3 | [Overglint 1.0.0 Linux VST3](downloads/Overglint-1.0.0-Linux-x86_64-VST3.tar.gz) | Copy Overglint.vst3 into ~/.vst3 and rescan plugins. Uses the host's parameter editor. |
| Windows x64 · VST3 | [Overglint 1.0.0 Windows VST3](downloads/Overglint-1.0.0-Windows-x64-VST3.zip) | Copy the entire Overglint.vst3 folder into C:\Program Files\Common Files\VST3 and rescan plugins. Uses the host's parameter editor. |
| MOD Dwarf · LV2 AArch64 | [Overglint 1.0.0 Dwarf LV2](downloads/Overglint-1.0.0-Dwarf-LV2.tar.gz) | Install the extracted Overglint.lv2 bundle using your MOD installation workflow and reload the pedalboard. Includes a MOD editor. |

[Source archive](downloads/Overglint-1.0.0-source.zip) · [SHA-256 checksums](downloads/SHA256SUMS)

## Controls

**Upper Bands** selects Presence (above 3 kHz) and Air (above 9 kHz). **All Bands** also includes Low (below 80 Hz) and Mid (nominally 80 Hz–3 kHz). The two high bands overlap. Click individual band switches to make a custom combination.

**Master Threshold** sets the operating point for all detectors. A higher threshold allows more lift at moderate levels. Each band has its own ±18 dB offset. Custom editors display the effective threshold in dBFS. The generic parameter named Detector trim maps to a master threshold of −40 dBFS minus the trim value.

**Mix** sets how much processed signal is added to the dry input. **Exciter** controls the harmonic return. At 0% Mix and unity output trim the dry signal passes unchanged. The effect can raise peaks substantially at high Exciter settings. Allow headroom on the following insert.

The four meters show the level added by each dynamics band after its enable, Mix and output gain. Each displays the higher left/right peak with a 220 ms decay. The exciter has its own return. Shift-drag for finer adjustments or double-click to reset a continuous control.

## Harmonic path

- H2 and H3 take a 4–7 kHz feed from dry Presence plus its processed return. H2 squares that feed. H3 uses a cubic stage with 2× interpolation and decimation. Each has a separate high-pass return.
- H4 takes a 2–3 kHz feed and doubles it twice. Filtering between the doublers removes DC. Envelope scaling before the final return reduces level dependence.
- A 5 kHz sine produces H2 at 10 kHz and H3 at 15 kHz. A 2.5 kHz sine puts H4 at 10 kHz. To isolate the exciter on an analyser, compare otherwise identical renders at 100% and 0% Exciter and subtract them. Complex signals also generate intermodulation products. The relative levels depend on frequency and amplitude.
- The exciter fades in from 28 to 32 kHz sample rate. The H3 return fades in from 32 to 44.1 kHz. Parameter transitions use 8 ms smoothing.

The four-band parallel architecture is informed by Ray Dolby's 1967 paper [An Audio Noise Reduction System](https://aes.org/publications/elibrary/elibrary-page/?id=1083). Overglint is an independent effect with its own detectors, gain law and harmonic stages.

## Existing sessions

Overglint preserves the LV2 URI, VST3 class IDs, parameter order and JSFX slider numbers of A-Stretch. Remove the older native bundle from the host's scan directories when replacing it. The original native output trim and Legacy H2 parameters remain available for saved automation. Exciter is a new native parameter with a default of zero. For existing JSFX sessions, back up the old files, then replace the old script and panel in place, keeping the previous script filename and folder. New installations can use the Overglint folder directly.

## Build and test

A C99 compiler, make, X11 development headers, Cairo and libX11 build the Linux LV2 editor. The Dwarf target needs an AArch64 Linux cross-compiler. A C++14 compiler, GNU make and pkg-config build the Linux VST3. The required DPF sources are vendored under dpf at upstream revision 95ca137d46fae634b70e5d6f2c62ace6de6e9323.

```sh
make
python3 tests/dsp.py
make -C desktop vst3
make WITH_X11=0 BUNDLE=build/dwarf/Overglint.lv2 CC=aarch64-linux-gnu-gcc
desktop/build-windows.sh
```

The Windows cross-build uses Zig (tested with 0.17.1) and writes a Windows x64 VST3 bundle to build/windows. The JSFX is distributed directly as source. To regenerate the faceplate, install Pycairo and Liberation Sans and run `python3 ui/art.py`. The two plugin PNGs are generated together. Run `make artwork` to also render the editor screenshot and thumbnail. To package built targets, run `python3 tools/package.py --zig-root /path/to/zig-distribution`.

## License

Overglint's original code, documentation and artwork are licensed under GPL-3.0-or-later. See [COPYING](COPYING) and [third-party notices](THIRD-PARTY-NOTICES.txt). VST is a trademark of Steinberg Media Technologies GmbH.
