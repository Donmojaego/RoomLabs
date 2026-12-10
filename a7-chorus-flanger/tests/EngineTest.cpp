// Tests du moteur A7 CHORUS / FLANGER — vérificateur anti-bug / anti-clipping (rapport en français).
#include "engine/A7Engine.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <random>
#include <string>
#include <vector>
using namespace a7;
static int fails = 0; static std::string rep;
static void ok (bool c, const std::string& m) { std::printf ("%s %s\n", c ? "[OK]   " : "[ÉCHEC]", m.c_str()); rep += std::string (c ? "- [OK] " : "- [ÉCHEC] ") + m + "\n"; if (! c) ++fails; }
static double db (double a) { return a > 1e-12 ? 20 * std::log10 (a) : -240.0; }
static std::string f1 (double v) { char b[32]; std::snprintf (b, sizeof b, "%.1f", v); return b; }
static const double PI = 3.14159265358979;

static std::vector<float> sig (int n, double sr, int kind)
{   // 0 : sinus 220 Hz −6 dBFS, 1 : bruit −12 dBFS RMS, 2 : mélange sinus + bruit proche de 0 dBFS crête
    std::vector<float> v ((size_t) n); std::mt19937 r (7); std::normal_distribution<float> g (0, 1);
    for (int i = 0; i < n; ++i)
    {
        const float s = (float) std::sin (2 * PI * 220 * i / sr);
        v[(size_t) i] = kind == 0 ? 0.5f * s : kind == 1 ? std::clamp (0.25f * g (r), -0.95f, 0.95f) : std::clamp (0.6f * s + 0.12f * g (r), -0.89f, 0.89f);
    }
    return v;
}
struct Out { std::vector<float> L, R; };
static Out run (Engine& e, const std::vector<float>& x, int block, bool stereo = true)
{
    Out o { x, x };
    for (size_t p = 0; p < x.size(); p += (size_t) block)
    {
        const int n = (int) std::min ((size_t) block, x.size() - p);
        e.process (o.L.data() + p, o.R.data() + p, stereo ? 2 : 1, n);
    }
    return o;
}
static Params fromPreset (int i, int mode)
{
    Params p; p.mode = mode; Bank& b = kPresets[i].bank[0] == 'C' ? p.ch : p.fl;
    b.rate = kPresets[i].rate; b.depth = kPresets[i].depth; b.feedback = kPresets[i].fb; b.mix = kPresets[i].mix; return p;
}

