#pragma once

#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <vector>

namespace rla {

enum class AmpModel : int {
    BritPlexi700 = 0,  // Rock classique britannique
    CitrusRocker70,    // Rock lourd & médiums épais
    AmpegSVT7Pro,      // Basse électrique à lampes
    RectoTwin77,       // High-gain moderne & solo
    TweedDeluxe59,     // Pop, blues & clean chaud
    ACChime30,         // Pop britannique cristalline
    SLOCrusher100,     // Solo chantant & sustain boutique
    Rebel5150          // Saturation moderne ultra-précise
};

enum class PedalType : int {
    None = 0,
    Overdrive = 1,
    Distortion,
    Fuzz,
    Wah,
    Metal,
    Flanger,
    Tremolo,
    Panner,
    Phaser,
    Octaver,
    Whammy,
    Chorus,
    Doubler,
    Pitch,
    BassPitch,
    Delay,
    LadyTapeDelay,
    Reverb,
    SpringReverb,
    PlateReverb,
    Compressor,
    Axxpress,
    Enhancer,
    Harmonizer,
    NoiseGate,
    GateComp,
    ToneShaper,
    GraphicEQ6
};

enum class CabType : int {
    Bypass = 0,
    Cab4x12Vintage,
    Cab4x12Modern,
    Cab2x12Open,
    Cab1x12Tweed,
    Cab8x10Bass,
    Cab1x15Sub
};

enum class MicType : int {
    Dynamic57 = 0,
    Condenser87,
    Ribbon121,
    Dynamic421
};

struct PedalSlotParams {
    PedalType type = PedalType::None;
    bool bypassed = false;
    float p1 = 0.5f;   // 0..1 (Drive / Rate / Decay / Thresh...)
    float p2 = 0.5f;   // 0..1 (Tone / Depth / Feedback / Attack...)
    float p3 = 0.5f;   // 0..1 (Level / Mix / Res...)
    float p4 = 0.5f;   // 0..1 (Optionnel : Q / Key / Color...)
    float p5 = 0.5f;   // 0..1 (Bande EQ 5 ou Mix extra)
    float p6 = 0.5f;   // 0..1 (Bande EQ 6)
};

struct AmpHeadParams {
    bool powerOn = true;
    bool standbyOn = false; // true = actif (son passe), false = mute si modélisé ou inverse; ici true = son passe
    AmpModel model = AmpModel::BritPlexi700;
    float analogLevel = 0.25f; // 0..1 -> souffle analogique strictement calibré < -40 dBFS
    float gain = 0.45f;        // 0..1
    float bass = 0.5f;         // 0..1
    float middle = 0.5f;       // 0..1
    float treble = 0.5f;       // 0..1
    float presence = 0.5f;     // 0..1
    float master = 0.65f;      // 0..1
    int voicingSwitch = 1;     // 0=Raw/Normal, 1=Vintage/Crunch, 2=Modern/Bright
};

struct CabMicParams {
    CabType cab = CabType::Cab4x12Vintage;
    MicType mic = MicType::Dynamic57;
    float air = 0.25f;       // 0..1
    float delayMs = 0.0f;    // 0..20 ms
    float volumeDb = 0.0f;   // -24..+6 dB
    float pan = 0.0f;        // -1..+1
};

struct Ampli7GlobalParams {
    float inputGainDb = 0.0f;   // -24..+24 dB
    float outputGainDb = 0.0f;  // -24..+12 dB
    bool mute = false;
    bool bypassAll = false;
    bool prePostRouting = false; // false = Pédales -> Ampli -> Cab ; true = Ampli -> Pédales (Post) -> Cab
    float tempoBpm = 120.0f;
    bool syncTempo = false;
    bool tunerActive = false;
    bool tunerMute = false;
    float tunerRefHz = 440.0f;
};

struct Ampli7Telemetry {
    float inPeakL = 0.0f;
    float inPeakR = 0.0f;
    float outPeakL = 0.0f;
    float outPeakR = 0.0f;
    float compGrDb = 0.0f;
    float lim1GrDb = 0.0f;
    float brickwallGrDb = 0.0f;
    float tunerFreqHz = 0.0f;
    float tunerCents = 0.0f;
    int tunerMidiNote = -1;
    bool tunerValid = false;
};

class Ampli7Engine {
public:
    static constexpr int kMaxPedals = 5; // 3 pour Solo, 5 pour Rack FX 3
    static constexpr int kDelayMaxSamples = 96000;

    Ampli7Engine();

    void prepare(double sampleRate, int maxBlockSize);
    void reset();

    void setGlobalParams(const Ampli7GlobalParams& g);
    void setAmpParams(const AmpHeadParams& a);
    void setCabMicParams(const CabMicParams& cm);
    void setPedalSlot(int slotIndex, const PedalSlotParams& p);
    void setActivePedalCount(int count) noexcept; // 3 (Solo) ou 5 (Rack FX 3)

