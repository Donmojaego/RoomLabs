#include "../roomlabs-studio/Interface.h"
#include "../common/brand/RoomLabsBadge.h"
#include "Engine.h"
#include "RLLicense.h"

namespace {
using namespace studio;
using spaghetti::Patch;

constexpr std::array familyNames{ "Bolognese", "Carbonara", "Pesto", "Arrabbiata", "Funghi", "Tartufo", "Salmone", "Frutti" };
constexpr std::array waveNames{ "Sine", "Triangle", "Saw", "Pulse", "Organ", "Fold", "Wavetable" };
constexpr std::array filterNames{ "LP 12", "BP 12", "HP 12", "LP 24" };
constexpr std::array syncNames{ "1/4", "1/8", "3/16" };
constexpr std::array sourceNames{ "Voix (A+B)", "OSC A", "OSC B / WT", "LFO 1", "ENV 2", "Vélocité" };
constexpr std::array destinationNames{ "Sortie", "Entrée filtre", "Entrée VCA", "Cutoff", "Gain VCA", "Macro" };
constexpr std::array portY{ 188, 240, 296, 350, 405, 438 };
constexpr unsigned long long defaultRoute = (1ull << 1) | (1ull << 27);

struct Preset {
    juce::String name;
    Patch patch;
    unsigned long long routes = defaultRoute;
};

int bitCount64(unsigned long long v) {
    int c = 0;
    while (v) {
        c += int(v & 1ull);
        v >>= 1;
    }
    return c;
}

const std::array<Preset, 160>& bank() {
    static const auto data = [] {
        std::array<Preset, 160> result{};
        const auto json = juce::JSON::parse(juce::String::fromUTF8(BinaryData::Presets_json, BinaryData::Presets_jsonSize));
        const auto* rows = json.getArray();
        if (rows == nullptr) return result;
        for (int i = 0; i < std::min(160, rows->size()); ++i) {
            const auto v = rows->getReference(i);
            auto& row = result[i];
            row.name = v["id"].toString() + "  " + v["nom"].toString();
            auto& p = row.patch;
            p.family = i / 20;
            p.oscA = juce::jlimit(0, 6, int(v.getProperty("oscA", 0)));
            p.oscB = juce::jlimit(0, 6, int(v.getProperty("oscB", 6)));
            p.wtMorph = juce::jlimit(0.f, 1.f, float(v.getProperty("wtMorph", 0.35f)));
            p.detune = juce::jlimit(-36.f, 36.f, float(v.getProperty("detune", 8.f)));
            p.oscMix = juce::jlimit(0.f, 1.f, float(v.getProperty("oscMix", 0.5f)));
            p.sub = juce::jlimit(0.f, 1.f, float(v.getProperty("sub", 0.25f)));
            p.fm = juce::jlimit(0.f, 1.f, float(v.getProperty("fm", 0.08f)));
            p.filterType = juce::jlimit(0, 3, int(v.getProperty("filterType", 0)));
            p.cutoff = juce::jlimit(40.f, 18000.f, float(v.getProperty("cutoff_Hz", 1800.f)));
            p.res = juce::jlimit(0.f, 0.92f, float(v.getProperty("res", 0.28f)));
            p.attack = juce::jlimit(0.002f, 2.5f, float(v.getProperty("attaque_ms", 8.f)) * 0.001f);
            p.decay = juce::jlimit(0.01f, 4.0f, float(v.getProperty("decay_ms", 240.f)) * 0.001f);
            p.sustain = juce::jlimit(0.f, 1.f, float(v.getProperty("sustain_pct", 65.f)) * 0.01f);
            p.release = juce::jlimit(0.007f, 5.0f, float(v.getProperty("release_ms", 180.f)) * 0.001f);
            p.macro = juce::jlimit(0.f, 1.f, float(v.getProperty("macro_pct", 35.f)) * 0.01f);
            p.fxDrive = juce::jlimit(0.f, 1.f, float(v.getProperty("fxDrive", 0.18f)));
            p.fxChorus = juce::jlimit(0.f, 1.f, float(v.getProperty("fxChorus", 0.22f)));
            p.fxDelay = juce::jlimit(0.f, 1.f, float(v.getProperty("fxDelay", 0.20f)));
            p.fxDelaySync = juce::jlimit(0, 2, int(v.getProperty("fxDelaySync", 0)));
            p.fxReverb = juce::jlimit(0.f, 1.f, float(v.getProperty("fxReverb", 0.26f)));
            p.fxWidth = juce::jlimit(0.f, 1.5f, float(v.getProperty("fxWidth", 1.15f)));
            const auto divStr = v["division"].toString();
            const int divVal = divStr.fromLastOccurrenceOf("/", false, false).getIntValue();
            p.division = divVal > 0 ? juce::jlimit(2, 32, divVal) : 4;
            const int steps = v["pas"].toString().getIntValue();
            p.steps = steps > 0 ? juce::jlimit(1, 32, steps) : 16;
            const int gate = v["gate_pct"].toString().getIntValue();
            p.gate = gate > 0 ? juce::jlimit(1, 100, gate) : 70;
            const auto pattern = v["motif"].toString().retainCharacters("01");
            if (pattern.isNotEmpty()) {
                p.pattern = 0;
                for (int k = 0; k < std::min(pattern.length(), 32); ++k)
                    if (pattern[k] == '1') p.pattern |= (1u << k);
            }
            const auto rVal = v.getProperty("routes", juce::var(juce::int64(defaultRoute)));
            const auto rMask = static_cast<unsigned long long>(rVal.toString().getLargeIntValue()) & 0xfffffffffull;
            row.routes = rMask != 0 ? rMask : defaultRoute;
        }
        for (const auto [target, source] : std::array<std::pair<int, int>, 4>{{ {156, 20}, {157, 40}, {158, 80}, {159, 121} }}) {
            result[target].patch.source = result[source].patch.family;
        }
        return result;
    }();
    return data;
}

class Processor final : public juce::AudioProcessor,
                        private juce::AudioProcessorValueTreeState::Listener,
                        private juce::AsyncUpdater {
public:
    Processor()
        : juce::AudioProcessor(BusesProperties().withOutput("Output", juce::AudioChannelSet::stereo(), true)),
          state(*this, nullptr, "Spaghetti7", layout()) {
        state.addParameterListener("program", this);
        applyPresetToParameters(0);
    }

    ~Processor() override {
        cancelPendingUpdate();
        state.removeParameterListener("program", this);
    }

    static juce::AudioProcessorValueTreeState::ParameterLayout layout() {
        juce::AudioProcessorValueTreeState::ParameterLayout result;
        juce::StringArray names;
        for (const auto& item : bank()) names.add(item.name);
        result.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{"program", 1}, "Program", names, 0));

        juce::StringArray waves{"Sine", "Triangle", "Saw", "Pulse", "Organ", "Fold", "Wavetable"};
        juce::StringArray filters{"LP12", "BP12", "HP12", "LP24"};
        juce::StringArray syncs{"1/4", "1/8", "3/16"};

