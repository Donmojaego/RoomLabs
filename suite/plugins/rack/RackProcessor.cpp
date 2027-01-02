// 7 Rack — 3 emplacements chaînés (Noise, Reverb, Compresseur, De-esser, Delay, Chorus, Flanger, Phaser, Distorsion, Autotune, Expander, Gate).
#include "RLCommon.h"
#include "RackDSP.h"
namespace {
using APF = juce::AudioParameterFloat; using PID = juce::ParameterID; using NR = juce::NormalisableRange<float>;
juce::AudioProcessorValueTreeState::ParameterLayout makeLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout l;
    const float defA[3] = { .5f, .4f, .3f };
    for (int k = 1; k <= 3; ++k)
    {
        const juce::String n (k), s = "Slot " + n + " ";
        l.add (std::make_unique<juce::AudioParameterChoice> (PID { "m" + n, 1 }, s + "Module", juce::StringArray { "Vide", "Noise", "Reverb", "Compresseur", "De-esser", "Delay", "Chorus", "Flanger", "Phaser", "Distorsion", "Autotune", "Expander", "Gate" }, k == 1 ? 2 : 0));
        l.add (std::make_unique<juce::AudioParameterBool> (PID { "on" + n, 1 }, s + "On", true));
        l.add (std::make_unique<APF> (PID { "a" + n, 1 }, s + "Macro 1", NR (0.f, 1.f, 0.001f), defA[k - 1]));
        l.add (std::make_unique<APF> (PID { "b" + n, 1 }, s + "Macro 2", NR (0.f, 1.f, 0.001f), 0.5f));
        l.add (std::make_unique<APF> (PID { "c" + n, 1 }, s + "Macro 3", NR (0.f, 1.f, 0.001f), 0.5f));
        l.add (std::make_unique<APF> (PID { "x" + n, 1 }, s + "Mix", NR (0.f, 1.f, 0.001f), k == 1 ? 0.3f : 1.f));
    }
    l.add (std::make_unique<APF> (PID { "out", 1 }, "Output", NR (-24.f, 6.f, 0.1f), 0.f, juce::AudioParameterFloatAttributes().withLabel ("dB")));
    return l;
}
}
class RackProcessor : public rl::Processor
{
    std::array<std::atomic<float>*, 19> prm {};
public:
    RackProcessor() : rl::Processor (BusesProperties().withInput ("Input", juce::AudioChannelSet::stereo(), true).withOutput ("Output", juce::AudioChannelSet::stereo(), true), makeLayout(), "rack/chassis")
    {
        // optimisation 02/01 : pointeurs des paramètres mis en cache une fois (avant : 18 chaînes créées à chaque bloc audio)
        const char* k[6] = { "m", "on", "a", "b", "c", "x" };
        for (int s = 0; s < 3; ++s) for (int i = 0; i < 6; ++i)
            prm[(size_t) (s * 6 + i)] = state.getRawParameterValue (juce::String (k[i]) + juce::String (s + 1));
        prm[18] = state.getRawParameterValue ("out");
    }
    bool isBusesLayoutSupported (const BusesLayout& l) const override { const auto o = l.getMainOutputChannelSet(); return (o == juce::AudioChannelSet::mono() || o == juce::AudioChannelSet::stereo()) && l.getMainInputChannelSet() == o; }
    void prepareToPlay (double sr, int bs) override { eng.prepare (sr, juce::jmax (64, bs)); maxBlock = juce::jmax (64, bs); }
    double getTailLengthSeconds() const override { return 20.0; }
    void processBlock (juce::AudioBuffer<float>& b, juce::MidiBuffer&) override
    {
        juce::ScopedNoDenormals nd;
        rl::rack::Params q;
        auto v = [this] (int i) { return prm[(size_t) i]->load (std::memory_order_relaxed); };
        for (int k = 0; k < 3; ++k)
        {
            auto& s = q.slot[(size_t) k]; const int o = k * 6;
            s.module = (int) v (o); s.on = v (o + 1) > .5f; s.a = v (o + 2); s.b = v (o + 3); s.c = v (o + 4); s.mix = v (o + 5);
        }
        q.outDb = v (18); eng.setParams (q);
        if (const int lat = eng.latency(); lat != getLatencySamples()) setLatencySamples (lat);   // Autotune présent : 43 ms annoncés à l'hôte
        double bpm = 120, ppq = 0; bool play = false;
        if (auto* ph = getPlayHead()) if (auto pos = ph->getPosition())
        { if (auto v = pos->getBpm()) bpm = *v; if (auto v = pos->getPpqPosition()) ppq = *v; play = pos->getIsPlaying(); }
        const int total = b.getNumSamples(), ch = b.getNumChannels();
        for (int o = 0; o < total; o += maxBlock)
        {
            const int n = juce::jmin (maxBlock, total - o);
            float* io[2] = { b.getWritePointer (0, o), b.getWritePointer (ch > 1 ? 1 : 0, o) };
            eng.setTransport (bpm, ppq + o * bpm / 60.0 / getSampleRate(), play);
            eng.process (io, ch, n);
        }
        licenseGate (b);
    }
    juce::var feedback() override
    {
        auto* o = new juce::DynamicObject(); auto db = [] (float a) { return a > 1e-6f ? 20.f * std::log10 (a) : -120.f; };
        juce::Array<juce::var> l; for (auto& v : eng.meter.lvl) l.add (db (v.load())); o->setProperty ("lvl", l); o->setProperty ("out", db (eng.meter.out.load()));
        return juce::var (o);
    }
private:
    rl::rack::Engine eng; int maxBlock = 512;
};
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new RackProcessor(); }
