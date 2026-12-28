#include "engine/Ampli7Engine.h"

#include <cmath>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <limits>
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

bool hasBadValues(const std::vector<float>& buf) {
    for (float x : buf) {
        if (!std::isfinite(x)) return true;
        if (x != 0.0f && std::abs(x) < 1.0e-30f) return true;
    }
    return false;
}

TestResult testSafetyChainBrickwall() {
    Ampli7Engine eng;
    eng.prepare(48000.0, 512);
    Ampli7GlobalParams g{};
    g.inputGainDb = 24.0f;
    g.outputGainDb = 12.0f;
    eng.setGlobalParams(g);

    AmpHeadParams a{};
    a.model = AmpModel::RectoTwin77;
    a.gain = 1.0f;
    a.master = 1.0f;
    eng.setAmpParams(a);

    const int n = 24000;
    std::vector<float> l(n), r(n);
    for (int i = 0; i < n; ++i) {
        l[i] = 0.95f * std::sin(2.0 * kPi * 110.0 * i / 48000.0);
        r[i] = l[i];
    }
    eng.process(l.data(), r.data(), n);

    const float pk = std::max(measurePeak(l), measurePeak(r));
    const float pkDb = Ampli7Engine::gainToDb(pk);
    const bool ok = (pk < 1.0f) && (pkDb <= -0.09f);
    std::ostringstream os;
    os << "Crête sous surcharge (+24/+12 dB) = " << std::fixed << std::setprecision(2) << pkDb << " dBFS";
    return { "Chaîne de sécurité 3 étages (plafond Brickwall -0,1 dB)", ok, os.str() };
}

TestResult testAnalogNoiseBelowMinus40Db() {
    Ampli7Engine eng;
    eng.prepare(48000.0, 512);
    Ampli7GlobalParams g{};
    eng.setGlobalParams(g);

    AmpHeadParams a{};
    a.model = AmpModel::TweedDeluxe59;
    a.analogLevel = 1.0f;
    a.gain = 1.0f;     // gain et master au maximum : le souffle ne doit pas être amplifié
    a.master = 1.0f;
    eng.setAmpParams(a);

    CabMicParams cm{};
    cm.cab = CabType::Bypass;
    eng.setCabMicParams(cm);

    const int n = 48000;
    std::vector<float> l(n, 0.0f), r(n, 0.0f);
    eng.process(l.data(), r.data(), n);

    const float pk = std::max(measurePeak(l), measurePeak(r));
    const float pkDb = Ampli7Engine::gainToDb(std::max(1.0e-7f, pk));
    const bool ok = (pkDb < -60.0f) && !hasBadValues(l);
    std::ostringstream os;
    os << "Bruit ANALOG à 100% = " << std::fixed << std::setprecision(1) << pkDb << " dBFS (< -60 dB, gain et master au max)";
    return { "Calibration ANALOG (< -60 dB)", ok, os.str() };
}

TestResult testAll8AmpsAnd28Pedals() {
    Ampli7Engine eng;
    eng.prepare(44100.0, 256);
    eng.setActivePedalCount(5);

    bool ok = true;
    int testedAmps = 0;
    for (int m = 0; m < 8; ++m) {
        AmpHeadParams a{};
        a.model = static_cast<AmpModel>(m);
        a.gain = 0.65f;
        eng.setAmpParams(a);
        std::vector<float> l(1024), r(1024);
        for (int i = 0; i < 1024; ++i) {
            l[i] = 0.4f * std::sin(2.0 * kPi * 220.0 * i / 44100.0);
            r[i] = l[i];
        }
        eng.process(l.data(), r.data(), 1024);
        if (hasBadValues(l) || hasBadValues(r) || measurePeak(l) >= 1.0f) ok = false;
        ++testedAmps;
    }

    int testedPedals = 0;
    for (int p = 1; p <= 28; ++p) {
        PedalSlotParams sp{};
        sp.type = static_cast<PedalType>(p);
        sp.p1 = 0.6f; sp.p2 = 0.5f; sp.p3 = 0.7f;
        eng.setPedalSlot(0, sp);
        std::vector<float> l(1024), r(1024);
        for (int i = 0; i < 1024; ++i) {
            l[i] = 0.35f * std::sin(2.0 * kPi * 330.0 * i / 44100.0);
            r[i] = l[i];
        }
        eng.process(l.data(), r.data(), 1024);
        if (hasBadValues(l) || hasBadValues(r) || measurePeak(l) >= 1.0f) ok = false;
        ++testedPedals;
    }

    std::ostringstream os;
    os << testedAmps << " modèles d'amplis + " << testedPedals << " pédales testés sans NaN/Inf/clipping";
    return { "Couverture des 8 amplis et 28 pédales", ok, os.str() };
}

