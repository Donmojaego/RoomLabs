#include "RackFX3Processor.h"
#include "RackFX3Editor.h"

Ampli7RackFX3Processor::Ampli7RackFX3Processor()
    : AudioProcessor(BusesProperties()
                         .withInput("Input", juce::AudioChannelSet::stereo(), true)
                         .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      apvts_(*this, nullptr, "Ampli7RackFX3Params", createParameterLayout())
{
    p_.inputDb    = apvts_.getRawParameterValue("input_db");
    p_.outputDb   = apvts_.getRawParameterValue("output_db");
    p_.mute       = apvts_.getRawParameterValue("mute");
    p_.bypassAll  = apvts_.getRawParameterValue("bypass_all");
    p_.prePost    = apvts_.getRawParameterValue("pre_post");
    p_.syncTempo  = apvts_.getRawParameterValue("sync_tempo");
    p_.tempoBpm   = apvts_.getRawParameterValue("tempo_bpm");
    p_.viewMode   = apvts_.getRawParameterValue("view_mode");
    p_.tunerMute  = apvts_.getRawParameterValue("tuner_mute");
    p_.tunerRefHz = apvts_.getRawParameterValue("tuner_ref_hz");
    p_.ampModel   = apvts_.getRawParameterValue("amp_model");
    p_.analog     = apvts_.getRawParameterValue("analog");
    p_.cabType    = apvts_.getRawParameterValue("cab_type");
    p_.micType    = apvts_.getRawParameterValue("mic_type");
    p_.cabAir     = apvts_.getRawParameterValue("cab_air");
    p_.cabDelayMs = apvts_.getRawParameterValue("cab_delay_ms");
    p_.cabVolDb   = apvts_.getRawParameterValue("cab_vol_db");
    p_.cabPan     = apvts_.getRawParameterValue("cab_pan");
    for (int s = 0; s < kNumSlots; ++s) {
        const auto pfx = "slot" + juce::String(s) + "_";
        p_.slots[s].id     = apvts_.getRawParameterValue(pfx + "id");
        p_.slots[s].bypass = apvts_.getRawParameterValue(pfx + "bypass");
        p_.slots[s].p1     = apvts_.getRawParameterValue(pfx + "p1");
        p_.slots[s].p2     = apvts_.getRawParameterValue(pfx + "p2");
        p_.slots[s].p3     = apvts_.getRawParameterValue(pfx + "p3");
        p_.slots[s].p4     = apvts_.getRawParameterValue(pfx + "p4");
        p_.slots[s].p5     = apvts_.getRawParameterValue(pfx + "p5");
        p_.slots[s].p6     = apvts_.getRawParameterValue(pfx + "p6");
    }
    license_.start();
}

juce::AudioProcessorValueTreeState::ParameterLayout Ampli7RackFX3Processor::createParameterLayout() {
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> p;

    p.push_back(std::make_unique<juce::AudioParameterInt>("view_mode", "Vue", 0, 2, 0));
    p.push_back(std::make_unique<juce::AudioParameterFloat>("input_db",  "Input",  juce::NormalisableRange<float>(-18.0f, 18.0f, 0.1f), 0.0f));
    p.push_back(std::make_unique<juce::AudioParameterFloat>("output_db", "Output", juce::NormalisableRange<float>(-18.0f, 12.0f, 0.1f), 0.0f));

    p.push_back(std::make_unique<juce::AudioParameterFloat>("tempo_bpm", "Tempo BPM", juce::NormalisableRange<float>(40.0f, 240.0f, 0.1f), 120.0f));
    p.push_back(std::make_unique<juce::AudioParameterBool>("sync_tempo", "Sync DAW", true));
    p.push_back(std::make_unique<juce::AudioParameterBool>("pre_post",   "Routing Pre/Post", false));
    p.push_back(std::make_unique<juce::AudioParameterBool>("mute",       "Mute", false));
    p.push_back(std::make_unique<juce::AudioParameterBool>("bypass_all", "Bypass", false));

    p.push_back(std::make_unique<juce::AudioParameterBool>("tuner_mute", "Mute While Tuning", true));
    p.push_back(std::make_unique<juce::AudioParameterFloat>("tuner_ref_hz", "Calibration Hz", juce::NormalisableRange<float>(432.0f, 450.0f, 1.0f), 440.0f));

    juce::StringArray ampNames {
        "Brit Plexi 700", "Citrus Rocker 70", "Ampeg SVT-7 Pro", "Recto Twin 77",
        "Tweed Deluxe 59", "AC Chime 30", "SLO Crusher 100", "Rebel 5150"
    };
    p.push_back(std::make_unique<juce::AudioParameterChoice>("amp_model", "Amp Model", ampNames, 0));
    p.push_back(std::make_unique<juce::AudioParameterFloat>("analog", "Analog", 0.0f, 1.0f, 0.32f));

    juce::StringArray cabNames {
        "Bypass", "4x12 Brit Closed", "4x12 Modern Recto", "2x12 Open Vintage",
        "1x12 Tweed Combo", "8x10 Bass Stack", "1x15 Sub Bass"
    };
    p.push_back(std::make_unique<juce::AudioParameterChoice>("cab_type", "Cabinet", cabNames, 1));

    juce::StringArray micNames { "Dyn 57 / On-Axis", "Cond 87", "Ribbon 121", "Dyn 421" };
    p.push_back(std::make_unique<juce::AudioParameterChoice>("mic_type", "Mic", micNames, 0));

    p.push_back(std::make_unique<juce::AudioParameterFloat>("cab_air",      "Air",      0.0f, 1.0f, 0.35f));
    p.push_back(std::make_unique<juce::AudioParameterFloat>("cab_delay_ms", "Delay ms", juce::NormalisableRange<float>(0.0f, 20.0f, 0.1f), 1.5f));
    p.push_back(std::make_unique<juce::AudioParameterFloat>("cab_vol_db",   "Cab Vol",  juce::NormalisableRange<float>(-24.0f, 6.0f, 0.1f), 0.0f));
    p.push_back(std::make_unique<juce::AudioParameterFloat>("cab_pan",      "Pan",      juce::NormalisableRange<float>(-1.0f, 1.0f, 0.01f), 0.0f));

    const int defaultIds[kNumSlots] = { 1 /* Overdrive */, 9 /* Phaser */, 16 /* Delay */, 11 /* Whammy */, 12 /* Chorus */ };
    for (int s = 0; s < kNumSlots; ++s) {
        const auto pfx = "slot" + juce::String(s) + "_";
        p.push_back(std::make_unique<juce::AudioParameterInt>(pfx + "id", "Pedal ID", 0, 28, defaultIds[s]));
        p.push_back(std::make_unique<juce::AudioParameterBool>(pfx + "bypass", "Bypass", false));
        for (int k = 1; k <= 6; ++k) {
            p.push_back(std::make_unique<juce::AudioParameterFloat>(pfx + "p" + juce::String(k), "Param " + juce::String(k), 0.0f, 1.0f, 0.50f));
        }
    }

    return { p.begin(), p.end() };
}

void Ampli7RackFX3Processor::prepareToPlay(double sampleRate, int samplesPerBlock) {
    engine_.prepare(sampleRate, samplesPerBlock);
    engine_.setActivePedalCount(kNumSlots);
}

bool Ampli7RackFX3Processor::isBusesLayoutSupported(const BusesLayout& layouts) const {
    const auto in = layouts.getMainInputChannelSet();
    const auto out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo())
        return false;
    return in == out || (in == juce::AudioChannelSet::mono() && out == juce::AudioChannelSet::stereo());
}

