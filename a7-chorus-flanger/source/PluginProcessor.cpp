#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "engine/A7Engine.h"
#include <tuple>

using APF = juce::AudioParameterFloat; using APB = juce::AudioParameterBool; using APC = juce::AudioParameterChoice; using PID = juce::ParameterID; using NR = juce::NormalisableRange<float>;
static NR skew (float a, float b, float c) { NR r (a, b, 0.f); r.setSkewForCentre (c); return r; }
// identifiants figés (automation, presets, sessions)
static const juce::StringArray kIds { "mode", "bypass", "chRate", "chDepth", "chFb", "chMix", "chSync", "chDiv", "flRate", "flDepth", "flFb", "flMix", "flSync", "flDiv" };
static const juce::StringArray kDivs { "2 mesures", "1 mesure", "1/2", "1/4", "1/8", "1/16" };

static juce::AudioProcessorValueTreeState::ParameterLayout layout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout l; const auto pc = juce::AudioParameterFloatAttributes().withLabel ("%");
    l.add (std::make_unique<APC> (PID { "mode", 1 }, "Mode", juce::StringArray { "Chorus", "Flanger", "Dual" }, 0));
    l.add (std::make_unique<APB> (PID { "bypass", 1 }, "Bypass", false));
    for (auto [p, n, r, d, f, m] : { std::tuple { "ch", "Chorus", .82f, 46.f, 10.f, 43.f }, std::tuple { "fl", "Flanger", .54f, 62.f, 42.f, 54.f } })
    {
        const juce::String P (p), N (n);
        l.add (std::make_unique<APF> (PID { P + "Rate", 1 }, N + " Rate", skew (.05f, 8.f, .8f), r, juce::AudioParameterFloatAttributes().withLabel ("Hz")));
        l.add (std::make_unique<APF> (PID { P + "Depth", 1 }, N + " Depth", NR (0.f, 100.f, .1f), d, pc));
        l.add (std::make_unique<APF> (PID { P + "Fb", 1 }, N + " Feedback", NR (-85.f, 85.f, .1f), f, pc));
        l.add (std::make_unique<APF> (PID { P + "Mix", 1 }, N + " Mix", NR (0.f, 100.f, .1f), m, pc));
        l.add (std::make_unique<APB> (PID { P + "Sync", 1 }, N + " Sync", false));
        l.add (std::make_unique<APC> (PID { P + "Div", 1 }, N + " Division", kDivs, 3));
    }
    return l;
}

