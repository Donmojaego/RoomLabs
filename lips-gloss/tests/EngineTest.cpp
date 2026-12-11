// Vérificateur Lips Gloss : anti-clipping, NaN, DC, tailles de blocs, bypass, justesse Transpose et Robotic.
#include "engine/Gloss.h"
#include <cstdio>
#include <random>
#include <string>
using namespace gloss;
static std::vector<std::string> lines; static int fails = 0;
static void line(bool ok, const std::string& t) { lines.push_back(std::string(ok ? "[OK] " : "[ÉCHEC] ") + t); if (!ok) ++fails; }
static std::string db(float v) { char b[32]; std::snprintf(b, 32, "%.2f", 20 * std::log10(v + 1e-12f)); return b; }
// voix synthétique : impulsions glottiques filtrées (riche en harmoniques), vibrato léger
static std::vector<float> voice(int n, double sr, float f0, bool gaps) {
    std::vector<float> x(n); double ph = 0; float z1 = 0, z2 = 0;
    for (int i = 0; i < n; ++i) { const double t = i / sr; ph += f0 * (1 + .01 * std::sin(2 * M_PI * 5 * t)) / sr; float s = 0; if (ph >= 1) { ph -= 1; s = 1; }
        z1 += .25f * (s - z1); z2 += .12f * (z1 - z2); float v = (z1 - z2) * 6; if (gaps && std::fmod(t, .8) > .55) v = 0; x[i] = v; }
    float pk = 0; for (float v : x) pk = std::max(pk, std::abs(v)); for (auto& v : x) v *= .891f / pk; return x;
}
struct R { std::vector<float> l, r; float peak = 0; bool fin = true; double dc = 0; };
static R run(Settings s, const std::vector<float>& x, int block, double sr = 48000) {
    Engine e; e.prepare(2, sr); R o; o.l = x; o.r = x;
    for (size_t p = 0; p < x.size(); p += block) { const int m = int(std::min<size_t>(block, x.size() - p)); float* io[2] = {o.l.data() + p, o.r.data() + p}; e.process(io, m, s); }
    double sum = 0; for (size_t i = 0; i < x.size(); ++i) { for (float v : {o.l[i], o.r[i]}) { if (!std::isfinite(v) || (v != 0 && std::abs(v) < 1e-30f)) o.fin = false; o.peak = std::max(o.peak, std::abs(v)); } if (i > x.size() / 2) sum += o.l[i]; }
    o.dc = std::abs(sum / (x.size() / 2)); return o;
}
static float pitchOf(const std::vector<float>& y, size_t a, size_t b, double sr) {   // médiane des estimations YIN sur la fin
    PitchDetector d; d.prepare(sr); std::vector<float> f;
    for (size_t i = a; i < b; ++i) { d.push(y[i]); if ((i & 1023) == 0 && d.frequency() > 0) f.push_back(d.frequency()); }
    if (f.empty()) return 0; std::sort(f.begin(), f.end()); return f[f.size() / 2];
}
int main(int argc, char** argv) {
    const char* out = argc > 1 ? argv[1] : "RAPPORT-TESTS.md"; const double sr = 48000;
    const auto v = voice(int(sr * 5), sr, 196, true);
    std::vector<float> sv(int(sr * 3)); for (size_t i = 0; i < sv.size(); ++i) { const double t = i / sr; sv[i] = float(.5 * std::sin(2 * M_PI * 196 * t) + .2 * std::sin(2 * M_PI * 392 * t) + .1 * std::sin(2 * M_PI * 588 * t)); }   // voyelle tenue
    for (const auto& p : presets) {
        auto r = run(p.s, v, 512);
        line(r.fin, std::string(p.name) + " : aucune valeur NaN, infinie ou dénormale");
        line(r.peak <= .8913f, std::string(p.name) + " : crête " + db(r.peak) + " dBFS (≤ −1 dBFS)");
        line(r.dc < .001, std::string(p.name) + " : composante continue " + db(float(r.dc)) + " dBFS (≤ −60)");
    }
    Settings ext; ext.pitch = 24; ext.formant = 12; ext.drive = 1; ext.outputDb = 12; auto x = run(ext, v, 256);
    line(x.fin && x.peak <= .8913f, "réglages extrêmes (+24 st, formant +12, drive 100 %, sortie +12 dB) : " + db(x.peak) + " dBFS");
    auto a = run(presets[7].s, v, 1), b = run(presets[7].s, v, 61), c = run(presets[7].s, v, 4096);
    float d = 0; for (size_t i = 0; i < a.l.size(); ++i) d = std::max({d, std::abs(a.l[i] - b.l[i]), std::abs(a.l[i] - c.l[i])});
    line(d < 1e-5f, "rendu identique avec des blocs de 1, 61 et 4096 échantillons");
    { Engine e; e.prepare(2, sr); const int L = e.latency(); Settings by; by.bypass = true; auto o = run(by, v, 512); float m = 0;
      for (size_t i = L; i < v.size(); ++i) m = std::max(m, std::abs(o.l[i] - v[i - L])); line(m < 1e-6f, "contourner : entrée exacte, retardée de la latence déclarée (" + std::to_string(L) + " éch.)"); }
    { Settings s; s.pitch = 12; s.drive = 0; auto o = run(s, sv, 512); const float f = pitchOf(o.l, sv.size() / 2, sv.size(), sr);
      line(std::abs(12 * std::log2(f / 392)) < .5, "Transpose +12 : 196 Hz → " + std::to_string(int(f)) + " Hz (attendu 392 Hz)"); }
    { Settings s; s.mode = Robotic; s.robot = 0; s.drive = 0; s.glideMs = 5; s.midiNote = 64; auto o = run(s, sv, 512); const float f = pitchOf(o.l, sv.size() / 2, sv.size(), sr);
      line(std::abs(12 * std::log2(f / 329.63f)) < .6, "Robotic + note MIDI Mi 3 : 196 Hz → " + std::to_string(int(f)) + " Hz (attendu 330 Hz)"); }
    for (double q : {44100.0, 96000.0}) { auto o = run(presets[3].s, voice(int(q * 2), q, 196, true), 480, q); line(o.fin && o.peak <= .8913f, "fréquence " + std::to_string(int(q)) + " Hz : stable"); }
    FILE* f = std::fopen(out, "w"); if (!f) return 2;
    std::fprintf(f, "# Lips Gloss — rapport de tests\n\n%s\n\n", fails ? "**Résultat : ÉCHEC**" : "**Résultat : tout est OK**");
    for (auto& l : lines) std::fprintf(f, "- %s\n", l.c_str()); std::fclose(f);
    std::printf("%d tests, %d échecs\n", int(lines.size()), fails); return fails ? 1 : 0;
}