        result.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{"oscAWave", 1}, "OSC A Wave", waves, 0));
        result.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{"oscBWave", 1}, "OSC B Wave", waves, 6));
        result.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{"wtMorph", 1}, "WT Morph", 0.f, 1.f, 0.35f));
        result.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{"detune", 1}, "Detune", -36.f, 36.f, 8.f));
        result.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{"oscMix", 1}, "OSC Mix", 0.f, 1.f, 0.50f));
        result.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{"sub", 1}, "Sub Bass", 0.f, 1.f, 0.25f));
        result.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{"fm", 1}, "FM Depth", 0.f, 1.f, 0.08f));

        result.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{"filterType", 1}, "Filter Mode", filters, 0));
        result.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{"cutoff", 1}, "Cutoff",
            juce::NormalisableRange<float>(40.f, 18000.f, 1.f, 0.28f), 1800.f));
        result.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{"res", 1}, "Resonance", 0.f, 0.92f, 0.28f));

        result.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{"attack", 1}, "Attack",
            juce::NormalisableRange<float>(0.002f, 2.5f, 0.001f, 0.35f), 0.008f));
        result.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{"decay", 1}, "Decay",
            juce::NormalisableRange<float>(0.01f, 4.0f, 0.001f, 0.40f), 0.24f));
        result.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{"sustain", 1}, "Sustain", 0.f, 1.f, 0.65f));
        result.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{"release", 1}, "Release",
            juce::NormalisableRange<float>(0.007f, 5.0f, 0.001f, 0.40f), 0.18f));

        result.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{"macro", 1}, "Al Dente", 0.f, 1.f, 0.35f));
        result.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{"level", 1}, "Output", 0.f, 1.f, 0.78f));

        result.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{"fxDrive", 1}, "FX Drive", 0.f, 1.f, 0.18f));
        result.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{"fxChorus", 1}, "FX Chorus", 0.f, 1.f, 0.22f));
        result.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{"fxDelay", 1}, "FX Delay", 0.f, 1.f, 0.20f));
        result.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{"fxDelaySync", 1}, "Delay Sync", syncs, 0));
        result.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{"fxReverb", 1}, "FX Reverb", 0.f, 1.f, 0.26f));
        result.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{"fxWidth", 1}, "FX Width", 0.f, 1.5f, 1.15f));
        return result;
    }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    bool hasEditor() const override { return true; }
    double getTailLengthSeconds() const override { return 6.0; }
    bool isBusesLayoutSupported(const BusesLayout& bus) const override {
        const auto s = bus.getMainOutputChannelSet();
        return s == juce::AudioChannelSet::mono() || s == juce::AudioChannelSet::stereo();
    }

    int getNumPrograms() override { return 160; }
    int getCurrentProgram() override { return juce::jlimit(0, 159, int(program->load())); }
    const juce::String getProgramName(int i) override { return bank()[juce::jlimit(0, 159, i)].name; }
    void changeProgramName(int, const juce::String&) override {}

    void setParamPlain(const char* id, float plainVal) {
        if (auto* param = state.getParameter(id)) {
            const float norm = std::clamp(param->convertTo0to1(plainVal), 0.f, 1.f);
            param->setValueNotifyingHost(norm);
        }
    }

    void applyPresetToParameters(int i) {
        i = juce::jlimit(0, 159, i);
        const auto& preset = bank()[i];
        const auto& pt = preset.patch;
        internalProgramChange.store(true, std::memory_order_relaxed);
        setParamPlain("program", float(i));
        internalProgramChange.store(false, std::memory_order_relaxed);
        setParamPlain("oscAWave", float(pt.oscA));
        setParamPlain("oscBWave", float(pt.oscB));
        setParamPlain("wtMorph", pt.wtMorph);
        setParamPlain("detune", pt.detune);
        setParamPlain("oscMix", pt.oscMix);
        setParamPlain("sub", pt.sub);
        setParamPlain("fm", pt.fm);
        setParamPlain("filterType", float(pt.filterType));
        setParamPlain("cutoff", pt.cutoff);
        setParamPlain("res", pt.res);
        setParamPlain("attack", pt.attack);
        setParamPlain("decay", pt.decay);
        setParamPlain("sustain", pt.sustain);
        setParamPlain("release", pt.release);
        setParamPlain("macro", pt.macro);
        setParamPlain("fxDrive", pt.fxDrive);
        setParamPlain("fxChorus", pt.fxChorus);
        setParamPlain("fxDelay", pt.fxDelay);
        setParamPlain("fxDelaySync", float(pt.fxDelaySync));
        setParamPlain("fxReverb", pt.fxReverb);
        setParamPlain("fxWidth", pt.fxWidth);
        connections.store(preset.routes, std::memory_order_relaxed);
    }

    void setCurrentProgram(int i) override {
        i = juce::jlimit(0, 159, i);
        if (juce::MessageManager::existsAndIsCurrentThread()) {
            applyPresetToParameters(i);
        } else {
            pendingProgram.store(i, std::memory_order_relaxed);
            triggerAsyncUpdate();
        }
    }

    void parameterChanged(const juce::String& paramID, float newValue) override {
        if (paramID != "program") return;
        if (internalProgramChange.load(std::memory_order_relaxed) || suppressProgramApply.load(std::memory_order_relaxed))
            return;
        pendingProgram.store(juce::jlimit(0, 159, int(newValue + 0.5f)), std::memory_order_relaxed);
        triggerAsyncUpdate();
    }

    void handleAsyncUpdate() override {
        const int idx = pendingProgram.load(std::memory_order_relaxed);
        if (idx >= 0) applyPresetToParameters(idx);
    }

    void prepareToPlay(double rate, int) override {
        sampleRate = float(rate);
        engine.prepare(sampleRate);
        wasPlaying = false;
        clock = 0.0;
    }

    void releaseResources() override { reset(); }
    void reset() override { engine.reset(); wasPlaying = false; clock = 0.0; }

    Patch buildLivePatch() const {
        const int progIdx = juce::jlimit(0, 159, int(program->load()));
        Patch patch = bank()[progIdx].patch;
        patch.oscA = juce::jlimit(0, 6, int(oscAWave->load() + 0.5f));
        patch.oscB = juce::jlimit(0, 6, int(oscBWave->load() + 0.5f));
        patch.wtMorph = wtMorph->load();
        patch.detune = detune->load();
        patch.oscMix = oscMix->load();
        patch.sub = sub->load();
        patch.fm = fm->load();
        patch.filterType = juce::jlimit(0, 3, int(filterType->load() + 0.5f));
        patch.cutoff = cutoff->load();
        patch.res = res->load();
        patch.attack = attack->load();
        patch.decay = decay->load();
        patch.sustain = sustain->load();
        patch.release = release->load();
        patch.macro = macro->load();
        patch.fxDrive = fxDrive->load();
        patch.fxChorus = fxChorus->load();
        patch.fxDelay = fxDelay->load();
        patch.fxDelaySync = juce::jlimit(0, 2, int(fxDelaySync->load() + 0.5f));
        patch.fxReverb = fxReverb->load();
        patch.fxWidth = fxWidth->load();
        return patch;
    }

    void processBlock(juce::AudioBuffer<float>& out, juce::MidiBuffer& midi) override {
        juce::ScopedNoDenormals noDenormals;
        out.clear();
        if (out.getNumChannels() == 0 || !license.allowed()) return;

        const Patch patch = buildLivePatch();
        double tempo = 120.0;
        if (stopVoices.exchange(false, std::memory_order_relaxed)) engine.releaseAll(true);
        if (auto* host = getPlayHead()) {
            if (const auto pos = host->getPosition()) {
                tempo = juce::jlimit(36.0, 300.0, pos->getBpm().orFallback(120.0));
                const bool playing = pos->getIsPlaying();
                if (wasPlaying && !playing) engine.releaseAll(false);
                if (playing) clock = pos->getPpqPosition().orFallback(clock);
                wasPlaying = playing;
            }
        }
        if (clock < 0.0) clock = 0.0;
        const auto edges = connections.load(std::memory_order_relaxed);
        engine.configure(patch, float(tempo), float(clock), edges != 0, edges != 0, level->load(), edges);

        auto event = midi.begin();
        float peakL = 0.f, peakR = 0.f;
        for (int i = 0; i < out.getNumSamples(); ++i) {
            while (event != midi.end() && (*event).samplePosition <= i) {
                const auto data = *event++;
                if (data.numBytes > 3) continue;
                const auto m = data.getMessage();
                const int ch = m.getChannel();
                if (m.isNoteOn()) engine.noteOn(m.getNoteNumber(), ch, m.getFloatVelocity());
                else if (m.isNoteOff()) engine.noteOff(m.getNoteNumber(), ch);
                else if (m.isSustainPedalOn() || m.isSustainPedalOff()) engine.sustain(ch, m.isSustainPedalOn());
                else if (m.isAllNotesOff() || m.isAllSoundOff()) engine.allOff(ch, m.isAllSoundOff());
                else if (m.isController() && m.getControllerNumber() == 121) engine.resetControllers(ch);
                else if (m.isPitchWheel()) engine.bend(ch, (m.getPitchWheelValue() - 8192) / 8192.f);
            }
            const auto audio = engine.tick();
            if (out.getNumChannels() == 1) out.setSample(0, i, (audio[0] + audio[1]) * 0.5f);
            else {
                out.setSample(0, i, audio[0]);
                out.setSample(1, i, audio[1]);
            }
            peakL = std::max(peakL, std::abs(audio[0]));
            peakR = std::max(peakR, std::abs(audio[1]));
        }
        if (uiVisible.load(std::memory_order_relaxed)) {
            meterL.store(peakL, std::memory_order_relaxed);
            meterR.store(peakR, std::memory_order_relaxed);
        }
        clock += tempo * out.getNumSamples() / (60.0 * sampleRate);
        midi.clear();
    }

    void getStateInformation(juce::MemoryBlock& block) override {
        auto snapshot = state.copyState();
        snapshot.setProperty("connections", juce::String(juce::int64(connections.load())), nullptr);
        if (const auto xml = snapshot.createXml()) copyXmlToBinary(*xml, block);
    }

    void setStateInformation(const void* data, int size) override {
        if (auto xml = getXmlFromBinary(data, size); xml && xml->hasTagName(state.state.getType())) {
            auto snapshot = juce::ValueTree::fromXml(*xml);
            const auto raw = snapshot.getProperty("connections", juce::String(juce::int64(defaultRoute))).toString().getLargeIntValue();
            connections.store(static_cast<unsigned long long>(raw) & 0xfffffffffull, std::memory_order_relaxed);
            previewEffectsOpen = bool(snapshot.getProperty("showEffects", false));
            suppressProgramApply.store(true, std::memory_order_relaxed);
            cancelPendingUpdate();
            state.replaceState(snapshot);
            suppressProgramApply.store(false, std::memory_order_relaxed);
        }
    }

    float waveSample(int shape, float morph, float phase) const { return displayEngine.displayWave(shape, morph, phase); }

    juce::AudioProcessorEditor* createEditor() override;

    juce::AudioProcessorValueTreeState state;
    std::atomic<unsigned long long> connections{ defaultRoute };
    std::atomic<float> meterL{ 0.f }, meterR{ 0.f };
    std::atomic<bool> stopVoices{ false };
    std::atomic<bool> uiVisible{ true };
    bool previewEffectsOpen = false;

