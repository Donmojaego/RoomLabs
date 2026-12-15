// 7th Surgical Labs — chaîne de restauration réordonnable (De-click, Denoise, EQ, Loudness), A/B aligné.
#include "RLCommon.h"
#include "SurgicalDSP.h"
namespace {
using APF = juce::AudioParameterFloat; using PID = juce::ParameterID; using NR = juce::NormalisableRange<float>; using AB = juce::AudioParameterBool;
juce::StringArray orders()
{
    const char* n[4] = { "Clic", "Bruit", "EQ", "Loud" }; juce::StringArray s;
    for (int i = 0; i < 24; ++i) { auto p = rl::sx::permutation (i); s.add (juce::String (n[p[0]]) + " > " + n[p[1]] + " > " + n[p[2]] + " > " + n[p[3]]); }
    return s;
}
juce::AudioProcessorValueTreeState::ParameterLayout makeLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout l; auto db = juce::AudioParameterFloatAttributes().withLabel ("dB");
    l.add (std::make_unique<juce::AudioParameterChoice> (PID { "order", 1 }, "Order", orders(), 0));
    l.add (std::make_unique<AB> (PID { "dcOn", 1 }, "De-click On", true));
    l.add (std::make_unique<APF> (PID { "dcSens", 1 }, "De-click Sensitivity", NR (0.f, 1.f, 0.001f), 0.5f));
    l.add (std::make_unique<AB> (PID { "dnOn", 1 }, "Denoise On", true));
    l.add (std::make_unique<APF> (PID { "dnAmount", 1 }, "Denoise Amount", NR (0.f, 30.f, 0.1f), 8.f, db));
    l.add (std::make_unique<APF> (PID { "dnSens", 1 }, "Denoise Sensitivity", NR (0.f, 1.f, 0.001f), 0.5f));
    l.add (std::make_unique<juce::AudioParameterChoice> (PID { "hum", 1 }, "Hum", juce::StringArray { "Arrêt", "50 Hz", "60 Hz" }, 0));
    l.add (std::make_unique<AB> (PID { "eqOn", 1 }, "EQ On", true));
    NR hp (20.f, 300.f, 0.f); hp.setSkewForCentre (80.f);
    l.add (std::make_unique<APF> (PID { "hp", 1 }, "High-pass", hp, 20.f, juce::AudioParameterFloatAttributes().withLabel ("Hz")));
    for (auto [id, nm] : { std::pair { "low", "Low" }, { "lowmid", "Low-Mid" }, { "highmid", "High-Mid" }, { "high", "High" } })
        l.add (std::make_unique<APF> (PID { id, 1 }, nm, NR (-12.f, 12.f, 0.1f), 0.f, db));
    l.add (std::make_unique<AB> (PID { "ldOn", 1 }, "Loudness On", false));
    l.add (std::make_unique<APF> (PID { "target", 1 }, "Target", NR (-24.f, -6.f, 0.1f), -14.f, juce::AudioParameterFloatAttributes().withLabel ("LUFS")));
    l.add (std::make_unique<APF> (PID { "ceiling", 1 }, "Ceiling", NR (-6.f, 0.f, 0.1f), -1.f, db));
    l.add (std::make_unique<AB> (PID { "compare", 1 }, "A/B (original)", false));
    l.add (std::make_unique<APF> (PID { "out", 1 }, "Output", NR (-24.f, 6.f, 0.1f), 0.f, db));
    for (auto [id, label] : { std::pair{"declip","De-clip"}, {"guitar","Guitar Denoise"}, {"dereverb","De-reverb"}, {"deesser","De-esser"},
                              {"voice","Voice Isolate"}, {"normalize","Normalizer"}, {"invert","Invert polarity"} })
        l.add (std::make_unique<AB> (PID{id,1}, label, false));
    l.add (std::make_unique<APF> (PID{"balance",1}, "Balance L/R", NR(-1.f,1.f,.001f),0.f));
    l.add (std::make_unique<APF> (PID{"mix",1}, "Mix", NR(0.f,1.f,.001f),1.f));
    return l;
}
}
class SurgicalProcessor : public rl::Processor
{
public:
    SurgicalProcessor() : rl::Processor (BusesProperties().withInput ("Input", juce::AudioChannelSet::stereo(), true).withOutput ("Output", juce::AudioChannelSet::stereo(), true), makeLayout(), "vst/7th_surgical_labs") {}
    bool isBusesLayoutSupported (const BusesLayout& l) const override { const auto o = l.getMainOutputChannelSet(); return (o == juce::AudioChannelSet::mono() || o == juce::AudioChannelSet::stereo()) && l.getMainInputChannelSet() == o; }
    void prepareToPlay (double sr, int bs) override { sampleRate = sr; maxBlock = juce::jmax (64, bs); eng.prepare (sr, maxBlock); setLatencySamples (rl::sx::Engine::latency()); }
    juce::var call (const juce::String& name, const juce::Array<juce::var>&) override
    {
        if (name == "startScan") {
            eng.restartScan.store (true);
            scanActive.store (true);
            return true;
        }
        if (name == "stopScan") scanActive.store (false);
        return {};
    }
    double getTailLengthSeconds() const override { return 0.2; }
    void processBlock (juce::AudioBuffer<float>& b, juce::MidiBuffer&) override
    {
        juce::ScopedNoDenormals nd;
        rl::sx::Params q; q.order = (int) p ("order");
        q.on = { p ("dcOn") > .5f, p ("dnOn") > .5f, p ("eqOn") > .5f, p ("ldOn") > .5f };
        q.dcSens = p ("dcSens"); q.dnAmount = p ("dnAmount"); q.dnSens = p ("dnSens"); q.hum = (int) p ("hum");
        q.hpHz = p ("hp"); q.lowDb = p ("low"); q.lowMidDb = p ("lowmid"); q.highMidDb = p ("highmid"); q.highDb = p ("high");
        q.targetLufs = p ("target"); q.ceilingDb = p ("ceiling"); q.compare = p ("compare") > .5f; q.outDb = p ("out");
        q.declip = p ("declip") > .5f; q.guitar = p ("guitar") > .5f; q.dereverb = p ("dereverb") > .5f;
        q.deesser = p ("deesser") > .5f; q.voice = p ("voice") > .5f; q.normalize = p ("normalize") > .5f;
        q.invert = p ("invert") > .5f; q.balance = p ("balance"); q.mix = p ("mix");
        eng.setParams (q);
        const int total = b.getNumSamples(), ch = b.getNumChannels();
        if (ch == 0) return;
        if (scanActive.load (std::memory_order_relaxed)) {
            const int stride = std::max (1, int (sampleRate.load() / 8000.));
            const auto* l = b.getReadPointer (0);
            const auto* r = b.getReadPointer (ch > 1 ? 1 : 0);
            for (int i = 0; i < total; ++i) {
                scanSum += std::isfinite (l[i] + r[i]) ? .5f * (l[i] + r[i]) : 0.f;
                if (++scanCount == stride) {
                    scanAudio[scanWrite].store (scanSum / float(stride), std::memory_order_relaxed);
                    scanSum = 0.f; scanCount = 0;
                    scanWrite = (scanWrite + 1) & 1023;
                    scanCursor.store (scanWrite, std::memory_order_release);
                }
            }
        }
        for (int o = 0; o < total; o += maxBlock)
        {
            const int n = juce::jmin (maxBlock, total - o);
            float* io[2] = { b.getWritePointer (0, o), b.getWritePointer (ch > 1 ? 1 : 0, o) };
            eng.process (io, ch, n);
        }
        licenseGate (b);
    }
    juce::var feedback() override
    {
        auto* o = new juce::DynamicObject(); auto& m = eng.meter;
        o->setProperty ("in", m.inDb.load()); o->setProperty ("out", m.outDb.load()); o->setProperty ("dn", m.dnRedDb.load()); o->setProperty ("cps", m.clicksPerSec.load());
        o->setProperty ("lufs", m.lufs.load()); o->setProperty ("lg", m.loudGainDb.load()); o->setProperty ("gr", m.limGrDb.load());
        o->setProperty ("lufsI", eng.integrated.load());
        o->setProperty ("tpIn", toon::toDb(eng.inputPeak.load()));
        o->setProperty ("tpOut", toon::toDb(eng.outputPeak.load()));
        o->setProperty ("clips", int(eng.clipRuns.load()));
        o->setProperty ("clicks", int(eng.clickEvents.load()));
        o->setProperty ("left", eng.leftDb.load()); o->setProperty ("right", eng.rightDb.load());
        juce::Array<juce::var> in, out;
        for (size_t i = 0; i < eng.spectrumIn.size(); ++i) {
            in.add (toon::toDb (std::sqrt (eng.spectrumIn[i].load())));
            out.add (toon::toDb (std::sqrt (eng.spectrumOut[i].load())));
        }
        o->setProperty ("si", in); o->setProperty ("so", out);
        if (scanActive.load()) {
            juce::Array<juce::var> samples;
            const auto start = scanCursor.load (std::memory_order_acquire);
            for (int i = 0; i < 1024; ++i)
                samples.add (scanAudio[(start + i) & 1023].load (std::memory_order_relaxed));
            o->setProperty ("audio", samples);
            o->setProperty ("sampleRate", sampleRate.load() / std::max(1,int(sampleRate.load() / 8000.)));
        }
        return juce::var (o);
    }
private:
    rl::sx::Engine eng; int maxBlock = 512;
    std::array<std::atomic<float>,1024> scanAudio{};
    std::atomic<bool> scanActive{};
    std::atomic<int> scanCursor{};
    int scanWrite = 0, scanCount = 0;
    float scanSum = 0.f;
    std::atomic<double> sampleRate{48000.};
};
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new SurgicalProcessor(); }
