#pragma once
// =============================================================================
// 7 Rack — modules « légers » (02/01/2027) : peu de CPU, aucune allocation pendant le traitement.
// Chaque module reçoit 3 macros a, b, c (0..1) et rend le signal COMPLET (direct compris) ;
// le MIX de l'emplacement fait ensuite le dosage avec le direct.
//   Compresseur  : inspiré du L7 (détection crête/RMS, genou doux, gain de rattrapage auto)
//   De-esser     : inspiré de SIFLOR (bande sibilante détectée, réduction de la seule bande)
//   Delay, Chorus, Flanger, Phaser, Distorsion, Expander, Gate
// L'Autotune utilise directement le moteur de Tune 7 (tune-7/Engine.h).
// =============================================================================
#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

namespace rl::fx
{
constexpr float kPi = 3.14159265358979f;
inline float dbToLin (float d) { return std::pow (10.f, d / 20.f); }
inline float linToDb (float g) { return 20.f * std::log10 (std::max (g, 1e-9f)); }
inline float coefMs (float ms, double sr) { return 1.f - std::exp (-1.f / (std::max (0.05f, ms) * 0.001f * (float) sr)); }

// filtre d'état (TPT) : passe-bas / passe-bande / passe-haut
struct Svf
{
    float g = 0, k = 1.4f, s1 = 0, s2 = 0;
    void set (float hz, float q, double sr) { g = std::tan (kPi * std::clamp (hz, 10.f, 0.45f * (float) sr) / (float) sr); k = 1.f / std::max (0.1f, q); }
    void reset() { s1 = s2 = 0; }
    void tick (float x, float& lp, float& bp, float& hp)
    {
        hp = (x - (g + k) * s1 - s2) / (1 + g * (g + k));
        bp = g * hp + s1; s1 = g * hp + bp;
        lp = g * bp + s2; s2 = g * bp + lp;
    }
};

// ligne de retard stéréo avec lecture interpolée
struct Delay
{
    std::vector<float> buf[2]; int size = 1, w = 0;
    void prepare (int n) { size = std::max (4, n); for (auto& b : buf) b.assign ((size_t) size, 0.f); w = 0; }
    void reset() { for (auto& b : buf) std::fill (b.begin(), b.end(), 0.f); w = 0; }
    void push (float l, float r) { buf[0][(size_t) w] = l; buf[1][(size_t) w] = r; w = (w + 1) % size; }
    float read (int c, float d) const
    {
        d = std::clamp (d, 1.f, (float) size - 3.f);
        float pos = (float) w - d; if (pos < 0) pos += (float) size;
        const int i = (int) pos; const float f = pos - (float) i;
        const auto& b = buf[c]; return b[(size_t) i] + f * (b[(size_t) ((i + 1) % size)] - b[(size_t) i]);
    }
};

// ---------------------------------------------------------------------------------------------
class Compressor   // a = seuil (−40..0 dB), b = ratio (1,5..10), c = vitesse (lente → rapide)
{
public:
    void prepare (double s) { sr = s; reset(); }
    void reset() { env = 0; gr = 1; }
    float reduction() const { return gr; }
    void process (float** io, int n, float a, float b, float c)
    {
        const float thr = -40.f + 40.f * a, ratio = 1.5f + 8.5f * b * b, knee = 6.f;
        const float att = coefMs (30.f - 29.f * c, sr), rel = coefMs (400.f - 340.f * c, sr);
        const float makeup = dbToLin (-(thr * (1 - 1 / ratio)) * 0.25f);   // rattrape un quart de la réduction au seuil (prudent)
        for (int i = 0; i < n; ++i)
        {
            const float x = std::max (std::fabs (io[0][i]), std::fabs (io[1][i]));
            env += (x > env ? att : rel) * (x - env);
            const float lv = linToDb (env), over = lv - thr;
            float red = 0;
            if (over > knee * .5f) red = over * (1 - 1 / ratio);
            else if (over > -knee * .5f) { const float t = over + knee * .5f; red = (1 - 1 / ratio) * t * t / (2 * knee); }
            gr = dbToLin (-red);
            const float g = gr * makeup; io[0][i] *= g; io[1][i] *= g;
        }
    }
private:
    double sr = 48000; float env = 0, gr = 1;
};

class DeEsser   // a = fréquence (3..11 kHz), b = seuil, c = réduction max (0..14 dB)
{
public:
    void prepare (double s) { sr = s; reset(); }
    void reset() { for (auto& f : det) f.reset(); for (auto& f : split) f.reset(); env = 0; gr = 1; }
    void process (float** io, int n, float a, float b, float c)
    {
        const float hz = 3000.f * std::pow (11000.f / 3000.f, a);
        for (auto& f : det) f.set (hz, 1.6f, sr);
        for (auto& f : split) f.set (hz * 0.75f, 0.7f, sr);
        const float thr = dbToLin (-50.f + 45.f * (1 - b)), maxRed = dbToLin (-14.f * c);
        const float att = coefMs (1.f, sr), rel = coefMs (60.f, sr);
        for (int i = 0; i < n; ++i)
        {
            float lp, bp, hp, s = 0;
            for (int ch = 0; ch < 2; ++ch) { det[ch].tick (io[ch][i], lp, bp, hp); s = std::max (s, std::fabs (bp)); }
            env += (s > env ? att : rel) * (s - env);
            const float tg = env > thr ? std::max (maxRed, thr / env) : 1.f;
            gr += 0.02f * (tg - gr);
            for (int ch = 0; ch < 2; ++ch)
            {
                split[ch].tick (io[ch][i], lp, bp, hp);
                io[ch][i] = io[ch][i] - hp * (1 - gr);          // seule la bande aiguë descend
            }
        }
    }
private:
    double sr = 48000; Svf det[2], split[2]; float env = 0, gr = 1;
};

class EchoDelay   // a = division (1/16 → 1/2, synchronisée au tempo), b = réinjection, c = couleur (sombre → clair)
{
public:
    void prepare (double s) { sr = s; dl.prepare ((int) (2.5 * sr)); reset(); }
    void reset() { dl.reset(); lpL = lpR = 0; tS = -1; }
    static float division (float a) { static const float D[6] = { .25f, .5f, .75f, 1.f, 1.5f, 2.f }; return D[std::clamp ((int) std::lround (a * 5), 0, 5)]; }
    void process (float** io, int n, float a, float b, float c, double bpm)
    {
        const float t = (float) std::min (2.4 * sr, division (a) * 60.0 / std::max (40.0, bpm) * sr);
        if (tS < 0) tS = t;
        const float fb = 0.85f * b, lp = 0.08f + 0.9f * c * c;
        for (int i = 0; i < n; ++i)
        {
            tS += 0.0005f * (t - tS);
            const float eL = dl.read (0, tS), eR = dl.read (1, tS * 1.012f);
            lpL += lp * (eL - lpL); lpR += lp * (eR - lpR);
            dl.push (io[0][i] + std::tanh (lpR * fb), io[1][i] + std::tanh (lpL * fb));   // ping-pong léger
            io[0][i] += 0.7f * lpL; io[1][i] += 0.7f * lpR;
        }
    }
private:
    double sr = 48000; Delay dl; float lpL = 0, lpR = 0, tS = -1;
};

class Modulation   // Chorus / Flanger : a = vitesse, b = profondeur, c = largeur (chorus) ou réinjection (flanger)
{
public:
    void prepare (double s, bool isFlanger) { sr = s; flanger = isFlanger; dl.prepare ((int) (0.05 * sr)); reset(); }
    void reset() { dl.reset(); ph = 0; fbL = fbR = 0; }
    void process (float** io, int n, float a, float b, float c)
    {
        const float rate = flanger ? 0.05f + 2.f * a * a : 0.1f + 3.f * a * a;
        const float base = (float) sr * (flanger ? 0.0012f : 0.012f), depth = (float) sr * (flanger ? 0.0035f : 0.006f) * b;
        const float spread = flanger ? 0.25f : 0.25f + 0.25f * c, fb = flanger ? 0.9f * c : 0.f;
        const float inc = rate / (float) sr;
        for (int i = 0; i < n; ++i)
        {
            ph += inc; if (ph >= 1) ph -= 1;
            const float mL = 0.5f + 0.5f * std::sin (2 * kPi * ph), mR = 0.5f + 0.5f * std::sin (2 * kPi * (ph + spread));
            const float wL = dl.read (0, base + depth * mL), wR = dl.read (1, base + depth * mR);
            dl.push (io[0][i] + fbL * fb, io[1][i] + fbR * fb); fbL = wL; fbR = wR;
            const float gn = 0.6f * (1 - 0.3f * fb); io[0][i] = gn * (io[0][i] + wL); io[1][i] = gn * (io[1][i] + wR);
        }
    }
private:
    double sr = 48000; bool flanger = false; Delay dl; float ph = 0, fbL = 0, fbR = 0;
};

class Phaser   // a = vitesse, b = profondeur, c = réinjection ; 6 étages passe-tout
{
public:
    void prepare (double s) { sr = s; reset(); }
    void reset() { for (auto& c : z) c.fill (0); ph = 0; fb[0] = fb[1] = 0; }
    void process (float** io, int n, float a, float b, float c)
    {
        const float inc = (0.05f + 2.5f * a * a) / (float) sr, k = 0.85f * c;
        for (int i = 0; i < n; ++i)
        {
            ph += inc; if (ph >= 1) ph -= 1;
            for (int ch = 0; ch < 2; ++ch)
            {
                const float m = 0.5f + 0.5f * std::sin (2 * kPi * (ph + 0.25f * ch));
                const float hz = 200.f * std::pow (20.f, m * (0.3f + 0.7f * b));
                const float t = std::tan (kPi * std::min (hz, 0.45f * (float) sr) / (float) sr), g = (t - 1) / (t + 1);
                float y = io[ch][i] + fb[ch] * k;
                for (int s = 0; s < 6; ++s) { const float o = g * y + z[ch][(size_t) s]; z[ch][(size_t) s] = y - g * o; y = o; }
                fb[ch] = y; io[ch][i] = 0.6f * (1 - 0.3f * c) * (io[ch][i] + y);
            }
        }
    }
private:
    double sr = 48000; std::array<std::array<float, 6>, 2> z {}; float ph = 0, fb[2] {};
};

class Distortion   // a = drive, b = tonalité, c = caractère (doux → dur) ; volume compensé
{
public:
    void prepare (double s) { sr = s; reset(); }
    void reset() { for (auto& f : tone) f.reset(); dc[0] = dc[1] = 0; px[0] = px[1] = 0; }
    void process (float** io, int n, float a, float b, float c)
    {
        const float drive = dbToLin (36.f * a), comp = 1.f / std::sqrt (drive);
        for (auto& f : tone) f.set (800.f * std::pow (12.f, b), 0.7f, sr);
        for (int i = 0; i < n; ++i)
            for (int ch = 0; ch < 2; ++ch)
            {
                const float x = io[ch][i] * drive;
                const float hx = 0.5f * (x + px[ch]); px[ch] = x;                 // demi-échantillon : adoucit le repliement
                const float soft = std::tanh (hx), hard = std::clamp (hx, -1.f, 1.f) * 0.9f + 0.1f * std::tanh (3 * hx);
                float y = soft + c * (hard - soft);
                float lp, bp, hp; tone[ch].tick (y, lp, bp, hp); y = lp;
                dc[ch] += 0.0005f * (y - dc[ch]);
                io[ch][i] = (y - dc[ch]) * comp;
            }
    }
private:
    double sr = 48000; Svf tone[2]; float dc[2] {}, px[2] {};
};

class Dynamics   // Expander (gate=false) ou Gate (gate=true) : a = seuil, b = ratio / profondeur, c = relâchement
{
public:
    void prepare (double s, bool isGate) { sr = s; gate = isGate; reset(); }
    void reset() { env = 0; g = 1; hold = 0; }
    void process (float** io, int n, float a, float b, float c)
    {
        const float thr = -70.f + 60.f * a, att = coefMs (0.5f, sr), rel = coefMs (20.f + 480.f * c, sr), envRel = coefMs (30.f, sr);
        const float floorG = dbToLin (-80.f * b), ratio = 1.f + 5.f * b;
        const int holdN = (int) (0.02 * sr);
        for (int i = 0; i < n; ++i)
        {
            const float x = std::max (std::fabs (io[0][i]), std::fabs (io[1][i]));
            env += (x > env ? att * 4 : envRel) * (x - env);
            const float lv = linToDb (env);
            float tg;
            if (gate) { if (lv > thr) { tg = 1; hold = holdN; } else if (hold > 0) { tg = 1; --hold; } else tg = floorG; }
            else tg = lv >= thr ? 1.f : std::max (dbToLin (-60.f), dbToLin ((lv - thr) * (ratio - 1)));
            g += (tg > g ? att : rel) * (tg - g);
            io[0][i] *= g; io[1][i] *= g;
        }
    }
private:
    double sr = 48000; bool gate = false; float env = 0, g = 1; int hold = 0;
};
} // namespace rl::fx