private:
    std::atomic<float>* program = state.getRawParameterValue("program");
    std::atomic<float>* oscAWave = state.getRawParameterValue("oscAWave");
    std::atomic<float>* oscBWave = state.getRawParameterValue("oscBWave");
    std::atomic<float>* wtMorph = state.getRawParameterValue("wtMorph");
    std::atomic<float>* detune = state.getRawParameterValue("detune");
    std::atomic<float>* oscMix = state.getRawParameterValue("oscMix");
    std::atomic<float>* sub = state.getRawParameterValue("sub");
    std::atomic<float>* fm = state.getRawParameterValue("fm");
    std::atomic<float>* filterType = state.getRawParameterValue("filterType");
    std::atomic<float>* cutoff = state.getRawParameterValue("cutoff");
    std::atomic<float>* res = state.getRawParameterValue("res");
    std::atomic<float>* attack = state.getRawParameterValue("attack");
    std::atomic<float>* decay = state.getRawParameterValue("decay");
    std::atomic<float>* sustain = state.getRawParameterValue("sustain");
    std::atomic<float>* release = state.getRawParameterValue("release");
    std::atomic<float>* macro = state.getRawParameterValue("macro");
    std::atomic<float>* level = state.getRawParameterValue("level");
    std::atomic<float>* fxDrive = state.getRawParameterValue("fxDrive");
    std::atomic<float>* fxChorus = state.getRawParameterValue("fxChorus");
    std::atomic<float>* fxDelay = state.getRawParameterValue("fxDelay");
    std::atomic<float>* fxDelaySync = state.getRawParameterValue("fxDelaySync");
    std::atomic<float>* fxReverb = state.getRawParameterValue("fxReverb");
    std::atomic<float>* fxWidth = state.getRawParameterValue("fxWidth");

    spaghetti::Engine engine;
    spaghetti::Engine displayEngine;
    rl::License license;
    double clock = 0.0;
    bool wasPlaying = false;
    float sampleRate = 48000.f;
    std::atomic<bool> internalProgramChange{ false };
    std::atomic<bool> suppressProgramApply{ false };
    std::atomic<int> pendingProgram{ -1 };
};

class SpriteButton final : public juce::Button {
public:
    explicit SpriteButton(juce::String title = {}) : juce::Button(title), caption(std::move(title)) {}
    void setSprites(juce::Image rest, juce::Image active, Colour inkColour) {
        offImg = std::move(rest);
        onImg = std::move(active);
        ink = inkColour;
        repaint();
    }
    void setToggleVisual(bool v) { toggled = v; repaint(); }
    void setCaption(juce::String t) { caption = std::move(t); repaint(); }
    void paintButton(Graphics& g, bool hover, bool down) override {
        g.setImageResamplingQuality(Graphics::highResamplingQuality);
        const bool lit = down || hover || toggled;
        const auto& img = (lit && onImg.isValid()) ? onImg : offImg;
        const auto b = getLocalBounds().toFloat();
        if (caption.isEmpty()) {
            if (img.isValid()) g.drawImage(img, b.reduced(1.f), juce::RectanglePlacement::centred);
            return;
        }
        g.setColour(toggled ? Colour(0xf25b3112) : (lit ? Colour(0xee3b2516) : Colour(0xdd20150e)));
        g.fillRoundedRectangle(b, 6.f);
        g.setColour(toggled ? Colour(0xffffdf9e) : (lit ? ink : ink.withAlpha(0.60f)));
        g.drawRoundedRectangle(b.reduced(0.5f), 6.f, toggled ? 1.7f : 1.2f);
        const float iconSize = std::min(b.getHeight() - 6.f, 22.f);
        if (img.isValid())
            g.drawImage(img, { b.getX() + 7.f, b.getCentreY() - iconSize * 0.5f, iconSize, iconSize }, juce::RectanglePlacement::centred);
        g.setColour(lit ? Colour(0xfffff5dc) : ink);
        g.setFont(juce::Font(juce::FontOptions(std::max(12.f, b.getHeight() * 0.42f), juce::Font::bold)));
        g.drawFittedText(caption, { int(b.getX() + iconSize + 10), int(b.getY()), int(b.getWidth() - iconSize - 14), int(b.getHeight()) },
                         juce::Justification::centredLeft, 1);
    }
private:
    juce::Image offImg, onImg;
    juce::String caption;
    Colour ink{ 0xffffd78d };
    bool toggled = false;
};

class PillButton final : public juce::Button {
public:
    explicit PillButton(juce::String label = {}) : juce::Button(label), text(std::move(label)) {}
    void setText(juce::String t) { if (text != t) { text = std::move(t); repaint(); } }
    void setAccent(Colour c) { accent = c; repaint(); }
    void paintButton(Graphics& g, bool hover, bool down) override {
        const auto b = getLocalBounds().toFloat().reduced(0.5f);
        g.setColour((hover || down) ? Colour(0xee3b2514) : Colour(0xe0160f0b));
        g.fillRoundedRectangle(b, 4.f);
        g.setColour((hover || down) ? accent : accent.withAlpha(0.55f));
        g.drawRoundedRectangle(b, 4.f, 1.0f);
        g.setColour(Colour(0xfffff0cd));
        g.setFont(juce::Font(juce::FontOptions(std::max(12.f, b.getHeight() * 0.56f), juce::Font::bold)));
        g.drawFittedText(text, getLocalBounds().reduced(4, 0), juce::Justification::centred, 1);
    }
private:
    juce::String text;
    Colour accent{ 0xffffd78d };
};

class RecipeButton final : public juce::Button {
public:
    explicit RecipeButton(juce::String label = {}) : juce::Button(label), title(std::move(label)) {}
    void setImages(juce::Image rest, juce::Image sel) {
        restImg = std::move(rest);
        selImg = std::move(sel);
        repaint();
    }
    void setTitle(juce::String t) { title = std::move(t); repaint(); }
    void setSelected(bool s) { if (selected != s) { selected = s; repaint(); } }
    void paintButton(Graphics& g, bool hover, bool down) override {
        g.setImageResamplingQuality(Graphics::highResamplingQuality);
        const auto b = getLocalBounds().toFloat();
        const bool lit = selected || hover || down;
        const auto& img = (lit && selImg.isValid()) ? selImg : restImg;
        if (img.isValid()) {
            g.drawImage(img, b, juce::RectanglePlacement::stretchToFit);
        } else {
            g.setColour(lit ? Colour(0xee5a3316) : Colour(0xdc1d130d));
            g.fillRoundedRectangle(b, 5.f);
            g.setColour(lit ? Colour(0xffffdf9e) : Colour(0x99ffd78d));
            g.drawRoundedRectangle(b.reduced(0.5f), 5.f, 1.f);
        }
        g.setColour(selected ? Colour(0xfffff5dc) : (hover ? Colour(0xffffe9bc) : Colour(0xffdfbe86)));
        g.setFont(juce::Font(juce::FontOptions(std::max(12.f, b.getHeight() * 0.48f), juce::Font::bold)));
        g.drawFittedText(title, getLocalBounds().reduced(4, 0), juce::Justification::centred, 1);
    }
private:
    juce::Image restImg, selImg;
    juce::String title;
    bool selected = false;
};

class SpaghettiLook final : public juce::LookAndFeel_V4 {
public:
    juce::Image base, needle;
    void drawRotarySlider(Graphics& g, int x, int y, int w, int h, float pos, float lo, float hi, juce::Slider& slider) override {
        if (!base.isValid() && !needle.isValid()) {
            juce::LookAndFeel_V4::drawRotarySlider(g, x, y, w, h, pos, lo, hi, slider);
            return;
        }
        const auto bounds = Rectangle<float>(float(x), float(y), float(w), float(h));
        const auto centre = bounds.getCentre();
        const float side = std::min(bounds.getWidth(), bounds.getHeight());
        g.setImageResamplingQuality(Graphics::highResamplingQuality);
        if (base.isValid()) {
            const auto dialRect = Rectangle<float>(side, side).withCentre(centre);
            g.drawImage(base, dialRect, juce::RectanglePlacement::stretchToFit);
        }
        if (needle.isValid()) {
            const float angle = juce::jmap(pos, lo, hi) - juce::MathConstants<float>::twoPi;
            g.drawImageTransformed(needle,
                juce::AffineTransform::translation(-needle.getWidth() * 0.5f, -needle.getHeight() * 0.5f)
                    .scaled(side / needle.getWidth(), side / needle.getHeight())
                    .rotated(angle)
                    .translated(centre.x, centre.y));
        }
    }
};

