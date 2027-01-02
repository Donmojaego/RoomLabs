#include "SoloProcessor.h"
#include "SoloEditor.h"
#include "../source/ui/Ampli7Catalog.h"

Ampli7SoloProcessor::Ampli7SoloProcessor()
    : AudioProcessor(BusesProperties()
                         .withInput("Input", juce::AudioChannelSet::stereo(), true)
                         .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      apvts_(*this, nullptr, "Ampli7SoloParams", createParameterLayout())
{
    p_.inputDb  = apvts_.getRawParameterValue("input_db");
    p_.outputDb = apvts_.getRawParameterValue("output_db");
    p_.ampModel = apvts_.getRawParameterValue("amp_model");
    p_.power    = apvts_.getRawParameterValue("power");
    p_.analog   = apvts_.getRawParameterValue("analog");
    p_.gain     = apvts_.getRawParameterValue("gain");
    p_.bass     = apvts_.getRawParameterValue("bass");
    p_.middle   = apvts_.getRawParameterValue("middle");
    p_.treble   = apvts_.getRawParameterValue("treble");
    p_.presence = apvts_.getRawParameterValue("presence");
    p_.master   = apvts_.getRawParameterValue("master");
    for (int s = 0; s < kNumFxSlots; ++s) {
        const auto pfx = "fx" + juce::String(s) + "_";
        p_.fx[s].type   = apvts_.getRawParameterValue(pfx + "type");
        p_.fx[s].bypass = apvts_.getRawParameterValue(pfx + "bypass");
        p_.fx[s].p1     = apvts_.getRawParameterValue(pfx + "p1");
        p_.fx[s].p2     = apvts_.getRawParameterValue(pfx + "p2");
        p_.fx[s].p3     = apvts_.getRawParameterValue(pfx + "p3");
    }
    license_.start();
}

juce::AudioProcessorValueTreeState::ParameterLayout Ampli7SoloProcessor::createParameterLayout() {
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;

    juce::StringArray ampNames {
        "Brit Plexi 700", "Citrus Rocker 70", "Ampeg SVT-7 Pro", "Recto Twin 77",
        "Tweed Deluxe 59", "AC Chime 30", "SLO Crusher 100", "Rebel 5150"
    };
    params.push_back(std::make_unique<juce::AudioParameterChoice>("amp_model", juce::String::fromUTF8("Mod\xC3\xA8le Ampli"), ampNames, 0));
    params.push_back(std::make_unique<juce::AudioParameterBool>("power", "Power", true));
    params.push_back(std::make_unique<juce::AudioParameterBool>("fx_open", "FX Rack", true));

    params.push_back(std::make_unique<juce::AudioParameterFloat>("input_db",  "Input",  juce::NormalisableRange<float>(-18.0f, 18.0f, 0.1f), 0.0f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>("analog",    "Analog", juce::NormalisableRange<float>(0.0f, 1.0f, 0.01f), 0.30f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>("output_db", "Output", juce::NormalisableRange<float>(-18.0f, 12.0f, 0.1f), 0.0f));

    params.push_back(std::make_unique<juce::AudioParameterFloat>("gain",     "Gain",     0.0f, 1.0f, 0.55f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>("bass",     "Bass",     0.0f, 1.0f, 0.50f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>("middle",   "Middle",   0.0f, 1.0f, 0.58f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>("treble",   "Treble",   0.0f, 1.0f, 0.62f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>("presence", "Presence", 0.0f, 1.0f, 0.52f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>("master",   "Master",   0.0f, 1.0f, 0.65f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>("extra",    "Extra",    0.0f, 1.0f, 0.55f));

    const int defaultFx[kNumFxSlots] = { 1 /* Overdrive */, 21 /* Compressor */, 16 /* Delay */ };
    for (int s = 0; s < kNumFxSlots; ++s) {
        const auto pfx = "fx" + juce::String(s) + "_";
        params.push_back(std::make_unique<juce::AudioParameterInt>(pfx + "type", "FX Type", 0, 28, defaultFx[s]));
        params.push_back(std::make_unique<juce::AudioParameterBool>(pfx + "bypass", "FX Bypass", false));
        params.push_back(std::make_unique<juce::AudioParameterFloat>(pfx + "p1", "P1", 0.0f, 1.0f, 0.52f));
        params.push_back(std::make_unique<juce::AudioParameterFloat>(pfx + "p2", "P2", 0.0f, 1.0f, 0.50f));
        params.push_back(std::make_unique<juce::AudioParameterFloat>(pfx + "p3", "P3", 0.0f, 1.0f, 0.55f));
    }

    return { params.begin(), params.end() };
}

void Ampli7SoloProcessor::prepareToPlay(double sampleRate, int samplesPerBlock) {
    engine_.prepare(sampleRate, samplesPerBlock);
    engine_.setActivePedalCount(kNumFxSlots);
    rla::CabMicParams cab;
    cab.cab = rla::CabType::Cab4x12Vintage;
    cab.mic = rla::MicType::Dynamic57;
    cab.air = 0.25f;
    engine_.setCabMicParams(cab);
}

bool Ampli7SoloProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const {
    const auto in = layouts.getMainInputChannelSet();
    const auto out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo())
        return false;
    return in == out || (in == juce::AudioChannelSet::mono() && out == juce::AudioChannelSet::stereo());
}

void Ampli7SoloProcessor::syncEngineFromParams() {
    auto load = [](const std::atomic<float>* a, float def = 0.0f) noexcept {
        return a ? a->load(std::memory_order_relaxed) : def;
    };

    rla::Ampli7GlobalParams gp;
    gp.inputGainDb = load(p_.inputDb);
    gp.outputGainDb = load(p_.outputDb);
    gp.prePostRouting = false;
    engine_.setGlobalParams(gp);

    rla::AmpHeadParams ap;
    ap.model = static_cast<rla::AmpModel>(juce::jlimit(0, 7, static_cast<int>(load(p_.ampModel))));
    ap.powerOn = load(p_.power, 1.0f) > 0.5f;
    ap.analogLevel = load(p_.analog, 0.3f);
    ap.gain = load(p_.gain, 0.55f);
    ap.bass = load(p_.bass, 0.5f);
    ap.middle = load(p_.middle, 0.58f);
    ap.treble = load(p_.treble, 0.62f);
    ap.presence = load(p_.presence, 0.52f);
    ap.master = load(p_.master, 0.65f);
    engine_.setAmpParams(ap);

    for (int s = 0; s < kNumFxSlots; ++s) {
        const auto& fp = p_.fx[s];
        rla::PedalSlotParams pp;
        pp.type = static_cast<rla::PedalType>(juce::jlimit(0, 28, static_cast<int>(load(fp.type))));
        pp.bypassed = load(fp.bypass) > 0.5f;
        pp.p1 = load(fp.p1, 0.5f);
        pp.p2 = load(fp.p2, 0.5f);
        pp.p3 = load(fp.p3, 0.5f);
        engine_.setPedalSlot(s, pp);
    }
}

void Ampli7SoloProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer&) {
    juce::ScopedNoDenormals noDenormals;

    if (!license_.allowed()) {
        buffer.clear();
        return;
    }

    syncEngineFromParams();

    const int n = buffer.getNumSamples();
    const int ch = buffer.getNumChannels();
    if (ch <= 0 || n <= 0) return;

    if (ch == 1) {
        engine_.process(buffer.getWritePointer(0), nullptr, n);
    } else {
        engine_.process(buffer.getWritePointer(0), buffer.getWritePointer(1), n);
        for (int c = 2; c < ch; ++c) buffer.clear(c, 0, n);
    }
}

void Ampli7SoloProcessor::setCurrentProgram(int index) {
    currentPreset_.store(juce::jlimit(0, 4, index));
    struct PresetDef { float g, b, m, t, p, ma; };
    static constexpr PresetDef kPresets[5] = {
        {0.55f, 0.50f, 0.58f, 0.62f, 0.52f, 0.65f},
        {0.25f, 0.48f, 0.54f, 0.66f, 0.56f, 0.72f},
        {0.66f, 0.56f, 0.64f, 0.62f, 0.54f, 0.68f},
        {0.82f, 0.52f, 0.70f, 0.65f, 0.60f, 0.66f},
        {0.88f, 0.62f, 0.36f, 0.74f, 0.72f, 0.64f}
    };
    const auto& pr = kPresets[currentPreset_.load()];
    auto setP = [this](const char* id, float v) {
        if (auto* p = apvts_.getParameter(id)) p->setValueNotifyingHost(p->convertTo0to1(v));
    };
    setP("gain", pr.g); setP("bass", pr.b); setP("middle", pr.m);
    setP("treble", pr.t); setP("presence", pr.p); setP("master", pr.ma);
}

const juce::String Ampli7SoloProcessor::getProgramName(int index) {
    static const char* kNames[5] = { "Default", "Clean Boutique", "Crunch Rock", "Solo Sustain", "Metal Tight" };
    return kNames[juce::jlimit(0, 4, index)];
}

void Ampli7SoloProcessor::getStateInformation(juce::MemoryBlock& destData) {
    if (auto xml = apvts_.copyState().createXml()) copyXmlToBinary(*xml, destData);
}

void Ampli7SoloProcessor::setStateInformation(const void* data, int sizeInBytes) {
    if (auto xml = getXmlFromBinary(data, sizeInBytes))
        if (xml->hasTagName(apvts_.state.getType()))
            apvts_.replaceState(juce::ValueTree::fromXml(*xml));
}

juce::AudioProcessorEditor* Ampli7SoloProcessor::createEditor() {
    return new Ampli7SoloEditor(*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() {
    return new Ampli7SoloProcessor();
}
