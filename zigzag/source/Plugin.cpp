#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_gui_extra/juce_gui_extra.h>
#include "BinaryData.h"
#include "RLLicense.h"
#include "engine/ZigZag.h"
#include <cstring>

namespace {
constexpr std::array ids {"mode", "direction", "shape", "division", "repeats", "points", "sync", "barReset", "halfSecond", "hold", "bypass", "seconds", "degrees", "width", "centre", "phase", "balance", "swing", "corners", "randomSmooth", "mix", "output", "randomRate", "seed", "node0", "node1", "node2", "node3", "node4", "node5", "node6", "node7"};
juce::AudioProcessorValueTreeState::ParameterLayout makeLayout() {
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    layout.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{"mode", 1}, juce::String::fromUTF8("Mode"), juce::StringArray{juce::String::fromUTF8("Auto Pan"), juce::String::fromUTF8("Ping-Pong"), juce::String::fromUTF8("ZigZag"), juce::String::fromUTF8("Aléatoire"), juce::String::fromUTF8("Orbite 180°"), juce::String::fromUTF8("Orbite 360°")}, 0));
    layout.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{"direction", 1}, juce::String::fromUTF8("Sens"), juce::StringArray{juce::String::fromUTF8("L → R"), juce::String::fromUTF8("R → L"), juce::String::fromUTF8("Alterné")}, 0));
    layout.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{"shape", 1}, juce::String::fromUTF8("Forme"), juce::StringArray{juce::String::fromUTF8("Sinus"), juce::String::fromUTF8("Triangle"), juce::String::fromUTF8("Carré lissé")}, 0));
    layout.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{"division", 1}, juce::String::fromUTF8("Division"), juce::StringArray{juce::String::fromUTF8("1/8"), juce::String::fromUTF8("1/4"), juce::String::fromUTF8("1/2"), juce::String::fromUTF8("Noire pointée"), juce::String::fromUTF8("1 mesure"), juce::String::fromUTF8("2 mesures")}, 1));
    layout.add(std::make_unique<juce::AudioParameterInt>(juce::ParameterID{"repeats", 1}, juce::String::fromUTF8("Répétitions (0 = boucle)"), 0, 32, 0));
    layout.add(std::make_unique<juce::AudioParameterInt>(juce::ParameterID{"points", 1}, juce::String::fromUTF8("Nombre de points"), 2, 8, 4));
    layout.add(std::make_unique<juce::AudioParameterBool>(juce::ParameterID{"sync", 1}, juce::String::fromUTF8("Synchro DAW"), true));
    layout.add(std::make_unique<juce::AudioParameterBool>(juce::ParameterID{"barReset", 1}, juce::String::fromUTF8("Recaler à la mesure"), false));
    layout.add(std::make_unique<juce::AudioParameterBool>(juce::ParameterID{"halfSecond", 1}, juce::String::fromUTF8("Fixer à 0,5 s"), false));
    layout.add(std::make_unique<juce::AudioParameterBool>(juce::ParameterID{"hold", 1}, juce::String::fromUTF8("Maintenir les pas"), false));
    layout.add(std::make_unique<juce::AudioParameterBool>(juce::ParameterID{"bypass", 1}, juce::String::fromUTF8("Contourner"), false));
    layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{"seconds", 1}, juce::String::fromUTF8("Durée libre (s)"), juce::NormalisableRange<float>{0.05f, 16, 0.001f}, 0.5f));
    layout.add(std::make_unique<juce::AudioParameterInt>(juce::ParameterID{"degrees", 1}, juce::String::fromUTF8("Angle (0 = auto)"), 0, 360, 0));
    layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{"width", 1}, juce::String::fromUTF8("Amplitude"), juce::NormalisableRange<float>{0, 1, 0.01f}, 1.0f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{"centre", 1}, juce::String::fromUTF8("Centre"), juce::NormalisableRange<float>{-1, 1, 0.01f}, 0.0f));
    layout.add(std::make_unique<juce::AudioParameterInt>(juce::ParameterID{"phase", 1}, juce::String::fromUTF8("Phase (°)"), 0, 360, 0));
    layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{"balance", 1}, juce::String::fromUTF8("Séjour gauche"), juce::NormalisableRange<float>{0.05f, 0.95f, 0.01f}, 0.5f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{"swing", 1}, juce::String::fromUTF8("Swing"), juce::NormalisableRange<float>{0, 0.75f, 0.01f}, 0.0f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{"corners", 1}, juce::String::fromUTF8("Lissage des angles"), juce::NormalisableRange<float>{0, 1, 0.01f}, 0.25f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{"randomSmooth", 1}, juce::String::fromUTF8("Lissage du hasard"), juce::NormalisableRange<float>{0, 1, 0.01f}, 0.35f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{"mix", 1}, juce::String::fromUTF8("Mixage"), juce::NormalisableRange<float>{0, 1, 0.01f}, 1.0f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{"output", 1}, juce::String::fromUTF8("Sortie (dB)"), juce::NormalisableRange<float>{-24, 12, 0.1f}, 0.0f));
    layout.add(std::make_unique<juce::AudioParameterInt>(juce::ParameterID{"randomRate", 1}, juce::String::fromUTF8("Pas aléatoires / cycle"), 1, 16, 2));
    layout.add(std::make_unique<juce::AudioParameterInt>(juce::ParameterID{"seed", 1}, juce::String::fromUTF8("Graine"), 0, 16777215, 43));
    layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{"node0", 1}, juce::String::fromUTF8("Point 1"), juce::NormalisableRange<float>{-1, 1, 0.01f}, -1.0f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{"node1", 1}, juce::String::fromUTF8("Point 2"), juce::NormalisableRange<float>{-1, 1, 0.01f}, 0.8f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{"node2", 1}, juce::String::fromUTF8("Point 3"), juce::NormalisableRange<float>{-1, 1, 0.01f}, -0.5f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{"node3", 1}, juce::String::fromUTF8("Point 4"), juce::NormalisableRange<float>{-1, 1, 0.01f}, 1.0f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{"node4", 1}, juce::String::fromUTF8("Point 5"), juce::NormalisableRange<float>{-1, 1, 0.01f}, -0.8f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{"node5", 1}, juce::String::fromUTF8("Point 6"), juce::NormalisableRange<float>{-1, 1, 0.01f}, 0.4f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{"node6", 1}, juce::String::fromUTF8("Point 7"), juce::NormalisableRange<float>{-1, 1, 0.01f}, -0.2f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{"node7", 1}, juce::String::fromUTF8("Point 8"), juce::NormalisableRange<float>{-1, 1, 0.01f}, 0.7f));
    return layout;
}

