#include "engine/Spatial.h"
#include <fstream>
#include <vector>

using nasa::Engine;
using nasa::Mode;
using nasa::Settings;
using nasa::Transport;
constexpr int count = 96000;
constexpr double rate = 48000;

struct Render {
    std::vector<std::array<float, 2>> frames;
    double peak = 0, minPan = 1, maxPan = -1, dc = 0, jump = 0;
    bool valid = true;
};

Render render(Settings settings, int block, bool mono) {
    Engine engine;
    engine.prepare(rate);
    Transport t;
    t.validTempo = t.hasPpq = true;
    Render result;
    result.frames.reserve(count);
    for (int offset = 0; offset < count; offset += block) {
        const auto size = std::min(block, count - offset);
        t.ppq = offset * 2 / rate;
        engine.begin(settings, t, size);
        for (int i = 0; i < size; ++i) {
            const auto time = (offset + i) / rate;
            float l = .7f * static_cast<float>(std::sin(2 * std::numbers::pi * 220 * time));
            float r = mono ? l : .7f * static_cast<float>(std::cos(2 * std::numbers::pi * 330 * time));
            engine.process(l, r, mono);
            if (!result.frames.empty()) {
                const auto& prior = result.frames.back();
                result.jump = std::max({result.jump, std::abs(l - double(prior[0])), std::abs(r - double(prior[1]))});
            }
            result.frames.push_back({l, r});
            result.peak = std::max({result.peak, std::abs(double(l)), std::abs(double(r))});
            result.valid &= std::isfinite(l) && std::isfinite(r) && std::fpclassify(l) != FP_SUBNORMAL && std::fpclassify(r) != FP_SUBNORMAL;
            result.dc += l + r;
            result.minPan = std::min(result.minPan, engine.feedback.pan);
            result.maxPan = std::max(result.maxPan, engine.feedback.pan);
        }
    }
    result.dc = std::abs(result.dc / (2 * count));
    return result;
}

int main(int argc, char** argv) {
    std::ofstream out(argc > 1 ? argv[1] : "RAPPORT-TESTS.md");
    if (!out) return 2;
    out << "# NASA7 Spatializer — validation moteur à 48 kHz\n\n";
    bool pass = true;
    auto check = [&](bool ok, const char* text) {
        pass &= ok;
        out << "- " << (ok ? "[OK] " : "[ÉCHEC] ") << text << '\n';
    };
    constexpr std::array names {"Arc 180°", "Orbite 360°", "Ping-pong", "Aléatoire", "Manuel"};
    Settings settings;
    settings.sync = true;
    settings.division = 2;
    for (int mode = 0; mode < 5; ++mode) {
        settings.mode = static_cast<Mode>(mode);
        out << "\n## " << names[mode] << "\n\n";
        for (bool mono : {false, true}) {
            const auto base = render(settings, 1, mono);
            bool same = true;
            for (int block : {61, 256, 4096}) same &= base.frames == render(settings, block, mono).frames;
            check(same, mono ? "Mono vers stéréo, résultat invariant par taille de bloc" : "Stéréo, résultat invariant par taille de bloc");
            check(base.valid && base.peak <= .891251 && base.dc <= .001 && base.jump < .055,
                  "Niveaux finis, crête ≤ −1 dBFS, DC ≤ −60 dBFS et transitions continues");
            if (mode < 3) check(base.minPan < -.85 && base.maxPan > .85, "Excursion audible aux deux extrémités");
        }
    }
    settings.width = 0;
    const auto centred = render(settings, 256, false);
    check(std::all_of(centred.frames.end() - 3000, centred.frames.end(), [](const auto& frame) {
        return std::abs(frame[0] - frame[1]) < 1e-6f;
    }), "Largeur nulle : convergence vers le centre");
    settings.mode = Mode::orbit;
    settings.width = 1;
    settings.depth = 0;
    const auto flat = render(settings, 61, true);
    settings.depth = 1;
    check(render(settings, 61, true).frames != flat.frames, "La profondeur agit sur l’audio");
    Engine engine;
    engine.prepare(rate);
    engine.begin(settings, {}, 256);
    check(engine.feedback.bpm == 0, "Retour à la vitesse libre sans tempo DAW");
    check(nasa::beats(0, 4) == .5 && nasa::beats(3, 3.5) == 3.5 && nasa::beats(5, 3.5) == 14,
          "Divisions musicales et signature 7/8");
    return pass ? 0 : 1;
}