int main (int argc, char** argv)
{
    const double SR = 48000; const int N = (int) SR * 4;
    // 1) Mix 0 et bypass : le sec passe à gain unitaire
    {
        Engine e; e.prepare (SR, 512); Params p; p.mode = Dual; p.ch.mix = 0; p.fl.mix = 0; e.setParams (p); e.reset();
        auto x = sig (N, SR, 1); auto o = run (e, x, 256); double d = 0; for (size_t i = 0; i < x.size(); ++i) d = std::max (d, (double) std::fabs (o.L[i] - x[i]));
        Engine b; b.prepare (SR, 512); Params q = fromPreset (6, Dual); q.bypass = true; b.setParams (q); b.reset(); auto ob = run (b, x, 256);
        double d2 = 0; for (size_t i = 0; i < x.size(); ++i) d2 = std::max (d2, (double) std::fabs (ob.L[i] - x[i]));
        ok (d < 1e-6 && d2 < 1e-6, "Mix 0 % et bypass : sortie = entrée (écart " + f1 (db (std::max (d, d2))) + " dB)");
    }
    // 2) 8 presets × 3 modes × 3 signaux : pas de NaN, crête ≤ crête d'entrée + 1 dB et ≤ −1 dBFS
    {
        bool good = true; double worst = -200; std::string bad;
        for (int i = 0; i < 8; ++i) for (int m : { Chorus, Flanger, Dual }) for (int k : { 0, 1, 2 })
        {
            Engine e; e.prepare (SR, 512); Params p = fromPreset (i, m); e.setParams (p); e.reset();
            auto x = sig (N, SR, k); double pin = 0; for (float v : x) pin = std::max (pin, (double) std::fabs (v));
            auto o = run (e, x, 333); double pk = 0; bool fin = true;
            for (size_t j = 0; j < x.size(); ++j) { fin = fin && std::isfinite (o.L[j]) && std::isfinite (o.R[j]); pk = std::max (pk, (double) std::max (std::fabs (o.L[j]), std::fabs (o.R[j]))); }
            worst = std::max (worst, db (pk) - db (pin));
            if (! fin || db (pk) > db (pin) + 1.0 || (k < 2 && db (pk) > -1.0) || db (pk) > -0.9) { good = false; bad += std::string (" ") + kPresets[i].name + "/" + std::to_string (m) + "/" + std::to_string (k); }
        }
        ok (good, "8 presets × 3 modes × 3 signaux : aucune valeur invalide, crête ≤ entrée + 1 dB, ≤ −1 dBFS aux niveaux nominaux et ≤ −0,9 dBFS avec une entrée à −1 dBFS (pire écart " + f1 (worst) + " dB)" + bad);
    }
    // 3) réglages extrêmes (feedback ±85 %, depth 100 %, rate 8 Hz) en DUAL : stable
    for (float fb : { 0.85f, -0.85f })
    {
        Engine e; e.prepare (SR, 512); Params p; p.mode = Dual; p.ch = { 8, 1, fb, 1 }; p.fl = { 8, 1, fb, 1 }; e.setParams (p); e.reset();
        auto x = sig (N, SR, 2); auto o = run (e, x, 64); double pk = 0; bool fin = true;
        for (float v : o.L) { fin = fin && std::isfinite (v); pk = std::max (pk, (double) std::fabs (v)); }
        ok (fin && pk < 1.0, "extrêmes en DUAL (feedback " + f1 (fb * 100) + " %, depth 100 %, 8 Hz) : stable, crête " + f1 (db (pk)) + " dBFS");
    }
    // 4) rendu identique quelle que soit la taille des blocs
    {
        Engine a, b; a.prepare (SR, 4096); b.prepare (SR, 4096); Params p = fromPreset (5, Flanger); a.setParams (p); b.setParams (p); a.reset(); b.reset();
        auto x = sig (48000, SR, 1); auto oa = run (a, x, 4096), ob = run (b, x, 37); double d = 0;
        for (size_t i = 0; i < x.size(); ++i) d = std::max (d, (double) std::fabs (oa.L[i] - ob.L[i]));
        ok (d < 1e-5, "rendu identique avec des blocs de 4096 et de 37 échantillons");
    }
    // 5) l'effet agit vraiment : chorus = modulation de hauteur, flanger = peigne qui balaie
    {
        Engine e; e.prepare (SR, 512); Params p = fromPreset (2, Chorus); e.setParams (p); e.reset();
        auto x = sig (N, SR, 0); auto o = run (e, x, 256); double diff = 0; for (size_t i = N / 2; i < x.size(); ++i) diff += std::fabs (o.L[i] - x[i]);
        Engine f; f.prepare (SR, 512); Params q = fromPreset (6, Flanger); f.setParams (q); f.reset();
        auto xn = sig (N, SR, 1); auto of = run (f, xn, 256); double d2 = 0; for (size_t i = N / 2; i < xn.size(); ++i) d2 += std::fabs (of.L[i] - xn[i]);
        ok (diff / (N / 2) > 0.02 && d2 / (N / 2) > 0.02, "les effets modifient bien le signal (écart moyen chorus " + f1 (db (diff / (N / 2))) + " dB, flanger " + f1 (db (d2 / (N / 2))) + " dB)");
    }
    // 6) compatibilité mono : en chorus, la somme L+R ne s'effondre pas
    {
        Engine e; e.prepare (SR, 512); Params p = fromPreset (1, Chorus); e.setParams (p); e.reset();
        auto x = sig (N, SR, 1); auto o = run (e, x, 256); double sIn = 0, sMono = 0;
        for (size_t i = N / 2; i < x.size(); ++i) { sIn += (double) x[i] * x[i]; const double m = 0.5 * (o.L[i] + o.R[i]); sMono += m * m; }
        ok (db (std::sqrt (sMono / sIn)) > -6.0, "compatibilité mono (Wide Ensemble) : somme L+R à " + f1 (db (std::sqrt (sMono / sIn))) + " dB de l'entrée (aucune annulation profonde, seuil −6 dB)");
    }
    // 7) synchro : 1/4 à 120 BPM = 2 Hz ; repli à 120 BPM si tempo invalide
    {
        Bank b; b.sync = true; b.div = 3;
        ok (std::fabs (Stage::rateHz (b, 120) - 2.0) < 1e-9 && std::fabs (Stage::rateHz (b, 0) - 2.0) < 1e-9 && std::fabs (Stage::rateHz (b, 90) - 1.5) < 1e-9,
            "SYNC : 1/4 = 2 Hz à 120 BPM, 1,5 Hz à 90 BPM, repli à 120 BPM sans tempo valide");
    }
    // 8) silence : faisceau éteint (seuil −72 dBFS) et sortie silencieuse
    {
        Engine e; e.prepare (SR, 512); Params p = fromPreset (5, Dual); e.setParams (p); e.reset();
        std::vector<float> x ((size_t) N, 0.f); auto o = run (e, x, 256); double pk = 0; for (float v : o.L) pk = std::max (pk, (double) std::fabs (v));
        ok (pk == 0.0 && e.chorus.snap.wet.load() == 0.f && e.flanger.snap.wet.load() == 0.f, "silence en entrée : sortie silencieuse, faisceaux éteints");
    }
    // 9) changement de mode en lecture : pas de saut
    {
        Engine e; e.prepare (SR, 512); Params p = fromPreset (1, Chorus); p.fl.mix = .6f; p.fl.depth = .6f; e.setParams (p); e.reset();
        auto x = sig (N, SR, 0); std::vector<float> L = x, R = x; double maxStep = 0; float prev = 0;
        for (size_t s = 0; s < x.size(); s += 256) { if (s == x.size() / 2) { p.mode = Flanger; e.setParams (p); } e.process (L.data() + s, R.data() + s, 2, 256); }
        for (size_t i = 1; i < L.size(); ++i) { maxStep = std::max (maxStep, (double) std::fabs (L[i] - prev)); prev = L[i]; }
        ok (maxStep < 0.1, "passage Chorus → Flanger en lecture : variation max entre échantillons " + f1 (maxStep * 100) + " % (aucun clic)");
    }
    for (double sr : { 44100.0, 96000.0 })
    {
        Engine e; e.prepare (sr, 1024); Params p = fromPreset (6, Dual); e.setParams (p); e.reset();
        auto x = sig ((int) sr * 2, sr, 2); auto o = run (e, x, 1); bool fin = true; double pk = 0; for (float v : o.L) { fin = fin && std::isfinite (v); pk = std::max (pk, (double) std::fabs (v)); }
        ok (fin && pk < 0.95, "à " + f1 (sr / 1000) + " kHz, blocs d'un échantillon : stable, crête " + f1 (db (pk)) + " dBFS");
    }
    std::printf (fails ? "\nÉCHEC\n" : "\nTOUS LES TESTS SONT OK\n");
    if (argc > 1) if (FILE* f = std::fopen (argv[1], "w")) { std::fprintf (f, "# A7 CHORUS / FLANGER — rapport de tests\n\n## Moteur\n%s", rep.c_str()); std::fclose (f); }
    return fails ? 1 : 0;
}
