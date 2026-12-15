#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
set -euo pipefail
cd "$(dirname "$0")/.."
[[ $(uname -s) == Darwin ]] || { echo "Build on macOS with Xcode tools." >&2; exit 1; }
cmake -S desktop -B build/native -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_OSX_DEPLOYMENT_TARGET=11.0 '-DCMAKE_OSX_ARCHITECTURES=arm64;x86_64' "$@"
cmake --build build/native --config Release --parallel 3
sign_bundle() {
    local bundle="build/native/bin/Overglint.$2"
    cp "desktop/$1.plist" "$bundle/Contents/Info.plist"
    plutil -lint "$bundle/Contents/Info.plist"
    codesign --force --sign - --timestamp=none "$bundle"
    codesign --verify --strict --all-architectures "$bundle"
    lipo "$bundle/Contents/MacOS/Overglint" -verify_arch arm64 x86_64
}
sign_bundle VST3 vst3
sign_bundle AU component
