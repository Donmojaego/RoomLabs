#pragma once
// =============================================================================
// Bruce Lay — delay multi-tap de Room Labs Audio (C++ pur, testé hors JUCE).
//  - 8 répétitions (« carreaux ») lues dans une seule mémoire par canal : répétition n à n × TIME (+ PRE-DELAY)
//  - niveau propre à chaque carreau × FEEDBACK^(n-1) ; au-delà du 8e carreau, la queue continue par réinjection
//  - chaque carreau peut passer (ou non) dans la chaîne d'effets : EQ, PITCH, REVERB, STUTTER (bypass par effet)
//  - modes : STEREO, PING-PONG, MONO, MONO → STEREO ; L/R LINK (actif par défaut) ou réglages gauche/droite séparés
//  - changements de TIME / PRE-DELAY : fondu entre deux lectures fixes (pas de glissement de hauteur ni de clic)
//  - aucune allocation ni verrou dans process() ; mémoire réservée dans prepare()
// =============================================================================
#include <array>
#include <atomic>
#include <cstdint>
#include <vector>

namespace bl
{
constexpr int kTaps = 8;
enum Mode { Stereo = 0, PingPong = 1, Mono = 2, MonoToStereo = 3 };

struct Params
{
    float timeMs = 375.f, timeRMs = 375.f;      // temps libre (ms) gauche / droite (droite utilisé si link = false)
    bool sync = true; int div = 7, divR = 7;    // divisions (index dans kDivs)
    double bpm = 120.0;
    float feedback = 0.45f, feedbackR = 0.45f;  // 0..0.95
    float predelayMs = 0.f;                     // 0..500
    float mix = 0.35f;                          // 0..1
    float outputDb = 0.f;                       // -24..+6
    int mode = Stereo; bool link = true;
    int tapsOn = 5;                             // nombre de carreaux actifs (1..8)
    std::array<float, kTaps> tapLevel { 1, 1, 1, 1, 1, 1, 1, 1 };
    std::array<bool, kTaps> tapFx { true, true, true, true, true, true, true, true };
    bool eqOn = false;  float eqLowHz = 150.f, eqHighHz = 6000.f;
    bool pitchOn = false; float pitchSemi = 12.f;
    bool verbOn = false; float verbAmt = 0.35f;
    bool stutOn = false; int stutDiv = 4;       // index dans kDivs
    bool bypass = false;
};

// divisions musicales (en noires) : 1/64 … 2 mesures, pointées (D) et triolets (T)
struct Div { const char* name; double beats; };
extern const Div kDivs[];
extern const int kNumDivs;

struct Meter
{
    std::array<std::atomic<float>, kTaps> tap {};   // énergie de chaque répétition (crête depuis la dernière lecture)
    std::atomic<float> in { 0 }, wet { 0 }, out { 0 }, outPk { 0 };
    std::atomic<float> periodMs { 375 };            // temps réel entre deux répétitions (pour l'animation)
};

class Engine
{
public:
    void prepare (double sampleRate, int maxBlock);
    void reset();
    void setParams (const Params& p) { prm = p; }
    // in/out : canaux séparés ; numIn / numOut = 1 ou 2 (l'hôte décide : mono, mono → stéréo, stéréo)
    void process (const float* const* in, int numIn, float* const* out, int numOut, int n);
    double periodSamples (int ch) const;
    Meter meter;
private:
    struct Biquad { float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
        float run (float x) { const float y = b0 * x + z1; z1 = b1 * x - a1 * y + z2; z2 = b2 * x - a2 * y; return y; } };
    struct Shifter;   // granulaire
    float readTap (int ch, double delay) const;
    Params prm; double sr = 48000;
    std::vector<float> buf[2]; int wpos = 0, bufLen = 0;
    // lecture « par fondu » : période actuelle et nouvelle période (gauche / droite)
    double perCur[2] { 0, 0 }, perNext[2] { 0, 0 }, preCur = 0, preNext = 0; float perX[2] { 1, 1 }, preX = 1;
    double perReq[2] { -1, -1 }, preReq = -1; int perStable[2] { 0, 0 }, preStable = 0;
    float fbS[2] { .45f, .45f }, mixS = .35f, outS = 1, byS = 0;
    std::array<float, kTaps> lvlS {}; float tapsOnS[kTaps] {};
    // effets
    Biquad hp[2], lp[2]; float eqLoS = 150, eqHiS = 6000, eqMix = 0;
    float pitchMix = 0, verbMix = 0, stutMix = 0;
    std::vector<float> pbuf[2]; int pw = 0, plen = 0; double pph = 0;
    std::vector<float> comb[2][4]; int cpos[2][4] {}, clen[2][4] {}; float cz[2][4] {};
    std::vector<float> apb[2][2]; int apos[2][2] {}, alen[2][2] {};
    double stutPh = 0; float stutG = 1;
    float acc[kTaps] {}; float accIn = 0, accWet = 0, accOut = 0, pkOut = 0;
};
} // namespace bl
