#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <complex>
#include <numbers>

namespace surgical_eq {

enum class Type { bell, highPass, lowPass };

struct Settings {
    double frequency = 1000.0;
    double gain = 0.0;
    double q = 1.0;
    double threshold = -24.0;
    double attackMs = 20.0;
    double range = 6.0;
    Type type = Type::bell;
    int sections = 1;
    bool dynamic = false;
    bool enabled = true;
    bool operator==(const Settings&) const = default;
};

struct Coefficients {
    double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0;

    double magnitude(double radians) const {
        const auto z = std::polar(1.0, -radians);
        const auto zz = z * z;
        return std::abs((b0 + b1 * z + b2 * zz) / (1.0 + a1 * z + a2 * zz));
    }
};

inline Coefficients design(Type type, double rate, double frequency, double q, double gain) {
    const auto angle = 2.0 * std::numbers::pi * std::clamp(frequency, 10.0, .475 * rate) / rate;
    const auto cosine = std::cos(angle);
    const auto alpha = std::sin(angle) / (2.0 * q);
    const auto middle = -2.0 * cosine;
    if (type == Type::bell) {
        const auto amplitude = std::pow(10.0, gain / 40.0);
        const auto a0 = 1.0 + alpha / amplitude;
        return {(1.0 + alpha * amplitude) / a0, middle / a0, (1.0 - alpha * amplitude) / a0,
                middle / a0, (1.0 - alpha / amplitude) / a0};
    }
    const auto a0 = 1.0 + alpha;
    const auto highPass = type == Type::highPass;
    const auto edge = (1.0 + (highPass ? cosine : -cosine)) / (2.0 * a0);
    return {edge, (highPass ? -2.0 : 2.0) * edge, edge, middle / a0, (1.0 - alpha) / a0};
}

inline double sectionQ(const Settings& band, int section) {
    if (band.type == Type::bell)
        return band.q;
    const auto poleAngle = std::numbers::pi * (2.0 * section + 1.0) / (4.0 * band.sections);
    return .5 / std::cos(poleAngle);
}

inline double response(const Settings& band, double rate, double frequency, double gain) {
    if (!band.enabled)
        return 1.0;
    const auto radians = 2.0 * std::numbers::pi * frequency / rate;
    double magnitude = 1.0;
    const auto count = band.type == Type::bell ? 1 : band.sections;
    for (int section = 0; section < count; ++section)
        magnitude *= design(band.type, rate, band.frequency, sectionQ(band, section), gain).magnitude(radians);
    return magnitude;
}

class Engine {
public:
    static constexpr int bandCount = 12;

    void prepare(double sampleRate) {
        rate = std::clamp(sampleRate, 8000.0, 384000.0);
        bands = {};
        phase = 0;
    }

    void configure(int index, Settings settings) {
        settings.sections = std::clamp(settings.sections, 1, 8);
        settings.frequency = std::clamp(settings.frequency, 10.0, .475 * rate);
        settings.q = std::clamp(settings.q, .1, 20.0);
        settings.attackMs = std::clamp(settings.attackMs, .1, 200.0);
        settings.range = std::clamp(settings.range, 0.0, 24.0);
        auto& band = bands[index];
        if (settings == band.settings)
            return;
        band.settings = settings;
        band.dirty = true;
        band.detectorCoeff = design(Type::bell, rate, settings.frequency, settings.q, 12.0);
        band.attack = std::exp(-1000.0 / (rate * settings.attackMs));
        band.release = std::exp(-1000.0 / (rate * 100.0));
    }

    double reduction(int index) const { return bands[index].reduction; }

    std::array<float, 2> tick(float left, float right) {
        std::array<double, 2> output{std::isfinite(left) ? left : 0.0, std::isfinite(right) ? right : 0.0};
        const auto dry = output;
        for (auto& band : bands) {
            const auto& settings = band.settings;
            if (settings.dynamic && settings.type == Type::bell) {
                const auto a = band.detector[0].tick(dry[0], band.detectorCoeff) - dry[0];
                const auto b = band.detector[1].tick(dry[1], band.detectorCoeff) - dry[1];
                const auto level = std::max(a * a, b * b);
                const auto memory = level > band.power ? band.attack : band.release;
                band.power = memory * band.power + (1.0 - memory) * level;
            }
            if (band.dirty || (phase == 0 && settings.dynamic && settings.type == Type::bell)) {
                const auto above = 10.0 * std::log10(std::max(band.power, 1.0e-16)) - settings.threshold;
                band.reduction = settings.dynamic && settings.type == Type::bell
                    ? std::clamp(above * .5, 0.0, settings.range) : 0.0;
                const auto count = settings.type == Type::bell ? 1 : settings.sections;
                for (int section = 0; section < count; ++section)
                    band.coefficients[section] = design(settings.type, rate, settings.frequency,
                                                        sectionQ(settings, section), settings.gain - band.reduction);
                band.dirty = false;
            }
            const auto amount = band.mix += ((settings.enabled ? 1.0 : 0.0) - band.mix) * std::min(1.0, 500.0 / rate);
            const auto count = settings.type == Type::bell ? 1 : settings.sections;
            for (int channel = 0; channel < 2; ++channel) {
                auto filtered = output[channel];
                for (int section = 0; section < count; ++section)
                    filtered = band.filters[channel][section].tick(filtered, band.coefficients[section]);
                output[channel] = std::lerp(output[channel], filtered, amount);
            }
        }
        phase = (phase + 1) % 32;
        return {float(output[0]), float(output[1])};
    }

private:
    struct Filter {
        double z1 = 0.0, z2 = 0.0;
        double tick(double input, const Coefficients& c) {
            const auto output = input * c.b0 + z1;
            z1 = input * c.b1 - output * c.a1 + z2;
            z2 = input * c.b2 - output * c.a2;
            return output;
        }
    };

    struct Band {
        Settings settings;
        Coefficients detectorCoeff;
        std::array<Coefficients, 8> coefficients{};
        std::array<std::array<Filter, 8>, 2> filters{};
        std::array<Filter, 2> detector{};
        double power = 0.0, mix = 1.0, attack = 0.0, release = 0.0;
        double reduction = 0.0;
        bool dirty = true;
    };

    std::array<Band, bandCount> bands{};
    double rate = 48000.0;
    int phase = 0;
};
}