class Editor final : public LabEditor, private juce::Timer {
public:
    explicit Editor(Processor& processor) : LabEditor(processor, 2.f), p(processor) {
        design(1200.f, 600.f);
        setOpaque(true);
        setResizeLimits(640, 320, 1280, 640);

        frame = studio::image("Cadre.png");
        chrome = studio::image("Cadre_Chrome.png");
        header = studio::image("Bandeau.png");
        dock = studio::image("Console_Dock.png");
        socle = studio::image("Socle_Prises.png");
        armor = studio::image("Armature.png");
        screen = studio::image("Ecran.png");
        plug = studio::image("Fiche.png");
        fork = studio::image("Fourchette.png");
        spoon = studio::image("Cuillere.png");
        recipeRest = studio::image("Recipe_Pill_Rest.png");
        recipeSel = studio::image("Recipe_Pill_Selected.png");

        help.setSprites(studio::image("Info_0.png"), studio::image("Info_1.png"), gold);
        repair.setSprites(studio::image("Check_0.png"), studio::image("Check_1.png"), gold);
        undo.setSprites(studio::image("Undo_0.png"), studio::image("Undo_1.png"), gold);
        stop.setSprites(studio::image("Stop_0.png"), studio::image("Stop_1.png"), gold);
        fxBtn.setSprites(studio::image("Settings_0.png"), studio::image("Settings_1.png"), gold);
        prevPreset.setSprites(studio::image("Prev_0.png"), studio::image("Prev_1.png"), gold);
        nextPreset.setSprites(studio::image("Next_0.png"), studio::image("Next_1.png"), gold);
        prevFamily.setSprites(studio::image("Prev_0.png"), studio::image("Prev_1.png"), gold);
        nextFamily.setSprites(studio::image("Next_0.png"), studio::image("Next_1.png"), gold);

        for (int i = 0; i < 8; ++i) {
            family.addItem(familyNames[i], i + 1);
            recipeBtns[i].setImages(recipeRest, recipeSel);
            recipeBtns[i].setTitle(familyNames[i]);
            recipeBtns[i].onClick = [this, i] { p.setCurrentProgram(i * 20); syncSelectors(); repaint(); };
            addAndMakeVisible(recipeBtns[i]);
        }
        for (int i = 0; i < 160; ++i) presets.addItem(p.getProgramName(i), i + 1);

        family.onChange = [this] { p.setCurrentProgram(family.getSelectedItemIndex() * 20); syncSelectors(); repaint(); };
        presets.onChange = [this] { p.setCurrentProgram(presets.getSelectedItemIndex()); syncSelectors(); repaint(); };
        prevPreset.onClick = [this] { p.setCurrentProgram((p.getCurrentProgram() + 159) % 160); syncSelectors(); repaint(); };
        nextPreset.onClick = [this] { p.setCurrentProgram((p.getCurrentProgram() + 1) % 160); syncSelectors(); repaint(); };
        prevFamily.onClick = [this] { p.setCurrentProgram(((p.getCurrentProgram() / 20 + 7) % 8) * 20); syncSelectors(); repaint(); };
        nextFamily.onClick = [this] { p.setCurrentProgram(((p.getCurrentProgram() / 20 + 1) % 8) * 20); syncSelectors(); repaint(); };

        repair.onClick = [this] { previous = p.connections.exchange(defaultRoute | p.connections.load()); repaint(); };
        undo.onClick = [this] { previous = p.connections.exchange(previous); repaint(); };
        stop.onClick = [this] { p.stopVoices.store(true, std::memory_order_relaxed); };
        fxBtn.onClick = [this] { setEffectsVisible(!showEffects); };
        fxBackBtn.onClick = [this] { setEffectsVisible(false); };
        help.onClick = [this] { showHelp = !showHelp; help.setToggleVisual(showHelp); repaint(); };

        stop.setTooltip(u("Couper les notes en cours"));
        fxBtn.setTooltip(u("Ouvrir la chaîne d'effets"));
        help.setTooltip(u("Aide câblage & synthèse"));

        oscAPill.onClick = [this] { cycleChoice("oscAWave", 7); };
        oscBPill.onClick = [this] { cycleChoice("oscBWave", 7); };
        filterPill.onClick = [this] { cycleChoice("filterType", 4); };
        fxSyncPill.onClick = [this] { cycleChoice("fxDelaySync", 3); };

        for (auto* c : std::array<juce::Component*, 14>{
            &family, &presets, &prevPreset, &nextPreset, &prevFamily, &nextFamily,
            &repair, &undo, &help, &stop, &fxBtn, &oscAPill, &oscBPill, &filterPill })
            addAndMakeVisible(c);

        addChildComponent(fxBackBtn);
        addChildComponent(fxSyncPill);

        auto setupKnob = [this](juce::Slider& s, SpaghettiLook& lf, const char* paramId, std::unique_ptr<Attachment>& att, bool showText) {
            s.setLookAndFeel(&lf);
            s.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
            if (showText) s.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 64, 15);
            else s.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
            s.setColour(juce::Slider::textBoxBackgroundColourId, Colour(0xdd120c09));
            s.setColour(juce::Slider::textBoxOutlineColourId, Colour(0xff8c6637));
            s.setColour(juce::Slider::textBoxTextColourId, Colour(0xffffe5b4));
            att = std::make_unique<Attachment>(p.state, paramId, s);
            addAndMakeVisible(s);
        };

        setupKnob(oscMixKnob, potLook, "oscMix", oscMixBind, false);
        setupKnob(subKnob, potLook, "sub", subBind, false);
        setupKnob(morphKnob, potLook, "wtMorph", morphBind, false);
        setupKnob(detuneKnob, potLook, "detune", detuneBind, false);
        setupKnob(cutoffKnob, potLook, "cutoff", cutoffBind, false);
        setupKnob(resKnob, potLook, "res", resBind, false);
        setupKnob(atkKnob, potLook, "attack", atkBind, false);
        setupKnob(decKnob, potLook, "decay", decBind, false);
        setupKnob(susKnob, potLook, "sustain", susBind, false);
        setupKnob(relKnob, potLook, "release", relBind, false);
        setupKnob(fmKnob, potLook, "fm", fmBind, false);
        setupKnob(macroKnob, macroLook, "macro", macroBind, true);
        setupKnob(levelKnob, potLook, "level", levelBind, true);