A7Processor::A7Processor()
    : AudioProcessor (BusesProperties().withInput ("Input", juce::AudioChannelSet::stereo(), true).withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      state (*this, nullptr, "A7ChorusFlanger", layout())
{
    license.start();
    for (auto& id : kIds) raw.push_back (state.getRawParameterValue (id));
    currentPreset = 1;
}

bool A7Processor::isBusesLayoutSupported (const BusesLayout& l) const
{
    const auto i = l.getMainInputChannelSet(), o = l.getMainOutputChannelSet();
    if (o != juce::AudioChannelSet::mono() && o != juce::AudioChannelSet::stereo()) return false;
    if (i != juce::AudioChannelSet::mono() && i != juce::AudioChannelSet::stereo()) return false;
    return ! (i == juce::AudioChannelSet::stereo() && o == juce::AudioChannelSet::mono());
}

void A7Processor::prepareToPlay (double sr, int block) { engine.prepare (sr, juce::jmax (block, 4096)); }

void A7Processor::processBlock (juce::AudioBuffer<float>& b, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals nd;
    auto v = [this] (int i) { return raw[(size_t) i]->load (std::memory_order_relaxed); };
    a7::Params q; q.mode = (int) v (0); q.bypass = v (1) > .5f;
    auto bank = [&] (int o) { a7::Bank k; k.rate = v (o); k.depth = v (o + 1) * .01f; k.feedback = v (o + 2) * .01f; k.mix = v (o + 3) * .01f; k.sync = v (o + 4) > .5f; k.div = (int) v (o + 5); return k; };
    q.ch = bank (2); q.fl = bank (8);
    if (auto* ph = getPlayHead()) if (auto pos = ph->getPosition()) if (auto bpm = pos->getBpm()) q.bpm = *bpm;
    engine.setParams (q);
    const int nIn = getTotalNumInputChannels(), nOut = getTotalNumOutputChannels(), n = b.getNumSamples();
    if (nIn == 1 && nOut == 2) b.copyFrom (1, 0, b, 0, 0, n);                // mono → stéréo
    engine.process (b.getWritePointer (0), b.getWritePointer (juce::jmin (1, b.getNumChannels() - 1)), juce::jmin (2, nOut), n);
    for (int c = nOut; c < b.getNumChannels(); ++c) b.clear (c, 0, n);
    if (! license.allowed()) { if (licOk) b.applyGainRamp (0, n, 1.f, 0.f); else b.clear(); licOk = false; } else licOk = true;
}

int A7Processor::getNumPrograms() { return 8; }
const juce::String A7Processor::getProgramName (int i) { return juce::isPositiveAndBelow (i, 8) ? juce::String (a7::kPresets[i].name) : juce::String(); }
void A7Processor::setCurrentProgram (int i) { loadPreset (i); }

void A7Processor::loadPreset (int i)
{   // ne touche que la banque du preset ; en mode simple, charger l'autre banque sélectionne ce mode ; en DUAL on reste en DUAL
    if (! juce::isPositiveAndBelow (i, 8)) return;
    currentPreset = i; const auto& pr = a7::kPresets[i]; const bool ch = pr.bank[0] == 'C';
    auto set = [this] (const juce::String& id, float val) { if (auto* prm = dynamic_cast<juce::RangedAudioParameter*> (state.getParameter (id))) { prm->beginChangeGesture(); prm->setValueNotifyingHost (prm->convertTo0to1 (val)); prm->endChangeGesture(); } };
    const juce::String P = ch ? "ch" : "fl";
    set (P + "Rate", pr.rate); set (P + "Depth", pr.depth * 100.f); set (P + "Fb", pr.fb * 100.f); set (P + "Mix", pr.mix * 100.f); set (P + "Sync", 0.f);
    if ((int) raw[0]->load() != 2) set ("mode", ch ? 0.f : 1.f);
}

void A7Processor::getStateInformation (juce::MemoryBlock& d)
{
    auto t = state.copyState(); t.setProperty ("ui", juce::JSON::toString (ui, true), nullptr); t.setProperty ("preset", currentPreset, nullptr);
    if (auto x = t.createXml()) copyXmlToBinary (*x, d);
}
void A7Processor::setStateInformation (const void* data, int size)
{
    auto x = getXmlFromBinary (data, size); if (! x) return; auto t = juce::ValueTree::fromXml (*x); if (! t.hasType (state.state.getType())) return;
    ui = juce::JSON::parse (t.getProperty ("ui", "{}").toString()); currentPreset = (int) t.getProperty ("preset", 0);
    t.removeProperty ("ui", nullptr); t.removeProperty ("preset", nullptr); state.replaceState (t);
    // les paramètres à crans (bool, choix) gardent sinon leur valeur normalisée intermédiaire quand la valeur réelle ne change pas
    for (auto* prm : getParameters())
        if (auto* r = dynamic_cast<juce::RangedAudioParameter*> (prm))
            if (auto* raw = state.getRawParameterValue (r->getParameterID()))
                if (std::abs (r->getValue() - r->convertTo0to1 (raw->load())) > 1e-6f) r->setValueNotifyingHost (r->convertTo0to1 (raw->load()));
}
juce::AudioProcessorEditor* A7Processor::createEditor() { return new A7Editor (*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new A7Processor(); }
