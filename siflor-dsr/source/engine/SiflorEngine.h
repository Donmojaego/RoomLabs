#pragma once
// SIFLOR DSR — moteur de-esser original de Room Labs Audio (sans JUCE, testable seul)
// Détection dans une bande réglable (Focus), seuil (Threshold), atténuation maximale (Range),
// trois modes : Split (bande ciblée), Wide (signal complet), Spectral (6 bandes autour du Focus),
// Delta (écoute du signal retiré). Aucune allocation, aucun fichier, aucun réseau dans process().
#include <array>
#include <atomic>
#include <cmath>
#include <vector>

namespace sf
{
constexpr int kHqN = 2048, kHqHop = 256, kHqBins = kHqN / 2 + 1;
constexpr int kSpecBands = 6, kScanBands = 12, kRing = 8192, kHist = 512;

struct Svf   // filtre d'état TPT (Zavalishin / Simper) : passe-bande à gain unité au centre
{
    float g = 0, k = 1, a1 = 0, a2 = 0, a3 = 0, ic1 = 0, ic2 = 0;
    void set (float sr, float hz, float q)
    {
        hz = std::fmin (hz, sr * 0.45f);
        g = std::tan (3.14159265f * hz / sr); k = 1.f / q;
        a1 = 1.f / (1.f + g * (g + k)); a2 = g * a1; a3 = g * a2;
    }
    float bp (float x)
    {
        const float v3 = x - ic2, v1 = a1 * ic1 + a2 * v3, v2 = ic2 + a2 * ic1 + a3 * v3;
        ic1 = 2.f * v1 - ic1; ic2 = 2.f * v2 - ic2;
        return k * v1;   // gain 1 à la fréquence centrale
    }
    void reset() { ic1 = ic2 = 0; }
};

struct Params
{
    float thresholdDb = -30.f, rangeDb = 8.f, focusHz = 6500.f;
    int mode = 0;             // 0 Split, 1 Wide, 2 Spectral
    bool delta = false;
    bool hq = false;          // Aigle royal : analyse STFT haute précision (latence kHqN échantillons)
};

struct Meter   // télémétrie lue par l'interface (fil UI), écrite par le fil audio sans verrou
{
    std::atomic<float> grDb { 0 }, grPk { 0 }, in { 0 }, out { 0 }, suggestHz { 0 };
    std::atomic<int> suggestConf { 0 };
    float ringIn[kRing] {}, ringOut[kRing] {};            // signal mono (entrée / sortie) pour les spectres
    std::atomic<int> ringPos { 0 };
    float histGr[kHist] {}, histIn[kHist] {}; unsigned char histAtk[kHist] {};   // ~5 ms par case : forme d'onde + enveloppe
    std::atomic<int> histPos { 0 };
};

class Engine
{
public:
    void prepare (double sampleRate, int maxBlock);
    void reset();
    void setParams (const Params& p) { next = p; }
    void process (const float* const* in, int nIn, float* const* out, int nOut, int n);
    void scanReset() { scanClear = true; }
    Meter meter;

    static constexpr int latencyFor (bool hq) { return hq ? kHqN : 0; }

private:
    void updateFilters();
    void hqSample (float* x, float* y, int nc, float& grShown);
    void hqFrame (int nc);
    void fft (float* re, float* im, bool inverse);
    // --- Aigle royal : STFT 2048 points, recouvrement 8× (pas de 256), atténuation par composante
    std::vector<float> hqIn[2], hqOut[2], hqWin, hqRe[2], hqIm[2], hqGr, hqLvl, hqW, cosT, sinT; std::vector<int> bitrev;
    int hqPos = 0, hqCount = 0; float hqGrMax = 0, hqAtk = 0, hqRel = 0, hqScale = 1;

    float sr = 48000.f;
    Params cur, next;
    float lastFocus = -1.f;
    // détection (lien stéréo : max des canaux)
    Svf det[2], band[2], spec[kSpecBands][2], specDet[kSpecBands][2];
    float env = 0, grSm = 0;                       // dB
    float specEnv[kSpecBands] {}, specGr[kSpecBands] {};
    float atkEnv = 0, relEnv = 0, atkGr = 0, relGr = 0, specNorm = 1;
    // balayage automatique de la zone sifflante
    Svf scan[kScanBands]; float scanEnv[kScanBands] {}; double scanAcc[kScanBands] {}; float fullEnv = 0; double scanTotal = 0;
    bool scanClear = false; float scanHz[kScanBands] {};
    // historique
    int histCount = 0, histLen = 240; float histGrMax = 0, histInMax = 0; bool wasActive = false, atkFlag = false;
    float meterIn = 0, meterOut = 0;
};
} // namespace sf
