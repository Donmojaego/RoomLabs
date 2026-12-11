#pragma once
// Lips Gloss — moteur vocal sans JUCE (hauteur + formants Signalsmith Stretch).
// Modes : Transpose (décalage libre), Harmonic (voix d'origine + voix transposée au demi-ton),
// Robotic (voix ramenée sur une seule note : note MIDI tenue ou note choisie, avec timbre de robot).
// Drive : saturation douce. Le chemin sec est retardé de la latence pour rester aligné.
#include "signalsmith-stretch.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <optional>
#include <vector>

namespace gloss {
enum Mode { Transpose = 0, Harmonic = 1, Robotic = 2 };

struct Settings {
    int mode = Transpose;
    float pitch = 0;       // demi-tons, −24 … +24 (Transpose, Harmonic)
    float formant = 0;     // demi-tons, −12 … +12
    float mix = 1;         // 0 … 1
    float drive = .1f;     // 0 … 1
    float robot = .4f;     // 0 … 1 : timbre robot / vocodeur (Robotic)
    int robotNote = 57;    // note visée en Robotic sans MIDI (A2 = 57)
    int midiNote = -1;     // note MIDI tenue (−1 = aucune)
    float glideMs = 30;    // vitesse d'accroche de la hauteur
    float outputDb = 0;
    bool bypass = false;
};

class PitchDetector {   // YIN simplifié sur un signal décimé par 4
public:
    void prepare(double sr) { rate = static_cast<float>(sr) / 4; ring.assign(2048, 0); pos = acc = n = 0; hz = 0; conf = 0; }
    void push(float x) {
        acc += x; if (++n < 4) return;
        ring[pos] = acc * .25f; pos = (pos + 1) & 2047; acc = 0; n = 0;
        if (++count >= 64) { count = 0; analyse(); }
    }
    float frequency() const { return conf > .5f ? hz : 0; }
private:
    void analyse() {
        constexpr int W = 384;
        std::array<float, W + 260> x{};
        for (int i = 0; i < W + 260; ++i) x[i] = ring[(pos - (W + 260) + i + 4096) & 2047];
        float e = 0; for (int i = 0; i < W; ++i) e += x[i] * x[i];
        if (e < W * 1e-6f) { conf = 0; return; }
        const int lo = std::max(2, static_cast<int>(rate / 900)), hi = std::min(259, static_cast<int>(rate / 60));
        std::array<float, 260> d{}; float run = 0; int best = -1;
        for (int t = 1; t <= hi; ++t) {
            float s = 0; for (int i = 0; i < W; ++i) { const float q = x[i] - x[i + t]; s += q * q; }
            run += s; d[t] = run > 0 ? s * t / run : 1;
            if (t >= lo && best < 0 && d[t] < .15f && d[t] < d[t - 1]) { /* on attend le creux */ }
        }
        float bestV = 1;
        for (int t = lo; t <= hi; ++t) if (d[t] < .2f && d[t] <= d[t - 1] && (t == hi || d[t] <= d[t + 1])) { best = t; bestV = d[t]; break; }
        if (best < 0) { for (int t = lo; t <= hi; ++t) if (d[t] < bestV) { bestV = d[t]; best = t; } }
        if (best < 0 || bestV > .35f) { conf = 0; return; }
        const float a = d[best - 1], b = d[best], c = best < hi ? d[best + 1] : b, den = a - 2 * b + c;
        const float t = best + (std::abs(den) > 1e-9f ? .5f * (a - c) / den : 0);
        hz = rate / t; conf = 1 - bestV;
    }
    std::vector<float> ring; int pos = 0, n = 0, count = 0; float acc = 0, rate = 12000, hz = 0, conf = 0;
};

class Engine {
public:
    static constexpr int quantum = 64;
    void prepare(int channelCount, double sampleRate) {
        channels = std::clamp(channelCount, 1, 2); sr = static_cast<float>(sampleRate);
        stretch.emplace(0x4c475353);
        stretch->configure(channels, static_cast<int>(sampleRate * 0.08), static_cast<int>(sampleRate * 0.01), true);
        delay = stretch->inputLatency() + stretch->outputLatency() + quantum;
        for (auto& c : dryDelay) c.assign(static_cast<size_t>(delay), 0);
        k = 1 - std::exp(-1 / (0.02f * sr));
        detector.prepare(sampleRate);
        reset();
    }
    void reset() {
        if (delay == 0) return;
        stretch->reset(); detector.prepare(sr);
        for (auto& c : dryDelay) std::fill(c.begin(), c.end(), 0.0f);
        in = {}; wet = {}; frame = di = 0; shift = formant = blend = harm = drive = robot = 0; gain = 1; ring = 0; carrier = 220;
        for (auto& d : dc) d = {};
    }
    int latency() const { return delay; }
    float detected() const { return detector.frequency(); }
    float targetShift() const { return shift; }

