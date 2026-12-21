// Tests du moteur BURGER TRONIC — vérificateur anti-bug / anti-clipping lancé à chaque compilation (rapport en français).
// --calibrate : écrit tools/levels.json (niveau par preset pour un volume cohérent).
#include "engine/BurgerEngine.h"
#include "engine/Presets.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <functional>
#include <string>
#include <vector>
using namespace bt;
static int fails = 0; static std::string rep;
static void ok (bool c, const std::string& m) { std::printf ("%s %s\n", c ? "[OK]   " : "[ÉCHEC]", m.c_str()); std::fflush (stdout); rep += std::string (c ? "- [OK] " : "- [ÉCHEC] ") + m + "\n"; if (! c) ++fails; }
static double db (double a) { return a > 1e-12 ? 20 * std::log10 (a) : -240.0; }
static std::string f1 (double v) { char b[32]; std::snprintf (b, sizeof b, "%.1f", v); return b; }
constexpr double SR = 48000;

struct Render { double peak = 0, rms = 0, dc = 0, loud = 0, tail = 0; bool finite = true; std::vector<float> L, R; };
// scénario : accord tenu 2 s, 8 notes courtes, puis queue (durée totale « secs »)
static Render play (const Params& p, int block, double sr = SR, bool keep = false, double secs = 7.0)
{
    Engine e; e.prepare (sr, std::max (block, 512)); e.setParams (p); e.reset();
    const int total = (int) (sr * secs); Render r; if (keep) { r.L.resize ((size_t) total); r.R.resize ((size_t) total); }
    std::vector<float> L ((size_t) block), R ((size_t) block); double sum = 0, sq = 0; long long cnt = 0; double wsq = 0; int wn = 0; const int win = (int) (sr * 0.1);
    const int chord[4] = { 48, 52, 55, 60 }, mel[8] = { 60, 63, 65, 67, 70, 67, 65, 63 };
    for (int pos = 0; pos < total; pos += block)
    {
        const int n = std::min (block, total - pos);
        // évènements à l'échantillon près : le bloc est découpé à chaque évènement (comme dans le processeur)
        struct Ev { int s; int note; bool on; float vel; }; Ev ev[24]; int ne = 0;
        auto add = [&] (double t, int note, bool on, float vel) { const int s = (int) (t * sr); if (s >= pos && s < pos + n) ev[ne++] = { s - pos, note, on, vel }; };
        for (int c : chord) { add (0.0, c, true, .8f); add (2.0, c, false, 0); }
        for (int k = 0; k < 8; ++k) { add (2.2 + k * 0.25, mel[k], true, .9f); add (2.2 + k * 0.25 + 0.2, mel[k], false, 0); }
        std::sort (ev, ev + ne, [] (const Ev& a, const Ev& b) { return a.s < b.s; });
        int done = 0;
        for (int k = 0; k < ne; ++k) { if (ev[k].s > done) { e.process (L.data() + done, R.data() + done, ev[k].s - done); done = ev[k].s; } if (ev[k].on) e.noteOn (ev[k].note, ev[k].vel); else e.noteOff (ev[k].note); }
        if (done < n) e.process (L.data() + done, R.data() + done, n - done);
        for (int i = 0; i < n; ++i)
        {
            const float a = L[(size_t) i], b = R[(size_t) i];
            if (! std::isfinite (a) || ! std::isfinite (b)) r.finite = false;
            const double m = std::max (std::fabs (a), std::fabs (b));
            r.peak = std::max (r.peak, m);
            if (pos + i > total - (int) (sr * 0.5)) r.tail = std::max (r.tail, m);
            sum += a + b; sq += (double) a * a + (double) b * b; cnt += 2;
            wsq += (double) a * a + (double) b * b; if (++wn >= win) { r.loud = std::max (r.loud, std::sqrt (wsq / (2.0 * wn))); wsq = 0; wn = 0; }
            if (keep) { r.L[(size_t) (pos + i)] = a; r.R[(size_t) (pos + i)] = b; }
        }
    }
    r.rms = std::sqrt (sq / (double) cnt); r.dc = std::fabs (sum / (double) cnt);
    return r;
}

