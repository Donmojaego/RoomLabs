#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_gui_extra/juce_gui_extra.h>
#include "BinaryData.h"
#include "RLLicense.h"
#include "engine/Width.h"
#include <cstring>

namespace {
constexpr std::array ids {"width", "center", "focus", "mix", "output", "bypass"};
juce::AudioProcessorValueTreeState::ParameterLayout makeLayout() {
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{"width", 1}, juce::String::fromUTF8("Largeur"), juce::NormalisableRange<float>{0.0f, 2.0f, 0.01f}, 1.0f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{"center", 1}, juce::String::fromUTF8("Centre"), juce::NormalisableRange<float>{-1.0f, 1.0f, 0.01f}, 0.0f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{"focus", 1}, juce::String::fromUTF8("Focus graves"), juce::NormalisableRange<float>{0.0f, 1.0f, 0.01f}, 0.0f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{"mix", 1}, juce::String::fromUTF8("Mixage"), juce::NormalisableRange<float>{0.0f, 1.0f, 0.01f}, 1.0f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{"output", 1}, juce::String::fromUTF8("Sortie (dB)"), juce::NormalisableRange<float>{-24.0f, 12.0f, 0.1f}, 0.0f));
    layout.add(std::make_unique<juce::AudioParameterBool>(juce::ParameterID{"bypass", 1}, juce::String::fromUTF8("Contourner"), false));
    return layout;
}

class Processor final : public juce::AudioProcessor {
public:
    Processor() : AudioProcessor(BusesProperties().withInput("Entrée", juce::AudioChannelSet::stereo(), true)
                                                   .withOutput("Sortie", juce::AudioChannelSet::stereo(), true)),
                  state(*this, nullptr, "NASA7Spatializer", makeLayout()) {
        for (size_t i = 0; i < ids.size(); ++i)
            values[i] = state.getRawParameterValue(ids[i]);
    }
    const juce::String getName() const override { return "NASA7 Spatializer"; }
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
                if (param->isDiscrete()) param->setValueNotifyingHost(param->convertTo0to1(state.getRawParameterValue(id)->load()));
            }
        }
    }

    juce::AudioProcessorValueTreeState state;
    std::atomic<int> skin {0};
    std::array<std::atomic<float>, 8> feedback {};
    rl::License license;

private:
    void render(juce::AudioBuffer<float>& buffer, bool hostBypass) {
        juce::ScopedNoDenormals noDenormals;
        nasa::Settings settings;
        settings.width = values[0]->load();
        settings.center = values[1]->load();
        settings.focus = values[2]->load();
        settings.mix = values[3]->load();
        settings.output = values[4]->load();
        settings.bypass = values[5]->load() >= 0.5f || hostBypass || !license.allowed();
        engine.begin(settings);
        if (buffer.getNumChannels() == 0) return;
        auto* left = buffer.getWritePointer(0);
        auto* right = buffer.getNumChannels() > 1 ? buffer.getWritePointer(1) : nullptr;
        const bool mono = getTotalNumInputChannels() == 1 || right == nullptr;
        for (int i = 0; i < buffer.getNumSamples(); ++i) {
            float l = left[i], r = mono ? l : right[i];
            engine.process(l, r, mono);
            left[i] = right ? l : (l + r) * 0.5f;
            if (right) right[i] = r;
        }
        const auto& f = engine.feedback;
        const std::array readings {f.correlation, f.monoDelta, f.width, f.left, f.right, f.side};
        for (size_t i = 0; i < readings.size(); ++i)
            feedback[i].store(static_cast<float>(readings[i]), std::memory_order_relaxed);
    }
    std::array<std::atomic<float>*, ids.size()> values {};
    nasa::Engine engine;
};

class Editor final : public juce::AudioProcessorEditor, private juce::Timer {
public:
    explicit Editor(Processor& p) : AudioProcessorEditor(p), processor(p), web(options()) {
        addAndMakeVisible(web);
        setResizable(true, true);
        constexpr int baseW = 513, baseH = 613;   // -5 %
        float scale = 1.0f;
        if (auto* display = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay()) {
            const auto area = display->userArea;
            scale = juce::jmin(1.0f, std::sqrt(0.45f * float(area.getWidth()) * float(area.getHeight()) / float(baseW * baseH)));
        }
        getConstrainer()->setFixedAspectRatio(double(baseW) / baseH);
        setResizeLimits(340, 406, 1080, 1290);
        setSize(juce::roundToInt(baseW * scale), juce::roundToInt(baseH * scale));
        web.goToURL(juce::WebBrowserComponent::getResourceProviderRoot());
        processor.license.start();
        startTimerHz(25);
    }
    ~Editor() override { processor.license.closePanel(); }
    void resized() override { web.setBounds(getLocalBounds()); }
private:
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
                if (args.size() == 1) {
                    const auto url = args[0].toString();
                    if (url.startsWith("https://roomlabsaudio.com")) juce::URL(url).launchInDefaultBrowser();
                }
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
        if (! isShowing()) return;   // fenêtre cachée : aucun envoi vers l'interface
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
