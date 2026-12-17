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
    {"exciter", "Exciter", "%", 0, 120, 0},
    {"dyno_amount", "Dyno amount", "%", 0, 100, 0},
    {"dyno_master", "Dyno master threshold", "dB", -60, 0, -24},
    {"dyno_route", "Dyno routing", "", 0, 2, 1},
    {"dyno_low", "Dyno Low threshold offset", "dB", -24, 24, 0},
    {"dyno_mid", "Dyno Mid threshold offset", "dB", -24, 36, 0},
    {"dyno_presence", "Dyno Presence threshold offset", "dB", -24, 24, 0},
    {"dyno_air", "Dyno Air threshold offset", "dB", -24, 24, 0},
    {"dyno_on_low", "Dyno Low enable", "", 0, 1, 1},
    {"dyno_on_mid", "Dyno Mid enable", "", 0, 1, 1},
    {"dyno_on_presence", "Dyno Presence enable", "", 0, 1, 1},
    {"dyno_on_air", "Dyno Air enable", "", 0, 1, 1},
    {"dyno_delta_low", "Dyno relative colour low", "dB", -72, 0, -72},
    {"dyno_delta_mid", "Dyno relative colour mid", "dB", -72, 0, -72},
    {"dyno_delta_presence", "Dyno relative colour presence", "dB", -72, 0, -72},
    {"dyno_delta_air", "Dyno relative colour air", "dB", -72, 0, -72},
};
constexpr bool isMeter(unsigned index) {
    return (index >= 4 && index < 8) || (index >= 29 && index < 33);
}
constexpr unsigned count = sizeof(controls) / sizeof(*controls);

}
