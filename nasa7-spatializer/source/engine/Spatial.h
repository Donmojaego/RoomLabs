#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstddef>
#include <numbers>

namespace nasa {
enum class Mode { arc, orbit, pingPong, random, manual };
struct Settings {
    Mode mode = Mode::orbit;
    double depth = .35, rate = .25, width = 1, position = 0, mix = 1, output = 0, start = 0;
    int division = 3;
    bool sync = false, reverse = false, bypass = false;
};
struct Transport {
    double bpm = 120, beatsPerBar = 4, ppq = 0;
    bool validTempo = false, hasPpq = false, playing = true;
};
struct Feedback {
    double phase = 0, pan = 0, depth = 0, correlation = 0, left = 0, right = 0, bpm = 0, far = 0;
};
inline double beats(int division, double bar) {
    return std::array{.5, 1., 2., bar, 2 * bar, 4 * bar}[static_cast<size_t>(division)];
}
class Engine {
public:
    void prepare(double rate) {
        *this = {};
        sampleRate = rate;
        slew = 1 - std::exp(-1 / (rate * .016));
        meterRelease = std::exp(-1 / (rate * .20));
        correlationSlew = 1 - std::exp(-1 / (rate * .10));
    }
    void begin(const Settings& s, const Transport& t, int count) {
        const auto synchronized = s.sync && t.validTempo;
        const auto cycleBeats = beats(s.division, t.beatsPerBar);
        const auto step = t.bpm / (60 * sampleRate);
        if (synchronized && t.hasPpq) {
            if (!hadClock || (t.playing && !wasPlaying) || std::abs(t.ppq - expected) > 2 * step)
                cycle = t.ppq / cycleBeats;
        }
        expected = t.ppq + (t.playing ? count * step : 0);
        hadClock = synchronized && t.hasPpq;
        wasPlaying = t.playing;
        const auto target = synchronized ? (t.playing ? t.bpm / (60 * cycleBeats) : 0) : s.rate;
        frequency = target / sampleRate;
        feedback.bpm = synchronized ? t.bpm : 0;
        if (s.output != params.output) targetGain = std::pow(10., s.output / 20.);
        params = s;
    }
    void process(float& left, float& right, bool mono) {
        constexpr auto pi = std::numbers::pi_v<double>;
        auto travel = cycle + params.start / 360;
        if (params.reverse) travel = -travel;
        const auto index = std::floor(travel);
        const auto fraction = travel - index;
        auto angle = 2 * pi * fraction;
        auto targetPan = std::cos(angle);
        auto distance = .5 + .5 * std::sin(angle);
        switch (params.mode) {
            case Mode::arc:
                angle = pi * (1 - 2 * std::abs(fraction - .5));
                targetPan = std::cos(angle);
                distance = .5 + .5 * std::sin(angle);
                break;
            case Mode::pingPong:
                targetPan = fraction < .5 ? -1 : 1;
                distance = .5;
                angle = targetPan < 0 ? pi : 0;
                break;
            case Mode::random: {
                const auto n = static_cast<uint32_t>(static_cast<int64_t>(index));
                targetPan = std::lerp(random(n), random(n + 1), fraction * fraction * (3 - 2 * fraction));
                distance = .5;
                angle = std::acos(targetPan);
                break;
            }
            case Mode::manual:
                targetPan = 0;
                distance = 0;
                angle = std::acos(params.position);
                break;
            case Mode::orbit:
                break;
        }
        width += slew * (params.width - width);
        depth += slew * (params.depth - depth);
        pan += slew * (std::clamp((targetPan + params.position) * width, -1., 1.) - pan);
        far += slew * (distance - far);
        wet += slew * ((params.bypass ? 0 : params.mix) - wet);
        gain += slew * ((params.bypass ? 1 : targetGain) - gain);
        const double l = left, r = mono ? l : right;
        const auto centre = (l + r) * .5;
        const auto side = (l - r) * .5 * width;
        const auto panAngle = (pan + 1) * pi / 4;
        const auto distanceGain = 1 - .16 * depth * far;
        const auto lPan = std::cos(panAngle), rPan = std::sin(panAngle);
        const auto midGain = mono ? 1. : std::numbers::sqrt2_v<double>;
        const auto scale = distanceGain / std::max(1., midGain * std::max(lPan, rPan));
        const auto sideGain = 1 - .65 * std::abs(pan);
        const auto wetL = scale * (centre * midGain * lPan + side * sideGain);
        const auto wetR = scale * (centre * midGain * rPan - side * sideGain);
        left = static_cast<float>(std::lerp(l, wetL, wet) * gain);
        right = static_cast<float>(std::lerp(r, wetR, wet) * gain);
        const double outL = left, outR = right;
        leftPower += correlationSlew * (outL*outL - leftPower);
        rightPower += correlationSlew * (outR*outR - rightPower);
        cross += correlationSlew * (outL*outR - cross);
        const auto power = std::sqrt(leftPower * rightPower);
        feedback.correlation = power > 1e-12 ? std::clamp(cross / power, -1., 1.) : 0;
        feedback.left = std::max(std::abs(outL), feedback.left * meterRelease);
        feedback.right = std::max(std::abs(outR), feedback.right * meterRelease);
        feedback.phase = angle;
        feedback.pan = pan;
        feedback.depth = depth;
        feedback.far = far;
        cycle += frequency;
    }
    Feedback feedback;
private:
    static double random(uint32_t n) {
        n ^= 0x7d1439c9u;
        n ^= n >> 16;
        n *= 0x7feb352du;
        n ^= n >> 15;
        n *= 0x846ca68bu;
        n ^= n >> 16;
        return n / 2147483648.0 - 1.;
    }
    Settings params;
    double sampleRate = 48000, cycle = 0, frequency = 0, expected = 0;
    double slew = 0, meterRelease = 0, correlationSlew = 0, far = 0;
    double width = 1, depth = .35, pan = 0, wet = 1, gain = 1, targetGain = 1;
    double leftPower = 0, rightPower = 0, cross = 0;
    bool hadClock = false, wasPlaying = false;
};
}
