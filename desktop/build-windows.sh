#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
# Run from Git Bash on Windows with the Visual Studio C++ toolchain installed.
set -euo pipefail
cd "$(dirname "$0")/.."
cmake -S desktop -B build/native -A x64
cmake --build build/native --config Release --parallel 3
