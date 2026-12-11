#include "Engine.h"
#include <fstream>
#include <iostream>

int main(int argc, char** argv) {
    std::ofstream report(argc > 1 ? argv[1] : "RAPPORT-TESTS.md");
    report << "# Cassette Player DSP\n\n";
    for (double rate : {44100.0, 48000.0, 96000.0, 192000.0}) {
        for (bool vinyl : {false, true}) {
            cassette::Settings settings;
            settings.vinyl = vinyl;
            std::vector<float> input(8192);
            for (size_t i = 0; i < input.size(); ++i)
                input[i] = 0.37f * std::sin(static_cast<float>(i * 2764.6 / rate));
            auto render = [&](cassette::Settings params, size_t block) {
                cassette::Engine engine;
                engine.prepare(rate);
                auto left = input;
                auto right = input;
                for (size_t i = 0; i < left.size(); i += block) {
                    float* channels[] {left.data() + i, right.data() + i};
                    engine.process(channels, 2, static_cast<int>(std::min(block, left.size() - i)), params);
                }
                return left;
            };
            const auto nominal = render(settings, 512);
            if (nominal == input || nominal != render(settings, 31))
                return 1;
            settings.value.fill(1);
            const auto extreme = render(settings, 128);
            for (float sample : extreme) {
                if (!std::isfinite(sample) || std::abs(sample) > 4)
                    return 2;
            }
            settings.bypass = true;
            if (render(settings, 511) != input)
                return 3;
            settings.bypass = false;
            settings.value[cassette::mix] = 0;
            if (render(settings, 64) != input)
                return 4;
            report << "- OK " << (vinyl ? "Vinyl" : "Tape") << " / " << rate
                   << " Hz: effect, block invariance, finite extremes, exact bypass and dry.\n";
        }
    }
}