class Processor final : public juce::AudioProcessor {
public:
    Processor() : AudioProcessor(BusesProperties().withInput("Entrée", juce::AudioChannelSet::stereo(), true)
                                                   .withOutput("Sortie", juce::AudioChannelSet::stereo(), true)),
                  state(*this, nullptr, "ZigZag", makeLayout()) {
        for (size_t i = 0; i < ids.size(); ++i)
            values[i] = state.getRawParameterValue(ids[i]);
    }
    const juce::String getName() const override { return "ZigZag"; }
    double getTailLengthSeconds() const override { return 0; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return "Défaut"; }
    void changeProgramName(int, const juce::String&) override {}
    bool hasEditor() const override { return true; }
    juce::AudioProcessorEditor* createEditor() override;
    juce::AudioProcessorParameter* getBypassParameter() const override { return state.getParameter("bypass"); }
    bool isBusesLayoutSupported(const BusesLayout& layout) const override {
        const auto in = layout.getMainInputChannelSet(), out = layout.getMainOutputChannelSet();
        return (in == juce::AudioChannelSet::mono() || in == juce::AudioChannelSet::stereo())
            && (out == juce::AudioChannelSet::stereo() || in == out);
    }
    void prepareToPlay(double rate, int) override { engine.prepare(rate); }
    void releaseResources() override {}
    void processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer&) override { render(buffer, false); }
    void processBlockBypassed(juce::AudioBuffer<float>& buffer, juce::MidiBuffer&) override { render(buffer, true); }
    void getStateInformation(juce::MemoryBlock& block) override {
        auto snapshot = state.copyState();
        snapshot.setProperty("skin", skin.load(), nullptr);
        if (auto xml = snapshot.createXml()) copyXmlToBinary(*xml, block);
    }
    void setStateInformation(const void* data, int bytes) override {
        if (auto xml = getXmlFromBinary(data, bytes); xml && xml->hasTagName(state.state.getType())) {
            auto snapshot = juce::ValueTree::fromXml(*xml);
            skin.store(juce::jlimit(0, 2, static_cast<int>(snapshot.getProperty("skin", 0))));
            state.replaceState(snapshot);
            for (const auto* id : ids) {
                auto* param = state.getParameter(id);
                if (param->isDiscrete()) param->setValueNotifyingHost(param->getValue());
            }
        }
    }

    juce::AudioProcessorValueTreeState state;
    std::atomic<int> skin {0};
    std::atomic<bool> reset {false};
    std::array<std::atomic<float>, 8> feedback {};
    rl::License license;

