#include "Engine.h"
#include <cmath>
#include <fstream>

int main(int argc, char** argv) {
    static_assert(spaghetti::compatible(0, 0) && spaghetti::compatible(3, 3));
    static_assert(!spaghetti::compatible(0, 5) && !spaghetti::compatible(4, 2));
    std::ofstream report(argc > 1 ? argv[1] : "RAPPORT-TESTS.md");
    report << "# Spaghetti 7 DSP 0.2.1\n\n";
    spaghetti::Engine engine;

    for (float rate : { 44100.f, 48000.f, 96000.f }) {
        engine.prepare(rate);
        for (int family = 0; family < 8; ++family) {
            engine.reset();
            spaghetti::Patch patch;
            patch.family = family;
            patch.oscA = family % 7;
            patch.oscB = 6; // Morphing Wavetable
            patch.wtMorph = 0.1f * family;
            patch.filterType = family % 4;
            patch.fxDrive = 0.25f;
            patch.fxChorus = 0.30f;
            patch.fxDelay = 0.25f;
            patch.fxReverb = 0.30f;
            engine.configure(patch, 120.f, 0.f, true, true, 0.78f, (1ull << 1) | (1ull << 27));
            engine.noteOn(48, 1, 0.85f);
            float peak = 0.f;
            for (int i = 0; i < int(rate); ++i) {
                const auto audio = engine.tick();
                if (!std::isfinite(audio[0]) || !std::isfinite(audio[1])) return 1;
                peak = std::max({ peak, std::abs(audio[0]), std::abs(audio[1]) });
            }
            if (peak < 0.01f || peak > 0.892f) return 2;

            engine.configure(patch, 120.f, 0.f, false, false, 0.78f, 0);
            std::array<float, 2> end{};
            for (int i = 0; i < int(rate / 4); ++i) end = engine.tick();
            if (std::abs(end[0]) > 1.e-4f || std::abs(end[1]) > 1.e-4f) return 3;
            report << "- " << rate << " Hz, family " << family << ", peak " << peak << "\n";
        }

        // Verify wavetable morph changes waveform spectrum smoothly
        engine.reset();
        const float w0 = engine.displayWave(6, 0.0f, 0.17f);
        const float w7 = engine.displayWave(6, 1.0f, 0.17f);
        if (std::abs(w0 - w7) < 0.02f) return 8;

        // Verify ADSR attack/sustain response and sustain reset / allOff
        engine.reset();
        spaghetti::Patch envPatch;
        envPatch.attack = 0.004f;
        envPatch.decay = 0.12f;
        envPatch.sustain = 0.6f;
        envPatch.release = 0.05f;
        engine.configure(envPatch, 120.f, 0.f, true, true, 0.75f, 2);
        engine.noteOn(48, 1, 0.85f);
        engine.sustain(1, true);
        engine.noteOff(48, 1);
        auto peakOver = [&](int samples) {
            float peak = 0.f;
            while (samples-- > 0) {
                const auto pair = engine.tick();
                peak = std::max({ peak, std::abs(pair[0]), std::abs(pair[1]) });
            }
            return peak;
        };
        if (peakOver(int(rate / 2)) < 0.01f) return 4;
        engine.resetControllers(1);
        peakOver(int(rate * 2));
        if (peakOver(int(rate / 4)) > 0.0005f) return 5;

        engine.noteOn(48, 1, 0.85f);
        engine.noteOn(64, 2, 0.75f);
        if (peakOver(int(rate / 4)) < 0.01f) return 6;
        engine.releaseAll(true);
        peakOver(int(rate * 2));
        if (peakOver(int(rate / 4)) > 0.0005f) return 7;
        report << "- " << rate << " Hz, wavetable morph, ADSR, sustain reset and MIDI panic passed\n";
    }
    return 0;
}
