// 7Reverb — Room / Hall / Plate / Chamber ; la queue continue en bypass, changements de type sans clic.
#include "RLCommon.h"
#include "ReverbDSP.h"
namespace {
using APF = juce::AudioParameterFloat; using PID = juce::ParameterID; using NR = juce::NormalisableRange<float>;
NR skew (float a, float b, float c) { NR r (a, b, 0.f); r.setSkewForCentre (c); return r; }
juce::AudioProcessorValueTreeState::ParameterLayout makeLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout l;
    l.add (std::make_unique<juce::AudioParameterChoice> (PID { "type", 1 }, "Type", juce::StringArray { "Room", "Hall", "Plate", "Chamber" }, 1));
    l.add (std::make_unique<APF> (PID { "size", 1 }, "Size", NR (0.f, 1.f, 0.001f), 0.6f));
    l.add (std::make_unique<APF> (PID { "decay", 1 }, "Decay", skew (0.1f, 30.f, 2.5f), 2.4f, juce::AudioParameterFloatAttributes().withLabel ("s")));
    l.add (std::make_unique<APF> (PID { "predelay", 1 }, "Pre-delay", skew (0.f, 250.f, 40.f), 20.f, juce::AudioParameterFloatAttributes().withLabel ("ms")));
    l.add (std::make_unique<APF> (PID { "damp", 1 }, "Tone", skew (1000.f, 20000.f, 6000.f), 7000.f, juce::AudioParameterFloatAttributes().withLabel ("Hz")));
    l.add (std::make_unique<APF> (PID { "lowcut", 1 }, "Low Cut", skew (20.f, 600.f, 150.f), 120.f, juce::AudioParameterFloatAttributes().withLabel ("Hz")));
    l.add (std::make_unique<APF> (PID { "mix", 1 }, "Mix", NR (0.f, 1.f, 0.001f), 0.3f));
    l.add (std::make_unique<APF> (PID { "width", 1 }, "Width", NR (0.f, 1.5f, 0.001f), 1.f));
    l.add (std::make_unique<APF> (PID { "input", 1 }, "Input", NR (-24.f, 12.f, 0.01f), 0.f, juce::AudioParameterFloatAttributes().withLabel ("dB")));
    l.add (std::make_unique<APF> (PID { "output", 1 }, "Output", NR (-24.f, 12.f, 0.01f), 0.f, juce::AudioParameterFloatAttributes().withLabel ("dB")));
    l.add (std::make_unique<juce::AudioParameterBool> (PID { "freeze", 1 }, "Bypass (tail)", false));
    return l;
}
}
class ReverbProcessor : public rl::Processor
{
public:
    ReverbProcessor() : rl::Processor (BusesProperties().withInput ("Input", juce::AudioChannelSet::stereo(), true).withOutput ("Output", juce::AudioChannelSet::stereo(), true), makeLayout(), "vst/reverb") {}
    bool isBusesLayoutSupported (const BusesLayout& l) const override { const auto o = l.getMainOutputChannelSet(); return (o == juce::AudioChannelSet::mono() || o == juce::AudioChannelSet::stereo()) && l.getMainInputChannelSet() == o; }
    void prepareToPlay (double sr, int) override
    {
        eng.prepare (sr);
        // optimisation 16/12 : pointeurs des paramètres mis en cache une fois (avant : recherche par nom = chaîne allouée à chaque bloc audio)
        const char* ids[] = { "type", "size", "decay", "predelay", "damp", "lowcut", "mix", "width", "freeze", "input", "output" };
        for (int i = 0; i < 11; ++i) prm[(size_t) i] = state.getRawParameterValue (ids[i]);
    }
    double getTailLengthSeconds() const override { return 30.0; }
    void processBlock (juce::AudioBuffer<float>& b, juce::MidiBuffer&) override
    {
        juce::ScopedNoDenormals nd;
        if (prm[0] == nullptr) { b.clear(); return; }
        auto v = [this] (int i) { return prm[(size_t) i]->load (std::memory_order_relaxed); };
        rl::rv::Params q; q.type = (int) v (0); q.size = v (1); q.decay = v (2); q.predelayMs = v (3);
        q.dampHz = v (4); q.lowCutHz = v (5); q.mix = v (6); q.width = v (7); q.bypass = v (8) > .5f; q.inputDb = v (9); q.outputDb = v (10);
        eng.setParams (q);
        eng.process (b.getArrayOfWritePointers(), b.getNumChannels(), b.getNumSamples());
        licenseGate (b);
    }
    juce::var feedback() override
    {
        auto* o = new juce::DynamicObject(); auto& m = eng.meter;
        auto db = [] (float a) { return a > 1e-6f ? 20.f * std::log10 (a) : -120.f; };
        // télémétrie pour l'animation (l'interface lit ~30 fois/s, aucun verrou côté audio)
        o->setProperty ("in", db (std::max (m.inL.load(), m.inR.load()))); o->setProperty ("inPk", db (m.inPk.exchange (0.f)));
        o->setProperty ("wet", db (std::max (m.wetL.load(), m.wetR.load()))); o->setProperty ("wetL", db (m.wetL.load())); o->setProperty ("wetR", db (m.wetR.load()));
        o->setProperty ("out", db (std::max (m.outL.load(), m.outR.load()))); o->setProperty ("outPk", db (m.outPk.exchange (0.f))); o->setProperty ("wetPk", db (m.wetPk.exchange (0.f)));
        juce::Array<juce::var> e; for (auto& v : m.decayEnv) e.add (v.load()); o->setProperty ("env", e);
        return juce::var (o);
    }
private:
    rl::rv::Engine eng;
    std::array<std::atomic<float>*, 11> prm {};
};
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new ReverbProcessor(); }
