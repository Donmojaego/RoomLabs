#pragma once
// Room Labs Audio — moteur des limiteurs L7 et L701 (sans JUCE, testable seul).
//
// Chaîne : INPUT (gain) → [L701 : correction de loudness lente] → détecteur true peak 8× (suréchantillonnage polyphase)
//          → réduction requise avec genou doux sous le plafond OUTPUT → maintien du minimum sur la fenêtre d'attaque
//          → retour (RELEASE, selon le mode) → lissage d'attaque (moyenne glissante) → application au signal retardé
//          → étage de sécurité true peak (ne sert qu'en dernier recours) → sortie.
// Latence fixe : kLookaheadMs, identique pour tous les modes, annoncée au DAW.
// Aucune allocation hors prepare() ; aucun verrou ; aucune entrée/sortie dans process().
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <vector>

namespace rl7 {

enum class Mode { Analog = 0, Optical, Electro, Digital, L7 };   // L7 : réponse unique du limiteur principal

struct Params
{
    float inputDb = 0.f;            // -24 … +24
    float ceilingDbtp = -0.3f;      // -12 … 0
    float releaseMs = 100.f;        // 10 … 1000
    Mode mode = Mode::L7;           // L7 : réponse fixe ; L701 : ANALOG / OPTICAL / ELECTRO / DIGITAL
    bool loudnessOn = false;        // L701
    float targetLufs = -14.f;       // -24 … -8
};

// Mesure de loudness ITU-R BS.1770-4 / EBU R128 : pondération K, momentané (400 ms), court terme (3 s), intégré (portes -70 LUFS et -10 LU)
class LoudnessMeter
{
public:
    void prepare (double sr);
    void reset();
    void push (float l, float r);                    // un échantillon (déjà au niveau mesuré)
    float momentary() const { return momentaryLufs; }
    float shortTerm() const { return shortLufs; }
    float integrated() const;
private:
    struct Biquad { double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1l = 0, z2l = 0, z1r = 0, z2r = 0; };
    static double run (Biquad& f, double x, double& z1, double& z2) { const double y = f.b0 * x + z1; z1 = f.b1 * x - f.a1 * y + z2; z2 = f.b2 * x - f.a2 * y; return y; }
    Biquad shelf, hp;
    double sr = 48000; int hop = 4800, inHop = 0; double acc = 0;
    std::array<double, 30> blocks {}; int nBlocks = 0, bIdx = 0;          // blocs de 100 ms (30 = 3 s)
    float momentaryLufs = -120.f, shortLufs = -120.f;
    // intégré : histogramme des blocs de 400 ms (pas de stockage illimité), 0,1 LU de résolution entre -70 et +5 LUFS
    static constexpr int kBins = 750; std::array<uint32_t, kBins> hist {}; double histEnergySum = 0; uint64_t histCount = 0;
};

struct Meters
{
    std::atomic<float> grDb { 0.f };         // réduction de gain max du dernier bloc (positif = réduction)
    std::atomic<float> inPeakDb { -120.f }, outPeakDb { -120.f }, outTpDb { -120.f };
    std::atomic<float> momentary { -120.f }, shortTerm { -120.f }, integrated { -120.f }, loudGainDb { 0.f };
};

class Engine
{
public:
    static constexpr double kLookaheadMs = 5.0;
    void prepare (double sampleRate, int maxBlock, int numChannels);
    void reset();
    void setParams (const Params& p) { prm = p; }
    void setHasLoudness (bool b) { withLoudness = b; }
    int latencySamples() const { return la; }
    // l, r : r peut être nullptr (mono) ; traitement en place
    void process (float* l, float* r, int n);
    Meters meters;
    LoudnessMeter loud;                  // mesure en sortie (ce que l'on entend)
private:
    float truePeak4 (float* hist, float x) const;    // crête inter-échantillons (4×) autour du dernier échantillon
    double sr = 48000; int la = 240, chans = 2;
    Params prm;
    bool withLoudness = false;
    // gains lissés (pas de saut quand on tourne une commande)
    float inG = 1.f, ceilG = 0.966f, loudG = 1.f;
    // historiques du suréchantillonneur (16 derniers échantillons par canal) et de l'étage de sécurité
    std::array<float, 32> hL {}, hR {}, oL {}, oR {};
    // lignes de retard (audio) et de détection
    std::vector<float> dL, dR, req; int dW = 0;
    // fenêtre de minimum (file monotone de taille fixe) et moyenne glissante d'attaque
    std::vector<int> qIdx; std::vector<float> qVal; int qHead = 0, qTail = 0, tIdx = 0;
    std::vector<float> box; int boxW = 0, boxLen = 1; double boxSum = 0;
    float env = 1.f, slowEnv = 1.f; float heldMs = 0;
    LoudnessMeter loudIn;                 // mesure de pilotage (avant limiteur) pour la correction de loudness
};

} // namespace rl7