        auto setupFxKnob = [this](juce::Slider& s, const char* paramId, std::unique_ptr<Attachment>& att) {
            s.setLookAndFeel(&potLook);
            s.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
            s.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 68, 16);
            s.setColour(juce::Slider::textBoxBackgroundColourId, Colour(0xdd120c09));
            s.setColour(juce::Slider::textBoxOutlineColourId, Colour(0xff8c6637));
            s.setColour(juce::Slider::textBoxTextColourId, Colour(0xffffe5b4));
            att = std::make_unique<Attachment>(p.state, paramId, s);
            addChildComponent(s);
        };
        setupFxKnob(fxDriveKnob, "fxDrive", fxDriveBind);
        setupFxKnob(fxChorusKnob, "fxChorus", fxChorusBind);
        setupFxKnob(fxDelayKnob, "fxDelay", fxDelayBind);
        setupFxKnob(fxReverbKnob, "fxReverb", fxReverbBind);
        setupFxKnob(fxWidthKnob, "fxWidth", fxWidthBind);

        for (auto* menu : { &family, &presets }) {
            menu->setColour(juce::ComboBox::backgroundColourId, Colour(0xff231710));
            menu->setColour(juce::ComboBox::outlineColourId, Colour(0xff8c6637));
            menu->setColour(juce::ComboBox::textColourId, Colour(0xffffe5b4));
            menu->setColour(juce::ComboBox::arrowColourId, gold);
        }

        if (p.previewEffectsOpen) showEffects = true;
        loadSkin(p.getCurrentProgram() / 20);
        applyBoundedSize();
        syncSelectors();
        setEffectsVisible(showEffects);
        updateTimer();
    }

    ~Editor() override {
        stopTimer();
        p.uiVisible.store(false, std::memory_order_relaxed);
        for (auto* s : { &oscMixKnob, &subKnob, &morphKnob, &detuneKnob, &cutoffKnob, &resKnob,
                         &atkKnob, &decKnob, &susKnob, &relKnob, &fmKnob, &macroKnob, &levelKnob,
                         &fxDriveKnob, &fxChorusKnob, &fxDelayKnob, &fxReverbKnob, &fxWidthKnob })
            s->setLookAndFeel(nullptr);
    }

    void resized() override {
        // Unified 1200x600 layout inside Cadre safe zone (x=26..1174, y=26..573)
        place(prevPreset, 34, 33, 28, 28);
        place(presets, 66, 33, 268, 28);
        place(nextPreset, 338, 33, 28, 28);
        place(prevFamily, 836, 33, 28, 28);
        place(family, 868, 33, 152, 28);
        place(nextFamily, 1024, 33, 28, 28);
        place(help, 1060, 33, 28, 28);

        // Bottom Console Dock actions + 8 recipe buttons
        place(repair, 388, 502, 132, 34);
        place(undo, 530, 502, 132, 34);
        place(stop, 672, 502, 132, 34);
        place(fxBtn, 814, 502, 142, 34);
        for (int i = 0; i < 8; ++i)
            place(recipeBtns[i], 34 + i * 112, 542, 106, 26);

        // 6 square 264x190 modules at (188, 468, 748) x (80, 284) — zero squash
        place(oscAPill, 188 + 122, 80 + 10, 102, 22);
        place(oscMixKnob, 188 + 48, 80 + 110, 48, 48);
        place(subKnob, 188 + 168, 80 + 110, 48, 48);

        place(oscBPill, 468 + 122, 80 + 10, 102, 22);
        place(morphKnob, 468 + 48, 80 + 110, 48, 48);
        place(detuneKnob, 468 + 168, 80 + 110, 48, 48);

        place(filterPill, 748 + 122, 80 + 10, 102, 22);
        place(cutoffKnob, 748 + 48, 80 + 110, 48, 48);
        place(resKnob, 748 + 168, 80 + 110, 48, 48);

        // Module 3 (188, 284): ADSR 4 square knobs (42x42)
        place(atkKnob, 188 + 21, 284 + 112, 42, 42);
        place(decKnob, 188 + 81, 284 + 112, 42, 42);
        place(susKnob, 188 + 141, 284 + 112, 42, 42);
        place(relKnob, 188 + 201, 284 + 112, 42, 42);

        // Module 4 (468, 284): AL DENTE Macro (92x92 dial + 16px value) & FM (54x54)
        place(macroKnob, 468 + 32, 284 + 46, 92, 108);
        place(fmKnob, 468 + 169, 284 + 54, 54, 54);

        // Module 5 (748, 284): SORTIE Master Level (92x92 dial + 16px value)
        place(levelKnob, 748 + 52, 284 + 46, 92, 108);

        // Effects Rack View inside central bay (188, 80, 824, 394)
        place(fxBackBtn, 892, 90, 108, 24);
        place(fxSyncPill, 200 + 2 * 158 + 44, 344, 60, 22);
        place(fxDriveKnob, 200 + 0 * 158 + 36, 236, 76, 92);
        place(fxChorusKnob, 200 + 1 * 158 + 36, 236, 76, 92);
        place(fxDelayKnob, 200 + 2 * 158 + 36, 236, 76, 92);
        place(fxReverbKnob, 200 + 3 * 158 + 36, 236, 76, 92);
        place(fxWidthKnob, 200 + 4 * 158 + 36, 236, 76, 92);
    }

    void paint(Graphics& g) override {
        g.fillAll(Colour(0xff140f0c));
        g.setImageResamplingQuality(Graphics::highResamplingQuality);
        if (backdrop.isValid()) g.drawImage(backdrop, at(24, 68, 1152, 422), juce::RectanglePlacement::fillDestination);
        g.setColour(Colour(0x4c120b07));
        g.fillRect(at(24, 68, 1152, 422));

        drawArt(g, header, at(22, 24, 1156, 46));
        drawArt(g, armor, at(22, 485, 1156, 10));
        drawArt(g, dock, at(22, 494, 1156, 82));

        // Sockets & patch cables sit underneath central modules so cables never block controls
        drawArt(g, socle, at(50, 162, 80, 306));
        drawArt(g, socle, at(1070, 162, 80, 306));
        paintCables(g);

        if (showEffects) paintEffectsRack(g);
        else paintSynthModules(g);

        g.setOpacity(1.0f);
        drawUtensil(g, 0);
        drawUtensil(g, 1);
        paintPorts(g);

        // Centered brand plaque in top header
        card(g, at(380, 27, 440, 40), Colour(0xeb1b100b), Colour(0xff876535), 5.f);
        write(g, "SPAGHETTI 7", at(384, 28, 432, 21), font(19.f), gold);
        write(g, u("SYNTHÉ MODULAIRE WAVETABLE"), at(384, 48, 432, 17), font(12.f), gold.withAlpha(0.84f));

        const int patchIdx = p.getCurrentProgram();
        write(g, juce::String(patchIdx + 1) + "/160", at(1096, 33, 66, 28), font(12.5f), gold.withAlpha(0.92f), juce::Justification::centredRight);

        const auto route = p.connections.load(std::memory_order_relaxed);
        const int routeCount = bitCount64(route);
        const auto pName = p.getProgramName(patchIdx);
        const juce::String status = route == 0
            ? (pName + u("  •  Au repos (0 câble)"))
            : (pName + u("  •  ") + juce::String(routeCount) + (routeCount > 1 ? u(" câbles actifs") : u(" câble actif"))
               + (smoothed > 0.003f ? u("  •  Signal actif") : ""));
        drawArt(g, screen, at(34, 502, 342, 34));
        write(g, status, at(44, 502, 322, 34), font(12.2f), smoothed > 0.003f ? Colour(0xfffff2c6) : gold);

        drawArt(g, (lastFamily == 1 || lastFamily == 6) ? chrome : frame, at(3, 3, 1194, 594));

        if (showHelp) {
            card(g, at(220, 74, 760, 40), Colour(0xf61b120d), gold, 8.f);
            write(g, u("Câblez la fourchette (gauche) vers la cuillère (droite). Glissez A/D/S/R sur l'écran Enveloppe. Clic droit pour débrancher."),
                  at(230, 76, 740, 36), font(12.5f), gold);
        }

        rl::paintBadge(g, at(966, 542, 196, 26), gold, BinaryData::rl_eprouvette_mask_png, BinaryData::rl_eprouvette_mask_pngSize);
    }

    void mouseMove(const juce::MouseEvent& e) override {
        const int next = portAt(e.position);
        if (next != hover) { hover = next; hoverFrames = 0; repaint(); }
        if (!showEffects) {
            const int node = envNodeAt(e.position);
            setMouseCursor(node >= 0 ? juce::MouseCursor::DraggingHandCursor : juce::MouseCursor::NormalCursor);
        }
    }

    void mouseExit(const juce::MouseEvent&) override { hover = -1; hoverFrames = 0; dragEnvNode = -1; repaint(); }

    void mouseDown(const juce::MouseEvent& e) override {
        if (!showEffects) {
            const int node = envNodeAt(e.position);
            if (node >= 0) {
                dragEnvNode = node;
                return;
            }
        }
        const int hit = portAt(e.position);
        if (hit < 0) return;
        if (e.mods.isPopupMenu()) {
            const auto edges = p.connections.load();
            auto trimmed = edges;
            for (int other = 0; other < 6; ++other)
                trimmed &= ~(1ull << (hit < 6 ? hit * 6 + other : other * 6 + hit - 6));
            previous = p.connections.exchange(trimmed);
        } else {
            drag = hit;
            pointer = e.position;
        }
        repaint();
    }

    void mouseDrag(const juce::MouseEvent& e) override {
        if (dragEnvNode >= 0) {
            applyEnvDrag(e.position);
            return;
        }
        pointer = e.position;
        mouseMove(e);
        repaint();
    }

    void mouseUp(const juce::MouseEvent& e) override {
        if (dragEnvNode >= 0) {
            dragEnvNode = -1;
            repaint();
            return;
        }
        const int end = portAt(e.position);
        if (acceptable(drag, end)) {
            const int a = std::min(drag, end), b = std::max(drag, end) - 6;
            previous = p.connections.fetch_or(1ull << (a * 6 + b));
        }
        drag = -1;
        repaint();
    }

