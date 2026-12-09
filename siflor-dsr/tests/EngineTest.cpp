// Tests du moteur SIFLOR DSR — exécutés à chaque compilation (rapport en français).
#define _USE_MATH_DEFINES
#include "engine/SiflorEngine.h"
#include "engine/Presets.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <random>
#include <string>
#include <vector>
using namespace sf;
static int fails = 0; static std::string rep;
static void ok (bool c, const std::string& m) { std::printf ("%s %s\n", c ? "[OK]   " : "[ÉCHEC]", m.c_str()); rep += std::string (c ? "- [OK] " : "- [ÉCHEC] ") + m + "\n"; if (! c) ++fails; }
static double db (double a) { return a > 1e-12 ? 20 * std::log10 (a) : -240.0; }
static std::string f1 (double v) { char b[32]; std::snprintf (b, sizeof b, "%.1f", v); return b; }
constexpr double sr = 48000, PI = 3.14159265358979;

static std::vector<float> render (Engine& e, const std::vector<float>& x, int bs, int nIn = 2, int nOut = 2, std::vector<float>* right = nullptr)
{
    std::vector<float> L (x.size()), R (x.size());
    for (size_t o = 0; o < x.size(); o += (size_t) bs)
    {
        const int m = (int) std::min ((size_t) bs, x.size() - o);
        const float* in[2] = { x.data() + o, x.data() + o }; float* out[2] = { L.data() + o, R.data() + o };
        e.process (in, nIn, out, nOut, m);
    }
    if (right) *right = R;
    return L;
}
static std::vector<float> tone (double hz, double amp, int n) { std::vector<float> v ((size_t) n); for (int i = 0; i < n; ++i) v[(size_t) i] = (float) (amp * std::sin (2 * PI * hz * i / sr)); return v; }
static double rmsTail (const std::vector<float>& v, int from) { double s = 0; for (size_t i = (size_t) from; i < v.size(); ++i) s += (double) v[i] * v[i]; return std::sqrt (s / (double) (v.size() - (size_t) from)); }

