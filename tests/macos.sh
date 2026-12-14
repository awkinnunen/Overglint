#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
# Exercise the packaged files in a clean GitHub-hosted Mac user account.
set -euo pipefail
cd "$(dirname "$0")/.."
[[ $(uname -s) == Darwin && ${RUNNER_ENVIRONMENT:-} == github-hosted ]] || exit 1
test "$(uname -m)" = "$1"
test "$(python3 -c 'import platform; print(platform.machine())')" = "$1"
prefix=Overglint-1.0.0
(cd downloads && shasum -a 256 -c SHA256SUMS)
work=$(mktemp -d)
components="/Library/Audio/Plug-Ins/Components"
installed="$components/Overglint.component"
au="$work/AU/Overglint.component"
[[ ! -e "$installed" ]] || { echo "Refusing to overwrite an installed Audio Unit" >&2; exit 1; }

for format in VST3 AU; do
    ditto -x -k "downloads/$prefix-macOS-$format.zip" "$work/$format"
    cmp "$work/$format/corresponding-source.zip" "downloads/$prefix-source.zip"
    cmp "$work/$format/COPYING" COPYING
    cmp "$work/$format/THIRD-PARTY-NOTICES.txt" THIRD-PARTY-NOTICES.txt
done
vst="$work/VST3/Overglint.vst3"
for bundle in "$au" "$vst"; do
    codesign --verify --strict --all-architectures --verbose "$bundle"
    binary="$bundle/Contents/MacOS/Overglint"
    test -x "$binary"
    lipo "$binary" -verify_arch arm64 x86_64
    otool -L "$binary"
done
xcrun clang -O2 -std=c99 -Iinclude -dynamiclib overglint.c -o "$work/dsp.dylib"
python3 tests/dsp.py "$work/dsp.dylib"
python3 tests/host.py "$vst"

# Install only in this clean hosted VM, after checking the extracted bundle.
sudo -n /usr/bin/ditto "$au" "$installed"
codesign --verify --strict --all-architectures "$installed"
plutil -p "$installed/Contents/Info.plist"
sudo -n /usr/bin/touch "$components"
/usr/bin/killall -9 -u "$(id -un)" AudioComponentRegistrar || true
sleep 3
for attempt in {1..10}; do
    auval -a > "$work/units.txt"
    if grep -E 'aufx[[:space:]]+Astr[[:space:]]+Plgr' "$work/units.txt"; then break; fi
    sleep 2
done
if ! auval -v aufx Astr Plgr; then
    cat "$work/units.txt"
    /usr/bin/log show --last 1m --style compact --predicate 'process == "AudioComponentRegistrar" AND eventMessage CONTAINS[c] "Overglint"' || true
    exit 1
fi
python3 tests/host.py "$installed"
