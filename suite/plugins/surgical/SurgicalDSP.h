#pragma once
// =============================================================================
// 7th Surgical Labs — chaîne de restauration réordonnable à 4 blocs :
// De-click, Denoise (+ hum), EQ, Loudness (cible LUFS + limiteur true peak approché).
// Les blocs De-click / Denoise réutilisent le moteur de Noise Tools (même rendu que le plugin).
// Latence fixe, identique quels que soient l'ordre et les blocs actifs (le DAW compense une fois).
// Permutation : fondu de sortie 10 ms, silence le temps de vider la chaîne (latence), fondu d'entrée — pas de clic. A/B : écoute du direct aligné.
// =============================================================================
#include "../noise_tools/NoiseToolsDSP.h"
#include <array>
#include <atomic>
#include <vector>

namespace rl::sx
{
enum Block { DeClick, Denoise, Eq, Loudness };
struct Params
{
    int order = 0;                          // 0..23 (permutation, ordre lexicographique de {0,1,2,3})
    std::array<bool, 4> on { true, true, true, false };
    float dcSens = 0.5f;                    // De-click
    float dnAmount = 8.f, dnSens = 0.5f; int hum = 0;   // Denoise
    float hpHz = 20.f, lowDb = 0, lowMidDb = 0, highMidDb = 0, highDb = 0;   // EQ
    float targetLufs = -14.f, ceilingDb = -1.f;          // Loudness
    bool compare = false; float outDb = 0.f;
};
struct Meter { std::atomic<float> inDb { -120 }, outDb { -120 }, dnRedDb { 0 }, clicksPerSec { 0 }, lufs { -70 }, loudGainDb { 0 }, limGrDb { 0 }; };

std::array<int, 4> permutation (int index);

class Engine
{
public:
    static constexpr int kLookahead = 64;
    static int latency() { return 2 * rl::nt::Engine::latency() + kLookahead; }
    void prepare (double sampleRate, int maxBlock);
    void reset();
    void setParams (const Params& p) { prm = p; }
    void process (float* const* io, int numCh, int n);
    Meter meter;
private:
    void runBlock (int b, float* const* io, int n);
    void eqDesign();
    struct Bq { double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0; double z[2][2] {}; float run (int c, float x); };
    Params prm, eqFor; bool eqInit = false; double sr = 48000;
    rl::nt::Engine nDc, nDn;
    std::array<Bq, 6> eq; std::array<Bq, 2> kw;
    double msK = 0; float lgS = 1;
    std::vector<float> la[2]; int laPos = 0; std::vector<float> gReq; float limG = 1;
    std::vector<float> dry[2]; int dryPos = 0;
    int curOrder = -1; float orderG = 1, cmpS = 0; int pendingOrder = -1; int flush = 0;
    std::vector<float> tmp[2];
};
} // namespace rl::sx
