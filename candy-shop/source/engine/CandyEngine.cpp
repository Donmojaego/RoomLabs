#include "CandyEngine.h"
static constexpr float kMasterTrim = 0.79432823f;   // -2 dB : sortie générale abaissée (01/12/2026)
#include <algorithm>
#include <cmath>
#if defined(__SSE__) || defined(_M_X64) || (defined(_M_IX86_FP) && _M_IX86_FP >= 1)
 #include <xmmintrin.h>
 #include <pmmintrin.h>
 #define CDY_HAS_SSE_FTZ 1
#endif

namespace cdy
{
namespace
{
constexpr double twoPi = 6.283185307179586;
constexpr double pi = 3.141592653589793;

inline float t60Coef (double seconds, double sr)
{
    return (float) std::exp (std::log (0.001) / (std::max (seconds, 0.0005) * sr));
}
inline float expCoef (double tauSeconds, double sr)
{
    return (float) std::exp (-1.0 / (std::max (tauSeconds, 0.0002) * sr));
}
inline float onePole (double hz, double sr) { return (float) (1.0 - std::exp (-twoPi * std::min (hz, sr * 0.45) / sr)); }
inline float fastTanh (float x)
{
    x = std::clamp (x, -3.f, 3.f);
    const float x2 = x * x;
    return x * (27.f + x2) / (27.f + 9.f * x2);
}
// Sinus haute précision (~-114 dB) sans appel trigonométrique lent dans la boucle audio
inline float fastSin01 (double p)
{
    double u = p - (double) (int64_t) p;
    if (u < 0.0) u += 1.0;
    const float sign = u < 0.5 ? 1.f : -1.f;
    const float x = (float) (u < 0.5 ? (2.0 * u) : (2.0 * u - 1.0));
    const float z = x - 0.5f;
    const float z2 = z * z;
    // cos(pi * z) sur [-0.5, 0.5] par polynôme pair d'ordre 6
    const float c = 1.f + z2 * (-4.9348022f + z2 * (4.0587121f - 1.3352628f * z2));
    return sign * c;
}
inline float fastPow2 (float x)
{
    // Approximation rapide de 2^x (~0.1% sur [0, 8]) pour l'enveloppe de filtre
    x = std::clamp (x, -6.f, 10.f);
    const int i = (int) std::floor (x);
    const float f = x - (float) i;
    const float p = 1.f + f * (0.6931472f + f * (0.2402265f + f * 0.0555041f));
    return std::ldexp (p, i);
}
inline float fastTanPi (float u)
{
    // tan(pi * u) sur [0, 0.45] par approximant rationnel de Padé
    // approximant polynomial rapide tan(pi * u) sans division critique
    const float x = std::clamp (u, 0.f, 0.45f) * (float) pi;
    const float x2 = x * x;
    return x * (1.f - 0.0951f * x2) / std::max (0.08f, 1.f - 0.4284f * x2);
}
struct ScopedFtz
{
#ifdef CDY_HAS_SSE_FTZ
    unsigned int oldMxcsr = 0;
    ScopedFtz()
    {
        oldMxcsr = _mm_getcsr();
        _mm_setcsr (oldMxcsr | 0x8040u); // FTZ + DAZ : évite les ralentissements dénormaux dans les queues
    }
    ~ScopedFtz() { _mm_setcsr (oldMxcsr); }
#endif
};
inline double polyBlepInv (double t, double dt, double invDt)
{
    if (t < dt) { t *= invDt; return t + t - t * t - 1.0; }
    if (t > 1.0 - dt) { t = (t - 1.0) * invDt; return t * t + t + t + 1.0; }
    return 0.0;
}
inline double polyBlep (double t, double dt)
{
    if (t < dt) { t /= dt; return t + t - t * t - 1.0; }
    if (t > 1.0 - dt) { t = (t - 1.0) / dt; return t * t + t + t + 1.0; }
    return 0.0;
}

const int chordIv[8][4] = { { 0, -1, -1, -1 }, { 0, 4, 7, -1 }, { 0, 3, 7, -1 }, { 0, 4, 7, 11 },
                            { 0, 3, 7, 10 }, { 0, 5, 7, -1 }, { 0, 7, 12, -1 }, { 0, 4, 7, 14 } };
const double arpBeats[6] = { 1.0, 0.5, 1.0 / 3.0, 0.25, 1.0 / 6.0, 0.125 };

// boîte à rythmes : réglages par kit + placement stéréo subtil
const float kitTune[5]  = { 1.f, 1.12f, 0.88f, 1.25f, 0.94f };
const float kitDecay[5] = { 1.f, 0.7f, 1.4f, 0.55f, 1.15f };
const float kitColor[5] = { 1.f, 1.3f, 0.75f, 1.6f, 1.1f };
const float drumPan[12] = { 0.f, 0.28f, -0.10f, 0.0f, -0.18f, 0.22f, 0.20f, -0.22f, 0.14f, -0.26f, -0.12f, 0.12f };
// groupe d'affichage : 0 tam-tam, 1 tambour, 2 claves
const int drumGroup[12] = { 0, 2, 1, 1, 0, 2, 0, 2, 2, 1, 2, 1 };
} // namespace

void CandyEngine::prepare (double sampleRate, int maxBlock)
{
    sr = sampleRate > 1000.0 ? sampleRate : 48000.0;
    invSr = 1.0 / sr;
    const size_t blk = (size_t) std::clamp (maxBlock, 512, 8192);
    workL.assign (blk, 0.f);
    workR.assign (blk, 0.f);
    drumL.assign (blk, 0.f);
    drumR.assign (blk, 0.f);
    chorusBufL.assign ((size_t) (sr * 0.05) + 8, 0.f);
    chorusBufR.assign ((size_t) (sr * 0.05) + 8, 0.f);
    revPreL.assign ((size_t) (sr * 0.025) + 8, 0.f);
    revPreR.assign ((size_t) (sr * 0.025) + 8, 0.f);
    static const int combTL[4] = { 1116, 1277, 1422, 1557 };
    static const int combTR[4] = { 1188, 1356, 1491, 1617 };
    static const int apTL[2] = { 556, 341 };
    static const int apTR[2] = { 441, 225 };
    const double k = sr / 44100.0;
    for (int i = 0; i < 4; ++i)
    {
        combL[(size_t) i].b.assign ((size_t) (combTL[i] * k) + 1, 0.f);
        combR[(size_t) i].b.assign ((size_t) ((combTR[i] + 23) * k) + 1, 0.f);
    }
    for (int i = 0; i < 2; ++i)
    {
        apL[(size_t) i].b.assign ((size_t) (apTL[i] * k) + 1, 0.f);
        apR[(size_t) i].b.assign ((size_t) ((apTR[i] + 19) * k) + 1, 0.f);
    }
    const double lfoW = twoPi * 0.55 * invSr;
    chLfoCos = std::cos (lfoW);
    chLfoSin = std::sin (lfoW);
    chLfoS = 0.0; chLfoC = 1.0;
    reset();
}

void CandyEngine::reset()
{
    for (auto& v : voices) v = Voice {};
    for (auto& d : drums) d = Drum {};
    heldCount = 0; arpIndex = -1; arpDir = 1; arpCurrent = -1; arpPhase = 0.0; arpWasRunning = false;
    std::fill (chorusBufL.begin(), chorusBufL.end(), 0.f);
    std::fill (chorusBufR.begin(), chorusBufR.end(), 0.f);
    std::fill (revPreL.begin(), revPreL.end(), 0.f);
    std::fill (revPreR.begin(), revPreR.end(), 0.f);
    chorusW = 0; revPreW = 0;
    chorusHpfL = chorusHpfR = revHpfL = revHpfR = 0.f;
    for (auto* arr : { &combL, &combR }) for (auto& c : *arr) { std::fill (c.b.begin(), c.b.end(), 0.f); c.i = 0; c.store = 0.f; }
    for (auto* arr : { &apL, &apR }) for (auto& a : *arr) { std::fill (a.b.begin(), a.b.end(), 0.f); a.i = 0; }
    follower = 0.f; toneLowL = toneLowR = toneHiL = toneHiR = dynEnv = 0.f;
}

void CandyEngine::setParams (const Params& p)
{
    const bool arpTurnedOff = prm.arpOn && ! p.arpOn;
    prm = p;
    prm.unison = std::clamp (prm.unison, 1, 3);
    prm.chord = std::clamp (prm.chord, 0, 7);
    prm.arpRate = std::clamp (prm.arpRate, 0, 5);
    prm.arpOct = std::clamp (prm.arpOct, 1, 3);
    prm.kit = std::clamp (prm.kit, 0, 4);
    if (arpTurnedOff) releaseKey (-1);

    // Précalcul symétrique L/R des oscillateurs d'unisson (1, 2 ou 3) :
    // pour unison=3, -det et +det sont symétriques sur L et R (exactement 0.0 cent d'écart)
    // avec largeur Mid/Side analogique sur le canal droit.
    static const double detunePat2[2] = { -0.5, 0.5 };
    static const double detunePat3[3] = { -1.0, 0.0, 1.0 };
    static const float panPat2[2] = { -0.22f, 0.22f };

    uniOscCount = prm.unison;
    uniNorm = 1.f / (float) std::sqrt ((double) uniOscCount);
    for (int u = 0; u < uniOscCount; ++u)
    {
        const double pat = uniOscCount == 1 ? 0.0 : (uniOscCount == 2 ? detunePat2[u] : detunePat3[u]);
        const double cents = pat * (double) prm.detune;
        uniMul[(size_t) u] = std::pow (2.0, cents / 1200.0);
        if (uniOscCount == 3)
        {
            uniPanL[(size_t) u] = (u == 1) ? 0.78f : 0.62f;
            uniPanR[(size_t) u] = (u == 1) ? 0.78f : -0.62f;
        }
        else
        {
            const float pan = uniOscCount == 1 ? 0.f : panPat2[u];
            const double ang = (pan * 0.5 + 0.5) * (pi * 0.5);
            uniPanL[(size_t) u] = (float) std::cos (ang);
            uniPanR[(size_t) u] = (float) std::sin (ang);
        }
    }
}

float CandyEngine::noise()
{
    rng = rng * 1664525u + 1013904223u;
    return ((float) (rng >> 9) / 4194304.f) - 1.f;
}

int CandyEngine::activeVoices() const
{
    int n = 0; for (auto& v : voices) n += v.active ? 1 : 0; return n;
}

// ---------------------------------------------------------------------------
void CandyEngine::noteOn (int channel, int note, float vel)
{
    vel = std::clamp (vel, 0.f, 1.f);
    if (isDrum (channel, note))
    {
        Drum* d = nullptr;
        for (auto& x : drums) if (! x.active) { d = &x; break; }
        if (d == nullptr) { d = &drums[0]; for (auto& x : drums) if (x.t > d->t) d = &x; }
        *d = Drum {};
        d->active = true; d->slot = ((note % 12) + 12) % 12; d->vel = vel;
        const double ang = (drumPan[d->slot] * 0.5 + 0.5) * (pi * 0.5);
        d->panL = (float) std::cos (ang);
        d->panR = (float) std::sin (ang);
        fb.drumHits[drumGroup[d->slot]].fetch_add (1, std::memory_order_relaxed);
        return;
    }

    int w = 0;
    for (int i = 0; i < heldCount; ++i)
        if (held[(size_t) i] != note) { held[(size_t) w] = held[(size_t) i]; heldVel[(size_t) w] = heldVel[(size_t) i]; ++w; }
    heldCount = std::min (w, (int) held.size() - 1);
    held[(size_t) heldCount] = note; heldVel[(size_t) heldCount] = vel; ++heldCount;

    if (prm.arpOn)
    {
        if (! arpWasRunning) { arpPhase = 1.0; arpIndex = -1; arpDir = 1; arpWasRunning = true; }   // premier pas tout de suite
        return;
    }
    for (int k = 0; k < 4; ++k)
    {
        const int iv = chordIv[prm.chord][k];
        if (iv < 0) break;
        startVoice (note + iv, note, vel);
    }
    fb.noteHits.fetch_add (1, std::memory_order_relaxed);
}

void CandyEngine::noteOff (int channel, int note)
{
    if (isDrum (channel, note)) return;    // percussions : sons courts, sans relâchement
    int w = 0;
    for (int i = 0; i < heldCount; ++i)
        if (held[(size_t) i] != note) { held[(size_t) w] = held[(size_t) i]; heldVel[(size_t) w] = heldVel[(size_t) i]; ++w; }
    heldCount = w;
    releaseKey (note);
    if (heldCount == 0) { releaseKey (-1); arpWasRunning = false; }
}

void CandyEngine::allNotesOff()
{
    heldCount = 0; arpWasRunning = false;
    for (auto& v : voices) if (v.active) { v.released = true; v.stage = 3; }
}

void CandyEngine::releaseKey (int key)
{
    for (auto& v : voices)
        if (v.active && ! v.released && v.key == key) { v.released = true; v.stage = 3; }
}

void CandyEngine::startVoice (int note, int key, float vel)
{
    if (note < 0 || note > 127) return;
    Voice* v = nullptr;
    for (auto& x : voices) if (! x.active) { v = &x; break; }
    if (v == nullptr)
    {
        float best = 2.f;
        for (auto& x : voices) if (x.released && x.env < best) { best = x.env; v = &x; }
    }
    if (v == nullptr) { v = &voices[0]; for (auto& x : voices) if (x.age < v->age) v = &x; }

    const bool wasActive = v->active;
    const float keepEnv = wasActive ? v->env : 0.f;
    *v = Voice {};
    v->active = true; v->note = note; v->key = key; v->vel = vel;
    v->hz = 440.0 * std::pow (2.0, (note + prm.tune - 69.0) / 12.0);
    v->keyRatio = (float) std::clamp (std::pow (v->hz / 261.6256, 0.30), 0.75, 2.0);
    v->env = keepEnv;           // voix volée : repart du niveau actuel, pas de clic
    v->age = ++ageCounter;

    // Largeur stéréo naturelle par note + alternance subtile
    const float keySpread = std::clamp ((note - 60) * 0.011f, -0.20f, 0.20f);
    const float voiceAlt = (v->age & 1) ? 0.07f : -0.07f;
    const float pan = std::clamp (keySpread + voiceAlt, -0.30f, 0.30f);
    const double ang = (pan * 0.5 + 0.5) * (pi * 0.5);
    v->panL = (float) std::cos (ang);
    v->panR = (float) std::sin (ang);

    // Phases variées en Synth pour supprimer les annulations en peigne ; phase 0 propre en Maillet/FM
    if (prm.algo == Algo::Synth)
    {
        for (int u = 0; u < 4; ++u) v->ph[u] = 0.5 + 0.5 * (double) noise();
        v->pwmPh = 0.5 + 0.5 * (double) noise();
        v->vibPh = 0.5 + 0.5 * (double) noise();
    }
    else
    {
        v->ph[1] = 0.008;
        v->vibPh = 0.25 * (double) (v->age & 3);
    }

    for (int i = 0; i < 5; ++i) v->partEnv[i] = 1.f;

    // Précalcul du filtre de frappe pour Mallet (résonance bois centrée sur la note)
    const double strikeFc = std::min (sr * 0.36, v->hz * (2.6 + 1.4 * std::max (0.f, prm.tone)) + 750.0);
    v->strikeA = onePole (strikeFc * 0.55, sr);
    v->strikeB = onePole (strikeFc * 1.65, sr);
    v->strikeDec = 1.f;
}

// ---------------------------------------------------------------------------
void CandyEngine::advanceArp()
{
    // séquence : touches tenues (accord compris), étendue sur les octaves
    int base[64]; int nb = 0;
    for (int i = 0; i < heldCount && nb < 60; ++i)
        for (int k = 0; k < 4 && nb < 60; ++k)
        {
            const int iv = chordIv[prm.chord][k];
            if (iv < 0) break;
            base[nb++] = held[(size_t) i] + iv;
        }
    if (prm.arpMode != 4) std::sort (base, base + nb);
    arpSeqLen = 0;
    for (int o = 0; o < prm.arpOct; ++o)
        for (int i = 0; i < nb && arpSeqLen < 64; ++i) arpSeq[(size_t) arpSeqLen++] = base[i] + 12 * o;
    if (arpSeqLen == 0) return;

    switch (prm.arpMode)
    {
        case 1: arpIndex = arpIndex <= 0 ? arpSeqLen - 1 : arpIndex - 1; break;
        case 2:
            if (arpSeqLen == 1) arpIndex = 0;
            else
            {
                if (arpIndex < 0) { arpIndex = 0; arpDir = 1; break; }
                if (arpIndex + arpDir >= arpSeqLen || arpIndex + arpDir < 0) arpDir = -arpDir;
                arpIndex += arpDir;
            }
            break;
        case 3: rng = rng * 1664525u + 1013904223u; arpIndex = (int) ((rng >> 8) % (uint32_t) arpSeqLen); break;
        default: arpIndex = (arpIndex + 1) % arpSeqLen; break;
    }
    arpIndex = std::clamp (arpIndex, 0, arpSeqLen - 1);
    releaseKey (-1);
    const float vel = heldVel[(size_t) std::max (0, heldCount - 1)];
    startVoice (arpSeq[(size_t) arpIndex], -1, vel);
    arpCurrent = arpSeq[(size_t) arpIndex];
    fb.arpStep.fetch_add (1, std::memory_order_relaxed);
    fb.noteHits.fetch_add (1, std::memory_order_relaxed);
}

// ---------------------------------------------------------------------------
void CandyEngine::renderVoiceBlock (Voice& v, float* dstL, float* dstR, int count)
{
    const float velGain = 1.f - prm.velSens + prm.velSens * v.vel;
    const bool hasDrop = (prm.pitchDrop > 0.f && v.t < 0.25);
    const bool hasNoise = (prm.noise > 0.f);
    const float nzScale = prm.noise * 0.42f;
    const float resoFk = 2.f - 1.88f * std::clamp (prm.reso, 0.f, 1.f);
    const float fenvMul = prm.fenv * (5.2f + 0.8f * v.vel);
    const float maxFc = (float) (sr * 0.45);
    const float warmDrive = 1.05f + 0.25f * std::max (0.f, -prm.tone);
    const int U = uniOscCount;

    // Précalcul du filtre statique si l'enveloppe de filtre est déjà retombée
    auto updateSvfCoefs = [&] () {
        const float modEnv = fastPow2 (fenvMul * v.fenvLevel);
        const float fc = std::clamp (prm.cutoff * v.keyRatio * modEnv, 45.f, maxFc);
        const float g = fastTanPi (fc * (float) invSr);
        v.fk = resoFk;
        v.a1 = 1.f / (1.f + g * (g + v.fk));
        v.a2 = g * v.a1;
        v.a3 = g * v.a2;
    };
    if (prm.algo != Algo::Mallet && (v.filterTick == 0 || (fenvMul > 1e-4f && v.fenvLevel > 1e-4f)))
        updateSvfCoefs();

    // Constantes d'unisson en float 32 bits pour la boucle Synth chaude
    float fdt[4] {}, finvDt[4] {}, fph[4] {};
    if (prm.algo == Algo::Synth)
    {
        for (int u = 0; u < U; ++u)
        {
            fph[u] = (float) v.ph[u];
            if (! hasDrop)
            {
                const double f = v.hz * uniMul[(size_t) u];
                fdt[u] = (f < sr * 0.47) ? (float) (f * invSr) : 0.f;
                finvDt[u] = fdt[u] > 0.f ? (1.f / fdt[u]) : 0.f;
            }
        }
    }

    auto blepF = [] (float t, float dt, float invDt) -> float {
        if (t < dt) { float u = t * invDt; return u + u - u * u - 1.f; }
        if (t > 1.f - dt) { float u = (t - 1.f) * invDt; return u * u + u + u + 1.f; }
        return 0.f;
    };

    const float m2 = modDecCoef, m3 = m2 * m2;
    const float modeDec[5] = { 1.f, (float) std::sqrt (m2), m2, m3, m3 * m2 };
    const float synthNormScale = uniNorm * 0.85f * warmDrive;

    for (int s = 0; s < count; ++s)
    {
        v.t += invSr;

        switch (v.stage)
        {
            case 0: v.env += aInc; if (v.env >= 1.f) { v.env = 1.f; v.stage = 1; } break;
            case 1: v.env = prm.sustain + (v.env - prm.sustain) * dCoef; break;
            default: v.env *= rCoef; break;
        }
        if (v.env < 1.0e-5f && (v.stage == 3 || (v.stage == 1 && prm.sustain <= 0.0005f && v.t > 0.02)))
        {
            v.active = false; v.env = 0.f;
            if (prm.algo == Algo::Synth) for (int u = 0; u < U; ++u) v.ph[u] = (double) fph[u];
            return;
        }

        const double hz = hasDrop
            ? v.hz * std::pow (2.0, (v.t < 0.25 ? prm.pitchDrop * std::exp (-v.t / 0.026) : 0.0) / 12.0)
            : v.hz;
        float sL = 0.f, sR = 0.f;

        if (prm.algo == Algo::Mallet)
        {
            const float bright = 0.65f + 0.35f * prm.tone;
            const float kalimbaMix = std::clamp (prm.tone * 0.9f, 0.f, 1.f);
            const double ratios[5] = { 1.0, 2.0, 3.98 + 0.02 * (double) kalimbaMix, 6.01 + 0.64 * (double) kalimbaMix, 9.24 + 0.60 * (double) kalimbaMix };
            const float amps[5] = { 1.0f, 0.24f * (1.f - 0.3f * kalimbaMix), 0.34f * bright, 0.11f * bright, 0.055f * bright };
            float core = 0.f, highL = 0.f, highR = 0.f;
            for (int i = 0; i < 5; ++i)
            {
                const double f = hz * ratios[i];
                if (f >= sr * 0.45) continue;
                v.partPh[i] += f * invSr;
                if (v.partPh[i] >= 1.0) v.partPh[i] -= 1.0;
                v.partEnv[i] *= modeDec[i];
                const float osc = amps[i] * v.partEnv[i] * fastSin01 (v.partPh[i]);
                if (i == 0) core += osc + 0.045f * osc * std::abs (osc);
                else if (i <= 2) core += osc;
                else
                {
                    const float panM = (i & 1) ? 0.16f : -0.16f;
                    highL += osc * (1.f - panM);
                    highR += osc * (1.f + panM);
                }
            }
            float strike = 0.f;
            if (v.t < 0.016)
            {
                v.strikeDec *= sparkleDecCoef;
                const float n = noise();
                v.strikeHp += v.strikeA * (n - v.strikeHp);
                v.strikeBp += v.strikeB * ((n - v.strikeHp) - v.strikeBp);
                strike = v.strikeBp * (0.35f + 0.55f * v.vel) * v.strikeDec;
            }
            float vib = 1.f;
            if (prm.fmDecay > 0.45f && prm.chorus > 0.15f)
            {
                v.vibPh += 4.8 * invSr;
                if (v.vibPh >= 1.0) v.vibPh -= 1.0;
                vib = 1.f - 0.10f * prm.chorus * (0.5f + 0.5f * fastSin01 (v.vibPh));
            }
            const float baseL = (core + highL + strike) * vib * 0.72f;
            const float baseR = (core + highR + strike) * vib * 0.72f;
            sL = baseL * v.panL * 1.38f;
            sR = baseR * v.panR * 1.38f;
        }
        else if (prm.algo == Algo::Fm)
        {
            v.partEnv[0] *= modDecCoef;
            v.partEnv[1] *= sparkleDecCoef;
            const double fMod = hz * prm.fmRatio;
            const double fSpk = hz * std::min (16.0, (double) prm.fmRatio * 2.0);
            if (fMod < sr * 0.46) { v.modPh += fMod * invSr; if (v.modPh >= 1.0) v.modPh -= 1.0; }
            if (fSpk < sr * 0.46) { v.modPh2 += fSpk * invSr; if (v.modPh2 >= 1.0) v.modPh2 -= 1.0; }
            const float modSig = fastSin01 (v.modPh + 0.024 * (double) v.modLast);
            v.modLast = modSig;
            const float spkSig = fastSin01 (v.modPh2);
            const double modPhase = prm.fmAmount * (0.83 + 0.285 * v.vel) * v.partEnv[0] * modSig
                                  + prm.fmAmount * 0.38 * v.partEnv[1] * spkSig;
            const double spreadMul = (prm.detune > 1.f || prm.unison > 1) ? 1.0018 : 1.0;
            v.ph[0] += hz * invSr; if (v.ph[0] >= 1.0) v.ph[0] -= 1.0;
            v.ph[1] += hz * spreadMul * invSr; if (v.ph[1] >= 1.0) v.ph[1] -= 1.0;
            const float cL = fastSin01 (v.ph[0] + modPhase);
            const float cR = fastSin01 (v.ph[1] + modPhase * 0.96);
            const float body = 0.14f * fastSin01 (v.ph[0]);
            sL = (cL + body) * 0.88f;
            sR = (cR + body) * 0.88f;
        }
        else // Algo::Synth
        {
            if (prm.wave == 3)
            {
                v.pwmPh += 0.75 * invSr;
                if (v.pwmPh >= 1.0) v.pwmPh -= 1.0;
                if ((v.filterTick & 31) == 0)
                    for (int u = 0; u < U; ++u)
                        v.pwmDuty[u] = 0.5f + 0.075f * fastSin01 (v.pwmPh + 0.23 * u);
            }
            for (int u = 0; u < U; ++u)
            {
                float dt = fdt[u], invDt = finvDt[u];
                if (hasDrop)
                {
                    const double f = hz * uniMul[(size_t) u];
                    if (f >= sr * 0.47) continue;
                    dt = (float) (f * invSr);
                    invDt = 1.f / dt;
                }
                else if (dt <= 0.f) continue;

                float p = fph[u] + dt;
                if (p >= 1.f) p -= 1.f;
                fph[u] = p;
                float fo;
                if (prm.wave == 2)
                {
                    fo = 2.f * p - 1.f - blepF (p, dt, invDt);
                }
                else if (prm.wave == 3)
                {
                    const float duty = v.pwmDuty[u];
                    float t2 = p + (1.f - duty); if (t2 >= 1.f) t2 -= 1.f;
                    fo = (p < duty ? 1.f : -1.f) + blepF (p, dt, invDt) - blepF (t2, dt, invDt);
                }
                else if (prm.wave == 1)
                {
                    fo = 1.f - 4.f * std::abs (p - 0.5f);
                }
                else
                {
                    const float s1 = fastSin01 ((double) p);
                    const float s2 = 0.05f * (1.f + std::max (0.f, prm.tone)) * fastSin01 ((double) (p * 2.f));
                    fo = s1 + s2;
                }
                sL += fo * uniPanL[(size_t) u];
                sR += fo * uniPanR[(size_t) u];
            }
            // Saturation douce cubique sans division : chaleur analogique rapide
            const float xsL = std::clamp (sL * synthNormScale, -1.5f, 1.5f);
            const float xsR = std::clamp (sR * synthNormScale, -1.5f, 1.5f);
            sL = (xsL - 0.148f * xsL * xsL * xsL) * 0.82f;
            sR = (xsR - 0.148f * xsR * xsR * xsR) * 0.82f;
            if (U == 1) { sL *= v.panL * 1.32f; sR *= v.panR * 1.32f; }
        }

        if (hasNoise)
        {
            sL += noise() * nzScale;
            sR += noise() * nzScale;
        }

        if (prm.algo != Algo::Mallet)
        {
            v.fenvLevel *= fdCoef;
            if ((v.filterTick++ & 31) == 0 && fenvMul > 1e-4f && v.fenvLevel > 1e-4f)
                updateSvfCoefs();

            const float a1 = v.a1, a2 = v.a2, a3 = v.a3;
            const float v3L = sL - v.ic2L, v1L = a1 * v.ic1L + a2 * v3L, v2L = v.ic2L + a2 * v.ic1L + a3 * v3L;
            v.ic1L = std::clamp (2.f * v1L - v.ic1L, -3.f, 3.f);
            v.ic2L = 2.f * v2L - v.ic2L;

            const float v3R = sR - v.ic2R, v1R = a1 * v.ic1R + a2 * v3R, v2R = v.ic2R + a2 * v.ic1R + a3 * v3R;
            v.ic1R = std::clamp (2.f * v1R - v.ic1R, -3.f, 3.f);
            v.ic2R = 2.f * v2R - v.ic2R;

            sL = v2L;
            sR = v2R;
        }

        const float envGain = v.env * velGain;
        dstL[s] += sL * envGain;
        dstR[s] += sR * envGain;
    }
    if (prm.algo == Algo::Synth) for (int u = 0; u < U; ++u) v.ph[u] = (double) fph[u];
}

void CandyEngine::renderDrum (Drum& d, float& l, float& r)
{
    const int k = prm.kit;
    const float tu = kitTune[k], dc = kitDecay[k], col = kitColor[k];
    d.t += invSr;
    const double t = d.t;
    float s = 0.f, len = 0.5f;
    auto tone = [&] (double f0, double dropMul, double dropT, double dec) {
        const double f = f0 * tu * (1.0 + (dropMul - 1.0) * std::exp (-t / dropT));
        d.ph += f * invSr; if (d.ph >= 1.0) d.ph -= 1.0;
        return (float) (std::sin (d.ph * twoPi) * std::exp (-t / (dec * dc)));
    };
    auto band = [&] (double center, double dec) {
        const float n = noise();
        const float a = onePole (center * col * 0.55, sr), b = onePole (center * col * 1.65, sr);
        d.hp += a * (n - d.hp);
        const float hpOut = n - d.hp;
        d.bp1 += b * (hpOut - d.bp1);
        return d.bp1 * 1.85f * (float) std::exp (-t / (dec * dc));
    };
    switch (d.slot)
    {
        case 0: // tam-tam grave : sub profond + peau 1.59x + impact
        {
            const float body = tone (82.0, 2.1, 0.016, 0.34);
            d.ph2 += 82.0 * tu * 1.59 * invSr; if (d.ph2 >= 1.0) d.ph2 -= 1.0;
            const float rim = 0.22f * (float) std::sin (d.ph2 * twoPi) * (float) std::exp (-t / (0.09 * dc));
            s = std::tanh ((body * 1.15f + rim + band (950, 0.006) * 0.45f) * 1.15f);
            len = 2.4f; break;
        }
        case 1: // claves : bois bi-modal net + clic
        {
            s = tone (2350, 1.04, 0.002, 0.024) + 0.38f * (float) (std::sin (d.ph * twoPi * 2.56) * std::exp (-t / 0.009));
            len = 0.16f; break;
        }
        case 2: // tambour : fût résonant + timbre caisse claire double bande
        {
            const float f0 = tone (215, 1.45, 0.009, 0.085) * 0.78f;
            const float sn = band (2400, 0.13) * 0.85f;
            s = std::tanh ((f0 + sn) * 1.1f);
            len = 0.7f; break;
        }
        case 3: // claquement (clap) multi-rafales stéréo
        {
            const double tt = t < 0.032 ? std::fmod (t, 0.0085) : t - 0.024;
            const float burst = (float) (std::exp (-tt / 0.0045) * 0.95 + (t > 0.022 ? 0.55 * std::exp (-(t - 0.022) / (0.125 * dc)) : 0.0));
            s = band (1250, 0.14) * burst * 2.1f;
            len = 0.65f; break;
        }
        case 4: // tam-tam médium
        {
            const float body = tone (138, 1.65, 0.015, 0.25);
            d.ph2 += 138.0 * tu * 1.58 * invSr; if (d.ph2 >= 1.0) d.ph2 -= 1.0;
            s = std::tanh ((body * 1.05f + 0.2f * (float) std::sin (d.ph2 * twoPi) * (float) std::exp (-t / (0.08 * dc)) + band (1150, 0.005) * 0.35f) * 1.1f);
            len = 1.9f; break;
        }
        case 5: // tic d'horloge précis
        {
            s = band (5400, 0.0045) * 1.4f + tone (3150, 1.05, 0.002, 0.008) * 0.45f;
            len = 0.08f; break;
        }
        case 6: // tam-tam aigu
        {
            s = tone (215, 1.45, 0.014, 0.19) + band (1500, 0.005) * 0.32f;
            len = 1.5f; break;
        }
        case 7: // tac d'horloge boisé
        {
            s = tone (1680, 1.05, 0.002, 0.013) + band (3100, 0.0035) * 0.6f;
            len = 0.1f; break;
        }
        case 8: // machine métal FM 2 rapports
        {
            d.ph2 += 540.0 * tu * 1.414 * invSr; if (d.ph2 >= 1.0) d.ph2 -= 1.0;
            const double env = std::exp (-t / (0.18 * dc));
            d.ph += 540.0 * tu * invSr; if (d.ph >= 1.0) d.ph -= 1.0;
            s = (float) (std::sin (d.ph * twoPi + 4.2 * env * std::sin (d.ph2 * twoPi)) * env) * 0.72f;
            len = 1.0f; break;
        }
        case 9: // shaker stéréo propre (coupe-bas > 280 Hz)
        {
            const float att = (float) std::min (1.0, t / 0.0045);
            const float dbl = 1.f + 0.35f * (float) std::exp (-std::pow ((t - 0.025) / 0.012, 2.0));
            const float raw = band (6800, 0.055) * att * dbl;
            d.hp2 += onePole (300.0, sr) * (raw - d.hp2);
            s = raw - d.hp2;
            len = 0.4f; break;
        }
        case 10: // ressort / zap
        {
            const double f = (120.0 + 1700.0 * std::exp (-t / 0.038)) * tu;
            d.ph += f * invSr; if (d.ph >= 1.0) d.ph -= 1.0;
            s = (float) (std::sin (d.ph * twoPi) * std::exp (-t / (0.12 * dc))) * 0.82f;
            len = 0.8f; break;
        }
        default: // petit tambour sec
        {
            s = tone (820, 1.25, 0.004, 0.03) * 0.82f + band (2700, 0.026) * 0.72f;
            len = 0.25f; break;
        }
    }
    if (t > len * dc + 0.05) d.active = false;
    const float out = s * (0.35f + 0.65f * d.vel);
    l += out * d.panL * 1.38f;
    r += out * d.panR * 1.38f;
}

// ---------------------------------------------------------------------------
void CandyEngine::render (float* outL, float* outR, int n)
{
    ScopedFtz ftzGuard;
    aInc = (float) (1.0 / (std::max (0.5f, prm.attackMs) * 0.001 * sr));
    dCoef = t60Coef (prm.decayMs * 0.001, sr);
    rCoef = t60Coef (prm.releaseMs * 0.001, sr);
    fdCoef = t60Coef (prm.fdecayMs * 0.001, sr);
    modDecCoef = t60Coef (prm.fmDecay, sr);
    sparkleDecCoef = expCoef (0.018 + 0.035 * (double) prm.fmDecay, sr);

    const float toneA = onePole (650.0, sr);
    const float airA = onePole (5800.0, sr);
    const float chHpfA = onePole (170.0, sr);
    const float revHpfA = onePole (180.0, sr);
    const float levelT = std::pow (10.f, prm.levelDb / 20.f);
    const float drumT = std::pow (10.f, prm.drumLevelDb / 20.f);
    const float smA = onePole (25.0, sr);
    const double stepSamples = std::max (8.0, 60.0 / tempo * arpBeats[prm.arpRate] * sr);
    const double arpInc = 1.0 / stepSamples;
    const float follUp = onePole (40.0, sr), follDown = onePole (3.0, sr);
    const float dynUp = onePole (150.0, sr), dynDn = onePole (8.0, sr);
    const int preDelaySamples = std::clamp ((int) (0.014 * sr), 4, (int) revPreL.size() - 2);
    const int maxChunk = std::max (64, (int) workL.size());
    float peak = 0.f;

    int pos = 0;
    while (pos < n)
    {
        int chunk = std::min (n - pos, maxChunk);
        bool doRelease = false, doStep = false;
        if (prm.arpOn && heldCount > 0)
        {
            if (arpPhase < prm.arpGate)
            {
                const int toGate = std::max (1, (int) std::ceil ((prm.arpGate - arpPhase) * stepSamples));
                if (toGate <= chunk) { chunk = toGate; doRelease = true; }
            }
            const int toStep = std::max (1, (int) std::ceil ((1.0 - arpPhase) * stepSamples));
            if (toStep <= chunk) { chunk = toStep; doStep = true; doRelease = false; }
        }

        std::fill_n (workL.data(), (size_t) chunk, 0.f);
        std::fill_n (workR.data(), (size_t) chunk, 0.f);
        for (auto& v : voices)
            if (v.active) renderVoiceBlock (v, workL.data(), workR.data(), chunk);

        std::fill_n (drumL.data(), (size_t) chunk, 0.f);
        std::fill_n (drumR.data(), (size_t) chunk, 0.f);
        for (auto& d : drums)
        {
            if (! d.active) continue;
            for (int i = 0; i < chunk; ++i)
            {
                if (! d.active) break;
                renderDrum (d, drumL[(size_t) i], drumR[(size_t) i]);
            }
        }

        const float tn = std::clamp (prm.tone, -1.f, 1.f);
        const float toneLowK = 1.f - 0.42f * tn;
        const float toneHiK = 1.f + 0.72f * tn;
        const float airAmt = std::max (0.f, tn) * 0.28f;
        const bool useChorus = prm.chorus > 0.001f;
        const float chMix = prm.chorus * 0.78f;
        const int sz = (int) chorusBufL.size();
        const float fSz = (float) sz;
        const float srMs = (float) (0.001 * sr);
        const float drumScale = drumT * 0.6f;
        const int psz = (int) revPreL.size();

        for (int i = 0; i < chunk; ++i)
        {
            float xl = workL[(size_t) i] * 0.45f;
            float xr = workR[(size_t) i] * 0.45f;

            toneLowL += toneA * (xl - toneLowL);
            toneLowR += toneA * (xr - toneLowR);
            toneHiL += airA * (xl - toneHiL);
            toneHiR += airA * (xr - toneHiR);
            xl = toneLowL * toneLowK + (xl - toneLowL) * toneHiK + (xl - toneHiL) * airAmt;
            xr = toneLowR * toneLowK + (xr - toneLowR) * toneHiK + (xr - toneHiR) * airAmt;

            float cl = xl, cr = xr;
            if (useChorus)
            {
                chorusHpfL += chHpfA * (xl - chorusHpfL);
                chorusHpfR += chHpfA * (xr - chorusHpfR);
                chorusBufL[(size_t) chorusW] = xl - chorusHpfL;
                chorusBufR[(size_t) chorusW] = xr - chorusHpfR;

                const double nextS = chLfoS * chLfoCos + chLfoC * chLfoSin;
                const double nextC = chLfoC * chLfoCos - chLfoS * chLfoSin;
                chLfoS = nextS; chLfoC = nextC;
                if ((i & 255) == 0)
                {
                    const double invMag = 1.0 / std::sqrt (chLfoS * chLfoS + chLfoC * chLfoC);
                    chLfoS *= invMag; chLfoC *= invMag;
                }
                const float s1 = (float) chLfoS, c1 = (float) chLfoC;
                auto tap = [&] (const std::vector<float>& buf, float ms) {
                    float rp = (float) chorusW - ms * srMs;
                    if (rp < 0.f) rp += fSz;
                    int i0 = (int) rp;
                    if (i0 >= sz) i0 -= sz;
                    int i1 = i0 + 1; if (i1 >= sz) i1 = 0;
                    const float fr = rp - (float) i0;
                    return buf[(size_t) i0] + fr * (buf[(size_t) i1] - buf[(size_t) i0]);
                };
                const float dL = 0.55f * tap (chorusBufL, 8.5f + 2.8f * s1) + 0.45f * tap (chorusBufR, 12.0f - 2.4f * c1);
                const float dR = 0.55f * tap (chorusBufR, 9.2f + 2.8f * c1) + 0.45f * tap (chorusBufL, 12.8f + 2.4f * s1);
                if (++chorusW >= sz) chorusW = 0;
                cl = xl + chMix * dL;
                cr = xr + chMix * dR;
            }

            const float ax = std::max (std::abs (xl), std::abs (xr));
            follower += (ax > follower ? follUp : follDown) * (ax - follower);

            const float dl = drumL[(size_t) i] * drumScale;
            const float dr = drumR[(size_t) i] * drumScale;

            spaceSm += smA * (prm.space - spaceSm);
            float wl = 0.f, wr = 0.f;
            if (spaceSm > 0.001f)
            {
                const float rawInL = cl * 0.048f + dl * 0.010f;
                const float rawInR = cr * 0.048f + dr * 0.010f;
                revHpfL += revHpfA * (rawInL - revHpfL);
                revHpfR += revHpfA * (rawInR - revHpfR);
                revPreL[(size_t) revPreW] = rawInL - revHpfL;
                revPreR[(size_t) revPreW] = rawInR - revHpfR;
                int preRead = revPreW - preDelaySamples;
                if (preRead < 0) preRead += psz;
                const float inL = revPreL[(size_t) preRead];
                const float inR = revPreR[(size_t) preRead];
                if (++revPreW >= psz) revPreW = 0;

                for (int c = 0; c < 4; ++c)
                {
                    Comb& cbl = combL[(size_t) c];
                    const float yl = cbl.b[(size_t) cbl.i];
                    cbl.store = yl * 0.74f + cbl.store * 0.26f;
                    cbl.b[(size_t) cbl.i] = inL + cbl.store * 0.855f;
                    if (++cbl.i >= (int) cbl.b.size()) cbl.i = 0;
                    wl += yl;

                    Comb& cbr = combR[(size_t) c];
                    const float yr = cbr.b[(size_t) cbr.i];
                    cbr.store = yr * 0.74f + cbr.store * 0.26f;
                    cbr.b[(size_t) cbr.i] = inR + cbr.store * 0.855f;
                    if (++cbr.i >= (int) cbr.b.size()) cbr.i = 0;
                    wr += yr;
                }
                for (int a = 0; a < 2; ++a)
                {
                    AllPass& apl = apL[(size_t) a];
                    const float bol = apl.b[(size_t) apl.i];
                    apl.b[(size_t) apl.i] = wl + bol * 0.5f;
                    wl = bol - wl;
                    if (++apl.i >= (int) apl.b.size()) apl.i = 0;

                    AllPass& apr = apR[(size_t) a];
                    const float bor = apr.b[(size_t) apr.i];
                    apr.b[(size_t) apr.i] = wr + bor * 0.5f;
                    wr = bor - wr;
                    if (++apr.i >= (int) apr.b.size()) apr.i = 0;
                }
            }
            const float dry = 1.f - 0.30f * spaceSm;
            float L = cl * dry + wl * spaceSm * 1.45f + dl;
            float R = cr * dry + wr * spaceSm * 1.45f + dr;

            levelSm += smA * (levelT - levelSm);
            L *= levelSm * kMasterTrim;
            R *= levelSm * kMasterTrim;

            const float prePk = std::max (std::abs (L), std::abs (R));
            dynEnv += (prePk > dynEnv ? dynUp : dynDn) * (prePk - dynEnv);
            if (dynEnv > 0.72f)
            {
                const float g = 0.72f + (dynEnv - 0.72f) * 0.45f;
                const float scale = g / (dynEnv + 1e-6f);
                L *= scale;
                R *= scale;
            }

            auto safe = [] (float o) {
                const float a = std::abs (o);
                if (a > 0.9f) o = std::copysign (0.9f + 0.1f * fastTanh ((a - 0.9f) * 10.f), o);
                return std::isfinite (o) ? o : 0.f; };
            L = safe (L); R = safe (R);
            outL[pos + i] = L; if (outR) outR[pos + i] = R;
            peak = std::max (peak, std::max (std::abs (L), std::abs (R)));
        }

        if (prm.arpOn && heldCount > 0)
        {
            const double prevArp = arpPhase;
            arpPhase += arpInc * (double) chunk;
            if (doRelease || (prevArp < prm.arpGate && arpPhase >= prm.arpGate)) releaseKey (-1);
            if (doStep || arpPhase >= 1.0)
            {
                arpPhase -= std::floor (arpPhase);
                if (arpPhase < 0.0) arpPhase = 0.0;
                advanceArp();
            }
        }
        pos += chunk;
    }

    fb.energy.store (std::min (1.f, follower * 3.f), std::memory_order_relaxed);
    fb.level.store (peak, std::memory_order_relaxed);
    fb.voices.store (activeVoices(), std::memory_order_relaxed);
}
} // namespace cdy
