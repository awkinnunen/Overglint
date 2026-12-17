/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "DistrhoPlugin.hpp"
#include "lv2.h"
#include <algorithm>
#include <atomic>
#include "Controls.hpp"

START_NAMESPACE_DISTRHO
namespace {
using namespace Overglint;
class OverglintPlugin final : public Plugin {
    const LV2_Descriptor* dsp = lv2_descriptor(0);
    LV2_Handle instance = nullptr;
    float values[count] = {};
    std::atomic<float> meters[8];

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
        for (auto& level : meters) level.store(-72.f, std::memory_order_relaxed);
        prepare(getSampleRate());
    }
    ~OverglintPlugin() override { if (instance) dsp->cleanup(instance); }
    const char* getLabel() const override { return "Overglint"; }
    const char* getMaker() const override { return DISTRHO_PLUGIN_BRAND; }
    const char* getLicense() const override { return "GPL-3.0-or-later"; }
    uint32_t getVersion() const override { return d_version(1, 2, 0); }

    void initAudioPort(bool input, uint32_t i, AudioPort& p) override {
        Plugin::initAudioPort(input, i, p);
        p.groupId = kPortGroupStereo;
    }
    void initParameter(uint32_t i, Parameter& p) override {
        const Control& c = controls[i];
        p.name = c.name; p.symbol = c.symbol; p.unit = c.unit;
        p.ranges.min = c.low; p.ranges.max = c.high; p.ranges.def = c.initial;
        p.hints = isMeter(i) ? kParameterIsOutput : kParameterIsAutomatable;
        if (i >= 25 && i < 29) p.hints |= kParameterIsBoolean | kParameterIsInteger;
        if (i == 20 || i == 0 || (i >= 12 && i < 16)) {
            static const char* routes[] = {"Pre", "Parallel", "Post"};
            static const char* modes[] = {"All Bands", "Upper Bands"};
            static const char* states[] = {"Follow mode", "Off", "On"};
            p.hints |= kParameterIsInteger;
            p.enumValues.count = i == 0 ? 2 : 3;
            p.enumValues.restrictedMode = true;
            auto* choices = new ParameterEnumerationValue[p.enumValues.count];
            for (unsigned j = 0; j < p.enumValues.count; ++j) {
                choices[j].value = c.low + j;
                choices[j].label = i == 0 ? modes[j] : i == 20 ? routes[j] : states[j];
            }
            p.enumValues.values = choices;
        }
    }
    float getParameterValue(uint32_t i) const override { return values[i]; }
    void setParameterValue(uint32_t i, float v) override {
        if (i < count && !isMeter(i)) values[i] = v;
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
        for (unsigned i=0; i<4; ++i) {
            meters[i].store(values[4+i], std::memory_order_relaxed);
            meters[4+i].store(values[29+i], std::memory_order_relaxed);
        }
    }
    float meterLevel(unsigned i) const noexcept {
        return meters[i].load(std::memory_order_relaxed);
    }
};
}
// Some VST3 hosts discard read-only parameter changes from the audio thread.
// The editor takes its own lock-free snapshot once per idle cycle.
float readMeter(void* plugin, unsigned index) noexcept {
    return static_cast<OverglintPlugin*>(static_cast<Plugin*>(plugin))->meterLevel(index);
}
Plugin* createPlugin() { return new OverglintPlugin(); }
END_NAMESPACE_DISTRHO
