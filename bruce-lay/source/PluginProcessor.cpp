#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "engine/Presets.h"

using APF = juce::AudioParameterFloat; using APB = juce::AudioParameterBool; using APC = juce::AudioParameterChoice; using PID = juce::ParameterID; using NR = juce::NormalisableRange<float>;
static NR skew (float a, float b, float c) { NR r (a, b, 0.f); r.setSkewForCentre (c); return r; }
static juce::StringArray divNames() { juce::StringArray s; for (int i = 0; i < bl::kNumDivs; ++i) s.add (bl::kDivs[i].name); return s; }

static juce::AudioProcessorValueTreeState::ParameterLayout layout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout l; const auto ms = juce::AudioParameterFloatAttributes().withLabel ("ms");
    l.add (std::make_unique<APB> (PID { "sync", 1 }, "Sync", true));
    l.add (std::make_unique<APC> (PID { "div", 1 }, "Division", divNames(), 7));
    l.add (std::make_unique<APC> (PID { "divR", 1 }, "Division R", divNames(), 7));
    l.add (std::make_unique<APF> (PID { "time", 1 }, "Time", skew (1.f, 2000.f, 300.f), 375.f, ms));
    l.add (std::make_unique<APF> (PID { "timeR", 1 }, "Time R", skew (1.f, 2000.f, 300.f), 375.f, ms));
    l.add (std::make_unique<APF> (PID { "feedback", 1 }, "Feedback", NR (0.f, .95f, .001f), .45f));
    l.add (std::make_unique<APF> (PID { "feedbackR", 1 }, "Feedback R", NR (0.f, .95f, .001f), .45f));
    l.add (std::make_unique<APF> (PID { "predelay", 1 }, "Pre-delay", skew (0.f, 500.f, 80.f), 0.f, ms));
    l.add (std::make_unique<APF> (PID { "mix", 1 }, "Mix", NR (0.f, 1.f, .001f), .30f));
    l.add (std::make_unique<APF> (PID { "output", 1 }, "Output", NR (-24.f, 6.f, .01f), 0.f, juce::AudioParameterFloatAttributes().withLabel ("dB")));
    l.add (std::make_unique<APC> (PID { "mode", 1 }, "Mode", juce::StringArray { "Stereo", "Ping-Pong", "Mono", "Mono to Stereo" }, 0));
    l.add (std::make_unique<APB> (PID { "link", 1 }, "L/R Link", true));
    l.add (std::make_unique<juce::AudioParameterInt> (PID { "taps", 1 }, "Echoes", 1, bl::kTaps, 5));
    for (int i = 1; i <= bl::kTaps; ++i)
    {
        l.add (std::make_unique<APF> (PID { "tap" + juce::String (i), 1 }, "Echo " + juce::String (i) + " level", NR (0.f, 1.f, .001f), 1.f));
        l.add (std::make_unique<APB> (PID { "fx" + juce::String (i), 1 }, "Echo " + juce::String (i) + " FX", true));
    }
    l.add (std::make_unique<APB> (PID { "eqOn", 1 }, "EQ", false));
    l.add (std::make_unique<APF> (PID { "eqLow", 1 }, "EQ Low Cut", skew (20.f, 2000.f, 200.f), 150.f, juce::AudioParameterFloatAttributes().withLabel ("Hz")));
    l.add (std::make_unique<APF> (PID { "eqHigh", 1 }, "EQ High Cut", skew (1000.f, 20000.f, 5000.f), 7000.f, juce::AudioParameterFloatAttributes().withLabel ("Hz")));
    l.add (std::make_unique<APB> (PID { "pitchOn", 1 }, "Pitch", false));
    l.add (std::make_unique<APF> (PID { "pitch", 1 }, "Pitch Shift", NR (-12.f, 12.f, 1.f), 12.f, juce::AudioParameterFloatAttributes().withLabel ("st")));
    l.add (std::make_unique<APB> (PID { "verbOn", 1 }, "Reverb", false));
    l.add (std::make_unique<APF> (PID { "verb", 1 }, "Reverb Amount", NR (0.f, 1.f, .001f), .35f));
    l.add (std::make_unique<APB> (PID { "stutOn", 1 }, "Stutter", false));
    l.add (std::make_unique<APC> (PID { "stutDiv", 1 }, "Stutter Rate", divNames(), 4));
    return l;
}

BruceProcessor::BruceProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", juce::AudioChannelSet::stereo(), true).withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      state (*this, nullptr, "BruceLay", layout())
{
    license.start();
    for (int i = 0; i < bl::kTaps; ++i) { tapP[i] = state.getRawParameterValue ("tap" + juce::String (i + 1)); fxP[i] = state.getRawParameterValue ("fx" + juce::String (i + 1)); }
}

bool BruceProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{   // mono → mono, mono → stéréo, stéréo → stéréo (l'hôte choisit ; « auto » respecte son entrée et sa sortie)
    const auto i = l.getMainInputChannelSet(), o = l.getMainOutputChannelSet();
    if (o != juce::AudioChannelSet::mono() && o != juce::AudioChannelSet::stereo()) return false;
    if (i != juce::AudioChannelSet::mono() && i != juce::AudioChannelSet::stereo()) return false;
    return ! (i == juce::AudioChannelSet::stereo() && o == juce::AudioChannelSet::mono());
}

