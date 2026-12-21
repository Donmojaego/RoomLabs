#pragma once

#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <vector>

namespace rla {

enum class LowCutSlope : int {
    Slope12 = 0, // 12 dB/oct (ordre 2, 1 biquad)
    Slope24 = 1, // 24 dB/oct (ordre 4, 2 biquads)
    Slope48 = 2, // 48 dB/oct (ordre 8, 4 biquads)
    Slope96 = 3  // 96 dB/oct (ordre 16, 8 biquads)
};

struct RackSlotParams {
    bool active = false;        // true si un plugin est chargé (ou slot actif en test)
    bool bypassed = false;
    float inputGainDb = 0.0f;   // -24 .. +24 dB
    float mix = 1.0f;           // 0 .. 1
    float outputGainDb = 0.0f;  // -24 .. +24 dB
    int latencySamples = 0;     // latence déclarée par le plugin du slot
};

struct RackGlobalParams {
    bool lowCutEnabled = false;
    float lowCutFreqHz = 20.0f; // 20 .. 500 Hz
    LowCutSlope lowCutSlope = LowCutSlope::Slope24;
    bool limiterEnabled = true;
    float limiterCeilingDb = -1.0f; // <= -1 dBFS par défaut (règle Room Labs)
    float masterOutputDb = 0.0f;    // -24 .. +12 dB (0 dB par défaut)
};

struct SlotTelemetry {
    float inPeakL = 0.0f;
    float inPeakR = 0.0f;
    float outPeakL = 0.0f;
    float outPeakR = 0.0f;
};

struct RackTelemetry {
    std::array<SlotTelemetry, 16> slots{};
    float masterInPeakL = 0.0f;
    float masterInPeakR = 0.0f;
    float masterOutPeakL = 0.0f;
    float masterOutPeakR = 0.0f;
    float limiterGainReductionDb = 0.0f;
};

using SlotProcessFn = void (*)(void* userData, int slotIndex, float* left, float* right, int numSamples);

class RackEngine {
public:
    static constexpr int kMaxSlots = 16;
    static constexpr int kMaxBiquads = 8;      // jusqu'à 96 dB/oct (ordre 16)
    static constexpr int kMaxSlotLatency = 32768;
    static constexpr int kMaxLookahead = 512;
    static constexpr int kScopeSize = 1024;

    RackEngine();

    void prepare(double sampleRate, int maxBlockSize);
    void reset();

    void setGlobalParams(const RackGlobalParams& params);
    void setSlotParams(int slotIndex, const RackSlotParams& params);
    void setSlotOrder(const std::array<int, kMaxSlots>& order);

    int getTotalLatencySamples() const noexcept;

    // Traite un bloc audio (mono ou stéréo). Zéro allocation dynamique ici.
    void process(float* left, float* right, int numSamples,
                 SlotProcessFn slotCallback = nullptr, void* userData = nullptr);

    RackTelemetry getTelemetry() const noexcept;
    void copyScopeData(float* dest, int numSamples) const noexcept;

    static float dbToGain(float db) noexcept;
    static float gainToDb(float gain) noexcept;

private:
    struct SmoothedValue {
        float current = 0.0f;
        float target = 0.0f;
        float step = 0.0f;
        int remaining = 0;
        int rampSamples = 882;

        void reset(float v) noexcept { current = target = v; remaining = 0; step = 0.0f; }
        void setRampLength(int samples) noexcept { rampSamples = samples > 1 ? samples : 1; }
        void setTarget(float t) noexcept {
            if (std::abs(t - target) < 1e-6f && remaining == 0) {
                current = target = t;
                return;
            }
            target = t;
            step = (target - current) / static_cast<float>(rampSamples);
            remaining = rampSamples;
        }
        float next() noexcept {
            if (remaining > 0) {
                current += step;
                --remaining;
                if (remaining == 0) current = target;
            }
            return current;
        }
    };

    struct Biquad {
        double b0 = 1.0, b1 = 0.0, b2 = 0.0, a1 = 0.0, a2 = 0.0;
        double z1 = 0.0, z2 = 0.0;

        void reset() noexcept { z1 = z2 = 0.0; }
        void setHighPass(double sampleRate, double freqHz, double q) noexcept;
        float processSample(float x) noexcept;
    };

    struct SlotRuntime {
        RackSlotParams params{};
        SmoothedValue inGain;
        SmoothedValue outGain;
        SmoothedValue mix;
        SmoothedValue activeWet; // 1 = actif/non-bypassé, 0 = bypassé (crossfade sans clic)
        std::vector<float> dryDelayL;
        std::vector<float> dryDelayR;
        int delayWritePos = 0;
        float inPeakL = 0.0f, inPeakR = 0.0f;
        float outPeakL = 0.0f, outPeakR = 0.0f;
    };

    void updateLowCutCoefficients(double freqHz, LowCutSlope slope) noexcept;
    void sanitizeBuffer(float* buf, int numSamples) noexcept;

    double sampleRate_ = 44100.0;
    int maxBlockSize_ = 512;

    RackGlobalParams globalParams_{};
    std::array<SlotRuntime, kMaxSlots> slots_{};
    std::array<int, kMaxSlots> slotOrder_{};

    // Buffers de travail pré-alloués
    std::vector<float> dryBufL_;
    std::vector<float> dryBufR_;
    std::vector<float> wetBufL_;
    std::vector<float> wetBufR_;

    // Low Cut (8 biquads par canal + crossfade sans clic lors du changement de pente)
    std::array<Biquad, kMaxBiquads> hpL_{};
    std::array<Biquad, kMaxBiquads> hpR_{};
    int activeBiquadCount_ = 2;
    double lastFilterFreq_ = 20.0;
    LowCutSlope lastFilterSlope_ = LowCutSlope::Slope24;
    SmoothedValue lowCutMix_;

    // Limiteur Brickwall à lookahead
    std::vector<float> limDelayL_;
    std::vector<float> limDelayR_;
    int limWritePos_ = 0;
    int limLookaheadSamples_ = 64;
    float limEnv_ = 0.0f;
    float limGain_ = 1.0f;
    float limAttackCoeff_ = 0.9f;
    float limReleaseCoeff_ = 0.9995f;
    float limReductionDb_ = 0.0f;
    SmoothedValue limiterBlend_;
    SmoothedValue masterGain_;

    // Télémétrie & oscilloscope
    float masterInPeakL_ = 0.0f, masterInPeakR_ = 0.0f;
    float masterOutPeakL_ = 0.0f, masterOutPeakR_ = 0.0f;
    float peakDecay_ = 0.999f;

    std::array<float, kScopeSize> scopeRing_{};
    std::atomic<int> scopeWritePos_{0};
};

} // namespace rla
