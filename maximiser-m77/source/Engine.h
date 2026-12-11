#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

namespace m77 {
enum Mode { harmonic, sonic, loudness };
struct Settings {
    float drive = 0, outputDb = 0, ceilingDb = -0.8f, mix = 1;
    std::array<float, 3> amount {0, 0, 0};
    Mode mode = sonic;
    bool bypass = false;
};
struct Meter {
    std::array<float, 2> peak {};
    float reduction = 0;
};

inline float dbToGain(float db) noexcept { return std::exp(db * 0.11512925465f); }

// Four-phase, Blackman-windowed interpolation of the band-limited signal.
class TruePeak {
public:
    static constexpr int taps = 24;
    static constexpr int delay = 12;

    struct Kernel {
        std::array<std::array<float, taps>, 3> phases {};
        Kernel() {
            constexpr double pi = 3.14159265358979323846;
            for (int p = 0; p < 3; ++p) {
                double sum = 0;
                for (int j = 0; j < taps; ++j) {
                    const double x = j - (taps - 1 - delay) - (p + 1) * 0.25;
                    const double w = (0.42 + 0.5 * std::cos(pi * x / 12) + 0.08 * std::cos(pi * x / 6));
                    const double coefficient = w * std::sin(pi*x) / (pi*x);
                    phases[p][j] = static_cast<float>(coefficient);
                    sum += coefficient;
                }
                for (auto& coefficient : phases[p])
                    coefficient /= static_cast<float>(sum);
            }
        }
    };

    float push(float value, const Kernel& kernel) noexcept {
        // Duplicate the short ring to scan a contiguous chronological window.
        history[next] = history[next + taps] = value;
        if (++next == taps)
            next = 0;
        const auto* samples = history.data() + next;
        float peak = std::abs(samples[taps - 1 - delay]);
        for (const auto& phase : kernel.phases) {
            float reconstructed = 0;
            for (int j = 0; j < taps; ++j)
                reconstructed += samples[j] * phase[j];
            peak = std::max(peak, std::abs(reconstructed));
        }
        return peak;
    }

private:
    std::array<float, taps * 2> history {};
    int next = 0;
};

class Engine {
public:
    void prepare(double sampleRate) {
        const auto rate = static_cast<float>(std::max(1.0, sampleRate));
        lookahead = std::max(1, static_cast<int>(std::round(rate * 0.003f)));
        const auto capacity = static_cast<size_t>(lookahead) + 2;
        queue.assign(capacity, {});
        for (auto& channel : channels) {
            channel.delay.assign(capacity + TruePeak::delay, {});
            channel.detector = {};
            channel.outputMeter = {};
            channel.low = channel.mid = 0.0f;
        }
        next = 0;
        head = tail = 0;
        gain = 1.0f;
        initialise = true;
        slew = smoothing(0.018f, rate);
        release = smoothing(0.080f, rate);
        lowCut = 1.0f - std::exp(-6.2831853f * 145.0f / rate);
        airCut = 1.0f - std::exp(-6.2831853f * 2800.0f / rate);
    }

    int latency() const noexcept { return lookahead + TruePeak::delay; }

