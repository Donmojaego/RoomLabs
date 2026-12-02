#pragma once
// =============================================================================
// EQ7 — moteur d'égalisation (C++ pur, testé hors JUCE). Room Labs Audio.
// Low Cut (6 à 48 dB/oct, Butterworth) -> jusqu'à 24 bandes paramétriques -> High Cut.
// Types : Bell, Low Shelf, High Shelf, Notch, Band Pass, Tilt. Placement par bande : Stéréo, Mid, Side, Gauche, Droite.
// EQ dynamique par bande (détection filtrée sur la bande, seuil, plage, attaque, relâchement).
// Latence nulle (mode Zero Latency). Coefficients recalculés tous les 16 échantillons depuis des valeurs lissées.
// Écoute solo d'une bande, gain automatique optionnel, bypass sans clic. Aucune allocation dans process.
// =============================================================================
#include <array>
#include <atomic>
#include <cstdint>
#include <vector>

namespace eq7
{
constexpr int kMaxBands = 24;
enum Type { Bell, LowShelf, HighShelf, Notch, BandPass, Tilt };
enum Place { Stereo, Mid, Side, Left, Right };

struct Band
{
    bool use = false, on = true, dyn = false, solo = false;
    int type = Bell, place = Stereo;
    float freq = 1000, gain = 0, q = 1;
    float range = -6, thr = -24, attMs = 10, relMs = 120;
};
struct Cut { bool on = false; float freq = 30; int slope = 24; };   // 6, 12, 18, 24, 36, 48
struct Params
{
    std::array<Band, kMaxBands> b {};
    Cut lc { false, 30, 24 }, hc { false, 18000, 24 };
    float outDb = 0; bool autoGain = false, bypass = false;
};

// analyseur : l'interface lit les derniers échantillons (mono) avant / après
struct Scope
{
    static constexpr int N = 8192;
    std::array<float, N> pre {}, post {};
    std::atomic<int> w { 0 };
};
struct Meter { std::atomic<float> peakL { 0 }, peakR { 0 }, autoDb { 0 }; std::array<std::atomic<float>, kMaxBands> dynDb {}; };

struct Biquad
{
    double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0;
    double z1[2] {}, z2[2] {};
    inline float run (int c, float x)
    {
        const double y = b0 * x + z1[c]; z1[c] = b1 * x - a1 * y + z2[c]; z2[c] = b2 * x - a2 * y; return (float) y;
    }
    void reset() { z1[0] = z1[1] = z2[0] = z2[1] = 0; }
    void setIdentity() { b0 = 1; b1 = b2 = a1 = a2 = 0; }
};

// coefficients (partagés avec les tests et, en miroir, avec l'interface)
void design (Biquad& f, int type, double fs, double freq, double gainDb, double q, int part);   // part : 0/1 (Tilt = 2 étages)
void designCut (std::array<Biquad, 4>& st, int& nst, bool high, double fs, double freq, int slope);
double magnitudeDb (const Params& p, double fs, double hz);                                        // réponse théorique (statique)

class Engine
{
public:
    void prepare (double sampleRate);
    void reset();
    void setParams (const Params& p) { prm = p; }
    void process (float* l, float* r, int n);
    Scope scope; Meter meter;
private:
    struct BandState
    {
        Biquad f[2]; Biquad det;            // Tilt utilise f[1]
        float sFreq = 1000, sGain = 0, sQ = 1, env = 0, dynDb = 0, mix = 0;
        int type = -1;
    };
    void updateCoeffs();
    Params prm; double fs = 48000;
    std::array<BandState, kMaxBands> st;
    std::array<Biquad, 4> lc, hc; int nlc = 0, nhc = 0; float lcMix = 0, hcMix = 0;
    float lcF = 30, hcF = 18000; int lcSlope = 0, hcSlope = 0;
    Biquad soloF; bool soloWas = false; float soloMix = 0;
    float bypassMix = 0, outG = 1, autoG = 1; double inMs = 0, outMs = 0;
    int ctr = 0;
};
} // namespace eq7
