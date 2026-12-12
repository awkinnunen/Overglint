#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
set -eu
root=$(cd "$(dirname "$0")/.." && pwd)
dpf=${DPF_PATH:-"$root/dpf"}
out=${1:-"$root/build/windows"}
compiler=${ZIG:-zig}
bundle="$out/Overglint.vst3/Contents/x86_64-win"
mkdir -p "$out/obj" "$bundle"
flags=(-target x86_64-windows-gnu -O2 -g0 -DNDEBUG "-ffile-prefix-map=$root=." "-I$root/desktop" "-I$root/include" "-I$dpf/distrho")
"$compiler" cc "${flags[@]}" -c "$root/desktop/core.c" -o "$out/obj/core.o"
"$compiler" c++ "${flags[@]}" -std=c++14 -c "$root/desktop/OverglintPlugin.cpp" -o "$out/obj/plugin.o"
"$compiler" c++ "${flags[@]}" -std=c++14 -DDISTRHO_PLUGIN_TARGET_VST3 -c "$dpf/distrho/DistrhoPluginMain.cpp" -o "$out/obj/VST3.o"
"$compiler" c++ -target x86_64-windows-gnu -O2 -s -shared "$out/obj/core.o" "$out/obj/plugin.o" "$out/obj/VST3.o" "$dpf/utils/symbols/vst3.def" -o "$bundle/Overglint.vst3"