int main (int argc, char** argv)
{
    const int N = (int) sr;   // 1 s
    const char* modes[] = { "SPLIT", "WIDE", "SPECTRAL" };
    // 1) une sifflante forte (6,5 kHz) est réduite d'environ RANGE dans chaque mode
    for (int md = 0; md < 3; ++md)
    {
        Engine e; e.prepare (sr, 512); Params p; p.thresholdDb = -30; p.rangeDb = 8; p.focusHz = 6500; p.mode = md; e.setParams (p); e.reset();
        auto x = tone (6500, 0.5, N); auto y = render (e, x, 256);
        const double red = db (rmsTail (x, N / 2)) - db (rmsTail (y, N / 2));
        ok (red > 6.0 && red < 9.0, std::string (modes[md]) + " : sifflante à 6,5 kHz réduite de " + f1 (red) + " dB (RANGE 8 dB)");
    }
    // 2) une voyelle grave (300 Hz) sous le seuil de la bande n'est pas touchée (Split et Spectral)
    for (int md : { 0, 2 })
    {
        Engine e; e.prepare (sr, 512); Params p; p.mode = md; e.setParams (p); e.reset();
        auto x = tone (300, 0.5, N); auto y = render (e, x, 256);
        double d = 0; for (int i = N / 2; i < N; ++i) d = std::max (d, (double) std::abs (y[(size_t) i] - x[(size_t) i]));
        ok (d < 2e-3, std::string (modes[md]) + " : voyelle à 300 Hz préservée (écart max " + f1 (db (d)) + " dB FS)");
    }
    // 3) SPLIT : en dessous du seuil, sortie = entrée (reconstruction exacte, aucune coloration)
    {
        Engine e; e.prepare (sr, 512); Params p; p.thresholdDb = 0; e.setParams (p); e.reset();
        std::mt19937 rng (1); std::normal_distribution<float> nd (0, 0.05f); std::vector<float> x ((size_t) N); for (auto& v : x) v = nd (rng);
        auto y = render (e, x, 512); double d = 0; for (int i = 0; i < N; ++i) d = std::max (d, (double) std::abs (y[(size_t) i] - x[(size_t) i]));
        ok (d < 1e-5, "SPLIT au repos : le signal ressort intact (écart " + f1 (db (d)) + " dB)");
    }
    // 4) DELTA : on entend ce qui est retiré ; entrée = sortie normale + delta
    {
        Engine a, b; a.prepare (sr, 512); b.prepare (sr, 512); Params p; p.mode = 0; a.setParams (p); p.delta = true; b.setParams (p); a.reset(); b.reset();
        auto x = tone (7000, 0.5, N); auto ya = render (a, x, 256), yb = render (b, x, 256);
        double d = 0; for (int i = 0; i < N; ++i) d = std::max (d, (double) std::abs (ya[(size_t) i] + yb[(size_t) i] - x[(size_t) i]));
        ok (d < 1e-5 && rmsTail (yb, N / 2) > 0.05, "DELTA : sortie + delta = entrée, et le delta contient la sifflante retirée");
    }
    // 5) aucune sortie au-dessus de l'entrée (pas de clipping ajouté), pas de NaN, mono et stéréo
    {
        bool good = true; double worst = 0;
        for (int md = 0; md < 3; ++md) for (int nIn : { 1, 2 })
        {
            Engine e; e.prepare (sr, 512); Params p; p.mode = md; p.thresholdDb = -45; p.rangeDb = 24; p.focusHz = 5000; e.setParams (p); e.reset();
            std::mt19937 rng (7); std::normal_distribution<float> nd (0, 0.2f); std::vector<float> x ((size_t) N); for (auto& v : x) v = std::clamp (nd (rng), -0.89f, 0.89f);
            std::vector<float> R; auto y = render (e, x, 333, nIn, 2, &R);
            for (int i = 0; i < N; ++i) { if (! std::isfinite (y[(size_t) i]) || ! std::isfinite (R[(size_t) i])) good = false; worst = std::max (worst, (double) std::abs (y[(size_t) i])); }
        }
        ok (good && worst < 0.95, "bruit blanc fort, 3 modes, mono et stéréo : aucune valeur invalide, crête " + f1 (db (worst)) + " dB FS (≤ −1 dB FS)");
    }
    // 6) rendu identique quelle que soit la taille des blocs
    {
        Engine a, b; a.prepare (sr, 4096); b.prepare (sr, 4096); Params p; p.mode = 2; a.setParams (p); b.setParams (p); a.reset(); b.reset();
        auto x = tone (6000, 0.4, 16384); auto ya = render (a, x, 4096), yb = render (b, x, 61);
        double d = 0; for (size_t i = 0; i < x.size(); ++i) d = std::max (d, (double) std::abs (ya[i] - yb[i]));
        ok (d < 1e-6, "rendu identique avec des blocs de 4096 ou 61 échantillons");
    }
    // 7) recherche automatique : une sifflante à 8 kHz mêlée à une voix grave est localisée
    {
        Engine e; e.prepare (sr, 512); Params p; e.setParams (p); e.reset();
        std::mt19937 rng (5); std::normal_distribution<float> nd (0, 1); std::vector<float> x ((size_t) N * 2);
        double ph = 0;
        for (size_t i = 0; i < x.size(); ++i)
        {
            const bool s = (i / 4800) % 2 == 1; ph += 2 * PI * 8000 / sr;
            x[i] = (float) (0.2 * std::sin (2 * PI * 180 * i / sr) * (s ? 0.1 : 1) + (s ? 0.3 * std::sin (ph) : 0.0));
        }
        render (e, x, 512);
        const double f = e.meter.suggestHz.load();
        ok (f > 6800 && f < 9400 && e.meter.suggestConf.load() > 50, "AUTO : zone sifflante trouvée à " + f1 (f) + " Hz (attendu ≈ 8 kHz)");
    }
    // 9) AIGLE ROYAL (haute précision) : latence annoncée exacte, reconstruction parfaite au repos, sifflante réduite, voyelle intacte, Delta cohérent
    {
        const int M = 48128;
        Engine e; e.prepare (sr, 512); Params p; p.hq = true; p.thresholdDb = 0; e.setParams (p); e.reset();
        std::mt19937 rng (3); std::normal_distribution<float> nd (0, 0.1f); std::vector<float> x ((size_t) M); for (auto& v : x) v = nd (rng);
        auto y = render (e, x, 256); const int L = Engine::latencyFor (true); double d = 0;
        for (int i = L; i < M; ++i) d = std::max (d, (double) std::abs (y[(size_t) i] - x[(size_t) (i - L)]));
        ok (d < 1e-5, "AIGLE ROYAL au repos : sortie = entrée retardée de " + std::to_string (L) + " échantillons (latence annoncée à l'hôte), écart " + f1 (db (d)) + " dB");
        for (int md = 0; md < 3; ++md)
        {
            Engine a; a.prepare (sr, 512); Params q; q.hq = true; q.mode = md; a.setParams (q); a.reset();
            auto s = tone (6500, 0.5, M); auto o = render (a, s, 256); const double red = db (rmsTail (s, M / 2)) - db (rmsTail (o, M / 2));
            Engine v; v.prepare (sr, 512); v.setParams (q); v.reset(); auto w = tone (300, 0.5, M); auto ow = render (v, w, 256);
            const double keep = db (rmsTail (w, M / 2)) - db (rmsTail (ow, M / 2));
            ok (red > 6.0 && red < 9.0 && std::abs (keep) < 0.1, std::string ("AIGLE ROYAL ") + modes[md] + " : sifflante réduite de " + f1 (red) + " dB, voyelle 300 Hz " + f1 (-keep) + " dB");
        }
        Engine a, b; a.prepare (sr, 512); b.prepare (sr, 512); Params q; q.hq = true; a.setParams (q); q.delta = true; b.setParams (q); a.reset(); b.reset();
        auto s = tone (7000, 0.5, M); auto ya = render (a, s, 256), yb = render (b, s, 256); double dd = 0;
        for (int i = L; i < M; ++i) dd = std::max (dd, (double) std::abs (ya[(size_t) i] + yb[(size_t) i] - s[(size_t) (i - L)]));
        ok (dd < 1e-5, "AIGLE ROYAL : sortie + delta = entrée retardée");
    }
    // 8) presets : réglages dans les plages des paramètres
    {
        bool good = true; for (auto& pr : kPresets) if (pr.thr < -60 || pr.thr > 0 || pr.range < 0 || pr.range > 24 || pr.focus < 2000 || pr.focus > 16000 || pr.mode < 0 || pr.mode > 2) good = false;
        ok (good && kNumPresets >= 20, std::to_string (kNumPresets) + " presets d'usine valides");
    }
    std::printf (fails ? "\nÉCHEC\n" : "\nTOUS LES TESTS SONT OK\n");
    if (argc > 1) if (FILE* f = std::fopen (argv[1], "w")) { std::fprintf (f, "# SIFLOR DSR — rapport de tests\n\n## Moteur\n%s", rep.c_str()); std::fclose (f); }
    return fails ? 1 : 0;
}
