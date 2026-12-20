#pragma once
// BURGER TRONIC — moteur de synthèse hybride original de Room Labs Audio (sans JUCE, testable seul).
// 4 couches jouent les mêmes notes MIDI (16 voix) ; chaque couche : 2 oscillateurs VA / Wavetable / FM,
// filtre SVF (LP12, LP24, HP, BP, Notch), ADSR, niveau, pan.
// Recette : pain (Classique 4 couches / Brioche 2 couches + sidechain interne),
//           viande (Steak parallèle / Chicken stutter x2 x4 x8 / Veggie 2 directes + 2 sidechainées).
// Garnitures : tomate = delay, salade = largeur stéréo, oignon frit = grain vinyle, oignon cru = souffle analogique.
// Mayo = master, Ketchup = dosage global des effets. Tout est lissé (aucun saut, aucun clic).
// Aucune allocation, aucun verrou, aucun fichier dans process().
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <vector>

namespace bt
{
constexpr int kLayers = 4, kVoices = 16, kOsc = 2, kTables = 8, kFdn = 8;
enum EngineType { kVA = 0, kWT = 1, kFM = 2 };

struct LayerParams
{
    bool on = true;
    int engine = kVA, wave = 2;              // VA : Sinus, Triangle, Saw, Pulse — WT : 8 tables — FM : 8 rapports
    float shape = 0.5f;                       // VA : pli / sub / largeur d'impulsion — WT : morphing — FM : indice
    float tune = 0, detune = 8;               // demi-tons, cents (écart entre les 2 oscillateurs)
    float cutoff = 12000, res = 0.1f;
    float a = 0.005f, d = 0.3f, s = 0.8f, r = 0.3f;
    float level = 0.7f, pan = 0;
};

struct Params
{
    LayerParams layer[kLayers];
    int bun = 0;          // 0 Classique (4 couches), 1 Brioche (2 couches + sidechain interne)
    int meat = 0;         // 0 Steak, 1 Chicken (stutter), 2 Veggie (sidechain)
    int stutter = 1;      // 0 x2, 1 x4, 2 x8 (tranches par temps)
    float scAmount = 0.6f;
    int filterType = 0;   // 0 LP12, 1 LP24, 2 HP, 3 BP, 4 Notch
    float tone = 0, res = 0, envAmt = 0;            // Tone : décalage du filtre en octaves (−4..+4)
    float bite = 0;                                  // drive 0..1
    float juice = 0, lfoRate = 2; bool lfoSync = false; int lfoDiv = 2, lfoDest = 1;   // dest : 0 vibrato, 1 filtre, 2 volume, 3 pan
    float mix = 0.5f;                                // mélange groupe A (couches 1-2) / groupe B (couches 3-4)
    float mayo = 0, ketchup = 0.5f, level = 0;       // master dB, dosage des effets 0..1 (0,5 = neutre), niveau du preset dB
    float chorus = 0, reverb = 0, reverbSize = 0.6f;
    bool tomato = false; float delay = 0.3f; int delayDiv = 2; float delayFb = 0.35f;   // div : 1/4, 1/8 pointée, 1/8, 1/8T, 1/16
    bool salad = false; float width = 1.4f;
    bool friedOnion = false; float vinyl = 0.3f;
    bool rawOnion = false; float hiss = 0.3f;
    float glide = 0, velo = 0.7f; float bendRange = 2;
    double bpm = 120;
};

const char* waveName (int engine, int wave);

struct Meter
{
    std::atomic<float> level { 0 }, duck { 0 }, lfo { 0 };
    std::atomic<int> notes { 0 }, stutterOwner { -1 };
    std::atomic<bool> idle { false };                      // moteur au repos (copie lisible par l'interface)
    std::array<std::atomic<float>, kLayers> layerLevel {};
    std::array<std::atomic<float>, 128> scope {};
};

class Engine
{
public:
    Engine();
    void prepare (double sampleRate, int maxBlock);
    void reset();
    bool isIdle() const { return idle; }                   // vrai silence : plus aucune voix ni queue d'effet
    void setParams (const Params& p) { next = p; }
    void noteOn (int note, float vel);
    void noteOff (int note);
    void allNotesOff();
    void setPitchBend (float v) { bendTarget = v; }        // −1..1
    void setModWheel (float v) { wheelTarget = v; }        // 0..1
    void setSustain (bool on);
    void process (float* L, float* R, int n, double ppqAtStart = -1.0, bool playing = false);
    Meter meter;

private:
    struct Svf { float ic1 = 0, ic2 = 0; };
    struct LayerVoice
    {
        double ph[kOsc] {}, mph[kOsc] {};
        Svf f1, f2; float g = 0.1f, k = 2, cutSm = 1000;
        int stage = 0; float env = 0; bool done = true;
    };
    struct Voice
    {
        bool active = false, held = false, sustained = false; int note = -1; float vel = 0;
        float freq = 440, freqTarget = 440; uint32_t age = 0;
        float steal = 1; bool stealing = false; int pendNote = -1; float pendVel = 0;
        float pitchEnv = 0;   // chute de hauteur (Log Drum)
        LayerVoice lv[kLayers];
    };
    struct LayerState      // valeurs lissées et état de commutation par couche
    {
        float cut = 12000, res = 0.1f, level = 0.7f, pan = 0, tune = 0, detune = 8, shape = 0.5f;
        float sw = 1; int engine = kVA, wave = 2; bool switching = false; float onGain = 1;
    };
    void snap();
    void clearFx();
    void startVoice (Voice& v, int note, float vel, bool legatoFreq);
    float renderLayer (Voice& v, int li, const LayerParams& lp, LayerState& ls, float lfoPitch, float lfoCut, float& outR);
    static float oscVA (double ph, double dt, int wave, float shape);
    float oscWT (double ph, float freq, int table, float shape) const;
    void fxChorus (float& l, float& r);
    void fxDelay (float& l, float& r, float wet);
    void fxReverb (float& l, float& r, float wet);