private:
    void visibilityChanged() override {
        p.uiVisible.store(isShowing(), std::memory_order_relaxed);
        updateTimer();
    }
    void parentHierarchyChanged() override {
        p.uiVisible.store(isShowing(), std::memory_order_relaxed);
        updateTimer();
    }
    void updateTimer() {
        if (isShowing()) startTimerHz(30);
        else stopTimer();
    }

    void cycleChoice(const char* paramId, int count) {
        if (auto* param = p.state.getParameter(paramId)) {
            const int cur = juce::jlimit(0, count - 1, int(param->convertFrom0to1(param->getValue()) + 0.5f));
            const int next = (cur + 1) % count;
            param->setValueNotifyingHost(param->convertTo0to1(float(next)));
            syncSelectors();
            repaint();
        }
    }

    void setEffectsVisible(bool open) {
        showEffects = open;
        p.previewEffectsOpen = open;
        fxBtn.setToggleVisual(open);

        for (auto* c : std::array<juce::Component*, 16>{
            &oscAPill, &oscBPill, &filterPill, &oscMixKnob, &subKnob, &morphKnob, &detuneKnob,
            &cutoffKnob, &resKnob, &atkKnob, &decKnob, &susKnob, &relKnob, &fmKnob, &macroKnob, &levelKnob })
            c->setVisible(!open);

        for (auto* c : std::array<juce::Component*, 7>{
            &fxBackBtn, &fxSyncPill, &fxDriveKnob, &fxChorusKnob, &fxDelayKnob, &fxReverbKnob, &fxWidthKnob })
            c->setVisible(open);

        repaint();
    }

    void applyBoundedSize() {
        int w = 1200, h = 600;
        if (const auto* d = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay()) {
            const auto area = d->userArea;
            if (area.getWidth() > 0 && area.getHeight() > 0) {
                const double maxPx = area.getWidth() * area.getHeight() * 0.45;
                const double scale = std::min({ 1.0, std::sqrt(maxPx / (1200.0 * 600.0)), (area.getWidth() * 0.90) / 1200.0, (area.getHeight() * 0.85) / 600.0 });
                w = juce::jlimit(640, 1200, int(1200.0 * scale));
                h = std::max(320, w / 2);
            }
        }
        setSize(w, h);
    }

    void syncSelectors() {
        const int idx = p.getCurrentProgram();
        const int fam = idx / 20;
        family.setSelectedItemIndex(fam, juce::dontSendNotification);
        presets.setSelectedItemIndex(idx, juce::dontSendNotification);
        for (int i = 0; i < 8; ++i)
            recipeBtns[i].setSelected(i == fam);
        const auto patch = p.buildLivePatch();
        oscAPill.setText("< " + juce::String(waveNames[patch.oscA]) + " >");
        oscBPill.setText("< " + juce::String(waveNames[patch.oscB]) + " >");
        filterPill.setText(filterNames[patch.filterType]);
        fxSyncPill.setText(syncNames[patch.fxDelaySync]);
    }

    void loadSkin(int recipe) {
        recipe = juce::jlimit(0, 7, recipe);
        const auto prefix = std::string(1, static_cast<char>('A' + recipe));
        backdrop = studio::image("recipe" + std::to_string(recipe) + ".jpg");
        plate = studio::image(prefix + "_Module.png");
        jack = studio::image(prefix + "_Jack.png");
        led = studio::image(prefix + "_LED.png");
        macroLook.base = studio::image(prefix + "_Macro_Base.png");
        macroLook.needle = studio::image(prefix + "_Macro_Needle.png");
        potLook.base = studio::image(prefix + "_Potard_Base.png");
        potLook.needle = studio::image(prefix + "_Potard_Needle.png");
        lastFamily = recipe;
    }

    static void drawArt(Graphics& g, const juce::Image& image, Rectangle<float> area) {
        if (image.isValid()) {
            g.setOpacity(1.0f);
            g.drawImage(image, area, juce::RectanglePlacement::stretchToFit);
        }
    }

    void drawSmallKnobLabel(Graphics& g, float cx, float y, const juce::String& lbl, float pillW = 84.f) {
        const auto pill = at(cx - pillW * 0.5f, y, pillW, 17.f);
        g.setColour(Colour(0xe6140d09));
        g.fillRoundedRectangle(pill, 4.f);
        g.setColour(gold.withAlpha(0.36f));
        g.drawRoundedRectangle(pill, 4.f, 0.9f);
        write(g, lbl, pill, font(12.0f), Colour(0xffffecc8));
    }

    void paintSynthModules(Graphics& g) {
        const auto live = p.buildLivePatch();
        const std::array<juce::String, 6> titles{ "OSC A", u("OSC B • WT"), "FILTRE", "ENVELOPPE", "AL DENTE", "SORTIE" };
        for (int i = 0; i < 6; ++i) {
            const float x = 188.f + (i % 3) * 280.f;
            const float y = 80.f + (i / 3) * 204.f;
            drawArt(g, plate, at(x, y, 264.f, 190.f));
            card(g, at(x + 12.f, y + 8.f, 240.f, 26.f), Colour(0xe217100b), gold.withAlpha(0.42f), 4.f);
            write(g, titles[i], at(x + 18.f, y + 8.f, 110.f, 26.f), font(12.2f), Colour(0xffffecc8), juce::Justification::centredLeft);
            if (led.isValid()) g.drawImage(led, at(x + 230.f, y + 13.f, 16.f, 16.f), juce::RectanglePlacement::centred);

            if (i < 4) {
                const auto scr = at(x + 12.f, y + 38.f, 240.f, 64.f);
                drawArt(g, screen, scr);

                if (i == 0) {
                    paintWaveScope(g, scr, live.oscA, live.wtMorph, Colour(0xffffd78d), false);
                    drawSmallKnobLabel(g, x + 72.f, y + 162.f, "MIX " + juce::String(int(live.oscMix * 100.f)) + "%");
                    drawSmallKnobLabel(g, x + 192.f, y + 162.f, "SUB " + juce::String(int(live.sub * 100.f)) + "%");
                } else if (i == 1) {
                    paintWaveScope(g, scr, live.oscB, live.wtMorph, Colour(0xff7ce8ff), true);
                    drawSmallKnobLabel(g, x + 72.f, y + 162.f, "WT " + juce::String(int(live.wtMorph * 100.f)) + "%");
                    drawSmallKnobLabel(g, x + 192.f, y + 162.f, "DET " + juce::String(int(live.detune)) + "ct");
                } else if (i == 2) {
                    paintFilterScreen(g, scr, live);
                    drawSmallKnobLabel(g, x + 72.f, y + 162.f, juce::String(int(live.cutoff)) + " Hz");
                    drawSmallKnobLabel(g, x + 192.f, y + 162.f, u("RÉSO ") + juce::String(int(live.res * 100.f)) + "%");
                } else {
                    paintAdsrScreen(g, scr, live);
                    drawSmallKnobLabel(g, x + 42.f, y + 162.f, "ATK", 48.f);
                    drawSmallKnobLabel(g, x + 102.f, y + 162.f, "DEC", 48.f);
                    drawSmallKnobLabel(g, x + 162.f, y + 162.f, "SUS", 48.f);
                    drawSmallKnobLabel(g, x + 222.f, y + 162.f, "REL", 48.f);
                }
            } else if (i == 4) {
                drawSmallKnobLabel(g, x + 78.f, y + 158.f, "MACRO", 92.f);
                drawSmallKnobLabel(g, x + 196.f, y + 114.f, "FM " + juce::String(int(live.fm * 100.f)) + "%", 82.f);
                const auto arcB = at(x + 154.f, y + 148.f, 84.f, 16.f);
                g.setColour(Colour(0xff231710));
                g.fillRoundedRectangle(arcB, 4.f);
                g.setColour(gold.withAlpha(0.85f));
                g.fillRoundedRectangle(arcB.withWidth(arcB.getWidth() * live.macro), 4.f);
            } else {
                // Output module: stereo LED meters
                drawSmallKnobLabel(g, x + 98.f, y + 158.f, "MASTER", 92.f);
                for (int ch = 0; ch < 2; ++ch) {
                    const float lvl = ch == 0 ? smoothedL : smoothedR;
                    const float mx = x + 198.f + ch * 18.f;
                    const auto mb = at(mx, y + 46.f, 12.f, 126.f);
                    g.setColour(Colour(0xff100b08));
                    g.fillRoundedRectangle(mb, 3.f);
                    const int litSegs = int(std::clamp(lvl * 1.4f, 0.f, 1.f) * 10.f);
                    for (int s = 0; s < 10; ++s) {
                        const float sy = mb.getBottom() - (s + 1) * (mb.getHeight() * 0.095f);
                        const Colour sc = s >= 8 ? Colour(0xffff5a3c) : (s >= 6 ? Colour(0xffffc44d) : Colour(0xff74e27a));
                        g.setColour(s < litSegs ? sc : sc.withAlpha(0.16f));
                        g.fillRoundedRectangle(mb.getX() + 1.5f, sy, mb.getWidth() - 3.f, mb.getHeight() * 0.068f, 1.5f);
                    }
                }
            }
        }
    }

    void paintWaveScope(Graphics& g, Rectangle<float> scr, int waveIdx, float morph, Colour col, bool wavetableLayers) {
        const auto inner = scr.reduced(font(10), font(8));
        g.setColour(col.withAlpha(0.12f));
        g.drawHorizontalLine(int(inner.getCentreY()), inner.getX(), inner.getRight());
        if (wavetableLayers) {
            for (int layer = -2; layer <= 2; ++layer) {
                if (layer == 0) continue;
                const float lm = std::clamp(morph + layer * 0.14f, 0.f, 1.f);
                juce::Path lp;
                for (int n = 0; n < 72; ++n) {
                    const float u = n / 71.f;
                    const float v = p.waveSample(waveIdx, lm, u + phase * 0.06f);
                    const auto pt = juce::Point<float>(inner.getX() + u * inner.getWidth(),
                                                       inner.getCentreY() - v * inner.getHeight() * 0.34f + layer * font(2.4f));
                    if (n == 0) lp.startNewSubPath(pt); else lp.lineTo(pt);
                }
                g.setColour(col.withAlpha(0.24f));
                g.strokePath(lp, juce::PathStrokeType(font(1.1f)));
            }
        }
        juce::Path trace;
        for (int n = 0; n < 90; ++n) {
            const float u = n / 89.f;
            const float v = p.waveSample(waveIdx, morph, u + phase * 0.12f);
            const auto pt = juce::Point<float>(inner.getX() + u * inner.getWidth(), inner.getCentreY() - v * inner.getHeight() * 0.40f);
            if (n == 0) trace.startNewSubPath(pt); else trace.lineTo(pt);
        }
        g.setColour(col.withAlpha(0.30f));
        g.strokePath(trace, juce::PathStrokeType(font(4.0f)));
        g.setColour(col);
        g.strokePath(trace, juce::PathStrokeType(font(1.9f)));
    }

    void paintFilterScreen(Graphics& g, Rectangle<float> scr, const Patch& live) {
        const auto inner = scr.reduced(font(10), font(8));
        const float cutNorm = std::clamp(std::log2(std::max(40.f, live.cutoff) / 40.f) / 8.8f, 0.06f, 0.94f);
        for (int b = 0; b < 16; ++b) {
            const float bn = b / 15.f;
            const bool pass = live.filterType == 2 ? (bn >= cutNorm) : (live.filterType == 1 ? std::abs(bn - cutNorm) < 0.18f : (bn <= cutNorm));
            const float hFrac = pass ? (0.38f + smoothed * 0.6f + 0.18f * std::sin(phase + b * 0.5f)) : 0.10f;
            const float bh = inner.getHeight() * std::clamp(hFrac, 0.08f, 0.92f);
            const float bx = inner.getX() + bn * (inner.getWidth() - font(8));
            g.setColour(gold.withAlpha(pass ? 0.34f : 0.10f));
            g.fillRoundedRectangle(bx, inner.getBottom() - bh, font(7), bh, 1.5f);
        }
        juce::Path curve;
        for (int n = 0; n < 72; ++n) {
            const float x = n / 71.f;
            const float dist = x - cutNorm;
            float mag = 0.72f;
            if (live.filterType == 0 || live.filterType == 3) {
                const float slope = live.filterType == 3 ? 28.f : 14.f;
                const float lp = 1.f / (1.f + std::exp(slope * dist));
                const float bump = live.res * 0.55f * std::exp(-dist * dist * 95.f);
                mag = lp * 0.68f + bump;
            } else if (live.filterType == 2) {
                const float hp = 1.f / (1.f + std::exp(-16.f * dist));
                const float bump = live.res * 0.55f * std::exp(-dist * dist * 95.f);
                mag = hp * 0.68f + bump;
            } else {
                mag = 0.15f + (0.55f + live.res * 0.40f) * std::exp(-dist * dist * 42.f);
            }
            const auto pt = juce::Point<float>(inner.getX() + x * inner.getWidth(),
                                               inner.getBottom() - std::clamp(mag, 0.05f, 0.95f) * inner.getHeight());
            if (n == 0) curve.startNewSubPath(pt); else curve.lineTo(pt);
        }
        g.setColour(gold);
        g.strokePath(curve, juce::PathStrokeType(font(2.1f)));
    }

    std::array<juce::Point<float>, 4> envHandles(Rectangle<float> inner, const Patch& live) const {
        const float aNorm = std::clamp(live.attack / 2.5f, 0.03f, 0.30f);
        const float dNorm = std::clamp(live.decay / 4.0f, 0.06f, 0.32f);
        const float sNorm = std::clamp(live.sustain, 0.05f, 0.98f);
        const float rNorm = std::clamp(live.release / 5.0f, 0.05f, 0.28f);
        const float xA = inner.getX() + aNorm * inner.getWidth();
        const float xD = xA + dNorm * inner.getWidth();
        const float xS = inner.getRight() - rNorm * inner.getWidth();
        const float yTop = inner.getY() + inner.getHeight() * 0.12f;
        const float yBot = inner.getBottom() - inner.getHeight() * 0.10f;
        const float ySus = juce::jmap(sNorm, yBot, yTop);
        return { { {xA, yTop}, {xD, ySus}, {xS, ySus}, {inner.getRight(), yBot} } };
    }

    void paintAdsrScreen(Graphics& g, Rectangle<float> scr, const Patch& live) {
        const auto inner = scr.reduced(font(10), font(8));
        const auto pts = envHandles(inner, live);
        const float yBot = inner.getBottom() - inner.getHeight() * 0.10f;
        juce::Path env;
        env.startNewSubPath(inner.getX(), yBot);
        for (const auto& pt : pts) env.lineTo(pt);
        juce::Path fill = env;
        fill.lineTo(inner.getX(), yBot);
        fill.closeSubPath();
        g.setColour(gold.withAlpha(0.18f));
        g.fillPath(fill);
        g.setColour(gold);
        g.strokePath(env, juce::PathStrokeType(font(2.0f)));
        for (int i = 0; i < 4; ++i) {
            const bool active = (dragEnvNode == i);
            g.setColour(active ? Colour(0xff7ce8ff) : Colour(0xfffff2c6));
            g.fillEllipse(Rectangle<float>(font(active ? 9.f : 7.f), font(active ? 9.f : 7.f)).withCentre(pts[i]));
        }
    }

    int envNodeAt(juce::Point<float> pos) const {
        const auto scr = at(188.f + 12.f, 284.f + 38.f, 240.f, 64.f);
        if (!scr.expanded(font(6)).contains(pos)) return -1;
        const auto pts = envHandles(scr.reduced(font(10), font(8)), p.buildLivePatch());
        for (int i = 0; i < 4; ++i)
            if (pts[i].getDistanceFrom(pos) <= font(12.f)) return i;
        return -1;
    }

    void applyEnvDrag(juce::Point<float> pos) {
        const auto inner = at(188.f + 12.f, 284.f + 38.f, 240.f, 64.f).reduced(font(10), font(8));
        const float xn = std::clamp((pos.x - inner.getX()) / std::max(1.f, inner.getWidth()), 0.f, 1.f);
        const float yn = std::clamp(1.f - (pos.y - inner.getY()) / std::max(1.f, inner.getHeight()), 0.f, 1.f);
        if (dragEnvNode == 0) p.setParamPlain("attack", std::clamp(xn / 0.30f, 0.002f, 1.f) * 2.5f);
        else if (dragEnvNode == 1) { p.setParamPlain("decay", std::clamp(xn * 2.0f, 0.01f, 4.f)); p.setParamPlain("sustain", yn); }
        else if (dragEnvNode == 2) p.setParamPlain("sustain", yn);
        else if (dragEnvNode == 3) p.setParamPlain("release", std::clamp((1.05f - xn) * 4.0f, 0.007f, 5.f));
        repaint();
    }

    void paintEffectsRack(Graphics& g) {
        const auto live = p.buildLivePatch();
        card(g, at(188, 80, 824, 394), Colour(0xf0180f0b), gold.withAlpha(0.75f), 10.f);
        card(g, at(200, 88, 800, 34), Colour(0xd817100b), gold.withAlpha(0.45f), 6.f);
        write(g, u("CHAÎNE D'EFFETS  •  DRIVE  →  CHORUS  →  DELAY  →  REVERB  →  LARGEUR"),
              at(212, 88, 668, 34), font(13.0f), gold, juce::Justification::centredLeft);

        struct FxCol { const char* name; float val; const char* sub; };
        const FxCol cols[5]{
            { "DRIVE", live.fxDrive, "Saturation lampe" },
            { "CHORUS", live.fxChorus, "Modulation stéréo" },
            { "DELAY", live.fxDelay, "Écho tempo sync" },
            { "REVERB", live.fxReverb, "Espace salle" },
            { "LARGEUR", live.fxWidth / 1.5f, "Image M/S" }
        };
        for (int i = 0; i < 5; ++i) {
            const float x = 200.f + i * 158.f;
            drawArt(g, plate, at(x, 132, 148.f, 328.f));
            card(g, at(x + 8, 140, 132, 26), Colour(0xe217100b), gold.withAlpha(0.45f), 4.f);
            write(g, cols[i].name, at(x + 14, 140, 96, 26), font(12.5f), Colour(0xffffecc8), juce::Justification::centredLeft);
            if (led.isValid() && cols[i].val > 0.02f)
                g.drawImage(led, at(x + 118, 145, 16, 16), juce::RectanglePlacement::centred);

            const auto scr = at(x + 10, 172, 128, 54);
            drawArt(g, screen, scr);
            juce::Path fxCurve;
            for (int n = 0; n < 36; ++n) {
                const float u = n / 35.f;
                const float yVal = (i == 0) ? std::tanh((u - 0.5f) * (2.f + cols[i].val * 6.f)) * 0.42f
                    : std::sin(u * (8.f + i * 3.f) + phase * (1.f + i * 0.3f)) * 0.38f * cols[i].val;
                const auto pt = juce::Point<float>(scr.getX() + font(8) + u * (scr.getWidth() - font(16)),
                                                   scr.getCentreY() - yVal * scr.getHeight());
                if (n == 0) fxCurve.startNewSubPath(pt); else fxCurve.lineTo(pt);
            }
            g.setColour(cols[i].val > 0.02f ? gold : gold.withAlpha(0.28f));
            g.strokePath(fxCurve, juce::PathStrokeType(font(1.8f)));
            card(g, at(x + 10, 396, 128, 26), Colour(0xdc140d09), gold.withAlpha(0.32f), 4.f);
            write(g, u(cols[i].sub), at(x + 12, 396, 124, 26), font(12.0f), Colour(0xffffecc8));

            const auto bar = at(x + 18, 430, 112, 10);
            g.setColour(Colour(0xff120c08));
            g.fillRoundedRectangle(bar, 3.f);
            g.setColour(gold.withAlpha(0.85f));
            g.fillRoundedRectangle(bar.withWidth(bar.getWidth() * std::clamp(cols[i].val, 0.f, 1.f)), 3.f);
        }
    }

    void paintCables(Graphics& g) {
        const auto route = p.connections.load(std::memory_order_relaxed);
        const float activity = std::max(smoothed, 0.015f);
        for (int s = 0; s < 6; ++s)
            for (int d = 0; d < 6; ++d)
                if (route & (1ull << (s * 6 + d)))
                    drawCable(g, portPoint(s), portPoint(d + 6), s >= 3 ? Colour(0xffe69150) : gold, activity, s * 0.7f + d * 0.4f);

        if (drag >= 0) drawCable(g, portPoint(drag), pointer, Colour(0xfff8d795), 0.f, 0.f);
    }

    void paintPorts(Graphics& g) {
        const auto route = p.connections.load(std::memory_order_relaxed);
        for (int i = 0; i < 12; ++i) {
            const auto pos = portPoint(i);
            const auto jackArea = Rectangle<float>(font(24), font(24)).withCentre(pos);
            const bool valid = drag < 0 || acceptable(drag, i);
            const bool linked = i < 6 ? ((route & (0x3full << (i * 6))) != 0) : ((route & (0x041041041ull << (i - 6))) != 0);
            if (jack.isValid()) {
                g.setColour(juce::Colours::white.withAlpha(valid ? 1.f : 0.38f));
                g.drawImage(jack, jackArea, juce::RectanglePlacement::centred);
            } else {
                g.setColour(valid ? gold : gold.withAlpha(0.26f));
                g.fillEllipse(jackArea);
            }
            if (linked) {
                if (plug.isValid()) {
                    const auto plugArea = Rectangle<float>(font(26), font(11)).withCentre(pos.translated(i < 6 ? font(10) : -font(10), 0.f));
                    g.setColour(juce::Colours::white);
                    if (i < 6) {
                        g.drawImage(plug, plugArea, juce::RectanglePlacement::stretchToFit);
                    } else {
                        g.drawImageTransformed(plug,
                            juce::AffineTransform::translation(-plug.getWidth() * 0.5f, -plug.getHeight() * 0.5f)
                                .scaled(-plugArea.getWidth() / plug.getWidth(), plugArea.getHeight() / plug.getHeight())
                                .translated(plugArea.getCentreX(), plugArea.getCentreY()));
                    }
                }
                if (led.isValid()) {
                    g.setOpacity(1.0f);
                    const auto ledArea = Rectangle<float>(font(10), font(10)).withCentre(pos.translated(i < 6 ? -font(16) : font(16), 0.f));
                    g.drawImage(led, ledArea, juce::RectanglePlacement::centred);
                }
            }
            if (i == hover && hoverFrames >= 2) {
                const auto label = i < 6 ? sourceNames[i] : destinationNames[i - 6];
                const auto bounds = at(i < 6 ? 108.f : 924.f, float(portY[i % 6]) - 15.f, 168.f, 30.f);
                card(g, bounds, Colour(0xee1a120d), gold, 6.f);
                write(g, u(label), bounds, font(13.f), gold);
            }
        }
    }

    bool acceptable(int a, int b) const {
        return a >= 0 && b >= 0 && (a < 6) != (b < 6) && spaghetti::compatible(std::min(a, b), std::max(a, b) - 6);
    }

    juce::Point<float> portPoint(int i) const {
        return at(i < 6 ? 90.f : 1110.f, float(portY[i % 6]), 0.f, 0.f).getPosition();
    }

    int portAt(juce::Point<float> pos) const {
        const float x = pos.x * 1200.f / getWidth(), y = pos.y * 600.f / getHeight();
        for (int i = 0; i < 12; ++i) {
            const float dx = x - (i < 6 ? 90.f : 1110.f), dy = y - portY[i % 6];
            if (dx * dx + dy * dy <= 115.f) return i;
        }
        return -1;
    }

    void drawUtensil(Graphics& g, int side) {
        const int x = side == 0 ? 38 : 1058;
        const auto& image = side == 0 ? fork : spoon;
        if (image.isValid()) {
            g.setOpacity(1.0f);
            g.drawImage(image, at(float(x), 76.f, 104.f, 404.f), juce::RectanglePlacement::centred);
        }
    }

    void drawCable(Graphics& g, juce::Point<float> a, juce::Point<float> b, Colour colour, float intensity, float seedOffset) {
        juce::Path path;
        path.startNewSubPath(a);
        const float sag = font(14), distance = (b.x - a.x) * 0.34f;
        path.cubicTo(a.translated(distance, sag), b.translated(-distance, sag), b);
        g.setColour(Colour(0x881b0e05));
        g.strokePath(path, juce::PathStrokeType(font(5.6f)));
        g.setColour(colour.withAlpha(0.58f));
        g.strokePath(path, juce::PathStrokeType(font(2.5f)));
        if (intensity > 0.004f) {
            const float len = path.getLength();
            for (int k = 0; k < 2; ++k) {
                const float t = std::fmod((phase * 0.16f + seedOffset + k * 0.5f), 1.0f);
                const auto pt = path.getPointAlongPath(len * t);
                g.setColour(colour.brighter().withAlpha(std::min(1.f, 0.42f + intensity * 3.5f)));
                g.fillEllipse(Rectangle<float>(font(8.f), font(8.f)).withCentre(pt));
            }
        }
    }

    void timerCallback() override {
        if (!isShowing()) return;
        const int patch = p.getCurrentProgram(), recipe = patch / 20;
        if (lastFamily != recipe) {
            loadSkin(recipe);
            family.setSelectedItemIndex(recipe, juce::dontSendNotification);
            for (auto* s : { &oscMixKnob, &subKnob, &morphKnob, &detuneKnob, &cutoffKnob, &resKnob,
                             &atkKnob, &decKnob, &susKnob, &relKnob, &fmKnob, &macroKnob, &levelKnob,
                             &fxDriveKnob, &fxChorusKnob, &fxDelayKnob, &fxReverbKnob, &fxWidthKnob })
                s->repaint();
        }
        presets.setSelectedItemIndex(patch, juce::dontSendNotification);
        syncSelectors();
        const float ml = p.meterL.load(std::memory_order_relaxed);
        const float mr = p.meterR.load(std::memory_order_relaxed);
        smoothedL = std::max(ml, smoothedL * 0.88f);
        smoothedR = std::max(mr, smoothedR * 0.88f);
        smoothed = std::max(smoothedL, smoothedR);
        phase = std::fmod(phase + 0.075f, juce::MathConstants<float>::twoPi * 8.f);
        if (hover >= 0) hoverFrames = std::min(3, hoverFrames + 1);
        repaint();
    }

    using Attachment = juce::AudioProcessorValueTreeState::SliderAttachment;
    Processor& p;
    SpaghettiLook macroLook, potLook;
    juce::ComboBox family, presets;
    SpriteButton help, repair{ u("Réparer") }, undo{ "Annuler" }, stop{ "Stop MIDI" }, fxBtn{ "EFFETS" };
    SpriteButton prevPreset, nextPreset, prevFamily, nextFamily;
    PillButton oscAPill{ "Sine" }, oscBPill{ "Wavetable" }, filterPill{ "LP 12" }, fxSyncPill{ "1/4" }, fxBackBtn{ u("Retour Synthé") };
    juce::Slider oscMixKnob, subKnob, morphKnob, detuneKnob, cutoffKnob, resKnob, atkKnob, decKnob, susKnob, relKnob, fmKnob, macroKnob, levelKnob;
    juce::Slider fxDriveKnob, fxChorusKnob, fxDelayKnob, fxReverbKnob, fxWidthKnob;
    std::unique_ptr<Attachment> oscMixBind, subBind, morphBind, detuneBind, cutoffBind, resBind, atkBind, decBind, susBind, relBind, fmBind, macroBind, levelBind;
    std::unique_ptr<Attachment> fxDriveBind, fxChorusBind, fxDelayBind, fxReverbBind, fxWidthBind;
    std::array<RecipeButton, 8> recipeBtns;
    juce::Image backdrop, frame, chrome, header, dock, socle, armor, screen, plug, fork, spoon, plate, jack, led, recipeRest, recipeSel;
    juce::Point<float> pointer;
    unsigned long long previous = defaultRoute;
    int drag = -1, dragEnvNode = -1, hover = -1, hoverFrames = 0, lastFamily = -1;
    float phase = 0.f, smoothed = 0.f, smoothedL = 0.f, smoothedR = 0.f;
    bool showHelp = false, showEffects = false;
    Colour gold{ 0xffffd78d };
};

juce::AudioProcessorEditor* Processor::createEditor() { return new Editor(*this); }

}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new Processor; }
