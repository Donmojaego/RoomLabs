#pragma once
// =============================================================================
// 7 Room Rack — chaîne de 3 emplacements qui accueillent les modules de la suite
// (Noise, Reverb + modules légers de FxLite.h + Autotune de Tune 7). Chaque emplacement : module, ON, 3 macros, MIX.
// 02/01/2027 : Loop Remix Lab retiré ; index 3 et suivants = Compresseur, De-esser, Delay, Chorus, Flanger,
// Phaser, Distorsion, Autotune, Expander, Gate.
// Changement de module en fondu (20 ms), ON/OFF sans clic, la queue de la Reverb continue en OFF.
// =============================================================================
#include "../noise/NoiseDSP.h"
#include "../reverb/ReverbDSP.h"
#include "FxLite.h"
#include "../../../tune-7/Engine.h"
#include <array>
#include <atomic>
#include <cstdint>
#include <vector>

namespace rl::rack
{
enum Module { Empty, Noise, Reverb, Comp, DeEss, Echo, Chorus, Flanger, Phaser, Dist, Tune, Expander, Gate, NumModules };
struct Slot { int module = Empty; bool on = true; float a = 0.5f, b = 0.5f, c = 0.5f, mix = 1.f, outDb = 0.f; };   // outDb : sortie de l'emplacement (02/01/2027)
struct Params { std::array<Slot, 3> slot {}; float outDb = 0.f; };
struct Meter { std::array<std::atomic<float>, 3> lvl {}; std::atomic<float> out { 0 }; };

class Engine
{
public:
    void prepare (double sampleRate, int maxBlock);
    void reset();
    void setParams (const Params& p) { prm = p; }
    void setTransport (double bpm, double ppq, bool playing) { tBpm = bpm; tPpq = ppq; tPlay = playing; }
    void process (float* const* io, int numCh, int n);
    int latency() const;   // Autotune : 43 ms par emplacement Autotune (annoncés à l'hôte)
    Meter meter;
private:
    struct State
    {
        int active = Empty; float g = 0; float onS = 0; float og = 1;
        rl::nz::Engine noise; rl::rv::Engine reverb;
        rl::fx::Compressor comp; rl::fx::DeEsser deess; rl::fx::EchoDelay echo; rl::fx::Modulation chorus, flanger;
        rl::fx::Phaser phaser; rl::fx::Distortion dist; rl::fx::Dynamics expander, gate; tune::Engine tune;
    };
    void runModule (int k, State& s, float* const* io, int numCh, int n);
    Params prm; double sr = 48000, tBpm = 120, tPpq = 0; bool tPlay = false;
    std::array<State, 3> st;
    std::vector<float> dry[2], wet[2];
};
} // namespace rl::rack
