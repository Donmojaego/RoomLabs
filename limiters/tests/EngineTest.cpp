#define _USE_MATH_DEFINES
// Tests du moteur L7 / L701 (sans DAW). Écrit un rapport Markdown si un chemin est donné.
#include "engine/LimiterEngine.h"
#include <cstdio>
#include <cmath>
#include <vector>
#include <string>
#include <random>
#include <algorithm>

using namespace rl7;
static std::string rep; static int fails = 0;
static void line (bool ok, const std::string& t) { rep += std::string (ok ? "- [OK] " : "- [ÉCHEC] ") + t + "\n"; if (! ok) ++fails; std::printf ("%s %s\n", ok ? "[OK]   " : "[ÉCHEC]", t.c_str()); }
static float db (float g) { return g > 1e-9f ? 20.f * std::log10 (g) : -180.f; }
// crête vraie mesurée indépendamment : interpolation 8× par sinus cardinal long (64 points)
static float truePeak8 (const std::vector<float>& x)
{
    float pk = 0; const int N = (int) x.size();
    for (int i = 0; i < N; ++i)
    {
        pk = std::max (pk, std::abs (x[(size_t) i]));
        if (i < 32 || i >= N - 33) continue;        // bords : pas assez de points pour interpoler
        for (int f = 1; f < 8; ++f)
        {
            double t = f / 8.0, y = 0, ws = 0;
            for (int k = -32; k <= 32; ++k) { const double u = t - k; const double s = std::sin (M_PI * u) / (M_PI * u); const double w = 0.5 + 0.5 * std::cos (M_PI * u / 33); ws += s * w; const int j = i + k; if (j < 0 || j >= N) continue; y += x[(size_t) j] * s * w; }
            y /= ws;
            pk = std::max (pk, (float) std::abs (y));
        }
    }
    return pk;
}
static void run (Engine& e, std::vector<float>& L, std::vector<float>& R, int block, bool stereo = true)
{
    for (int p = 0; p < (int) L.size(); p += block) { const int n = std::min (block, (int) L.size() - p); e.process (L.data() + p, stereo ? R.data() + p : nullptr, n); }
}

