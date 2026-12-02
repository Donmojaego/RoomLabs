#include "PluginProcessor.h"
#include "PluginEditor.h"

using PID = juce::ParameterID; using NR = juce::NormalisableRange<float>;
static const char* kFields[13] = { "use", "on", "type", "freq", "gain", "q", "mode", "dyn", "range", "thr", "att", "rel", "solo" };
static const float kDefFreq[7] = { 80, 200, 500, 1000, 2500, 6000, 12000 };
static const int kSlopes[6] = { 6, 12, 18, 24, 36, 48 };

static juce::AudioProcessorValueTreeState::ParameterLayout makeLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout l;
    auto hz = juce::AudioParameterFloatAttributes().withLabel ("Hz"), db = juce::AudioParameterFloatAttributes().withLabel ("dB"), ms = juce::AudioParameterFloatAttributes().withLabel ("ms");
    NR fr (20.f, 20000.f, 0.f); fr.setSkewForCentre (1000.f);
    NR qr (0.1f, 18.f, 0.f); qr.setSkewForCentre (1.f);
    NR ar (0.1f, 200.f, 0.f); ar.setSkewForCentre (10.f);
    NR rr (5.f, 2000.f, 0.f); rr.setSkewForCentre (120.f);
    l.add (std::make_unique<juce::AudioParameterBool> (PID { "lcOn", 1 }, "Low Cut", false));
    NR lcr (10.f, 1000.f, 0.f); lcr.setSkewForCentre (80.f);
    l.add (std::make_unique<juce::AudioParameterFloat> (PID { "lcFreq", 1 }, "Low Cut Freq", lcr, 32.f, hz));
    l.add (std::make_unique<juce::AudioParameterChoice> (PID { "lcSlope", 1 }, "Low Cut Slope", juce::StringArray { "6 dB/oct", "12 dB/oct", "18 dB/oct", "24 dB/oct", "36 dB/oct", "48 dB/oct" }, 3));
    l.add (std::make_unique<juce::AudioParameterBool> (PID { "hcOn", 1 }, "High Cut", false));
    NR hcr (1000.f, 22000.f, 0.f); hcr.setSkewForCentre (8000.f);
    l.add (std::make_unique<juce::AudioParameterFloat> (PID { "hcFreq", 1 }, "High Cut Freq", hcr, 18000.f, hz));
    l.add (std::make_unique<juce::AudioParameterChoice> (PID { "hcSlope", 1 }, "High Cut Slope", juce::StringArray { "6 dB/oct", "12 dB/oct", "18 dB/oct", "24 dB/oct", "36 dB/oct", "48 dB/oct" }, 3));
    for (int i = 1; i <= eq7::kMaxBands; ++i)
    {
        const juce::String n (i), b = "Band " + n + " ";
        l.add (std::make_unique<juce::AudioParameterBool> (PID { "b" + n + "use", 1 }, b + "Used", i <= 7));
        l.add (std::make_unique<juce::AudioParameterBool> (PID { "b" + n + "on", 1 }, b + "On", true));
        l.add (std::make_unique<juce::AudioParameterChoice> (PID { "b" + n + "type", 1 }, b + "Type", juce::StringArray { "Bell", "Low Shelf", "High Shelf", "Notch", "Band Pass", "Tilt" }, 0));
        l.add (std::make_unique<juce::AudioParameterFloat> (PID { "b" + n + "freq", 1 }, b + "Freq", fr, i <= 7 ? kDefFreq[i - 1] : 1000.f, hz));
        l.add (std::make_unique<juce::AudioParameterFloat> (PID { "b" + n + "gain", 1 }, b + "Gain", NR (-24.f, 24.f, 0.01f), 0.f, db));
        l.add (std::make_unique<juce::AudioParameterFloat> (PID { "b" + n + "q", 1 }, b + "Q", qr, 1.f));
        l.add (std::make_unique<juce::AudioParameterChoice> (PID { "b" + n + "mode", 1 }, b + "Channel", juce::StringArray { "Stereo", "Mid", "Side", "Left", "Right" }, 0));
        l.add (std::make_unique<juce::AudioParameterBool> (PID { "b" + n + "dyn", 1 }, b + "Dynamic", false));
        l.add (std::make_unique<juce::AudioParameterFloat> (PID { "b" + n + "range", 1 }, b + "Dyn Range", NR (-24.f, 24.f, 0.1f), -6.f, db));
        l.add (std::make_unique<juce::AudioParameterFloat> (PID { "b" + n + "thr", 1 }, b + "Dyn Threshold", NR (-60.f, 0.f, 0.1f), -24.f, db));
        l.add (std::make_unique<juce::AudioParameterFloat> (PID { "b" + n + "att", 1 }, b + "Dyn Attack", ar, 10.f, ms));
        l.add (std::make_unique<juce::AudioParameterFloat> (PID { "b" + n + "rel", 1 }, b + "Dyn Release", rr, 120.f, ms));
        l.add (std::make_unique<juce::AudioParameterBool> (PID { "b" + n + "solo", 1 }, b + "Solo", false));
    }
    l.add (std::make_unique<juce::AudioParameterFloat> (PID { "out", 1 }, "Output", NR (-24.f, 24.f, 0.01f), 0.f, db));
    l.add (std::make_unique<juce::AudioParameterBool> (PID { "autoGain", 1 }, "Auto Gain", false));
    l.add (std::make_unique<juce::AudioParameterBool> (PID { "bypass", 1 }, "Bypass", false));
    return l;
}