    Meter process(float* const* audio, int channelCount, int samples, const Settings& settings) noexcept {
        Meter meter;
        if (queue.empty() || channelCount < 1)
            return meter;
        if (initialise) {
            current = settings;
            modeWeights.fill(0);
            modeWeights[settings.mode] = 1;
            initialise = false;
        }
        const size_t size = queue.size();
        const size_t delaySize = channels.front().delay.size();
        float minimumGain = 1.0f;
        for (int i = 0; i < samples; ++i) {
            current.drive += slew * (settings.drive - current.drive);
            current.outputDb += slew * (settings.outputDb - current.outputDb);
            current.ceilingDb += slew * (settings.ceilingDb - current.ceilingDb);
            current.mix += slew * (settings.mix - current.mix);
            for (int mode = 0; mode < 3; ++mode) {
                modeWeights[mode] += slew * ((mode == settings.mode ? 1.0f : 0.0f) - modeWeights[mode]);
                current.amount[mode] += slew * (settings.amount[mode] - current.amount[mode]);
            }

            const float outputGain = dbToGain(current.outputDb);
            const float harmonics = 1.0f + 4.0f * current.drive;
            const float boost = dbToGain(9.0f * current.drive);
            const auto write = static_cast<size_t>(next % delaySize);
            const auto read = (write + delaySize - static_cast<size_t>(latency())) % delaySize;
            float peak = 0;
            float delayedPeak = 0;
            for (int ch = 0; ch < channelCount; ++ch) {
                auto& channel = channels[ch];
                const float dry = audio[ch][i];
                channel.low += lowCut * (dry - channel.low);
                channel.mid += airCut * (dry - channel.mid);
                const float air = dry - channel.mid;
                const float warm = std::tanh(dry * harmonics + 0.11f * current.drive * dry * dry);
                const float harmonicSignal = std::lerp(dry * boost, warm, current.amount[harmonic])
                                             + current.amount[harmonic] * (0.25f * channel.low + 0.15f * air);
                const float sonicSignal = dry * boost + current.amount[sonic] * (0.24f * channel.low + 0.52f * air);
                const float loudnessSignal = dry * boost * (1.0f + current.amount[loudness] * 0.65f);
                const float processed = outputGain * (modeWeights[harmonic] * harmonicSignal
                                                        + modeWeights[sonic] * sonicSignal
                                                        + modeWeights[loudness] * loudnessSignal);
                const float wet = std::lerp(dry, processed, current.mix);
                channel.delay[write] = {dry, wet};
                peak = std::max(peak, channel.detector.push(wet, kernel));
                delayedPeak = std::max(delayedPeak, std::abs(channel.delay[read].wet));
            }

            while (head != tail && queue[head].index + static_cast<uint64_t>(lookahead) < next)
                head = (head + 1) % size;
            while (head != tail && queue[(tail + size - 1) % size].value <= peak)
                tail = (tail + size - 1) % size;
            queue[tail] = {next++, peak};
            tail = (tail + 1) % size;

            const float ceiling = dbToGain(std::min(current.ceilingDb, settings.ceilingDb) - 0.25f);
            const float targetGain = ceiling / std::max(ceiling, queue[head].value);
            gain = std::min(targetGain, gain + release * (targetGain - gain));
            const float applied = std::min(gain, ceiling / std::max(ceiling, delayedPeak));
            if (!settings.bypass)
                minimumGain = std::min(minimumGain, applied);
            for (int ch = 0; ch < channelCount; ++ch) {
                const auto delayed = channels[ch].delay[read];
                const float sample = settings.bypass ? delayed.dry : std::clamp(delayed.wet * applied, -ceiling, ceiling);
                audio[ch][i] = sample;
                meter.peak[ch] = std::max(meter.peak[ch], channels[ch].outputMeter.push(sample, kernel));
            }
        }
        meter.reduction = -20.0f * std::log10(std::max(minimumGain, 1.0e-8f));
        if (channelCount == 1)
            meter.peak[1] = meter.peak[0];
        return meter;
    }

private:
    struct Frame { float dry = 0, wet = 0; };
    struct Channel {
        std::vector<Frame> delay;
        TruePeak detector, outputMeter;
        float low = 0, mid = 0;
    };
    struct Peak { uint64_t index = 0; float value = 0; };
    static float smoothing(float seconds, float rate) noexcept { return -std::expm1(-1.0f / (seconds * rate)); }

    std::array<Channel, 2> channels;
    const TruePeak::Kernel kernel;
    std::array<float, 3> modeWeights {};
    std::vector<Peak> queue;
    size_t head = 0, tail = 0;
    uint64_t next = 0;
    int lookahead = 0;
    Settings current {};
    float gain = 1, slew = 0, release = 0, lowCut = 0, airCut = 0;
    bool initialise = true;
};
}