    void process(float* left, float* right, int numSamples);

    Ampli7Telemetry getTelemetry() const noexcept;
    float measureAnalogNoisePeakDbfs() const noexcept;

    static float dbToGain(float db) noexcept;
    static float gainToDb(float g) noexcept;

private:
    struct Smoothed {
        float cur = 0.0f, tgt = 0.0f, step = 0.0f;
        int rem = 0, len = 882;
        void setLen(int n) noexcept { len = n > 1 ? n : 1; }
        void reset(float v) noexcept { cur = tgt = v; rem = 0; step = 0.0f; }
        void set(float t) noexcept {
            if (std::abs(t - tgt) < 1e-6f && rem == 0) { cur = tgt = t; return; }
            tgt = t; step = (tgt - cur) / static_cast<float>(len); rem = len;
        }
        float next() noexcept {
            if (rem > 0) { cur += step; if (--rem == 0) cur = tgt; }
            return cur;
        }
    };

    struct Biquad {
        double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0;
        double z1 = 0, z2 = 0;
        void reset() noexcept { z1 = z2 = 0.0; }
        void setLowPass(double fs, double fc, double q) noexcept;
        void setHighPass(double fs, double fc, double q) noexcept;
        void setBandPass(double fs, double fc, double q) noexcept;
        void setPeak(double fs, double fc, double q, double gainDb) noexcept;
        void setLowShelf(double fs, double fc, double gainDb) noexcept;
        void setHighShelf(double fs, double fc, double gainDb) noexcept;
        float process(float x) noexcept;
    };

    struct PedalRuntime {
        PedalSlotParams params{};
        Smoothed activeMix;
        Biquad eq[6]{};
        Biquad eqR[6]{};
        std::vector<float> bufL, bufR;
        int wp = 0;
        float lfoPhase = 0.0f;
        float env = 0.0f;
        float gateGain = 1.0f;
        float subPhase = 1.0f;
        float prevIn = 0.0f;
        float pitchReadPos = 0.0f;
    };

    void processPedalSlot(int idx, float* left, float* right, int n);
    void processAmpHead(float* left, float* right, int n);
    void processCabAndMic(float* left, float* right, int n);
    void processSafetyChain(float* left, float* right, int n);
    void updateTuner(const float* mono, int n);

    float nextNoiseSample() noexcept;

    double sampleRate_ = 44100.0;
    int maxBlockSize_ = 512;
    int activePedalCount_ = 3;

    Ampli7GlobalParams global_{};
    AmpHeadParams amp_{};
    CabMicParams cab_{};

    Smoothed inGain_, outGain_, muteGain_, bypassBlend_, analogAmt_;
    std::array<PedalRuntime, kMaxPedals> pedals_{};

    // Filtres d'ampli (pré-shape, bass/mid/treble/presence, dc blocker)
    Biquad ampPreHpL_, ampPreHpR_;
    Biquad ampBassL_, ampBassR_;
    Biquad ampMidL_, ampMidR_;
    Biquad ampTrebleL_, ampTrebleR_;
    Biquad ampPresL_, ampPresR_;
    Biquad ampDcL_, ampDcR_;
    Biquad noiseLp_;
    uint32_t rngState_ = 0x12345678u;
    float sagEnv_ = 0.0f;

    // Filtres Cabinet & Micro + Delay de distance micro
    Biquad cabHpL_, cabHpR_, cabLpL_, cabLpR_, cabResL_, cabResR_, micTiltL_, micTiltR_;
    std::vector<float> cabDelayL_, cabDelayR_;
    int cabDelayWp_ = 0;

    // Chaîne de protection dynamique 3 étages en sortie :
    // 1. Compresseur-contrôleur doux -> 2. Limiteur -0.2 dB -> 3. Brickwall -0.1 dB
    float compEnv_ = 0.0f, compGain_ = 1.0f;
    float lim1Env_ = 0.0f, lim1Gain_ = 1.0f;
    float bwEnv_ = 0.0f, bwGain_ = 1.0f;
    std::vector<float> bwDelayL_, bwDelayR_;
    int bwWp_ = 0;
    int bwLookahead_ = 48;

    // Accordeur chromatique (autocorrélation sur buffer circulaire)
    std::vector<float> tunerBuf_;
    int tunerWp_ = 0;
    int tunerSampleCounter_ = 0;
    std::atomic<float> tunerFreqHz_{0.0f};
    std::atomic<float> tunerCents_{0.0f};
    std::atomic<int> tunerNote_{-1};
    std::atomic<bool> tunerValid_{false};

    // Télémétrie
    float inPeakL_ = 0.0f, inPeakR_ = 0.0f;
    float outPeakL_ = 0.0f, outPeakR_ = 0.0f;
    float compGrDb_ = 0.0f, lim1GrDb_ = 0.0f, bwGrDb_ = 0.0f;
    float peakDecay_ = 0.999f;

    std::vector<float> dryL_, dryR_;
};

} // namespace rla
