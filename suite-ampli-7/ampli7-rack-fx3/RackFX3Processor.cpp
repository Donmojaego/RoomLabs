#include "RackFX3Processor.h"
#include "RackFX3Editor.h"

Ampli7RackFX3Processor::Ampli7RackFX3Processor()
    : AudioProcessor(BusesProperties()
                         .withInput("Input", juce::AudioChannelSet::stereo(), true)
                         .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      apvts_(*this, nullptr, "Ampli7RackFX3Params", createParameterLayout())
{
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
    auto val = [this](const juce::String& id) { return apvts_.getRawParameterValue(id)->load(); };

    rla::Ampli7GlobalParams gp;
    gp.inputGainDb = val("input_db");
    gp.outputGainDb = val("output_db");
    gp.mute = val("mute") > 0.5f;
    gp.bypassAll = val("bypass_all") > 0.5f;
    gp.prePostRouting = val("pre_post") > 0.5f;
    gp.syncTempo = val("sync_tempo") > 0.5f;
    gp.tempoBpm = val("tempo_bpm");
    if (gp.syncTempo) {
        if (auto* ph = getPlayHead()) {
            if (auto pos = ph->getPosition()) {
                if (auto bpm = pos->getBpm()) gp.tempoBpm = static_cast<float>(*bpm);
            }
        }
    }
    gp.tunerActive = (static_cast<int>(val("view_mode")) == 1);
    gp.tunerMute = val("tuner_mute") > 0.5f;
    gp.tunerRefHz = val("tuner_ref_hz");
    engine_.setGlobalParams(gp);

    rla::AmpHeadParams ap;
    ap.powerOn = true;
    ap.model = static_cast<rla::AmpModel>(juce::jlimit(0, 7, static_cast<int>(val("amp_model"))));
    ap.analogLevel = val("analog");
    ap.gain = 0.58f; ap.bass = 0.50f; ap.middle = 0.56f; ap.treble = 0.62f; ap.presence = 0.52f; ap.master = 0.68f;
    engine_.setAmpParams(ap);

    rla::CabMicParams cm;
    cm.cab = static_cast<rla::CabType>(juce::jlimit(0, 6, static_cast<int>(val("cab_type"))));
    cm.mic = static_cast<rla::MicType>(juce::jlimit(0, 3, static_cast<int>(val("mic_type"))));
    cm.air = val("cab_air");
    cm.delayMs = val("cab_delay_ms");
    cm.volumeDb = val("cab_vol_db");
    cm.pan = val("cab_pan");
    engine_.setCabMicParams(cm);

    for (int s = 0; s < kNumSlots; ++s) {
        const auto pfx = "slot" + juce::String(s) + "_";
        rla::PedalSlotParams sp;
        sp.type = static_cast<rla::PedalType>(juce::jlimit(0, 28, static_cast<int>(val(pfx + "id"))));
        sp.bypassed = val(pfx + "bypass") > 0.5f;
        sp.p1 = val(pfx + "p1"); sp.p2 = val(pfx + "p2"); sp.p3 = val(pfx + "p3");
        sp.p4 = val(pfx + "p4"); sp.p5 = val(pfx + "p5"); sp.p6 = val(pfx + "p6");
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
