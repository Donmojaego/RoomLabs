// Tests du moteur African Riddim : 106 instruments (synthèse + échantillons), justesse, niveaux calibrés, sortie −4,5 dB, stabilité, CPU.
// Usage : EngineTest [rapport.md] [--bank fichier.afrb]… [--calibrate calibration.inc]
// La banque CC0 (bank/cc0.afrb) est chargée si elle est présente ; la banque de test seulement si on la donne.
#include "engine/AfricanEngine.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <complex>
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <memory>
#include <string>
#include <vector>
using namespace afr;
static std::string rep; static int fails = 0;
static void line (bool ok, const std::string& s) { std::printf ("%s  %s\n", ok ? "OK " : "ÉCHEC", s.c_str()); rep += std::string ("- [") + (ok ? "OK" : "ÉCHEC") + "] " + s + "\n"; if (! ok) ++fails; }
template <typename... A> static std::string F (const char* f, A... a) { char b[6000]; std::snprintf (b, sizeof b, f, a...); return b; }

struct Out { std::vector<float> l, r; };
static Out play (Engine& e, int note, float vel, double sr, double holdS, double totalS, int block = 256)
{
    Out o; const size_t N = (size_t) (totalS * sr); o.l.assign (N, 0); o.r.assign (N, 0);
    e.noteOn (note, vel); bool off = false;
    for (size_t i = 0; i < N; i += (size_t) block)
    {
        if (! off && i >= holdS * sr) { e.noteOff (note); off = true; }
        const int n = (int) std::min<size_t> ((size_t) block, N - i); e.process (o.l.data() + i, o.r.data() + i, n);
    }
    return o;
}
// loudness simple : RMS (dB) sur 600 ms après l'attaque, pondéré par un passe-haut doux (écoute)
static double loud (const Out& o, double sr)
{
    double s = 0; size_t n = std::min (o.l.size(), (size_t) (0.6 * sr)); float hp = 0, px = 0;
    for (size_t i = 0; i < n; ++i) { const float x = 0.5f * (o.l[i] + o.r[i]); hp = 0.995f * (hp + x - px); px = x; s += (double) hp * hp; }
    return 10 * std::log10 (s / n + 1e-20);
}
static double peak (const Out& o) { double p = 0; for (size_t i = 0; i < o.l.size(); ++i) p = std::max (p, (double) std::max (std::abs (o.l[i]), std::abs (o.r[i]))); return p; }
// fondamentale par autocorrélation (instruments à hauteur nette)
static double pitch (const std::vector<float>& x, double sr, size_t a, size_t len, double fmin, double fmax)
{
    double best = 0; int bl = 0; const int l0 = (int) (sr / fmax), l1 = (int) (sr / fmin);
    std::vector<double> c ((size_t) l1 + 2, 0);
    double e0 = 0; for (size_t i = a; i < a + len; ++i) e0 += (double) x[i] * x[i];
    for (int L = l0; L <= l1; ++L) { double s = 0, e1 = 0; for (size_t i = a; i < a + len; ++i) { s += (double) x[i] * x[i + (size_t) L]; e1 += (double) x[i + (size_t) L] * x[i + (size_t) L]; } c[(size_t) L] = s / std::sqrt (e0 * e1 + 1e-20); }
    for (int L = l0; L <= l1; ++L) if (c[(size_t) L] > best * 1.0001 && c[(size_t) L] > 0.0) { best = c[(size_t) L]; bl = L; }
    // premier pic proche du maximum (évite l'octave en dessous)
    for (int L = l0 + 1; L < l1; ++L) if (c[(size_t) L] > 0.9 * best && c[(size_t) L] >= c[(size_t) L - 1] && c[(size_t) L] >= c[(size_t) L + 1]) { bl = L; break; }
    if (bl <= l0 || bl >= l1) return 0;
    const double y0 = c[(size_t) bl - 1], y1 = c[(size_t) bl], y2 = c[(size_t) bl + 1]; const double d = 0.5 * (y0 - y2) / (y0 - 2 * y1 + y2 + 1e-12);
    return sr / (bl + d);
}

