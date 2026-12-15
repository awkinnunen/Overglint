#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
set -euo pipefail
[[ $(uname -s) == Darwin && ${RUNNER_ENVIRONMENT:-} == github-hosted ]] || exit 1
installed="$1"
codesign --verify --strict --all-architectures "$installed"
plutil -p "$installed/Contents/Info.plist"
sudo -n /usr/bin/touch "$(dirname "$installed")"
/usr/bin/killall -9 -u "$(id -un)" AudioComponentRegistrar || true
sleep 3
for attempt in {1..10}; do
    auval -a > "$RUNNER_TEMP/units.txt"
    if grep -E 'aufx[[:space:]]+Astr[[:space:]]+Plgr' "$RUNNER_TEMP/units.txt"; then break; fi
    sleep 2
done
auval -v aufx Astr Plgr
