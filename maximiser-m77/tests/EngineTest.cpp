#include "Engine.h"
#include <fstream>
#include <iostream>

int main(int argc, char** argv) {
    std::ofstream report(argc > 1 ? argv[1] : "RAPPORT-TESTS.md");
    report << "# MAXIMISER M77 DSP\n\n";
    for (double rate : {44100.0, 48000.0, 96000.0, 192000.0}) {
        m77::Engine engine;
        engine.prepare(rate);
        const int latency = engine.latency();
        std::vector<float> input(16000);
        for (size_t i = 0; i < input.size(); ++i)
            input[i] = i % 127 == 0 ? 1.15f : 0.63f * std::sin(static_cast<float>(i * 4046.37 / rate));
        auto render = [&](m77::Settings settings, size_t block) {
            engine.prepare(rate);
            auto left = input;
            auto right = input;
            for (float& sample : right)
                sample *= 0.25f;
            for (size_t i = 0; i < left.size(); i += block) {
                float* audio[] {left.data() + i, right.data() + i};
                engine.process(audio, 2, static_cast<int>(std::min(block, left.size() - i)), settings);
            }
            return std::array {left, right};
        };

        m77::Settings bypass;
        bypass.bypass = true;
        auto dry = render(bypass, 63);
        for (size_t i = 0; i < input.size(); ++i) {
            if (dry[0][i] != (i < static_cast<size_t>(latency) ? 0.0f : input[i-latency]))
                return 1;
        }
        m77::Settings settings;
        settings.drive = 0.88f;
        settings.amount = {0.71f,0.71f,0.71f};
        settings.outputDb = 6.0f;
        settings.ceilingDb = -1.5f;
        std::array<std::vector<float>, 3> modes;
        for (auto mode : {m77::harmonic, m77::sonic, m77::loudness}) {
            settings.mode = mode;
            const auto wet = render(settings, 512);
            if (wet == dry || wet != render(settings, 31))
                return 2;
            for (float sample : wet[0])
                if (!std::isfinite(sample) || std::abs(sample) > m77::dbToGain(settings.ceilingDb) + 1e-6f)
                    return 3;
            if (mode == m77::loudness) {
                for (size_t i = 0; i < input.size(); ++i)
                    if (std::abs(wet[1][i] - wet[0][i] * 0.25f) > 1e-6f)
                        return 4;
            }
            modes[mode] = wet[0];
        }
        if (modes[0] == modes[1] || modes[0] == modes[2] || modes[1] == modes[2])
            return 5;

        // Quarters of a sinusoid sampled halfway between its maxima:
        // 0.8 sample peak, but 0.8 * sqrt(2) between samples.
        for (size_t i = 0; i < input.size(); ++i)
            input[i] = i % 4 < 2 ? 0.8f : -0.8f;
        m77::Settings guard;
        const auto guarded = render(guard, 53);
        const auto& left = guarded[0];
        const float analyticPeak = std::hypot(left[left.size()-2], left.back());
        if (analyticPeak > m77::dbToGain(guard.ceilingDb) + 1e-5f || analyticPeak < 0.79f)
            return 6;

        // Verify the four-phase detector on a transient-rich stereo render.
        m77::TruePeak::Kernel kernel;
        for (const auto& mode : modes) {
            m77::TruePeak detector;
            for (float sample : mode)
                if (detector.push(sample, kernel) > m77::dbToGain(settings.ceilingDb) + 1e-5f)
                    return 7;
        }
        report << "- [OK] " << rate << " Hz : trois modes distincts, rendu invariant par taille de bloc, "
               << "bypass exact avec compensation, gain stereo lie et crete vraie "
               << "(sinus analytique et transitoires mesures sur quatre phases). Latence : "
               << latency << " echantillons.\n";
    }
}
