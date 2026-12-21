#include "engine/RackEngine.h"

#include <cmath>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

using namespace rla;

namespace {
constexpr double kPi = 3.14159265358979323846;

struct TestResult {
    std::string name;
    bool ok = false;
    std::string detail;
};

float measurePeak(const std::vector<float>& buf) {
    float p = 0.0f;
    for (float x : buf) {
        if (!std::isfinite(x)) return 999.0f;
        p = std::max(p, std::abs(x));
    }
    return p;
}

float measureRms(const std::vector<float>& buf, size_t start = 0) {
    if (start >= buf.size()) return 0.0f;
    double sum = 0.0;
    for (size_t i = start; i < buf.size(); ++i) {
        sum += static_cast<double>(buf[i]) * static_cast<double>(buf[i]);
    }
    return static_cast<float>(std::sqrt(sum / static_cast<double>(buf.size() - start)));
}

float measureDc(const std::vector<float>& buf) {
    double sum = 0.0;
    for (float x : buf) sum += static_cast<double>(x);
    return static_cast<float>(std::abs(sum / static_cast<double>(buf.size())));
}

bool hasBadValues(const std::vector<float>& buf) {
    for (float x : buf) {
        if (!std::isfinite(x)) return true;
        if (x != 0.0f && std::abs(x) < 1.0e-30f) return true; // dénormal résiduel
    }
    return false;
}

struct MockDelayState {
    std::vector<float> dl;
    std::vector<float> dr;
    int wp = 0;
    int latency = 128;
    float gain = 1.0f;
};

void mockGainCallback(void* ud, int slotIdx, float* l, float* r, int n) {
    (void)slotIdx;
    auto* g = static_cast<float*>(ud);
    for (int i = 0; i < n; ++i) {
        l[i] *= *g;
        if (r) r[i] *= *g;
    }
}

void mockDelayCallback(void* ud, int slotIdx, float* l, float* r, int n) {
    (void)slotIdx;
    auto* st = static_cast<MockDelayState*>(ud);
    const int cap = static_cast<int>(st->dl.size());
    for (int i = 0; i < n; ++i) {
        st->dl[st->wp] = l[i] * st->gain;
        st->dr[st->wp] = (r ? r[i] : l[i]) * st->gain;
        int rp = st->wp - st->latency;
        if (rp < 0) rp += cap;
        l[i] = st->dl[rp];
        if (r) r[i] = st->dr[rp];
        st->wp = (st->wp + 1) % cap;
    }
}

TestResult testAntiClipping() {
    RackEngine eng;
    eng.prepare(48000.0, 512);
    RackGlobalParams gp{};
    gp.limiterEnabled = true;
    gp.limiterCeilingDb = -1.0f;
    gp.masterOutputDb = 0.0f;
    eng.setGlobalParams(gp);

    RackSlotParams sp{};
    sp.active = true;
    sp.inputGainDb = 12.0f; // surcharge volontaire de +12 dB
    sp.outputGainDb = 6.0f;
    sp.mix = 1.0f;
    eng.setSlotParams(0, sp);

    const int n = 48000;
    std::vector<float> l(n), r(n);
    for (int i = 0; i < n; ++i) {
        const float s = 0.9f * std::sin(2.0 * kPi * 440.0 * i / 48000.0);
        l[i] = s;
        r[i] = s;
    }
    float slotGain = 2.0f;
    eng.process(l.data(), r.data(), n, mockGainCallback, &slotGain);

    const float peak = std::max(measurePeak(l), measurePeak(r));
    const float peakDb = RackEngine::gainToDb(peak);
    const bool ok = (peak < 1.0f) && (peakDb <= -0.95f);
    std::ostringstream os;
    os << "Crête mesurée = " << std::fixed << std::setprecision(2) << peakDb << " dBFS (lin=" << peak << ")";
    return { "Anti-clipping et limiteur <= -1 dBFS", ok, os.str() };
}

TestResult testSanitization() {
    RackEngine eng;
    eng.prepare(44100.0, 256);
    RackGlobalParams gp{};
    gp.lowCutEnabled = true;
    gp.lowCutFreqHz = 80.0f;
    gp.lowCutSlope = LowCutSlope::Slope48;
    eng.setGlobalParams(gp);

    std::vector<float> l(1024, 0.0f), r(1024, 0.0f);
    l[10] = std::numeric_limits<float>::quiet_NaN();
    l[20] = std::numeric_limits<float>::infinity();
    r[30] = -std::numeric_limits<float>::infinity();
    l[40] = 1.0e-40f; // dénormal
    r[50] = -1.0e-42f;
    for (int i = 100; i < 1024; ++i) {
        l[i] = 0.25f * std::sin(2.0 * kPi * 1000.0 * i / 44100.0);
        r[i] = l[i];
    }

    eng.process(l.data(), r.data(), 1024);
    const bool bad = hasBadValues(l) || hasBadValues(r);
    const float dc = std::max(measureDc(l), measureDc(r));
    const float dcDb = RackEngine::gainToDb(std::max(1.0e-7f, dc));
    const bool ok = !bad && (dcDb <= -60.0f);
    std::ostringstream os;
    os << "NaN/Inf/Denorm=" << (bad ? "OUI" : "NON") << ", DC=" << std::fixed << std::setprecision(1) << dcDb << " dBFS";
    return { "Protection NaN / Inf / Dénormaux / DC", ok, os.str() };
}

TestResult testClickFreeTransitions() {
    RackEngine eng;
    eng.prepare(48000.0, 256);
    RackSlotParams sp{};
    sp.active = true;
    sp.bypassed = false;
    sp.inputGainDb = 0.0f;
    sp.outputGainDb = 0.0f;
    sp.mix = 1.0f;
    eng.setSlotParams(0, sp);

    const int n = 8192;
    std::vector<float> l(n), r(n);
    for (int i = 0; i < n; ++i) {
        l[i] = 0.4f * std::sin(2.0 * kPi * 220.0 * i / 48000.0);
        r[i] = l[i];
    }

    float g = 1.5f;
    for (int off = 0; off < n; off += 256) {
        if (off == 2048) {
            sp.bypassed = true;
            eng.setSlotParams(0, sp);
        } else if (off == 4096) {
            sp.bypassed = false;
            sp.mix = 0.35f;
            sp.outputGainDb = -3.0f;
            eng.setSlotParams(0, sp);
        }
        eng.process(l.data() + off, r.data() + off, 256, mockGainCallback, &g);
    }

    float maxDiff = 0.0f;
    for (int i = 1; i < n; ++i) {
        maxDiff = std::max(maxDiff, std::abs(l[i] - l[i - 1]));
    }
    const bool ok = maxDiff < 0.06f && !hasBadValues(l);
    std::ostringstream os;
    os << "Delta inter-échantillon max = " << std::fixed << std::setprecision(4) << maxDiff;
    return { "Transitions lissées sans clic (bypass / mix / gain)", ok, os.str() };
}

TestResult testBlockSizesAndMonoStereo() {
    auto renderWithBlockSize = [](int blockSize, bool stereo) {
        RackEngine eng;
        eng.prepare(48000.0, std::max(blockSize, 64));
        RackGlobalParams gp{};
        gp.lowCutEnabled = true;
        gp.lowCutFreqHz = 120.0f;
        gp.lowCutSlope = LowCutSlope::Slope24;
        gp.limiterEnabled = true;
        gp.limiterCeilingDb = -1.0f;
        eng.setGlobalParams(gp);

        RackSlotParams sp{};
        sp.active = true;
        sp.inputGainDb = 2.0f;
        sp.mix = 0.75f;
        sp.outputGainDb = -1.0f;
        eng.setSlotParams(0, sp);

        const int total = 4096;
        std::vector<float> l(total), r(total);
        for (int i = 0; i < total; ++i) {
            l[i] = 0.5f * std::sin(2.0 * kPi * 500.0 * i / 48000.0);
            r[i] = l[i];
        }
        float g = 1.2f;
        for (int off = 0; off < total; off += blockSize) {
            const int n = std::min(blockSize, total - off);
            eng.process(l.data() + off, stereo ? (r.data() + off) : nullptr, n, mockGainCallback, &g);
        }
        return l;
    };

    const auto ref = renderWithBlockSize(256, true);
    float maxErr = 0.0f;
    for (int bs : { 1, 61, 4096 }) {
        const auto cur = renderWithBlockSize(bs, true);
        for (size_t i = 0; i < ref.size(); ++i) {
            maxErr = std::max(maxErr, std::abs(ref[i] - cur[i]));
        }
    }
    const auto mono = renderWithBlockSize(128, false);
    for (size_t i = 0; i < ref.size(); ++i) {
        maxErr = std::max(maxErr, std::abs(ref[i] - mono[i]));
    }

    const bool ok = maxErr < 1.0e-4f;
    std::ostringstream os;
    os << "Écart max tailles de bloc (1, 61, 256, 4096) & mono/stéréo = " << std::scientific << maxErr;
    return { "Rendu identique multi-tailles de blocs et mono/stéréo", ok, os.str() };
}

TestResult testLowCutSlopes() {
    auto measureAttenDb = [](LowCutSlope slope) {
        RackEngine eng;
        eng.prepare(48000.0, 512);
        RackGlobalParams gp{};
        gp.lowCutEnabled = true;
        gp.lowCutFreqHz = 200.0f;
        gp.lowCutSlope = slope;
        gp.limiterEnabled = false;
        eng.setGlobalParams(gp);

        const int n = 16384;
        std::vector<float> l(n), r(n);
        for (int i = 0; i < n; ++i) {
            l[i] = 0.5f * std::sin(2.0 * kPi * 100.0 * i / 48000.0); // 1 octave sous fc = 200 Hz
            r[i] = l[i];
        }
        const float inRms = measureRms(l, 8192);
        eng.process(l.data(), r.data(), n);
        const float outRms = measureRms(l, 8192);
        return RackEngine::gainToDb(std::max(1.0e-6f, outRms / inRms));
    };

    const float a12 = measureAttenDb(LowCutSlope::Slope12);
    const float a24 = measureAttenDb(LowCutSlope::Slope24);
    const float a48 = measureAttenDb(LowCutSlope::Slope48);
    const float a96 = measureAttenDb(LowCutSlope::Slope96);

    const bool ok = (a12 < -10.0f && a12 > -15.0f)
                 && (a24 < -21.0f && a24 > -27.0f)
                 && (a48 < -44.0f && a48 > -52.0f)
                 && (a96 < -85.0f);

    std::ostringstream os;
    os << "Atténuation à fc/2 : 12dB=" << std::fixed << std::setprecision(1) << a12
       << " | 24dB=" << a24 << " | 48dB=" << a48 << " | 96dB=" << a96 << " dB";
    return { "Pentes Low Cut 12 / 24 / 48 / 96 dB/oct", ok, os.str() };
}

TestResult testParallelLatencyCompensation() {
    RackEngine eng;
    eng.prepare(48000.0, 256);
    RackGlobalParams gp{};
    gp.limiterEnabled = false;
    eng.setGlobalParams(gp);

    MockDelayState ds;
    ds.dl.assign(1024, 0.0f);
    ds.dr.assign(1024, 0.0f);
    ds.latency = 128;
    ds.gain = 1.0f;

    RackSlotParams sp{};
    sp.active = true;
    sp.mix = 0.5f;
    sp.latencySamples = 128;
    eng.setSlotParams(0, sp);

    // Sinus à fs/256 Hz : sans PDC, 128 samples = pi rad => annulation totale à Mix 50%!
    const double testFreq = 48000.0 / 256.0;
    const int n = 4096;
    std::vector<float> l(n), r(n);
    for (int i = 0; i < n; ++i) {
        l[i] = 0.5f * std::sin(2.0 * kPi * testFreq * i / 48000.0);
        r[i] = l[i];
    }
    const float inRms = measureRms(l, 1024);
    eng.process(l.data(), r.data(), n, mockDelayCallback, &ds);
    const float outRms = measureRms(l, 1024);
    const float ratio = outRms / inRms;

    const bool ok = ratio > 0.98f && eng.getTotalLatencySamples() == 128;
    std::ostringstream os;
    os << "Ratio RMS Mix 50% (latence 128 smp) = " << std::fixed << std::setprecision(4) << ratio
       << ", PDC = " << eng.getTotalLatencySamples() << " smp";
    return { "Alignement PDC sur Mix Dry/Wet parallèle", ok, os.str() };
}
} // namespace

int main(int argc, char** argv) {
    const std::string reportPath = (argc > 1) ? argv[1] : "RAPPORT-TESTS.md";

    std::vector<TestResult> results;
    results.push_back(testAntiClipping());
    results.push_back(testSanitization());
    results.push_back(testClickFreeTransitions());
    results.push_back(testBlockSizesAndMonoStereo());
    results.push_back(testLowCutSlopes());
    results.push_back(testParallelLatencyCompensation());

    int failed = 0;
    std::ostringstream md;
    md << "# Rapport de tests moteur — The Holy Rack (Room Labs Audio)\n\n";
    for (const auto& r : results) {
        if (!r.ok) ++failed;
        md << "- [" << (r.ok ? "OK" : "ÉCHEC") << "] **" << r.name << "** — " << r.detail << "\n";
    }
    md << "\nVerdict moteur : **" << (failed == 0 ? "TOUS LES TESTS SONT PASSÉS" : "ÉCHEC") << "**\n";

    std::ofstream out(reportPath, std::ios::binary);
    out << md.str();
    out.close();

    std::cout << md.str();
    return failed == 0 ? 0 : 1;
}
