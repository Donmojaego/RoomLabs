#include "PluginProcessor.h"
#include "PluginEditor.h"

using PID = juce::ParameterID; using NR = juce::NormalisableRange<float>;

static juce::AudioProcessorValueTreeState::ParameterLayout makeLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout l;
    auto db = juce::AudioParameterFloatAttributes().withLabel ("dB");
    l.add (std::make_unique<juce::AudioParameterFloat> (PID { "inputGainDb", 1 }, "Input", NR (-24.f, 24.f, 0.01f), 0.f, db));
    l.add (std::make_unique<juce::AudioParameterFloat> (PID { "outputCeilingDbtp", 1 }, "Output (ceiling)", NR (-12.f, 0.f, 0.01f), -0.3f,
                                                         juce::AudioParameterFloatAttributes().withLabel ("dBTP")));
    NR rr (10.f, 1000.f, 0.f); rr.setSkewForCentre (100.f);           // course logarithmique : précision sur les temps courts
    l.add (std::make_unique<juce::AudioParameterFloat> (PID { "releaseMs", 1 }, "Release", rr, 100.f, juce::AudioParameterFloatAttributes().withLabel ("ms")));
    l.add (std::make_unique<juce::AudioParameterBool> (PID { "linkInputOutput", 1 }, "Link", false));
#if RL_IS_L701
    l.add (std::make_unique<juce::AudioParameterBool> (PID { "loudnessEnabled", 1 }, "Loudness", false));
    l.add (std::make_unique<juce::AudioParameterFloat> (PID { "loudnessTargetLufs", 1 }, "Loudness Target", NR (-24.f, -8.f, 0.1f), -14.f,
                                                         juce::AudioParameterFloatAttributes().withLabel ("LUFS")));
    l.add (std::make_unique<juce::AudioParameterChoice> (PID { "responseMode", 1 }, "Response", juce::StringArray { "Analog", "Optical", "Electro", "Digital" }, 1));
#endif
    l.add (std::make_unique<juce::AudioParameterBool> (PID { "bypass", 1 }, "Bypass", false));
    return l;
}

LimiterProcessor::LimiterProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", juce::AudioChannelSet::stereo(), true).withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      state (*this, nullptr, RL_IS_L701 ? "L701" : "L7", makeLayout())
{
    inP = state.getRawParameterValue ("inputGainDb"); ceilP = state.getRawParameterValue ("outputCeilingDbtp"); relP = state.getRawParameterValue ("releaseMs");
#if RL_IS_L701
    loudOnP = state.getRawParameterValue ("loudnessEnabled"); targetP = state.getRawParameterValue ("loudnessTargetLufs"); modeP = state.getRawParameterValue ("responseMode");
#endif
    engine.setHasLoudness (RL_IS_L701);
    license.start();
}

void LimiterProcessor::prepareToPlay (double sampleRate, int block)
{
    engine.prepare (sampleRate, block, getTotalNumOutputChannels());
    setLatencySamples (engine.latencySamples());              // latence du lookahead annoncée au DAW
    delayBypass.setSize (2, juce::jmax (1, engine.latencySamples())); delayBypass.clear(); dbW = 0;
}

void LimiterProcessor::processBlock (juce::AudioBuffer<float>& b, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals nd;
    rl7::Params p;
    p.inputDb = inP->load(); p.ceilingDbtp = ceilP->load(); p.releaseMs = relP->load();
#if RL_IS_L701
    p.loudnessOn = loudOnP->load() > .5f; p.targetLufs = targetP->load(); p.mode = (rl7::Mode) juce::jlimit (0, 3, (int) modeP->load());
#else
    p.mode = rl7::Mode::L7;
#endif
    engine.setParams (p);
    // remise à zéro propre de la mesure de loudness au démarrage du transport ou sur demande (bouton de l'interface)
    if (auto* ph = getPlayHead()) if (auto pos = ph->getPosition()) { const bool pl = pos->getIsPlaying(); if (pl && ! wasPlaying) engine.loud.reset(); wasPlaying = pl; }
    if (resetLoudness.exchange (false)) engine.loud.reset();
    if (wasBypassed) { engine.reset(); wasBypassed = false; }
    const int n = b.getNumSamples();
    float* l = b.getWritePointer (0); float* r = b.getNumChannels() > 1 ? b.getWritePointer (1) : nullptr;
    engine.process (l, r, n);
    if (! license.allowed()) { if (wasLicensed) b.applyGainRamp (0, n, 1.f, 0.f); else b.clear(); wasLicensed = false; } else wasLicensed = true;
}

// contournement : même latence que le traitement (le DAW compense toujours la même valeur)
void LimiterProcessor::processBlockBypassed (juce::AudioBuffer<float>& b, juce::MidiBuffer&)
{
    wasBypassed = true;
    const int L = delayBypass.getNumSamples(), n = b.getNumSamples();
    for (int c = 0; c < juce::jmin (2, b.getNumChannels()); ++c)
    {
        auto* x = b.getWritePointer (c); auto* d = delayBypass.getWritePointer (c); int w = dbW;
        for (int i = 0; i < n; ++i) { const float y = d[w]; d[w] = x[i]; x[i] = y; w = (w + 1) % L; }
    }
    dbW = (dbW + n) % L;
}

void LimiterProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    auto s = state.copyState(); s.setProperty ("ui", juce::JSON::toString (ui, true), nullptr);
    if (auto xml = s.createXml()) copyXmlToBinary (*xml, dest);
}

void LimiterProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
    {
        auto s = juce::ValueTree::fromXml (*xml);
        if (s.isValid()) { ui = juce::JSON::parse (s.getProperty ("ui").toString()); state.replaceState (s); engine.loud.reset(); }
    }
}

juce::AudioProcessorEditor* LimiterProcessor::createEditor() { return new LimiterEditor (*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new LimiterProcessor(); }
