// Vérificateur X-Ray Crystalizer : anti-clipping, NaN, DC, tailles de blocs, bypass, réinjection bornée.
#include "engine/Crystal.h"
#include <cstdio>
#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif
#include <random>
#include <string>
#include <vector>
using namespace xray;
static std::vector<std::string> lines; static int fails = 0;
static void line(bool ok, const std::string& t) { lines.push_back(std::string(ok ? "[OK] " : "[ÉCHEC] ") + t); if (!ok) ++fails; }
static std::vector<float> signal(int n, double sr, int kind) {
    std::vector<float> x(n); std::mt19937 rng(7); std::normal_distribution<float> g(0, .3f);
    for (int i = 0; i < n; ++i) {
        const double t = i / sr;
        float v = kind == 0 ? float(std::sin(2 * M_PI * 220 * t)) : kind == 1 ? g(rng) : float(std::sin(2 * M_PI * 440 * t) * (std::fmod(t, .5) < .12 ? 1 : 0));
        x[i] = std::clamp(v, -1.0f, 1.0f) * .891f;
    }
    return x;
}
struct Res { float peak = 0, dc = 0; bool finite = true; std::vector<float> l, r; };
static Res run(const Settings& s, int kind, int block, double sr = 48000, int seconds = 6) {
    Engine e; e.prepare(2, sr); const int n = int(sr * seconds); auto x = signal(n, sr, kind);
    Res res; res.l = x; res.r = x; double sum = 0;
    for (int p = 0; p < n; p += block) { const int m = std::min(block, n - p); float* io[2] = {res.l.data() + p, res.r.data() + p}; e.process(io, m, s); }
    for (int i = 0; i < n; ++i) for (float v : {res.l[i], res.r[i]}) { if (!std::isfinite(v) || (v != 0 && std::abs(v) < 1e-30f)) res.finite = false; res.peak = std::max(res.peak, std::abs(v)); }
    for (int i = n / 2; i < n; ++i) sum += res.l[i]; res.dc = float(std::abs(sum / (n / 2)));
    return res;
}
int main(int argc, char** argv) {
    const char* out = argc > 1 ? argv[1] : "RAPPORT-TESTS.md";
    for (const auto& p : presets) for (int k = 0; k < 3; ++k) {
        auto r = run(p.s, k, 512, 48000, 16);
        line(r.finite, std::string(p.name) + " · signal " + std::to_string(k) + " : aucune valeur NaN, infinie ou dénormale");
        line(r.peak <= 0.8913f, std::string(p.name) + " · signal " + std::to_string(k) + " : crête " + std::to_string(20 * std::log10(r.peak + 1e-12f)).substr(0, 6) + " dBFS (≤ −1 dBFS)");
        line(r.dc < 0.001f, std::string(p.name) + " · signal " + std::to_string(k) + " : composante continue " + std::to_string(20 * std::log10(r.dc + 1e-12f)).substr(0, 6) + " dBFS (≤ −60)");
    }
    Settings worst; worst.feedback = .95f; worst.mix = 1; worst.pitch = 24; worst.spliceMs = 20; worst.outputDb = 12;
    auto w = run(worst, 1, 256); line(w.finite && w.peak <= 0.8913f, "réglages extrêmes (réinjection 95 %, +24 st, sortie +12 dB) : stable et ≤ −1 dBFS");
    auto a = run(presets[1].s, 0, 1, 48000, 2), b = run(presets[1].s, 0, 61, 48000, 2), c = run(presets[1].s, 0, 4096, 48000, 2);
    float d = 0; for (size_t i = 0; i < a.l.size(); ++i) d = std::max({d, std::abs(a.l[i] - b.l[i]), std::abs(a.l[i] - c.l[i])});
    line(d < 1e-6f, "rendu identique avec des blocs de 1, 61 et 4096 échantillons");
    Settings by = presets[0].s; by.bypass = true; auto z = run(by, 0, 512, 48000, 1); auto x = signal(48000, 48000, 0);
    float e = 0; for (size_t i = 0; i < x.size(); ++i) e = std::max(e, std::abs(z.l[i] - x[i])); line(e < 1e-6f, "contourner : sortie identique à l'entrée");
    for (double sr : {44100.0, 96000.0, 192000.0}) { auto q = run(presets[2].s, 0, 480, sr, 2); line(q.finite && q.peak <= 0.8913f, "fréquence " + std::to_string(int(sr)) + " Hz : stable"); }
    FILE* f = std::fopen(out, "w"); if (!f) return 2;
    std::fprintf(f, "# X-Ray Crystalizer — rapport de tests\n\n%s\n\n", fails ? "**Résultat : ÉCHEC**" : "**Résultat : tout est OK**");
    for (auto& l : lines) std::fprintf(f, "- %s\n", l.c_str()); std::fclose(f);
    std::printf("%d tests, %d échecs\n", int(lines.size()), fails); return fails ? 1 : 0;
}
