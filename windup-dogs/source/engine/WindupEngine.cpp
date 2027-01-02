#include "WindupEngine.h"
static constexpr float kMasterTrim = 0.79432823f;   // -2 dB : sortie générale abaissée (01/12/2026)
#include <algorithm>
#include <cmath>

namespace wd
{
namespace
{
constexpr double twoPi = 6.283185307179586, pi = 3.141592653589793;
inline float t60 (double s, double sr) { return (float) std::exp (std::log (0.001) / (std::max (s, 0.0005) * sr)); }
inline float onePole (double hz, double sr) { return (float) (1.0 - std::exp (-twoPi * std::min (hz, sr * 0.45) / sr)); }
struct SinTable { float t[2049]; SinTable() { for (int i = 0; i <= 2048; ++i) t[i] = (float) std::sin (twoPi * i / 2048.0); } };
inline float fastSin (double ph)
{
    static const SinTable tab;
    const double x = ph * 2048.0; const int i = (int) x & 2047; const float f = (float) (x - std::floor (x));
    return tab.t[i] + f * (tab.t[i + 1] - tab.t[i]);
}
inline double polyBlep (double t, double dt)
{
    if (t < dt) { t /= dt; return t + t - t * t - 1.0; }
    if (t > 1.0 - dt) { t = (t - 1.0) / dt; return t * t + t + t + 1.0; }
    return 0.0;
}
inline double wrap (double p) { return p - std::floor (p); }
const double kDiv[4] = { 1.0, 0.5, 0.25, 1.0 / 3.0 };
} // namespace

void WindupEngine::Svf::set (double hz, double q, double sr)
{
    const double g = std::tan (pi * std::min (hz, sr * 0.45) / sr);
    k = (float) (1.0 / std::max (0.3, q));
    a1 = (float) (1.0 / (1.0 + g * (g + k))); a2 = (float) (g * a1); a3 = (float) (g * a2);
}

void WindupEngine::prepare (double sampleRate, int)
{
    sr = sampleRate > 1000 ? sampleRate : 48000; invSr = 1.0 / sr;
    dlL.assign ((size_t) (sr * 1.5) + 8, 0.f); dlR.assign (dlL.size(), 0.f);
    static const int combT[8] = { 1116, 1188, 1277, 1356, 1422, 1491, 1557, 1617 }, apT[4] = { 556, 441, 341, 225 };
    const double k = sr / 44100.0 * 0.9;     // petite salle : jouet dans une chambre
    for (int i = 0; i < 8; ++i) { combL[(size_t) i].b.assign ((size_t) (combT[i] * k) + 1, 0.f); combR[(size_t) i].b.assign ((size_t) ((combT[i] + 23) * k) + 1, 0.f); }
    for (int i = 0; i < 4; ++i) { apL[(size_t) i].b.assign ((size_t) (apT[i] * k) + 1, 0.f); apR[(size_t) i].b.assign ((size_t) ((apT[i] + 23) * k) + 1, 0.f); }
    fadeStep = (float) (1.0 / (0.004 * sr));
    fricF.set (2300, 2.2, sr); fricF2.set (3700, 3.0, sr); motorF.set (118, 4.0, sr);
    bodyInst = -1;
    reset();
}

void WindupEngine::setBody (Inst i)
{
    // fréquences, Q et niveau des 3 modes du corps de chaque jouet
    static const double F[5][3] = { { 212, 486, 1160 }, { 158, 392, 905 }, { 980, 2100, 3400 }, { 305, 760, 1820 }, { 140, 332, 810 } };
    static const double Q[5] = { 7, 6, 11, 5, 6 };
    static const float A[5][3] = { { 1, .7f, .4f }, { 1, .8f, .45f }, { .3f, .2f, .12f }, { .8f, .6f, .4f }, { 1, .7f, .35f } };
    const int k = std::clamp ((int) i, 0, 4);
    for (int m = 0; m < 3; ++m) { bodyF[(size_t) m].set (F[k][m], Q[k], sr); bodyAmp[(size_t) m] = A[k][m]; }
    bodyInst = k;
}

void WindupEngine::reset()
{
    for (auto& v : voices) v = Voice {};
    for (auto& c : clicks) c = Click {};
    for (auto& f : fades) f = Voice {}; fadeG.fill (0.f);
    for (auto& b : bodyF) b.ic1 = b.ic2 = 0; fricF.ic1 = fricF.ic2 = fricF2.ic1 = fricF2.ic2 = motorF.ic1 = motorF.ic2 = 0; fricEnv = 0; bodySm = 0;
    hpL = hpR = revHp = lmL = lmR = lpL2 = lpR2 = 0; lastMecaStep = -1; mecaPpq = 0;
    std::fill (dlL.begin(), dlL.end(), 0.f); std::fill (dlR.begin(), dlR.end(), 0.f); dlW = 0;
    for (auto* a : { &combL, &combR }) for (auto& c : *a) { std::fill (c.b.begin(), c.b.end(), 0.f); c.i = 0; c.store = 0; }
    for (auto* a : { &apL, &apR }) for (auto& c : *a) { std::fill (c.b.begin(), c.b.end(), 0.f); c.i = 0; }
    heldCount = 0; follower = 0; toneL1 = toneL2 = toneR1 = toneR2 = 0; lastStep = -1; freeBeats = 0; windTarget = -1; windClicks = 0;
}

void WindupEngine::setParams (const Params& p)
{
    prm = p;
    prm.tickDiv = std::clamp (prm.tickDiv, 0, 3);
    prm.springTime = std::clamp (prm.springTime, 2.f, 600.f);
}
void WindupEngine::setTransport (double b, double q) { bpm = std::clamp (b > 1 ? b : 120.0, 30.0, 300.0); ppq = q; }
int WindupEngine::activeVoices() const { int n = 0; for (auto& v : voices) n += v.active; return n; }

// ---------------------------------------------------------------------------
void WindupEngine::addClick (double hz, double hz2, float amp, float ms, float pan, int delay)
{
    if (amp <= 0.0005f) return;
    Click* c = nullptr;
    for (auto& x : clicks) if (! x.on) { c = &x; break; }
    if (! c) { c = &clicks[0]; for (auto& x : clicks) if (x.env < c->env) c = &x; }
    *c = Click {};
    c->on = true; c->delay = delay; c->env = 1; c->coef = t60 (ms * 0.001, sr); c->amp = amp; c->pan = pan;
    c->a.set (hz, 14, sr); c->b.set (hz2, 9, sr);
}

void WindupEngine::wind()
{
    windTarget = 1.f; windClicks = 12; windNext = 0;
    fb.winds.fetch_add (1, std::memory_order_relaxed);
}

void WindupEngine::poke (int part)
{
    const float r = noise();
    switch (part)
    {
        case 0: { const Inst keep = prm.inst; prm.inst = Inst::Bells; const float d = prm.decayMs; prm.decayMs = 1800;
                  startVoice (88 + (int) (3 * std::abs (r)), 200, 0.45f); prm.inst = keep; prm.decayMs = d;
                  addClick (5200, 7600, 0.12f, 2.5f, 0.3f); break; }                                         // la cloche tinte
        case 1: for (int k = 0; k < 7; ++k) addClick (2600 + 700 * noise(), 4600, 0.16f, 3.f, -0.4f, (int) ((0.03 * k + 0.004 * noise()) * sr)); break;   // engrenages : cliquet
        case 2: { const Inst keep = prm.inst; prm.inst = Inst::Bells; const float d = prm.decayMs; prm.decayMs = 2200;
                  startVoice (84 + (int) (2 * std::abs (r)), 201, 0.55f); prm.inst = keep; prm.decayMs = d;
                  addClick (3300, 5200, 0.16f, 3.f, 0.5f); break; }                                         // le marteau frappe la clochette : elle sonne
        case 3: { const Inst keep = prm.inst; prm.inst = Inst::Drum;                                       // le batteur tape sur son tambour
                  startVoice (60, 202, 0.75f); prm.inst = keep;
                  addClick (240, 620, 0.32f, 24.f, -0.2f, (int) (0.13 * sr)); addClick (3100, 5200, 0.08f, 3.f, -0.2f, (int) (0.13 * sr)); break; }
        case 4: {                                                                                           // tuyaux : accord de Do majeur de l'instrument choisi (02/01/2027)
                  static const int chord[4] = { 60, 64, 67, 72 };
                  for (int k = 0; k < 4; ++k) startVoice (chord[k], 203 + k, 0.5f + 0.05f * (float) k);
                  pipeOff = (int) (0.9 * sr); addClick (900, 1800, 0.05f, 40.f, 0.f); break; }
        case 5: for (int k = 0; k < 5; ++k) addClick (3900 + 900 * noise(), 6800, 0.12f, 2.5f, 0.35f, (int) ((0.045 * k) * sr)); break;   // cylindre : picots
        default: break;
    }
    fb.noteHits.fetch_add (0, std::memory_order_relaxed);
}

void WindupEngine::noteOn (int note, float vel)
{
    vel = std::clamp (vel, 0.f, 1.f);
    int w = 0;
    for (int i = 0; i < heldCount; ++i) if (held[(size_t) i] != note) held[(size_t) w++] = held[(size_t) i];
    heldCount = std::min (w, (int) held.size() - 1);
    if (heldCount == 0 && activeVoices() == 0 && ppq < 0) { freeBeats = 0; lastStep = -1; }   // tic-tac libre : repart du début
    held[(size_t) heldCount++] = note;
    fb.noteHits.fetch_add (1, std::memory_order_relaxed);
    fb.lastNote.store (note, std::memory_order_relaxed);
    fb.lastVel.store (vel, std::memory_order_relaxed);
    startVoice (note, note, vel);
    // bruit mécanique de l'attaque (picot, marteau, piston…)
    const float m = prm.meca * vel, pan = std::clamp ((note - 60) / 40.f, -0.6f, 0.6f);
    switch (prm.inst)
    {
        case Inst::MusicBox: addClick (3600 + 900 * noise(), 6300, m * 0.45f, 3.f, pan); addClick (230, 520, m * 0.25f, 14.f, pan); break;   // picot + caisse en bois
        case Inst::ToyPiano: addClick (190, 560, m * 0.9f, 22.f, pan); addClick (2400, 4100, m * 0.22f, 3.f, pan); break;
        case Inst::Bells:    addClick (5200, 7600, m * 0.3f, 2.5f, pan); addClick (1500, 2900, m * 0.12f, 6.f, pan, (int) (0.006 * sr)); break;   // battant + petit rebond
        case Inst::Fanfare:  addClick (1300, 2500, m * 0.35f, 5.f, pan); addClick (420, 900, m * 0.2f, 18.f, pan); break;   // piston + soufflet
        case Inst::Drum: case Inst::Count: default: addClick (4600, 6900, m * 0.22f, 3.f, pan); break;
    }
}

void WindupEngine::noteOff (int note)
{
    int w = 0;
    for (int i = 0; i < heldCount; ++i) if (held[(size_t) i] != note) held[(size_t) w++] = held[(size_t) i];
    heldCount = w;
    for (auto& v : voices) if (v.active && ! v.released && v.key == note && v.inst != Inst::Drum) { v.released = true; v.stage = 3; }
    for (auto& v : voices) if (v.active && v.key == note && v.inst == Inst::Drum) v.released = true;
}

void WindupEngine::allNotesOff() { heldCount = 0; for (auto& v : voices) if (v.active) { v.released = true; v.stage = 3; } }

void WindupEngine::startVoice (int note, int key, float vel)
{
    if (note < 0 || note > 127) return;
    Voice* v = nullptr;
    for (auto& x : voices) if (! x.active) { v = &x; break; }
    if (! v) { float best = 2; for (auto& x : voices) if (x.released && x.aenv < best) { best = x.aenv; v = &x; } }
    if (! v) { v = &voices[0]; for (auto& x : voices) if (x.age < v->age) v = &x; }
    if (v->active)
    {   // la voix volée continue 4 ms en fondu au lieu d'être coupée net
        int fi = 0; for (int k = 1; k < 4; ++k) if (fadeG[(size_t) k] < fadeG[(size_t) fi]) fi = k;
        fades[(size_t) fi] = *v; fadeG[(size_t) fi] = 1.f;
    }
    *v = Voice {};
    v->active = true; v->note = note; v->key = key; v->vel = vel; v->age = ++ageCounter; v->inst = prm.inst;
    v->hz = 440.0 * std::pow (2.0, (note + prm.tune - 69.0) / 12.0);
    v->pan = std::clamp ((note - 60) / 40.f, -0.6f, 0.6f) + (noise() * 0.12f);
    // jeu mécanique : chaque frappe est un peu différente (hauteur ±2 cents, niveau ±0,7 dB, durée ±5 %)
    v->hz *= std::pow (2.0, noise() * 2.0 * prm.detune / 1200.0);
    v->vel = std::clamp (vel * (1.f + 0.08f * noise()), 0.f, 1.f);
    const double br = std::clamp ((double) prm.bright, 0.0, 1.0), vb = 0.4 + 0.6 * vel;
    const double base = std::clamp (prm.decayMs * 0.001 * std::pow (440.0 / v->hz, 0.35) * (1.0 + 0.05 * noise()), 0.05, 14.0);
    auto part = [&] (double ratio, double amp, double dec) {
        if (v->np >= 6 || v->hz * ratio >= sr * 0.45 || amp <= 0) return;
        const int k = v->np++; v->ratio[k] = ratio; v->amp[k] = (float) amp; v->env[k] = 1; v->coef[k] = t60 (base * dec * (1.0 + 0.04 * noise()), sr); v->ph[k] = wrap (0.13 * k + 0.02 * noise()); };
    switch (prm.inst)
    {
        case Inst::MusicBox:     // lame d'acier pincée par un picot : deux lames presque à l'unisson qui battent
            part (1.0, 1.0, 1.0); part (1.0021, 0.38, 0.9); part (3.0, 0.16 * vb, 0.25);
            part (5.93, 0.28 * br * vb, 0.06); part (9.1, 0.1 * br * vb, 0.03); break;
        case Inst::ToyPiano:     // tiges frappées : partiels inharmoniques courts, fondamental sec
            part (1.0, 1.0, 0.8); part (3.01, (0.12 + 0.35 * br) * vb, 0.28); part (5.41, 0.22 * br * vb, 0.12);
            part (8.93, 0.1 * br * vb, 0.05); part (0.5, 0.06, 0.35); break;
        case Inst::Bells:        // clochettes : partiels de cloche, longues queues, battements
            // 0.2.1 : moins agressives — partiels aigus plus doux et plus courts, second partiel allégé
            part (1.0, 0.8, 1.6); part (1.0 + 0.0035 * prm.detune, 0.24, 1.4); part (2.0, 0.28, 0.9); part (2.76, 0.3 * vb, 0.6);
            part (4.07, 0.18 * (0.4 + 0.6 * br) * vb, 0.32); part (5.4, 0.11 * br * vb, 0.18); break;
        case Inst::Fanfare:
        {
            v->f1.set (1150 + 500 * br, 4.5, sr); v->f2.set (2600 + 900 * br, 5.5, sr); v->lp.set (std::min (sr * 0.45, v->hz * (4 + 10 * br)), 0.7, sr);
            break;
        }
        case Inst::Drum: case Inst::Count: default:
        {
            const int d = note % 12; v->drum = d;
            const double tr = std::pow (2.0, ((note - d) - 60) / 12.0 * 0.5);   // une octave plus haut = sons un peu plus aigus
            auto tone = [&] (double f0, double f1, double pitchS, double decS, float amp) { v->f0 = f0 * tr; v->f1hz = f1 * tr; v->pitchCoef = t60 (pitchS, sr); v->toneCoef = t60 (decS, sr); v->toneEnv = 1; v->toneAmp = amp; };
            auto nz = [&] (double hz, double q, double decS, float amp) { v->nf.set (hz * std::sqrt (tr), q, sr); v->noiseCoef = t60 (decS, sr); v->noiseEnv = 1; v->noiseAmp = amp; };
            switch (d)
            {
                case 0: tone (240, 190, 0.05, 0.11, 0.55f); nz (3300, 1.2, 0.16, 0.8f); break;                      // tambour en fer-blanc
                case 1: tone (920, 900, 0.02, 0.05, 1.f); part (1.52, 0.35, 1); v->coef[0] = t60 (0.04, sr); nz (2100, 2, 0.012, 0.15f); break;   // bloc de bois
                case 2: tone (180, 118, 0.12, 0.26, 1.f); nz (900, 1.5, 0.05, 0.12f); break;                        // tom jouet
                case 3: nz (2700, 3, 0.007, 0.9f); v->noiseEnv = 0; v->clicks = 9; v->clickGap = 0.027; v->toneEnv = 0; break;   // crécelle
                case 4: nz (6800, 0.8, 0.45, 0.45f); tone (930, 930, 1, 0.32, 0.2f); part (1.48, 0.8, 1); part (2.17, 0.6, 1); for (int k = 0; k < v->np; ++k) v->coef[k] = t60 (0.3, sr); break;   // petite cymbale
                case 5: nz (3100, 3, 0.012, 1.f); v->clicks = 1; v->clickGap = 0.034; break;                         // castagnettes
                case 6: tone (1850, 1850, 1, 1.4, 0.45f); part (2.76, 0.5, 1); part (5.4, 0.25, 1); for (int k = 0; k < v->np; ++k) v->coef[k] = t60 (1.1, sr); nz (9000, 1, 0.01, 0.1f); break;   // triangle
                case 7: tone (560, 560, 1, 0.25, 0.7f); part (1.51, 0.7, 1); v->coef[0] = t60 (0.22, sr); nz (2500, 2, 0.01, 0.1f); break;   // cloche à vache jouet
                case 8: tone (330, 330, 0.45, 0.55, 0.9f); break;                                                    // ressort « boing »
                case 9: tone (115, 46, 0.06, 0.3, 1.f); nz (1500, 1, 0.008, 0.2f); break;                           // grosse caisse jouet
                case 10: nz (7200, 0.7, 0.14, 1.6f); v->toneEnv = 0; break;                                          // hochet
                case 11: default: tone (1150, 2150, 0.07, 0.2, 0.55f); break;                                       // couinement
            }
            for (int k = 0; k < v->np; ++k) v->env[k] = 1;
            v->f0 *= 1.0 + 0.012 * noise(); v->f1hz *= 1.0 + 0.012 * noise();
            v->noiseCoef = std::pow (v->noiseCoef, 1.f + 0.08f * noise());
            v->pan = std::clamp ((d - 5.5f) / 11.f * 0.7f + noise() * 0.05f, -0.6f, 0.6f);   // chaque jouet à sa place
            break;
        }
    }
}

// ---------------------------------------------------------------------------
void WindupEngine::renderVoice (Voice& v, float& l, float& r, double pitchMul)
{
    v.t += invSr;
    float s = 0;
    if (v.inst == Inst::Drum)
    {
        const int d = v.drum;
        if (v.clicks > 0) { v.clickT += invSr; if (v.clickT >= v.clickGap || v.t <= invSr * 1.5) { v.noiseEnv = 1; --v.clicks; v.clickT = 0; } }
        v.pitchEnv *= v.pitchCoef;
        double f;
        if (d == 8) f = v.f0 * (1.0 + 0.3 * std::sin (twoPi * 17.0 * v.t) * v.pitchEnv);
        else if (d == 11) f = v.f1hz + (v.f0 - v.f1hz) * v.pitchEnv;
        else f = v.f1hz + (v.f0 - v.f1hz) * v.pitchEnv;
        f *= pitchMul;
        if (v.toneEnv > 1e-5f)
        {
            v.dph = wrap (v.dph + f * invSr);
            float t = fastSin (v.dph);
            for (int k = 0; k < v.np; ++k) { v.ph[k] = wrap (v.ph[k] + f * v.ratio[k] * invSr); v.env[k] *= v.coef[k]; t += v.amp[k] * v.env[k] * fastSin (v.ph[k]); }
            if (d == 7) t = std::tanh (t * 2.5f) * 0.6f;
            s += t * v.toneEnv * v.toneAmp; v.toneEnv *= v.toneCoef;
        }
        if (v.noiseEnv > 1e-5f)
        {
            float n = v.nf.bp (noise()) * v.noiseEnv * v.noiseAmp * 2.2f;
            if (d == 10 && v.t < 0.02) n *= (float) (v.t / 0.02);
            s += n; v.noiseEnv *= v.noiseCoef;
        }
        s *= 0.9f * (0.35f + 0.65f * v.vel);
        if (v.toneEnv < 1e-4f && v.noiseEnv < 1e-4f && v.clicks == 0 && v.t > 0.04) v.active = false;
    }
    else
    {
        switch (v.stage)
        {
            case 0: v.aenv += aInc; if (v.aenv >= 1) { v.aenv = 1; v.stage = 1; } break;
            case 1: if (v.inst == Inst::Fanfare) { v.aenv = prm.sustain + (v.aenv - prm.sustain) * dCoef; if (std::abs (v.aenv - prm.sustain) < 1e-4f) v.stage = 2; } break;
            case 2: break;
            default: v.aenv *= rCoef; break;
        }
        const double hz = v.hz * pitchMul;
        if (v.inst == Inst::Fanfare)
        {
            // trompette jouet : impulsion étroite, deux formants nasillards, vibrato qui arrive doucement
            const double vib = 1.0 + 0.009 * std::min (1.0, v.t / 0.35) * fastSin (wrap (v.t * 5.6));
            const double dt = hz * vib * invSr;
            v.ph[0] = wrap (v.ph[0] + dt);
            double t2 = v.ph[0] + 0.72; t2 -= std::floor (t2);
            const double pulse = (v.ph[0] < 0.28 ? 1.0 : -1.0) + polyBlep (v.ph[0], dt) - polyBlep (t2, dt);
            const float x = v.lp.lp ((float) pulse);
            s = (v.f1.bp (x) * 1.1f + v.f2.bp (x) * 0.7f + x * 0.25f) * 0.55f * v.aenv * (0.5f + 0.5f * v.vel);
            if (v.stage == 3 && v.aenv < 1e-4f) v.active = false;
        }
        else
        {
            float sum = 0, mx = 0;
            for (int k = 0; k < v.np; ++k)
            {
                v.ph[k] = wrap (v.ph[k] + hz * v.ratio[k] * invSr); v.env[k] *= v.coef[k];
                const float e = v.amp[k] * v.env[k]; sum += e * fastSin (v.ph[k]); mx = std::max (mx, e);
            }
            if (v.t < 0.002) sum *= (float) (v.t / 0.002);            // pas de clic numérique
            s = sum * 0.42f * v.aenv * (0.35f + 0.65f * v.vel);
            if (mx * v.aenv < 1e-4f) v.active = false;
        }
    }
    const float pan = std::clamp (v.pan, -1.f, 1.f);
    l += s * std::sqrt (0.5f * (1 - pan)) * 1.41f;
    r += s * std::sqrt (0.5f * (1 + pan)) * 1.41f;
}

// ---------------------------------------------------------------------------
void WindupEngine::render (float* outL, float* outR, int n)
{
    if (pipeOff > 0 && (pipeOff -= n) <= 0)   // fin de l'accord des tuyaux : relâchement naturel
        for (auto& v : voices) if (v.active && ! v.released && v.key >= 203 && v.key <= 206) { v.released = true; v.stage = 3; }
    aInc = (float) (1.0 / (std::max (0.3f, prm.attackMs) * 0.001 * sr));
    dCoef = t60 (prm.decayMs * 0.001, sr); rCoef = t60 (prm.releaseMs * 0.001, sr);
    const float smA = onePole (15, sr), upA = onePole (40, sr), downA = onePole (2.5, sr);
    const float hpRev = onePole (180, sr), hpOut = onePole (28, sr), lmA = onePole (520, sr), lmB = onePole (190, sr);
    const float levelT = std::pow (10.f, prm.levelDb / 20.f);
    const double tuneMul = 1.0;
    const int dlSz = (int) dlL.size();
    const double spb = 60.0 / bpm;
    const double dlTarget = std::clamp (0.75 * spb, 0.05, 1.4) * sr;       // croche pointée
    float peak = 0;
    const bool playing = activeVoices() > 0 || heldCount > 0;
    if (bodyInst != (int) prm.inst) setBody (prm.inst);

    // ressort : se détend pendant le jeu, se remonte avec la clé (cliquet)
    if (windTarget > 0)
    {
        tens = std::min (1.f, tens + (float) (n * invSr / 0.7));
        if (tens >= 1.f && windClicks <= 0) windTarget = -1;
    }
    else if (prm.springOn && playing) tens = std::max (0.f, tens - (float) (n * invSr / prm.springTime));
    const float slack = prm.springOn ? 1.f - tens : 0.f;
    // 0.2.2 : le jouet reste accordé (sur Do / La 440) ; le « désaccord » du ressort ne vient que si on monte le bouton Désaccord
    const double droopCents = -70.0 * std::pow ((double) slack, 1.5) * prm.detune;

    for (int i = 0; i < n; ++i)
    {
        float l = 0, r = 0;
        // cliquet du remontage
        if (windClicks > 0)
        {
            windNext -= invSr;
            if (windNext <= 0) { addClick (2900 + 300 * noise(), 5200, 0.5f, 4.f, 0.25f); addClick (900, 1700, 0.18f, 9.f, 0.25f); --windClicks; windNext = 0.055; }
        }
        // tic-tac au tempo (calé sur l'hôte quand il joue, sinon libre tant que des notes sonnent)
        if (prm.tickOn)
        {
            double pos = -1;
            if (ppq >= 0) pos = ppq + i * invSr / spb;
            else if (playing) { freeBeats += invSr / spb * (prm.springOn ? 0.55 + 0.45 * tens : 1.0); pos = freeBeats; }
            if (pos >= 0)
            {
                const double div = kDiv[prm.tickDiv], q = pos / div; long long s = (long long) std::floor (q); const double f = q - (double) s;
                long long e = s; if ((s & 1) && f < prm.swing * 0.5) e = s - 1;
                if (e != lastStep)
                {
                    lastStep = e;
                    const bool tic = (e & 1) == 0; const float lv = prm.tickLevel * 0.55f;
                    if (tic) addClick (3150, 4800, lv, 5.f, -0.15f); else addClick (2050, 3350, lv * 0.85f, 6.f, 0.15f);
                    // jeu de l'échappement : petit rebond 9 à 16 ms après
                    addClick (2600 + 500 * noise(), 4300, lv * 0.22f * (0.4f + prm.meca), 3.f, tic ? -0.1f : 0.1f, (int) ((0.0125 + 0.0035 * noise()) * sr));
                    fb.ticks.fetch_add (1, std::memory_order_relaxed);
                }
                fb.beat.store ((float) (pos - std::floor (pos)), std::memory_order_relaxed);
            }
        }
        // petits cliquetis aléatoires du mécanisme pendant le jeu
        if (playing && prm.meca > 0.01f)
        {
            if (prm.mecaSync)
            {   // calé sur le tempo : grille de doubles-croches, plus souvent sur les contretemps, avec un peu de hasard (timing et niveau)
                const double pos = ppq >= 0 ? ppq + i * invSr / spb : (mecaPpq += invSr / spb);
                const long long st = (long long) std::floor (pos * 4.0);
                if (st != lastMecaStep)
                {
                    lastMecaStep = st;
                    const int inBeat = (int) (((st % 4) + 4) % 4);
                    const float prob = (inBeat == 2 ? 0.75f : inBeat == 0 ? 0.35f : 0.28f) * (0.4f + 0.6f * prm.meca);
                    if (0.5f + 0.5f * noise() < prob)
                    {
                        const int late = (int) ((0.004 + 0.007 * std::abs (noise())) * sr);   // jamais pile : 4 à 11 ms après
                        const float a = (inBeat == 2 ? 0.07f : 0.045f) * prm.meca * (0.7f + 0.3f * noise());
                        addClick (2200 + 3800 * std::abs (noise()), 6500, a, 2.f, noise() * 0.6f, late);
                        fb.mecaHits.fetch_add (1, std::memory_order_relaxed);
                        if (noise() > 0.55f) addClick (2600 + 2000 * std::abs (noise()), 5200, a * 0.4f, 2.f, noise() * 0.6f, late + (int) (0.012 * sr));
                    }
                }
            }
            else
            {
                rattleAcc += invSr * prm.meca * 4.0;
                if (rattleAcc >= 1) { rattleAcc -= 1 + 0.8 * std::abs (noise()); addClick (2200 + 3800 * std::abs (noise()), 6500, 0.05f * prm.meca, 2.f, noise() * 0.6f); }
            }
        }
        // pleurage : lent + scintillement ; le ressort détendu fait baisser et trembler la hauteur
        if ((i & 15) == 0)
        {
            wobPh1 = wrap (wobPh1 + 16 * invSr * 0.73); wobPh2 = wrap (wobPh2 + 16 * invSr * 6.1);
        }
        const double wob = (prm.wobble + slack * 0.35 * prm.detune) * (11.0 * fastSin (wobPh1) + 3.5 * fastSin (wobPh2));
        const double pitchMul = tuneMul * std::pow (2.0, (wob + droopCents) / 1200.0);
        for (auto& v : voices) if (v.active) renderVoice (v, l, r, pitchMul);
        for (int k = 0; k < 4; ++k)
            if (fadeG[(size_t) k] > 0)
            {
                float fl = 0, fr = 0; renderVoice (fades[(size_t) k], fl, fr, pitchMul);
                l += fl * fadeG[(size_t) k]; r += fr * fadeG[(size_t) k];
                fadeG[(size_t) k] = std::max (0.f, fadeG[(size_t) k] - fadeStep);
                if (! fades[(size_t) k].active) fadeG[(size_t) k] = 0;
            }
        l *= 0.5f; r *= 0.5f;
        // frottement des engrenages + moteur : suit le jeu, plus fort quand le ressort est tendu
        fricEnv += (playing ? 0.00012f : 0.00004f) * ((playing ? 1.f : 0.f) - fricEnv);
        if (fricEnv > 1e-5f && prm.meca > 0.01f)
        {
            const float nz = noise(), speed = 0.55f + 0.45f * tens;
            const float fr = (fricF.bp (nz) * (0.7f + 0.3f * fastSin (wobPh2)) + fricF2.bp (nz) * 0.4f) * 0.010f + motorF.bp (nz) * 0.05f * speed;
            const float g = fricEnv * prm.meca * prm.meca;
            l += fr * g; r += fr * g * 0.92f;
        }
        // résonance du corps : la caisse répond à tout ce qui sonne
        bodySm += smA * (prm.meca - bodySm);
        if (bodySm > 0.005f)
        {
            const float in = (l + r) * 0.5f; float b = 0;
            for (int m = 0; m < 3; ++m) b += bodyF[(size_t) m].bp (in) * bodyAmp[(size_t) m];
            b *= 0.22f * bodySm;
            l += b; r += b * 0.85f;
        }
        for (auto& c : clicks)
        {
            if (! c.on) continue;
            if (c.delay > 0) { --c.delay; continue; }
            const float x = noise() * c.env; c.env *= c.coef;
            const float o = (c.a.bp (x) * 1.0f + c.b.bp (x) * 0.7f) * c.amp * 1.6f;
            l += o * (0.5f - 0.5f * c.pan) * 1.2f; r += o * (0.5f + 0.5f * c.pan) * 1.2f;
            if (c.env < 1e-4f && std::abs (c.a.ic1) + std::abs (c.b.ic1) < 1e-5f) c.on = false;
            else if (c.env < 1e-6f) c.on = false;
        }

        // Tone
        toneSm += smA * (prm.tone - toneSm);
        if ((i & 15) == 0) toneA = onePole (600.0 * std::pow (2.0, toneSm * 5.0), sr);
        toneL1 += toneA * (l - toneL1); toneL2 += toneA * (toneL1 - toneL2);
        toneR1 += toneA * (r - toneR1); toneR2 += toneA * (toneR1 - toneR2);
        l = toneL2; r = toneR2;

        const float dry = 0.5f * (std::abs (l) + std::abs (r));
        follower += (dry > follower ? upA : downA) * (dry - follower);

        // Écho ping-pong au tempo
        echoSm += smA * (prm.echo - echoSm);
        dlTimeSm += (dlTimeSm <= 0 ? 1.f : 0.0005f) * ((float) dlTarget - dlTimeSm);
        if (echoSm > 0.001f)
        {
            double rp = dlW - dlTimeSm; while (rp < 0) rp += dlSz;
            const int i0 = (int) rp, i1 = (i0 + 1) % dlSz; const float fr = (float) (rp - i0);
            const float yl = dlL[(size_t) i0] + fr * (dlL[(size_t) i1] - dlL[(size_t) i0]), yr = dlR[(size_t) i0] + fr * (dlR[(size_t) i1] - dlR[(size_t) i0]);
            const float fbk = 0.22f + 0.48f * echoSm;
            dlL[(size_t) dlW] = (l + r) * 0.5f + yr * fbk; dlR[(size_t) dlW] = yl * fbk;
            dlW = (dlW + 1) % dlSz;
            l += yl * echoSm * 0.75f; r += yr * echoSm * 0.75f;
        }
        else { dlL[(size_t) dlW] = 0; dlR[(size_t) dlW] = 0; dlW = (dlW + 1) % dlSz; }

        // Espace
        spaceSm += smA * (prm.space - spaceSm);
        if (spaceSm > 0.001f)
        {
            // 0.2.1 : la réverbération ne reçoit plus les graves (passe-haut 180 Hz) et amortit plus les aigus
            const float mono = (l + r) * 0.5f; revHp += hpRev * (mono - revHp);
            const float in = (mono - revHp) * 0.03f, fbk = 0.76f + 0.15f * spaceSm, damp = 0.38f;
            float rl = 0, rr = 0;
            for (int c = 0; c < 8; ++c)
            {
                auto& cl = combL[(size_t) c]; auto& cr = combR[(size_t) c];
                float y = cl.b[(size_t) cl.i]; cl.store = y * (1 - damp) + cl.store * damp; cl.b[(size_t) cl.i] = in + cl.store * fbk; if (++cl.i >= (int) cl.b.size()) cl.i = 0; rl += y;
                y = cr.b[(size_t) cr.i]; cr.store = y * (1 - damp) + cr.store * damp; cr.b[(size_t) cr.i] = in + cr.store * fbk; if (++cr.i >= (int) cr.b.size()) cr.i = 0; rr += y;
            }
            for (int a = 0; a < 4; ++a)
            {
                auto& al = apL[(size_t) a]; auto& ar = apR[(size_t) a];
                float bo = al.b[(size_t) al.i]; al.b[(size_t) al.i] = rl + bo * 0.5f; rl = bo - rl; if (++al.i >= (int) al.b.size()) al.i = 0;
                bo = ar.b[(size_t) ar.i]; ar.b[(size_t) ar.i] = rr + bo * 0.5f; rr = bo - rr; if (++ar.i >= (int) ar.b.size()) ar.i = 0;
            }
            const float wet = spaceSm * 1.3f;
            l = l * (1 - 0.25f * spaceSm) + rl * wet; r = r * (1 - 0.25f * spaceSm) + rr * wet;
        }

        // 0.2.1 : sortie — passe-haut 28 Hz (pas de bosse ni de clic dans le grave) et léger creux 250–400 Hz pour les clochettes
        hpL += hpOut * (l - hpL); hpR += hpOut * (r - hpR); l -= hpL; r -= hpR;
        lmAmt += smA * ((bodyInst == 2 ? 0.32f : 0.f) - lmAmt);
        { lmL += lmA * (l - lmL); lmR += lmA * (r - lmR); const float bl = lmL - lpL2, br2 = lmR - lpR2; lpL2 += lmB * (lmL - lpL2); lpR2 += lmB * (lmR - lpR2); l -= lmAmt * bl; r -= lmAmt * br2; }
        levelSm += smA * (levelT - levelSm);
        l *= levelSm * kMasterTrim; r *= levelSm * kMasterTrim;   // master interne -2 dB (règle du 01/12/2026)
        auto safe = [] (float o) { const float a = std::abs (o);
            if (a > 0.9f) o = std::copysign (0.9f + 0.1f * std::tanh ((a - 0.9f) / 0.1f), o);
            return std::isfinite (o) ? o : 0.f; };
        l = safe (l); r = safe (r);
        outL[i] = l; if (outR) outR[i] = r;
        peak = std::max ({ peak, std::abs (l), std::abs (r) });
    }
    if (windTarget > 0 && tens >= 1.f && windClicks <= 0) windTarget = -1;
    fb.energy.store (std::min (1.f, follower * 3.f), std::memory_order_relaxed);
    fb.held.store (heldCount, std::memory_order_relaxed);
    fb.voices.store (activeVoices(), std::memory_order_relaxed);
    fb.tension.store (tens, std::memory_order_relaxed);
    fb.level.store (peak, std::memory_order_relaxed);
}
} // namespace wd
