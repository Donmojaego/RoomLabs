#include "engine/ZigZag.h"
#include <fstream>
#include <iostream>
#include <vector>

using namespace zigzag;
constexpr double rate = 48000;
constexpr int count = 96000;

struct Render {
    std::vector<float> audio;
    double peak = 0, jump = 0, dc = 0, energy = 0;
    bool clean = true;
};

Render render(Settings s, int block, bool mono, bool transitions = false) {
    Engine engine;
    engine.prepare(rate);
    Render result;
    result.audio.reserve(count * 2);
    Transport t;
    t.hasPpq = true;
    t.hasBar = true;
    for (int i = 0; i < count;) {
        const auto size = std::min({block, count - i, i < count / 2 ? count / 2 - i : count});
        t.ppq = i * 2 / rate;
        if (transitions && i == count / 2) {
            s.mode = Mode::pingPong;
            s.phase = 240;
            s.bypass = true;
        }
        engine.begin(s, t, size, false);
        for (int j = 0; j < size; ++j) {
            const auto time = (i + j) / rate;
            float l = static_cast<float>(std::sin(time * 220 * 2 * std::numbers::pi));
            float r = mono ? l : static_cast<float>(std::cos(time * 220 * 2 * std::numbers::pi));
            engine.process(l, r);
            if (i + j > 0) {
                result.jump = std::max({result.jump, std::abs(l - double(result.audio[result.audio.size() - 2])),
                                                      std::abs(r - double(result.audio.back()))});
            }
            result.clean &= std::isfinite(l) && std::isfinite(r)
                && std::fpclassify(l) != FP_SUBNORMAL && std::fpclassify(r) != FP_SUBNORMAL;
            result.peak = std::max({result.peak, std::abs(double(l)), std::abs(double(r))});
            result.dc += l + r;
            result.energy += l*l + r*r;
            result.audio.push_back(l);
            result.audio.push_back(r);
        }
        i += size;
    }
    result.dc = std::abs(result.dc / (count * 2));
    return result;
}

bool transportCheck() {
    Settings s;
    Transport t;
    Engine engine;
    engine.prepare(rate);
    t.hasPpq = true;
    engine.begin(s, t, 4800, false);
    auto advance = [&](int n) {
        while (n-- > 0) {
            float l = 0, r = 0;
            engine.process(l, r);
        }
        return engine.feedback.progress;
    };
    const auto before = advance(4800);
    t.bpm = 90;
    t.ppq = 0.2;
    engine.begin(s, t, 1, false);
    const auto after = advance(1);
    t.ppq = 2.5;
    engine.begin(s, t, 1, false);
    const auto seek = advance(1);
    t.playing = false;
    engine.begin(s, t, 500, false);
    const auto stop = advance(500);
    s.sync = false;
    engine.begin(s, t, 500, false);
    const auto free = advance(500);
    return std::abs(before - after) < 0.0001 && std::abs(seek - 0.5) < 1e-8
        && std::abs(stop - seek) < 0.0001 && (free - stop) > 0.01;
}

bool directionAndRepeatCheck() {
    Settings s;
    s.sync = false;
    s.mode = Mode::orbit180;
    s.repeats = 1;
    Engine forward, backward;
    forward.prepare(rate);
    backward.prepare(rate);
    forward.begin(s, {}, 48000, false);
    s.direction = 1;
    backward.begin(s, {}, 48000, false);
    for (int i = 0; i < 48000; ++i) {
        float l = 0.5f, r = l;
        forward.process(l, r);
        float backL = 0.5f, backR = backL;
        backward.process(backL, backR);
        if (std::abs(l - backR) > 1e-6 || std::abs(r - backL) > 1e-6)
            return false;
    }
    return forward.feedback.pan > 0.99 && backward.feedback.pan < -0.99
        && forward.feedback.step == 0 && forward.feedback.progress > 0.99;
}

bool barResetCheck() {
    Settings s;
    s.barReset = true;
    s.division = 5;
    Transport t;
    t.hasPpq = true;
    t.hasBar = true;
    t.ppq = 3.75;
    Engine engine;
    engine.prepare(rate);
    engine.begin(s, t, 6400, false);
    for (int i = 0; i < 6400; ++i) {
        float l = 0, r = 0;
        engine.process(l, r);
    }
    const auto expected = (t.ppq + 6400 * 2 / rate - 4) / 8;
    return std::abs(engine.feedback.progress - expected) < 1e-5;
}

int main(int argc, char** argv) {
    std::ofstream file(argc > 1 ? argv[1] : "RAPPORT-TESTS.md");
    if (!file) return 2;
    file << "# ZigZag — essais du moteur à 48 kHz\n\n";
    bool pass = true;
    auto check = [&](bool ok, const char* label) {
        pass &= ok;
        file << "- " << (ok ? "[OK] " : "[ÉCHEC] ") << label << '\n';
    };
    Settings s;
    Transport t;
    constexpr std::array expected {0.25, 0.5, 1.0, 0.75, 2.0, 4.0};
    for (int i = 0; i < 6; ++i) {
        s.division = i;
        check(duration(s, t) == expected[i], "Division synchronisée à 120 BPM en 4/4");
    }
    t.beatsPerBar = 2.5;
    s.division = 4;
    check(duration(s, t) == 1.25, "Mesure 5/8");
    s.sync = false;
    s.halfSecond = true;
    s.seconds = 2;
    check(duration(s, t) == 0.5, "Durée fixe 0,5 s");
    check(transportCheck(), "Tempo continu, saut, arrêt de la synchro et poursuite en temps libre");
    check(directionAndRepeatCheck(), "Inversion des canaux et arrêt de l’orbite au terme d’une répétition");
    check(barResetCheck(), "Recalage au passage de mesure à l’intérieur d’un bloc");
    s = {};
    constexpr std::array modeNames {"Auto Pan", "Ping-Pong", "ZigZag", "Aléatoire", "Orbite 180°", "Orbite 360°"};
    double minRms = 1, maxRms = 0;
    for (int mode = 0; mode < 6; ++mode) {
        s.mode = static_cast<Mode>(mode);
        file << "\n## " << modeNames[mode] << "\n\n";
        for (const bool mono : {false, true}) {
            const auto base = render(s, 1, mono);
            bool same = true;
            for (const int block : {61, 256, 4096})
                same &= render(s, block, mono).audio == base.audio;
            check(same, mono ? "Mono vers stéréo, rendu identique pour 1, 61, 256 et 4096 échantillons" :
                               "Stéréo, rendu identique pour 1, 61, 256 et 4096 échantillons");
            check(base.clean && base.peak <= 0.891251 && base.dc <= 0.001 && base.jump < 0.05,
                  "Niveaux finis, crête ≤ −1 dBFS, DC ≤ −60 dBFS et transitions continues");
            if (!mono) {
                const auto rms = std::sqrt(base.energy / (count * 2));
                minRms = std::min(minRms, rms);
                maxRms = std::max(maxRms, rms);
            }
        }
    }
    check(20 * std::log10(maxRms / minRms) <= 3, "Écart RMS ≤ 3 dB entre modes par défaut (signal stéréo)");
    check(render(s, 256, true, true).jump < 0.05, "Continuité pendant changement de mode, phase et bypass");
    s.mode = Mode::random;
    const auto randomA = render(s, 61, false).audio;
    ++s.seed;
    check(render(s, 61, false).audio != randomA, "Une autre graine change la séquence aléatoire");
    std::cout << (pass ? "Tests DSP réussis\n" : "Échec des tests DSP\n");
    return pass ? 0 : 1;
}
