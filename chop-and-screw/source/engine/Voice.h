#pragma once

#include "signalsmith-stretch.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <optional>
#include <vector>

namespace chop {
struct Tone {
    float pitch = 0, formant = 0, mix = 1, outputDb = 0;
    bool bypass = false;
};

inline void configureTone(signalsmith::stretch::SignalsmithStretch<float>& stretch, float pitch, float formant) {
    stretch.setTransposeSemitones(pitch);
    stretch.setFormantSemitones(formant);
}

class Voice {
public:
    static constexpr int quantum = 64;

    void prepare(int channelCount, double sampleRate) {
        channels = channelCount;
        stretch.emplace(0x43485343);
        // A shorter analysis hop keeps the deepest downward shifts phase-coherent.
        stretch->configure(channels, static_cast<int>(sampleRate * 0.12), static_cast<int>(sampleRate * 0.01), true);
        delay = stretch->inputLatency() + stretch->outputLatency() + quantum;
        for (auto& channel : dryDelay) channel.assign(static_cast<size_t>(delay), 0);
        coefficient = static_cast<float>(1 - std::exp(-1 / (0.02 * sampleRate)));
        reset();
    }

    void reset() {
        if (delay == 0) return;
        stretch->reset();
        for (auto& channel : dryDelay) std::fill(channel.begin(), channel.end(), 0.0f);
        input = {};
        wetOutput = {};
        frame = dryIndex = 0;
        pitch = formant = blend = 0;
        gain = 1;
    }

    int latency() const { return delay; }

    void process(float* const* audio, int count, const Tone& target) {
        if (delay == 0) return;
        const auto targetGain = target.bypass ? 1.0f : std::pow(10.0f, target.outputDb / 20);
        // The aligned dry path preserves exact unity at neutral settings.
        const auto targetBlend = target.bypass || (target.pitch == 0 && target.formant == 0) ? 0.0f : target.mix;
        for (int i = 0; i < count; ++i) {
            pitch += coefficient * (target.pitch - pitch);
            formant += coefficient * (target.formant - formant);
            blend += coefficient * (targetBlend - blend);
            gain += coefficient * (targetGain - gain);
            for (int channel = 0; channel < channels; ++channel) {
                auto& slot = dryDelay[channel][dryIndex];
                const auto dry = slot;
                slot = input[channel][frame] = audio[channel][i];
                audio[channel][i] = std::lerp(dry, wetOutput[channel][frame], blend) * gain;
            }
            if (++dryIndex == delay) dryIndex = 0;
            if (++frame == quantum) {
                configureTone(*stretch, pitch, formant);
                stretch->process(input, quantum, wetOutput, quantum);
                frame = 0;
            }
        }
    }

private:
    std::optional<signalsmith::stretch::SignalsmithStretch<float>> stretch;
    std::array<std::array<float, quantum>, 2> input {}, wetOutput {};
    std::array<std::vector<float>, 2> dryDelay;
    int channels = 1, delay = 0, frame = 0, dryIndex = 0;
    float coefficient = 0, pitch = 0, formant = 0, blend = 0, gain = 1;
};

inline bool renderFile(const float* const* input, int inputCount, float* const* output, int outputCount,
                       int channels, double sampleRate, const Tone& tone) {
    signalsmith::stretch::SignalsmithStretch<float> stretch(0x43485343);
    stretch.presetDefault(channels, static_cast<float>(sampleRate));
    configureTone(stretch, tone.pitch, tone.formant);
    return stretch.exact(input, inputCount, output, outputCount);
}
}