    void process(float* const* audio, int count, const Settings& t) {
        if (delay == 0) return;
        const float tGain = t.bypass ? 1.0f : std::pow(10.0f, t.outputDb / 20);
        const bool neutral = t.mode == Transpose && t.pitch == 0 && t.formant == 0 && t.midiNote < 0;
        const float tBlend = t.bypass || neutral ? 0.0f : (t.mode == Harmonic ? 1.0f : t.mix);
        const float tHarm = !t.bypass && t.mode == Harmonic ? t.mix : 0.0f;
        const float tDrive = t.bypass ? 0.0f : t.drive, tRobot = !t.bypass && t.mode == Robotic ? t.robot : 0.0f;
        const float glide = 1 - std::exp(-1 / (std::max(1.0f, t.glideMs) * .001f * sr / quantum));
        for (int i = 0; i < count; ++i) {
            blend += k * (tBlend - blend); harm += k * (tHarm - harm); gain += k * (tGain - gain);
            drive += k * (tDrive - drive); robot += k * (tRobot - robot);
            float mono = 0; for (int c = 0; c < channels; ++c) mono += audio[c][i]; detector.push(mono / channels);
            ring += carrier / sr; if (ring >= 1) ring -= 1;
            const float rm = std::sin(6.2831853f * ring);
            for (int c = 0; c < channels; ++c) {
                auto& slot = dryDelay[c][di]; const float dry = slot;
                slot = in[c][frame] = audio[c][i];
                float w = wet[c][frame];
                w = w * (1 - robot) + w * rm * 1.6f * robot;                       // timbre robot (modulation en anneau)
                float y = harm > 0.0001f ? (dry + w * harm) / (1 + .6f * harm)    // Harmonic : deux voix
                                         : dry + (w - dry) * blend;
                if (t.bypass && blend < 1e-6f && std::abs(gain - 1) < 1e-6f && drive < 1e-6f) { audio[c][i] = dry; continue; }   // contourné : sec aligné, exact
                if (drive > .0001f) { const float g = 1 + drive * 7; y = y * (1 - drive) + drive * std::tanh(g * y) / std::sqrt(g); }
                y *= gain;
                { auto& d = dc[c]; const float v = y - d.x + .9995f * d.y; d.x = y; d.y = v; y = v; }
                const float m = std::abs(y); if (m > .7f) y = std::copysign(.7f + .19f * std::tanh((m - .7f) / .19f), y);
                if (std::abs(y) < 1e-20f) y = 0;
                audio[c][i] = y;
            }
            if (++di == delay) di = 0;
            if (++frame == quantum) {
                float target = t.pitch;
                if (t.mode == Harmonic) target = std::round(t.pitch);
                if (t.mode == Transpose && t.midiNote >= 0) target = static_cast<float>(std::clamp(t.midiNote - 60, -24, 24));
                if (t.mode == Robotic) {
                    const int note = t.midiNote >= 0 ? t.midiNote : t.robotNote;
                    carrier = 440.0f * std::pow(2.0f, (note - 69) / 12.0f);
                    const float f0 = detector.frequency();
                    target = f0 > 0 ? std::clamp(12 * std::log2(carrier / f0), -24.0f, 24.0f) : shift;
                }
                shift += glide * (target - shift); formant += glide * (t.formant - formant);
                stretch->setTransposeSemitones(shift); stretch->setFormantSemitones(formant);
                stretch->process(in, quantum, wet, quantum);
                frame = 0;
            }
        }
    }
private:
    struct Dc { float x = 0, y = 0; };
    std::optional<signalsmith::stretch::SignalsmithStretch<float>> stretch;
    std::array<std::array<float, quantum>, 2> in {}, wet {};
    std::array<std::vector<float>, 2> dryDelay; std::array<Dc, 2> dc;
    PitchDetector detector;
    int channels = 2, delay = 0, frame = 0, di = 0; float sr = 48000, k = .001f;
    float shift = 0, formant = 0, blend = 0, harm = 0, drive = 0, robot = 0, gain = 1, ring = 0, carrier = 220;
};

struct Preset { const char* name; Settings s; };
inline const std::array<Preset, 12> presets {{
    {"Gloss naturel",         {Transpose, 0, 0, 1, .10f, .4f, 57, -1, 30, 0}},
    {"Petite voix",           {Transpose, 5, 4, 1, .08f, .4f, 57, -1, 30, 0}},
    {"Grosse voix",           {Transpose, -5, -4, 1, .12f, .4f, 57, -1, 30, 0}},
    {"Chipmunk",              {Transpose, 12, 7, 1, .05f, .4f, 57, -1, 20, 0}},
    {"Monstre",               {Transpose, -12, -8, 1, .25f, .4f, 57, -1, 30, 0}},
    {"Formant seul aigu",     {Transpose, 0, 6, 1, .08f, .4f, 57, -1, 30, 0}},
    {"Formant seul grave",    {Transpose, 0, -6, 1, .10f, .4f, 57, -1, 30, 0}},
    {"Tierce",                {Harmonic, 4, 0, .7f, .10f, .4f, 57, -1, 30, 0}},
    {"Quinte",                {Harmonic, 7, 0, .7f, .10f, .4f, 57, -1, 30, 0}},
    {"Octave basse",          {Harmonic, -12, 0, .6f, .15f, .4f, 57, -1, 30, 0}},
    {"Robot La",              {Robotic, 0, 0, 1, .15f, .45f, 57, -1, 5, 0}},
    {"Vocodeur grave",        {Robotic, 0, -3, 1, .25f, .7f, 45, -1, 5, 0}},
}};
} // namespace gloss
