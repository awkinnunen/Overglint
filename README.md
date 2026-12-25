# Overglint 1.2.1

Overglint is a stereo enhancer. **Upward Comp** lifts quiet detail, **Dyno** adds level-dependent saturation and **Exciter** brings out upper harmonics. All three mix into a dry path with no added latency. Left and right have independent detectors.

![Desktop editor with separate Upward Comp and Dyno meters and three routing options](docs/desktop.png)

## Desktop editor in 1.2.1

LV2, VST3, AU and JSFX use the MOD Dwarf layout. Each row represents one band. Upward Comp is on the left and Dyno on the right. The path between the two shows which returns can be heard. With both enabled, Pre puts Dyno first, Parallel splits the path and Post puts Dyno last. With only one enabled, a single block appears. **Bypass** in a row means both returns for that band are off. Use the host to bypass the entire plug-in.

- **All** and **Upper** set the Upward Comp bands and clear their individual overrides. Dyno has separate **All** and **None** buttons.
- Drag a threshold horizontally. The readout shows the effective threshold in dBFS. The small segmented bar below it shows the band's return level or relative colour.
- Drag a bottom knob up or down. Hold Shift for finer control, turn the mouse wheel to step through values or double-click to reset. Exciter displays 0–11 while the host stores 0–120%.
- The illustration uses example levels. At the default settings, Dyno Amount is zero and its paths disappear. The desktop update keeps the existing audio processing, automation parameters and plug-in IDs.

## Disclaimer & Safety Notice

These plug-ins are provided free of charge as personal, experimental open-source projects. Testing is limited, and compatibility, stability and correct operation cannot be guaranteed.

Unexpected behaviour may include application crashes, loss or corruption of data, sudden increases in audio levels, hearing damage, equipment damage or other unintended consequences.

Always back up important projects, start with monitoring levels turned down and test the software in a non-critical environment before use.

This software is provided “AS IS”, without warranty of any kind. Use it at your own risk. To the fullest extent permitted by applicable law, the author accepts no liability for any damage or loss arising from its use.

## Download and install

**Linux LV2 · REAPER flicker fix**

The editor now draws each frame off screen. When only the meters move, it updates just the eight meter strips. This fixes the panel flashing during playback in REAPER. Audio processing, automation and saved settings are unchanged.

Quit REAPER, replace the entire `~/.lv2/Overglint.lv2` folder with the one from the Linux LV2 archive and reopen your project.

**MOD pedalboard saving · LV2 6.2**

Overglint now reports live meter frames as a read-only property. This avoids a save error in Starless 19. The meters still update while the panel is open. The plug-in URI, audio processing, port order and saved controls are unchanged.

