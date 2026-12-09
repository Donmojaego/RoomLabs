#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <numbers>

namespace zigzag {
enum class Mode { autoPan, pingPong, zigzag, random, orbit180, orbit360 };
struct Settings {
    Mode mode = Mode::autoPan;
    int direction = 0, shape = 0, division = 1, repeats = 0, points = 4;
    bool sync = true, barReset = false, halfSecond = false, hold = false, bypass = false;
    double seconds = 0.5, degrees = 0, width = 1, centre = 0, phase = 0;
    double balance = 0.5, swing = 0, corners = 0.25, randomSmooth = 0.35;
    double mix = 1, output = 0, randomRate = 2;
    uint32_t seed = 43;
    std::array<double, 8> nodes {-1, 0.8, -0.5, 1, -0.8, 0.4, -0.2, 0.7};
};
struct Transport {
    double bpm = 120, beatsPerBar = 4, ppq = 0, barStart = 0;
    bool playing = true, hasPpq = false, hasBar = false;
};
struct Feedback { double pan = 0, angle = 0, progress = 0, left = 0, right = 0, step = 0; };

inline double duration(const Settings& s, const Transport& t) {
    const std::array<double, 6> beats {0.5, 1, 2, 1.5, t.beatsPerBar, 2 * t.beatsPerBar};
    return s.sync ? beats[static_cast<unsigned>(s.division)] * 60 / t.bpm
                  : (s.halfSecond ? 0.5 : s.seconds);
}

class Engine {
public:
    void prepare(double rate) {
        *this = Engine{};
        sampleRate = rate;
        slew = 1 - std::exp(-1 / (0.012 * rate));
        meterDecay = std::exp(-1 / (0.2 * rate));
    }

    void begin(const Settings& settings, const Transport& transport, int samples, bool reset) {
        const auto period = duration(settings, transport);
        increment = 1 / (sampleRate * period);
        const auto beatsPerSample = transport.bpm / (60 * sampleRate);
        const bool synced = settings.sync && transport.hasPpq;
        const bool seek = synced && (!hadClock || (transport.playing && !wasPlaying) ||
                                     std::abs(transport.ppq - expectedPpq) > 2 * beatsPerSample);
        if (seek)
            cycle = transport.ppq * 60 / (transport.bpm * period);
        barBeat = transport.hasBar ? transport.ppq - transport.barStart
                                   : transport.ppq - std::floor(transport.ppq / transport.beatsPerBar) * transport.beatsPerBar;
        if (synced && settings.barReset) {
            if (seek || barLength == 0)
                cycle = barBeat * 60 / (transport.bpm * period);
            barLength = transport.beatsPerBar;
            barIncrement = beatsPerSample;
        } else {
            barLength = 0;
        }
        if (reset) {
            cycle = 0;
            origin = 0;
        }
        if (settings.repeats != params.repeats)
            origin = cycle;
        if (settings.barReset && barLength > 0)
            origin = 0;
        if (settings.sync && !transport.playing)
            increment = 0;
        expectedPpq = transport.ppq + (transport.playing ? samples * beatsPerSample : 0);
        hadClock = synced;
        wasPlaying = transport.playing;
        params = settings;
        if (settings.output != outputDb) {
            outputDb = settings.output;
            targetGain = std::pow(10.0, outputDb / 20);
        }
    }

    void process(float& left, float& right) {
        constexpr auto pi = std::numbers::pi_v<double>;
        const auto playhead = params.repeats > 0 ? std::min(cycle, origin + params.repeats - 1e-9) : cycle;
        const auto shifted = playhead + params.phase / 360;
        const auto step = std::floor(shifted);
        const auto p = shifted - step;
        const bool reverse = params.direction == 1 ||
                             (params.direction == 2 && std::abs(std::fmod(step, 2)) == 1);
        const auto sign = reverse ? -1.0 : 1.0;
        const auto degrees = params.degrees > 0 ? params.degrees : params.mode == Mode::orbit180 ? 180 : 360;
        const auto angle = p * degrees;
        const auto orbit = -std::cos(angle * pi / 180);
        double position = orbit;
        switch (params.mode) {
            case Mode::autoPan:
                if (params.shape == 1) position = 1 - 4 * std::abs(p - 0.5);
                if (params.shape == 2) position = std::tanh(5 * orbit) / std::tanh(5.0);
                break;
            case Mode::pingPong:
                position = p < std::min(0.98, params.balance + params.swing * (1 - params.balance) * 0.5) ? -1 : 1;
                break;
            case Mode::zigzag: {
                const auto segment = p * params.points;
                const auto index = static_cast<unsigned>(segment);
                const auto x = segment - index;
                position = std::lerp(params.nodes[index], params.nodes[(index + 1) % params.points],
                                     std::lerp(x, smoothstep(x), params.corners));
                break;
            }
            case Mode::random: {
                const auto clock = shifted * params.randomRate;
                const auto tick = std::floor(clock);
                constexpr double range = 4294967296.0;
                const auto remainder = std::fmod(tick, range);
                const auto key = static_cast<uint32_t>(remainder < 0 ? remainder + range : remainder);
                const auto current = random(key, params.seed);
                position = params.hold || params.randomSmooth <= 0 ? current
                    : std::lerp(random(key - 1u, params.seed), current,
                                smoothstep(std::min(1.0, (clock - tick) / params.randomSmooth)));
                break;
            }
            case Mode::orbit180:
            case Mode::orbit360:
                break;
        }
        pan += slew * (std::clamp(params.centre + sign * params.width * position, -1.0, 1.0) - pan);
        wet += slew * ((params.bypass ? 0 : params.mix) - wet);
        gain += slew * (targetGain - gain);
        const auto panAngle = (pan + 1) * pi / 4;
        constexpr double headroom = 0.8912509381337456;
        const auto panMix = static_cast<float>(std::abs(pan));
        const auto mid = (static_cast<double>(left) + right) * 0.5;
        const auto side = (static_cast<double>(left) - right) * 0.5 * (1 - panMix);
        left = static_cast<float>(std::lerp(static_cast<double>(left), gain * headroom * (mid * std::cos(panAngle) + side), wet));
        right = static_cast<float>(std::lerp(static_cast<double>(right), gain * headroom * (mid * std::sin(panAngle) - side), wet));
        feedback = {pan, angle * sign, p, std::max(std::abs(static_cast<double>(left)), feedback.left * meterDecay),
                    std::max(std::abs(static_cast<double>(right)), feedback.right * meterDecay), step};
        cycle += increment;
        if (barLength > 0 && increment > 0) {
            barBeat += barIncrement;
            if (barBeat >= barLength - 1e-9) {
                cycle = increment * std::max(0.0, (barBeat - barLength) / barIncrement);
                barBeat -= barLength;
            }
        }
    }

    Feedback feedback;

private:
    static double smoothstep(double x) { return x * x * (3 - 2 * x); }
    static double random(uint32_t n, uint32_t seed) {
        n += seed;
        n ^= n >> 16;
        n *= 0x7feb352du;
        n ^= n >> 15;
        n *= 0x846ca68bu;
        n ^= n >> 16;
        return n / 2147483648.0 - 1;
    }

    Settings params;
    double sampleRate = 48000, cycle = 0, origin = 0, increment = 0, slew = 0;
    double barLength = 0, barBeat = 0, barIncrement = 0, expectedPpq = 0;
    double pan = 0, wet = 1, gain = 1, targetGain = 1, meterDecay = 1;
    double outputDb = 0;
    bool hadClock = false, wasPlaying = false;
};
}