private:
    void render(juce::AudioBuffer<float>& buffer, bool hostBypass) {
        juce::ScopedNoDenormals noDenormals;
        zigzag::Settings settings;
        settings.mode = static_cast<zigzag::Mode>(static_cast<int>(values[0]->load()));
        settings.direction = static_cast<int>(values[1]->load());
        settings.shape = static_cast<int>(values[2]->load());
        settings.division = static_cast<int>(values[3]->load());
        settings.repeats = static_cast<int>(values[4]->load());
        settings.points = static_cast<int>(values[5]->load());
        settings.sync = values[6]->load() >= 0.5f;
        settings.barReset = values[7]->load() >= 0.5f;
        settings.halfSecond = values[8]->load() >= 0.5f;
        settings.hold = values[9]->load() >= 0.5f;
        settings.bypass = values[10]->load() >= 0.5f;
        settings.seconds = values[11]->load();
        settings.degrees = static_cast<int>(values[12]->load());
        settings.width = values[13]->load();
        settings.centre = values[14]->load();
        settings.phase = static_cast<int>(values[15]->load());
        settings.balance = values[16]->load();
        settings.swing = values[17]->load();
        settings.corners = values[18]->load();
        settings.randomSmooth = values[19]->load();
        settings.mix = values[20]->load();
        settings.output = values[21]->load();
        settings.randomRate = static_cast<int>(values[22]->load());
        settings.seed = static_cast<uint32_t>(values[23]->load());
        settings.nodes[0] = values[24]->load();
        settings.nodes[1] = values[25]->load();
        settings.nodes[2] = values[26]->load();
        settings.nodes[3] = values[27]->load();
        settings.nodes[4] = values[28]->load();
        settings.nodes[5] = values[29]->load();
        settings.nodes[6] = values[30]->load();
        settings.nodes[7] = values[31]->load();
        settings.bypass |= hostBypass || !license.allowed();
        zigzag::Transport t;
        if (auto* playhead = getPlayHead()) {
            if (const auto position = playhead->getPosition()) {
                t.bpm = juce::jlimit(1.0, 999.0, position->getBpm().orFallback(120.0));
                if (const auto signature = position->getTimeSignature(); signature && signature->denominator > 0)
                    t.beatsPerBar = 4.0 * signature->numerator / signature->denominator;
                t.playing = position->getIsPlaying();
                if (const auto ppq = position->getPpqPosition()) { t.hasPpq = true; t.ppq = *ppq; }
                if (const auto bar = position->getPpqPositionOfLastBarStart()) { t.hasBar = true; t.barStart = *bar; }
            }
        }
#if JucePlugin_Build_Standalone
        if (wrapperType == wrapperType_Standalone) { t.playing = true; t.hasPpq = false; }
#endif
        engine.begin(settings, t, buffer.getNumSamples(), reset.exchange(false));
        if (buffer.getNumChannels() == 0) return;
        auto* left = buffer.getWritePointer(0);
        auto* right = buffer.getNumChannels() > 1 ? buffer.getWritePointer(1) : nullptr;
        const bool mono = getTotalNumInputChannels() == 1;
        for (int i = 0; i < buffer.getNumSamples(); ++i) {
            float l = left[i], r = mono || right == nullptr ? l : right[i];
            engine.process(l, r);
            left[i] = right ? l : (l + r) * 0.5f;
            if (right) right[i] = r;
        }
        const auto& f = engine.feedback;
        const std::array readings {f.pan, f.angle, f.progress, f.left, f.right, t.bpm, t.beatsPerBar, f.step};
        for (size_t i = 0; i < readings.size(); ++i)
            feedback[i].store(static_cast<float>(readings[i]), std::memory_order_relaxed);
    }
    std::array<std::atomic<float>*, ids.size()> values {};
    zigzag::Engine engine;
};

