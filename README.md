# Overglint

Overglint is a stereo audio enhancer for bringing out breath, consonants and upper harmonics. Four parallel dynamics bands lift quiet detail. A separate Exciter control blends three harmonics into the return.

![Overglint editor with master threshold, mix, exciter and four band meters](modgui/screenshot.png)

## Download and install

| Format | Package | Installation |
| --- | --- | --- |
| REAPER JSFX · Linux and Windows | [Overglint 1.0.0 JSFX](downloads/Overglint-1.0.0-JSFX.zip) | In REAPER, open **Options → Show REAPER resource path**. Copy the extracted Overglint folder into Effects. Refresh the FX browser. |
| Linux x86-64 · LV2 | [Overglint 1.0.0 LV2](downloads/Overglint-1.0.0-Linux-x86_64-LV2.tar.gz) | Copy Overglint.lv2 into ~/.lv2 and rescan plugins. Includes a scalable X11 editor. |
| Linux x86-64 · VST3 | [Overglint 1.1.0 Linux VST3](downloads/Overglint-1.1.0-Linux-x86_64-VST3.zip) | Copy the entire `Overglint.vst3` folder into `~/.vst3/`. |
| Windows x64 · VST3 | [Overglint 1.1.0 Windows VST3](downloads/Overglint-1.1.0-Windows-x64-VST3.zip) | Copy the entire `Overglint.vst3` folder into `C:\Program Files\Common Files\VST3\`. |
| macOS · VST3 | [Overglint 1.1.0 Mac VST3](downloads/Overglint-1.1.0-macOS-VST3.zip) | Copy `Overglint.vst3` into `~/Library/Audio/Plug-Ins/VST3/`. |
| macOS · Audio Unit (AUv2) | [Overglint 1.1.0 Mac AU](downloads/Overglint-1.1.0-macOS-AU.zip) | Copy `Overglint.component` into `/Library/Audio/Plug-Ins/Components/` for all users. Requires administrator access. |
| MOD Dwarf · LV2 AArch64 | [Overglint 1.0.0 Dwarf LV2](downloads/Overglint-1.0.0-Dwarf-LV2.tar.gz) | Install the extracted Overglint.lv2 bundle using your MOD installation workflow and reload the pedalboard. Includes a MOD editor. |

[Desktop 1.1.0 source](downloads/Overglint-1.1.0-source.zip) · [1.0.0 source](downloads/Overglint-1.0.0-source.zip) · [SHA-256 checksums](downloads/SHA256SUMS)

**Desktop 1.1.0** adds the Overglint editor to VST3 and AU. The plug-ins share the existing DSP and parameter IDs. Close the host before replacing an older bundle. Install just one copy per format, then rescan. The editor uses OpenGL and includes the panel and readouts inside the plug-in. Choose the editor view in your host to see it. Use the host’s generic parameter view for Output and Legacy H2.

**macOS** · Both plug-ins are universal binaries targeting macOS 11 or later on Apple silicon and Intel. Quit your audio host, unzip the package and copy the complete bundle to the folder listed above. In Finder, press Shift-Command-G to open the folder. Reopen your host and rescan plug-ins.

The bundles are ad hoc signed and have no Apple notarization. If macOS blocks a plug-in, verify the download and follow [Apple’s guidance for opening downloaded software](https://support.apple.com/en-us/102445) before rescanning. In Logic Pro, use **Settings → Plug-In Manager → Overglint → Reset & Rescan Selection** and insert the plug-in on a stereo channel. If loading fails, run `auval -v aufx Astr Plgr` in Terminal and report the output, macOS version, processor and Logic version.

## Controls

**Upper Bands** selects Presence (above 3 kHz) and Air (above 9 kHz). **All Bands** also includes Low (below 80 Hz) and Mid (nominally 80 Hz–3 kHz). The two high bands overlap. Click individual band switches to make a custom combination.

**Master Threshold** sets the operating point for all detectors. A higher threshold allows more lift at moderate levels. Each band has its own ±18 dB offset. Custom editors display the effective threshold in dBFS. The generic parameter named Detector trim maps to a master threshold of −40 dBFS minus the trim value.

**Mix** sets how much processed signal is added to the dry input. **Exciter** controls the harmonic return. At 0% Mix and unity output trim the dry signal passes unchanged. The effect can raise peaks substantially at high Exciter settings. Allow headroom on the following insert.

The four meters show the level added by each dynamics band after its enable, Mix and output gain. Each displays the higher left/right peak with a 220 ms decay. The exciter has its own return. Shift-drag for finer adjustments or double-click to reset a continuous control.

## How input level affects fundamental gain

Overglint gives quieter high frequencies more lift. At 16 kHz, the fundamental rose by **5.25 dB** with a −24 dBFS input and **1.63 dB** with a −12 dBFS input. At 1.5 kHz, the quieter tone dipped by 2.52 dB and the louder one by 1.12 dB.

The top graph tracks the level change at the original sine frequency. The smaller graphs show the second, third and fourth harmonics added by the exciter. Both input levels use the same settings.

![Fundamental gain across 20 Hz to 20 kHz. The quieter input shows a deeper dip around 1.5 kHz and more high-frequency lift.](docs/overglint-fundamental-gain.svg)

[Full-size chart](docs/overglint-fundamental-gain.svg) · [Measurement data (CSV)](docs/overglint-fundamental-gain.csv)

<details>
<summary>Measurement method</summary>

We tested the Overglint 1.1.0 Linux VST3 at 48 kHz in Upper Bands mode with Master Threshold at −40 dBFS, Mix at 100% and Exciter at 50%. The stepped sweep covered 620 frequencies from 20 Hz to 20 kHz at two peak input levels. Each tone ran for one second before the 200 ms analysis window.

Fundamental gain is the ratio in dB of the output to the input at the test frequency. To isolate the exciter, we subtracted a matching render with Exciter at 0% and measured each harmonic relative to the input tone. The CSV leaves harmonic fields blank above 20 kHz or below −120 dB relative to the input. The peak table reports the highest output sample across all frequencies, first within the analysis window and then over the entire tone including its onset.

</details>

## Harmonic path

- H2 and H3 take a 4–7 kHz feed from dry Presence plus its processed return. H2 squares that feed. H3 uses a cubic stage with 2× interpolation and decimation. Each has a separate high-pass return.
- H4 takes a 2–3 kHz feed and doubles it twice. Filtering between the doublers removes DC. Envelope scaling before the final return reduces level dependence.
- A 5 kHz sine produces H2 at 10 kHz and H3 at 15 kHz. A 2.5 kHz sine puts H4 at 10 kHz. To isolate the exciter on an analyser, compare otherwise identical renders at 100% and 0% Exciter and subtract them. Complex signals also generate intermodulation products. The relative levels depend on frequency and amplitude.
- The exciter fades in from 28 to 32 kHz sample rate. The H3 return fades in from 32 to 44.1 kHz. Parameter transitions use 8 ms smoothing.

The four-band parallel architecture is informed by Ray Dolby's 1967 paper [An Audio Noise Reduction System](https://aes.org/publications/elibrary/elibrary-page/?id=1083). Overglint is an independent effect with its own detectors, gain law and harmonic stages.

## Build and test

### Desktop plug-ins

Use CMake 3.20 or newer, a C++14 compiler, Python 3 and Pillow. Linux also needs pkg-config, X11 and OpenGL development headers. Windows uses Visual Studio with the x64 C++ tools. A Git checkout fetches DPF revision `95ca137d46fae634b70e5d6f2c62ace6de6e9323` and its pinned Pugl submodule on first configure. The source ZIP includes these dependencies for offline builds.

On Linux or Windows run the following from the project root.

```sh
python -m pip install pillow
cmake -S desktop -B build/native -DCMAKE_BUILD_TYPE=Release
cmake --build build/native --config Release --parallel 3
python tools/desktop.py
```

On macOS use Xcode command line tools. Install Pillow, run `desktop/build-macos.sh` and then `python3 tools/desktop.py`. This builds universal bundles, installs the final property lists and applies ad hoc signatures.

The packager writes ZIPs and checksums to `build/packages`. Each binary ZIP includes its own corresponding source. The [desktop workflow](.github/workflows/desktop.yml) extracts and installs the packages on isolated runners. It checks dry pass-through, channel isolation and H2–H4 with Pedalboard at 44.1, 48 and 96 kHz. It opens each editor and checks the rendered panel. Both Mac architectures use the same archives and run Apple's AU validator. These automated tests do not cover Logic Pro, REAPER or a web browser’s first-download security prompts.

### LV2 and JSFX

The Linux LV2 editor uses C99, make, X11 and Cairo. The Dwarf target needs an AArch64 Linux cross-compiler. Use the JSFX source directly in REAPER.

```sh
make
python3 tests/dsp.py
make WITH_X11=0 BUNDLE=build/dwarf/Overglint.lv2 CC=aarch64-linux-gnu-gcc
```

To regenerate the faceplate, install Pycairo and Liberation Sans and run `python3 ui/art.py`. Run `make artwork` to also render the editor screenshot and thumbnail.

## License

Overglint's original code, documentation and artwork are licensed under GPL-3.0-or-later. See [COPYING](COPYING) and [third-party notices](THIRD-PARTY-NOTICES.txt). VST is a trademark of Steinberg Media Technologies GmbH.