TestResult testTunerAccuracy() {
    Ampli7Engine eng;
    eng.prepare(48000.0, 256);
    Ampli7GlobalParams g{};
    g.tunerActive = true;
    g.tunerRefHz = 440.0f;
    eng.setGlobalParams(g);

    const int n = 8192;
    std::vector<float> l(n), r(n);
    for (int i = 0; i < n; ++i) {
        l[i] = 0.4f * std::sin(2.0 * kPi * 440.0 * i / 48000.0);
        r[i] = l[i];
    }
    eng.process(l.data(), r.data(), n);
    const auto t = eng.getTelemetry();
    const bool ok = t.tunerValid && t.tunerMidiNote == 69 && std::abs(t.tunerCents) < 15.0f;
    std::ostringstream os;
    os << "Note MIDI=" << t.tunerMidiNote << " (La4=69), freq=" << std::fixed << std::setprecision(1)
       << t.tunerFreqHz << " Hz, dérive=" << t.tunerCents << " cents";
    return { "Précision accordeur chromatique (440 Hz)", ok, os.str() };
}

TestResult testBlockSizesAndMonoStereo() {
    auto render = [](int bs, bool stereo) {
        Ampli7Engine eng;
        eng.prepare(48000.0, std::max(bs, 64));
        AmpHeadParams a{};
        a.model = AmpModel::ACChime30;
        a.analogLevel = 0.0f; // déterministe pour comparer exactement
        eng.setAmpParams(a);
        const int total = 2048;
        std::vector<float> l(total), r(total);
        for (int i = 0; i < total; ++i) {
            l[i] = 0.35f * std::sin(2.0 * kPi * 300.0 * i / 48000.0);
            r[i] = l[i];
        }
        for (int off = 0; off < total; off += bs) {
            const int n = std::min(bs, total - off);
            eng.process(l.data() + off, stereo ? (r.data() + off) : nullptr, n);
        }
        return l;
    };

    const auto ref = render(256, true);
    float maxErr = 0.0f;
    for (int bs : { 1, 61, 4096 }) {
        const auto cur = render(bs, true);
        for (size_t i = 0; i < ref.size(); ++i) maxErr = std::max(maxErr, std::abs(ref[i] - cur[i]));
    }
    const auto mono = render(128, false);
    for (size_t i = 0; i < ref.size(); ++i) maxErr = std::max(maxErr, std::abs(ref[i] - mono[i]));

    const bool ok = maxErr < 1.0e-4f;
    std::ostringstream os;
    os << "Écart max tailles de bloc & mono/stéréo = " << std::scientific << maxErr;
    return { "Rendu identique multi-tailles de blocs et mono/stéréo", ok, os.str() };
}
} // namespace

int main(int argc, char** argv) {
    const std::string reportPath = (argc > 1) ? argv[1] : "RAPPORT-TESTS.md";
    std::vector<TestResult> results{
        testSafetyChainBrickwall(),
        testAnalogNoiseBelowMinus40Db(),
        testAll8AmpsAnd28Pedals(),
        testTunerAccuracy(),
        testBlockSizesAndMonoStereo()
    };

    int failed = 0;
    std::ostringstream md;
    md << "# Rapport de tests moteur — Suite Ampli 7 (Room Labs Audio)\n\n";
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