class Editor final : public juce::AudioProcessorEditor, private juce::Timer {
public:
    explicit Editor(Processor& p) : AudioProcessorEditor(p), processor(p), web(options()) {
        addAndMakeVisible(web);
        setResizable(true, true);
        constexpr int width = 980, height = 735;
        auto maximum = 1.5;
        auto opening = 0.75;
        if (const auto* display = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay()) {
            const auto area = display->userArea;
            const auto fit = juce::jmin(area.getWidth() / double(width), area.getHeight() / double(height));
            maximum = juce::jmin(maximum, fit);
            opening = juce::jmin(opening, fit, std::sqrt(0.45 * area.getWidth() * area.getHeight() / (width * height)));
        }
        const auto minimum = juce::jmin(0.5, opening);
        setResizeLimits(int(width * minimum), int(height * minimum), int(width * maximum), int(height * maximum));
        getConstrainer()->setFixedAspectRatio(double(width) / height);
        setSize(int(width * opening), int(height * opening));
        web.goToURL(juce::WebBrowserComponent::getResourceProviderRoot());
        processor.license.start();
        updateTimer();
    }
    ~Editor() override { stopTimer(); processor.license.closePanel(); }
    void resized() override { web.setBounds(getLocalBounds()); }
private:
    void visibilityChanged() override { updateTimer(); }
    void parentHierarchyChanged() override { updateTimer(); }
    void updateTimer() {
        if (isShowing()) {
            if (!isTimerRunning()) startTimerHz(25);
        } else {
            stopTimer();
        }
    }
    using Browser = juce::WebBrowserComponent;
    Browser::Options options() {
        auto opts = Browser::Options{}.withNativeIntegrationEnabled()
            .withResourceProvider([](const juce::String& url) -> std::optional<Browser::Resource> {
                const auto name = url == "/" ? juce::String("index.html") : url.fromFirstOccurrenceOf("/", false, false);
                for (int i = 0; i < BinaryData::namedResourceListSize; ++i) {
                    if (name != BinaryData::originalFilenames[i]) continue;
                    int size = 0;
                    const auto* data = BinaryData::getNamedResource(BinaryData::namedResourceList[i], size);
                    if (data == nullptr || size <= 0) return std::nullopt;
                    std::vector<std::byte> bytes(static_cast<size_t>(size));
                    std::memcpy(bytes.data(), data, bytes.size());
                    const auto mime = name.endsWith(".html") ? "text/html"
                        : name.endsWith(".webp") ? "image/webp" : name.endsWith(".js") ? "text/javascript" : "image/png";
                    return Browser::Resource{std::move(bytes), mime};
                }
                return std::nullopt;
            })
            .withNativeFunction("getState", [this](const auto&, auto complete) { complete(snapshot()); })
            .withNativeFunction("setParam", [this](const auto& args, auto complete) {
                if (args.size() == 2)
                    if (auto* param = processor.state.getParameter(args[0].toString()))
                        param->setValueNotifyingHost(param->convertTo0to1(static_cast<float>(args[1])));
                complete({});
            })
            .withNativeFunction("gesture", [this](const auto& args, auto complete) {
                if (args.size() == 2)
                    if (auto* param = processor.state.getParameter(args[0].toString())) {
                        if (static_cast<bool>(args[1])) param->beginChangeGesture();
                        else param->endChangeGesture();
                    }
                complete({});
            })
            .withNativeFunction("setUi", [this](const auto& args, auto complete) {
                if (args.size() == 1) processor.skin.store(juce::jlimit(0, 2, static_cast<int>(args[0])));
                complete({});
            })
            .withNativeFunction("license", [this](const auto& args, auto complete) {
                if (args.size() == 1 && args[0].toString() == "ouvrir") processor.license.showPanel(*this);
                complete(processor.license.status());
            })
            .withNativeFunction("openUrl", [](const auto& args, auto complete) {
                const auto u = args.size() == 1 ? args[0].toString() : juce::String();
                if (u == "https://roomlabsaudio.com/" || u == "https://roomlabsaudio.com/plugins") juce::URL(u).launchInDefaultBrowser();
                complete({});
            })
            .withNativeFunction("reset", [this](const auto&, auto complete) {
                processor.reset.store(true);
                complete({});
            });
#if JUCE_WINDOWS
        opts = opts.withBackend(Browser::Options::Backend::webview2);
#endif
        return opts;
    }
    juce::var snapshot() {
        auto result = std::make_unique<juce::DynamicObject>();
        result->setProperty("skin", processor.skin.load());
        for (const auto* id : ids) result->setProperty(id, processor.state.getRawParameterValue(id)->load());
        return juce::var(result.release());
    }
    void timerCallback() override {
        if (!isShowing()) {
            stopTimer();
            return;
        }
        juce::Array<juce::var> fb;
        for (const auto& value : processor.feedback) fb.add(value.load(std::memory_order_relaxed));
        web.emitEventIfBrowserIsVisible("fb", juce::var(fb));
        const auto parameters = snapshot();
        const auto json = juce::JSON::toString(parameters, true);
        if (json != lastState) {
            lastState = json;
            web.emitEventIfBrowserIsVisible("params", parameters);
        }
    }
    Processor& processor;
    Browser web;
    juce::String lastState;
};
juce::AudioProcessorEditor* Processor::createEditor() { return new Editor(*this); }
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new Processor(); }
