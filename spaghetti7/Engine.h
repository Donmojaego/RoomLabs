#pragma once
#include "../roomlabs-studio/Sound.h"
#include <array>
#include <algorithm>
#include <cmath>
#include <vector>

namespace spaghetti {

struct Patch {
    int family = 0, source = -1;
    int oscA = 0, oscB = 6; // 0: Sine, 1: Tri, 2: Saw, 3: Pulse, 4: Organ, 5: Fold, 6: Wavetable
    float wtMorph = 0.35f, detune = 8.f, oscMix = 0.5f, sub = 0.25f, fm = 0.08f;
    int filterType = 0;     // 0: LP12, 1: BP12, 2: HP12, 3: LP24
    float cutoff = 1800.f, res = 0.28f;
    float attack = 0.008f, decay = 0.24f, sustain = 0.65f, release = 0.18f;
    float macro = 0.35f, glide = 0.f;
    float fxDrive = 0.18f, fxChorus = 0.22f, fxDelay = 0.20f, fxReverb = 0.26f, fxWidth = 1.15f;
    int fxDelaySync = 0;    // 0: 1/4, 1: 1/8, 2: 3/16
    int division = 4, steps = 16, gate = 70;
    unsigned pattern = 0xffffu;
};

constexpr bool compatible(int source, int destination) {
    return source >= 0 && source < 6 && destination >= 0 && destination < 6 && (source < 3) == (destination < 3);
}

class Engine {
public:
    Engine() { buildWavetable(); }

    void prepare(float newRate) {
        rate = std::max(8000.f, newRate);
        effects.prepare(rate);
        for (auto& d : repeat) d.assign(size_t(rate), 0.f);
        reset();
    }

    void reset() {
        voices = {};
        pedals = {};
        bends = {};
        effects.reset();
        sequence = 0.f;
        write = 0;
        pulse = 1.f;
        lastCell = -1;
        readHead = 0;
        lfoPhase = 0.f;
        lastFreq = 0.f;
        for (auto& d : repeat) std::fill(d.begin(), d.end(), 0.f);
    }

    void configure(const Patch& patch, float bpm, float clock, bool input, bool output, float level, unsigned long long connections) {
        cfg = patch;
        tempo = std::clamp(bpm, 30.f, 320.f);
        sequence = clock;
        routes = connections;
        targetGain = (input && output) ? std::clamp(level, 0.f, 1.f) : 0.f;
    }

    void noteOn(int note, int channel, float vel) {
        auto slot = std::find_if(voices.begin(), voices.end(), [](const auto& v) { return !v.active; });
        if (slot == voices.end())
            slot = std::min_element(voices.begin(), voices.end(), [](const auto& a, const auto& b) { return a.env < b.env; });
        const float targetHz = 440.f * std::exp2((note - 69.f) / 12.f);
        const float prevOut = slot->lastOut;
        *slot = {};
        slot->note = note;
        slot->channel = std::clamp(channel, 0, 16);
        slot->velocity = std::clamp(vel, 0.05f, 1.f);
        slot->active = true;
        slot->held = true;
        slot->targetHz = targetHz;
        slot->hz = (cfg.glide > 0.001f && lastFreq > 0.f) ? lastFreq : targetHz;
        slot->fade = prevOut;
        slot->phaseA = 0.07f;
        slot->phaseB = 0.29f;
        slot->modEnv = 1.f;
        lastFreq = targetHz;
    }

    void noteOff(int note, int channel) {
        for (auto& v : voices)
            if (v.active && v.note == note && v.channel == channel)
                v.held = false;
    }

    void allOff(int ch, bool hard) {
        for (auto& v : voices) {
            if (v.channel == ch) {
                v.held = false;
                if (hard) v.active = false;
            }
        }
        if (ch >= 0 && ch < 17) pedals[ch] = false;
    }

    void resetControllers(int ch) {
        if (ch >= 0 && ch < 17) {
            pedals[ch] = false;
            bends[ch] = 0.f;
        }
    }

    void releaseAll(bool immediate) {
        for (int ch = 1; ch <= 16; ++ch) {
            allOff(ch, immediate);
            resetControllers(ch);
        }
    }

