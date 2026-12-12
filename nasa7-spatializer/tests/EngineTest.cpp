#include "engine/Width.h"
#include <array>
#include <fstream>
#include <vector>

using nasa::Engine;
using nasa::Settings;
constexpr double rate = 48000;
constexpr int count = 96000;
constexpr double pi = std::numbers::pi;

struct Out { std::vector<std::array<float, 2>> f; double peak = 0, sideRms = 0, midRms = 0, jump = 0, corr = 1, monoDelta = 0; bool valid = true; };

// Source stéréo fixe : 220 Hz à gauche, 330 Hz à droite + un centre commun à 440 Hz.
Out run(Settings s, int block, bool mono, double amp = .3, double bassHz = 0) {
    Engine e; e.prepare(rate); Out o;
    for (int off = 0; off < count; off += block) {
        const int n = std::min(block, count - off);
        e.begin(s);
        for (int i = 0; i < n; ++i) {
            const double t = (off + i) / rate;
            double c = amp * std::sin(2 * pi * 440 * t);
            float l, r;
            if (bassHz > 0) { l = float(amp * std::sin(2 * pi * bassHz * t)); r = float(amp * std::sin(2 * pi * bassHz * t + 1.2)); }
            else { l = float(c + amp * std::sin(2 * pi * 220 * t)); r = float(c + amp * std::sin(2 * pi * 330 * t)); }
            if (mono) r = l;
            e.process(l, r, mono);
            if (!o.f.empty()) o.jump = std::max({o.jump, std::abs(l - double(o.f.back()[0])), std::abs(r - double(o.f.back()[1]))});
            o.f.push_back({l, r});
            o.peak = std::max({o.peak, std::abs(double(l)), std::abs(double(r))});
            o.valid &= std::isfinite(l) && std::isfinite(r);
            if (off + i > count / 2) { o.sideRms += .25 * (l - r) * (l - r); o.midRms += .25 * (l + r) * (l + r); }
        }
    }
    o.corr = e.feedback.correlation; o.monoDelta = e.feedback.monoDelta;
    return o;
}
double ratio(const Out& o) { return std::sqrt(o.sideRms / std::max(o.midRms, 1e-12)); }

int main(int argc, char** argv) {
    std::ofstream out(argc > 1 ? argv[1] : "RAPPORT-TESTS.md");
    if (!out) return 2;
    out << "# NASA7 Spatializer — validation moteur à 48 kHz\n\n";
    bool pass = true;
    auto check = [&](bool ok, const char* text) { pass &= ok; out << "- " << (ok ? "[OK] " : "[ÉCHEC] ") << text << '\n'; };
    Settings s;
    const auto ref = run(s, 256, false);
    bool same = true;
    for (int b : {1, 61, 4096}) same &= run(s, b, false).f == ref.f;
    check(same, "Résultat identique quelle que soit la taille de bloc");
    s.width = 0; const auto mono = run(s, 256, false);
    check(ratio(mono) < 1e-3, "Width 0 % : image mono (Side nul)");
    s.width = 2; const auto wide = run(s, 256, false);
    check(ratio(wide) > 1.6 * ratio(ref), "Width 200 % : image nettement plus large");
    s.width = .5; const auto narrow = run(s, 256, false);
    check(ratio(narrow) < .7 * ratio(ref) && ratio(narrow) > .3 * ratio(ref), "Width 50 % : image resserrée");
    // Pas de mouvement périodique : la balance gauche/droite reste stable dans le temps.
    {
        double e1l = 0, e1r = 0, e2l = 0, e2r = 0;
        for (int i = 48000; i < 72000; ++i) { e1l += wide.f[i][0] * wide.f[i][0]; e1r += wide.f[i][1] * wide.f[i][1]; }
        for (int i = 72000; i < 96000; ++i) { e2l += wide.f[i][0] * wide.f[i][0]; e2r += wide.f[i][1] * wide.f[i][1]; }
        check(std::abs(e1l / e1r - e2l / e2r) < .02, "Source fixe : aucune modulation de position");
    }
    s.width = 2;
    const auto monoIn = run(s, 256, true);
    bool centred = true; for (auto& fr : monoIn.f) centred &= std::abs(fr[0] - fr[1]) < 1e-6f;
    check(centred, "Entrée mono : reste centrée même à 200 %");
    s = {}; s.width = 2; s.focus = 1;
    const auto bassFocus = run(s, 256, false, .3, 60);
    s.focus = 0; const auto bassWide = run(s, 256, false, .3, 60);
    check(ratio(bassFocus) < .75 * ratio(bassWide), "Focus : les graves ne sont pas élargis");
    s = {}; s.bypass = true;
    const auto byp = run(s, 256, false);
    Settings dry; dry.mix = 0; 
    bool exact = true;
    {
        Engine e; e.prepare(rate); e.begin(s);
        for (int i = 0; i < 2000; ++i) { float l = .5f * std::sin(i * .01f), r = .4f * std::cos(i * .013f); float a = l, b = r; e.process(l, r, false); exact &= l == a && r == b; }
    }
    check(exact, "Bypass bit-exact");
    s = {}; s.width = 2; s.center = 1; s.output = 12;
    const auto hot = run(s, 256, false, .9);
    check(hot.valid && hot.peak <= .8913, "Crête ≤ −1 dBFS même poussé");
    check(ref.jump < .12 && wide.jump < .2, "Transitions continues, sans clic");
    s = {}; s.width = 1;
    const auto r1 = run(s, 256, false);
    check(r1.corr > .2 && r1.corr <= 1, "Indicateur de corrélation cohérent");
    {
        // Signal en opposition de phase : l'indicateur doit l'annoncer.
        Engine e; e.prepare(rate); e.begin({});
        for (int i = 0; i < 48000; ++i) { float l = .3f * std::sin(i * .05f), r = -l; e.process(l, r, false); }
        check(e.feedback.correlation < -.9 && e.feedback.monoDelta < -20, "Opposition de phase détectée (compatibilité mono)");
    }
    (void)byp; (void)dry;
    out << "\nRésultat : " << (pass ? "tous les tests passent" : "au moins un test échoue") << '\n';
    return pass ? 0 : 1;
}