void Ampli7RackFX3Processor::syncEngineFromParams() {
    auto load = [](const std::atomic<float>* a, float def = 0.0f) noexcept {
        return a ? a->load(std::memory_order_relaxed) : def;
    };

    rla::Ampli7GlobalParams gp;
    gp.inputGainDb = load(p_.inputDb);
    gp.outputGainDb = load(p_.outputDb);
    gp.mute = load(p_.mute) > 0.5f;
    gp.bypassAll = load(p_.bypassAll) > 0.5f;
    gp.prePostRouting = load(p_.prePost) > 0.5f;
    gp.syncTempo = load(p_.syncTempo) > 0.5f;
    gp.tempoBpm = load(p_.tempoBpm, 120.0f);
    if (gp.syncTempo) {
        if (auto* ph = getPlayHead()) {
            if (auto pos = ph->getPosition()) {
                if (auto bpm = pos->getBpm()) gp.tempoBpm = static_cast<float>(*bpm);
            }
        }
    }
    gp.tunerActive = (static_cast<int>(load(p_.viewMode)) == 1);
    gp.tunerMute = load(p_.tunerMute, 1.0f) > 0.5f;
    gp.tunerRefHz = load(p_.tunerRefHz, 440.0f);
    engine_.setGlobalParams(gp);

    rla::AmpHeadParams ap;
    ap.powerOn = true;
    ap.model = static_cast<rla::AmpModel>(juce::jlimit(0, 7, static_cast<int>(load(p_.ampModel))));
    ap.analogLevel = load(p_.analog, 0.32f);
    ap.gain = 0.58f; ap.bass = 0.50f; ap.middle = 0.56f; ap.treble = 0.62f; ap.presence = 0.52f; ap.master = 0.68f;
    engine_.setAmpParams(ap);

    rla::CabMicParams cm;
    cm.cab = static_cast<rla::CabType>(juce::jlimit(0, 6, static_cast<int>(load(p_.cabType, 1.0f))));
    cm.mic = static_cast<rla::MicType>(juce::jlimit(0, 3, static_cast<int>(load(p_.micType))));
    cm.air = load(p_.cabAir, 0.35f);
    cm.delayMs = load(p_.cabDelayMs, 1.5f);
    cm.volumeDb = load(p_.cabVolDb);
    cm.pan = load(p_.cabPan);
    engine_.setCabMicParams(cm);

    for (int s = 0; s < kNumSlots; ++s) {
        const auto& spPtr = p_.slots[s];
        rla::PedalSlotParams sp;
        sp.type = static_cast<rla::PedalType>(juce::jlimit(0, 28, static_cast<int>(load(spPtr.id))));
        sp.bypassed = load(spPtr.bypass) > 0.5f;
        sp.p1 = load(spPtr.p1, 0.5f); sp.p2 = load(spPtr.p2, 0.5f); sp.p3 = load(spPtr.p3, 0.5f);
        sp.p4 = load(spPtr.p4, 0.5f); sp.p5 = load(spPtr.p5, 0.5f); sp.p6 = load(spPtr.p6, 0.5f);
        engine_.setPedalSlot(s, sp);
    }
}

