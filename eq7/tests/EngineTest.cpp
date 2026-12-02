// Tests du moteur EQ7 (sans JUCE)
#include "engine/EqEngine.h"
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>
using namespace eq7;
static int fails = 0; static std::string rep;
static void line (bool ok, const std::string& s) { std::printf ("%s %s\n", ok ? "OK  " : "FAIL", s.c_str()); rep += std::string ("- [") + (ok ? "OK" : "ÉCHEC") + "] " + s + "\n"; if (! ok) ++fails; }
static const double fs = 48000;
static Params defaults() { Params p; const float f[7] = { 80, 200, 500, 1000, 2500, 6000, 12000 }; for (int i = 0; i < 7; ++i) { p.b[(size_t) i].use = true; p.b[(size_t) i].freq = f[i]; } return p; }
// gain mesuré (dB) d'un sinus après passage dans le moteur
static double gainAt (const Params& p, double hz, float amp = 0.25f, double* rightDb = nullptr, bool mono = true)
{
    Engine e; e.prepare (fs); e.setParams (p); e.reset();
    const int n = (int) fs; std::vector<float> l ((size_t) n), r ((size_t) n);
    for (int i = 0; i < n; ++i) { l[(size_t) i] = amp * (float) std::sin (2 * 3.14159265358979323846 * hz * i / fs); r[(size_t) i] = mono ? l[(size_t) i] : -l[(size_t) i]; }
    for (int o = 0; o < n; o += 512) e.process (l.data() + o, r.data() + o, std::min (512, n - o));
    double a = 0, b = 0; for (int i = n / 2; i < n; ++i) { a += (double) l[(size_t) i] * l[(size_t) i]; b += (double) r[(size_t) i] * r[(size_t) i]; }
    const double ref = amp * amp / 2 * (n / 2);
    if (rightDb) *rightDb = 10 * std::log10 (b / ref);
    return 10 * std::log10 (a / ref);
}
int main (int argc, char** argv)
{
    char t[256];
    { const double g = gainAt (defaults(), 440); std::snprintf (t, sizeof t, "7 bandes à 0 dB : son intact (%.3f dB)", g); line (std::abs (g) < 0.01, t); }
    // types : mesure = théorie
    const char* names[] = { "Bell", "Low Shelf", "High Shelf", "Notch", "Band Pass", "Tilt" };
    for (int ty = 0; ty < 6; ++ty)
    {
        Params p = defaults(); p.b[3].type = ty; p.b[3].gain = 6; p.b[3].q = 1.2f;
        double worst = 0; for (double hz : { 100.0, 400.0, 1000.0, 2500.0, 8000.0 }) { const double m = gainAt (p, hz), th = magnitudeDb (p, fs, hz); if (ty != 3 || std::abs (hz - 1000) > 1) worst = std::max (worst, std::abs (m - th)); }
        std::snprintf (t, sizeof t, "%s +6 dB à 1 kHz : mesure = courbe affichée (écart max %.2f dB)", names[ty], worst); line (worst < 0.25, t);
    }
    { Params p = defaults(); p.lc.on = true; p.lc.freq = 100; p.lc.slope = 24; const double a = gainAt (p, 100), b = gainAt (p, 50);
      std::snprintf (t, sizeof t, "Low Cut 100 Hz 24 dB/oct : %.1f dB à 100 Hz, %.1f dB à 50 Hz", a, b); line (std::abs (a + 3) < 0.4 && std::abs (b + 24.1) < 1.0, t); }
    for (int sl : { 6, 12, 18, 36, 48 })
    { Params p = defaults(); p.hc.on = true; p.hc.freq = 4000; p.hc.slope = sl; const double a = gainAt (p, 4000), b = gainAt (p, 8000);
      std::snprintf (t, sizeof t, "High Cut 4 kHz %d dB/oct : %.1f dB à 4 kHz, %.1f dB une octave au-dessus", sl, a, b); line (std::abs (a + 3) < 0.5 && b < -sl + 1 && b > -sl - 6, t); }
    { Params p = defaults(); p.b[3].place = Side; p.b[3].gain = 9; const double g = gainAt (p, 1000); std::snprintf (t, sizeof t, "bande en Side : un signal mono n'est pas touché (%.3f dB)", g); line (std::abs (g) < 0.01, t);
      double rd; const double gl = gainAt (p, 1000, 0.25f, &rd, false); std::snprintf (t, sizeof t, "bande en Side : un signal stéréo opposé prend +9 dB (%.2f / %.2f dB)", gl, rd); line (std::abs (gl - 9) < 0.3, t); }
    { Params p = defaults(); p.b[3].place = Left; p.b[3].gain = 6; double rd; const double gl = gainAt (p, 1000, 0.25f, &rd); std::snprintf (t, sizeof t, "bande à gauche : gauche +%.2f dB, droite %.2f dB", gl, rd); line (std::abs (gl - 6) < 0.3 && std::abs (rd) < 0.01, t); }
    { Params p = defaults(); p.b[3].dyn = true; p.b[3].range = -6; p.b[3].thr = -40; p.b[3].attMs = 5; const double loud = gainAt (p, 1000, 0.5f), soft = gainAt (p, 1000, 0.001f);
      std::snprintf (t, sizeof t, "EQ dynamique (plage -6 dB) : son fort %.1f dB, son faible %.2f dB", loud, soft); line (loud < -5 && loud > -6.5 && std::abs (soft) < 0.3, t); }
    { Params p = defaults(); p.b[2].gain = 12; p.bypass = true; const double g = gainAt (p, 500); std::snprintf (t, sizeof t, "bypass : son d'origine (%.3f dB)", g); line (std::abs (g) < 0.01, t); }
    { Params p = defaults(); p.b[2].gain = 10; p.b[2].q = .5f; p.autoGain = true; Engine e; e.prepare (fs); e.setParams (p); e.reset();
      const int n = (int) fs * 8; std::vector<float> l ((size_t) n), r; uint32_t s = 1; for (auto& v : l) { s = s * 1664525u + 1013904223u; v = ((s >> 8) / 8388608.f - 1.f) * 0.1f; } r = l;
      auto L0 = l; for (int o = 0; o < n; o += 256) e.process (l.data() + o, r.data() + o, 256);
      double a = 0, b = 0; for (int i = n - (int) fs; i < n; ++i) { a += (double) L0[(size_t) i] * L0[(size_t) i]; b += (double) l[(size_t) i] * l[(size_t) i]; }
      std::snprintf (t, sizeof t, "gain automatique : écart de niveau %.2f dB après 8 s (bande +10 dB)", 10 * std::log10 (b / a)); line (std::abs (10 * std::log10 (b / a)) < 1.0, t); }
    { Params p = defaults(); for (int i = 0; i < kMaxBands; ++i) { auto& b = p.b[(size_t) i]; b.use = true; b.type = i % 6; b.place = i % 5; b.gain = (i % 2 ? 24.f : -24.f); b.q = (i % 3 ? 40.f : 0.05f); b.freq = 20.f + 1000.f * i; b.dyn = i % 4 == 0; }
      p.lc.on = p.hc.on = true; p.lc.slope = 48; p.hc.slope = 48; p.lc.freq = 2000; p.hc.freq = 30; Engine e; e.prepare (96000); e.setParams (p); e.reset();
      std::vector<float> l (333), r (333); bool fin = true; uint32_t s = 7;
      for (int k = 0; k < 600; ++k) { for (int i = 0; i < 333; ++i) { s = s * 1664525u + 1013904223u; l[(size_t) i] = r[(size_t) i] = ((s >> 8) / 8388608.f - 1.f); } if (k == 100) l[5] = NAN; e.process (l.data(), r.data(), 333); for (float v : l) fin &= std::isfinite (v); }
      line (fin, "24 bandes, valeurs extrêmes, 96 kHz, valeur non numérique en entrée : sortie toujours finie"); }
    { Params p = defaults(); p.b[1].gain = 5; p.b[4].dyn = true; Engine a, b; a.prepare (fs); b.prepare (fs); a.setParams (p); b.setParams (p); a.reset(); b.reset();
      std::vector<float> l1 (8192), r1, l2, r2; for (int i = 0; i < 8192; ++i) l1[(size_t) i] = 0.3f * (float) std::sin (i * 0.05) + 0.2f * (float) std::sin (i * 0.31); r1 = l1; l2 = l1; r2 = l1;
      a.process (l1.data(), r1.data(), 8192); for (int o = 0; o < 8192; o += 64) b.process (l2.data() + o, r2.data() + o, 64);
      double d = 0; for (int i = 0; i < 8192; ++i) d = std::max (d, (double) std::abs (l1[(size_t) i] - l2[(size_t) i])); std::snprintf (t, sizeof t, "rendu identique quelle que soit la taille des blocs (écart %.1e)", d); line (d < 1e-5, t); }
    std::printf ("%s\n", fails ? "ÉCHEC" : "Tous les tests passent");
    if (argc > 1) if (FILE* f = std::fopen (argv[1], "a")) { std::fprintf (f, "\n## Moteur EQ7\n%s\n%s\n", rep.c_str(), fails ? "**ÉCHEC**" : "Tous les tests passent"); std::fclose (f); }
    return fails ? 1 : 0;
}
