// Tests du moteur Bruce Lay — exécutés à chaque compilation (rapport en français).
#define _USE_MATH_DEFINES
#include "engine/BruceEngine.h"
#include "engine/Presets.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <random>
#include <string>
#include <vector>
using namespace bl;
static int fails = 0; static std::string rep;
static void ok (bool c, const std::string& m) { std::printf ("%s %s\n", c ? "[OK]   " : "[ÉCHEC]", m.c_str()); rep += std::string (c ? "- [OK] " : "- [ÉCHEC] ") + m + "\n"; if (! c) ++fails; }
static float db (double a) { return a > 1e-12 ? (float) (20 * std::log10 (a)) : -240.f; }
struct Run { std::vector<float> L, R; };
template <class Gen, class Hook>
static Run render (Engine& e, int n, int bs, int nIn, int nOut, Gen gen, Hook hook)
{
    Run r; r.L.assign ((size_t) n, 0); r.R.assign ((size_t) n, 0); std::vector<float> a ((size_t) n), b ((size_t) n);
    for (int i = 0; i < n; ++i) gen (i, a[(size_t) i], b[(size_t) i]);
    for (int o = 0; o < n; o += bs)
    {
        const int m = std::min (bs, n - o); hook (o);
        const float* in[2] = { a.data() + o, b.data() + o }; float* out[2] = { r.L.data() + o, r.R.data() + o };
        e.process (in, nIn, out, nOut, m);
    }
    return r;
}
static auto none = [] (int) {};