void Ampli7RackFX3Processor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer&) {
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

void Ampli7RackFX3Processor::swapPedalSlots(int a, int b) {
    if (a < 0 || a >= kNumSlots || b < 0 || b >= kNumSlots || a == b) return;
    const auto pa = "slot" + juce::String(a) + "_";
    const auto pb = "slot" + juce::String(b) + "_";
    auto swapFloat = [this](const juce::String& x, const juce::String& y) {
        auto* px = apvts_.getParameter(x);
        auto* py = apvts_.getParameter(y);
        if (!px || !py) return;
        const float vx = px->getValue();
        const float vy = py->getValue();
        px->setValueNotifyingHost(vy);
        py->setValueNotifyingHost(vx);
    };
    swapFloat(pa + "id", pb + "id");
    swapFloat(pa + "bypass", pb + "bypass");
    for (int k = 1; k <= 6; ++k) {
        swapFloat(pa + "p" + juce::String(k), pb + "p" + juce::String(k));
    }
}

void Ampli7RackFX3Processor::getStateInformation(juce::MemoryBlock& destData) {
    if (auto xml = apvts_.copyState().createXml()) copyXmlToBinary(*xml, destData);
}

void Ampli7RackFX3Processor::setStateInformation(const void* data, int sizeInBytes) {
    if (auto xml = getXmlFromBinary(data, sizeInBytes))
        if (xml->hasTagName(apvts_.state.getType()))
            apvts_.replaceState(juce::ValueTree::fromXml(*xml));
}

juce::AudioProcessorEditor* Ampli7RackFX3Processor::createEditor() {
    return new Ampli7RackFX3Editor(*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() {
    return new Ampli7RackFX3Processor();
}
