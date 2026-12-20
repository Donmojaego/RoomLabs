// BURGER TRONIC — moteur hybride original (Room Labs Audio). Voir BurgerEngine.h.
#include "BurgerEngine.h"
#include <algorithm>
#include <mutex>

namespace bt
{
namespace
{
constexpr double kTwoPi = 6.283185307179586;
constexpr int kTabLen = 2048, kMips = 11;
inline float dbToGain (float db) { return std::pow (10.f, db * 0.05f); }
inline float clampf (float v, float a, float b) { return std::min (b, std::max (a, v)); }
inline float polyBlep (double t, double dt)
{
    if (t < dt) { const double x = t / dt; return (float) (x + x - x * x - 1.0); }
    if (t > 1.0 - dt) { const double x = (t - 1.0) / dt; return (float) (x * x + x + x + 1.0); }
    return 0.f;
}
inline uint32_t xorshift (uint32_t& s) { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s; }
inline float noise (uint32_t& s) { return (float) ((int32_t) xorshift (s)) * (1.f / 2147483648.f); }
inline double logCosh (double x) { const double a = std::fabs (x); return a > 18.0 ? a - 0.6931471805599453 : std::log (std::cosh (x)); }

// ---------- tables d'ondes à bande limitée (construites une seule fois, partagées) ----------
struct Tables { std::vector<float> d; float& at (int t, int f, int m, int i) { return d[(size_t) ((((t * 2 + f) * kMips + m) * (kTabLen + 1)) + i)]; } };
Tables& tables()
{
    static Tables T; static std::once_flag once;
    std::call_once (once, []
    {
        T.d.assign ((size_t) kTables * 2 * kMips * (kTabLen + 1), 0.f);
        std::vector<float> sinT (kTabLen); for (int i = 0; i < kTabLen; ++i) sinT[(size_t) i] = (float) std::sin (kTwoPi * i / kTabLen);
        auto amp = [] (int t, int f, int h) -> float
        {
            const float x = (float) h;
            switch (t)
            {
                case 0: { const float fc = f ? 2.f : 4.f; return std::exp (-(x - fc) * (x - fc) / (f ? 2.f : 5.f)) + 0.6f / (x * x); }          // Voyelle A / O
                case 1: { const int db[] = { 1, 2, 3, 4, 6, 8, 16 }; for (int k = 0; k < 7; ++k) if (h == db[k]) return (f ? (k % 2 ? .3f : .8f) : .7f) / (1 + k * .3f); return 0; }   // Orgue
                case 2: return (h % 2 ? 1.f : (f ? 0.f : 0.35f)) / x;                                                                       // Digital saw → carré
                case 3: { const int pa[] = { 1, 4, 7, 11, 1, 5, 9, 13 }; for (int k = 0; k < 4; ++k) if (h == pa[f * 4 + k]) return 1.f / (1 + k); return 0; }   // Cloche
                case 4: return f ? ((h >= 2 && h <= 6) ? 0.f : 1.f / x) : (h % 2 ? 1.f / (x * x) : 0.f);                                   // Creux
                case 5: return h <= (f ? 80 : 40) ? 1.f / std::pow (x, f ? .5f : .7f) : 0.f;                                                // Brillant
                case 6: return f ? (h == 2 ? .5f : 1.f / (x * x * x)) : 1.f / (x * x);                                                     // Sombre
                default: { uint32_t s = 1234u + (uint32_t) (h * 7919 + f * 104729); xorshift (s); return h <= 48 ? (0.3f + 0.7f * ((xorshift (s) & 1023) / 1023.f)) / x : 0.f; }   // Hybride
            }
        };
        for (int t = 0; t < kTables; ++t)
            for (int f = 0; f < 2; ++f)
                for (int m = 0; m < kMips; ++m)
                {
                    const int maxH = 1024 >> m; float peak = 0;
                    for (int i = 0; i < kTabLen; ++i)
                    {
                        float s = 0;
                        for (int h = 1; h <= maxH; ++h) { const float a = amp (t, f, h); if (a != 0.f) s += a * sinT[(size_t) ((i * h) & (kTabLen - 1))]; }
                        T.at (t, f, m, i) = s; peak = std::max (peak, std::fabs (s));
                    }
                    for (int i = 0; i < kTabLen; ++i) T.at (t, f, m, i) /= std::max (peak, 1e-6f);
                    T.at (t, f, m, kTabLen) = T.at (t, f, m, 0);
                }
        // même échelle pour toutes les tailles de table : on garde la normalisation de la plus riche (mip 0) pour éviter les sauts de niveau
    });
    return T;
}
constexpr float kFmRatio[8] = { 1.f, 2.f, 3.f, 0.5f, 4.f, 1.5f, 7.f, 1.5f };
} // namespace

const char* waveName (int engine, int wave)
{
    static const char* va[4] = { "Sinus", "Triangle", "Saw", "Pulse" };
    static const char* wt[8] = { "Voyelle", "Orgue", "Digital", "Cloche", "Creux", "Brillant", "Sombre", "Hybride" };
    static const char* fm[8] = { "FM 1:1", "FM 1:2", "FM 1:3", "FM Grave", "FM 1:4", "FM Quinte", "FM Métal", "Log Drum" };
    wave = std::clamp (wave, 0, 7);
    return engine == kVA ? va[wave & 3] : engine == kWT ? wt[wave] : fm[wave];
}

Engine::Engine() { tables(); }

void Engine::prepare (double sampleRate, int)
{
    sr = sampleRate > 0 ? sampleRate : 48000;
    aSm = (float) std::exp (-1.0 / (0.020 * sr));
    chL.assign ((size_t) (sr * 0.05) + 4, 0.f); chR = chL;
    dlL.assign ((size_t) (sr * 3.0) + 4, 0.f); dlR = dlL;
    const float ms[kFdn] = { 29.7f, 37.1f, 41.1f, 43.7f, 47.9f, 53.3f, 59.9f, 67.7f };
    for (int i = 0; i < kFdn; ++i) { fdnLen[i] = (int) (ms[i] * 1.3f * 0.001f * sr); fdn[i].assign ((size_t) fdnLen[i] + 1, 0.f); }
    pre.assign ((size_t) (sr * 0.02) + 2, 0.f);
    reset();
}

void Engine::snap()
{   // recale toutes les valeurs lissées sur les réglages actuels (utilisé au reset et au réveil après un silence complet)
    cur = next;
    for (int l = 0; l < kLayers; ++l)
    {
        const auto& lp = cur.layer[l]; auto& s = ls[(size_t) l];
        s.cut = lp.cutoff; s.res = lp.res; s.level = lp.level; s.pan = lp.pan; s.tune = lp.tune; s.detune = lp.detune; s.shape = lp.shape;
        s.engine = lp.engine; s.wave = lp.wave; s.sw = 1; s.switching = false; s.onGain = (lp.on && (cur.bun == 0 || l < 2)) ? 1.f : 0.f;
        stGain[(size_t) l] = 1;
    }
    smTone = cur.tone; smRes = cur.res; smEnv = cur.envAmt; smBite = cur.bite; smJuice = cur.juice; smMix = cur.mix;
    smMaster = dbToGain (cur.mayo + cur.level - 2.f); smKetchup = cur.ketchup; smChorus = cur.chorus; smReverb = cur.reverb; smRvSize = cur.reverbSize;
    smDelay = cur.tomato ? cur.delay : 0.f; smDelayFb = cur.delayFb; smWidth = cur.salad ? cur.width : 1.f; smVinyl = cur.friedOnion ? cur.vinyl : 0.f; smHiss = cur.rawOnion ? cur.hiss : 0.f;
    smSc = cur.scAmount; smVelo = cur.velo; curBun = cur.bun; curMeat = cur.meat; curFilter = cur.filterType; curStutter = cur.stutter; recipeGain = 1; recipeSwitch = false;
    rvSizeCached = -1.f;
}

void Engine::clearFx()
{
    std::fill (chL.begin(), chL.end(), 0.f); std::fill (chR.begin(), chR.end(), 0.f); std::fill (dlL.begin(), dlL.end(), 0.f); std::fill (dlR.begin(), dlR.end(), 0.f);
    for (auto& f : fdn) std::fill (f.begin(), f.end(), 0.f);
    std::fill (pre.begin(), pre.end(), 0.f);
    dlLpL = dlLpR = 0; for (int i = 0; i < kFdn; ++i) fdnLp[i] = 0;
    sideLp = 0; dXl = dXr = 0; crackle = crackleLp = 0; pink[0] = pink[1] = pink[2] = 0; vinylLp[0] = vinylLp[1] = 0; activity = 0;
}

void Engine::reset()
{
    for (auto& v : voices) { v = Voice {}; }
    snap();
    idle = false; quietCount = 0;
    bend = bendTarget; wheel = wheelTarget; beat = 0; lfoPhase = 0; duck = duckTarget = 0;
    clearFx();
    chPos = dlPos = prePos = 0; for (int i = 0; i < kFdn; ++i) { fdnPos[i] = 0; fdnLp[i] = 0; }
    dlTime = 0; dlLpL = dlLpR = 0; sideLp = 0; dXl = dXr = 0; dcXl = dcXr = dcYl = dcYr = 0; activity = 0; crackle = crackleLp = 0; pink[0] = pink[1] = pink[2] = 0; vinylLp[0] = vinylLp[1] = 0;
    rng = 0x9E3779B9u; lastFreq = 0;
}

void Engine::startVoice (Voice& v, int note, float vel, bool fromPrev)
{
    const bool was = v.active;
    v.active = true; v.held = true; v.sustained = false; v.note = note; v.vel = vel; v.age = ++ageCounter; v.steal = 1; v.stealing = false;
    v.freqTarget = 440.f * std::pow (2.f, (note - 69) / 12.f);
    v.freq = (fromPrev && lastFreq > 0 && cur.glide > 0.001f) ? lastFreq : v.freqTarget;
    v.pitchEnv = 12.f;
    for (auto& l : v.lv)
    {
        if (! was) { l = LayerVoice {}; }
        l.stage = 0; l.done = false;
    }
    lastFreq = v.freqTarget;
}

void Engine::noteOn (int note, float vel)
{
    if (vel <= 0) { noteOff (note); return; }
    if (idle) { idle = false; quietCount = 0; snap(); }   // sortie du repos : réglages recalés (aucun son n'était en cours)
    // sidechain interne : chaque note de la couche « source » fait respirer les couches sidechainées
    duckTarget = 1;
    for (auto& v : voices) if (v.active && v.note == note && ! v.stealing) { startVoice (v, note, vel, true); return; }   // re-déclenchement sans couper
    for (auto& v : voices) if (! v.active) { startVoice (v, note, vel, true); return; }
    Voice* victim = nullptr;   // vol de voix : la plus ancienne, de préférence relâchée, avec fondu court (4 ms)
    for (auto& v : voices) if (! v.stealing && (! victim || (! v.held && victim->held) || (v.held == victim->held && v.age < victim->age))) victim = &v;
    if (! victim) victim = &voices[0];
    victim->stealing = true; victim->pendNote = note; victim->pendVel = vel;
}

void Engine::noteOff (int note)
{
    for (auto& v : voices)
    {
        if (v.stealing && v.pendNote == note) { v.pendNote = -1; }
        if (! v.active || v.note != note || ! v.held) continue;
        v.held = false;
        if (sustainPedal) { v.sustained = true; continue; }
        for (auto& l : v.lv) l.stage = 3;
    }
}

void Engine::setSustain (bool on)
{
    sustainPedal = on;
    if (! on) for (auto& v : voices) if (v.active && v.sustained) { v.sustained = false; for (auto& l : v.lv) l.stage = 3; }
}

void Engine::allNotesOff()
{
    sustainPedal = false;
    for (auto& v : voices) { v.held = false; v.sustained = false; v.pendNote = -1; for (auto& l : v.lv) l.stage = 3; }
}

float Engine::oscVA (double ph, double dt, int wave, float shape)
{
    switch (wave & 3)
    {
        case 0: return (float) std::sin (kTwoPi * ph + shape * 1.4 * std::sin (kTwoPi * ph));   // sinus (pli doux)
        case 1: return (float) (4.0 * std::fabs (ph - 0.5) - 1.0);
        case 2: return (float) (2.0 * ph - 1.0) - polyBlep (ph, dt);
        default:
        {
            const double pw = 0.5 + 0.4 * shape;
            double t2 = ph + (1.0 - pw); if (t2 >= 1.0) t2 -= 1.0;
            return (float) ((ph < pw ? 1.0 : -1.0) + polyBlep (ph, dt) - polyBlep (t2, dt));
        }
    }
}

float Engine::oscWT (double ph, float freq, int table, float shape) const
{
    auto& T = tables();
    const float allowed = (float) (sr * 0.45 / std::max (freq, 1.f));
    int m = 0; while (m < kMips - 1 && (float) (1024 >> m) > allowed) ++m;
    const double pos = ph * kTabLen; const int i = (int) pos; const float fr = (float) (pos - i);
    const float* a = &T.at (table, 0, m, 0); const float* b = &T.at (table, 1, m, 0);
    const float va = a[i] + (a[i + 1] - a[i]) * fr, vb = b[i] + (b[i + 1] - b[i]) * fr;
    return va + (vb - va) * shape;
}

float Engine::renderLayer (Voice& v, int li, const LayerParams&, LayerState& s, float, float lfoCut, float& outR)
{
    auto& l = v.lv[(size_t) li];
    if (l.done) { outR = 0; return 0; }
    // enveloppe (attaque linéaire depuis la valeur courante, décroissances exponentielles)
    const auto& lp = cur.layer[li];
    switch (l.stage)
    {
        case 0: l.env += 1.f / (float) (std::max (lp.a, 0.001f) * sr); if (l.env >= 1.f) { l.env = 1.f; l.stage = 1; } break;
        case 1: l.env = lp.s + (l.env - lp.s) * (float) std::exp (-5.0 / (std::max (lp.d, 0.005f) * sr)); if (std::fabs (l.env - lp.s) < 1e-4f) l.stage = 2; break;
        case 2: l.env = lp.s; break;
        default: l.env *= (float) std::exp (-5.0 / (std::max (lp.r, 0.005f) * sr)); if (l.env < 1e-5f) { l.env = 0; l.done = true; } break;
    }
    if (s.onGain <= 0.f && l.stage != 3) { outR = 0; return 0; }
    // hauteur (facteurs par couche calculés une fois par échantillon dans process)
    float base = v.freq * pitchMul[li];
    if (s.engine == kFM && s.wave == 7) base *= std::exp2 (v.pitchEnv / 12.f);
    float out[2] = { 0, 0 };
    for (int o = 0; o < kOsc; ++o)
    {
        const float f = std::min (base * detMul[li][o], (float) (sr * 0.45));
        const double dt = f / sr; double& ph = l.ph[o];
        float x;
        if (s.engine == kVA)
        {
            x = oscVA (ph, dt, s.wave, s.shape);
            if ((s.wave & 3) == 2) { double& sp = l.mph[o]; x = x * (1.f - 0.4f * s.shape) + 0.6f * s.shape * (float) std::sin (kTwoPi * sp); sp += dt * 0.5; if (sp >= 1.0) sp -= 1.0; }
        }
        else if (s.engine == kWT) x = oscWT (ph, f, s.wave, s.shape);
        else
        {
            const float ratio = kFmRatio[s.wave & 7]; const float fm = f * ratio;
            float idx = s.shape * 6.f * (0.3f + 0.7f * l.env);
            idx = std::min (idx, std::max (0.f, (float) (sr * 0.2 / std::max (fm, 1.f)) - 1.f));   // bande passante bornée (anti-repliement)
            double& mp = l.mph[o]; const float mod = (float) std::sin (kTwoPi * mp); mp += fm / sr; if (mp >= 1.0) mp -= std::floor (mp);
            x = (float) std::sin (kTwoPi * ph + idx * mod);
        }
        ph += dt; if (ph >= 1.0) ph -= 1.0;
        out[o] = x;
    }
    const float e = l.env;
    float sig = (out[0] + out[1]) * 0.5f, side = (out[1] - out[0]) * 0.5f * std::min (1.f, s.detune / 40.f);
    // filtre SVF TPT
    auto runSvf = [] (Svf& z, float x, float g, float k, int type, float& low, float& band, float& high)
    {
        const float a1 = 1.f / (1.f + g * (g + k)), a2 = g * a1, a3 = g * a2;
        const float v3 = x - z.ic2, v1 = a1 * z.ic1 + a2 * v3, v2 = z.ic2 + a2 * z.ic1 + a3 * v3;
        z.ic1 = 2 * v1 - z.ic1; z.ic2 = 2 * v2 - z.ic2; low = v2; band = v1; high = x - k * v1 - v2; (void) type;
    };
    if (filterTick == 0 || l.g <= 0)
    {
        const float fc = clampf (s.cut * std::exp2 (smTone + lfoCut + smEnv * 5.f * e), 20.f, (float) (sr * 0.45));
        l.g = (float) std::tan (3.14159265 * fc / sr); l.k = 2.f - 1.96f * clampf (s.res + smRes, 0.f, 1.f);
    }
    const float g = l.g, k = l.k;
    float lo, bd, hi, y;
    runSvf (l.f1, sig, g, k, 0, lo, bd, hi);
    switch (curFilter)
    {
        case 0: y = lo; break;
        case 1: { float lo2, bd2, hi2; runSvf (l.f2, lo, g, 1.414f, 0, lo2, bd2, hi2); y = lo2; break; }
        case 2: y = hi; break;
        case 3: y = bd * k; break;
        default: y = lo + hi; break;
    }
    const float amp = e * ((1.f - smVelo) + smVelo * v.vel) * s.level * 0.32f * v.steal;
    // pan à puissance constante + petite ouverture entre les deux oscillateurs
    const float p = clampf (s.pan, -1.f, 1.f), ang = (p + 1.f) * 0.7853982f;
    const float gl = std::cos (ang) * 1.41421f, gr = std::sin (ang) * 1.41421f;
    const float wide = side * 0.6f * amp;
    outR = y * amp * gr - wide;
    return y * amp * gl + wide;
}

void Engine::fxChorus (float& l, float& r)
{
    const int N = (int) chL.size();
    chL[(size_t) chPos] = l; chR[(size_t) chPos] = r;
    auto rd = [&] (const std::vector<float>& b, float delaySamples)
    {
        // position de lecture : arithmétique en double et index replié dans [0, N[ (avant : l'arrondi float pouvait donner i == N,
        // lecture d'une case hors du tampon → valeur au hasard → bruit blanc aléatoire, surtout sur Mac)
        double p = (double) chPos - (double) delaySamples; while (p < 0) p += (double) N;
        int i = (int) p; const float fr = (float) (p - (double) i); if (i >= N) i -= N; const int j = (i + 1) % N;
        return b[(size_t) i] + (b[(size_t) j] - b[(size_t) i]) * fr;
    };
    const float base = (float) (0.012 * sr), dep = (float) (0.0025 * sr);
    const float m1 = (float) std::sin (kTwoPi * chPh), m2 = (float) std::sin (kTwoPi * (chPh * 1.37 + 0.25));
    const float cl = 0.5f * (rd (chL, base + dep * m1) + rd (chR, base * 1.21f + dep * m2));
    const float cr = 0.5f * (rd (chR, base + dep * -m1) + rd (chL, base * 1.21f - dep * m2));
    chPh += 0.6 / sr; if (chPh >= 1.0) chPh -= 1.0;
    chPos = (chPos + 1) % N;
    const float w = clampf (smChorus * smKetchup * 2.f, 0.f, 1.f);
    l = l * (1.f - 0.3f * w) + cl * 0.7f * w;
    r = r * (1.f - 0.3f * w) + cr * 0.7f * w;
}

void Engine::fxDelay (float& l, float& r, float wet)
{
    static const float mult[5] = { 1.f, 0.75f, 0.5f, 1.f / 3.f, 0.25f };
    const int N = (int) dlL.size();
    const float target = clampf ((float) (60.0 / std::max (cur.bpm, 20.0)) * mult[std::clamp (cur.delayDiv, 0, 4)], 0.02f, 2.8f) * (float) sr;
    if (dlTime <= 0) dlTime = target;
    dlTime += (target - dlTime) * (float) (1.0 - std::exp (-1.0 / (0.06 * sr)));   // le temps glisse, jamais de saut
    double p = (double) dlPos - (double) dlTime; while (p < 0) p += (double) N;   // même correction que le chorus (index toujours dans le tampon)
    int i = (int) p; const float fr = (float) (p - (double) i); if (i >= N) i -= N; const int j = (i + 1) % N;
    const float yl = dlL[(size_t) i] + (dlL[(size_t) j] - dlL[(size_t) i]) * fr, yr = dlR[(size_t) i] + (dlR[(size_t) j] - dlR[(size_t) i]) * fr;
    dlLpL += (yl - dlLpL) * 0.35f; dlLpR += (yr - dlLpR) * 0.35f;
    const float fb = clampf (smDelayFb, 0.f, 0.9f);
    dlL[(size_t) dlPos] = l + dlLpR * fb; dlR[(size_t) dlPos] = r + dlLpL * fb;   // croisé : ping-pong
    dlPos = (dlPos + 1) % N;
    l += yl * wet * 0.8f; r += yr * wet * 0.8f;
}

void Engine::fxReverb (float& l, float& r, float wet)
{
    const int P = (int) pre.size();
    const float in = pre[(size_t) prePos] ; pre[(size_t) prePos] = (l + r) * 0.5f; prePos = (prePos + 1) % P;
    if (std::fabs (smRvSize - rvSizeCached) > 1e-4f)
    {
        rvSizeCached = smRvSize; const float rt = 0.6f + smRvSize * 5.4f;
        for (int i = 0; i < kFdn; ++i) fdnG[i] = std::pow (10.f, -3.f * (float) fdnLen[i] / (rt * (float) sr));
    }
    float y[kFdn];
    for (int i = 0; i < kFdn; ++i) y[i] = fdn[i][(size_t) fdnPos[i]];
    // Hadamard 8 points
    float h[kFdn]; for (int i = 0; i < kFdn; ++i) h[i] = y[i];
    for (int len = 1; len < kFdn; len <<= 1)
        for (int i = 0; i < kFdn; i += len << 1)
            for (int j = i; j < i + len; ++j) { const float a = h[j], b = h[j + len]; h[j] = a + b; h[j + len] = a - b; }
    float ol = 0, orr = 0;
    for (int i = 0; i < kFdn; ++i)
    {
        const float g = fdnG[i];
        fdnLp[i] += (h[i] * 0.35355f - fdnLp[i]) * 0.55f;
        fdn[i][(size_t) fdnPos[i]] = fdnLp[i] * g + in * ((i & 1) ? 0.5f : -0.5f);
        fdnPos[i] = (fdnPos[i] + 1) % fdnLen[i];
        if (i & 1) orr += y[i]; else ol += y[i];
    }
    l += ol * 0.3f * wet; r += orr * 0.3f * wet;
}

void Engine::process (float* L, float* R, int n, double ppqAtStart, bool playing)
{
    const Params& np = next;
    if (playing && ppqAtStart >= 0 && std::fabs (ppqAtStart - beat) > 0.02) beat = ppqAtStart;
    const float a = 1.f - aSm, aFast = (float) (1.0 - std::exp (-1.0 / (0.002 * sr)));
    const float rampOn = (float) (1.0 / (0.015 * sr)), rampSw = (float) (1.0 / (0.010 * sr));
    const float duckRel = (float) std::exp (-1.0 / (0.12 * sr));
    // bruits des garnitures (vinyle, souffle) : ils suivent les notes jouées et s'éteignent ~1 s après le relâchement
    // (avant : constante de 1,5 s → grésillement audible ~10 s après la dernière note)
    const float actAtk = (float) (1.0 - std::exp (-1.0 / (0.02 * sr))), actRel = (float) std::exp (-1.0 / (0.25 * sr));
    const float glideC = np.glide > 0.001f ? (float) std::exp (-1.0 / (np.glide * sr)) : 0.f;
    const float pitchDrop = (float) std::exp (-1.0 / (0.03 * sr));
    static const float lfoBeats[7] = { 4.f, 2.f, 1.f, 0.5f, 0.25f, 2.f / 3.f, 1.f / 3.f };

    const double beatInc = np.bpm / 60.0 / sr;
    for (int i = 0; i < n; ++i)
    {
        if (idle)
        {   // repos : l'horloge avance (synchro DAW), rien d'autre ne tourne
            beat += beatInc;
            if (! np.lfoSync) { lfoPhase += np.lfoRate / sr; if (lfoPhase >= 1.0) lfoPhase -= 1.0; }
            L[i] = 0; R[i] = 0; meterAcc *= 0.9997f;
            continue;
        }
        // --- commutations discrètes : fondu de sortie, changement, fondu d'entrée
        const bool recipeDiff = np.bun != curBun || np.meat != curMeat || np.filterType != curFilter || np.stutter != curStutter;
        if (recipeDiff || recipeSwitch)
        {
            recipeSwitch = true; recipeGain -= rampSw;
            if (recipeGain <= 0) { recipeGain = 0; curBun = np.bun; curMeat = np.meat; curFilter = np.filterType; curStutter = np.stutter; recipeSwitch = false; }
        }
        else if (recipeGain < 1) recipeGain = std::min (1.f, recipeGain + rampSw);
        cur = np; cur.bun = curBun; cur.meat = curMeat; cur.filterType = curFilter; cur.stutter = curStutter;

        // --- lissage des paramètres continus
        smTone += (np.tone - smTone) * a; smRes += (np.res - smRes) * a; smEnv += (np.envAmt - smEnv) * a; smBite += (np.bite - smBite) * a;
        smJuice += (np.juice - smJuice) * a; smMix += (np.mix - smMix) * a; smMaster += (dbToGain (np.mayo + np.level - 2.f) - smMaster) * a;
        smKetchup += (np.ketchup - smKetchup) * a; smChorus += (np.chorus - smChorus) * a; smReverb += (np.reverb - smReverb) * a; smRvSize += (np.reverbSize - smRvSize) * a;
        smDelay += ((np.tomato ? np.delay : 0.f) - smDelay) * a; smDelayFb += (np.delayFb - smDelayFb) * a; smWidth += ((np.salad ? np.width : 1.f) - smWidth) * a;
        smVinyl += ((np.friedOnion ? np.vinyl : 0.f) - smVinyl) * a; smHiss += ((np.rawOnion ? np.hiss : 0.f) - smHiss) * a; smSc += (np.scAmount - smSc) * a; smVelo += (np.velo - smVelo) * a;
        bend += (bendTarget - bend) * a; wheel += (wheelTarget - wheel) * a;

        for (int l = 0; l < kLayers; ++l)
        {
            const auto& lp = np.layer[l]; auto& s = ls[(size_t) l];
            s.cut = std::exp (std::log (s.cut) + (std::log (std::max (lp.cutoff, 20.f)) - std::log (s.cut)) * a);
            s.res += (lp.res - s.res) * a; s.level += (lp.level - s.level) * a; s.pan += (lp.pan - s.pan) * a;
            s.tune += (lp.tune - s.tune) * a; s.detune += (lp.detune - s.detune) * a; s.shape += (lp.shape - s.shape) * a;
            if (lp.engine != s.engine || lp.wave != s.wave || s.switching)
            {
                s.switching = true; s.sw -= rampSw;
                if (s.sw <= 0) { s.sw = 0; s.engine = lp.engine; s.wave = lp.wave; s.switching = false; }
            }
            else if (s.sw < 1) s.sw = std::min (1.f, s.sw + rampSw);
            const bool act = lp.on && (curBun == 0 || l < 2);
            s.onGain = act ? std::min (1.f, s.onGain + rampOn) : std::max (0.f, s.onGain - rampOn);
        }

        // --- horloge, LFO
        beat += beatInc;
        if (np.lfoSync) { const double q = beat / lfoBeats[std::clamp (np.lfoDiv, 0, 6)]; lfoPhase = q - std::floor (q); }   // toujours dans [0, 1[, même au décompte
        else { lfoPhase += np.lfoRate / sr; if (lfoPhase >= 1.0) lfoPhase -= 1.0; }
        const float lfo = (float) std::sin (kTwoPi * lfoPhase), depth = clampf (smJuice + wheel, 0.f, 1.f);
        float* dg = lfoDestGain;
        for (int d = 0; d < 4; ++d) dg[d] += ((np.lfoDest == d ? 1.f : 0.f) - dg[d]) * a;
        const float lfoPitch = lfo * depth * 0.6f * dg[0], lfoCut = lfo * depth * 2.5f * dg[1];
        const float trem = 1.f - depth * 0.45f * (0.5f + 0.5f * lfo) * dg[2], lfoPan = lfo * depth * dg[3];

        for (int l = 0; l < kLayers; ++l)
        {
            const auto& s = ls[(size_t) l];
            pitchMul[l] = std::exp2 ((s.tune + bend * np.bendRange + lfoPitch) / 12.f);
            detMul[l][0] = std::exp2 (-0.5f * s.detune / 1200.f); detMul[l][1] = 1.f / detMul[l][0];
        }
        filterTick = (filterTick + 1) & 3;
        // --- voix → bus par couche
        float busL[kLayers] {}, busR[kLayers] {}; int playingNotes = 0; bool anyVoice = false;
        for (auto& v : voices)
        {
            if (! v.active) continue;
            if (v.stealing) { v.steal -= (float) (1.0 / (0.004 * sr)); if (v.steal <= 0) { v.steal = 0; const int pn = v.pendNote; const float pv = v.pendVel; v.stealing = false;
                              if (pn >= 0) { v.active = false; startVoice (v, pn, pv, true); } else { v.active = false; continue; } } }
            v.freq = glideC > 0 ? v.freqTarget + (v.freq - v.freqTarget) * glideC : v.freqTarget;
            v.pitchEnv *= pitchDrop;
            bool alive = false;
            for (int l = 0; l < kLayers; ++l)
            {
                auto& s = ls[(size_t) l]; float rr; const float ll = renderLayer (v, l, np.layer[l], s, lfoPitch, lfoCut, rr);
                busL[l] += ll; busR[l] += rr; alive |= ! v.lv[(size_t) l].done;
            }
            if (! alive) { v.active = false; continue; }
            anyVoice = true;
            if (v.held || v.sustained) ++playingNotes;
        }

        // --- recette : mélange A/B, sidechain, stutter
        const bool brioche = curBun == 1;
        const float m = clampf (smMix, 0.f, 1.f);
        const float gA = m <= 0.5f ? 1.f : std::cos ((m - 0.5f) * 3.14159265f), gB = m >= 0.5f ? 1.f : std::cos ((0.5f - m) * 3.14159265f);
        const bool scOn = brioche || curMeat == 2;
        if (duckTarget > 0.5f) { duck += (1.f - duck) * aFast; if (duck > 0.98f) duckTarget = 0; } else duck *= duckRel;
        const float duckGain = scOn ? 1.f - clampf (smSc, 0.f, 1.f) * duck : 1.f;
        // stutter : une couche à la fois, tranches synchronisées, fondus de 4 ms normalisés
        int list[kLayers], cnt = 0; for (int l = 0; l < kLayers; ++l) if (ls[(size_t) l].onGain > 0.5f && np.layer[l].level > 0.001f) list[cnt++] = l;
        float stT[kLayers] = { 1, 1, 1, 1 };
        int owner = -1;
        if (curMeat == 1 && cnt > 1)
        {
            const double rate = (double) (2 << std::clamp (curStutter, 0, 2));
            const double pos = beat * rate; const long long k = (long long) std::floor (pos); const float u = (float) (pos - (double) k);
            const float xf = clampf ((float) (0.006 * np.bpm / 60.0 * rate), 0.01f, 0.5f);
            for (int l = 0; l < kLayers; ++l) stT[l] = 0;
            const int ki = (int) (((k % cnt) + cnt) % cnt);   // modulo positif : pendant le décompte de Logic la position est négative
            const int o = list[ki], nx = list[(ki + 1) % cnt]; owner = o;
            if (u > 1.f - xf) { const float t = (u - (1.f - xf)) / xf; stT[o] += std::pow (std::max (0.f, std::cos (t * 1.5707963f)), 1.47f); stT[nx] += std::pow (std::max (0.f, std::sin (t * 1.5707963f)), 1.47f); } else stT[o] = 1.f;
        }
        float sumL = 0, sumR = 0;
        for (int l = 0; l < kLayers; ++l)
        {
            const auto& s = ls[(size_t) l];
            stGain[(size_t) l] += (stT[l] - stGain[(size_t) l]) * aFast;
            const bool groupA = brioche ? l == 0 : l < 2;
            auto ss = [] (float x) { return x * x * (3.f - 2.f * x); };
            const float g = ss (s.onGain) * ss (s.sw) * (groupA ? gA : gB) * stGain[(size_t) l] * (groupA ? 1.f : duckGain);
            const float pg = lfoPan * dg[3];
            const float bl = busL[l] * g * (1.f - std::max (0.f, pg)), br = busR[l] * g * (1.f + std::min (0.f, pg));
            sumL += bl; sumR += br;
            const float lvl = std::fabs (bl) + std::fabs (br); auto& ml = meter.layerLevel[(size_t) l];
            ml.store (std::max (lvl, ml.load (std::memory_order_relaxed) * 0.9995f), std::memory_order_relaxed);
        }
        { const float rg = recipeGain * recipeGain * (3.f - 2.f * recipeGain); sumL *= rg * trem; sumR *= rg * trem; }

        // --- Bite : saturation douce anti-repliement (ADAA), compensée en niveau
        {
            const float g = 1.f + smBite * 9.f, comp = (1.f + smBite * 1.5f) / g, w = clampf (smBite * 4.f, 0.f, 1.f);
            auto sat = [&] (float x, float& x1)
            {   // ADAA 1er ordre calculé en double : sans ça, la soustraction de deux log-cosh voisins en float produit un souffle granuleux
                const double xs = (double) x * g, d = xs - (double) x1;
                const double y = std::fabs (d) > 1e-6 ? (logCosh (xs) - logCosh ((double) x1)) / d : std::tanh (0.5 * (xs + (double) x1));
                x1 = (float) xs; return (float) y * comp;
            };
            const float yl = sat (sumL, dXl), yr = sat (sumR, dXr);
            sumL += (yl - sumL) * w; sumR += (yr - sumR) * w;
        }

        // --- effets : fromage/chorus, tomate/delay, réverbe, salade/largeur, oignons
        const float ks = smKetchup * 2.f;
        fxChorus (sumL, sumR);
        fxDelay (sumL, sumR, clampf (smDelay * ks, 0.f, 1.f));
        fxReverb (sumL, sumR, clampf (smReverb * ks, 0.f, 1.2f));
        {
            const float M = (sumL + sumR) * 0.5f, S = (sumL - sumR) * 0.5f;
            sideLp += (S - sideLp) * (float) (1.0 - std::exp (-kTwoPi * 150.0 / sr));
            const float S2 = sideLp + (S - sideLp) * clampf (smWidth, 0.f, 2.f);
            sumL = M + S2; sumR = M - S2;
        }
        activity = playingNotes > 0 ? activity + (1.f - activity) * actAtk : (activity > 1e-4f ? activity * actRel : 0.f);
        if (smVinyl > 1e-4f || smHiss > 1e-4f)
        {
            const float vc = (float) (1.0 - std::exp (-kTwoPi * (18000.0 - 11000.0 * smVinyl) / sr));
            vinylLp[0] += (sumL - vinylLp[0]) * vc; vinylLp[1] += (sumR - vinylLp[1]) * vc;
            sumL += (vinylLp[0] - sumL) * smVinyl * 0.7f; sumR += (vinylLp[1] - sumR) * smVinyl * 0.7f;
            if ((xorshift (rng) & 0xFFFFF) < (uint32_t) ((2.0 + 10.0 * smVinyl) / sr * 1048576.0)) crackle = noise (rng);
            crackle *= 0.55f; crackleLp += (crackle - crackleLp) * 0.5f;
            const float w = noise (rng);
            pink[0] = 0.99765f * pink[0] + w * 0.0990460f; pink[1] = 0.96300f * pink[1] + w * 0.2965164f; pink[2] = 0.57000f * pink[2] + w * 1.0526913f;
            const float pk = (pink[0] + pink[1] + pink[2] + w * 0.1848f) * 0.18f;
            const float nz = (crackleLp * smVinyl * 0.05f + pk * smHiss * 0.006f) * activity;
            sumL += nz; sumR += nz * 0.97f + crackleLp * smVinyl * 0.01f * activity;
        }

        // --- master (Mayo), anti-DC, protection douce au-delà de −1 dBFS (plafond −0,3 dBFS)
        float ol = sumL * smMaster, orr = sumR * smMaster;
        dcYl = ol - dcXl + 0.9995f * dcYl; dcXl = ol; dcYr = orr - dcXr + 0.9995f * dcYr; dcXr = orr; ol = dcYl; orr = dcYr;
        auto protect = [] (float x)
        {
            constexpr float th = 0.891f, ceil = 0.966f;
            const float ax = std::fabs (x); if (ax <= th) return x;
            const float y = th + (ceil - th) * std::tanh ((ax - th) / (ceil - th));
            return x < 0 ? -y : y;
        };
        ol = protect (ol); orr = protect (orr);
        if (! std::isfinite (ol) || ! std::isfinite (orr)) { ol = orr = 0; reset(); }
        L[i] = ol; R[i] = orr;
        if (! anyVoice && std::fabs (ol) < 1e-5f && std::fabs (orr) < 1e-5f)   // sous −100 dBFS : inaudible
        {
            if (++quietCount > (int) (3.0 * sr)) { idle = true; quietCount = 0; clearFx(); dcXl = dcXr = dcYl = dcYr = 0; }
        }
        else quietCount = 0;

        meterAcc = std::max (meterAcc * 0.9997f, std::max (std::fabs (ol), std::fabs (orr)));
        if (++scopeDiv >= 4) { scopeDiv = 0; meter.scope[(size_t) scopePos].store ((ol + orr) * 0.5f, std::memory_order_relaxed); scopePos = (scopePos + 1) & 127; }
        meter.notes.store (playingNotes, std::memory_order_relaxed);
        meter.stutterOwner.store (owner, std::memory_order_relaxed);
        meter.duck.store (scOn ? duck * smSc : 0.f, std::memory_order_relaxed);
        meter.lfo.store (lfo * depth, std::memory_order_relaxed);
    }
    meter.level.store (meterAcc, std::memory_order_relaxed);
    meter.idle.store (idle, std::memory_order_relaxed);
    if (idle) meter.notes.store (0, std::memory_order_relaxed);
}
} // namespace bt