    void bend(int ch, float v) {
        if (ch >= 0 && ch < 17) bends[ch] = v;
    }

    void sustain(int ch, bool on) {
        if (ch >= 0 && ch < 17) pedals[ch] = on;
    }

    void pressure(int, float) {}

    float displayWave(int shape, float morph, float phase) const {
        return evalWave(shape, phase, morph, 220.f, 48000.f);
    }

    std::array<float, 2> tick() {
        const float lfoRateHz = 0.35f + cfg.macro * 5.2f;
        lfoPhase += lfoRateHz / rate;
        if (lfoPhase >= 1.f) lfoPhase -= 1.f;
        const float lfo = std::sin(6.2831853f * lfoPhase);

        const bool hasRouteVoix = (routes & 0x7ull) != 0;
        const bool hasRouteA = (routes & 0x1c0ull) != 0;
        const bool hasRouteB = (routes & 0x7000ull) != 0;
        const bool activeAudio = hasRouteVoix || hasRouteA || hasRouteB;

        const bool voixToOut = (routes & (1ull << 0)) != 0;
        const bool voixToFilt = (routes & (1ull << 1)) != 0;
        const bool voixToVca = (routes & (1ull << 2)) != 0;
        const bool aToOut = (routes & (1ull << 6)) != 0;
        const bool aToFilt = (routes & (1ull << 7)) != 0;
        const bool aToVca = (routes & (1ull << 8)) != 0;
        const bool bToOut = (routes & (1ull << 12)) != 0;
        const bool bToFilt = (routes & (1ull << 13)) != 0;
        const bool bToVca = (routes & (1ull << 14)) != 0;

        std::array<float, 2> dry{};
        const float relCoef = std::exp(-5.f / (rate * std::max(0.007f, cfg.release)));
        const float decCoef = std::min(1.f, 4.5f / (rate * std::max(0.015f, cfg.decay)));
        const float modDecCoef = std::exp(-4.2f / (rate * std::max(0.02f, cfg.decay * 0.85f)));

        for (auto& v : voices) {
            if (!v.active) continue;
            if (!v.held && !pedals[v.channel]) {
                v.stage = 2;
                v.env *= relCoef;
                if (v.env < 0.00008f && v.fade < 0.0001f) {
                    v.active = false;
                    continue;
                }
            } else if (v.stage == 0) {
                v.env += 1.f / (rate * std::max(0.002f, cfg.attack));
                if (v.env >= 1.f) {
                    v.env = 1.f;
                    v.stage = 1;
                }
            } else {
                v.env += (cfg.sustain - v.env) * decCoef;
            }
            v.modEnv *= modDecCoef;

            const float glideCoef = cfg.glide > 0.001f ? (1.f - std::exp(-1.f / (cfg.glide * rate))) : 1.f;
            v.hz += (v.targetHz - v.hz) * glideCoef;
            const float bendSemis = bends[v.channel] * 2.f;
            const float f = std::clamp(v.hz * std::exp2(bendSemis / 12.f), 16.f, rate * 0.42f);
            const float fb = std::clamp(f * std::exp2(cfg.detune / 1200.f), 16.f, rate * 0.42f);

            v.phaseA += f / rate;
            v.phaseB += fb / rate;
            v.subPhase += (f * 0.5f) / rate;
            v.phaseA -= std::floor(v.phaseA);
            v.phaseB -= std::floor(v.phaseB);
            v.subPhase -= std::floor(v.subPhase);

            float dynMacro = cfg.macro;
            if (routes & (1ull << 23)) dynMacro += lfo * 0.30f;
            if (routes & (1ull << 29)) dynMacro += v.modEnv * 0.35f;
            if (routes & (1ull << 35)) dynMacro += (v.velocity - 0.4f) * 0.38f;
            dynMacro = std::clamp(dynMacro, 0.f, 1.f);

            const float dynMorph = std::clamp(cfg.wtMorph + (dynMacro - 0.35f) * 0.55f, 0.f, 1.f);
            const float fmMod = std::sin(6.2831853f * v.phaseB) * (cfg.fm + dynMacro * 0.14f) * 0.18f * std::clamp(7000.f / f, 0.f, 1.f);

            const float oscASig = evalWave(cfg.oscA, v.phaseA + fmMod, dynMorph, f, rate);
            const float oscBSig = evalWave(cfg.oscB, v.phaseB, dynMorph, fb, rate);
            const float subSig = std::sin(6.2831853f * v.subPhase) * cfg.sub * 0.45f;
            const float voixSig = std::lerp(oscASig, oscBSig, cfg.oscMix) + subSig;

            float toFilt = (voixToFilt ? voixSig : 0.f) + (aToFilt ? oscASig : 0.f) + (bToFilt ? oscBSig : 0.f);
            float toVca = (voixToVca ? voixSig : 0.f) + (aToVca ? oscASig : 0.f) + (bToVca ? oscBSig : 0.f);
            float toOut = (voixToOut ? voixSig : 0.f) + (aToOut ? oscASig : 0.f) + (bToOut ? oscBSig : 0.f);

            float cutoff = cfg.cutoff;
            if (routes & (1ull << 21)) cutoff *= std::exp2(lfo * 1.6f);
            if (routes & (1ull << 27)) cutoff *= std::exp2(v.modEnv * 2.4f);
            if (routes & (1ull << 33)) cutoff *= std::exp2(v.velocity * 1.1f);
            cutoff = std::clamp(cutoff, 35.f, rate * 0.41f);

            // State-Variable Filter (12/24 dB/oct)
            const float g = std::tan(3.14159265f * cutoff / rate);
            const float k = 1.92f - 1.56f * std::clamp(cfg.res, 0.f, 0.94f);
            const float hp1 = (toFilt - (k + g) * v.ic1 - v.ic2) / (1.f + g * (g + k));
            const float bp1 = g * hp1 + v.ic1;
            const float lp1 = g * bp1 + v.ic2;
            v.ic1 = g * hp1 + bp1;
            v.ic2 = g * bp1 + lp1;

            float filtered = lp1;
            if (cfg.filterType == 1) filtered = bp1;
            else if (cfg.filterType == 2) filtered = hp1;
            else if (cfg.filterType == 3) {
                const float hp2 = (lp1 - (k + g) * v.ic3 - v.ic4) / (1.f + g * (g + k));
                const float bp2 = g * hp2 + v.ic3;
                const float lp2 = g * bp2 + v.ic4;
                v.ic3 = g * hp2 + bp2;
                v.ic4 = g * bp2 + lp2;
                filtered = lp2;
            }

            float vcaMod = 1.f;
            if (routes & (1ull << 22)) vcaMod *= (0.72f + 0.28f * lfo);
            if (routes & (1ull << 28)) vcaMod *= (0.55f + 0.55f * v.modEnv);
            if (routes & (1ull << 34)) vcaMod *= (0.45f + 0.65f * v.velocity);

            v.fade *= 0.985f;
            const float envAmp = v.env * (0.28f + 0.72f * v.velocity) * vcaMod;
            const float mono = activeAudio
                ? (0.24f * (filtered + toVca) * envAmp + 0.14f * toOut * (0.35f + 0.65f * v.env) + v.fade * 0.08f)
                : 0.f;
            v.lastOut = mono;
            const float spread = std::sin(v.note * 2.399f) * 0.14f * std::min(1.5f, cfg.fxWidth);
            dry[0] += mono * (1.f - spread);
            dry[1] += mono * (1.f + spread);
            v.time += 1.f / rate;
        }

        // Frutti di Mare / rhythmic stutter / repeat mode
        if (cfg.family == 7 && activeAudio) {
            const float length = float(std::max(1, cfg.division)) * 0.25f;
            const float grid = sequence * length;
            const int cell = std::max(0, int(grid));
            const int step = cell % std::max(1, cfg.steps);
            const float gate = (grid - std::floor(grid)) < float(cfg.gate) * 0.01f
                && (cfg.pattern & (1ull << std::min(31, step))) ? 1.f : 0.f;
            pulse += (gate - pulse) * std::min(1.f, 190.f / rate);
            if (cfg.source >= 0 && !repeat[0].empty()) {
                const size_t size = repeat[0].size();
                const size_t lengthSamples = std::clamp(size_t(rate * 60.f / (tempo * length)), size_t(1), size - 1);
                if (lastCell != cell) readHead = (write + size - lengthSamples) % size;
                const float weight = cfg.macro * pulse;
                for (size_t ch = 0; ch < 2; ++ch) {
                    const float captured = repeat[ch][readHead];
                    repeat[ch][write] = dry[ch];
                    dry[ch] = std::lerp(dry[ch] * pulse, captured, weight);
                }
                write = (write + 1) % size;
                readHead = (readHead + 1) % size;
                lastCell = cell;
            } else {
                for (auto& ch : dry) ch *= pulse;
            }
        }

        // Warm Tube/Tape Drive
        if (cfg.fxDrive > 0.01f) {
            const float drv = 1.f + cfg.fxDrive * 3.4f;
            const float norm = 1.f / std::tanh(drv);
            for (auto& ch : dry)
                ch = std::lerp(ch, std::tanh(ch * drv) * norm * 0.92f, 0.72f * cfg.fxDrive);
        }

        sequence += tempo / (60.f * rate);
        const float syncMult = cfg.fxDelaySync == 1 ? 0.5f : (cfg.fxDelaySync == 2 ? 0.75f : 1.0f);
        const float delayMs = std::clamp((60000.f / tempo) * syncMult, 40.f, 450.f);
        const auto wet = effects.process(dry, cfg.fxChorus * 0.65f, cfg.fxDelay * 0.60f, cfg.fxReverb * 0.75f, delayMs, 1.f);

        std::array<float, 2> mixed{ dry[0] + wet[0], dry[1] + wet[1] };
        const float mid = (mixed[0] + mixed[1]) * 0.5f;
        const float side = (mixed[0] - mixed[1]) * 0.5f * std::clamp(cfg.fxWidth, 0.f, 1.6f);
        mixed[0] = mid + side;
        mixed[1] = mid - side;

        gain += (targetGain - gain) * std::min(1.f, 175.f / rate);
        return { 0.95f * std::tanh(mixed[0] * gain), 0.95f * std::tanh(mixed[1] * gain) };
    }

private:
    static constexpr int kWtFrames = 8;
    static constexpr int kWtSize = 256;

