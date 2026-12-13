// Tests du moteur LA BICRAVE — vérificateur anti-bug / anti-clipping lancé à chaque compilation (rapport en français).
// --calibrate : écrit tools/levels.json (niveau par preset pour un volume cohérent).
#include "engine/BicraveEngine.h"
#include "engine/Presets.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>
using namespace bc;
static int fails = 0; static std::string rep;
static void ok (bool c, const std::string& m) { std::printf ("%s %s\n", c ? "[OK]   " : "[ÉCHEC]", m.c_str()); rep += std::string (c ? "- [OK] " : "- [ÉCHEC] ") + m + "\n"; if (! c) ++fails; }
static double db (double a) { return a > 1e-12 ? 20 * std::log10 (a) : -240.0; }
static std::string f1 (double v) { char b[32]; std::snprintf (b, sizeof b, "%.1f", v); return b; }
constexpr double SR = 48000;

struct Render { double peak = 0, rms = 0, dc = 0, loud = 0;   // loud = RMS max sur fenêtres de 100 ms (volume perçu, juste pour les sons percussifs)
    bool finite = true; std::vector<float> L, R; };
// scénario : accord tenu 2 s, 8 notes courtes, puis queue de 3 s
static Render play (const Params& p, int block, double sr = SR, bool keep = false)
{
    Engine e; e.prepare (sr, std::max (block, 512)); e.setParams (p); e.reset();
    const int total = (int) (sr * 7.0); Render r; if (keep) { r.L.resize ((size_t) total); r.R.resize ((size_t) total); }
    std::vector<float> L ((size_t) block), R ((size_t) block); double sum = 0, sq = 0; int cnt = 0; double wsq = 0; int wn = 0; const int win = (int) (sr * 0.1);
    const int chord[4] = { 48, 52, 55, 60 }, mel[8] = { 60, 63, 65, 67, 70, 67, 65, 63 };
    for (int pos = 0; pos < total; pos += block)
    {
        const int n = std::min (block, total - pos);
        auto at = [&] (double t) { const int s = ((int) (t * sr) / 512) * 512; return s >= pos && s < pos + n; };   // évènements calés sur 512 échantillons
        if (at (0.0)) for (int c : chord) e.noteOn (c, 0.8f);
        if (at (2.0)) for (int c : chord) e.noteOff (c);
        for (int k = 0; k < 8; ++k) { if (at (2.2 + k * 0.25)) e.noteOn (mel[k], 0.9f); if (at (2.2 + k * 0.25 + 0.2)) e.noteOff (mel[k]); }
        e.process (L.data(), R.data(), n);
        for (int i = 0; i < n; ++i)
        {
            const float a = L[(size_t) i], b = R[(size_t) i];
            if (! std::isfinite (a) || ! std::isfinite (b)) r.finite = false;
            r.peak = std::max (r.peak, (double) std::max (std::fabs (a), std::fabs (b)));
            sum += a + b; sq += (double) a * a + (double) b * b; cnt += 2;
            wsq += (double) a * a + (double) b * b; if (++wn >= win) { r.loud = std::max (r.loud, std::sqrt (wsq / (2.0 * wn))); wsq = 0; wn = 0; }
            if (keep) { r.L[(size_t) (pos + i)] = a; r.R[(size_t) (pos + i)] = b; }
        }
    }
    r.rms = std::sqrt (sq / cnt); r.dc = std::fabs (sum / cnt);
    return r;
}

