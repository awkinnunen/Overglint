/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "DistrhoPlugin.hpp"
#include "lv2.h"
#include <algorithm>

START_NAMESPACE_DISTRHO
namespace {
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

class OverglintPlugin final : public Plugin {
    const LV2_Descriptor* dsp = lv2_descriptor(0);
    LV2_Handle instance = nullptr;
    float values[count] = {};

    void prepare(double rate) {
        if (instance) dsp->cleanup(instance);
        instance = dsp->instantiate(dsp, rate, "", nullptr);
        if (instance)
            for (unsigned i = 0; i < count; ++i)
                dsp->connect_port(instance, 4 + i, &values[i]);
    }
public:
    OverglintPlugin() : Plugin(count, 0, 0) {
        for (unsigned i = 0; i < count; ++i) values[i] = controls[i].initial;
        prepare(getSampleRate());
    }
    ~OverglintPlugin() override { if (instance) dsp->cleanup(instance); }
    const char* getLabel() const override { return "Overglint"; }
    const char* getMaker() const override { return DISTRHO_PLUGIN_BRAND; }
    const char* getLicense() const override { return "GPL-3.0-or-later"; }
    uint32_t getVersion() const override { return d_version(1, 0, 0); }

    void initAudioPort(bool input, uint32_t i, AudioPort& p) override {
        Plugin::initAudioPort(input, i, p);
        p.groupId = kPortGroupStereo;
    }
    void initParameter(uint32_t i, Parameter& p) override {
        const Control& c = controls[i];
        p.name = c.name; p.symbol = c.symbol; p.unit = c.unit;
        p.ranges.min = c.low; p.ranges.max = c.high; p.ranges.def = c.initial;
        p.hints = (i >= 4 && i < 8) ? kParameterIsOutput : kParameterIsAutomatable;
        if (i == 0 || (i >= 12 && i < 16)) {
            static const char* modes[] = {"All Bands", "Upper Bands"};
            static const char* states[] = {"Follow mode", "Off", "On"};
            p.hints |= kParameterIsInteger;
            p.enumValues.count = i == 0 ? 2 : 3;
            p.enumValues.restrictedMode = true;
            auto* choices = new ParameterEnumerationValue[p.enumValues.count];
            for (unsigned j = 0; j < p.enumValues.count; ++j) {
                choices[j].value = c.low + j;
                choices[j].label = i == 0 ? modes[j] : states[j];
            }
            p.enumValues.values = choices;
        }
    }
    float getParameterValue(uint32_t i) const override { return values[i]; }
    void setParameterValue(uint32_t i, float v) override {
        if (i < 4 || (i >= 8 && i < count)) values[i] = v;
    }
    void sampleRateChanged(double rate) override { prepare(rate); }
    void activate() override { if (instance) dsp->activate(instance); }
    void run(const float** inputs, float** outputs, uint32_t frames) override {
        if (!instance) {
            for (unsigned ch = 0; ch < 2; ++ch) std::copy_n(inputs[ch], frames, outputs[ch]);
            return;
        }
        for (unsigned ch = 0; ch < 2; ++ch) {
            dsp->connect_port(instance, ch, const_cast<float*>(inputs[ch]));
            dsp->connect_port(instance, 2 + ch, outputs[ch]);
        }
        dsp->run(instance, frames);
    }
};
}
Plugin* createPlugin() { return new OverglintPlugin(); }
END_NAMESPACE_DISTRHO
