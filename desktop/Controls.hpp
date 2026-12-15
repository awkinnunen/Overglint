/* SPDX-License-Identifier: GPL-3.0-or-later */
#pragma once
namespace Overglint {
// Control parameters follow the original DSP port order, starting at port 4.
struct Control { const char *symbol, *name, *unit; float low, high, initial; };
constexpr Control controls[] = {
    {"mode", "Mode", "", 0, 1, 1},
    {"drive", "Detector trim", "dB", -18, 18, 0},
    {"mix", "Mix", "%", 0, 100, 100},
    {"output", "Output", "dB", -24, 12, 0},
    {"added_low", "Added low", "dB", -72, 0, -72},
    {"added_mid", "Added mid", "dB", -72, 0, -72},
    {"added_presence", "Added presence", "dB", -72, 0, -72},
    {"added_air", "Added air", "dB", -72, 0, -72},
    {"threshold_low", "Low threshold offset", "dB", -18, 18, 0},
    {"threshold_mid", "Mid threshold offset", "dB", -18, 18, 0},
    {"threshold_presence", "Presence threshold offset", "dB", -18, 18, 0},
    {"threshold_air", "Air threshold offset", "dB", -18, 18, 0},
    {"enable_low", "Low enable", "", -1, 1, -1},
    {"enable_mid", "Mid enable", "", -1, 1, -1},
    {"enable_presence", "Presence enable", "", -1, 1, -1},
    {"enable_air", "Air enable", "", -1, 1, -1},
    {"h2_amount", "Legacy H2", "%", 0, 100, 0},
    {"exciter", "Exciter", "%", 0, 100, 0},
};
constexpr unsigned count = sizeof(controls) / sizeof(*controls);

}
