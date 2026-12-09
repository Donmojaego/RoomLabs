#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "engine/Presets.h"

using APF = juce::AudioParameterFloat; using APB = juce::AudioParameterBool; using APC = juce::AudioParameterChoice; using PID = juce::ParameterID; using NR = juce::NormalisableRange<float>;
static NR skew (float a, float b, float c) { NR r (a, b, 0.f); r.setSkewForCentre (c); return r; }
static juce::AudioProcessorValueTreeState::ParameterLayout layout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout l; const auto db = juce::AudioParameterFloatAttributes().withLabel ("dB");
    l.add (std::make_unique<APF> (PID { "threshold", 1 }, "Threshold", NR (-60.f, 0.f, .1f), -30.f, db));
    l.add (std::make_unique<APF> (PID { "range", 1 }, "Range", NR (0.f, 24.f, .1f), 8.f, db));
    l.add (std::make_unique<APF> (PID { "focus", 1 }, "Focus", skew (2000.f, 16000.f, 6500.f), 6500.f, juce::AudioParameterFloatAttributes().withLabel ("Hz")));
    l.add (std::make_unique<APC> (PID { "mode", 1 }, "Mode", juce::StringArray { "Split", "Wide", "Spectral" }, 0));
    l.add (std::make_unique<APB> (PID { "delta", 1 }, "Delta", false));
    l.add (std::make_unique<APB> (PID { "hq", 1 }, "Aigle Royal (haute precision)", false));
    return l;
}

SiflorProcessor::SiflorProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", juce::AudioChannelSet::stereo(), true).withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      state (*this, nullptr, "SiflorDSR", layout())
{
    license.start();
    pThr = state.getRawParameterValue ("threshold"); pRange = state.getRawParameterValue ("range"); pFocus = state.getRawParameterValue ("focus");
    pMode = state.getRawParameterValue ("mode"); pDelta = state.getRawParameterValue ("delta"); pHq = state.getRawParameterValue ("hq");
}

bool SiflorProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    const auto i = l.getMainInputChannelSet(), o = l.getMainOutputChannelSet();
    if (o != juce::AudioChannelSet::mono() && o != juce::AudioChannelSet::stereo()) return false;
    if (i != juce::AudioChannelSet::mono() && i != juce::AudioChannelSet::stereo()) return false;
    return ! (i == juce::AudioChannelSet::stereo() && o == juce::AudioChannelSet::mono());
}

void SiflorProcessor::prepareToPlay (double sr, int block)
{
    engine.prepare (sr, block);
    latHq = pHq->load() > .5f; setLatencySamples (sf::Engine::latencyFor (latHq));
    for (auto& s : scratch) s.assign ((size_t) juce::jmax (1, block), 0.f);
}

void SiflorProcessor::processBlock (juce::AudioBuffer<float>& b, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals nd;
    const int nIn = getTotalNumInputChannels(), nOut = getTotalNumOutputChannels(), n = b.getNumSamples();
    sf::Params q; q.thresholdDb = pThr->load (std::memory_order_relaxed); q.rangeDb = pRange->load (std::memory_order_relaxed);
    q.focusHz = pFocus->load (std::memory_order_relaxed); q.mode = (int) pMode->load (std::memory_order_relaxed); q.delta = pDelta->load (std::memory_order_relaxed) > .5f;
    q.hq = pHq->load (std::memory_order_relaxed) > .5f;
    if (q.hq != latHq) { latHq = q.hq; setLatencySamples (sf::Engine::latencyFor (latHq)); engine.reset(); }   // l'hôte recompense la latence (2048 éch.)
    engine.setParams (q);
    const int chunk = (int) scratch[0].size();
    for (int o = 0; o < n; o += chunk)
    {
        const int m = juce::jmin (chunk, n - o);
        for (int c = 0; c < juce::jmin (2, nIn); ++c) std::copy_n (b.getReadPointer (c, o), m, scratch[c].data());
        const float* inS[2] = { scratch[0].data(), scratch[nIn > 1 ? 1 : 0].data() };
        float* out[2] = { b.getWritePointer (0, o), b.getWritePointer (juce::jmin (1, b.getNumChannels() - 1), o) };
        engine.process (inS, juce::jmax (1, nIn), out, juce::jlimit (1, 2, nOut), m);
    }
    for (int c = nOut; c < b.getNumChannels(); ++c) b.clear (c, 0, n);
    if (! license.allowed()) { if (licOk) b.applyGainRamp (0, n, 1.f, 0.f); else b.clear(); licOk = false; } else licOk = true;
}

int SiflorProcessor::getNumPrograms() { return sf::kNumPresets; }
const juce::String SiflorProcessor::getProgramName (int i) { return juce::isPositiveAndBelow (i, sf::kNumPresets) ? juce::String::fromUTF8 (sf::kPresets[i].name) : juce::String(); }
void SiflorProcessor::setCurrentProgram (int i) { loadPreset (i); }

void SiflorProcessor::loadPreset (int i)
{
    if (! juce::isPositiveAndBelow (i, sf::kNumPresets)) return;
    currentPreset = i; const auto& pr = sf::kPresets[i];
    auto set = [this] (const char* id, float v) { if (auto* prm = dynamic_cast<juce::RangedAudioParameter*> (state.getParameter (id))) { prm->beginChangeGesture(); prm->setValueNotifyingHost (prm->convertTo0to1 (v)); prm->endChangeGesture(); } };
    set ("threshold", pr.thr); set ("range", pr.range); set ("focus", pr.focus); set ("mode", (float) pr.mode); set ("delta", 0.f);
}

void SiflorProcessor::getStateInformation (juce::MemoryBlock& d)
{
    auto t = state.copyState(); t.setProperty ("ui", juce::JSON::toString (ui, true), nullptr); t.setProperty ("preset", currentPreset, nullptr);
    if (auto x = t.createXml()) copyXmlToBinary (*x, d);
}
void SiflorProcessor::setStateInformation (const void* data, int size)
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
juce::AudioProcessorEditor* SiflorProcessor::createEditor() { return new SiflorEditor (*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new SiflorProcessor(); }
