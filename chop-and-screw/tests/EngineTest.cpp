#include "engine/Voice.h"
#include <fstream>
#include <iostream>
#include <numbers>
#include <span>

namespace {
constexpr int rate = 48000;
constexpr int samples = rate * 2;
constexpr float frequency = 220;

std::vector<float> signal() {
    std::vector<float> audio(samples);
    for (int i = 0; i < samples; ++i)
        audio[i] = 0.25f * static_cast<float>(std::sin(2 * std::numbers::pi * frequency * i / rate));
    return audio;
}

std::vector<float> realtime(int block, const chop::Tone& tone, int channels) {
    chop::Voice voice;
    voice.prepare(channels, rate);
    auto left = signal(), right = left;
    for (int i = 0; i < samples; i += block) {
        float* audio[] {left.data() + i, right.data() + i};
        voice.process(audio, std::min(block, samples - i), tone);
    }
    return left;
}

double measure(std::span<const float> audio, double expected) {
    std::vector<double> windowed(audio.size());
    for (size_t i = 0; i < audio.size(); ++i)
        windowed[i] = audio[i] * (0.5 - 0.5 * std::cos(2 * std::numbers::pi * i / audio.size()));
    double peak = 0, dominant = 0;
    for (int frequencyBin = static_cast<int>(expected * 0.7); frequencyBin <= expected * 1.3; ++frequencyBin) {
        const auto angle = 2 * std::numbers::pi * frequencyBin / rate;
        const auto cosine = std::cos(angle), sine = std::sin(angle);
        double x = 1, y = 0, real = 0, imag = 0;
        for (const auto sample : windowed) {
            real += sample * x;
            imag += sample * y;
            const auto next = x * cosine - y * sine;
            y = x * sine + y * cosine;
            x = next;
        }
        const auto energy = real * real + imag * imag;
        if (energy > peak) {
            peak = energy;
            dominant = frequencyBin;
        }
    }
    return dominant;
}

bool healthy(const std::vector<float>& audio) {
    return std::all_of(audio.begin(), audio.end(), [](float v) {
        return std::isfinite(v) && std::abs(v) < 0.891251f && std::fpclassify(v) != FP_SUBNORMAL;
    });
}
}

int main(int argc, char** argv) {
    std::ofstream report(argc > 1 ? argv[1] : "RAPPORT-TESTS.md");
    if (!report) return 2;
    report << "# Chop & Screw — moteur, 48 kHz\n\n";
    bool ok = true;
    auto check = [&](bool result, const char* label) {
        ok &= result;
        report << "- " << (result ? "[OK] " : "[ÉCHEC] ") << label << '\n';
    };
    chop::Voice voice;
    voice.prepare(1, rate);
    report << "Latence déclarée : " << voice.latency() << " échantillons.\n\n";
    const auto dry = realtime(61, {}, 1), input = signal();
    check(std::equal(input.begin(), input.end() - voice.latency(), dry.begin() + voice.latency()),
          "Réglage neutre et alignement exact du chemin sec");
    for (const int semitones : {-24, -12, 12, 24}) {
        chop::Tone tone;
        tone.pitch = static_cast<float>(semitones);
        const auto wet = realtime(256, tone, 1);
        const auto expected = frequency * std::exp2(semitones / 12.0);
        const auto observed = measure(std::span(wet).last(rate), expected);
        report << "\nTransposition " << semitones << " st : " << observed << " Hz mesurés, " << expected << " Hz attendus.\n";
        check(std::abs(observed - expected) < expected * 0.03 + 1, "Justesse de la transposition");
        check(wet.size() == input.size() && healthy(wet), "Même nombre de trames et niveaux finis");
    }
    chop::Tone tone;
    tone.pitch = -7;
    tone.formant = 3;
    for (int channels : {1, 2}) {
        const auto baseline = realtime(1, tone, channels);
        for (int block : {61, 256, 4096})
            check(realtime(block, tone, channels) == baseline, "Rendu identique selon la taille de bloc");
    }
    tone.pitch = 0;
    const auto formants = realtime(61, tone, 1);
    check(std::abs(measure(std::span(formants).last(rate), frequency) - frequency) < 3,
          "La fondamentale reste stable avec le formant seul");
    std::vector<float> stretched(samples * 3 / 2);
    const float* original[] {input.data()};
    float* destination[] {stretched.data()};
    check(chop::renderFile(original, samples, destination, static_cast<int>(stretched.size()), 1, rate, {}),
          "Rendu hors ligne à 150 % de durée");
    check(std::abs(measure(std::span(stretched).subspan(rate, rate), frequency) - frequency) < 3 && healthy(stretched),
          "La hauteur reste stable quand la durée change");
    return ok ? 0 : 1;
}
