#pragma once
// =============================================================================
// Reverb — réverbération algorithmique Room / Hall / Plate (C++ pur, testée hors JUCE).
// Réseau de 8 lignes à retard (FDN, matrice de Householder), diffusion d'entrée, premières réflexions,
// amortissement des aigus dans la boucle, coupe-bas sur l'effet, largeur stéréo.
// Changement de type / taille : fondu enchaîné entre deux moteurs (pas de clic).
// Bypass : l'entrée de la réverbération est coupée mais la queue continue de s'éteindre.
// Rendu identique quelle que soit la taille des blocs (aucun calcul « par bloc »), aucune allocation.
// =============================================================================
#include <array>
#include <atomic>
#include <cstdint>
#include <vector>

namespace rl::rv
{
struct Params
{
    int type = 1;              // 0 Room, 1 Hall, 2 Plate, 3 Chamber
    float size = 0.6f;         // 0..1
    float decay = 2.4f;        // secondes (RT60)
    float predelayMs = 20.f;   // 0..250
    float dampHz = 7000.f;     // 1000..20000
    float lowCutHz = 120.f;    // 20..600 (sur l'effet)
    float mix = 0.3f;          // 0..1
    float width = 1.f;         // 0..1
    bool bypass = false;       // la queue continue
    float inputDb = 0.f;       // gain avant le moteur (-24..+12)
    float outputDb = 0.f;      // gain final après le mélange (-24..+12)
};

// télémétrie publiée par le fil audio (lecture libre par l'interface, aucun verrou)
struct Meter
{
    std::atomic<float> inL { 0 }, inR { 0 }, wetL { 0 }, wetR { 0 }, outL { 0 }, outR { 0 };   // RMS du bloc
    std::atomic<float> inPk { 0 }, outPk { 0 }, wetPk { 0 };                                     // crêtes du bloc
    std::array<std::atomic<float>, 48> decayEnv {};
};

class Tank
{
public:
    void prepare (double sr);
    void configure (int type, float size, double sr);   // longueurs (hors fil audio quand c'est possible : seulement des indices)
    void clear();
    void setDecay (float decaySeconds);                 // une fois par bloc
    void process (float inL, float inR, float& outL, float& outR, float decay, float damp, float width);
private:
    float gain[8] { .9f, .9f, .9f, .9f, .9f, .9f, .9f, .9f }, norm = 0.4f;
    static constexpr int N = 8, AP = 4, ER = 8;
    std::vector<float> line[N]; int len[N] {}, pos[N] {}; float lp[N] {};
    std::vector<float> ap[AP]; int apLen[AP] {}, apPos[AP] {};
    std::vector<float> erBuf; int erPos = 0; int erTap[ER] {}; float erGain[ER] {}; float erAmt = 0;
    double sr = 48000, modPh = 0; float apGain = 0.6f; int maxLen = 0;
    uint32_t seed = 1;
};

class Engine
{
public:
    void prepare (double sampleRate);
    void reset();
    void setParams (const Params& p) { prm = p; }
    void process (float* const* io, int numCh, int n);
    Meter meter;
private:
    Params prm; double sr = 48000;
    // deux moteurs : celui qui reçoit le son (active) et l'ancien qui laisse s'éteindre SA queue (aucune coupure,
    // aucun fondu entre deux réseaux presque identiques)
    Tank tank[2]; int active = 0; int curType = -1; float curSize = -1;
    float tIn[2] { 1, 0 }, tOut[2] { 1, 0 };   // gains lissés entrée / sortie de chaque moteur
    float tEnv[2] { 0, 0 };                    // énergie récente de la sortie (pour savoir si l'ancien sonne encore)
    bool recycling = false; int sizeStable = 0; float lastSizeReq = -1;
    std::vector<float> pre; int prePos = 0;
    // pré-délai : deux têtes de lecture FIXES et un fondu entre elles (jamais de délai qui glisse → pas d'effet flanger)
    int pdCur = 0, pdNext = 0, pdReq = 0, pdStable = 0; float pdX = 1.f; bool pdFading = false;
    float decayS = 2.4f, dampS = 7000, mixS = .3f, widthS = 1, lowS = 120, inGate = 1, byS = 0, inGS = 1, outGS = 1;
    float hpZL = 0, hpZR = 0, hpXL = 0, hpXR = 0;
    float accIn = 0, accWet = 0; int accN = 0, envPos = 0;
    float smK = 0;
};
} // namespace rl::rv
