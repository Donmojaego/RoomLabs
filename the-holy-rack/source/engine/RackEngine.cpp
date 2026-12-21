#include "RackEngine.h"

#include <algorithm>
#include <cstring>

namespace rla {

namespace {
constexpr double kPi = 3.14159265358979323846;

inline float sanitizeSample(float x) noexcept {
    if (!std::isfinite(x)) return 0.0f;
    if (std::abs(x) < 1.0e-24f) return 0.0f;
    return x;
}

inline int slopeToBiquadCount(LowCutSlope slope) noexcept {
    switch (slope) {
        case LowCutSlope::Slope12: return 1;
        case LowCutSlope::Slope24: return 2;
        case LowCutSlope::Slope48: return 4;
        case LowCutSlope::Slope96: return 8;
        default: return 2;
    }
}
} // namespace

float RackEngine::dbToGain(float db) noexcept {
    if (db <= -96.0f) return 0.0f;
    return std::pow(10.0f, db / 20.0f);
}

float RackEngine::gainToDb(float gain) noexcept {
    if (gain <= 1.0e-5f) return -100.0f;
    return 20.0f * std::log10(gain);
}

void RackEngine::Biquad::setHighPass(double sampleRate, double freqHz, double q) noexcept {
    const double fs = sampleRate > 8000.0 ? sampleRate : 44100.0;
    const double fc = std::clamp(freqHz, 10.0, fs * 0.45);
    const double w0 = 2.0 * kPi * fc / fs;
    const double cosW0 = std::cos(w0);
    const double sinW0 = std::sin(w0);
    const double alpha = sinW0 / (2.0 * q);
    const double a0 = 1.0 + alpha;

    b0 = ((1.0 + cosW0) * 0.5) / a0;
    b1 = (-(1.0 + cosW0)) / a0;
    b2 = ((1.0 + cosW0) * 0.5) / a0;
    a1 = (-2.0 * cosW0) / a0;
    a2 = (1.0 - alpha) / a0;
}

float RackEngine::Biquad::processSample(float x) noexcept {
    const double in = static_cast<double>(x);
    const double y = b0 * in + z1;
    z1 = b1 * in - a1 * y + z2;
    z2 = b2 * in - a2 * y;
    if (std::abs(z1) < 1.0e-24) z1 = 0.0;
    if (std::abs(z2) < 1.0e-24) z2 = 0.0;
    return static_cast<float>(y);
}

RackEngine::RackEngine() {
    for (int i = 0; i < kMaxSlots; ++i) {
        slotOrder_[i] = i;
        slots_[i].inGain.reset(1.0f);
        slots_[i].outGain.reset(1.0f);
        slots_[i].mix.reset(1.0f);
        slots_[i].activeWet.reset(0.0f);
    }
    lowCutMix_.reset(0.0f);
    limiterBlend_.reset(1.0f);
    masterGain_.reset(1.0f);
}

void RackEngine::prepare(double sampleRate, int maxBlockSize) {
    sampleRate_ = sampleRate > 8000.0 ? sampleRate : 44100.0;
    maxBlockSize_ = maxBlockSize > 0 ? maxBlockSize : 512;

    const int ramp20ms = std::max(1, static_cast<int>(std::round(0.020 * sampleRate_)));
    for (auto& slot : slots_) {
        slot.inGain.setRampLength(ramp20ms);
        slot.outGain.setRampLength(ramp20ms);
        slot.mix.setRampLength(ramp20ms);
        slot.activeWet.setRampLength(ramp20ms);
        slot.dryDelayL.assign(static_cast<size_t>(kMaxSlotLatency + maxBlockSize_ + 16), 0.0f);
        slot.dryDelayR.assign(static_cast<size_t>(kMaxSlotLatency + maxBlockSize_ + 16), 0.0f);
        slot.delayWritePos = 0;
    }

    lowCutMix_.setRampLength(ramp20ms);
    limiterBlend_.setRampLength(ramp20ms);
    masterGain_.setRampLength(ramp20ms);

    dryBufL_.assign(static_cast<size_t>(maxBlockSize_), 0.0f);
    dryBufR_.assign(static_cast<size_t>(maxBlockSize_), 0.0f);
    wetBufL_.assign(static_cast<size_t>(maxBlockSize_), 0.0f);
    wetBufR_.assign(static_cast<size_t>(maxBlockSize_), 0.0f);

    // Lookahead ~ 1.5 ms
    limLookaheadSamples_ = std::clamp(static_cast<int>(std::round(0.0015 * sampleRate_)), 8, kMaxLookahead - 1);
    limDelayL_.assign(static_cast<size_t>(kMaxLookahead), 0.0f);
    limDelayR_.assign(static_cast<size_t>(kMaxLookahead), 0.0f);
    limWritePos_ = 0;

    // Balistique lookahead : attaque quasi-instantanée sur l'horizon lookahead, release ~ 60 ms
    limAttackCoeff_ = std::exp(-1.0f / static_cast<float>(std::max(1.0, 0.0005 * sampleRate_)));
    limReleaseCoeff_ = std::exp(-1.0f / static_cast<float>(std::max(1.0, 0.060 * sampleRate_)));
    peakDecay_ = std::exp(-1.0f / static_cast<float>(std::max(1.0, 0.250 * sampleRate_)));

    updateLowCutCoefficients(globalParams_.lowCutFreqHz, globalParams_.lowCutSlope);
    reset();
}

void RackEngine::reset() {
    for (auto& slot : slots_) {
        std::fill(slot.dryDelayL.begin(), slot.dryDelayL.end(), 0.0f);
        std::fill(slot.dryDelayR.begin(), slot.dryDelayR.end(), 0.0f);
        slot.delayWritePos = 0;
        slot.inPeakL = slot.inPeakR = 0.0f;
        slot.outPeakL = slot.outPeakR = 0.0f;
        slot.inGain.reset(dbToGain(slot.params.inputGainDb));
        slot.outGain.reset(dbToGain(slot.params.outputGainDb));
        slot.mix.reset(std::clamp(slot.params.mix, 0.0f, 1.0f));
        slot.activeWet.reset((slot.params.active && !slot.params.bypassed) ? 1.0f : 0.0f);
    }

    for (auto& b : hpL_) b.reset();
    for (auto& b : hpR_) b.reset();
    std::fill(limDelayL_.begin(), limDelayL_.end(), 0.0f);
    std::fill(limDelayR_.begin(), limDelayR_.end(), 0.0f);
    limWritePos_ = 0;
    limEnv_ = 0.0f;
    limGain_ = 1.0f;
    limReductionDb_ = 0.0f;
    masterInPeakL_ = masterInPeakR_ = 0.0f;
    masterOutPeakL_ = masterOutPeakR_ = 0.0f;
    scopeRing_.fill(0.0f);
    scopeWritePos_.store(0, std::memory_order_relaxed);

    const bool lcOn = globalParams_.lowCutEnabled && globalParams_.lowCutFreqHz > 20.5f;
    lowCutMix_.reset(lcOn ? 1.0f : 0.0f);
    limiterBlend_.reset(globalParams_.limiterEnabled ? 1.0f : 0.0f);
    masterGain_.reset(dbToGain(globalParams_.masterOutputDb));
}

void RackEngine::setGlobalParams(const RackGlobalParams& params) {
    const bool slopeChanged = (params.lowCutSlope != lastFilterSlope_);
    const bool freqChanged = (std::abs(params.lowCutFreqHz - lastFilterFreq_) > 0.05);
    globalParams_ = params;

    if (slopeChanged || freqChanged) {
        updateLowCutCoefficients(params.lowCutFreqHz, params.lowCutSlope);
        if (slopeChanged) {
            // Réinitialise les biquads nouvellement activés pour éviter les transitoires
            for (auto& b : hpL_) b.reset();
            for (auto& b : hpR_) b.reset();
        }
    }

    const bool lcOn = params.lowCutEnabled && params.lowCutFreqHz > 20.5f;
    lowCutMix_.setTarget(lcOn ? 1.0f : 0.0f);
    limiterBlend_.setTarget(params.limiterEnabled ? 1.0f : 0.0f);
    masterGain_.setTarget(dbToGain(std::clamp(params.masterOutputDb, -48.0f, 18.0f)));
}

void RackEngine::setSlotParams(int slotIndex, const RackSlotParams& params) {
    if (slotIndex < 0 || slotIndex >= kMaxSlots) return;
    auto& slot = slots_[slotIndex];
    slot.params = params;
    slot.inGain.setTarget(dbToGain(std::clamp(params.inputGainDb, -24.0f, 24.0f)));
    slot.outGain.setTarget(dbToGain(std::clamp(params.outputGainDb, -24.0f, 24.0f)));
    slot.mix.setTarget(std::clamp(params.mix, 0.0f, 1.0f));
    slot.activeWet.setTarget((params.active && !params.bypassed) ? 1.0f : 0.0f);
}

void RackEngine::setSlotOrder(const std::array<int, kMaxSlots>& order) {
    slotOrder_ = order;
}

int RackEngine::getTotalLatencySamples() const noexcept {
    int total = 0;
    for (int i = 0; i < kMaxSlots; ++i) {
        const int idx = slotOrder_[i];
        if (idx >= 0 && idx < kMaxSlots) {
            const auto& s = slots_[idx].params;
            if (s.active && !s.bypassed) {
                total += std::clamp(s.latencySamples, 0, kMaxSlotLatency);
            }
        }
    }
    if (globalParams_.limiterEnabled) {
        total += limLookaheadSamples_;
    }
    return total;
}

void RackEngine::updateLowCutCoefficients(double freqHz, LowCutSlope slope) noexcept {
    const int count = slopeToBiquadCount(slope);
    const int order = count * 2;
    for (int k = 0; k < count; ++k) {
        const double angle = kPi * (2.0 * k + 1.0) / (2.0 * order);
        const double q = 1.0 / (2.0 * std::cos(angle));
        hpL_[k].setHighPass(sampleRate_, freqHz, q);
        hpR_[k].setHighPass(sampleRate_, freqHz, q);
    }
    activeBiquadCount_ = count;
    lastFilterFreq_ = freqHz;
    lastFilterSlope_ = slope;
}

void RackEngine::sanitizeBuffer(float* buf, int numSamples) noexcept {
    if (!buf) return;
    for (int i = 0; i < numSamples; ++i) {
        buf[i] = sanitizeSample(buf[i]);
    }
}

void RackEngine::process(float* left, float* right, int numSamples,
                         SlotProcessFn slotCallback, void* userData) {
    if (!left || numSamples <= 0) return;

    // Traiter par sous-blocs si l'hôte envoie plus que maxBlockSize_
    int offset = 0;
    while (offset < numSamples) {
        const int n = std::min(numSamples - offset, maxBlockSize_);
        float* bufL = left + offset;
        float* bufR = right ? (right + offset) : nullptr;

        sanitizeBuffer(bufL, n);
        if (bufR) sanitizeBuffer(bufR, n);

        // 1. Chaînage série des slots selon slotOrder_
        for (int orderPos = 0; orderPos < kMaxSlots; ++orderPos) {
            const int slotIdx = slotOrder_[orderPos];
            if (slotIdx < 0 || slotIdx >= kMaxSlots) continue;

            auto& slot = slots_[slotIdx];
            const bool needSlotWork = slot.params.active || slot.activeWet.remaining > 0 || slot.activeWet.current > 1.0e-4f;
            if (!needSlotWork) {
                slot.inPeakL *= std::pow(peakDecay_, static_cast<float>(n));
                slot.inPeakR *= std::pow(peakDecay_, static_cast<float>(n));
                slot.outPeakL *= std::pow(peakDecay_, static_cast<float>(n));
                slot.outPeakR *= std::pow(peakDecay_, static_cast<float>(n));
                continue;
            }

            // Capturer le signal d'entrée (dry) et appliquer le gain d'entrée vers wetBuf
            const int delayCap = static_cast<int>(slot.dryDelayL.size());
            const int lat = std::clamp(slot.params.latencySamples, 0, kMaxSlotLatency);

            float peakInL = 0.0f, peakInR = 0.0f;
            for (int i = 0; i < n; ++i) {
                const float inL = bufL[i];
                const float inR = bufR ? bufR[i] : inL;
                peakInL = std::max(peakInL, std::abs(inL));
                peakInR = std::max(peakInR, std::abs(inR));

                // Stocker le dry dans l'anneau de compensation de latence
                if (delayCap > 0) {
                    slot.dryDelayL[slot.delayWritePos] = inL;
                    slot.dryDelayR[slot.delayWritePos] = inR;
                    int readPos = slot.delayWritePos - lat;
                    if (readPos < 0) readPos += delayCap;
                    dryBufL_[i] = slot.dryDelayL[readPos];
                    dryBufR_[i] = slot.dryDelayR[readPos];
                    slot.delayWritePos = (slot.delayWritePos + 1) % delayCap;
                } else {
                    dryBufL_[i] = inL;
                    dryBufR_[i] = inR;
                }

                const float gIn = slot.inGain.next();
                wetBufL_[i] = inL * gIn;
                wetBufR_[i] = inR * gIn;
            }

            slot.inPeakL = std::max(peakInL, slot.inPeakL * std::pow(peakDecay_, static_cast<float>(n)));
            slot.inPeakR = std::max(peakInR, slot.inPeakR * std::pow(peakDecay_, static_cast<float>(n)));

            // Appel du plugin hébergé sur wetBuf (si actif et callback présent)
            if (slot.params.active && slotCallback != nullptr) {
                slotCallback(userData, slotIdx, wetBufL_.data(), wetBufR_.data(), n);
                sanitizeBuffer(wetBufL_.data(), n);
                sanitizeBuffer(wetBufR_.data(), n);
            }

            // Mix Dry/Wet + Output Gain + Crossfade Bypass sans clic
            float peakOutL = 0.0f, peakOutR = 0.0f;
            for (int i = 0; i < n; ++i) {
                const float gOut = slot.outGain.next();
                const float mixAmt = slot.mix.next();
                const float activeAmt = slot.activeWet.next();

                const float wL = wetBufL_[i] * gOut;
                const float wR = wetBufR_[i] * gOut;

                // Signal mixé du module (dry compensé <-> wet)
                const float moduleL = dryBufL_[i] * (1.0f - mixAmt) + wL * mixAmt;
                const float moduleR = dryBufR_[i] * (1.0f - mixAmt) + wR * mixAmt;

                // Crossfade propre avec le bypass (dry aligné)
                const float outL = dryBufL_[i] * (1.0f - activeAmt) + moduleL * activeAmt;
                const float outR = dryBufR_[i] * (1.0f - activeAmt) + moduleR * activeAmt;

                bufL[i] = outL;
                if (bufR) bufR[i] = outR;

                peakOutL = std::max(peakOutL, std::abs(outL));
                peakOutR = std::max(peakOutR, std::abs(outR));
            }

            slot.outPeakL = std::max(peakOutL, slot.outPeakL * std::pow(peakDecay_, static_cast<float>(n)));
            slot.outPeakR = std::max(peakOutR, slot.outPeakR * std::pow(peakDecay_, static_cast<float>(n)));
        }

        // 2. Coupe-bas global (Low Cut 12/24/48/96 dB/oct)
        const int bqCount = activeBiquadCount_;
        for (int i = 0; i < n; ++i) {
            const float inL = bufL[i];
            const float inR = bufR ? bufR[i] : inL;
            const float lcMix = lowCutMix_.next();

            if (lcMix > 1.0e-5f || lowCutMix_.remaining > 0) {
                float fL = inL;
                float fR = inR;
                for (int b = 0; b < bqCount; ++b) {
                    fL = hpL_[b].processSample(fL);
                    fR = hpR_[b].processSample(fR);
                }
                bufL[i] = sanitizeSample(inL * (1.0f - lcMix) + fL * lcMix);
                if (bufR) bufR[i] = sanitizeSample(inR * (1.0f - lcMix) + fR * lcMix);
            }
        }

        // 3. Master Output Gain + Limiteur Brickwall de protection en sortie générale
        const float ceiling = dbToGain(std::clamp(globalParams_.limiterCeilingDb, -6.0f, -0.1f));
        const int limCap = static_cast<int>(limDelayL_.size());
        float mInL = 0.0f, mInR = 0.0f;
        float mOutL = 0.0f, mOutR = 0.0f;
        float maxGr = 0.0f;

        int scopePos = scopeWritePos_.load(std::memory_order_relaxed);

        for (int i = 0; i < n; ++i) {
            const float preL = bufL[i];
            const float preR = bufR ? bufR[i] : preL;
            mInL = std::max(mInL, std::abs(preL));
            mInR = std::max(mInR, std::abs(preR));

            const float mg = masterGain_.next();
            const float scaledL = preL * mg;
            const float scaledR = preR * mg;

            const float limBlend = limiterBlend_.next();
            float outL = scaledL;
            float outR = scaledR;

            if (limCap > 0 && (limBlend > 1.0e-5f || limiterBlend_.remaining > 0)) {
                // Écrire dans la ligne à retard lookahead
                limDelayL_[limWritePos_] = scaledL;
                limDelayR_[limWritePos_] = scaledR;
                int readPos = limWritePos_ - limLookaheadSamples_;
                if (readPos < 0) readPos += limCap;

                const float delL = limDelayL_[readPos];
                const float delR = limDelayR_[readPos];
                limWritePos_ = (limWritePos_ + 1) % limCap;

                // Détection crête anticipée (lookahead) sur le signal d'entrée courant + retardé
                const float detPeak = std::max({ std::abs(scaledL), std::abs(scaledR), std::abs(delL), std::abs(delR) });
                if (detPeak > limEnv_) {
                    limEnv_ = limAttackCoeff_ * limEnv_ + (1.0f - limAttackCoeff_) * detPeak;
                    if (detPeak > limEnv_) limEnv_ = detPeak; // capture instantanée de crête
                } else {
                    limEnv_ = limReleaseCoeff_ * limEnv_ + (1.0f - limReleaseCoeff_) * detPeak;
                }

                const float targetGain = (limEnv_ > ceiling && limEnv_ > 1.0e-6f) ? (ceiling / limEnv_) : 1.0f;
                if (targetGain < limGain_) {
                    limGain_ = targetGain; // attaque immédiate contre le clipping
                } else {
                    limGain_ = limReleaseCoeff_ * limGain_ + (1.0f - limReleaseCoeff_) * targetGain;
                }

                float limitedL = delL * limGain_;
                float limitedR = delR * limGain_;

                // Garde-fou brickwall absolu en fin de chaîne (anti-saturation garantie)
                limitedL = std::clamp(limitedL, -ceiling, ceiling);
                limitedR = std::clamp(limitedR, -ceiling, ceiling);

                outL = delL * (1.0f - limBlend) + limitedL * limBlend;
                outR = delR * (1.0f - limBlend) + limitedR * limBlend;

                const float grDb = -gainToDb(std::max(1.0e-4f, limGain_)) * limBlend;
                if (grDb > maxGr) maxGr = grDb;
            } else if (limCap > 0) {
                // Même si le limiteur est désactivé, garder l'anneau à jour pour zéro clic à la réactivation
                limDelayL_[limWritePos_] = scaledL;
                limDelayR_[limWritePos_] = scaledR;
                limWritePos_ = (limWritePos_ + 1) % limCap;
                limGain_ = 1.0f;
                limEnv_ = 0.0f;
            }

            outL = sanitizeSample(outL);
            outR = sanitizeSample(outR);

            bufL[i] = outL;
            if (bufR) bufR[i] = outR;

            mOutL = std::max(mOutL, std::abs(outL));
            mOutR = std::max(mOutR, std::abs(outR));

            scopeRing_[scopePos] = 0.5f * (outL + outR);
            scopePos = (scopePos + 1) % kScopeSize;
        }

        scopeWritePos_.store(scopePos, std::memory_order_release);

        const float dec = std::pow(peakDecay_, static_cast<float>(n));
        masterInPeakL_ = std::max(mInL, masterInPeakL_ * dec);
        masterInPeakR_ = std::max(mInR, masterInPeakR_ * dec);
        masterOutPeakL_ = std::max(mOutL, masterOutPeakL_ * dec);
        masterOutPeakR_ = std::max(mOutR, masterOutPeakR_ * dec);
        limReductionDb_ = std::max(maxGr, limReductionDb_ * dec);

        offset += n;
    }
}

RackTelemetry RackEngine::getTelemetry() const noexcept {
    RackTelemetry t{};
    for (int i = 0; i < kMaxSlots; ++i) {
        t.slots[i].inPeakL = slots_[i].inPeakL;
        t.slots[i].inPeakR = slots_[i].inPeakR;
        t.slots[i].outPeakL = slots_[i].outPeakL;
        t.slots[i].outPeakR = slots_[i].outPeakR;
    }
    t.masterInPeakL = masterInPeakL_;
    t.masterInPeakR = masterInPeakR_;
    t.masterOutPeakL = masterOutPeakL_;
    t.masterOutPeakR = masterOutPeakR_;
    t.limiterGainReductionDb = limReductionDb_;
    return t;
}

void RackEngine::copyScopeData(float* dest, int numSamples) const noexcept {
    if (!dest || numSamples <= 0) return;
    const int n = std::min(numSamples, kScopeSize);
    const int wp = scopeWritePos_.load(std::memory_order_acquire);
    int idx = wp - n;
    if (idx < 0) idx += kScopeSize;
    for (int i = 0; i < n; ++i) {
        dest[i] = scopeRing_[(idx + i) % kScopeSize];
    }
}

} // namespace rla
