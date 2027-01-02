// X-Ray Crystalizer — Room Labs Audio
#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_gui_extra/juce_gui_extra.h>
#include "BinaryData.h"
#include "RLLicense.h"
#include "engine/Crystal.h"
#include <cstring>

namespace {
struct Control { const char* id; const char* label; float min, max, step, initial; };
// Identifiants publiés : ne jamais les renommer.
constexpr std::array controls {
    Control{"pitch", "Hauteur", -24, 24, 0.01f, 12},
    Control{"splice", "Taille des grains", 20, 1000, 1, 180},
    Control{"delay", "Retard", 0, 2000, 1, 300},
    Control{"feedback", "Réinjection", 0, 95, 0.1f, 45},
    Control{"mix", "Mélange", 0, 100, 0.1f, 35},
    Control{"gate", "Gate", -60, 0, 0.1f, -60},
    Control{"duck", "Duck", 0, 100, 0.1f, 0},
    Control{"lowCut", "Coupe-bas", 20, 2000, 1, 120},
    Control{"highCut", "Coupe-haut", 1000, 20000, 1, 9000},
    Control{"width", "Largeur", 0, 100, 0.1f, 50},
    Control{"output", "Sortie", -24, 12, 0.1f, 0},
};
constexpr std::array toggles { std::pair{"bypass", "Contourner"}, std::pair{"reverse", "Inverse"}, std::pair{"sync", "Synchro DAW"}, std::pair{"midiPitch", "Hauteur par MIDI"} };
constexpr bool toggleDefault(std::string_view id) { return id == "reverse" || id == "sync"; }
const juce::StringArray divisions {"1/16", "1/8", "1/8 pointée", "1/4", "1/4 pointée", "1/2", "1 mesure"};
constexpr float divisionBeats[] {0.25f, 0.5f, 0.75f, 1, 1.5f, 2, 4};

juce::AudioProcessorValueTreeState::ParameterLayout makeLayout() {
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    for (const auto& c : controls)
        layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{c.id, 1}, juce::String::fromUTF8(c.label),
                   juce::NormalisableRange<float>{c.min, c.max, c.step}, c.initial));
    for (const auto& [id, label] : toggles)
        layout.add(std::make_unique<juce::AudioParameterBool>(juce::ParameterID{id, 1}, juce::String::fromUTF8(label), toggleDefault(id)));
    layout.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{"division", 1}, "Division", divisions, 3));
    return layout;
}

