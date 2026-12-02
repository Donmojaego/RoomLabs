#pragma once
// =============================================================================
// LOOPY — moteur temps réel (C++ pur, testé hors JUCE).
// 5 pistes (DRUMS, TOP, BASS, PERC, INSTRU). Chaque piste lit une boucle déjà calée (Stretch) sur le tempo
// et la tonalité ; la position vient de l'hôte (ppq) ou de l'horloge interne (écoute dans le plugin).
// Effets sur les pistes envoyées (FX) : Reverse (boucle / 1 temps / 1/2 mesure), Melody Design (variations
// rythmiques par réagencement de tranches), Stutter synchronisé (1/4…1/32), Chorus. ORIGINAL = tout contourné.
// Aucune allocation dans process ; les boucles sont échangées par pointeur atomique.
// 0.2 : déclenchement par le piano roll — Do = Drums, Ré = Top, Mi = Bass, Fa = Perc, Sol = Instru (toutes octaves,
// hauteur jamais modifiée). Le stem part de son début à la note et s'arrête à sa fin (il boucle si la note est plus
// longue). Play de l'hôte SANS note : silence. Play de LOOPY : écoute manuelle de la boucle complète.
// =============================================================================
#include "Stretch.h"
#include <array>
#include <atomic>
#include <cstdint>
#include <memory>
#include <vector>

namespace loopy
{
constexpr int kTracks = 5;
enum Role { Drums, Top, Bass, Perc, Instru };

struct Rendered { Audio a; int bars = 4; };      // boucle prête à jouer (au tempo et à la fréquence de sortie)

struct TrackParams { float volDb = 0, pan = 0; bool mute = false, solo = false, fx = false; };
struct Params
{
    std::array<TrackParams, kTracks> t {};
    float masterDb = 0;
    bool original = false;                       // A/B : contourne tous les effets
    bool stutterOn = false; int stutterDiv = 2;  // 0 = 1/4, 1 = 1/8, 2 = 1/16, 3 = 1/32
    bool reverseOn = false; int reverseMode = 0; // 0 boucle, 1 un temps, 2 demi-mesure
    bool chorusOn = false; float chorusRate = 0.8f, chorusDepth = 0.5f, chorusMix = 0.35f;
    bool melodyOn = false; float melodyAmount = 0.5f; uint32_t melodySeed = 1;
};

struct Meter { std::array<std::atomic<float>, kTracks> lvl {}; std::array<std::atomic<bool>, kTracks> gate {}; std::atomic<float> outL { 0 }, outR { 0 }; std::atomic<double> beat { 0 }; std::atomic<bool> running { false }; };

class Engine
{
public:
    void prepare (double sampleRate, int maxBlock);
    void setParams (const Params& p) { prm = p; }
    // pointeur détenu ailleurs (le processeur garde les anciennes versions quelques secondes avant de les libérer)
    void setTrack (int t, const Rendered* r) { if (t >= 0 && t < kTracks) slot[(size_t) t].store (r); }
    // écoute d'une boucle du navigateur : jouée seule (les pistes se taisent), calée sur la même grille
    void setPreview (const Rendered* r) { previewSlot.store (r); }
    // transport : hôte en lecture -> position ppq de l'hôte ; sinon horloge interne si `preview`
    void setTransport (double bpm, double ppq, bool hostPlaying, bool preview);
    void process (float* outL, float* outR, int n);
    // piano roll : renvoie la piste déclenchée (-1 si la note n'est pas Do, Ré, Mi, Fa ou Sol)
    static int trackForNote (int note) { static const int map[12] = { 0, -1, 1, -1, 2, 3, -1, 4, -1, -1, -1, -1 }; return map[((note % 12) + 12) % 12]; }
    int noteOn (int note);
    void noteOff (int note);
    void allNotesOff() { for (auto& c : held) c = 0; }
    bool gateOpen (int t) const { return held[(size_t) t] > 0; }
    Meter meter;
    static double divBeats (int d) { static const double v[4] = { 1.0, 0.5, 0.25, 0.125 }; return v[d < 0 ? 0 : d > 3 ? 3 : d]; }
private:
    double readPos (const Rendered& r, double beatInLoop, double loopBeats, bool fx) const;
    Params prm; double sr = 48000, bpm = 120, ppq = 0, internalPpq = 0; bool hostPlay = false, preview = false, wasRunning = false;
    std::array<std::atomic<const Rendered*>, kTracks> slot {};
    std::atomic<const Rendered*> previewSlot { nullptr }; const Rendered* pvLast = nullptr; float pvG = 0;
    std::array<float, kTracks> gS {}, panS {};
    std::vector<float> fxL, fxR, dryL, dryR;
    // stutter
    std::vector<float> ringL, ringR; int ringPos = 0; bool stuttering = false; int64_t stAnchor = 0, absPos = 0; float stG = 0; double stPeriodBeats = 0.25, stStartBeat = 0;
    // chorus
    std::vector<float> chL, chR; int chPos = 0; double chPh = 0; float chMixS = 0, revS = 0;
    float masterS = 1;
    std::array<int, kTracks> held {};           // notes tenues par piste
    std::array<double, kTracks> gBeat {};       // temps écoulés depuis le début de la note (position dans le stem)
};
} // namespace loopy