    void buildWavetable() {
        constexpr float twoPi = 6.2831853f;
        for (int f = 0; f < kWtFrames; ++f) {
            float peak = 0.f;
            for (int i = 0; i < kWtSize; ++i) {
                const float ph = float(i) / float(kWtSize);
                float v = 0.f;
                switch (f) {
                    case 0: // Warm analog tri-sine
                        v = 0.78f * std::sin(twoPi * ph) + 0.18f * std::sin(twoPi * 2.f * ph) + 0.08f * std::sin(twoPi * 3.f * ph);
                        break;
                    case 1: // Brass Saw (bandlimited 12h)
                        for (int h = 1; h <= 12; ++h) v += std::sin(twoPi * h * ph) / float(h);
                        break;
                    case 2: // Hollow Woodwind/PWM
                        for (int h = 1; h <= 11; h += 2) v += std::sin(twoPi * h * ph) / float(h);
                        v += 0.25f * std::sin(twoPi * 2.f * ph);
                        break;
                    case 3: // Glass Bell / PPG shimmer
                        v = 0.65f * std::sin(twoPi * ph) + 0.34f * std::sin(twoPi * 3.f * ph) + 0.22f * std::sin(twoPi * 5.f * ph)
                            + 0.16f * std::sin(twoPi * 7.f * ph) + 0.12f * std::sin(twoPi * 11.f * ph);
                        break;
                    case 4: // Vocal Formant
                        v = 0.50f * std::sin(twoPi * ph) + 0.38f * std::sin(twoPi * 4.f * ph) + 0.32f * std::sin(twoPi * 5.f * ph)
                            + 0.22f * std::sin(twoPi * 9.f * ph);
                        break;
                    case 5: // Cathedral Drawbar Organ
                        v = 0.45f * std::sin(twoPi * ph) + 0.35f * std::sin(twoPi * 2.f * ph) + 0.28f * std::sin(twoPi * 3.f * ph)
                            + 0.25f * std::sin(twoPi * 4.f * ph) + 0.18f * std::sin(twoPi * 6.f * ph) + 0.15f * std::sin(twoPi * 8.f * ph);
                        break;
                    case 6: // West-Coast Wavefold
                        v = std::sin(3.4f * std::sin(twoPi * ph) + 0.45f * std::sin(twoPi * 2.f * ph));
                        break;
                    case 7: // Hyper Octave / Acid Stack
                        for (int h = 1; h <= 16; ++h) v += (std::sin(twoPi * h * ph) / std::sqrt(float(h))) * ((h % 3 == 0) ? 1.25f : 0.7f);
                        break;
                }
                wavetable[f][i] = v;
                peak = std::max(peak, std::abs(v));
            }
            if (peak > 0.001f) {
                const float inv = 0.92f / peak;
                for (float& s : wavetable[f]) s *= inv;
            }
        }
    }

