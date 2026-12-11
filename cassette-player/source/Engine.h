#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

namespace cassette {
enum Control { wow, flutter, hiss, drive, crackle, dust, warp, wear, tone, mix, output, rpm, count };
struct Settings {
    std::array<float, count> value {0.12f, 0.08f, 0.03f, 0.16f, 0.03f, 0.02f, 0.12f, 0.10f, 0.5f, 0.75f, 0.5f, 0};
    bool vinyl = false;
    bool bypass = false;
};

class Engine {
public:
    void prepare(double sampleRate) {
        rate = static_cast<float>(std::max(sampleRate, 1.0));
        smooth = 1.0f - std::exp(-1.0f / (0.020f * rate));
        for (auto& channel : channels)
            channel.delay.assign(static_cast<size_t>(rate * 0.045f) + 4, 0.0f);
        write = 0;
        slow = fast = rotation = 0;
        channels[0].reset(0x429921u);
        channels[1].reset(0xc34161u);
        ready = false;
    }

    void process(float* const* audio, int channelCount, int samples, const Settings& settings) noexcept {
        if (channels.front().delay.empty())
            return;
        const auto size = channels.front().delay.size();
        if (!ready) {
            current = settings.value;
            vinylAmount = settings.vinyl ? 1.0f : 0.0f;
            ready = true;
        }

        for (int i = 0; i < samples; ++i) {
            for (int p = 0; p < count; ++p)
                current[p] += smooth * (settings.value[p] - current[p]);
            vinylAmount += smooth * ((settings.vinyl ? 1.0f : 0.0f) - vinylAmount);
            const float speed = 33.3333f + current[rpm] * 11.6667f;
            advance(slow, 0.65f);
            advance(fast, 7.3f);
            advance(rotation, speed / 60.0f);
            const float tapeDelay = 0.006f + 0.005f * std::sin(slow) * current[wow]
                                         + 0.0007f * std::sin(fast) * current[flutter];
            const float recordDelay = 0.007f + current[warp] * (0.005f * std::sin(rotation)
                                                               + 0.001f * std::sin(rotation * 2));
            const float delay = rate * std::lerp(tapeDelay, recordDelay, vinylAmount);
            const float modulation = std::lerp(std::max(current[wow], current[flutter]), current[warp], vinylAmount);
            const float cutoff = 2400.0f + 17600.0f * current[tone] * (1.0f - 0.68f * current[wear] * vinylAmount);
            const float filterAmount = 1.0f - std::exp(-6.2831853f * cutoff / rate);
            const float gain = std::exp(1.381551f * (current[output] * 2.0f - 1.0f));
            const float saturation = 1.0f + 4.0f * std::lerp(current[drive], current[wear] * 0.6f, vinylAmount);
            for (int ch = 0; ch < channelCount; ++ch) {
                auto& channel = channels[static_cast<size_t>(ch)];
                const float dry = audio[ch][i];
                channel.delay[write] = dry;
                const auto offset = static_cast<size_t>(delay);
                const auto older = (write + size - offset) % size;
                const float delayed = std::lerp(channel.delay[older], channel.delay[(older + size - 1) % size],
                                                delay - static_cast<float>(offset));
                const float signal = std::lerp(dry, delayed, std::min(modulation * 5.0f, 1.0f));
                const float shaped = std::tanh(signal * saturation) / (1.0f + 0.35f * (saturation - 1.0f));
                channel.low += filterAmount * (shaped - channel.low);

                const float noise = channel.random();
                const float high = noise - channel.lastNoise;
                channel.lastNoise = noise;
                if (channel.random() < -1.0f + (7.0f + 92.0f * current[crackle]) / rate)
                    channel.click += noise * current[crackle] * 0.035f;
                if (channel.random() < -1.0f + 14.0f * current[dust] / rate)
                    channel.click += noise * current[dust] * 0.10f;
                channel.click *= std::exp(-1700.0f / rate);
                const float texture = std::lerp(0.005f * current[hiss] * high,
                                                channel.click + noise * current[dust] * 0.005f, vinylAmount);
                const float wet = std::clamp((channel.low + texture) * gain, -4.0f, 4.0f);
                if (!settings.bypass && settings.value[mix] > 0.0f)
                    audio[ch][i] = std::lerp(dry, wet, current[mix]);
            }
            write = (write + 1) % size;
        }
    }

private:
    struct Channel {
        std::vector<float> delay;
        uint32_t seed = 0;
        float low = 0, lastNoise = 0, click = 0;
        float random() noexcept {
            seed = 1664525u * seed + 1013904223u;
            return static_cast<float>(seed >> 8) * (2.0f / 16777216.0f) - 1.0f;
        }
        void reset(uint32_t newSeed) noexcept { seed = newSeed; low = lastNoise = click = 0; }
    };
    void advance(float& phase, float frequency) const noexcept {
        phase += 6.2831853f * frequency / rate;
        if (phase >= 6.2831853f)
            phase -= 6.2831853f;
    }

    std::array<Channel, 2> channels;
    std::array<float, count> current {};
    size_t write = 0;
    float rate = 48000, smooth = 0, slow = 0, fast = 0, rotation = 0, vinylAmount = 0;
    bool ready = false;
};
}
