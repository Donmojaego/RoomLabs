// Tests du moteur LOOPY (sans JUCE) : calage tempo/tonalité, bouclage sans couture, synchro, mixage, effets.
#include "engine/LoopEngine.h"
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>
using namespace loopy;
static int fails = 0; static std::string rep;
static void line (bool ok, const std::string& s) { std::printf ("%s %s\n", ok ? "OK  " : "FAIL", s.c_str()); rep += std::string ("- [") + (ok ? "OK" : "ÉCHEC") + "] " + s + "\n"; if (! ok) ++fails; }
static double hz (const std::vector<float>& x, int a, int b, double sr)
{   // passages par zéro interpolés
    double first = -1, last = -1; int c = 0;
    for (int i = a + 1; i < b; ++i) if (x[(size_t) i - 1] <= 0 && x[(size_t) i] > 0) { const double t = i - 1 + x[(size_t) i - 1] / (x[(size_t) i - 1] - x[(size_t) i]); if (first < 0) first = t; last = t; ++c; }
    return c > 1 ? (c - 1) * sr / (last - first) : 0;
}
int main (int argc, char** argv)
{
    const double sr = 48000, srcSr = 44100; char b[256];
    // boucle de test : 2 mesures à 100 BPM, sinus 220 Hz qui tombe juste en fin de boucle + clics de grosse caisse
    const int N = loopLengthSamples (2, 100, srcSr);
    Audio src; src.l.resize ((size_t) N); src.r.resize ((size_t) N);
    const double f0 = std::round (220.0 * N / srcSr) * srcSr / N;
    for (int i = 0; i < N; ++i) { const float v = 0.4f * (float) std::sin (2 * 3.14159265358979 * f0 * i / srcSr); src.l[(size_t) i] = src.r[(size_t) i] = v; }
    // 1. longueur exacte au tempo hôte
    for (double host : { 70.0, 100.0, 128.0, 160.0 })
    {
        auto o = stretchLoop (src, srcSr, 100, 2, host, 0, sr);
        std::snprintf (b, sizeof b, "100 → %.0f BPM : %d échantillons (attendu %d), hauteur %.1f Hz (attendu %.1f)", host, o.size(), loopLengthSamples (2, host, sr), hz (o.l, 2000, o.size() - 2000, sr), f0);
        line (o.size() == loopLengthSamples (2, host, sr) && std::abs (hz (o.l, 2000, o.size() - 2000, sr) / f0 - 1) < 0.01, b);
    }
    // 2. transposition
    for (double st : { -5.0, 7.0, 12.0 })
    {
        auto o = stretchLoop (src, srcSr, 100, 2, 120, st, sr); const double want = f0 * std::pow (2, st / 12);
        const double got = hz (o.l, 2000, o.size() - 2000, sr), cents = 1200 * std::log2 (got / want);
        std::snprintf (b, sizeof b, "transposition %+.0f demi-tons : %.1f Hz (écart %.1f cents)", st, got, cents); line (std::abs (cents) < 8, b);
    }
    // 3. bouclage sans couture : saut au point de bouclage comparable au reste
    {
        auto o = stretchLoop (src, srcSr, 100, 2, 87, 3, sr); double mx = 0;
        for (int i = 1; i < o.size(); ++i) mx = std::max (mx, (double) std::abs (o.l[(size_t) i] - o.l[(size_t) i - 1]));
        const double seam = std::abs (o.l[0] - o.l[(size_t) o.size() - 1]);
        std::snprintf (b, sizeof b, "bouclage sans couture : saut %.4f au point de bouclage (max ailleurs %.4f)", seam, mx); line (seam <= mx * 1.2, b);
    }
    // 4. synchro sur la position de l'hôte + mixage + master -3 dB
    {
        Rendered r; r.a = stretchLoop (src, srcSr, 100, 2, 120, 0, sr); r.bars = 2;
        Engine e; e.prepare (sr, 512); Params p; e.setParams (p); e.setTrack (0, &r);
        std::vector<float> L (512), R (512); double ppq = 3.0; e.setTransport (120, ppq, true, true);
        for (int k = 0; k < 40; ++k) { e.process (L.data(), R.data(), 512); ppq += 512 * 2.0 / sr; e.setTransport (120, ppq, true, true); }
        e.process (L.data(), R.data(), 512);
        // valeur attendue : boucle à la position ppq (8 temps de boucle), -3 dB
        const double pos = std::fmod (ppq, 8.0) / 8.0 * r.a.size(); const float want = r.a.l[(size_t) pos] * std::pow (10.f, -3.f / 20.f);
        std::snprintf (b, sizeof b, "lecture calée sur la position de l'hôte et master à -3 dB internes (%.4f / attendu %.4f)", L[0], want); line (std::abs (L[0] - want) < 0.01, b);
        p.t[0].mute = true; e.setParams (p); for (int k = 0; k < 5; ++k) e.process (L.data(), R.data(), 512);
        double a = 0; for (float v : L) a = std::max (a, (double) std::abs (v)); line (a < 1e-4, "mute coupe la piste (sans clic : fondu 5 ms)");
        p.t[0].mute = false; p.t[1].solo = true; e.setParams (p); for (int k = 0; k < 5; ++k) e.process (L.data(), R.data(), 512);
        a = 0; for (float v : L) a = std::max (a, (double) std::abs (v)); line (a < 1e-4, "solo d'une autre piste coupe celle-ci");
    }
    // 5. effets : tous actifs, aucune valeur aberrante ; ORIGINAL rend le son d'origine
    {
        Rendered r; r.a = stretchLoop (src, srcSr, 100, 2, 120, 0, sr); r.bars = 2;
        Engine e; e.prepare (sr, 333); Params p; p.t[0].fx = true; p.stutterOn = true; p.stutterDiv = 3; p.reverseOn = true; p.reverseMode = 1; p.chorusOn = true; p.melodyOn = true; p.melodyAmount = 1;
        e.setParams (p); e.setTrack (0, &r);
        std::vector<float> L (333), R (333); bool fin = true; double pk = 0, ppq = 0;
        for (int k = 0; k < 400; ++k) { e.setTransport (120, ppq, true, true); e.process (L.data(), R.data(), 333); ppq += 333 * 2.0 / sr; for (float v : L) { fin &= std::isfinite (v); pk = std::max (pk, (double) std::abs (v)); } }
        std::snprintf (b, sizeof b, "Stutter 1/32 + Reverse + Chorus + Melody Design : sortie finie, crête %.2f", pk); line (fin && pk <= 1.0, b);
        p.original = true; e.setParams (p);
        for (int k = 0; k < 20; ++k) { e.setTransport (120, ppq, true, true); e.process (L.data(), R.data(), 333); ppq += 333 * 2.0 / sr; }
        const double pos = std::fmod (ppq - 333 * 2.0 / sr, 8.0) / 8.0 * r.a.size(); const float want = r.a.l[(size_t) pos] * std::pow (10.f, -3.f / 20.f);
        std::snprintf (b, sizeof b, "ORIGINAL (A/B) : son d'origine (%.4f / %.4f)", L[0], want); line (std::abs (L[0] - want) < 0.01, b);
    }
    // 6. Stutter : la tranche se répète
    {
        Audio ramp; const int n2 = loopLengthSamples (1, 120, sr); ramp.l.resize ((size_t) n2); ramp.r.resize ((size_t) n2);
        for (int i = 0; i < n2; ++i) ramp.l[(size_t) i] = ramp.r[(size_t) i] = 0.5f * (float) std::sin (i * 0.013) * (float) i / n2;
        Rendered r; r.a = ramp; r.bars = 1; Engine e; e.prepare (sr, 256); Params p; p.t[0].fx = true; p.stutterOn = true; p.stutterDiv = 1; e.setParams (p); e.setTrack (0, &r);
        std::vector<float> L (256), R (256), all; double ppq = 0;
        for (int k = 0; k < 400; ++k) { e.setTransport (120, ppq, true, true); e.process (L.data(), R.data(), 256); ppq += 256 * 2.0 / sr; all.insert (all.end(), L.begin(), L.end()); }
        const int per = (int) (0.5 * 60 / 120 * sr); double d = 0;
        for (int i = 2 * per + 200; i < 2 * per + per - 200; ++i) d = std::max (d, (double) std::abs (all[(size_t) i] - all[(size_t) (i + per)]));
        std::snprintf (b, sizeof b, "Stutter 1/8 : la tranche se répète à l'identique (écart %.5f)", d); line (d < 1e-3, b);
    }
    // 7. piano roll : Play de l'hôte sans note = silence ; Do Ré Mi Fa Sol = un stem chacun, pendant la note
    {
        Rendered rs[5]; for (int t = 0; t < 5; ++t)
        {   // chaque stem a sa propre fréquence pour être reconnu dans la sortie
            const int n2 = loopLengthSamples (1, 120, sr); rs[t].a.l.resize ((size_t) n2); rs[t].a.r.resize ((size_t) n2); rs[t].bars = 1;
            for (int i = 0; i < n2; ++i) rs[t].a.l[(size_t) i] = rs[t].a.r[(size_t) i] = 0.3f * (float) std::sin (2 * 3.14159265358979 * (200.0 + 100 * t) * i / sr) * (i < 64 ? i / 64.f : 1.f);
        }
        auto mk = [&] (Engine& e) { e.prepare (sr, 256); Params p; e.setParams (p); for (int t = 0; t < 5; ++t) e.setTrack (t, &rs[t]); };
        std::vector<float> L (256), R (256);
        { Engine e; mk (e); double ppq = 0, pk = 0;
          for (int k = 0; k < 200; ++k) { e.setTransport (120, ppq, true, false); e.process (L.data(), R.data(), 256); ppq += 256 * 2.0 / sr; for (float v : L) pk = std::max (pk, (double) std::abs (v)); }
          std::snprintf (b, sizeof b, "Play de l'hôte sans note MIDI : LOOPY reste silencieux (crête %.6f)", pk); line (pk < 1e-6, b); }
        // une seule note (Mi = Bass) : seul le stem 2 joue, depuis son début
        { Engine e; mk (e); e.setTransport (120, 5.3, true, false); const int t = e.noteOn (64);
          std::vector<float> all; for (int k = 0; k < 40; ++k) { e.process (L.data(), R.data(), 256); all.insert (all.end(), L.begin(), L.end()); }
          const double f = hz (all, 2000, (int) all.size() - 100, sr);
          const float want = rs[2].a.l[1000] * std::pow (10.f, -3.f / 20.f);
          std::snprintf (b, sizeof b, "note Mi : piste %d (Bass), %.0f Hz (attendu 400), départ au début du stem (%.4f / %.4f)", t, f, all[1000], want);
          line (t == 2 && std::abs (f - 400) < 3 && std::abs (all[1000] - want) < 0.01, b);
          e.noteOff (64); double tail = 0; for (int k = 0; k < 10; ++k) { e.process (L.data(), R.data(), 256); if (k > 2) for (float v : L) tail = std::max (tail, (double) std::abs (v)); }
          std::snprintf (b, sizeof b, "fin de la note : le stem s'arrête (reste %.6f après 16 ms)", tail); line (tail < 1e-4, b); }
        // note plus longue que le stem : il boucle
        { Engine e; mk (e); e.setTransport (120, 0, true, false); e.noteOn (60); const int n2 = rs[0].a.size(); std::vector<float> all;
          while ((int) all.size() < n2 * 2 + 4000) { e.process (L.data(), R.data(), 256); all.insert (all.end(), L.begin(), L.end()); }
          double d = 0; for (int i = 2000; i < 3000; ++i) d = std::max (d, (double) std::abs (all[(size_t) i] - all[(size_t) (i + n2)]));
          std::snprintf (b, sizeof b, "note Do plus longue que le stem Drums : il boucle à l'identique (écart %.5f)", d); line (d < 1e-3, b); }
        // les 5 notes ensemble = boucle complète synchronisée ; hauteur inchangée quelle que soit l'octave
        { Engine e1; mk (e1); e1.setTransport (120, 0, false, false); for (int nt : { 48, 50, 52, 53, 55 }) e1.noteOn (nt);
          Engine e2; mk (e2); e2.setTransport (120, 0, false, true);
          double d = 0; for (int k = 0; k < 60; ++k) { std::vector<float> L2 (256), R2 (256); e1.process (L.data(), R.data(), 256); e2.process (L2.data(), R2.data(), 256); if (k > 10) for (int i = 0; i < 256; ++i) d = std::max (d, (double) std::abs (L[(size_t) i] - L2[(size_t) i])); }
          std::snprintf (b, sizeof b, "Do Ré Mi Fa Sol (octave 3) au même instant = les 5 stems synchronisés, identiques à la boucle complète (écart %.5f)", d); line (d < 2e-3, b);
          line (Engine::trackForNote (61) < 0 && Engine::trackForNote (84) == 0 && Engine::trackForNote (31) == 4, "Do# ignoré ; Do 6 = Drums, Sol 1 = Instrument (toutes octaves, hauteur jamais transposée)"); }
        // bouton Play de LOOPY : écoute manuelle, sans MIDI
        { Engine e; mk (e); e.setTransport (120, 0, false, true); double pk = 0; for (int k = 0; k < 20; ++k) { e.process (L.data(), R.data(), 256); for (float v : L) pk = std::max (pk, (double) std::abs (v)); }
          std::snprintf (b, sizeof b, "Play dans LOOPY : préécoute de la boucle complète sans note MIDI (crête %.2f)", pk); line (pk > 0.1, b); }
    }
    std::printf ("%s\n", fails ? "ÉCHEC" : "Tous les tests passent");
    if (argc > 1) if (FILE* f = std::fopen (argv[1], "a")) { std::fprintf (f, "\n## Moteur LOOPY\n%s\n%s\n", rep.c_str(), fails ? "**ÉCHEC**" : "Tous les tests passent"); std::fclose (f); }
    return fails ? 1 : 0;
}