void BruceProcessor::prepareToPlay (double sr, int block)
{
    engine.prepare (sr, block);
    for (auto& s : scratch) s.assign ((size_t) juce::jmax (1, block), 0.f);
}

void BruceProcessor::processBlock (juce::AudioBuffer<float>& b, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals nd;
    const int nIn = getTotalNumInputChannels(), nOut = getTotalNumOutputChannels(), n = b.getNumSamples();
    if (auto* ph = getPlayHead()) if (auto pos = ph->getPosition())
    {
        if (auto bpm = pos->getBpm()) hostBpm.store (*bpm);
        hostPlaying.store (pos->getIsPlaying());
    }
    bl::Params q; q.sync = p ("sync") > .5f; q.div = (int) p ("div"); q.divR = (int) p ("divR"); q.timeMs = p ("time"); q.timeRMs = p ("timeR");
    q.bpm = hostBpm.load(); q.feedback = p ("feedback"); q.feedbackR = p ("feedbackR"); q.predelayMs = p ("predelay"); q.mix = p ("mix"); q.outputDb = p ("output");
    q.mode = (int) p ("mode"); q.link = p ("link") > .5f; q.tapsOn = (int) p ("taps");
    for (int i = 0; i < bl::kTaps; ++i) { q.tapLevel[(size_t) i] = tapP[i]->load (std::memory_order_relaxed); q.tapFx[(size_t) i] = fxP[i]->load (std::memory_order_relaxed) > .5f; }
    q.eqOn = p ("eqOn") > .5f; q.eqLowHz = p ("eqLow"); q.eqHighHz = p ("eqHigh"); q.pitchOn = p ("pitchOn") > .5f; q.pitchSemi = p ("pitch");
    q.verbOn = p ("verbOn") > .5f; q.verbAmt = p ("verb"); q.stutOn = p ("stutOn") > .5f; q.stutDiv = (int) p ("stutDiv");
    engine.setParams (q);
    // traitement par morceaux de la taille préparée (aucune allocation si l'hôte envoie un bloc plus grand)
    const int chunk = (int) scratch[0].size();
    for (int o = 0; o < n; o += chunk)
    {
        const int m = juce::jmin (chunk, n - o);
        for (int c = 0; c < juce::jmin (2, nIn); ++c) std::copy_n (b.getReadPointer (c, o), m, scratch[c].data());   // copie : entrée et sortie partagent la mémoire
        const float* inS[2] = { scratch[0].data(), scratch[nIn > 1 ? 1 : 0].data() };
        float* out[2] = { b.getWritePointer (0, o), b.getWritePointer (juce::jmin (1, b.getNumChannels() - 1), o) };
        engine.process (inS, juce::jmax (1, nIn), out, juce::jmax (1, nOut), m);
    }
    for (int c = nOut; c < b.getNumChannels(); ++c) b.clear (c, 0, n);
    if (! license.allowed()) { if (licOk) b.applyGainRamp (0, n, 1.f, 0.f); else b.clear(); licOk = false; } else licOk = true;
}

int BruceProcessor::getNumPrograms() { return bl::kNumPresets; }
const juce::String BruceProcessor::getProgramName (int i) { return juce::isPositiveAndBelow (i, bl::kNumPresets) ? bl::kPresets[i].name : ""; }
void BruceProcessor::setCurrentProgram (int i) { loadPreset (i); }

void BruceProcessor::loadPreset (int i)
{
    if (! juce::isPositiveAndBelow (i, bl::kNumPresets)) return;
    currentPreset = i; const auto& pr = bl::kPresets[i];
    auto set = [this] (const char* id, float v) { if (auto* prm = dynamic_cast<juce::RangedAudioParameter*> (state.getParameter (id))) { prm->beginChangeGesture(); prm->setValueNotifyingHost (prm->convertTo0to1 (v)); prm->endChangeGesture(); } };
    set ("sync", pr.sync); set ("div", (float) pr.div); set ("divR", (float) pr.div); set ("time", pr.timeMs); set ("timeR", pr.timeMs);
    set ("feedback", pr.fb); set ("feedbackR", pr.fb); set ("predelay", pr.pre); set ("mix", pr.mix); set ("mode", (float) pr.mode); set ("link", 1); set ("taps", (float) pr.taps);
    for (int t = 0; t < bl::kTaps; ++t) { set (("tap" + juce::String (t + 1)).toRawUTF8(), pr.lv[t]); set (("fx" + juce::String (t + 1)).toRawUTF8(), 1); }
    set ("eqOn", pr.eq); set ("eqLow", pr.lo); set ("eqHigh", pr.hi); set ("pitchOn", pr.pitch); set ("pitch", pr.semi);
    set ("verbOn", pr.verb); set ("verb", pr.vamt); set ("stutOn", pr.stut); set ("stutDiv", (float) pr.sdiv);
}

void BruceProcessor::getStateInformation (juce::MemoryBlock& d)
{
    auto t = state.copyState(); t.setProperty ("ui", juce::JSON::toString (ui, true), nullptr); t.setProperty ("preset", currentPreset, nullptr);
    if (auto x = t.createXml()) copyXmlToBinary (*x, d);
}
void BruceProcessor::setStateInformation (const void* data, int size)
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
juce::AudioProcessorEditor* BruceProcessor::createEditor() { return new BruceEditor (*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new BruceProcessor(); }