[Install on MOD](https://builder.mod.audio/install/4rskn19p) · [Cloud Builder recipe](https://github.com/awkinnunen/audio-plugins/blob/main/docs/mod-builder/overglint.mk)

Save your pedalboard and turn down the volume. Connect your Dwarf, Duo or Duo X over USB and select **Install** in MOD Cloud Builder.

[Overglint 1.2.1 · Linux LV2 editor fix and downloads](https://github.com/awkinnunen/Overglint/releases/tag/v1.2.1-ui.3) · [SHA-256 checksums](https://github.com/awkinnunen/Overglint/releases/download/v1.2.1-ui.3/SHA256SUMS)

Close your host, replace the entire existing bundle for each format you use and rescan plug-ins. Keep just one copy per format. In REAPER, choose **Options → Show REAPER resource path** to locate the Effects directory.

| Platform | Package | Where to install |
| --- | --- | --- |
| REAPER | [JSFX](https://github.com/awkinnunen/Overglint/releases/download/v1.2.1-ui.3/Overglint-1.2.1-JSFX.zip) | Copy the extracted `Overglint` folder into `Effects/`. Keep the script and `panel.png` together. Refresh the FX browser. |
| Linux x86-64 | [LV2](https://github.com/awkinnunen/Overglint/releases/download/v1.2.1-ui.3/Overglint-1.2.1-Linux-x86_64-LV2.tar.gz) | Copy `Overglint.lv2` into `~/.lv2/`. Includes a scalable X11 editor. |
| Linux x86-64 | [VST3](https://github.com/awkinnunen/Overglint/releases/download/v1.2.1-ui.3/Overglint-1.2.1-Linux-x86_64-VST3.zip) | Copy `Overglint.vst3` into `~/.vst3/`. |
| Windows x64 | [VST3](https://github.com/awkinnunen/Overglint/releases/download/v1.2.1-ui.3/Overglint-1.2.1-Windows-x64-VST3.zip) | Copy `Overglint.vst3` into `C:\Program Files\Common Files\VST3\`. |
| macOS 11+ universal · previous build | [VST3](https://github.com/awkinnunen/Overglint/releases/download/v1.2.1-ui.2/Overglint-1.2.1-macOS-VST3.zip) | Copy `Overglint.vst3` into `~/Library/Audio/Plug-Ins/VST3/`. |
| macOS 11+ universal · previous build | [Audio Unit (AUv2)](https://github.com/awkinnunen/Overglint/releases/download/v1.2.1-ui.2/Overglint-1.2.1-macOS-AU.zip) | Copy `Overglint.component` into `~/Library/Audio/Plug-Ins/Components/`. |
| MOD Dwarf AArch64 | [LV2](https://github.com/awkinnunen/Overglint/releases/download/v1.2.1-ui.3/Overglint-1.2.1-Dwarf-LV2.tar.gz) | Back up your boards, switch to a board without Overglint and install the intact archive via MOD SDK. Reload the board. |

[Full source with DPF and Pugl](https://github.com/awkinnunen/Overglint/releases/download/v1.2.1-ui.3/Overglint-1.2.1-source.zip) · [LV2 source](https://github.com/awkinnunen/Overglint/releases/download/v1.2.1-ui.3/Overglint-1.2.1-LV2-source.zip) · [MOD Plugin Builder recipe](mod-plugin-builder/)

### Updating older sessions

The plug-in IDs and existing parameter order stay the same. The Dwarf version uses LV2 6.2 with two optional meter ports appended to the existing layout. The panel only requests display updates while visible. Linux LV2 keeps version 4.0 and the original scalar meters. Dyno defaults to 0% Amount. Since 1.2.0, Exciter goes to 120% in the host, displayed as 11 in the custom editor. Check older presets and automation lanes that store normalized Exciter values. For example, an old 100% setting at the top of a normalized lane can recall at 120%. Leave headroom and use Output to match levels.

The VST3 and AU editors require OpenGL. The native plug-ins retain Legacy H2 in the host parameter view for compatibility.

**macOS** · Both plug-ins are universal binaries targeting macOS 11 or later on Apple silicon and Intel. Quit your audio host, unzip the package and copy the complete bundle to the folder listed above. In Finder, press Shift-Command-G to open the folder. Reopen your host and rescan plug-ins.

The bundles are ad hoc signed and have no Apple notarization. If macOS blocks a plug-in, verify the download and follow [Apple’s guidance for opening downloaded software](https://support.apple.com/en-us/102445) before rescanning. In Logic Pro, use **Settings → Plug-In Manager → Overglint → Reset & Rescan Selection** and insert the plug-in on a stereo channel. If loading fails, run `auval -v aufx Astr Plgr` in Terminal and report the output, macOS version, processor and Logic version.

## Getting started

1. Start with **Upper Bands**, Master Threshold at −40 dBFS, Mix at 50% and Exciter and Dyno Amount at zero. Raise Mix to hear the lift. **All Bands** also brings in Low and Mid.
2. Select **Parallel**, turn on only Mid in the Dyno row and bring Amount up to 20%. Start at −24 dBFS. Lower the Dyno threshold to colour quieter notes or raise it if Mid dominates.
3. Switch between **Pre**, **Parallel** and **Post**. Listen to the attack and the decay. Add Exciter gradually, then match the bypassed level with Output. To hear the dry input alone, set Mix and Amount to zero and Output to 0 dB.

| Routing | What Dyno receives | Interaction with Upward Comp |
| --- | --- | --- |
| Pre | The original band | The shaped band feeds the detector and gain stage. |
| Parallel | The original band | Each section processes the band independently. |
| Post | The band plus its mixed upward return | Raising Mix can drive Dyno harder. |

**Upward Comp** has a master threshold and four ±18 dB offsets. A higher threshold allows more lift at moderate levels. The host's Detector trim maps to −40 dBFS minus the trim. **Mix** controls the Upward Comp and Exciter returns. The four upper meters show added level in dBFS after Mix and Output.

**Dyno** has independent band switches, a master threshold and four offsets. **Amount** controls its return even when Mix is zero. Its meters show the level of the nonlinear return relative to each band in dB. A high reading can represent a very quiet band. See the [Dyno guide](docs/dyno.md) for calibrated thresholds, meter behaviour and CPU measurements.

**Exciter** adds H2, H3 and H4. The panel reads 10 at 110% and 11 at 120%. The last division adds another 10% to the Exciter return. Strong settings can push the output above full scale.

![MOD Dwarf editor with four bands, eight meters and Dyno routing](modgui/screenshot.png)

## How input level affects fundamental gain

Overglint gives quieter high frequencies more lift. At 16 kHz, the fundamental rose by **5.25 dB** with a −24 dBFS input and **1.63 dB** with a −12 dBFS input. At 1.5 kHz, the quieter tone dipped by 2.52 dB and the louder one by 1.12 dB.

The top graph tracks the level change at the original sine frequency. The smaller graphs show the second, third and fourth harmonics added by the exciter. Both input levels use the same settings.

![Fundamental gain across 20 Hz to 20 kHz. The quieter input shows a deeper dip around 1.5 kHz and more high-frequency lift.](docs/overglint-fundamental-gain.png)

[Full-size chart](docs/overglint-fundamental-gain.png) · [Measurement data (CSV)](docs/overglint-fundamental-gain.csv)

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

Use CMake 3.20 or newer, a C++14 compiler and Python 3. The graphical tests also use Pillow. Linux also needs pkg-config, X11 and OpenGL development headers. Windows uses Visual Studio with the x64 C++ tools. A Git checkout fetches DPF revision `95ca137d46fae634b70e5d6f2c62ace6de6e9323` and its pinned Pugl submodule on first configure. The source ZIP includes these dependencies for offline builds.

On Linux or Windows run the following from the project root.

```sh
cmake -S desktop -B build/native -DCMAKE_BUILD_TYPE=Release
cmake --build build/native --config Release --parallel 3
python tools/desktop.py
```

On macOS use Xcode command line tools. Run `desktop/build-macos.sh` and then `python3 tools/desktop.py`. This builds universal bundles, installs the final property lists and applies ad hoc signatures.

The packager writes ZIPs and checksums to `build/packages`. Each binary ZIP includes its own corresponding source. The [desktop workflow](.github/workflows/desktop.yml) tests the archived bundles on isolated runners and checks the final downloads again before publication. It checks dry pass-through, channel isolation, all three Dyno routes and H2–H4 with Pedalboard at 44.1, 48 and 96 kHz. It opens each editor and checks the rendered panel. Both Mac architectures use the same archives and run Apple's AU validator. These automated tests do not cover Logic Pro, REAPER or a web browser’s first-download security prompts.

### LV2 and JSFX

The Linux LV2 editor uses C99, make, X11 and Cairo. The Dwarf target needs an AArch64 Linux cross-compiler. Use the JSFX source directly in REAPER.

```sh
make
python3 tests/dsp.py
make WITH_X11=0 BUNDLE=build/dwarf/Overglint.lv2 CC=aarch64-linux-gnu-gcc
```

To test meter updates, window exposure and resizing on a virtual X display, install Xvfb and xauth and run these commands after `make`.

```sh
cc -std=c99 -O2 -Iinclude tests/lv2_redraw.c -l:libX11.so.6 -l:libcairo.so.2 -lm -o build/redraw
xvfb-run -a -s '-screen 0 1440x1000x24' build/redraw build/linux/Overglint.lv2
```

The Dwarf release uses Zig 0.17.1 with the Cortex-A35 target. To build both LV2 packages from a clean checkout and compare the Linux plug-in with the 1.0.0 reference, run the following on Linux x86-64.

```sh
make CC="zig cc -target x86_64-linux-gnu.2.17" \
  CFLAGS="-O3 -Wall -Wextra -fno-math-errno -ffp-contract=on -fvisibility=hidden -s" \
  build/linux/Overglint.lv2/overglint.so
make
make WITH_X11=0 BUNDLE=build/dwarf/Overglint.lv2 \
  CC="zig cc -target aarch64-linux-gnu.2.17 -mcpu=cortex_a35" \
  CFLAGS="-O3 -Wall -Wextra -fno-math-errno -ffp-contract=on -fvisibility=hidden -s"
python3 tools/package.py --lv2 --jsfx
mkdir -p build/reference
tar -xzf downloads/Overglint-1.0.0-Linux-x86_64-LV2.tar.gz -C build/reference Overglint.lv2
cc -std=c99 -O2 -Iinclude tests/lv2_compare.c -ldl -lm -o build/compare
build/compare build/reference/Overglint.lv2/overglint.so build/linux/Overglint.lv2/overglint.so bench
```

The repository includes both copies of the desktop sprite sheet. To regenerate them, install Pycairo, Fira Sans and Fira Mono and run `python3 ui/art.py`. Run `make artwork` on Linux to also render the desktop screenshot. The Dwarf editor uses its own HTML, CSS and JavaScript.

## License

Overglint's original code, documentation and artwork are licensed under GPL-3.0-or-later. See [COPYING](COPYING) and [third-party notices](THIRD-PARTY-NOTICES.txt). VST is a trademark of Steinberg Media Technologies GmbH.
