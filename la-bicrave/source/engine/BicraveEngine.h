#pragma once
// LA BICRAVE — moteur d'instrument original de Room Labs Audio (sans JUCE, testable seul)
// 5 oscillateurs par voix (saw, sinus, triangle, pulse, onde modulée) + couche pincée + souffle,
// ADSR, filtre résonant, drive léger, arpégiateur synchronisable, master.
// Effets : DÉTAIL (stutter) → SEMI (delay) → PIÈCE (réverbe dont la géométrie vient du carré à 4 coins).
// Aucune allocation, aucun verrou, aucun fichier dans process().
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <vector>

namespace bc
{
constexpr int kVoices = 12, kOsc = 5, kMaxDelay = 262144, kFdn = 8;

struct OscParams { float level = 0, oct = 0, detune = 0, pan = 0, phase = 0; };

struct Params
{
    OscParams osc[kOsc];
    float pluck = 0, breath = 0;                       // couches « corps » : corde pincée, souffle
    float attack = 0.005f, decay = 0.3f, sustain = 0.8f, release = 0.3f;
    float cutoff = 12000, reso = 0.1f, envAmt = 0, drive = 0, tune = 0;
    float level = 0, master = 0;                        // dB : niveau du preset (calibré), master utilisateur
    bool arpOn = false; int arpRate = 3, arpMode = 0, arpOct = 1;   // rate : 1/4, 1/8, 1/8T, 1/16, 1/16T, 1/32
    // DÉTAIL (stutter)
    bool detOn = false, detHold = false; int detMode = 0, detDiv = 3; float detMix = 1;   // mode 0 temporaire, 1 verrouillé
    // SEMI (delay)
    bool semiOn = false, semiSync = true, semiPP = false; int semiDiv = 2; float semiMs = 350, semiFb = 0.35f, semiMix = 0.25f;
    // PIÈCE (reverb) : géométrie lue depuis le carré
    bool pieceOn = false; float pieceMix = 0.25f, size = 0.5f, decaySec = 2.0f, diffusion = 0.6f, damping = 0.4f;
    double bpm = 120;
};

// lecture continue de la géométrie du carré (coins en 0..1, ordre : haut-gauche, haut-droit, bas-droit, bas-gauche)
struct Geometry { float size, decaySec, diffusion, damping; };
Geometry geometryFromCorners (const float x[4], const float y[4]);
bool cornersValid (const float x[4], const float y[4]);   // pas de croisement d'arêtes

struct Meter { std::atomic<float> level { 0 }, env { 0 }; std::atomic<int> notes { 0 }, hits { 0 }; };

class Engine
{
public:
    void prepare (double sampleRate, int maxBlock);
    void reset();
    void setParams (const Params& p) { next = p; }
    void noteOn (int note, float vel);
    void noteOff (int note);
    void allNotesOff();
    void process (float* L, float* R, int n, double ppqAtStart = -1.0, bool playing = false);
    Meter meter;

private:
    struct Voice
    {
        bool active = false, releasing = false; int note = -1; float vel = 0, freq = 0;
        double ph[kOsc] {}; float env = 0, envStage = 0; int stage = 0; float svIc1 = 0, svIc2 = 0, svIc1R = 0, svIc2R = 0, svIc3 = 0, svIc4 = 0, svIc3R = 0, svIc4R = 0;
        float steal = 1, stealTarget = 1; uint32_t age = 0; uint32_t rng = 1;
        std::vector<float> ks; int ksLen = 1, ksPos = 0; float ksLast = 0; float brLp = 0, brBp = 0, modPh = 0;
    };
    void startVoice (int note, float vel);
    void releaseVoice (int note);
    float renderVoice (Voice& v, float& outR);
    void arpTick (int sampleInBlock);
    void stutter (float& l, float& r);
    void delay (float& l, float& r);
    void reverb (float& l, float& r);

    double sr = 48000; Params cur, next;
    std::array<Voice, kVoices> voices; uint32_t ageCounter = 0;
    float cutSm = 12000, masterSm = 1, levelSm = 1, mixD = 0, mixS = 0, mixP = 0, detOnSm = 0, semiOnSm = 0, pieceOnSm = 0;
    // arpégiateur
    int held[32] {}; int nHeld = 0; int arpStep = 0, arpNote = -1; double arpPhase = 0; uint32_t arpRng = 12345;
    // stutter
    std::vector<float> stL, stR; int stLen = 1, stWrite = 0, stRead = 0, stRep = 0; bool stCapturing = false, stActive = false; float stFade = 0;
    std::vector<float> histL, histR; int histPos = 0;
    // delay
    std::vector<float> dlL, dlR; int dlPos = 0; float dlTimeSm = 0;
    // réverbe FDN 8 lignes
    std::vector<float> fdn[kFdn]; int fdnLen[kFdn] {}, fdnPos[kFdn] {}; float fdnLp[kFdn] {};
    std::vector<float> ap[4]; int apLen[4] {}, apPos[4] {};
    float dcXl = 0, dcXr = 0, dcYl = 0, dcYr = 0;
    float sizeSm = 0.5f, decaySm = 2, diffSm = 0.6f, dampSm = 0.4f;
};

// presets d'usine (générés par tools/generate_presets.py)
struct Preset { const char* family; const char* category; const char* name; Params p; };
} // namespace bc