// son de référence pour les tests de clic : couche 1 en sinus pur, sans effets
static Params sineBase()
{
    Params p; p.reverb = 0; p.chorus = 0; p.level = 0;
    for (int l = 0; l < kLayers; ++l) { p.layer[l] = LayerParams {}; p.layer[l].on = l < 2; p.layer[l].engine = kVA; p.layer[l].wave = 0; p.layer[l].shape = 0; p.layer[l].detune = 0; p.layer[l].level = l == 0 ? .7f : 0.f; p.layer[l].s = 1; }
    return p;
}
// mesure de discontinuité : dérivée seconde maximale pendant la transition, comparée au régime établi avant et après
struct ClickResult { double during, before, after; };
static ClickResult jump (Params a, Params b, int note = 60)
{
    Engine e; e.prepare (SR, 64); e.setParams (a); e.reset(); e.noteOn (note, .8f);
    std::vector<float> L (64), R (64); std::vector<float> out;
    for (int k = 0; k < (int) (SR * 0.5) / 64; ++k) { e.process (L.data(), R.data(), 64); out.insert (out.end(), L.begin(), L.end()); }
    const size_t t0 = out.size(); e.setParams (b);
    for (int k = 0; k < (int) (SR * 0.6) / 64; ++k) { e.process (L.data(), R.data(), 64); out.insert (out.end(), L.begin(), L.end()); }
    auto d2 = [&] (size_t s, size_t en) { double m = 0; for (size_t i = std::max<size_t> (s, 2); i < en; ++i) m = std::max (m, (double) std::fabs (out[i] - 2 * out[i - 1] + out[i - 2])); return m; };
    return { d2 (t0, t0 + (size_t) (SR * 0.12)), d2 (t0 - (size_t) (SR * 0.2), t0), d2 (t0 + (size_t) (SR * 0.35), t0 + (size_t) (SR * 0.6)) };
}