class Processor final : public juce::AudioProcessor {
public:
    Processor() : AudioProcessor(BusesProperties().withInput("Entrée", juce::AudioChannelSet::stereo(), true)
                                                   .withOutput("Sortie", juce::AudioChannelSet::stereo(), true)),
                  state(*this, nullptr, "XRayCrystalizer", makeLayout()) {
        for (size_t i = 0; i < controls.size(); ++i) values[i] = state.getRawParameterValue(controls[i].id);
        for (size_t i = 0; i < toggles.size(); ++i) flags[i] = state.getRawParameterValue(toggles[i].first);
        division = state.getRawParameterValue("division");
    }
    const juce::String getName() const override { return "X-Ray Granular"; }
    double getTailLengthSeconds() const override { return 6.0; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    int getNumPrograms() override { return static_cast<int>(xray::presets.size()); }
    int getCurrentProgram() override { return program; }
    void setCurrentProgram(int index) override { if (juce::isPositiveAndBelow(index, getNumPrograms())) { program = index; applyPreset(index); } }
    const juce::String getProgramName(int index) override { return juce::isPositiveAndBelow(index, getNumPrograms()) ? juce::String::fromUTF8(xray::presets[(size_t) index].name) : juce::String(); }
    void changeProgramName(int, const juce::String&) override {}
    bool hasEditor() const override { return true; }
    juce::AudioProcessorEditor* createEditor() override;
    juce::AudioProcessorParameter* getBypassParameter() const override { return state.getParameter("bypass"); }
    bool isBusesLayoutSupported(const BusesLayout& layout) const override {
        const auto in = layout.getMainInputChannelSet(), out = layout.getMainOutputChannelSet();
        return in == out && (in == juce::AudioChannelSet::mono() || in == juce::AudioChannelSet::stereo());
    }
    void prepareToPlay(double rate, int) override { engine.prepare(getTotalNumOutputChannels(), rate); midiNote = -1; }
    void releaseResources() override {}
    void reset() override { engine.reset(); }
    void processBlock(juce::AudioBuffer<float>& b, juce::MidiBuffer& m) override { render(b, m, false); }
    void processBlockBypassed(juce::AudioBuffer<float>& b, juce::MidiBuffer& m) override { render(b, m, true); }
    void getStateInformation(juce::MemoryBlock& block) override {
        auto snap = state.copyState(); snap.setProperty("program", program, nullptr);
        if (auto xml = snap.createXml()) copyXmlToBinary(*xml, block);
    }
    void setStateInformation(const void* data, int bytes) override {
        if (auto xml = getXmlFromBinary(data, bytes); xml && xml->hasTagName(state.state.getType())) {
            auto snap = juce::ValueTree::fromXml(*xml);
            program = juce::jlimit(0, getNumPrograms() - 1, static_cast<int>(snap.getProperty("program", 0)));
            state.replaceState(snap);
            // resynchronise la valeur normalisée des booléens et des choix (pluginval niveau 7)
            for (auto* p : getParameters()) if (auto* r = dynamic_cast<juce::RangedAudioParameter*>(p)) if (auto* raw = state.getRawParameterValue(r->getParameterID())) r->setValueNotifyingHost(r->convertTo0to1(raw->load()));
        }
    }
    void applyPreset(int index) {
        const auto& p = xray::presets[(size_t) index];
        auto put = [this](const char* id, float v) { if (auto* q = state.getParameter(id)) { q->beginChangeGesture(); q->setValueNotifyingHost(q->convertTo0to1(v)); q->endChangeGesture(); } };
        put("pitch", p.s.pitch); put("splice", p.s.spliceMs); put("delay", p.s.delayMs); put("feedback", p.s.feedback * 100);
        put("mix", p.s.mix * 100); put("gate", p.s.gateDb); put("duck", p.s.duck * 100); put("lowCut", p.s.hpHz); put("highCut", p.s.lpHz);
        put("width", p.s.width * 100); put("output", p.s.outputDb); put("reverse", p.s.reverse ? 1.0f : 0.0f);
        put("sync", p.sync ? 1.0f : 0.0f); put("division", static_cast<float>(p.division));
    }

    juce::AudioProcessorValueTreeState state;
    rl::License license;
    std::atomic<float> inLevel {0}, wetLevel {0}, bpm {120};
    std::atomic<int> noteShown {-1};
    int program = 0;

private:
    float v(size_t i) const { return values[i]->load(); }
    bool f(size_t i) const { return flags[i]->load() >= 0.5f; }
    void render(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi, bool hostBypass) {
        juce::ScopedNoDenormals noDenormals;
        for (int c = getTotalNumInputChannels(); c < buffer.getNumChannels(); ++c) buffer.clear(c, 0, buffer.getNumSamples());
        if (buffer.getNumChannels() == 0) return;
        for (const auto m : midi) {   // dernière note tenue = hauteur (par rapport au Do 3, MIDI 60)
            if (m.numBytes != 3) continue;
            const auto msg = m.getMessage();
            if (msg.isNoteOn()) midiNote = msg.getNoteNumber();
            else if (msg.isNoteOff() && msg.getNoteNumber() == midiNote) midiNote = -1;
            else if (msg.isAllNotesOff() || msg.isAllSoundOff()) midiNote = -1;
        }
        double tempo = 120;
        if (auto* ph = getPlayHead()) if (const auto pos = ph->getPosition()) tempo = pos->getBpm().orFallback(120.0);
        bpm.store(static_cast<float>(tempo), std::memory_order_relaxed);
        xray::Settings s;
        s.pitch = v(0); s.spliceMs = v(1); s.delayMs = v(2); s.feedback = v(3) / 100; s.mix = v(4) / 100; s.gateDb = v(5);
        s.duck = v(6) / 100; s.hpHz = v(7); s.lpHz = v(8); s.width = v(9) / 100; s.outputDb = v(10);
        s.bypass = f(0) || hostBypass || !license.allowed(); s.reverse = f(1);
        if (f(2)) s.delayMs = std::min(2000.0f, divisionBeats[juce::jlimit(0, 6, static_cast<int>(division->load()))] * 60000.0f / static_cast<float>(juce::jlimit(30.0, 300.0, tempo)));
        if (f(3) && midiNote >= 0) s.pitch = static_cast<float>(juce::jlimit(-24, 24, midiNote - 60));
        noteShown.store(f(3) ? midiNote : -1, std::memory_order_relaxed);
        const float before = buffer.getMagnitude(0, buffer.getNumSamples());
        engine.process(buffer.getArrayOfWritePointers(), buffer.getNumSamples(), s);
        inLevel.store(before, std::memory_order_relaxed);
        wetLevel.store(buffer.getMagnitude(0, buffer.getNumSamples()), std::memory_order_relaxed);
    }
    std::array<std::atomic<float>*, controls.size()> values {};
    std::array<std::atomic<float>*, toggles.size()> flags {};
    std::atomic<float>* division = nullptr;
    int midiNote = -1;
    xray::Engine engine;
};

class Editor final : public juce::AudioProcessorEditor, private juce::Timer {
public:
    explicit Editor(Processor& p) : AudioProcessorEditor(p), processor(p), web(options()) {
        addAndMakeVisible(web);
        setResizable(true, true);
        setResizeLimits(560, 423, 1600, 1209);
        getConstrainer()->setFixedAspectRatio(784.0 / 592.0);
        // Taille d'ouverture 784 × 592, jamais plus de 45 % de la surface de l'écran.
        double scale = 1.0;
        if (const auto* d = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay())
            scale = juce::jmin(1.0, std::sqrt(0.45 * d->userArea.getWidth() * d->userArea.getHeight() / (784.0 * 592.0)));
        setSize(juce::roundToInt(784 * scale), juce::roundToInt(592 * scale));
        web.goToURL(juce::WebBrowserComponent::getResourceProviderRoot());
        processor.license.start();
        updateTimer();
    }
    ~Editor() override { stopTimer(); processor.license.closePanel(); }
    void resized() override { web.setBounds(getLocalBounds()); }

private:
    using Browser = juce::WebBrowserComponent;
    Browser::Options options() {
        auto o = Browser::Options{}.withNativeIntegrationEnabled()
            .withResourceProvider([](const juce::String& url) -> std::optional<Browser::Resource> {
                const auto name = url == "/" ? juce::String("index.html") : url.fromFirstOccurrenceOf("/", false, false);
                for (int i = 0; i < BinaryData::namedResourceListSize; ++i) {
                    if (name != BinaryData::originalFilenames[i]) continue;
                    int size = 0; const auto* data = BinaryData::getNamedResource(BinaryData::namedResourceList[i], size);
                    if (data == nullptr || size <= 0) return std::nullopt;
                    std::vector<std::byte> bytes(static_cast<size_t>(size)); std::memcpy(bytes.data(), data, bytes.size());
                    const auto mime = name.endsWith(".html") ? "text/html" : name.endsWith(".webp") ? "image/webp" : name.endsWith(".jpg") ? "image/jpeg" : "image/png";
                    return Browser::Resource{std::move(bytes), mime};
                }
                return std::nullopt;
            })
            .withNativeFunction("getState", [this](const auto&, auto complete) { complete(snapshot()); })
            .withNativeFunction("setParam", [this](const auto& a, auto complete) {
                if (a.size() == 2) if (auto* q = processor.state.getParameter(a[0].toString())) q->setValueNotifyingHost(q->convertTo0to1(static_cast<float>(a[1])));
                complete({});
            })
            .withNativeFunction("gesture", [this](const auto& a, auto complete) {
                if (a.size() == 2) if (auto* q = processor.state.getParameter(a[0].toString())) { if (static_cast<bool>(a[1])) q->beginChangeGesture(); else q->endChangeGesture(); }
                complete({});
            })
            .withNativeFunction("loadPreset", [this](const auto& a, auto complete) {
                if (a.size() == 1) processor.setCurrentProgram(static_cast<int>(a[0]));
                complete(processor.program);
            })
            .withNativeFunction("openUrl", [](const auto& a, auto complete) {
                const auto u = a.size() == 1 ? a[0].toString() : juce::String();
                if (u == "https://roomlabsaudio.com/" || u == "https://roomlabsaudio.com/plugins") juce::URL(u).launchInDefaultBrowser();
                complete({});
            })
            .withNativeFunction("license", [this](const auto& a, auto complete) {
                if (a.size() == 1 && a[0].toString() == "ouvrir") processor.license.showPanel(*this);
                complete(processor.license.status());
            });
#if JUCE_WINDOWS
        o = o.withBackend(Browser::Options::Backend::webview2);
#endif
        return o;
    }
    juce::var snapshot() {
        auto r = std::make_unique<juce::DynamicObject>();
        for (auto* p : processor.getParameters()) if (auto* q = dynamic_cast<juce::RangedAudioParameter*>(p)) r->setProperty(q->getParameterID(), q->convertFrom0to1(q->getValue()));
        r->setProperty("program", processor.program);
        juce::Array<juce::var> names; for (const auto& pr : xray::presets) names.add(juce::String::fromUTF8(pr.name));
        r->setProperty("presets", names);
        return juce::var(r.release());
    }
    void visibilityChanged() override { updateTimer(); }
    void parentHierarchyChanged() override { updateTimer(); }
    void updateTimer() {
        if (isShowing()) {
            if (!isTimerRunning()) startTimerHz(25);
        } else {
            stopTimer();
        }
    }

    void timerCallback() override {
        if (!isShowing()) {
            stopTimer();
            return;
        }
        juce::Array<juce::var> fb;
        fb.add(processor.inLevel.load(std::memory_order_relaxed)); fb.add(processor.wetLevel.load(std::memory_order_relaxed));
        fb.add(processor.bpm.load(std::memory_order_relaxed)); fb.add(processor.noteShown.load(std::memory_order_relaxed));
        web.emitEventIfBrowserIsVisible("fb", juce::var(fb));
        const auto s = snapshot(); const auto json = juce::JSON::toString(s, true);
        if (json != last) { last = json; web.emitEventIfBrowserIsVisible("params", s); }
    }
    Processor& processor;
    Browser web;
    juce::String last;
};
juce::AudioProcessorEditor* Processor::createEditor() { return new Editor(*this); }
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new Processor(); }
