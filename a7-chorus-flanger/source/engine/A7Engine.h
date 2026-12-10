#pragma once
// A7 CHORUS / FLANGER — moteur original Room Labs Audio / ToonToy (sans JUCE, testable seul)
// Chorus stéréo à 2 taps modulés par canal (délai 11 ms, excursion ≤ 4 ms), flanger (2,1 ms, excursion ≤ 1,75 ms,
// interpolation d'Hermite, feedback borné), mode DUAL en série Chorus → Flanger. Chaque étape a son propre MIX ;
// à Mix 0 ou en bypass le dry passe à gain unitaire. Aucune allocation ni verrou dans process().
#include <atomic>
#include <cmath>
#include <vector>

namespace a7
{
enum Mode { Chorus = 0, Flanger = 1, Dual = 2 };

struct Bank { float rate = 0.5f, depth = 0.5f, feedback = 0.f, mix = 0.5f; bool sync = false; int div = 3; };   // depth/mix 0..1, fb −0,85..0,85
struct Params { Bank ch, fl; int mode = Chorus; bool bypass = false; double bpm = 120; };

// instantané lock-free pour l'animation (écrit par l'audio, lu par l'interface)
struct Snap { std::atomic<float> phase { 0 }, disp { 0 }, depth { 0 }, wet { 0 }, active { 0 }; };

class Stage
{
public:
    void prepare (double sr, double baseMs, double maxExcMs, bool chorus);
    void reset();
    void process (float* L, float* R, int nCh, int n, const Bank& b, float engage, double bpm);
    Snap snap;
    static double rateHz (const Bank& b, double bpm);
private:
    double sr = 48000, baseMs = 11, maxExc = 4; bool isChorus = true;
    std::vector<float> buf[2]; int len = 0, pos = 0;
    double phase = 0;
    float depthSm = 0, fbSm = 0, mixSm = 0, engSm = 0, rateSm = 0.5f, wetEnv = 0, fbState[2] {}, hpIn[2] {}, hpOut[2] {};
    float read (int ch, float delaySamples) const;
};

class Engine
{
public:
    void prepare (double sampleRate, int maxBlock);
    void reset();
    void setParams (const Params& p) { next = p; }
    void process (float* L, float* R, int nCh, int n);
    Stage chorus, flanger;
    std::atomic<float> inLevel { 0 }, outLevel { 0 };
private:
    Params cur, next; double sr = 48000; float bypSm = 0, chEng = 0, flEng = 0;
    std::vector<float> dryL, dryR;
};

struct Preset { const char* bank; const char* name; float rate, depth, fb, mix; };
inline constexpr Preset kPresets[8] = {
    { "Chorus", "Soft Double", 0.35f, 0.18f, 0.04f, 0.20f },
    { "Chorus", "Wide Ensemble", 0.82f, 0.46f, 0.10f, 0.43f },
    { "Chorus", "Deep Swell", 1.65f, 0.85f, 0.26f, 0.73f },
    { "Chorus", "Glass Vibrato", 4.25f, 0.60f, 0.00f, 0.96f },
    { "Flanger", "Soft Sweep", 0.24f, 0.24f, 0.15f, 0.25f },
    { "Flanger", "Jet Sweep", 0.54f, 0.62f, 0.42f, 0.54f },
    { "Flanger", "Reactor", 0.31f, 0.92f, 0.77f, 0.76f },
    { "Flanger", "Hollow Ripple", 2.70f, 0.68f, -0.63f, 0.65f },
};
} // namespace a7