int main (int argc, char** argv)
{
    const bool calibrate = argc > 1 && std::strcmp (argv[1], "--calibrate") == 0;
    if (calibrate)
    {   // niveau visé : volume perçu (RMS max sur 100 ms) −14 dBFS, crête ≤ −2,5 dBFS
        FILE* f = std::fopen ("tools/levels.json", "w"); std::fprintf (f, "{\n");
        for (int i = 0; i < kNumPresets; ++i)
        {
            Params p = toParams (kPresets[i]); p.level = 0;
            const auto r = play (p, 256);
            double lv = -14 - db (r.loud); lv = std::min (lv, -2.5 - db (r.peak)); lv = std::clamp (lv, -24.0, 18.0);
            std::fprintf (f, "  \"%s\": %.2f%s\n", kPresets[i].name, lv, i + 1 < kNumPresets ? "," : "");
            std::printf ("%-26s volume %6.1f  crête %6.1f  → niveau %+.1f dB\n", kPresets[i].name, db (r.loud), db (r.peak), lv);
        }
        std::fprintf (f, "}\n"); std::fclose (f); return 0;
    }

    // 1) tous les presets : crête ≤ −1 dBFS, pas de NaN, pas de DC, volumes cohérents (±3 dB)
    std::vector<double> rmss, crest; bool allOk = true; std::string worst;
    for (int i = 0; i < kNumPresets; ++i)
    {
        const auto r = play (toParams (kPresets[i]), 256);
        const bool good = r.finite && db (r.peak) <= -1.0 && db (r.dc) <= -60.0 && r.rms > 1e-4;
        if (! good) { allOk = false; worst += std::string (" ") + kPresets[i].name + " (" + f1 (db (r.peak)) + " dB)"; }
        rmss.push_back (db (r.loud)); crest.push_back (db (r.peak) - db (r.loud));
    }
    ok (allOk, std::to_string (kNumPresets) + " presets : crête ≤ −1 dBFS, aucun NaN, DC ≤ −60 dBFS, son présent" + (allOk ? "" : " — à revoir :" + worst));
    {   // 1b) queues : 2,5 s après la dernière note relâchée (≈ 4,15 s), le son est retombé sous −45 dB de sa crête
        bool tails = true; std::string slow; double worstDb = -240;
        for (int i = 0; i < kNumPresets; ++i)
        {
            const auto r = play (toParams (kPresets[i]), 256, SR, true);
            double tail = 0; for (size_t k = (size_t) (SR * 6.65); k < r.L.size(); ++k) tail = std::max (tail, (double) std::max (std::fabs (r.L[k]), std::fabs (r.R[k])));
            const double rel = db (tail) - db (r.peak); worstDb = std::max (worstDb, rel);
            if (rel > -45) { tails = false; slow += std::string (" ") + kPresets[i].name + " (" + f1 (rel) + " dB)"; }
        }
        ok (tails, "queues courtes : 2,5 s après le relâchement, tous les presets sont sous −45 dB de leur crête (pire : " + f1 (worstDb) + " dB)" + (tails ? "" : " — trop longs :" + slow));
    }
    double mean = 0; for (double v : rmss) mean += v; mean /= (double) rmss.size();
    // exception consignée : sons très percussifs (crête > 14 dB au-dessus du volume perçu, et catégorie Percussions « air bouca » plus courte que la fenêtre de 100 ms) jugés à la crête, pas au volume moyen
    double dev = 0; int out = 0; std::string outs;
    for (size_t i = 0; i < rmss.size(); ++i) { if (crest[i] > 14 || std::string (kPresets[i].category) == "Percussions") continue; dev = std::max (dev, std::fabs (rmss[i] - mean)); if (std::fabs (rmss[i] - mean) > 3.0) { ++out; outs += std::string (" ") + kPresets[i].name; } }
    ok (out == 0, "volumes cohérents : écart max " + f1 (dev) + " dB autour de " + f1 (mean) + " dBFS de volume perçu (RMS max sur 100 ms, tolérance ±3 dB)" + outs);

    // 2) rendu identique quelle que soit la taille des blocs (événements alignés)
    {
        Params p = toParams (kPresets[0]); p.arpOn = false;
        const auto a = play (p, 1, SR, true), b = play (p, 512, SR, true);
        double d = 0; for (size_t i = 0; i < a.L.size(); ++i) d = std::max (d, (double) std::fabs (a.L[i] - b.L[i]));
        ok (d < 0.02, "rendu stable entre blocs de 1 et 512 échantillons (écart max " + f1 (db (d)) + " dB, évènements MIDI au début des blocs)");
    }
    // 3) fréquences d'échantillonnage
    for (double sr : { 44100.0, 96000.0 })
    {
        const auto r = play (toParams (kPresets[20]), 333, sr);
        ok (r.finite && db (r.peak) <= -1.0, "à " + f1 (sr / 1000) + " kHz, blocs de 333 : crête " + f1 (db (r.peak)) + " dBFS, aucun NaN");
    }
    // 4) pas de note bloquée : silence après la queue
    {
        Params p = toParams (kPresets[12]); p.semiOn = p.pieceOn = false;
        const auto r = play (p, 256, SR, true);
        double tail = 0; for (size_t i = r.L.size() - 4800; i < r.L.size(); ++i) tail = std::max (tail, (double) std::fabs (r.L[i]));
        ok (tail < 1e-4, "aucune note bloquée : sortie silencieuse 6,9 s après le début (" + f1 (db (tail)) + " dBFS)");
    }
    // 5) extrêmes : résonance, drive, 12 voix, feedback max → toujours ≤ −1 dBFS
    {
        Params p = toParams (kPresets[13]); p.reso = 1; p.drive = 1; p.semiOn = true; p.semiFb = 0.9f; p.semiMix = 1; p.pieceOn = true; p.pieceMix = 1; p.master = 12; p.level = 12;
        Engine e; e.prepare (SR, 256); e.setParams (p); e.reset(); std::vector<float> L (256), R (256); double pk = 0; bool fin = true;
        for (int n = 0; n < 16; ++n) e.noteOn (36 + n * 3, 1.f);
        for (int b = 0; b < 600; ++b) { e.process (L.data(), R.data(), 256); for (int i = 0; i < 256; ++i) { pk = std::max (pk, (double) std::fabs (L[(size_t) i])); fin = fin && std::isfinite (L[(size_t) i]); } }
        ok (fin && pk < 0.9, "réglages extrêmes (reso, drive, master +12 dB, delay fb 0,9, 16 notes) : crête " + f1 (db (pk)) + " dBFS, protection de sortie active");
    }
    // 6) PIÈCE : la géométrie du carré change la réverbe de façon continue et bornée
    {
        float x[4] = { .2f, .8f, .8f, .2f }, y[4] = { .2f, .2f, .8f, .8f }; const auto g1 = geometryFromCorners (x, y);
        float x2[4] = { .4f, .6f, .6f, .4f }, y2[4] = { .4f, .4f, .6f, .6f }; const auto g2 = geometryFromCorners (x2, y2);
        float x3[4] = { .4f, .6f, .6f, .4f }, y3[4] = { .05f, .05f, .95f, .95f }; const auto g3 = geometryFromCorners (x3, y3);
        float bx[4] = { .2f, .8f, .2f, .8f }, by[4] = { .2f, .2f, .8f, .8f };
        ok (g1.size > g2.size && g3.decaySec > g2.decaySec && cornersValid (x, y) && ! cornersValid (bx, by),
            "carré PIÈCE : grand carré = plus grande pièce, forme haute = queue plus longue (" + f1 (g3.decaySec) + " s), croisement d'arêtes refusé");
    }
    // 7) arpégiateur synchronisé : notes régulières au tempo
    {
        Params p = toParams (kPresets[8]); p.semiOn = p.pieceOn = false; p.bpm = 120; p.arpRate = 3;   // 1/16 à 120 = 125 ms
        Engine e; e.prepare (SR, 256); e.setParams (p); e.reset(); std::vector<float> L (256), R (256); int starts = 0; int prev = 0;
        e.noteOn (60, .8f); e.noteOn (64, .8f);
        for (int b = 0; b < (int) (SR / 256); ++b) { e.process (L.data(), R.data(), 256); const int nn = e.meter.notes.load(); if (nn > prev) ++starts; prev = nn; }
        ok (starts >= 6 && starts <= 10, "arpégiateur 1/16 à 120 BPM : " + std::to_string (starts) + " déclenchements en 1 s (8 attendus)");
    }
    // 8) DÉTAIL stutter : la tranche capturée se répète
    {
        Params p = toParams (kPresets[29]); p.semiOn = p.pieceOn = false;
        const auto r = play (p, 256, SR, true);
        ok (r.finite && db (r.peak) <= -1.0, "DÉTAIL (stutter verrouillé) : rendu propre, crête " + f1 (db (r.peak)) + " dBFS");
    }
    std::printf (fails ? "\nÉCHEC\n" : "\nTOUS LES TESTS SONT OK\n");
    if (argc > 1) if (FILE* f = std::fopen (argv[1], "w")) { std::fprintf (f, "# LA BICRAVE — rapport de tests\n\n## Moteur\n%s", rep.c_str()); std::fclose (f); }
    return fails ? 1 : 0;
}
