# SPDX-License-Identifier: GPL-3.0-or-later
.PHONY: vst3
vst3:
	cmake -S . -B ../build/native -DCMAKE_BUILD_TYPE=Release
	cmake --build ../build/native --config Release --target Overglint-vst3 --parallel 3
