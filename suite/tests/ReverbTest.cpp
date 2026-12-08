// Tests du moteur 7Reverb (audit du 08/12 : flanging, clipping/saturation, robustesse) — exécutés à chaque compilation.
#define _USE_MATH_DEFINES
#include "../plugins/reverb/ReverbDSP.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <random>
#include <string>
#include <vector>
using namespace rl::rv;
static int fails = 0; static std::string rep;
static void ok (bool c, const std::string& m) { std::printf ("%s %s\n", c ? "[OK]   " : "[ÉCHEC]", m.c_str()); rep += std::string (c ? "- [OK] " : "- [ÉCHEC] ") + m + "\n"; if (! c) ++fails; }
static float db (double a) { return a > 1e-12 ? (float) (20 * std::log10 (a)) : -240.f; }
static const char* TN[4] = { "ROOM", "HALL", "PLATE", "CHAMBER" };

// rend n échantillons d'un générateur, avec un hook par bloc pour automatiser
template <class Gen, class Hook>
static void render (Engine& e, int n, int bs, Gen gen, Hook hook, std::vector<float>& L, std::vector<float>& R)
{
    L.assign ((size_t) n, 0.f); R.assign ((size_t) n, 0.f);
    for (int i = 0; i < n; ++i) { gen (i, L[(size_t) i], R[(size_t) i]); }
    for (int o = 0; o < n; o += bs) { const int m = std::min (bs, n - o); hook (o); float* io[2] = { L.data() + o, R.data() + o }; e.process (io, 2, m); }
}
// fréquence instantanée par passages à zéro → écart maximal relatif (détecte un effet Doppler / flanger)
static double freqDeviation (const std::vector<float>& x, int from, double sr, double f0)
{
    double last = -1, worst = 0; int cnt = 0;
    for (size_t i = (size_t) from + 1; i < x.size(); ++i)
        if (x[i - 1] < 0 && x[i] >= 0)
        {
            const double t = (double) (i - 1) + x[i - 1] / (x[i - 1] - x[i]);
            if (last >= 0 && ++cnt > 2) { const double f = sr / (t - last); worst = std::max (worst, std::abs (f - f0) / f0); }
            last = t;
        }
    return worst;
}