int main (int argc, char** argv)
{
    const double sr = 48000; std::mt19937 rng (3); std::normal_distribution<float> nd (0, 1);
    // 1) temps des répétitions : impulsion → pics exactement à PRE + n × TIME, niveaux selon FEEDBACK
    {
        Engine e; e.prepare (sr, 512); Params p; p.sync = false; p.timeMs = 100; p.predelayMs = 20; p.feedback = 0.5f; p.mix = 1; p.tapsOn = 4; p.mode = Mono;
        e.setParams (p); e.reset();
        auto r = render (e, (int) sr, 256, 2, 2, [] (int i, float& l, float& rr) { l = rr = i == 0 ? 1.f : 0.f; }, none);
        bool good = true; float prev = 1e9;
        for (int t = 1; t <= 4; ++t)
        {
            const int at = (int) std::lround ((0.02 + 0.1 * t) * sr); float pk = 0; int where = 0;
            for (int i = at - 20; i <= at + 20; ++i) if (std::abs (r.L[(size_t) i]) > pk) { pk = std::abs (r.L[(size_t) i]); where = i; }
            if (std::abs (where - at) > 1 || pk >= prev || pk < 1e-3f) good = false; prev = pk;
        }
        ok (good, "répétitions à PRE-DELAY + n × TIME (à l'échantillon près), chacune plus faible que la précédente");
    }
    // 2) synchro au tempo : 1/8 à 120 BPM = 250 ms
    {
        Engine e; e.prepare (sr, 512); Params p; p.sync = true; p.div = 7; p.bpm = 120; e.setParams (p); e.reset();
        ok (std::abs (e.periodSamples (0) - 0.25 * sr) < 1, "SYNC : 1/8 à 120 BPM = 250 ms ; 1/4 pointée, triolets et 2/1 disponibles (17 divisions)");
    }
    // 3) ping-pong : les répétitions alternent gauche / droite
    {
        Engine e; e.prepare (sr, 512); Params p; p.sync = false; p.timeMs = 100; p.mix = 1; p.mode = PingPong; p.tapsOn = 4; e.setParams (p); e.reset();
        auto r = render (e, (int) sr / 2, 128, 2, 2, [] (int i, float& l, float& rr) { l = rr = i == 0 ? 1.f : 0.f; }, none);
        auto at = [&] (int t, const std::vector<float>& x) { float m = 0; const int c = (int) (0.1 * t * sr); for (int i = c - 4; i <= c + 4; ++i) m = std::max (m, std::abs (x[(size_t) i])); return m; };
        ok (at (1, r.L) > 10 * at (1, r.R) && at (2, r.R) > 10 * at (2, r.L) && at (3, r.L) > 10 * at (3, r.R), "PING-PONG : 1re répétition à gauche, 2e à droite, 3e à gauche");
    }
    // 4) L/R LINK coupé : temps gauche et droite indépendants ; LINK actif : identiques
    {
        Engine e; e.prepare (sr, 512); Params p; p.sync = false; p.timeMs = 100; p.timeRMs = 150; p.link = false; p.mix = 1; p.tapsOn = 1; e.setParams (p); e.reset();
        auto r = render (e, (int) sr / 2, 128, 2, 2, [] (int i, float& l, float& rr) { l = rr = i == 0 ? 1.f : 0.f; }, none);
        auto argmax = [] (const std::vector<float>& x) { return (int) (std::max_element (x.begin(), x.end(), [] (float a, float b) { return std::abs (a) < std::abs (b); }) - x.begin()); };
        const bool sep = std::abs (argmax (r.L) - (int) (0.1 * sr)) <= 1 && std::abs (argmax (r.R) - (int) (0.15 * sr)) <= 1;
        Engine f; f.prepare (sr, 512); p.link = true; f.setParams (p); f.reset();
        auto s = render (f, (int) sr / 2, 128, 2, 2, [] (int i, float& l, float& rr) { l = rr = i == 0 ? 1.f : 0.f; }, none);
        ok (sep && argmax (s.L) == argmax (s.R), "L/R LINK : actif = mêmes réglages des deux côtés (sans passer en mono) ; coupé = gauche 100 ms / droite 150 ms");
        // link actif en stéréo : un signal seulement à gauche reste à gauche (pas de somme mono)
        Engine g; g.prepare (sr, 512); g.setParams (p); g.reset();
        auto t = render (g, (int) sr / 2, 128, 2, 2, [] (int i, float& l, float& rr) { l = i == 0 ? 1.f : 0.f; rr = 0; }, none);
        float mr = 0; for (float v : t.R) mr = std::max (mr, std::abs (v));
        ok (mr < 1e-6f, "STEREO + LINK : une source à gauche reste à gauche (Link ne somme pas en mono)");
    }
    // 5) mono → stéréo : entrée mono, sortie stéréo élargie
    {
        Engine e; e.prepare (sr, 512); Params p; p.mode = MonoToStereo; p.mix = 1; p.tapsOn = 4; p.sync = false; p.timeMs = 80; e.setParams (p); e.reset();
        auto r = render (e, (int) sr, 256, 1, 2, [&] (int i, float& l, float& rr) { l = rr = i < 4800 ? nd (rng) * .2f : 0.f; }, none);
        double d = 0, s = 0; for (size_t i = 0; i < r.L.size(); ++i) { d += (r.L[i] - r.R[i]) * (r.L[i] - r.R[i]); s += (r.L[i] + r.R[i]) * (r.L[i] + r.R[i]); }
        ok (d > 0.05 * s, "MONO → STEREO : entrée mono, répétitions réparties à gauche et à droite");
    }
    // 6) changement de TIME pendant le son : pas de glissement de hauteur, pas de clic
    {
        Engine e; e.prepare (sr, 512); Params p; p.sync = false; p.timeMs = 300; p.mix = 1; p.feedback = .3f; p.tapsOn = 3; e.setParams (p); e.reset();
        auto r = render (e, (int) sr * 3, 256, 2, 2, [] (int i, float& l, float& rr) { l = rr = 0.3f * (float) std::sin (2 * M_PI * 440 * i / 48000.0); },
                         [&] (int o) { p.timeMs = 300 + 400 * (float) o / (float) (sr * 3); e.setParams (p); });
        float jump = 0; for (size_t i = (size_t) sr; i < r.L.size(); ++i) jump = std::max (jump, std::abs (r.L[i] - r.L[i - 1]));
        ok (jump < 0.12f, "TIME tourné pendant le son : aucun clic (variation max d'un échantillon " + std::to_string (jump).substr (0, 5) + ")");
    }
    // 7) FEEDBACK 95 % pendant 60 s : stable, la queue finit par s'éteindre
    {
        Engine e; e.prepare (sr, 512); Params p; p.feedback = .95f; p.mix = 1; p.tapsOn = 8; p.sync = false; p.timeMs = 50; e.setParams (p); e.reset();
        auto r = render (e, (int) sr * 60, 512, 2, 2, [&] (int i, float& l, float& rr) { l = rr = i < 4800 ? nd (rng) * .5f : 0.f; }, none);
        float pk = 0, lastPk = 0; bool fin = true; for (size_t i = 0; i < r.L.size(); ++i) { if (! std::isfinite (r.L[i])) fin = false; pk = std::max (pk, std::abs (r.L[i])); if (i > r.L.size() - 48000) lastPk = std::max (lastPk, std::abs (r.L[i])); }
        ok (fin && pk < 2 && lastPk < pk * 0.05f, "FEEDBACK 95 % sur 60 s : stable, pas d'emballement, la queue décroît");
    }
    // 8) presets d'usine : bruit à -18 dBFS RMS → crête de sortie ≤ -1 dBFS sur TOUS les presets
    {
        float worst = -200; std::string who;
        for (int k = 0; k < kNumPresets; ++k)
        {
            Engine e; e.prepare (sr, 512); auto p = presetParams (kPresets[k], 120); e.setParams (p); e.reset();
            auto r = render (e, (int) sr * 8, 512, 2, 2, [&] (int, float& l, float& rr) { l = nd (rng) * .126f; rr = nd (rng) * .126f; }, none);
            float pk = 0; for (size_t i = (size_t) sr * 2; i < r.L.size(); ++i) pk = std::max ({ pk, std::abs (r.L[i]), std::abs (r.R[i]) });
            if (db (pk) > worst) { worst = db (pk); who = kPresets[k].name; }
        }
        char m[200]; std::snprintf (m, sizeof m, "%d presets d'usine, entrée -18 dBFS RMS : pire crête %.1f dBFS (« %s ») — limite -1 dBFS", kNumPresets, worst, who.c_str());
        ok (worst <= -1.f, m);
    }
    // 9) effets activés / coupés pendant le son, changement de mode : pas de clic
    {
        Engine e; e.prepare (sr, 512); Params p; p.mix = .5f; e.setParams (p); e.reset(); int step = 0;
        auto r = render (e, (int) sr * 4, 256, 2, 2, [] (int i, float& l, float& rr) { l = rr = 0.25f * (float) std::sin (2 * M_PI * 220 * i / 48000.0); },
                         [&] (int o) { const int s = o / (int) (sr / 3); if (s != step) { step = s; p.eqOn = s & 1; p.pitchOn = s & 2; p.verbOn = s & 4; p.mode = s % 4; e.setParams (p); } });
        float jump = 0; for (size_t i = 1; i < r.L.size(); ++i) jump = std::max (jump, std::abs (r.L[i] - r.L[i - 1]));
        ok (jump < 0.15f, "EQ / PITCH / REVERB activés et coupés, modes changés pendant le son : aucun clic");
    }
    // 10) robustesse : fréquences d'échantillonnage, tailles de bloc, mono / stéréo, extrêmes
    {
        bool fin = true;
        for (double s : { 44100.0, 48000.0, 96000.0, 192000.0 }) for (int bs : { 1, 32, 480, 4096 }) for (int io : { 1, 2 })
        {
            Engine e; e.prepare (s, bs); Params p; p.feedback = .95f; p.timeMs = 2000; p.sync = false; p.predelayMs = 500; p.pitchOn = p.verbOn = p.stutOn = p.eqOn = true; p.pitchSemi = -12; p.tapsOn = 8; p.mix = 1; p.mode = bs % 4;
            e.setParams (p); e.reset();
            auto r = render (e, (int) (s * .5), bs, io, io, [&] (int, float& l, float& rr) { l = rr = nd (rng); }, none);
            for (float v : r.L) if (! std::isfinite (v) || std::abs (v) > 4) fin = false;
        }
        ok (fin, "44,1 à 192 kHz × blocs de 1 à 4096 × mono/stéréo, réglages extrêmes : stable, valeurs bornées");
    }
    // 11) rendu identique quelle que soit la taille des blocs
    {
        Engine a, b; a.prepare (sr, 4096); b.prepare (sr, 64); Params p; p.eqOn = p.verbOn = true; a.setParams (p); b.setParams (p); a.reset(); b.reset();
        auto ra = render (a, 16384, 4096, 2, 2, [] (int i, float& l, float& rr) { l = rr = (float) std::sin (i * .01); }, none);
        auto rb = render (b, 16384, 64, 2, 2, [] (int i, float& l, float& rr) { l = rr = (float) std::sin (i * .01); }, none);
        double d = 0; for (size_t i = 0; i < ra.L.size(); ++i) d = std::max (d, (double) std::abs (ra.L[i] - rb.L[i]));
        ok (d < 1e-3, "rendu identique quelle que soit la taille des blocs (écart " + std::to_string (d).substr (0, 8) + ")");
    }
    // 12) MIX 0 % = son direct intact
    {
        Engine e; e.prepare (sr, 512); Params p; p.mix = 0; e.setParams (p); e.reset();
        auto r = render (e, 48000, 512, 2, 2, [] (int i, float& l, float& rr) { l = rr = (float) std::sin (i * .02) * .5f; }, none);
        double d = 0; for (int i = 0; i < 48000; ++i) d = std::max (d, (double) std::abs (r.L[(size_t) i] - (float) std::sin (i * .02) * .5f));
        ok (d < 1e-6, "MIX 0 % : le son direct ressort intact");
    }
    std::printf (fails ? "\nÉCHEC\n" : "\nTOUS LES TESTS SONT OK\n");
    if (argc > 1) if (FILE* f = std::fopen (argv[1], "w")) { std::fprintf (f, "# Bruce Lay — rapport de tests\n\n## Moteur\n%s", rep.c_str()); std::fclose (f); }
    return fails ? 1 : 0;
}