static std::vector<std::unique_ptr<SampleLib>> gLibs;
static bool loadLib (const char* path)
{
    std::ifstream f (path, std::ios::binary); if (! f) return false;
    std::vector<char> d ((std::istreambuf_iterator<char> (f)), {});
    auto lib = std::make_unique<SampleLib>(); if (! lib->load (d.data(), d.size())) return false;
    gLibs.push_back (std::move (lib)); return true;
}
static void attach (Engine& e) { for (size_t k = 0; k < gLibs.size() && k < 2; ++k) e.setSampleLib ((int) k, gLibs[k].get()); }

int main (int argc, char** argv)
{
    const double sr = 48000; const char* report = nullptr; const char* calibOut = nullptr;
    for (int a = 1; a < argc; ++a)
    {
        if (! std::strcmp (argv[a], "--bank") && a + 1 < argc) { if (! loadLib (argv[++a])) std::printf ("banque illisible : %s\n", argv[a]); }
        else if (! std::strcmp (argv[a], "--calibrate") && a + 1 < argc) calibOut = argv[++a];
        else report = argv[a];
    }
    // la banque CC0 occupe l'emplacement 0, comme dans le plugin
    if (loadLib ("bank/cc0.afrb")) std::rotate (gLibs.begin(), gLibs.end() - 1, gLibs.end());
    const int N = kNumInst;
    const double target = -24.0;   // dB RMS d'une note jouée à mi-force (crêtes sous -3 dBFS au volume 0 dB)
    std::vector<double> lv ((size_t) N), pk ((size_t) N); std::vector<bool> avail ((size_t) N);
    rep += "\n## African Riddim — moteur (" + std::to_string (N) + " instruments)\n\n";
    int stableOk = 0, nAvail = 0, sounding = 0; double worstPk = 0; std::string silent, missing;
    for (int i = 0; i < N; ++i)
    {
        Engine e; attach (e); e.prepare (sr); Params p; p.instrument = i; p.space = 0; e.setParams (p);
        avail[(size_t) i] = e.instrumentAvailable (i);
        if (! avail[(size_t) i]) { missing += std::string (" ") + kInst[i].name + ";"; continue; }
        ++nAvail;
        auto o = play (e, 60, 0.8f, sr, 0.6, 1.4);
        lv[(size_t) i] = loud (o, sr);
        bool fin = true; for (auto x : o.l) fin &= std::isfinite (x);
        pk[(size_t) i] = peak (o); stableOk += fin && peak (o) < 1.5; worstPk = std::max (worstPk, peak (o));
        if (peak (o) > 0.003) ++sounding; else silent += std::string (" ") + kInst[i].name + ";";
    }
    if (calibOut)
    {
        FILE* f = std::fopen (calibOut, "w");
        // gain = cible RMS, mais sans laisser une crête dépasser -3 dBFS (instruments très percussifs) ; −2,5 dB du master compensés
        for (int i = 0; i < N; ++i)
        {
            double g = Engine::calibrationDb (i);
            if (avail[(size_t) i] && pk[(size_t) i] > 1e-6)
            {
                const double trim = Engine::kMasterTrimDb;
                const double raw = lv[(size_t) i] - Engine::calibrationDb (i) - trim, rawPk = 20 * std::log10 (pk[(size_t) i]) - Engine::calibrationDb (i) - trim;
                g = std::min (target - raw, -3.0 - rawPk);
            }
            std::fprintf (f, "%.2ff%s // %s — %s\n", (float) g, i < N - 1 ? "," : "", kInst[i].country, kInst[i].name);
        }
        std::fclose (f); std::printf ("calibration écrite (%d instruments mesurés)\n", nAvail); return 0;
    }
    line (sounding == nAvail, F ("instruments jouables : %d/%d chargés produisent du son au do central%s%s", sounding, nAvail, silent.empty() ? "" : " ; muets :", silent.c_str()));
    if (! missing.empty()) line (false, F ("banque de test non chargée : %d instruments muets :%s", N - nAvail, missing.c_str()));
    // niveaux : la cible tient compte du master à −2,5 dB
    const double tgt = target + Engine::kMasterTrimDb;
    double lo = 1e9, hi = -1e9; int lowI = 0, hiI = 0, near = 0;
    int capped = 0;
    for (int i = 0; i < N; ++i)
    {
        if (! avail[(size_t) i]) continue;
        if (lv[(size_t) i] < lo) { lo = lv[(size_t) i]; lowI = i; } if (lv[(size_t) i] > hi) { hi = lv[(size_t) i]; hiI = i; }
        const bool atCap = 20 * std::log10 (pk[(size_t) i] + 1e-12) > -3.0 + Engine::kMasterTrimDb - 0.7;   // attaque très sèche : limitée par la crête
        if (std::abs (lv[(size_t) i] - tgt) <= 2.0) ++near; else if (atCap && lv[(size_t) i] < tgt) ++capped;
        if (std::getenv ("AFR_LEVELS")) std::printf ("   %3d %-40s %6.1f dB RMS  crête %6.1f dBFS\n", i, kInst[i].name, lv[(size_t) i], 20 * std::log10 (pk[(size_t) i] + 1e-12));
    }
    line (near + capped >= nAvail * 95 / 100 && hi - tgt < 3.0, F ("niveaux calibrés : %d/%d instruments à ±2 dB de la cible (%.1f dB RMS après le master −4,5 dB) et %d percussions sèches à leur crête maximale (-5,5 dBFS) ; extrêmes %s %.1f dB et %s %.1f dB", near, nAvail, tgt, capped, kInst[lowI].name, lo, kInst[hiI].name, hi));
    line (stableOk == nAvail && worstPk < 1.0, F ("%d instruments : aucun NaN, crête max %.2f (volume 0 dB, une note à mi-force)", nAvail, worstPk));
    // sortie générale : −2,5 dB par rapport à la version précédente, appliqué une seule fois
    {
        double worst = 0; int cnt = 0;
        for (int i : { 25, 9, 54, 60, 62, 66 })
        {
            if (! avail[(size_t) i]) continue;
            Engine a; attach (a); a.prepare (sr); Params p; p.instrument = i; p.space = 0.3f; p.volumeDb = -12.f; a.setParams (p);
            Engine b; attach (b); b.prepare (sr); b.setParams (p); b.setMasterTrimDb (0.f);
            std::vector<float> z (4096); a.process (z.data(), z.data(), 4096); b.process (z.data(), z.data(), 4096);   // volume stabilisé
            auto oa = play (a, 62, 0.6f, sr, 0.5, 1.0), ob = play (b, 62, 0.6f, sr, 0.5, 1.0);   // sous le seuil du limiteur de sécurité
            double ea = 0, eb = 0; for (size_t k = 0; k < oa.l.size(); ++k) { ea += (double) oa.l[k] * oa.l[k] + (double) oa.r[k] * oa.r[k]; eb += (double) ob.l[k] * ob.l[k] + (double) ob.r[k] * ob.r[k]; }
            const double d = 10 * std::log10 (ea / eb); worst = std::max (worst, std::abs (d - Engine::kMasterTrimDb)); ++cnt;
            // rechargement des réglages (setParams répété, comme un changement de preset) : pas de 2e atténuation
            a.setParams (p); a.setParams (p);
        }
        Engine c; attach (c); c.prepare (sr); Params p; p.instrument = 25; p.space = 0; p.volumeDb = -12.f; c.setParams (p); c.setParams (p);
        Engine d; attach (d); d.prepare (sr); d.setParams (p); d.setMasterTrimDb (0.f);
        std::vector<float> z (4096); c.process (z.data(), z.data(), 4096); d.process (z.data(), z.data(), 4096);
        auto oc = play (c, 62, 0.6f, sr, 0.5, 1.0), od = play (d, 62, 0.6f, sr, 0.5, 1.0);
        double ec = 0, ed = 0; for (size_t k = 0; k < oc.l.size(); ++k) { ec += (double) oc.l[k] * oc.l[k]; ed += (double) od.l[k] * od.l[k]; }
        const double dd = 10 * std::log10 (ec / ed);
        line (worst < 0.05 && std::abs (dd - Engine::kMasterTrimDb) < 0.05, F ("sortie générale : %.2f dB par rapport à la version 0.1 (même note, même preset, même volume ; %d instruments, écart max %.3f dB), une seule fois après rechargement du preset", dd, cnt, worst));
    }
    // justesse des instruments à hauteur définie (do central, la 440, quelques notes)
    {
        int ok = 0, tot = 0; std::string bad;
        for (int i = 0; i < N; ++i)
        {
            if (! avail[(size_t) i]) continue;
            const auto m = kInst[i].model;
            if (m == Model::Drum && kInst[i].special != 6) continue;
            if (m == Model::Bar && kInst[i].special) continue;
            if (m == Model::Sample)
            {   // échantillons : seulement les instruments mélodiques (zone accordée)
                Engine e; attach (e); e.prepare (sr);
                const SampleLib::Inst* si = nullptr; for (auto& L : gLibs) if ((si = L->find (kInst[i].sample))) break;
                if (! si || ! si->zones.front().pitched) continue;
                if (std::string (kInst[i].sample).find ("keys") != std::string::npos) continue;
            }
            const bool smp = m == Model::Sample;
            for (int note : { 57, 64, 69 })
            {
                Engine e; attach (e); e.prepare (sr); Params p; p.instrument = i; p.space = 0; e.setParams (p);
                auto o = play (e, note, 0.7f, sr, 0.8, 0.9);
                const double want = 440.0 * std::pow (2.0, (note + 12 * kInst[i].octave - 69) / 12.0);
                const size_t at = (size_t) ((m == Model::Drum ? 0.12 : smp ? 0.06 : 0.15) * sr);
                const double f = pitch (o.l, sr, at, 4096, want / 1.6, want * 1.6);
                const double cents = f > 0 ? 1200 * std::log2 (f / want) : 9999;
                ++tot; if (std::abs (cents) < (smp ? 30 : 15)) ++ok; else bad += F (" %s/%d:%.0fc", kInst[i].name, note, cents);
            }
        }
        line (ok >= tot * 9 / 10, F ("justesse : %d/%d notes justes (15 cents en synthèse, 30 cents pour les échantillons dont la racine est mesurée)%s%s", ok, tot, bad.empty() ? "" : " ; à revoir :", bad.c_str()));
    }
    // fin de note : relâchement, voix libérées
    {
        Engine e; attach (e); e.prepare (sr); Params p; p.instrument = 19; p.releaseMs = 200; e.setParams (p);   // goge (archet, son tenu)
        auto o = play (e, 62, 0.8f, sr, 0.5, 1.6);
        double tail = 0; for (size_t i = (size_t) (1.3 * sr); i < o.l.size(); ++i) tail = std::max (tail, (double) std::abs (o.l[i]));
        line (tail < 1e-3 && e.fb.voices.load() == 0, F ("son tenu (goge) : relâchement 200 ms → reste %.1g après 0,8 s, voix libérées", tail));
    }
    // polyphonie, vol de voix, tailles de bloc, fréquences
    {
        bool ok = true; double pkx = 0;
        for (double s : { 44100.0, 48000.0, 96000.0 })
            for (int blk : { 32, 512, 1024 })
                for (int inst : { 9, 60, 78 })
                {
                    Engine e; attach (e); e.prepare (s); Params p; p.instrument = inst; p.space = 0.6f; e.setParams (p);
                    std::vector<float> l ((size_t) s * 3), r ((size_t) s * 3);
                    for (size_t i = 0; i < l.size(); i += (size_t) blk)
                    {
                        if ((i / blk) % 3 == 0) e.noteOn (48 + (int) ((i / blk) % 37), 0.9f);
                        if ((i / blk) % 5 == 0) e.noteOff (48 + (int) ((i / blk) % 37));
                        const int n = (int) std::min<size_t> ((size_t) blk, l.size() - i); e.process (l.data() + i, r.data() + i, n);
                    }
                    for (auto x : l) { ok &= std::isfinite (x); pkx = std::max (pkx, (double) std::abs (x)); }
                }
        line (ok && pkx <= 0.9, F ("44,1 / 48 / 96 kHz × blocs 32-1024, notes en rafale (vol de voix), kora / piano synthé / congas : aucun NaN, crête %.2f", pkx));
    }
    // extrêmes (comme un hôte qui automatise tout)
    {
        bool ok = true; double pkx = 0;
        for (int i = 0; i < N; ++i)
            for (int oc : { -3, 3 })
            {
                Engine e; attach (e); e.prepare (96000); Params p; p.instrument = i; p.octave = oc; p.tune = oc < 0 ? -12.f : 12.f; p.attackMs = 0; p.releaseMs = 6000; p.space = 1; e.setParams (p);
                std::vector<float> l (9600), r (9600);
                e.noteOn (0, 1.f); e.noteOn (127, 1.f); e.noteOn (60, 0.01f);
                for (int b = 0; b < 9600; b += 64) { e.process (l.data() + b, r.data() + b, 64); if (b == 4800) { p.instrument = (i + 7) % N; e.setParams (p); e.pitchBend (2); e.modWheel (1); e.noteOn (64, 1.f); } }
                for (auto x : l) { ok &= std::isfinite (x); pkx = std::max (pkx, (double) std::abs (x)); }
            }
        line (ok && pkx <= 0.9, F ("valeurs extrêmes (%d instruments, notes 0 et 127, octave ±3, transposition ±12, 96 kHz, changement d'instrument en jeu) : aucun NaN, crête %.2f", N, pkx));
    }
    // coupe-bas 200 Hz sur les shakers et maracas
    {
        Engine e; attach (e); e.prepare (sr); Params p; p.instrument = 80; p.space = 0; e.setParams (p);
        if (e.instrumentAvailable (80))
        {
            auto o = play (e, 48, 0.9f, sr, 0.4, 0.6);
            double lowE = 0, highE = 0; float lp = 0; const float a = (float) std::exp (-2 * 3.14159265 * 140.0 / sr);
            for (float x : o.l) { lp = a * lp + (1 - a) * x; lowE += (double) lp * lp; highE += (double) (x - lp) * (x - lp); }
            const double ratioDb = 10.0 * std::log10 ((lowE + 1e-20) / (highE + 1e-20));
            line (ratioDb < -15.0, F ("shakers (coupe-bas 200 Hz) : énergie < 140 Hz à %.1f dB sous le haut spectre", ratioDb));
        }
    }
    // mode Multiple percussions : 3 percussions (4 touches/octave) et 4 percussions (3 touches/octave)
    {
        bool ok = true; double pk = 0;
        for (int cnt : { 3, 4 })
        {
            Engine e; attach (e); e.prepare (sr); Params p; p.instrument = 8; p.multi = true; p.multiCount = cnt; p.multiInst = { 8, 10, 20, 24 }; e.setParams (p);
            for (int pc = 0; pc < 12; ++pc)
            {
                auto o = play (e, 60 + pc, 0.85f, sr, 0.15, 0.3);
                const double pkn = peak (o); ok &= pkn > 0.005 && pkn < 1.0; pk = std::max (pk, pkn);
            }
        }
        line (ok, F ("mode Multiple percussions (3x4 et 4x3 touches/octave) : toutes les tranches sonnent, crête %.2f", pk));
    }
    // banque invalide : refusée proprement
    {
        SampleLib bad; const char junk[] = "AFRB\x01\0\0\0garbage";
        if (bad.load (junk, sizeof junk) || bad.load ("", 0)) line (false, "banque .afrb invalide acceptée");
    }
    // CPU : 16 voix en continu
    for (int inst : { 9, 60, 80 })
    {
        Engine e; attach (e); e.prepare (48000); Params p; p.instrument = inst; p.space = 0.5f; e.setParams (p);
        std::vector<float> l (512), r (512); const auto t0 = std::chrono::steady_clock::now(); int blocks = 48000 * 10 / 512;
        for (int b = 0; b < blocks; ++b) { if (b % 6 == 0) for (int k = 0; k < 16; ++k) e.noteOn (40 + (b + k * 3) % 40, 0.8f); e.process (l.data(), r.data(), 512); }
        const double s = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
        line (s < 10 * 0.25, F ("charge : 16 voix (%s) + réverbération, 10 s traitées en %.2f s, soit %.1f %% d'un cœur", kInst[inst].name, s, 10 * s));
    }
    std::printf ("%s\n", fails ? "ÉCHECS" : "Tous les tests du moteur passent");
    if (report) { FILE* f = std::fopen (report, "a"); if (f) { std::fputs (rep.c_str(), f); std::fclose (f); } }
    return fails ? 1 : 0;
}