int main (int argc, char** argv)
{
    rep = "# Rapport de tests — moteur L7 / L701\n\n";
    const Mode modes[] = { Mode::L7, Mode::Analog, Mode::Optical, Mode::Electro, Mode::Digital };
    const char* mname[] = { "L7", "ANALOG", "OPTICAL", "ELECTRO", "DIGITAL" };
    std::mt19937 rng (7); std::uniform_real_distribution<float> U (-1, 1);

    // 1. plafond true peak : plusieurs fréquences d'échantillonnage, tailles de bloc, niveaux et modes
    {
        bool allOk = true; float worst = -100;
        for (double sr : { 44100.0, 48000.0, 88200.0, 96000.0, 192000.0 })
            for (int mi = 0; mi < 5; ++mi)
                for (float inDb : { 0.f, 6.f, 18.f })
                {
                    Engine e; e.prepare (sr, 2048, 2); Params p; p.mode = modes[mi]; p.inputDb = inDb; p.ceilingDbtp = -1.f; e.setParams (p); e.reset();
                    const int N = (int) (sr * 0.5); std::vector<float> L ((size_t) N), R ((size_t) N);
                    for (int i = 0; i < N; ++i) { const double t = i / sr; L[(size_t) i] = (float) (0.5 * std::sin (2 * M_PI * 997 * t) + 0.35 * std::sin (2 * M_PI * 7919 * t) + 0.15 * U (rng)); R[(size_t) i] = L[(size_t) i] * 0.8f; }
                    for (int k = 0; k < N; k += 4000) L[(size_t) k] = 0.99f;     // transitoires
                    const int blocks[] = { 1, 64, 512, 2048 }; run (e, L, R, blocks[(mi + (int) inDb) % 4]);
                    const std::vector<float> Ls (L.begin() + N / 4, L.end()), Rs (R.begin() + N / 4, R.end());
                    const float tp = db (std::max (truePeak8 (Ls), truePeak8 (Rs)));
                    worst = std::max (worst, tp); if (tp > -1.f + 0.1f) { allOk = false; std::printf ("   dépassement : %.0f Hz mode %s entrée +%.0f dB → %.2f dBTP\n", sr, mname[mi], inDb, tp); }
                }
        char b[200]; std::snprintf (b, sizeof b, "plafond -1 dBTP respecté (5 fréquences × 5 modes × 3 niveaux, blocs 1/64/512/2048) — pire crête vraie mesurée : %.2f dBTP (tolérance 0,1 dB)", worst);
        line (allOk, b);
    }
    // 2. latence annoncée exacte : une impulsion ressort exactement à latencySamples()
    for (double sr : { 44100.0, 48000.0, 96000.0 })
    {
        Engine e; e.prepare (sr, 512, 2); Params p; p.ceilingDbtp = 0.f; e.setParams (p); e.reset();
        std::vector<float> L (4096, 0.f), R (4096, 0.f); L[100] = R[100] = 0.25f; run (e, L, R, 512);
        int at = -1; for (int i = 0; i < 4096; ++i) if (std::abs (L[(size_t) i]) > 0.1f) { at = i; break; }
        char b[160]; std::snprintf (b, sizeof b, "latence %.1f kHz : %d échantillons annoncés, impulsion ressortie à +%d", sr / 1000, e.latencySamples(), at - 100);
        line (at - 100 == e.latencySamples(), b);
    }
    // 3. stéréo liée : crête à gauche seulement → même réduction à droite (image conservée)
    {
        Engine e; e.prepare (48000, 512, 2); Params p; p.inputDb = 12; p.ceilingDbtp = -1; e.setParams (p); e.reset();
        const int N = 48000; std::vector<float> L (N), R (N), L0, R0;
        for (int i = 0; i < N; ++i) { L[(size_t) i] = 0.9f * (float) std::sin (i * 0.05); R[(size_t) i] = 0.1f * (float) std::sin (i * 0.031); }
        L0 = L; R0 = R; run (e, L, R, 512); const int la = e.latencySamples(); double worst = 0;
        for (int i = N / 2; i < N; ++i) { const float gl = std::abs (L0[(size_t) (i - la)]) > 0.3f * 0.9f ? L[(size_t) i] / (L0[(size_t) (i - la)] * 3.981f) : 0; const float gr = std::abs (R0[(size_t) (i - la)]) > 0.05f ? R[(size_t) i] / (R0[(size_t) (i - la)] * 3.981f) : 0; if (gl > 0 && gr > 0) worst = std::max (worst, (double) std::abs (db (gl) - db (gr))); }
        char b[160]; std::snprintf (b, sizeof b, "stéréo liée : crête à gauche seulement → écart de réduction gauche/droite %.3f dB (image conservée)", worst);
        line (worst < 0.5, b);
        Engine e2; e2.prepare (48000, 512, 2); e2.setParams (p); e2.reset(); std::vector<float> A (N), B (N);
        for (int i = 0; i < N; ++i) { A[(size_t) i] = 0.1f * (float) std::sin (i * 0.031); B[(size_t) i] = 0.9f * (float) std::sin (i * 0.05); }
        run (e2, A, B, 512); line (std::abs (truePeak8 (std::vector<float> (B.begin() + N / 2, B.end())) - truePeak8 (std::vector<float> (L.begin() + N / 2, L.end()))) < 0.01f, "stéréo liée : crête à droite seulement → même résultat en miroir");
    }
    // 4. mono : un seul canal, plafond respecté
    {
        Engine e; e.prepare (48000, 256, 1); Params p; p.inputDb = 12; p.ceilingDbtp = -0.3f; e.setParams (p); e.reset();
        std::vector<float> L (48000), R; for (int i = 0; i < 48000; ++i) L[(size_t) i] = 0.8f * (float) std::sin (i * 0.13); run (e, L, R, 256, false);
        const float tp = db (truePeak8 (std::vector<float> (L.begin() + 12000, L.end()))); char b[120]; std::snprintf (b, sizeof b, "mono : plafond -0,3 dBTP, crête vraie %.2f dBTP", tp); line (tp <= -0.1f, b);
    }
    // 5. silence, NaN/infini, sous-niveau transparent
    {
        Engine e; e.prepare (48000, 512, 2); Params p; e.setParams (p); e.reset(); std::vector<float> L (48000, 0.f), R (48000, 0.f); run (e, L, R, 512);
        bool z = true; for (float v : L) z = z && v == 0.f; line (z, "silence en entrée = silence en sortie");
        std::vector<float> A (48000), B (48000); for (int i = 0; i < 48000; ++i) A[(size_t) i] = B[(size_t) i] = 0.1f * (float) std::sin (i * 0.02);
        std::vector<float> A0 = A; Engine e2; e2.prepare (48000, 512, 2); e2.setParams (p); e2.reset(); run (e2, A, B, 512); double d = 0; const int la = e2.latencySamples();
        for (int i = la + 1000; i < 48000; ++i) d = std::max (d, (double) std::abs (A[(size_t) i] - A0[(size_t) (i - la)]));
        line (d < 1e-6, "sous le plafond (-20 dBFS), le signal ressort identique (seulement retardé)");
        bool fin = true; std::vector<float> X (20000), Y (20000); for (int i = 0; i < 20000; ++i) { X[(size_t) i] = U (rng) * 40.f; Y[(size_t) i] = U (rng) * 40.f; }
        Engine e3; e3.prepare (48000, 512, 2); p.inputDb = 24; e3.setParams (p); e3.reset(); run (e3, X, Y, 333); for (int i = 0; i < 20000; ++i) fin = fin && std::isfinite (X[(size_t) i]) && std::abs (X[(size_t) i]) <= 1.f;
        line (fin, "bruit à +32 dBFS, entrée +24 dB : aucune valeur invalide, sortie bornée");
    }
    // 6. les modes changent réellement le comportement (retour mesuré après une salve)
    {
        float rec[5]; for (int mi = 0; mi < 5; ++mi)
        {
            Engine e; e.prepare (48000, 512, 2); Params p; p.mode = modes[mi]; p.inputDb = 12; p.ceilingDbtp = -1; p.releaseMs = 100; e.setParams (p); e.reset();
            std::vector<float> L (48000, 0.f), R (48000, 0.f); for (int i = 0; i < 12000; ++i) L[(size_t) i] = R[(size_t) i] = 0.8f * (float) std::sin (i * 0.05);
            for (int i = 12000; i < 48000; ++i) L[(size_t) i] = R[(size_t) i] = 0.02f * (float) std::sin (i * 0.05);
            run (e, L, R, 480); rec[mi] = 0; for (int p2 = 0; p2 < 48000; p2 += 480) { std::vector<float> a (480), b (480); }
            // temps pour revenir à moins de 1 dB de réduction après la salve
            Engine f; f.prepare (48000, 480, 2); f.setParams (p); f.reset(); std::vector<float> A (48000, 0.f), B (48000, 0.f);
            for (int i = 0; i < 12000; ++i) A[(size_t) i] = B[(size_t) i] = 0.8f * (float) std::sin (i * 0.05);
            for (int i = 12000; i < 48000; ++i) A[(size_t) i] = B[(size_t) i] = 0.02f * (float) std::sin (i * 0.05);
            int k = 0; for (int p2 = 0; p2 < 48000; p2 += 480, ++k) { f.process (A.data() + p2, B.data() + p2, 480); if (p2 > 12000 + 480 && f.meters.grDb.load() < 1.f) { rec[mi] = (p2 - 12000) / 48.f; break; } }
        }
        char b[240]; std::snprintf (b, sizeof b, "modes mesurés (retour sous 1 dB de réduction après une salve, RELEASE 100 ms) : L7 %.0f ms, ANALOG %.0f, OPTICAL %.0f, ELECTRO %.0f, DIGITAL %.0f", rec[0], rec[1], rec[2], rec[3], rec[4]);
        line (rec[3] < rec[1] && rec[2] != rec[4], b);
    }
    // 7. loudness BS.1770 : sinus 1 kHz -23 dBFS stéréo → -23 LUFS ; correction vers la cible sans dépasser le plafond
    {
        LoudnessMeter m; m.prepare (48000);
        for (int i = 0; i < 48000 * 10; ++i) { const float v = (float) (0.0708 * std::sin (2 * M_PI * 1000 * i / 48000.0)); m.push (v, v); }
        char b[160]; std::snprintf (b, sizeof b, "mesure BS.1770 : sinus 1 kHz -23 dBFS stéréo → court terme %.2f, intégré %.2f LUFS (attendu -23 ±0,2)", m.shortTerm(), m.integrated());
        line (std::abs (m.shortTerm() + 23) < 0.2f && std::abs (m.integrated() + 23) < 0.2f, b);
        Engine e; e.prepare (48000, 512, 2); e.setHasLoudness (true); Params p; p.mode = Mode::Optical; p.loudnessOn = true; p.targetLufs = -14; p.ceilingDbtp = -1; e.setParams (p); e.reset();
        const int N = 48000 * 20; std::vector<float> L ((size_t) N), R ((size_t) N);
        for (int i = 0; i < N; ++i) { const double t = i / 48000.0; const float v = (float) (0.06 * std::sin (2 * M_PI * 220 * t) * (0.6 + 0.4 * std::sin (2 * M_PI * 2 * t)) + 0.02 * U (rng)); L[(size_t) i] = v; R[(size_t) i] = v; }
        run (e, L, R, 512); const float tp = db (truePeak8 (std::vector<float> (L.end() - 48000, L.end())));
        std::snprintf (b, sizeof b, "LOUDNESS -14 LUFS : court terme en sortie %.1f LUFS après 20 s, correction %.1f dB, crête vraie %.2f dBTP (plafond -1)", e.meters.shortTerm.load(), e.meters.loudGainDb.load(), tp);
        line (std::abs (e.meters.shortTerm.load() + 14) < 2.0f && tp <= -0.8f, b);
    }
    std::printf ("\n%s\n", fails ? "DES TESTS ONT ÉCHOUÉ" : "TOUS LES TESTS SONT OK");
    if (argc > 1) if (FILE* f = std::fopen (argv[1], "w")) { std::fputs (rep.c_str(), f); std::fclose (f); }
    return fails ? 1 : 0;
}