    double sr = 48000; Params cur, next;
    std::array<Voice, kVoices> voices; uint32_t ageCounter = 0;
    std::array<LayerState, kLayers> ls;
    bool sustainPedal = false; float lastFreq = 0;
    // valeurs globales lissées
    float smTone = 0, smRes = 0, smEnv = 0, smBite = 0, smJuice = 0, smMix = 0.5f, smMaster = 1, smKetchup = 0.5f, smChorus = 0, smReverb = 0, smRvSize = 0.6f,
          smDelay = 0, smDelayFb = 0.35f, smWidth = 1, smVinyl = 0, smHiss = 0, smSc = 0.6f, smVelo = 0.7f;
    float bend = 0, bendTarget = 0, wheel = 0, wheelTarget = 0;
    float recipeGain = 1; bool recipeSwitch = false; int curBun = 0, curMeat = 0, curFilter = 0, curStutter = 1;
    float aSm = 0.999f;
    // horloge
    float pitchMul[kLayers] {}, detMul[kLayers][2] {}; int filterTick = 0;
    double beat = 0, lfoPhase = 0; float lfoDestGain[4] { 0, 1, 0, 0 };
    // sidechain
    float duck = 0, duckTarget = 0;
    // stutter
    std::array<float, kLayers> stGain {};
    // drive (ADAA 1er ordre)
    float dXl = 0, dXr = 0;
    // chorus
    std::vector<float> chL, chR; int chPos = 0; double chPh = 0;
    // delay
    std::vector<float> dlL, dlR; int dlPos = 0; float dlTime = 0, dlLpL = 0, dlLpR = 0;
    // réverbe FDN
    std::vector<float> fdn[kFdn]; int fdnLen[kFdn] {}, fdnPos[kFdn] {}; float fdnLp[kFdn] {}, fdnG[kFdn] {}, rvSizeCached = -1.f;
    std::vector<float> pre; int prePos = 0;
    // largeur : passe-bas du côté (basses protégées)
    float sideLp = 0;
    // bruits
    uint32_t rng = 0x9E3779B9u; float pink[3] {}, crackle = 0, crackleLp = 0, vinylLp[2] {}, activity = 0;
    // sortie
    // repos (silence complet)
    bool idle = false; int quietCount = 0;
    float dcXl = 0, dcXr = 0, dcYl = 0, dcYr = 0; int scopeDiv = 0, scopePos = 0; float meterAcc = 0; int meterCnt = 0;
};
} // namespace bt