int main (int argc, char** argv)
{
    const auto t0 = std::chrono::steady_clock::now();
    const bool calibrate = argc > 1 && std::strcmp (argv[1], "--calibrate") == 0;
    if (calibrate)
    {   // volume perçu visé −16 dBFS (RMS max sur 100 ms, master −2 dB compris), crête ≤ −3 dBFS
        FILE* f = std::fopen ("tools/levels.json", "w"); std::fprintf (f, "{\n");
        for (int i = 0; i < kNumPresets; ++i)
        {
            Params p = toParams (kPresets[i]); p.level = 0;
            const auto r = play (p, 256);
            double lv = -16 - db (r.loud); lv = std::min (lv, -3.0 - db (r.peak)); lv = std::clamp (lv, -24.0, 24.0);
            std::fprintf (f, "  \"%s\": %.2f%s\n", kPresets[i].name, lv, i + 1 < kNumPresets ? "," : "");
            std::printf ("%-26s volume %6.1f  crête %6.1f  → niveau %+.1f dB\n", kPresets[i].name, db (r.loud), db (r.peak), lv);
        }
        std::fprintf (f, "}\n"); std::fclose (f); return 0;
    }

    // 1) tous les presets : crête ≤ −1 dBFS, pas de NaN, pas de DC, son présent, volumes cohérents, silence final
    std::vector<double> loud, crest; bool allOk = true, silent = true; std::string worst, noisy; double maxPeak = -240, worstTail = -240;
    for (int i = 0; i < kNumPresets; ++i)
    {
        const auto r = play (toParams (kPresets[i]), 256, SR, false, 16.0);
        const bool good = r.finite && db (r.peak) <= -1.0 && db (r.dc) <= -60.0 && r.rms > 1e-4;
        if (! good) { allOk = false; worst += std::string (" ") + kPresets[i].name + " (" + f1 (db (r.peak)) + " dB)"; }
        maxPeak = std::max (maxPeak, db (r.peak)); worstTail = std::max (worstTail, db (r.tail));
        if (db (r.tail) > -80) { silent = false; noisy += std::string (" ") + kPresets[i].name + " (" + f1 (db (r.tail)) + ")"; }
        loud.push_back (db (r.loud)); crest.push_back (db (r.peak) - db (r.loud));
    }
    ok (allOk, std::to_string (kNumPresets) + " presets : crête ≤ −1 dBFS (pire " + f1 (maxPeak) + " dBFS), aucun NaN/Inf, DC ≤ −60 dBFS, son présent" + (allOk ? "" : " — à revoir :" + worst));
    ok (silent, "aucune note bloquée ni auto-oscillation : 12 s après la dernière note, tous les presets sont sous −80 dBFS (pire " + f1 (worstTail) + " dBFS)" + noisy);
    // exception consignée : sons très percussifs (crête > 14 dB au-dessus du volume perçu, ex. Shaker Synth) jugés à la crête (≤ −3 dBFS), pas au volume moyen
    double mean = 0; int nm = 0; for (size_t i = 0; i < loud.size(); ++i) if (crest[i] <= 14) { mean += loud[i]; ++nm; } mean /= std::max (1, nm);
    double dev = 0; std::string outs; int out = 0;
    for (size_t i = 0; i < loud.size(); ++i) { if (crest[i] > 14) continue; dev = std::max (dev, std::fabs (loud[i] - mean)); if (std::fabs (loud[i] - mean) > 3.0) { ++out; outs += std::string (" ") + kPresets[i].name + " (" + f1 (loud[i]) + ")"; } }
    ok (out == 0, "volumes cohérents : écart max " + f1 (dev) + " dB autour de " + f1 (mean) + " dBFS de volume perçu (tolérance ±3 dB ; sons percussifs jugés à la crête)" + outs);

    // 2) rendu identique quelle que soit la taille des blocs
    {
        const Params p = toParams (kPresets[0]);
        const auto a = play (p, 1, SR, true), b = play (p, 61, SR, true), c = play (p, 4096, SR, true);
        double d = 0; for (size_t i = 0; i < a.L.size(); ++i) d = std::max ({ d, (double) std::fabs (a.L[i] - b.L[i]), (double) std::fabs (a.L[i] - c.L[i]), (double) std::fabs (a.R[i] - c.R[i]) });
        ok (d < 1e-5, "rendu identique entre blocs de 1, 61 et 4096 échantillons, MIDI à l'échantillon près (écart max " + f1 (db (d)) + " dB)");
    }
    // 2 bis) justesse : chaque preset joue un Do (note 60) ; la composante la plus forte doit être un Do, à ±10 cents
    {
        int bad = 0; std::string list;
        for (int i = 0; i < kNumPresets; ++i)
        {
            Params p = toParams (kPresets[i]); p.reverb = 0; p.tomato = false; p.chorus = 0; p.juice = 0; p.friedOnion = p.rawOnion = false; p.meat = 0;   // sans le hachage rythmique « Chicken » (il crée des bandes latérales)
            Engine e; e.prepare (SR, 512); e.setParams (p); e.reset(); e.noteOn (60, .8f);
            std::vector<float> L ((size_t) (1.6 * SR)), R (L.size());   // 1,2 s analysées : résolution ~5 cents
            for (int pos = 0; pos < (int) L.size(); pos += 512) e.process (L.data() + pos, R.data() + pos, std::min (512, (int) L.size() - pos));
            const int s0 = (int) (0.3 * SR), n = (int) (1.2 * SR);
            auto energy = [&] (double f) { const double w = 2 * 3.141592653589793 * f / SR; double re = 0, im = 0;
                for (int k = 0; k < n; k += 1) { const double h = 0.5 - 0.5 * std::cos (2 * 3.141592653589793 * k / (n - 1)); const double x = L[(size_t) (s0 + k)] * h; re += x * std::cos (w * k); im -= x * std::sin (w * k); }
                return re * re + im * im; };
            double best = -1; int bm = 60;
            for (int m = 33; m <= 96; ++m) { const double f = 440.0 * std::pow (2.0, (m - 69) / 12.0); const double en = std::max ({ energy (f), energy (f * 1.0058), energy (f / 1.0058) }); if (en > best) { best = en; bm = m; } }
            double bc = 0, be = -1; const double fm = 440.0 * std::pow (2.0, (bm - 69) / 12.0);
            for (int c = -50; c <= 50; c += 2) { const double en = energy (fm * std::pow (2.0, c / 1200.0)); if (en > be) { be = en; bc = c; } }
            const bool noise = std::string (kPresets[i].name) == "Shaker Synth";   // bruit percussif, sans hauteur
            if (! noise && ((bm % 12 != 0 && bm % 12 != 7 && bm % 12 != 4) || std::fabs (bc) > 10)) { ++bad; list += std::string (" ") + kPresets[i].name + " (" + std::to_string (bm) + (bc >= 0 ? " +" : " ") + std::to_string ((int) bc) + " c)"; }
        }
        ok (bad == 0, "justesse : les presets jouent un Do juste (composante la plus forte = Do ou une de ses harmoniques Sol/Mi) (±10 cents) sur la note 60" + (bad ? " — hors tolérance :" + list : ""));
    }
    // 3) fréquences d'échantillonnage
    for (double sr : { 44100.0, 48000.0, 96000.0 })
    {
        bool g = true; double pk = -240;
        for (int i : { 0, 9, 40, 56, 88 }) { const auto r = play (toParams (kPresets[i]), 333, sr); g = g && r.finite && db (r.peak) <= -1.0; pk = std::max (pk, db (r.peak)); }
        ok (g, "à " + f1 (sr / 1000) + " kHz, blocs de 333 : 5 presets propres, crête max " + f1 (pk) + " dBFS, aucun NaN");
    }
    // 4) réglages extrêmes : résonance, Bite, master +12 dB, 16 notes, toutes les garnitures à fond
    {
        Params p = toParams (kPresets[88]); p.res = 1; p.bite = 1; p.mayo = 12; p.level = 12; p.ketchup = 1; p.chorus = 1; p.reverb = 1; p.tomato = true; p.delay = 1; p.delayFb = .9f;
        p.salad = true; p.width = 2; p.friedOnion = p.rawOnion = true; p.vinyl = p.hiss = 1;
        for (auto& l : p.layer) { l.res = 1; l.on = true; l.level = 1; }
        Engine e; e.prepare (SR, 256); e.setParams (p); e.reset(); std::vector<float> L (256), R (256); double pk = 0; bool fin = true;
        for (int n = 0; n < 20; ++n) e.noteOn (30 + n * 3, 1.f);
        for (int b = 0; b < 800; ++b) { e.process (L.data(), R.data(), 256); for (int i = 0; i < 256; ++i) { pk = std::max ({ pk, (double) std::fabs (L[(size_t) i]), (double) std::fabs (R[(size_t) i]) }); fin = fin && std::isfinite (L[(size_t) i]) && std::isfinite (R[(size_t) i]); } }
        ok (fin && pk < 1.0, "réglages extrêmes (résonance, Bite, master +12 dB, 20 notes, effets à fond) : crête " + f1 (db (pk)) + " dBFS, jamais ≥ 0 dBFS (protection douce au-delà de −1 dBFS)");
    }
    // 5) transitions lisses : aucun clic quand on saute d'une valeur à l'autre (protocole §3 bis)
    {
        struct Case { const char* name; std::function<void (Params&)> a, b; };
        const Case cases[] = {
            { "niveau de couche", [] (Params& p) { p.layer[0].level = .7f; }, [] (Params& p) { p.layer[0].level = .05f; } },
            { "pan de couche", [] (Params& p) { p.layer[0].pan = -1; }, [] (Params& p) { p.layer[0].pan = 1; } },
            { "cutoff de couche", [] (Params& p) { p.layer[0].cutoff = 12000; }, [] (Params& p) { p.layer[0].cutoff = 400; } },
            { "Tone (macro)", [] (Params& p) { p.tone = 2; }, [] (Params& p) { p.tone = -2; } },
            { "Mayo (master)", [] (Params& p) { p.mayo = -12; }, [] (Params& p) { p.mayo = 6; } },
            { "Mix (macro)", [] (Params& p) { p.layer[2].level = .7f; p.mix = 0; }, [] (Params& p) { p.layer[2].level = .7f; p.mix = 1; } },
            { "accord (tune)", [] (Params& p) { p.layer[0].tune = 0; }, [] (Params& p) { p.layer[0].tune = 7; } },
            { "moteur VA → Wavetable", [] (Params& p) { p.layer[0].engine = kVA; }, [] (Params& p) { p.layer[0].engine = kWT; p.layer[0].wave = 6; } },
            { "couche coupée", [] (Params& p) { p.layer[0].on = true; p.layer[1].level = .5f; }, [] (Params& p) { p.layer[0].on = false; p.layer[1].level = .5f; } },
            { "type de filtre", [] (Params& p) { p.filterType = 0; }, [] (Params& p) { p.filterType = 2; } },
            { "pain Classique → Brioche", [] (Params& p) { p.bun = 0; p.layer[2].level = .5f; }, [] (Params& p) { p.bun = 1; p.layer[2].level = .5f; } },
            { "viande Steak → Chicken", [] (Params& p) { p.meat = 0; p.layer[1].level = .7f; }, [] (Params& p) { p.meat = 1; p.layer[1].level = .7f; } },
            { "Ketchup + réverbe", [] (Params& p) { p.reverb = 0; }, [] (Params& p) { p.reverb = .8f; p.ketchup = 1; } },
            { "tomate (delay) activée", [] (Params& p) { p.tomato = false; }, [] (Params& p) { p.tomato = true; p.delay = 1; } },
            { "Juice (LFO)", [] (Params& p) { p.juice = 0; }, [] (Params& p) { p.juice = 1; p.lfoDest = 2; } },
            { "Bite (drive)", [] (Params& p) { p.bite = 0; }, [] (Params& p) { p.bite = 1; } },
        };
        bool all = true; std::string bad; double worst = 0;
        for (const auto& c : cases)
        {
            Params a = sineBase(), b = sineBase(); c.a (a); c.b (b);
            const auto r = jump (a, b);
            const double ref = std::max (r.before, r.after), ratio = r.during / std::max (ref, 1e-9);
            worst = std::max (worst, ratio);
            if (r.during > ref * 2.0 + 2e-5) { all = false; bad += std::string (" ") + c.name + " (×" + f1 (ratio) + ")"; }
        }
        ok (all, "transitions lisses sur 16 changements brusques (niveau, pan, cutoff, Tone, Mayo, Mix, accord, moteur, couche, filtre, pain, viande, Ketchup, tomate, Juice, Bite) : aucune discontinuité (pire ×" + f1 (worst) + " le régime établi, limite ×2)" + bad);
        // changement de preset en cours de note
        Params a = toParams (kPresets[17]), b = toParams (kPresets[24]);
        const auto r = jump (a, b, 57); const double ref = std::max (r.before, r.after);
        ok (r.during <= ref * 2.0 + 2e-5, "changement de preset pendant une note tenue (Rhodes → Pad) : sans clic (×" + f1 (r.during / std::max (ref, 1e-9)) + ")");
    }
    // 6) Chicken : stutter continu — 3 couches égales, niveau stable d'une tranche à l'autre ; une couche muette est ignorée
    for (int muted = 0; muted < 2; ++muted)
    {
        Params p = sineBase(); p.meat = 1; p.stutter = 2;
        for (int l = 0; l < 3; ++l) { p.layer[l].on = true; p.layer[l].level = .6f; p.layer[l].wave = 0; p.layer[l].shape = l * 0.3f; p.layer[l].tune = l == 2 ? 12.f : 0.f; }
        if (muted) p.layer[1].level = 0;
        Engine e; e.prepare (SR, 128); e.setParams (p); e.reset(); e.noteOn (60, .8f);
        std::vector<float> L (128), R (128), hist; double mn = 1e9, mx = 0; int owners = 0, last = -2;
        for (int b = 0; b < (int) (SR * 2) / 128; ++b)
        {
            e.process (L.data(), R.data(), 128); hist.insert (hist.end(), L.begin(), L.end());
            double s = 0; const size_t w = 768; for (size_t i = hist.size() >= w ? hist.size() - w : 0; i < hist.size(); ++i) s += hist[i] * hist[i];
            const double rms = std::sqrt (s / 768);   // fenêtre de 16 ms (≈ 4 périodes) glissante
            if (b > 100) { mn = std::min (mn, rms); mx = std::max (mx, rms); }
            const int o = e.meter.stutterOwner.load(); if (o != last) { ++owners; last = o; }
        }
        const double var = db (mx) - db (mn);
        ok (var < 3.0 && owners > 20, std::string ("Chicken stutter x8") + (muted ? " avec une couche muette" : "") + " : " + std::to_string (owners) + " changements de couche en 2 s, niveau stable (variation " + f1 (var) + " dB, limite 3 dB)");
    }
    // 7) sidechain interne (Brioche) : la couche 2 respire après chaque note
    {
        Params p = toParams (kPresets[24]); p.scAmount = .8f;
        Engine e; e.prepare (SR, 64); e.setParams (p); e.reset(); std::vector<float> L (64), R (64);
        e.noteOn (60, .8f); float early = 0, late = 0;
        for (int b = 0; b < (int) (SR * 0.8) / 64; ++b) { e.process (L.data(), R.data(), 64); const float d = e.meter.duck.load(); if (b * 64 < SR * 0.02) early = std::max (early, d); if (b * 64 > SR * 0.7) late = std::max (late, d); }
        ok (early > 0.6f && late < 0.05f, "sidechain interne Brioche : réduction " + f1 (early * 100) + " % juste après la note, " + f1 (late * 100) + " % après 0,7 s");
    }
    // 8) justesse : La 440 Hz sur la couche sinus
    {
        Params p = sineBase(); Engine e; e.prepare (SR, 512); e.setParams (p); e.reset(); e.noteOn (69, .8f);
        std::vector<float> L (512), R (512), all;
        for (int b = 0; b < 200; ++b) { e.process (L.data(), R.data(), 512); all.insert (all.end(), L.begin(), L.end()); }
        int zc = 0; for (size_t i = (size_t) SR; i + 1 < (size_t) (SR * 2); ++i) if (all[i] <= 0 && all[i + 1] > 0) ++zc;
        ok (std::abs (zc - 440) <= 1, "justesse : note 69 = " + std::to_string (zc) + " Hz (440 attendus)");
    }
    // 10) scénario « hôte Mac » (Logic, FL Studio Mac) : décompte avec position négative, tailles de bloc variables,
    //     rafales de notes qui se chevauchent (vol de voix), pédale de sustain, pitch bend, All Notes Off, arrêt.
    //     Exigences : aucun NaN, jamais ≥ 0 dBFS, et retour au VRAI silence (moteur au repos) après la fin des notes et des effets.
    {
        uint32_t seed = 12345u; auto rnd = [&] () { seed = seed * 1664525u + 1013904223u; return (seed >> 8) / 16777216.0; };
        int tested = 0, bad = 0; std::string bads; double pkAll = 0;
        for (int i = 0; i < kNumPresets; ++i)
        {
            if (i % 3 != 0 && kPresets[i].meat != 1) continue;   // un preset sur trois + tous les Chicken (stutter synchronisé)
            ++tested;
            Engine e; e.prepare (SR, 1024); e.setParams (toParams (kPresets[i])); e.reset();
            struct Ev { double t; int type, a; float v; }; std::vector<Ev> ev;   // type 0 on, 1 off, 2 sustain, 3 bend, 4 all off
            for (int k = 0; k < 60; ++k) { const double t = rnd() * 6.0, d = 0.05 + rnd() * 1.4; const int nt = 36 + (int) (rnd() * 48); ev.push_back ({ t, 0, nt, (float) (0.3 + 0.7 * rnd()) }); ev.push_back ({ t + d, 1, nt, 0 }); }
            ev.push_back ({ 1.5, 2, 1, 0 }); ev.push_back ({ 3.0, 2, 0, 0 });
            for (int k = 0; k < 20; ++k) ev.push_back ({ rnd() * 6.0, 3, 0, (float) (rnd() * 2 - 1) });
            ev.push_back ({ 6.5, 3, 0, 0 }); ev.push_back ({ 7.0, 4, 0, 0 });
            std::sort (ev.begin(), ev.end(), [] (const Ev& a, const Ev& b) { return a.t < b.t; });
            const double bpm = 96 + 40 * rnd(); size_t ei = 0; int pos = 0; const int total = (int) (SR * 20.0);
            std::vector<float> L (1024), R (1024); bool fin = true; double pk = 0, endPk = 0;
            while (pos < total)
            {
                const int n = std::min (total - pos, 16 + (int) (rnd() * 1008));
                const double ppq = -8.0 + pos / SR * bpm / 60.0;   // décompte : la lecture démarre 8 temps avant la mesure 1
                int done = 0; bool first = true;
                while (ei < ev.size() && (int) (ev[ei].t * SR) < pos + n)
                {
                    const int at = std::max (0, (int) (ev[ei].t * SR) - pos);
                    if (at > done) { e.process (L.data() + done, R.data() + done, at - done, first ? ppq : -1.0, true); first = false; done = at; }
                    const auto& x = ev[ei++];
                    if (x.type == 0) e.noteOn (x.a, x.v); else if (x.type == 1) e.noteOff (x.a); else if (x.type == 2) e.setSustain (x.a != 0);
                    else if (x.type == 3) e.setPitchBend (x.v); else e.allNotesOff();
                }
                if (done < n) e.process (L.data() + done, R.data() + done, n - done, first ? ppq : -1.0, true);
                for (int k = 0; k < n; ++k)
                {
                    const double m = std::max (std::fabs (L[(size_t) k]), std::fabs (R[(size_t) k]));
                    fin = fin && std::isfinite (L[(size_t) k]) && std::isfinite (R[(size_t) k]); pk = std::max (pk, m);
                    if (pos + k > total - (int) SR) endPk = std::max (endPk, m);
                }
                pos += n;
            }
            pkAll = std::max (pkAll, pk);
            const bool g = fin && pk < 1.0 && endPk == 0.0 && e.isIdle() && e.meter.notes.load() == 0;
            if (! g) { ++bad; bads += std::string (" ") + kPresets[i].name + " (fin " + f1 (db (endPk)) + " dB" + (e.isIdle() ? "" : ", moteur actif") + ")"; }
        }
        ok (bad == 0, "scénario hôte Mac sur " + std::to_string (tested) + " presets (décompte à position négative, blocs de 16 à 1024, 60 notes qui se chevauchent, pédale, pitch bend, All Notes Off) : aucun NaN, crête " + f1 (db (pkAll)) + " dBFS, silence absolu et moteur au repos 13 s après l'arrêt" + bads);
    }
    // 11) repos : une instance silencieuse ne consomme presque rien
    {
        Params p = toParams (kPresets[0]); Engine e; e.prepare (SR, 256); e.setParams (p); e.reset(); std::vector<float> L (256), R (256);
        e.noteOn (60, .8f); for (int b = 0; b < 40; ++b) e.process (L.data(), R.data(), 256); e.noteOff (60);
        for (int b = 0; b < (int) (SR * 12) / 256; ++b) e.process (L.data(), R.data(), 256);
        const auto s = std::chrono::steady_clock::now(); for (int b = 0; b < (int) (SR * 10) / 256; ++b) e.process (L.data(), R.data(), 256);
        const double sec = std::chrono::duration<double> (std::chrono::steady_clock::now() - s).count();
        Engine w; w.prepare (SR, 256); w.setParams (p); w.reset(); w.noteOn (60, .8f); w.process (L.data(), R.data(), 256);   // réveil instantané
        double wake = 0; for (int b = 0; b < 4; ++b) { w.process (L.data(), R.data(), 256); for (float x : L) wake = std::max (wake, (double) std::fabs (x)); }
        ok (e.isIdle() && sec < 0.05 && wake > 1e-3, "repos : 10 s de silence calculées en " + f1 (sec * 1000) + " ms (moteur endormi après la dernière queue), réveil immédiat à la note suivante");
    }
    // 12) chorus / delay : lecture toujours dans le tampon, même aux positions limites (avant : une case hors tampon → bruit blanc aléatoire sur Mac)
    {
        bool fin = true; double pk = 0;
        for (double sr : { 44100.0, 48000.0, 88200.0, 96000.0 })
        {
            Params p = toParams (kPresets[0]); p.chorus = 1; p.ketchup = 1; p.tomato = true; p.delay = 1; p.delayFb = .9f; p.reverb = 0;
            for (int div = 0; div < 5; ++div)
            {
                p.delayDiv = div; Engine e; e.prepare (sr, 512); e.setParams (p); e.reset(); std::vector<float> L (512), R (512);
                e.noteOn (60, .8f);
                for (int b = 0; b < (int) (sr * 3) / 512; ++b) { e.process (L.data(), R.data(), 512, -1.0, false); for (int k = 0; k < 512; ++k) { fin = fin && std::isfinite (L[(size_t) k]); pk = std::max (pk, (double) std::fabs (L[(size_t) k])); } }
            }
        }
        ok (fin && pk < 1.0, "chorus et delay à 44,1 / 48 / 88,2 / 96 kHz, 5 divisions, feedback 90 % : aucun NaN, crête " + f1 (db (pk)) + " dBFS");
    }
    // 9) charge CPU : 16 voix × 4 couches
    {
        Params p = toParams (kPresets[88]); Engine e; e.prepare (SR, 256); e.setParams (p); e.reset(); std::vector<float> L (256), R (256);
        for (int n = 0; n < 16; ++n) e.noteOn (40 + n * 2, .8f);
        const auto s = std::chrono::steady_clock::now(); const int blocks = (int) (SR * 2) / 256;
        for (int b = 0; b < blocks; ++b) e.process (L.data(), R.data(), 256);
        const double sec = std::chrono::duration<double> (std::chrono::steady_clock::now() - s).count();
        ok (sec < 2.0, "charge : 16 voix × 4 couches pendant 2 s calculées en " + f1 (sec * 1000) + " ms (" + f1 (sec / 2 * 100) + " % d'un cœur)");
    }
    const double total = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
    std::printf (fails ? "\nÉCHEC (%.0f s)\n" : "\nTOUS LES TESTS SONT OK (%.0f s)\n", total);
    if (argc > 1) if (FILE* f = std::fopen (argv[1], "w")) { std::fprintf (f, "# BURGER TRONIC — rapport de tests\n\n## Moteur (vérificateur anti-bug / anti-clipping)\n%s", rep.c_str()); std::fclose (f); }
    return fails ? 1 : 0;
}