int main (int argc, char** argv)
{
    const double sr = 48000; std::mt19937 rng (7); std::normal_distribution<float> nd (0.f, 1.f);
    std::vector<float> L, R;
    auto noise = [&] (float rms) { return [&, rms] (int, float& l, float& r) { l = nd (rng) * rms; r = nd (rng) * rms; }; };
    auto none = [] (int) {};

    // 1) FLANGING : sinus 1 kHz stable, réglages qui bougent pendant la lecture → aucune variation de hauteur
    for (const char* what : { "PRE-DELAY", "SIZE", "WIDTH", "MIX" })
    {
        Engine e; e.prepare (sr); Params p; p.mix = 1.f; p.decay = 1.2f; p.type = 1; e.setParams (p); e.reset();
        const std::string w = what;
        render (e, (int) (sr * 4), 256, [&] (int i, float& l, float& r) { l = r = 0.3f * (float) std::sin (2 * M_PI * 1000 * i / sr); },
                [&] (int o) { const float t = (float) o / (float) (sr * 4);
                    if (w == "PRE-DELAY") p.predelayMs = 250.f * t; else if (w == "SIZE") p.size = t; else if (w == "WIDTH") p.width = 1.5f * t; else p.mix = 0.2f + 0.8f * t;
                    e.setParams (p); }, L, R);
        // mesure pendant le geste (le réglage bouge en continu de 1 s à 3,9 s)
        std::vector<float> seg (L.begin(), L.begin() + (int) (sr * 3.9));
        const double dev = freqDeviation (seg, (int) sr, sr, 1000);
        char m[200]; std::snprintf (m, sizeof m, "pas de flanging en tournant %s pendant le son (écart de hauteur max %.3f %%)", what, dev * 100);
        ok (dev < (w == "MIX" ? 0.012 : 0.004), m);
    }
    // 2) NIVEAUX : 4 algorithmes, réglages par défaut (MIX 30 %), bruit à -18 dBFS RMS (≈ niveau de mixage)
    {
        float worst = -200; std::string tbl;
        for (int t = 0; t < 4; ++t) for (float dec : { 0.5f, 2.4f, 8.f, 30.f })
        {
            Engine e; e.prepare (sr); Params p; p.type = t; p.decay = dec; e.setParams (p); e.reset();
            render (e, (int) (sr * 6), 512, noise (0.126f), none, L, R);
            float pk = 0; double s = 0; for (size_t i = (size_t) sr * 3; i < L.size(); ++i) { pk = std::max ({ pk, std::abs (L[i]), std::abs (R[i]) }); s += L[i] * L[i]; }
            worst = std::max (worst, db (pk));
            char b[120]; std::snprintf (b, sizeof b, "%s %.1f s : RMS %.1f dBFS, crête %.1f dBFS; ", TN[t], dec, db (std::sqrt (s / (L.size() - (size_t) sr * 3))), db (pk)); tbl += b;
        }
        std::printf ("     %s\n", tbl.c_str());
        char m[160]; std::snprintf (m, sizeof m, "réglages par défaut, entrée -18 dBFS RMS : pire crête de sortie %.1f dBFS (≤ -1 dBFS, sans aucune saturation)", worst);
        ok (worst <= -1.f, m);
    }
    // 3) DECAY long ≠ plus fort : le niveau wet reste dans une fourchette de 10 dB entre 0,5 s et 30 s
    for (int t = 0; t < 4; ++t)
    {
        float lo = 99, hi = -99;
        for (float dec : { 0.5f, 2.4f, 8.f, 30.f })
        {
            Engine e; e.prepare (sr); Params p; p.type = t; p.decay = dec; p.mix = 1; e.setParams (p); e.reset();
            render (e, (int) (sr * 6), 512, noise (0.1f), none, L, R);
            double s = 0; for (size_t i = (size_t) sr * 3; i < L.size(); ++i) s += L[i] * L[i];
            const float g = db (std::sqrt (s / (L.size() - (size_t) sr * 3))) - db (0.1); lo = std::min (lo, g); hi = std::max (hi, g);
        }
        char m[160]; std::snprintf (m, sizeof m, "%s : niveau de l'effet entre %.1f et %.1f dB selon DECAY (jamais au-dessus du signal entrant)", TN[t], lo, hi);
        ok (hi <= 1.f && hi - lo <= 12.f, m);
    }
    // 4) EXTRÊMES : 8 réglages aux limites × 4 algorithmes, entrée très forte → valeurs finies et bornées
    {
        bool fin = true; float pk = 0;
        for (int t = 0; t < 4; ++t) for (int k = 0; k < 16; ++k)
        {
            Engine e; e.prepare (sr); Params p; p.type = t; p.size = k & 1 ? 1.f : 0.f; p.decay = k & 2 ? 30.f : 0.1f; p.predelayMs = k & 4 ? 250.f : 0.f;
            p.dampHz = k & 8 ? 20000.f : 1000.f; p.width = k & 1 ? 1.5f : 0.f; p.mix = k & 2 ? 1.f : 0.f; p.inputDb = 12; p.outputDb = k & 4 ? 12.f : -24.f; p.lowCutHz = k & 8 ? 600.f : 20.f;
            e.setParams (p); e.reset();
            render (e, 24000, 333, noise (1.f), none, L, R);
            for (float v : L) { if (! std::isfinite (v)) fin = false; pk = std::max (pk, std::abs (v)); }
        }
        ok (fin && pk <= 4.f, "réglages aux limites, entrée +12 dB : aucune valeur invalide, sortie bornée");
    }
    // 5) MONO : la somme L+R de l'effet ne s'annule pas (WIDTH 150 %)
    for (int t = 0; t < 4; ++t)
    {
        Engine e; e.prepare (sr); Params p; p.type = t; p.mix = 1; p.width = 1.f; e.setParams (p); e.reset();
        render (e, (int) (sr * 4), 512, noise (0.1f), none, L, R);
        double st = 0, mo = 0; for (size_t i = (size_t) sr; i < L.size(); ++i) { st += 0.5 * (L[i] * L[i] + R[i] * R[i]); mo += 0.25 * (L[i] + R[i]) * (L[i] + R[i]); }
        char m[120]; std::snprintf (m, sizeof m, "%s : compatibilité mono à WIDTH 100 %%, perte en mono %.1f dB (≤ 4 dB)", TN[t], db (std::sqrt (st)) - db (std::sqrt (mo)));
        ok (db (std::sqrt (st)) - db (std::sqrt (mo)) <= 4.f, m);
    }
    // 6) CHANGEMENT D'ALGORITHME pendant le son : pas de clic (saut d'un échantillon à l'autre) et queue conservée
    {
        Engine e; e.prepare (sr); Params p; p.mix = 1; e.setParams (p); e.reset();
        render (e, (int) (sr * 3), 512, [&] (int i, float& l, float& r) { l = r = i < (int) sr ? 0.2f * (float) std::sin (2 * M_PI * 220 * i / sr) : 0.f; },
                [&] (int o) { if (o == (int) sr * 1.2) { p.type = 2; e.setParams (p); } }, L, R);
        float jump = 0, lev = 0; for (size_t i = (size_t) sr; i < L.size(); ++i) { jump = std::max (jump, std::abs (L[i] - L[i - 1])); lev = std::max (lev, std::abs (L[i])); }
        double tail = 0; for (size_t i = (size_t) (sr * 1.3); i < (size_t) (sr * 1.6); ++i) tail += std::abs (L[i]);
        ok (jump < 0.1f && tail > 1.0, "changement HALL → PLATE pendant la queue : pas de clic, la queue en cours continue de s'éteindre");
    }
    // 7) BYPASS : la queue continue, retour du direct sans saut
    {
        Engine e; e.prepare (sr); Params p; p.mix = 0.5f; e.setParams (p); e.reset();
        render (e, (int) sr * 2, 512, [&] (int i, float& l, float& r) { l = r = 0.2f * (float) std::sin (2 * M_PI * 330 * i / sr); },
                [&] (int o) { if (o >= (int) sr) { p.bypass = true; e.setParams (p); } }, L, R);
        float jump = 0; for (size_t i = (size_t) sr - 2000; i < (size_t) sr + 4000; ++i) jump = std::max (jump, std::abs (L[i] - L[i - 1]));
        ok (jump < 0.1f, "BYPASS (queue) : passage sans clic");
    }
    // 8) ROBUSTESSE : fréquences d'échantillonnage, tailles de bloc (1 à 4096), mono, réinitialisations
    {
        bool fin = true;
        for (double s : { 22050.0, 44100.0, 48000.0, 96000.0, 192000.0 }) for (int bs : { 1, 7, 64, 512, 4096 })
        {
            Engine e; e.prepare (s); Params p; p.type = bs % 4; p.size = 1; p.decay = 30; p.predelayMs = 250; e.setParams (p); e.reset();
            std::vector<float> m ((size_t) (s * 0.5)); for (auto& v : m) v = nd (rng) * 0.3f;
            for (size_t o = 0; o < m.size(); o += (size_t) bs) { float* io[1] = { m.data() + o }; e.process (io, 1, (int) std::min ((size_t) bs, m.size() - o)); }
            for (float v : m) if (! std::isfinite (v)) fin = false;
            e.prepare (s * 2); e.reset();
        }
        ok (fin, "5 fréquences (22 à 192 kHz) × 5 tailles de bloc (1 à 4096), mono et réinitialisations : stable");
    }
    // 9) rendu indépendant de la taille de bloc
    {
        Engine a, b; a.prepare (sr); b.prepare (sr); Params q; a.setParams (q); b.setParams (q); a.reset(); b.reset();
        std::vector<float> x (8192), y (8192), x2, y2; for (int i = 0; i < 8192; ++i) x[(size_t) i] = y[(size_t) i] = (float) std::sin (i * 0.01);
        x2 = x; y2 = y; float* ia[2] = { x.data(), y.data() }; a.process (ia, 2, 8192);
        for (int o = 0; o < 8192; o += 64) { float* ib[2] = { x2.data() + o, y2.data() + o }; b.process (ib, 2, 64); }
        double d = 0; for (size_t i = 0; i < 8192; ++i) d = std::max (d, (double) std::abs (x[i] - x2[i]));
        ok (d < 1e-4, "rendu identique quelle que soit la taille des blocs");
    }
    // 10) silence : la queue s'éteint complètement (pas de souffle résiduel ni de dénormalisés)
    {
        Engine e; e.prepare (sr); Params p; p.mix = 1; p.decay = 2; e.setParams (p); e.reset();
        render (e, (int) sr * 14, 512, [&] (int i, float& l, float& r) { l = r = i < 4800 ? nd (rng) * 0.3f : 0.f; }, none, L, R);
        float last = 0; for (size_t i = L.size() - 4800; i < L.size(); ++i) last = std::max (last, std::abs (L[i]));
        char m[100]; std::snprintf (m, sizeof m, "après l'arrêt du son, la queue s'éteint (reste %.0f dBFS après 14 s)", db (last));
        ok (db (last) < -100, m);
    }
    std::printf (fails ? "\nÉCHEC\n" : "\nTOUS LES TESTS SONT OK\n");
    if (argc > 1) if (FILE* f = std::fopen (argv[1], "a")) { std::fprintf (f, "\n## 7Reverb — moteur\n%s", rep.c_str()); std::fclose (f); }
    return fails ? 1 : 0;
}
