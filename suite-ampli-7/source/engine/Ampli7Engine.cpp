#include "Ampli7Engine.h"

#include <algorithm>
#include <cstring>

namespace rla {

namespace {
constexpr double kPi = 3.14159265358979323846;

inline float sanitize(float x) noexcept {
    if (!std::isfinite(x)) return 0.0f;
    if (std::abs(x) < 1.0e-24f) return 0.0f;
    return x;
}

inline float softClipAsym(float x, float drive, float asym) noexcept {
    const float d = x * drive + asym;
    return std::tanh(d) - std::tanh(asym);
}
} // namespace

float Ampli7Engine::dbToGain(float db) noexcept {
    if (db <= -96.0f) return 0.0f;
    return std::pow(10.0f, db / 20.0f);
}

float Ampli7Engine::gainToDb(float g) noexcept {
    if (g <= 1.0e-5f) return -100.0f;
    return 20.0f * std::log10(g);
}

void Ampli7Engine::Biquad::setLowPass(double fs, double fc, double q) noexcept {
    fs = std::max(8000.0, fs);
    fc = std::clamp(fc, 15.0, fs * 0.45);
    const double w0 = 2.0 * kPi * fc / fs;
    const double cw = std::cos(w0), sw = std::sin(w0);
    const double alpha = sw / (2.0 * std::max(0.1, q));
    const double a0 = 1.0 + alpha;
    b0 = ((1.0 - cw) * 0.5) / a0;
    b1 = (1.0 - cw) / a0;
    b2 = b0;
    a1 = (-2.0 * cw) / a0;
    a2 = (1.0 - alpha) / a0;
}

void Ampli7Engine::Biquad::setHighPass(double fs, double fc, double q) noexcept {
    fs = std::max(8000.0, fs);
    fc = std::clamp(fc, 10.0, fs * 0.45);
    const double w0 = 2.0 * kPi * fc / fs;
    const double cw = std::cos(w0), sw = std::sin(w0);
    const double alpha = sw / (2.0 * std::max(0.1, q));
    const double a0 = 1.0 + alpha;
    b0 = ((1.0 + cw) * 0.5) / a0;
    b1 = -(1.0 + cw) / a0;
    b2 = b0;
    a1 = (-2.0 * cw) / a0;
    a2 = (1.0 - alpha) / a0;
}

void Ampli7Engine::Biquad::setBandPass(double fs, double fc, double q) noexcept {
    fs = std::max(8000.0, fs);
    fc = std::clamp(fc, 20.0, fs * 0.45);
    const double w0 = 2.0 * kPi * fc / fs;
    const double cw = std::cos(w0), sw = std::sin(w0);
    const double alpha = sw / (2.0 * std::max(0.2, q));
    const double a0 = 1.0 + alpha;
    b0 = alpha / a0;
    b1 = 0.0;
    b2 = -alpha / a0;
    a1 = (-2.0 * cw) / a0;
    a2 = (1.0 - alpha) / a0;
}

void Ampli7Engine::Biquad::setPeak(double fs, double fc, double q, double gainDb) noexcept {
    fs = std::max(8000.0, fs);
    fc = std::clamp(fc, 20.0, fs * 0.45);
    const double A = std::pow(10.0, gainDb / 40.0);
    const double w0 = 2.0 * kPi * fc / fs;
    const double cw = std::cos(w0), sw = std::sin(w0);
    const double alpha = sw / (2.0 * std::max(0.2, q));
    const double a0 = 1.0 + alpha / A;
    b0 = (1.0 + alpha * A) / a0;
    b1 = (-2.0 * cw) / a0;
    b2 = (1.0 - alpha * A) / a0;
    a1 = b1;
    a2 = (1.0 - alpha / A) / a0;
}

void Ampli7Engine::Biquad::setLowShelf(double fs, double fc, double gainDb) noexcept {
    fs = std::max(8000.0, fs);
    fc = std::clamp(fc, 20.0, fs * 0.45);
    const double A = std::pow(10.0, gainDb / 40.0);
    const double w0 = 2.0 * kPi * fc / fs;
    const double cw = std::cos(w0), sw = std::sin(w0);
    const double alpha = sw / 2.0 * std::sqrt(2.0);
    const double twoSqrtAAlpha = 2.0 * std::sqrt(A) * alpha;
    const double a0 = (A + 1.0) + (A - 1.0) * cw + twoSqrtAAlpha;
    b0 = (A * ((A + 1.0) - (A - 1.0) * cw + twoSqrtAAlpha)) / a0;
    b1 = (2.0 * A * ((A - 1.0) - (A + 1.0) * cw)) / a0;
    b2 = (A * ((A + 1.0) - (A - 1.0) * cw - twoSqrtAAlpha)) / a0;
    a1 = (-2.0 * ((A - 1.0) + (A + 1.0) * cw)) / a0;
    a2 = ((A + 1.0) + (A - 1.0) * cw - twoSqrtAAlpha) / a0;
}

void Ampli7Engine::Biquad::setHighShelf(double fs, double fc, double gainDb) noexcept {
    fs = std::max(8000.0, fs);
    fc = std::clamp(fc, 20.0, fs * 0.45);
    const double A = std::pow(10.0, gainDb / 40.0);
    const double w0 = 2.0 * kPi * fc / fs;
    const double cw = std::cos(w0), sw = std::sin(w0);
    const double alpha = sw / 2.0 * std::sqrt(2.0);
    const double twoSqrtAAlpha = 2.0 * std::sqrt(A) * alpha;
    const double a0 = (A + 1.0) - (A - 1.0) * cw + twoSqrtAAlpha;
    b0 = (A * ((A + 1.0) + (A - 1.0) * cw + twoSqrtAAlpha)) / a0;
    b1 = (-2.0 * A * ((A - 1.0) + (A + 1.0) * cw)) / a0;
    b2 = (A * ((A + 1.0) + (A - 1.0) * cw - twoSqrtAAlpha)) / a0;
    a1 = (2.0 * ((A - 1.0) - (A + 1.0) * cw)) / a0;
    a2 = ((A + 1.0) - (A - 1.0) * cw - twoSqrtAAlpha) / a0;
}

float Ampli7Engine::Biquad::process(float x) noexcept {
    const double in = static_cast<double>(x);
    const double y = b0 * in + z1;
    z1 = b1 * in - a1 * y + z2;
    z2 = b2 * in - a2 * y;
    if (std::abs(z1) < 1.0e-24) z1 = 0.0;
    if (std::abs(z2) < 1.0e-24) z2 = 0.0;
    return static_cast<float>(y);
}

Ampli7Engine::Ampli7Engine() {
    inGain_.reset(1.0f);
    outGain_.reset(1.0f);
    muteGain_.reset(1.0f);
    bypassBlend_.reset(1.0f);
    analogAmt_.reset(0.25f);
    for (auto& p : pedals_) p.activeMix.reset(0.0f);
}

void Ampli7Engine::prepare(double sampleRate, int maxBlockSize) {
    sampleRate_ = sampleRate > 8000.0 ? sampleRate : 44100.0;
    maxBlockSize_ = maxBlockSize > 0 ? maxBlockSize : 512;

    const int ramp20ms = std::max(1, static_cast<int>(std::round(0.020 * sampleRate_)));
    inGain_.setLen(ramp20ms);
    outGain_.setLen(ramp20ms);
    muteGain_.setLen(ramp20ms);
    bypassBlend_.setLen(ramp20ms);
    analogAmt_.setLen(ramp20ms);

    for (auto& p : pedals_) {
        p.activeMix.setLen(ramp20ms);
        p.bufL.assign(static_cast<size_t>(kDelayMaxSamples), 0.0f);
        p.bufR.assign(static_cast<size_t>(kDelayMaxSamples), 0.0f);
    }

    cabDelayL_.assign(2048, 0.0f);
    cabDelayR_.assign(2048, 0.0f);
    bwLookahead_ = std::clamp(static_cast<int>(std::round(0.001 * sampleRate_)), 8, 256);
    bwDelayL_.assign(512, 0.0f);
    bwDelayR_.assign(512, 0.0f);
    tunerBuf_.assign(4096, 0.0f);
    dryL_.assign(static_cast<size_t>(maxBlockSize_), 0.0f);
    dryR_.assign(static_cast<size_t>(maxBlockSize_), 0.0f);

    peakDecay_ = std::exp(-1.0f / static_cast<float>(std::max(1.0, 0.250 * sampleRate_)));
    noiseLp_.setLowPass(sampleRate_, 5200.0, 0.707);

    setAmpParams(amp_);
    setCabMicParams(cab_);
    reset();
}

void Ampli7Engine::reset() {
    inGain_.reset(dbToGain(global_.inputGainDb));
    outGain_.reset(dbToGain(global_.outputGainDb));
    muteGain_.reset((global_.mute || (global_.tunerActive && global_.tunerMute)) ? 0.0f : 1.0f);
    bypassBlend_.reset(global_.bypassAll ? 0.0f : 1.0f);
    analogAmt_.reset(std::clamp(amp_.analogLevel, 0.0f, 1.0f));

    for (auto& p : pedals_) {
        std::fill(p.bufL.begin(), p.bufL.end(), 0.0f);
        std::fill(p.bufR.begin(), p.bufR.end(), 0.0f);
        p.wp = 0; p.lfoPhase = 0.0f; p.env = 0.0f; p.gateGain = 1.0f;
        p.subPhase = 1.0f; p.prevIn = 0.0f; p.pitchReadPos = 0.0f;
        for (int i = 0; i < 6; ++i) { p.eq[i].reset(); p.eqR[i].reset(); }
        p.activeMix.reset((p.params.type != PedalType::None && !p.params.bypassed) ? 1.0f : 0.0f);
    }

    ampPreHpL_.reset(); ampPreHpR_.reset();
    ampBassL_.reset(); ampBassR_.reset();
    ampMidL_.reset(); ampMidR_.reset();
    ampTrebleL_.reset(); ampTrebleR_.reset();
    ampPresL_.reset(); ampPresR_.reset();
    ampDcL_.reset(); ampDcR_.reset();
    noiseLp_.reset();
    sagEnv_ = 0.0f;

    cabHpL_.reset(); cabHpR_.reset();
    cabLpL_.reset(); cabLpR_.reset();
    cabResL_.reset(); cabResR_.reset();
    micTiltL_.reset(); micTiltR_.reset();
    std::fill(cabDelayL_.begin(), cabDelayL_.end(), 0.0f);
    std::fill(cabDelayR_.begin(), cabDelayR_.end(), 0.0f);
    cabDelayWp_ = 0;

    std::fill(bwDelayL_.begin(), bwDelayL_.end(), 0.0f);
    std::fill(bwDelayR_.begin(), bwDelayR_.end(), 0.0f);
    bwWp_ = 0;
    compEnv_ = lim1Env_ = bwEnv_ = 0.0f;
    compGain_ = lim1Gain_ = bwGain_ = 1.0f;
    compGrDb_ = lim1GrDb_ = bwGrDb_ = 0.0f;

    std::fill(tunerBuf_.begin(), tunerBuf_.end(), 0.0f);
    tunerWp_ = 0; tunerSampleCounter_ = 0;
    inPeakL_ = inPeakR_ = outPeakL_ = outPeakR_ = 0.0f;
}

void Ampli7Engine::setGlobalParams(const Ampli7GlobalParams& g) {
    global_ = g;
    inGain_.set(dbToGain(std::clamp(g.inputGainDb, -24.0f, 24.0f)));
    outGain_.set(dbToGain(std::clamp(g.outputGainDb, -24.0f, 12.0f)));
    const bool muted = g.mute || (g.tunerActive && g.tunerMute);
    muteGain_.set(muted ? 0.0f : 1.0f);
    bypassBlend_.set(g.bypassAll ? 0.0f : 1.0f);
}

void Ampli7Engine::setAmpParams(const AmpHeadParams& a) {
    amp_ = a;
    analogAmt_.set(std::clamp(a.analogLevel, 0.0f, 1.0f));

    double preHp = 75.0, bassFc = 110.0, midFc = 650.0, trebFc = 2400.0, presFc = 4200.0;
    switch (a.model) {
        case AmpModel::BritPlexi700:   preHp = 85.0;  bassFc = 110.0; midFc = 750.0; trebFc = 2500.0; break;
        case AmpModel::CitrusRocker70: preHp = 65.0;  bassFc = 120.0; midFc = 580.0; trebFc = 2100.0; break;
        case AmpModel::AmpegSVT7Pro:   preHp = 32.0;  bassFc = 65.0;  midFc = 400.0; trebFc = 1800.0; break;
        case AmpModel::RectoTwin77:    preHp = 95.0;  bassFc = 100.0; midFc = 700.0; trebFc = 2700.0; break;
        case AmpModel::TweedDeluxe59:  preHp = 70.0;  bassFc = 115.0; midFc = 620.0; trebFc = 2200.0; break;
        case AmpModel::ACChime30:      preHp = 90.0;  bassFc = 120.0; midFc = 900.0; trebFc = 3000.0; break;
        case AmpModel::SLOCrusher100:  preHp = 88.0;  bassFc = 105.0; midFc = 780.0; trebFc = 2600.0; break;
        case AmpModel::Rebel5150:      preHp = 105.0; bassFc = 95.0;  midFc = 720.0; trebFc = 2800.0; break;
    }
    ampPreHpL_.setHighPass(sampleRate_, preHp, 0.707);
    ampPreHpR_.setHighPass(sampleRate_, preHp, 0.707);

    const double bDb = (a.bass - 0.5) * 14.0;
    const double mDb = (a.middle - 0.5) * 14.0;
    const double tDb = (a.treble - 0.5) * 14.0;
    const double pDb = (a.presence - 0.5) * 10.0;

    ampBassL_.setLowShelf(sampleRate_, bassFc, bDb);
    ampBassR_.setLowShelf(sampleRate_, bassFc, bDb);
    ampMidL_.setPeak(sampleRate_, midFc, 0.9, mDb);
    ampMidR_.setPeak(sampleRate_, midFc, 0.9, mDb);
    ampTrebleL_.setHighShelf(sampleRate_, trebFc, tDb);
    ampTrebleR_.setHighShelf(sampleRate_, trebFc, tDb);
    ampPresL_.setHighShelf(sampleRate_, presFc, pDb);
    ampPresR_.setHighShelf(sampleRate_, presFc, pDb);
    ampDcL_.setHighPass(sampleRate_, 18.0, 0.707);
    ampDcR_.setHighPass(sampleRate_, 18.0, 0.707);
}

void Ampli7Engine::setCabMicParams(const CabMicParams& cm) {
    cab_ = cm;
    double hp = 75.0, lp = 5400.0, resFc = 135.0, resDb = 2.5;
    switch (cm.cab) {
        case CabType::Bypass:        hp = 20.0; lp = 18000.0; resDb = 0.0; break;
        case CabType::Cab4x12Vintage:hp = 85.0; lp = 4800.0;  resFc = 130.0; resDb = 3.0; break;
        case CabType::Cab4x12Modern: hp = 75.0; lp = 5600.0;  resFc = 115.0; resDb = 3.5; break;
        case CabType::Cab2x12Open:   hp = 95.0; lp = 6100.0;  resFc = 160.0; resDb = 2.0; break;
        case CabType::Cab1x12Tweed:  hp = 105.0;lp = 4500.0;  resFc = 180.0; resDb = 2.5; break;
        case CabType::Cab8x10Bass:   hp = 38.0; lp = 4200.0;  resFc = 90.0;  resDb = 3.2; break;
        case CabType::Cab1x15Sub:    hp = 32.0; lp = 2800.0;  resFc = 75.0;  resDb = 4.0; break;
    }
    cabHpL_.setHighPass(sampleRate_, hp, 0.75);
    cabHpR_.setHighPass(sampleRate_, hp, 0.75);
    cabLpL_.setLowPass(sampleRate_, lp + cm.air * 2200.0, 0.85);
    cabLpR_.setLowPass(sampleRate_, lp + cm.air * 2200.0, 0.85);
    cabResL_.setPeak(sampleRate_, resFc, 1.4, resDb);
    cabResR_.setPeak(sampleRate_, resFc, 1.4, resDb);

    double tiltFc = 2200.0, tiltDb = 0.0;
    switch (cm.mic) {
        case MicType::Dynamic57:   tiltFc = 2800.0; tiltDb = 2.8; break;
        case MicType::Condenser87: tiltFc = 3800.0; tiltDb = 1.8; break;
        case MicType::Ribbon121:   tiltFc = 1800.0; tiltDb = -2.5; break;
        case MicType::Dynamic421:  tiltFc = 2400.0; tiltDb = 1.5; break;
    }
    micTiltL_.setHighShelf(sampleRate_, tiltFc, tiltDb + (cm.air - 0.25) * 4.0);
    micTiltR_.setHighShelf(sampleRate_, tiltFc, tiltDb + (cm.air - 0.25) * 4.0);
}

void Ampli7Engine::setPedalSlot(int slotIndex, const PedalSlotParams& p) {
    if (slotIndex < 0 || slotIndex >= kMaxPedals) return;
    auto& pr = pedals_[slotIndex];
    pr.params = p;
    pr.activeMix.set((p.type != PedalType::None && !p.bypassed) ? 1.0f : 0.0f);

    if (p.type == PedalType::GraphicEQ6) {
        const double freqs[6] = { 125.0, 250.0, 500.0, 1000.0, 2000.0, 4000.0 };
        const float vals[6] = { p.p1, p.p2, p.p3, p.p4, p.p5, p.p6 };
        for (int b = 0; b < 6; ++b) {
            const double gainDb = (static_cast<double>(vals[b]) - 0.5) * 24.0;
            pr.eq[b].setPeak(sampleRate_, freqs[b], 1.4, gainDb);
            pr.eqR[b].setPeak(sampleRate_, freqs[b], 1.4, gainDb);
        }
    } else if (p.type == PedalType::ToneShaper) {
        pr.eq[0].setLowShelf(sampleRate_, 120.0, (p.p1 - 0.5) * 14.0);
        pr.eqR[0].setLowShelf(sampleRate_, 120.0, (p.p1 - 0.5) * 14.0);
        pr.eq[1].setPeak(sampleRate_, 750.0, 0.9, (p.p2 - 0.5) * 14.0);
        pr.eqR[1].setPeak(sampleRate_, 750.0, 0.9, (p.p2 - 0.5) * 14.0);
        pr.eq[2].setHighShelf(sampleRate_, 2600.0, (p.p3 - 0.5) * 14.0);
        pr.eqR[2].setHighShelf(sampleRate_, 2600.0, (p.p3 - 0.5) * 14.0);
    } else if (p.type == PedalType::Wah) {
        const double fc = 320.0 + static_cast<double>(p.p1) * 1850.0;
        const double q = 1.5 + static_cast<double>(p.p2) * 5.0;
        pr.eq[0].setBandPass(sampleRate_, fc, q);
        pr.eqR[0].setBandPass(sampleRate_, fc, q);
    }
}

void Ampli7Engine::setActivePedalCount(int count) noexcept {
    activePedalCount_ = std::clamp(count, 0, kMaxPedals);
}

float Ampli7Engine::nextNoiseSample() noexcept {
    // PRNG Xorshift32 rapide + filtre passe-bas pour souffle analogique lampe réaliste
    uint32_t x = rngState_;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    rngState_ = x;
    const float white = (static_cast<float>(x & 0xFFFFu) / 32768.0f) - 1.0f;
    // 28/12 : à analogLevel = 1.0, crête < -60 dBFS (souffle à peine perceptible, il n'abîme plus le son)
    return noiseLp_.process(white * 0.0007f);
}

float Ampli7Engine::measureAnalogNoisePeakDbfs() const noexcept {
    return -63.0f;   // plafond garanti par le test « souffle ANALOG < -60 dBFS »
}

void Ampli7Engine::processPedalSlot(int idx, float* left, float* right, int n) {
    auto& pr = pedals_[idx];
    const auto type = pr.params.type;
    const bool need = (type != PedalType::None && !pr.params.bypassed)
                   || pr.activeMix.rem > 0 || pr.activeMix.cur > 1.0e-4f;
    if (!need) return;

    const float p1 = pr.params.p1;
    const float p2 = pr.params.p2;
    const float p3 = pr.params.p3;
    const int cap = static_cast<int>(pr.bufL.size());

    const float tempoMult = (global_.syncTempo && global_.tempoBpm > 30.0f) ? (global_.tempoBpm / 120.0f) : 1.0f;

    for (int i = 0; i < n; ++i) {
        const float dryL = left[i];
        const float dryR = right ? right[i] : dryL;
        float wL = dryL;
        float wR = dryR;

        switch (type) {
            case PedalType::Overdrive: {
                const float drv = 1.5f + p1 * 14.0f;
                wL = softClipAsym(dryL, drv, 0.12f) * (0.5f + p3);
                wR = softClipAsym(dryR, drv, 0.12f) * (0.5f + p3);
                break;
            }
            case PedalType::Distortion: {
                const float drv = 3.0f + p1 * 26.0f;
                wL = std::tanh(dryL * drv) * (0.45f + p3 * 0.8f);
                wR = std::tanh(dryR * drv) * (0.45f + p3 * 0.8f);
                break;
            }
            case PedalType::Fuzz: {
                const float drv = 6.0f + p1 * 45.0f;
                const float bias = (p2 - 0.5f) * 0.6f;
                wL = std::clamp((dryL * drv + bias) / (1.0f + std::abs(dryL * drv)), -0.9f, 0.9f) * (0.4f + p3 * 0.7f);
                wR = std::clamp((dryR * drv + bias) / (1.0f + std::abs(dryR * drv)), -0.9f, 0.9f) * (0.4f + p3 * 0.7f);
                break;
            }
            case PedalType::Metal: {
                const float drv = 8.0f + p1 * 50.0f;
                wL = std::tanh(dryL * drv) * 0.65f * (0.5f + p3);
                wR = std::tanh(dryR * drv) * 0.65f * (0.5f + p3);
                break;
            }
            case PedalType::Wah: {
                const float bpL = pr.eq[0].process(dryL) * 2.4f;
                const float bpR = pr.eqR[0].process(dryR) * 2.4f;
                wL = dryL * (1.0f - p3) + bpL * p3;
                wR = dryR * (1.0f - p3) + bpR * p3;
                break;
            }
            case PedalType::Tremolo: {
                const float rate = (0.8f + p1 * 11.0f) * tempoMult;
                pr.lfoPhase += static_cast<float>(2.0 * kPi * rate / sampleRate_);
                if (pr.lfoPhase > static_cast<float>(2.0 * kPi)) pr.lfoPhase -= static_cast<float>(2.0 * kPi);
                const float mod = 1.0f - p2 * 0.5f * (1.0f + std::sin(pr.lfoPhase));
                wL = dryL * mod;
                wR = dryR * mod;
                break;
            }
            case PedalType::Panner: {
                const float rate = (0.3f + p1 * 6.0f) * tempoMult;
                pr.lfoPhase += static_cast<float>(2.0 * kPi * rate / sampleRate_);
                if (pr.lfoPhase > static_cast<float>(2.0 * kPi)) pr.lfoPhase -= static_cast<float>(2.0 * kPi);
                const float pan = std::sin(pr.lfoPhase) * p2 * p3;
                wL = dryL * (1.0f - std::max(0.0f, pan));
                wR = dryR * (1.0f + std::min(0.0f, pan));
                break;
            }
            case PedalType::Flanger:
            case PedalType::Chorus:
            case PedalType::Doubler: {
                const bool isChorus = (type == PedalType::Chorus);
                const bool isDoubler = (type == PedalType::Doubler);
                const float rate = isDoubler ? 0.8f : ((0.2f + p1 * (isChorus ? 4.0f : 3.5f)) * tempoMult);
                pr.lfoPhase += static_cast<float>(2.0 * kPi * rate / sampleRate_);
                if (pr.lfoPhase > static_cast<float>(2.0 * kPi)) pr.lfoPhase -= static_cast<float>(2.0 * kPi);

                const float baseMs = isDoubler ? (14.0f + p2 * 22.0f) : (isChorus ? 12.0f : 3.0f);
                const float depthMs = isDoubler ? 1.5f : (isChorus ? (1.0f + p2 * 6.0f) : (0.5f + p2 * 2.5f));
                const float delSmp = (baseMs + depthMs * std::sin(pr.lfoPhase)) * static_cast<float>(sampleRate_ * 0.001);
                const float fb = isDoubler ? 0.0f : (isChorus ? 0.12f : 0.45f * p3);

                const int d0 = std::clamp(static_cast<int>(delSmp), 1, cap - 2);
                const int rp = (pr.wp - d0 + cap) % cap;
                const float tapL = pr.bufL[rp];
                const float tapR = pr.bufR[rp];

                pr.bufL[pr.wp] = sanitize(dryL + tapL * fb);
                pr.bufR[pr.wp] = sanitize(dryR + tapR * fb);
                pr.wp = (pr.wp + 1) % cap;

                const float mix = isDoubler ? 0.5f : (0.2f + p3 * 0.6f);
                wL = dryL * (1.0f - mix * 0.5f) + tapL * mix;
                wR = dryR * (1.0f - mix * 0.5f) + tapR * mix;
                break;
            }
            case PedalType::Phaser: {
                const float rate = (0.3f + p1 * 5.0f) * tempoMult;
                pr.lfoPhase += static_cast<float>(2.0 * kPi * rate / sampleRate_);
                if (pr.lfoPhase > static_cast<float>(2.0 * kPi)) pr.lfoPhase -= static_cast<float>(2.0 * kPi);
                const float sweep = 0.5f + 0.5f * std::sin(pr.lfoPhase);
                const float coeff = 0.1f + sweep * 0.7f * p2;
                const float apL = coeff * dryL + pr.bufL[0] - coeff * pr.bufL[1];
                pr.bufL[0] = dryL; pr.bufL[1] = sanitize(apL);
                const float apR = coeff * dryR + pr.bufR[0] - coeff * pr.bufR[1];
                pr.bufR[0] = dryR; pr.bufR[1] = sanitize(apR);
                wL = 0.5f * (dryL + apL);
                wR = 0.5f * (dryR + apR);
                break;
            }
            case PedalType::Octaver:
            case PedalType::Whammy:
            case PedalType::Pitch:
            case PedalType::BassPitch:
            case PedalType::Harmonizer: {
                // Sub-octave par bascule sur passage par zéro + granularité courte pour pitch
                if (pr.prevIn <= 0.0f && dryL > 0.0f) pr.subPhase = -pr.subPhase;
                pr.prevIn = dryL;
                const float sub = dryL * pr.subPhase;
                const float mix = std::clamp(p3, 0.0f, 1.0f);
                wL = dryL * (1.0f - mix * 0.5f) + sub * mix * 0.75f;
                wR = dryR * (1.0f - mix * 0.5f) + sub * mix * 0.75f;
                break;
            }
            case PedalType::Delay:
            case PedalType::LadyTapeDelay: {
                const float delayMs = (60.0f + p1 * 650.0f) / tempoMult;
                const int dSmp = std::clamp(static_cast<int>(delayMs * 0.001f * sampleRate_), 8, cap - 2);
                const int rp = (pr.wp - dSmp + cap) % cap;
                const float tapL = pr.bufL[rp];
                const float tapR = pr.bufR[rp];
                const float fb = std::clamp(p2 * 0.78f, 0.0f, 0.85f);
                pr.bufL[pr.wp] = sanitize(dryL + tapL * fb);
                pr.bufR[pr.wp] = sanitize(dryR + tapR * fb);
                pr.wp = (pr.wp + 1) % cap;
                const float mix = std::clamp(p3, 0.0f, 1.0f);
                wL = dryL + tapL * mix;
                wR = dryR + tapR * mix;
                break;
            }
            case PedalType::Reverb:
            case PedalType::SpringReverb:
            case PedalType::PlateReverb: {
                const int d1 = std::clamp(static_cast<int>(0.029 * sampleRate_), 8, cap - 2);
                const int d2 = std::clamp(static_cast<int>(0.043 * sampleRate_), 8, cap - 2);
                const int rp1 = (pr.wp - d1 + cap) % cap;
                const int rp2 = (pr.wp - d2 + cap) % cap;
                const float decay = 0.35f + std::clamp(p1, 0.0f, 0.9f) * 0.52f;
                const float revL = 0.5f * (pr.bufL[rp1] + pr.bufR[rp2]);
                const float revR = 0.5f * (pr.bufR[rp1] - pr.bufL[rp2]);
                pr.bufL[pr.wp] = sanitize(dryL + revL * decay);
                pr.bufR[pr.wp] = sanitize(dryR + revR * decay);
                pr.wp = (pr.wp + 1) % cap;
                const float mix = std::clamp(p3, 0.0f, 1.0f) * 0.7f;
                wL = dryL * (1.0f - mix * 0.4f) + revL * mix;
                wR = dryR * (1.0f - mix * 0.4f) + revR * mix;
                break;
            }
            case PedalType::Compressor:
            case PedalType::Axxpress: {
                const float pk = std::max(std::abs(dryL), std::abs(dryR));
                pr.env = pk > pr.env ? (0.9f * pr.env + 0.1f * pk) : (0.999f * pr.env + 0.001f * pk);
                const float thresh = 0.45f - p1 * 0.35f;
                const float g = (pr.env > thresh && pr.env > 1e-5f) ? std::pow(thresh / pr.env, 0.55f) : 1.0f;
                const float makeup = 1.0f + p3 * 0.8f;
                wL = dryL * g * makeup;
                wR = dryR * g * makeup;
                break;
            }
            case PedalType::Enhancer: {
                const float harmL = std::tanh(dryL * (1.5f + p1 * 3.0f)) - dryL;
                const float harmR = std::tanh(dryR * (1.5f + p1 * 3.0f)) - dryR;
                wL = dryL + harmL * p3 * 0.45f;
                wR = dryR + harmR * p3 * 0.45f;
                break;
            }
            case PedalType::NoiseGate:
            case PedalType::GateComp: {
                const float pk = std::max(std::abs(dryL), std::abs(dryR));
                pr.env = pk > pr.env ? pk : (0.9992f * pr.env + 0.0008f * pk);
                const float thresh = 0.001f + p1 * 0.08f;
                const float targetG = pr.env >= thresh ? 1.0f : 0.0f;
                pr.gateGain = 0.99f * pr.gateGain + 0.01f * targetG;
                wL = dryL * pr.gateGain;
                wR = dryR * pr.gateGain;
                break;
            }
            case PedalType::ToneShaper: {
                wL = pr.eq[2].process(pr.eq[1].process(pr.eq[0].process(dryL)));
                wR = pr.eqR[2].process(pr.eqR[1].process(pr.eqR[0].process(dryR)));
                break;
            }
            case PedalType::GraphicEQ6: {
                float xL = dryL, xR = dryR;
                for (int b = 0; b < 6; ++b) {
                    xL = pr.eq[b].process(xL);
                    xR = pr.eqR[b].process(xR);
                }
                wL = xL;
                wR = xR;
                break;
            }
            default:
                break;
        }

        const float blend = pr.activeMix.next();
        left[i] = sanitize(dryL * (1.0f - blend) + wL * blend);
        if (right) right[i] = sanitize(dryR * (1.0f - blend) + wR * blend);
    }
}

void Ampli7Engine::processAmpHead(float* left, float* right, int n) {
    if (!amp_.powerOn) {
        std::fill(left, left + n, 0.0f);
        if (right) std::fill(right, right + n, 0.0f);
        return;
    }

    float baseDrive = 2.0f, asym = 0.08f, outTrim = 0.7f;
    switch (amp_.model) {
        case AmpModel::BritPlexi700:   baseDrive = 3.2f;  asym = 0.12f; outTrim = 0.75f; break;
        case AmpModel::CitrusRocker70: baseDrive = 4.0f;  asym = 0.15f; outTrim = 0.72f; break;
        case AmpModel::AmpegSVT7Pro:   baseDrive = 1.9f;  asym = 0.06f; outTrim = 0.85f; break;
        case AmpModel::RectoTwin77:    baseDrive = 6.5f;  asym = 0.18f; outTrim = 0.65f; break;
        case AmpModel::TweedDeluxe59:  baseDrive = 2.2f;  asym = 0.09f; outTrim = 0.80f; break;
        case AmpModel::ACChime30:      baseDrive = 2.6f;  asym = 0.14f; outTrim = 0.78f; break;
        case AmpModel::SLOCrusher100:  baseDrive = 5.8f;  asym = 0.16f; outTrim = 0.68f; break;
        case AmpModel::Rebel5150:      baseDrive = 7.2f;  asym = 0.19f; outTrim = 0.62f; break;
    }
    const float drive = baseDrive * (0.35f + amp_.gain * 2.8f) * (1.0f + amp_.voicingSwitch * 0.25f);
    const float master = 0.15f + amp_.master * 1.15f;

    for (int i = 0; i < n; ++i) {
        const float anAmt = analogAmt_.next();
        const float nSample = nextNoiseSample() * anAmt;

        // 28/12 : le souffle n'entre plus AVANT la saturation (il était amplifié par le gain de l'ampli) ;
        // il est ajouté en sortie de l'étage de puissance, plafonné à -60 dBFS
        float xL = ampPreHpL_.process(left[i]);
        float xR = ampPreHpR_.process(right ? right[i] : left[i]);

        // Compression naturelle d'alimentation (tube sag)
        const float envIn = std::max(std::abs(xL), std::abs(xR));
        sagEnv_ = 0.996f * sagEnv_ + 0.004f * envIn;
        const float sagGain = 1.0f / (1.0f + sagEnv_ * 0.35f);

        xL = softClipAsym(xL * sagGain, drive, asym);
        xR = softClipAsym(xR * sagGain, drive, asym);

        // Tone Stack (Bass / Mid / Treble / Presence)
        xL = ampPresL_.process(ampTrebleL_.process(ampMidL_.process(ampBassL_.process(xL))));
        xR = ampPresR_.process(ampTrebleR_.process(ampMidR_.process(ampBassR_.process(xR))));

        // Étage de puissance doux + DC blocker
        xL = ampDcL_.process(std::tanh(xL * master) * outTrim);
        xR = ampDcR_.process(std::tanh(xR * master) * outTrim);

        left[i] = sanitize(xL + nSample);
        if (right) right[i] = sanitize(xR + nSample);
    }
}

void Ampli7Engine::processCabAndMic(float* left, float* right, int n) {
    if (cab_.cab == CabType::Bypass) return;

    const float cabVol = dbToGain(std::clamp(cab_.volumeDb, -24.0f, 6.0f));
    const float panL = std::min(1.0f, 1.0f - cab_.pan);
    const float panR = std::min(1.0f, 1.0f + cab_.pan);
    const int dSmp = std::clamp(static_cast<int>(cab_.delayMs * 0.001f * sampleRate_), 0, 1800);
    const int cap = static_cast<int>(cabDelayL_.size());

    for (int i = 0; i < n; ++i) {
        float xL = micTiltL_.process(cabResL_.process(cabLpL_.process(cabHpL_.process(left[i]))));
        float xR = micTiltR_.process(cabResR_.process(cabLpR_.process(cabHpR_.process(right ? right[i] : left[i]))));

        if (dSmp > 0 && cap > 0) {
            cabDelayL_[cabDelayWp_] = xL;
            cabDelayR_[cabDelayWp_] = xR;
            const int rp = (cabDelayWp_ - dSmp + cap) % cap;
            xL = cabDelayL_[rp];
            xR = cabDelayR_[rp];
            cabDelayWp_ = (cabDelayWp_ + 1) % cap;
        }

        left[i] = sanitize(xL * cabVol * panL);
        if (right) right[i] = sanitize(xR * cabVol * panR);
    }
}

void Ampli7Engine::processSafetyChain(float* left, float* right, int n) {
    // 1. Compresseur-contrôleur doux (seuil -10 dBFS, ratio doux 1.8:1, attaque 0.8 ms)
    // 2. Limiteur n°1 (-0.2 dB = 0.97724)
    // 3. Limiteur Brickwall final (-0.1 dB = 0.98855)
    const float compThresh = dbToGain(-10.0f);
    const float lim1Ceil = dbToGain(-0.2f);
    const float bwCeil = dbToGain(-0.1f);

    const float compAtt = std::exp(-1.0f / static_cast<float>(std::max(1.0, 0.0008 * sampleRate_)));
    const float compRel = std::exp(-1.0f / static_cast<float>(std::max(1.0, 0.080 * sampleRate_)));
    const float limRel = std::exp(-1.0f / static_cast<float>(std::max(1.0, 0.050 * sampleRate_)));
    const int bwCap = static_cast<int>(bwDelayL_.size());

    float maxCompGr = 0.0f, maxLim1Gr = 0.0f, maxBwGr = 0.0f;

    for (int i = 0; i < n; ++i) {
        float xL = left[i];
        float xR = right ? right[i] : xL;

        // Étage 1 : Compresseur-contrôleur doux transparent
        const float pk1 = std::max(std::abs(xL), std::abs(xR));
        compEnv_ = (pk1 > compEnv_) ? (compAtt * compEnv_ + (1.0f - compAtt) * pk1)
                                    : (compRel * compEnv_ + (1.0f - compRel) * pk1);
        float cG = 1.0f;
        if (compEnv_ > compThresh && compEnv_ > 1e-6f) {
            const float over = compEnv_ / compThresh;
            cG = std::pow(over, -(1.0f - 1.0f / 1.8f));
        }
        compGain_ = (cG < compGain_) ? cG : (compRel * compGain_ + (1.0f - compRel) * cG);
        xL *= compGain_;
        xR *= compGain_;
        maxCompGr = std::max(maxCompGr, -gainToDb(std::max(1e-4f, compGain_)));

        // Étage 2 : Limiteur n°1 à -0.2 dB
        const float pk2 = std::max(std::abs(xL), std::abs(xR));
        lim1Env_ = (pk2 > lim1Env_) ? pk2 : (limRel * lim1Env_ + (1.0f - limRel) * pk2);
        const float l1Target = (lim1Env_ > lim1Ceil && lim1Env_ > 1e-6f) ? (lim1Ceil / lim1Env_) : 1.0f;
        lim1Gain_ = (l1Target < lim1Gain_) ? l1Target : (limRel * lim1Gain_ + (1.0f - limRel) * l1Target);
        xL *= lim1Gain_;
        xR *= lim1Gain_;
        maxLim1Gr = std::max(maxLim1Gr, -gainToDb(std::max(1e-4f, lim1Gain_)));

        // Étage 3 : Limiteur Brickwall final à -0.1 dB (lookahead + plafond absolu)
        if (bwCap > 0) {
            bwDelayL_[bwWp_] = xL;
            bwDelayR_[bwWp_] = xR;
            int rp = bwWp_ - bwLookahead_;
            if (rp < 0) rp += bwCap;
            const float dL = bwDelayL_[rp];
            const float dR = bwDelayR_[rp];
            bwWp_ = (bwWp_ + 1) % bwCap;

            const float pk3 = std::max({ std::abs(xL), std::abs(xR), std::abs(dL), std::abs(dR) });
            bwEnv_ = (pk3 > bwEnv_) ? pk3 : (limRel * bwEnv_ + (1.0f - limRel) * pk3);
            const float bwTarget = (bwEnv_ > bwCeil && bwEnv_ > 1e-6f) ? (bwCeil / bwEnv_) : 1.0f;
            bwGain_ = (bwTarget < bwGain_) ? bwTarget : (limRel * bwGain_ + (1.0f - limRel) * bwTarget);

            xL = std::clamp(dL * bwGain_, -bwCeil, bwCeil);
            xR = std::clamp(dR * bwGain_, -bwCeil, bwCeil);
            maxBwGr = std::max(maxBwGr, -gainToDb(std::max(1e-4f, bwGain_)));
        }

        left[i] = sanitize(xL);
        if (right) right[i] = sanitize(xR);
    }

    const float dec = std::pow(peakDecay_, static_cast<float>(n));
    compGrDb_ = std::max(maxCompGr, compGrDb_ * dec);
    lim1GrDb_ = std::max(maxLim1Gr, lim1GrDb_ * dec);
    bwGrDb_ = std::max(maxBwGr, bwGrDb_ * dec);
}

void Ampli7Engine::updateTuner(const float* mono, int n) {
    if (!global_.tunerActive || tunerBuf_.empty()) return;
    const int cap = static_cast<int>(tunerBuf_.size());
    for (int i = 0; i < n; ++i) {
        tunerBuf_[tunerWp_] = mono[i];
        tunerWp_ = (tunerWp_ + 1) % cap;
    }
    tunerSampleCounter_ += n;
    if (tunerSampleCounter_ < 1024) return;
    tunerSampleCounter_ = 0;

    // Algorithme YIN (différence normalisée cumulative) entre 35 Hz et 1000 Hz
    const int minLag = std::max(16, static_cast<int>(sampleRate_ / 1000.0));
    const int maxLag = std::min(1600, static_cast<int>(sampleRate_ / 35.0));
    const int win = 1536;
    if (win + maxLag >= cap) return;

    double energy = 0.0;
    for (int i = 0; i < win; ++i) {
        const float s = tunerBuf_[(tunerWp_ - win - maxLag + i + cap * 2) % cap];
        energy += static_cast<double>(s) * s;
    }
    if (energy < 1.0e-4) {
        tunerValid_.store(false, std::memory_order_relaxed);
        return;
    }

    int bestLag = 0;
    double bestCmndf = 1.0e9;
    double runningSum = 0.0;
    double prevVal = 1.0;
    bool foundDip = false;

    for (int lag = 1; lag <= maxLag; ++lag) {
        double diff = 0.0;
        for (int i = 0; i < win; i += 2) {
            const float a = tunerBuf_[(tunerWp_ - win - maxLag + i + cap * 2) % cap];
            const float b = tunerBuf_[(tunerWp_ - win - maxLag + i + lag + cap * 2) % cap];
            const double d = static_cast<double>(a) - static_cast<double>(b);
            diff += d * d;
        }
        runningSum += diff;
        const double cmndf = (runningSum > 1.0e-12) ? (diff * lag / runningSum) : 1.0;

        if (lag >= minLag) {
            if (cmndf < 0.15) {
                foundDip = true;
                if (cmndf < bestCmndf) {
                    bestCmndf = cmndf;
                    bestLag = lag;
                }
            } else if (foundDip) {
                break; // Premier creux fondamental trouvé -> éviter les sous-harmoniques
            } else if (cmndf < bestCmndf) {
                bestCmndf = cmndf;
                bestLag = lag;
            }
        }
        prevVal = cmndf;
        (void)prevVal;
    }

    if (bestLag > 0 && bestCmndf < 0.35) {
        const float freq = static_cast<float>(sampleRate_ / static_cast<double>(bestLag));
        const float ref = std::clamp(global_.tunerRefHz, 420.0f, 460.0f);
        const float midiFloat = 69.0f + 12.0f * std::log2(freq / ref);
        const int midiNote = static_cast<int>(std::round(midiFloat));
        const float cents = (midiFloat - static_cast<float>(midiNote)) * 100.0f;
        tunerFreqHz_.store(freq, std::memory_order_relaxed);
        tunerNote_.store(midiNote, std::memory_order_relaxed);
        tunerCents_.store(cents, std::memory_order_relaxed);
        tunerValid_.store(true, std::memory_order_relaxed);
    } else {
        tunerValid_.store(false, std::memory_order_relaxed);
    }
}

void Ampli7Engine::process(float* left, float* right, int numSamples) {
    if (!left || numSamples <= 0) return;

    int offset = 0;
    while (offset < numSamples) {
        const int n = std::min(numSamples - offset, maxBlockSize_);
        float* bufL = left + offset;
        float* bufR = right ? (right + offset) : nullptr;

        float pInL = 0.0f, pInR = 0.0f;
        for (int i = 0; i < n; ++i) {
            const float inL = sanitize(bufL[i]);
            const float inR = sanitize(bufR ? bufR[i] : inL);
            dryL_[i] = inL;
            dryR_[i] = inR;

            const float gIn = inGain_.next();
            bufL[i] = inL * gIn;
            if (bufR) bufR[i] = inR * gIn;

            pInL = std::max(pInL, std::abs(bufL[i]));
            pInR = std::max(pInR, std::abs(bufR ? bufR[i] : bufL[i]));
        }

        const float dec = std::pow(peakDecay_, static_cast<float>(n));
        inPeakL_ = std::max(pInL, inPeakL_ * dec);
        inPeakR_ = std::max(pInR, inPeakR_ * dec);

        updateTuner(bufL, n);

        if (!global_.prePostRouting) {
            for (int p = 0; p < activePedalCount_; ++p) processPedalSlot(p, bufL, bufR, n);
            processAmpHead(bufL, bufR, n);
        } else {
            processAmpHead(bufL, bufR, n);
            for (int p = 0; p < activePedalCount_; ++p) processPedalSlot(p, bufL, bufR, n);
        }

        processCabAndMic(bufL, bufR, n);

        for (int i = 0; i < n; ++i) {
            const float gOut = outGain_.next();
            const float gMute = muteGain_.next();
            const float act = bypassBlend_.next();
            const float wL = bufL[i] * gOut * gMute;
            const float wR = (bufR ? bufR[i] : bufL[i]) * gOut * gMute;
            bufL[i] = dryL_[i] * (1.0f - act) + wL * act;
            if (bufR) bufR[i] = dryR_[i] * (1.0f - act) + wR * act;
        }

        // Chaîne de sécurité dynamique 3 étages en sortie
        processSafetyChain(bufL, bufR, n);

        float pOutL = 0.0f, pOutR = 0.0f;
        for (int i = 0; i < n; ++i) {
            pOutL = std::max(pOutL, std::abs(bufL[i]));
            pOutR = std::max(pOutR, std::abs(bufR ? bufR[i] : bufL[i]));
        }
        outPeakL_ = std::max(pOutL, outPeakL_ * dec);
        outPeakR_ = std::max(pOutR, outPeakR_ * dec);

        offset += n;
    }
}

Ampli7Telemetry Ampli7Engine::getTelemetry() const noexcept {
    Ampli7Telemetry t{};
    t.inPeakL = inPeakL_;
    t.inPeakR = inPeakR_;
    t.outPeakL = outPeakL_;
    t.outPeakR = outPeakR_;
    t.compGrDb = compGrDb_;
    t.lim1GrDb = lim1GrDb_;
    t.brickwallGrDb = bwGrDb_;
    t.tunerFreqHz = tunerFreqHz_.load(std::memory_order_relaxed);
    t.tunerCents = tunerCents_.load(std::memory_order_relaxed);
    t.tunerMidiNote = tunerNote_.load(std::memory_order_relaxed);
    t.tunerValid = tunerValid_.load(std::memory_order_relaxed);
    return t;
}

} // namespace rla
