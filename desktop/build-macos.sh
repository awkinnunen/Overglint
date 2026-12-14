#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
set -euo pipefail
cd "$(dirname "$0")/.."
[[ $(uname -s) == Darwin ]] || { echo "Build on macOS with Xcode tools." >&2; exit 1; }

out=build/macos
mkdir -p "$out/obj"
archs=(-arch arm64 -arch x86_64 -mmacosx-version-min=11.0)
flags=("${archs[@]}" -O2 -DNDEBUG -fvisibility=hidden -Idesktop -Iinclude -Idpf/distrho)
xcrun clang "${flags[@]}" -std=c99 -c desktop/core.c -o "$out/obj/core.o"
xcrun clang++ "${flags[@]}" -std=c++14 -c desktop/OverglintPlugin.cpp -o "$out/obj/plugin.o"

build_bundle() {
    local format="$1" suffix="$2" symbols="$3"
    shift 3
    local bundle="$out/Overglint.$suffix"
    mkdir -p "$bundle/Contents/MacOS"
    xcrun clang++ "${flags[@]}" -std=c++14 "-DDISTRHO_PLUGIN_TARGET_$format" \
        -bundle dpf/distrho/DistrhoPluginMain.cpp "$out/obj/core.o" "$out/obj/plugin.o" \
        "-Wl,-exported_symbols_list,dpf/utils/symbols/$symbols.exp" \
        -Wl,-dead_strip -framework CoreFoundation "$@" -o "$bundle/Contents/MacOS/Overglint"
    cp "desktop/$format.plist" "$bundle/Contents/Info.plist"
    printf 'BNDL????' > "$bundle/Contents/PkgInfo"
    plutil -lint "$bundle/Contents/Info.plist"
    codesign --force --sign - --timestamp=none "$bundle"
    codesign --verify --strict --all-architectures "$bundle"
    lipo "$bundle/Contents/MacOS/Overglint" -verify_arch arm64 x86_64
}

build_bundle VST3 vst3 vst3
build_bundle AU component au -framework AudioToolbox -framework AudioUnit
