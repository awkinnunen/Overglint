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
| macOS · VST3 | [Overglint 1.0.0 Mac VST3](downloads/Overglint-1.0.0-macOS-VST3.zip) | Copy `Overglint.vst3` into `~/Library/Audio/Plug-Ins/VST3/`. |
| macOS · Audio Unit (AUv2) | [Overglint 1.0.0 Mac AU](downloads/Overglint-1.0.0-macOS-AU.zip) | Copy `Overglint.component` into `/Library/Audio/Plug-Ins/Components/` for all users. Requires administrator access. |
| MOD Dwarf · LV2 AArch64 | [Overglint 1.0.0 Dwarf LV2](downloads/Overglint-1.0.0-Dwarf-LV2.tar.gz) | Install the extracted Overglint.lv2 bundle using your MOD installation workflow and reload the pedalboard. Includes a MOD editor. |

[Source archive](downloads/Overglint-1.0.0-source.zip) · [SHA-256 checksums](downloads/SHA256SUMS)

**macOS** · Both plug-ins are universal binaries targeting macOS 11 or later on Apple silicon and Intel. They use the host's parameter editor. Quit your audio host, unzip the package and copy the complete bundle to the folder listed above. In Finder, press Shift-Command-G to open the folder. Reopen your host and rescan plug-ins.

The bundles are ad hoc signed and have no Apple notarization. If macOS blocks a plug-in, verify the download and follow [Apple’s guidance for opening downloaded software](https://support.apple.com/en-us/102445) before rescanning.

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

### macOS build and validation

On a Mac with Xcode command line tools and Python 3, run `desktop/build-macos.sh` and then `python3 tools/package.py --macos`. The build produces universal bundles in `build/macos`. The packager writes separate VST3 and AU archives to `downloads` and includes the corresponding source in each.

The [macOS workflow](.github/workflows/macos.yml) extracts the same archives on Apple silicon and Intel runners, verifies the signatures and architectures, runs Apple's `auval`, checks the DSP and renders both plug-ins in Pedalboard. To publish from Actions, run the workflow on `main` with the publish option enabled. A push to a monitored path on `main` with `[publish macOS]` in the commit message also requests publication. Both test jobs must pass.

## License

Overglint's original code, documentation and artwork are licensed under GPL-3.0-or-later. See [COPYING](COPYING) and [third-party notices](THIRD-PARTY-NOTICES.txt). VST is a trademark of Steinberg Media Technologies GmbH.