    float sampleWt(float phase, float morph, float hz, float sr) const {
        const float ph = (phase - std::floor(phase)) * float(kWtSize);
        const int i0 = int(ph) & (kWtSize - 1);
        const int i1 = (i0 + 1) & (kWtSize - 1);
        const float frac = ph - std::floor(ph);
        const float mf = std::clamp(morph, 0.f, 1.f) * float(kWtFrames - 1);
        const int f0 = std::min(kWtFrames - 2, int(mf));
        const int f1 = f0 + 1;
        const float ft = mf - float(f0);
        const float s0 = std::lerp(wavetable[f0][i0], wavetable[f0][i1], frac);
        const float s1 = std::lerp(wavetable[f1][i0], wavetable[f1][i1], frac);
        const float raw = std::lerp(s0, s1, ft);
        // Gentle high-note anti-aliasing blend toward fundamental sine above 0.08 * sr
        const float nyqBlend = std::clamp((hz / sr - 0.05f) * 4.5f, 0.f, 0.85f);
        return nyqBlend > 0.f ? std::lerp(raw, std::sin(6.2831853f * (phase - std::floor(phase))), nyqBlend) : raw;
    }

    float evalWave(int mode, float phase, float morph, float hz, float sr) const {
        const float u = phase - std::floor(phase);
        switch (std::clamp(mode, 0, 6)) {
            case 0: return std::sin(6.2831853f * u);
            case 1: return tables.wave(3, u, hz, sr); // Triangle
            case 2: return tables.wave(1, u, hz, sr); // Saw
            case 3: return tables.wave(2, u, hz, sr); // Pulse
            case 4: return 0.55f * std::sin(6.2831853f * u) + 0.30f * std::sin(12.56637f * u) + 0.15f * std::sin(18.84955f * u); // Organ
            case 5: return std::sin(3.2f * std::sin(6.2831853f * u)); // Fold
            default: return sampleWt(u, morph, hz, sr); // Morphing Wavetable
        }
    }

    struct Voice {
        float hz = 220.f, targetHz = 220.f, phaseA = 0.f, phaseB = 0.f, subPhase = 0.f;
        float env = 0.f, modEnv = 0.f, velocity = 0.f, time = 0.f, fade = 0.f, lastOut = 0.f;
        float ic1 = 0.f, ic2 = 0.f, ic3 = 0.f, ic4 = 0.f;
        int note = 60, channel = 1, stage = 0;
        bool active = false, held = false;
    };

    std::array<std::array<float, kWtSize>, kWtFrames> wavetable{};
    studio::Tables tables;
    studio::Ambience effects;
    std::array<Voice, 24> voices{};
    std::array<bool, 17> pedals{};
    std::array<float, 17> bends{};
    Patch cfg;
    float rate = 48000.f, tempo = 120.f, sequence = 0.f, targetGain = 1.f, gain = 1.f, pulse = 1.f;
    float lfoPhase = 0.f, lastFreq = 0.f;
    unsigned long long routes = 0;
    std::array<std::vector<float>, 2> repeat;
    size_t write = 0, readHead = 0;
    int lastCell = -1;
};

}