Eq7Processor::Eq7Processor()
    : AudioProcessor (BusesProperties().withInput ("Input", juce::AudioChannelSet::stereo(), true).withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      state (*this, nullptr, "EQ7", makeLayout())
{
    for (int i = 0; i < eq7::kMaxBands; ++i) for (int k = 0; k < 13; ++k) bp[(size_t) i].f[k] = state.getRawParameterValue ("b" + juce::String (i + 1) + kFields[k]);
    lcOn = state.getRawParameterValue ("lcOn"); lcF = state.getRawParameterValue ("lcFreq"); lcS = state.getRawParameterValue ("lcSlope");
    hcOn = state.getRawParameterValue ("hcOn"); hcF = state.getRawParameterValue ("hcFreq"); hcS = state.getRawParameterValue ("hcSlope");
    out = state.getRawParameterValue ("out"); autoG = state.getRawParameterValue ("autoGain"); byp = state.getRawParameterValue ("bypass");
    license.start();
}

void Eq7Processor::readParams()
{
    eq7::Params p;
    for (int i = 0; i < eq7::kMaxBands; ++i)
    {
        auto& b = p.b[(size_t) i]; auto& f = bp[(size_t) i].f;
        b.use = f[0]->load() > .5f; b.on = f[1]->load() > .5f; b.type = (int) f[2]->load(); b.freq = f[3]->load(); b.gain = f[4]->load(); b.q = f[5]->load();
        b.place = (int) f[6]->load(); b.dyn = f[7]->load() > .5f; b.range = f[8]->load(); b.thr = f[9]->load(); b.attMs = f[10]->load(); b.relMs = f[11]->load(); b.solo = f[12]->load() > .5f;
    }
    p.lc = { lcOn->load() > .5f, lcF->load(), kSlopes[juce::jlimit (0, 5, (int) lcS->load())] };
    p.hc = { hcOn->load() > .5f, hcF->load(), kSlopes[juce::jlimit (0, 5, (int) hcS->load())] };
    p.outDb = out->load(); p.autoGain = autoG->load() > .5f; p.bypass = byp->load() > .5f;
    engine.setParams (p);
}

void Eq7Processor::processBlock (juce::AudioBuffer<float>& b, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals nd;
    readParams();
    const int n = b.getNumSamples();
    float* l = b.getWritePointer (0); float* r = b.getNumChannels() > 1 ? b.getWritePointer (1) : nullptr;
    engine.process (l, r ? r : l, n);   // mono : même canal des deux côtés
    if (! license.allowed()) { if (wasLicensed) b.applyGainRamp (0, n, 1.f, 0.f); else b.clear(); wasLicensed = false; } else wasLicensed = true;
}

void Eq7Processor::getStateInformation (juce::MemoryBlock& dest)
{
    auto s = state.copyState(); s.setProperty ("ui", juce::JSON::toString (ui, true), nullptr);
    if (auto xml = s.createXml()) copyXmlToBinary (*xml, dest);
}

void Eq7Processor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
    {
        auto s = juce::ValueTree::fromXml (*xml);
        if (s.isValid()) { ui = juce::JSON::parse (s.getProperty ("ui").toString()); state.replaceState (s); }
    }
}

juce::AudioProcessorEditor* Eq7Processor::createEditor() { return new Eq7Editor (*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new Eq7Processor(); }
