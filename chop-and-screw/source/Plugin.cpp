#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_gui_extra/juce_gui_extra.h>
#include "BinaryData.h"
#include "RLLicense.h"
#include "engine/Voice.h"
#include <cstring>
#include <mutex>
#include <string_view>

namespace {
struct Control { const char* id; const char* label; float min, max, step, initial; };
constexpr std::array controls {
    Control{"pitch", "Hauteur", -24, 24, 0.01f, 0},
    Control{"formant", "Formant", -12, 12, 0.01f, 0},
    Control{"mix", "Mixage", 0, 100, 1, 100},
    Control{"output", "Sortie", -24, 12, 0.1f, 0},
    Control{"stretch", "Durée du fichier", 50, 200, 1, 100},
    Control{"bounceAmount", "Intensité du saut", 0, 100, 1, 60},
    Control{"bounceSpeed", "Durée du saut", 0.25f, 4, 0.01f, 1}
};
constexpr std::array toggles {
    std::pair{"bypass", "Contourner"}, std::pair{"preserve", "Garder la durée"},
    std::pair{"bounce", "Saut hydraulique"}, std::pair{"bounceSync", "Synchroniser le saut"}
};

juce::AudioProcessorValueTreeState::ParameterLayout makeLayout() {
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    for (const auto& c : controls)
        layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{c.id, 1}, juce::String::fromUTF8(c.label),
                   juce::NormalisableRange<float>{c.min, c.max, c.step}, c.initial));
    for (const auto& [id, label] : toggles)
        layout.add(std::make_unique<juce::AudioParameterBool>(juce::ParameterID{id, 1}, juce::String::fromUTF8(label), std::string_view(id) == "preserve"));
    return layout;
}

class Processor final : public juce::AudioProcessor {
public:
    Processor() : AudioProcessor(BusesProperties().withInput("Entrée", juce::AudioChannelSet::stereo(), true)
                                                   .withOutput("Sortie", juce::AudioChannelSet::stereo(), true)),
                  state(*this, nullptr, "ChopAndScrew", makeLayout()) {
        for (size_t i = 0; i < controls.size(); ++i) values[i] = state.getRawParameterValue(controls[i].id);
        bypass = state.getRawParameterValue("bypass");
    }
    const juce::String getName() const override { return "Chop & Screw"; }
    double getTailLengthSeconds() const override { return 0.2; }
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
        const auto input = layout.getMainInputChannelSet(), output = layout.getMainOutputChannelSet();
        return input == output && (input == juce::AudioChannelSet::mono() || input == juce::AudioChannelSet::stereo());
    }
    void prepareToPlay(double rate, int) override {
        voice.prepare(getTotalNumOutputChannels(), rate);
        setLatencySamples(voice.latency());
    }
    void releaseResources() override {}
    void reset() override { voice.reset(); }
    void processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer&) override { render(buffer, false); }
    void processBlockBypassed(juce::AudioBuffer<float>& buffer, juce::MidiBuffer&) override { render(buffer, true); }
    void getStateInformation(juce::MemoryBlock& block) override {
        auto snapshot = state.copyState();
        snapshot.removeProperty("skin", nullptr);
        snapshot.setProperty("car", car.load(), nullptr);
        if (auto xml = snapshot.createXml()) copyXmlToBinary(*xml, block);
    }
    void setStateInformation(const void* data, int bytes) override {
        if (auto xml = getXmlFromBinary(data, bytes); xml && xml->hasTagName(state.state.getType())) {
            auto snapshot = juce::ValueTree::fromXml(*xml);
            car.store(juce::jlimit(0, 2, static_cast<int>(snapshot.getProperty("car", 0))));
            state.replaceState(snapshot);
            for (const auto& [id, label] : toggles) {
                juce::ignoreUnused(label);
                auto* param = state.getParameter(id);
                param->setValueNotifyingHost(param->getValue());
            }
        }
    }

    chop::Tone tone() const {
        return {values[0]->load(), values[1]->load(), values[2]->load() / 100, values[3]->load(), bypass->load() >= 0.5f};
    }

    juce::AudioProcessorValueTreeState state;
    rl::License license;
    std::atomic<int> car {0};
    std::atomic<float> level {0}, bpm {120};
    std::atomic<bool> transportPlaying {false};
    std::atomic<unsigned> telemetryFrame {0};

private:
    void render(juce::AudioBuffer<float>& buffer, bool hostBypass) {
        juce::ScopedNoDenormals noDenormals;
        if (buffer.getNumChannels() == 0) return;
        auto settings = tone();
        settings.bypass |= hostBypass || !license.allowed();
        voice.process(buffer.getArrayOfWritePointers(), buffer.getNumSamples(), settings);
        level.store(buffer.getMagnitude(0, buffer.getNumSamples()), std::memory_order_relaxed);
        bool playing = false;
        if (auto* playhead = getPlayHead()) {
            if (const auto position = playhead->getPosition()) {
                bpm.store(static_cast<float>(position->getBpm().orFallback(120.0)), std::memory_order_relaxed);
                playing = position->getIsPlaying();
            }
        }
        transportPlaying.store(playing, std::memory_order_relaxed);
        telemetryFrame.fetch_add(1, std::memory_order_release);
    }
    std::array<std::atomic<float>*, controls.size()> values {};
    std::atomic<float>* bypass = nullptr;
    chop::Voice voice;
};

juce::String exportWave(const juce::File& source, const juce::File& destination, chop::Tone tone, float ratio) {
    juce::WavAudioFormat format;
    auto stream = source.createInputStream();
    if (!stream) return "Impossible d’ouvrir le fichier source.";
    std::unique_ptr<juce::AudioFormatReader> reader(format.createReaderFor(stream.release(), true));
    if (!reader || reader->numChannels < 1 || reader->numChannels > 2 || reader->sampleRate < 8000 || reader->sampleRate > 192000
        || reader->lengthInSamples <= 0 || reader->lengthInSamples > reader->sampleRate * 180)
        return "Choisis un WAV mono ou stéréo de 3 minutes maximum (8 à 192 kHz).";
    const auto inputCount = static_cast<int>(reader->lengthInSamples);
    const auto outputCount = juce::roundToInt(inputCount * double(ratio));
    const auto channels = static_cast<int>(reader->numChannels);
    juce::AudioBuffer<float> input(channels, inputCount), output(channels, outputCount);
    if (!reader->read(&input, 0, inputCount, 0, true, channels == 2)) return "Lecture du WAV interrompue.";
    if (tone.bypass) tone = {};
    if (!chop::renderFile(input.getArrayOfReadPointers(), inputCount, output.getArrayOfWritePointers(), outputCount,
                          channels, reader->sampleRate, tone)) return "Le fichier est trop court pour le traitement.";
    if (!tone.bypass && tone.mix < 1.0f) {
        juce::AudioBuffer<float> dry(channels, outputCount);
        if (!chop::renderFile(input.getArrayOfReadPointers(), inputCount, dry.getArrayOfWritePointers(), outputCount,
                              channels, reader->sampleRate, {})) return "Le fichier est trop court pour le mixage.";
        output.applyGain(tone.mix);
        for (int c = 0; c < channels; ++c) output.addFrom(c, 0, dry, c, 0, outputCount, 1 - tone.mix);
    }
    output.applyGain(std::pow(10.0f, tone.outputDb / 20));
    juce::TemporaryFile temp(destination);
    std::unique_ptr<juce::OutputStream> fileStream = temp.getFile().createOutputStream();
    auto writer = format.createWriterFor(fileStream, juce::AudioFormatWriterOptions{}.withBitsPerSample(24)
                                        .withSampleRate(reader->sampleRate).withNumChannels(channels));
    if (!writer || !writer->writeFromAudioSampleBuffer(output, 0, outputCount)) return "Écriture du WAV impossible.";
    writer.reset();
    return temp.overwriteTargetFileWithTemporary() ? "Export terminé : " + destination.getFileName()
                                                    : "Impossible d’enregistrer le fichier final.";
}

class Editor final : public juce::AudioProcessorEditor, private juce::Timer {
public:
    explicit Editor(Processor& p) : AudioProcessorEditor(p), processor(p), web(options()) {
        addAndMakeVisible(web);
        setResizable(true, true);
        setResizeLimits(560, 423, 1600, 1209);
        getConstrainer()->setFixedAspectRatio(784.0 / 592.0);
        // Taille d'ouverture : 784 × 592 (−20 %), et jamais plus de 45 % de la surface de l'écran.
        double scale = 1.0;
        if (const auto* display = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay()) {
            const auto area = display->userArea;
            scale = juce::jmin(1.0, std::sqrt(0.45 * area.getWidth() * area.getHeight() / (784.0 * 592.0)));
        }
        setSize(juce::roundToInt(784 * scale), juce::roundToInt(592 * scale));
        web.goToURL(juce::WebBrowserComponent::getResourceProviderRoot());
        processor.license.start();
        updateTimer();
    }
    ~Editor() override {
        stopTimer();
        tasks.removeAllJobs(true, -1);
        processor.license.closePanel();
    }
    void resized() override { web.setBounds(getLocalBounds()); }

private:
    void visibilityChanged() override { updateTimer(); }
    void parentHierarchyChanged() override { updateTimer(); }
    void updateTimer() {
        if (isShowing()) {
            if (!isTimerRunning()) startTimerHz(20);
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
                    return Browser::Resource{std::move(bytes), name.endsWith(".html") ? "text/html" : "image/png"};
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
            .withNativeFunction("setCar", [this](const auto& args, auto complete) {
                if (args.size() == 1)
                    processor.car.store(juce::jlimit(0, 2, static_cast<int>(args[0])));
                complete({});
            })
            .withNativeFunction("license", [this](const auto& args, auto complete) {
                if (args.size() == 1 && args[0].toString() == "ouvrir") processor.license.showPanel(*this);
                complete(processor.license.status());
            })
            .withNativeFunction("exportWave", [this](const auto&, auto complete) { chooseSource(); complete({}); });
#if JUCE_WINDOWS
        opts = opts.withBackend(Browser::Options::Backend::webview2);
#endif
        return opts;
    }

    void chooseSource() {
        if (!processor.license.allowed() || chooser || busy) return;
        chooser = std::make_unique<juce::FileChooser>("Ouvrir un WAV", juce::File{}, "*.wav");
        chooser->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                             [this](const auto& dialog) {
            const auto source = dialog.getResult();
            chooser.reset();
            if (source.existsAsFile()) chooseDestination(source);
        });
    }

    void chooseDestination(const juce::File& source) {
        const auto defaultFile = source.getSiblingFile(source.getFileNameWithoutExtension() + " - Chop & Screw.wav");
        chooser = std::make_unique<juce::FileChooser>("Enregistrer le WAV", defaultFile, "*.wav");
        chooser->launchAsync(juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles
                             | juce::FileBrowserComponent::warnAboutOverwriting, [this, source](const auto& dialog) {
            const auto destination = dialog.getResult();
            chooser.reset();
            if (destination == juce::File{}) return;
            if (!destination.hasFileExtension("wav")) {
                web.emitEventIfBrowserIsVisible("export", "Le nom du fichier doit se terminer par .wav.");
                return;
            }
            if (destination == source) {
                web.emitEventIfBrowserIsVisible("export", "Choisis un fichier différent du WAV source.");
                return;
            }
            const auto tone = processor.tone();
            const auto preserve = processor.state.getRawParameterValue("preserve")->load() >= 0.5f;
            const auto ratio = preserve ? 1.0f : processor.state.getRawParameterValue("stretch")->load() / 100;
            busy = true;
            web.emitEventIfBrowserIsVisible("export", "Traitement du WAV en cours…");
            tasks.addJob([this, source, destination, tone, ratio] {
                const auto result = exportWave(source, destination, tone, ratio);
                const std::lock_guard lock(resultMutex);
                exportResult = result;
            });
        });
    }

    juce::var snapshot() {
        auto result = std::make_unique<juce::DynamicObject>();
        result->setProperty("car", processor.car.load());
        for (const auto& c : controls) result->setProperty(c.id, processor.state.getRawParameterValue(c.id)->load());
        for (const auto& [id, label] : toggles) {
            juce::ignoreUnused(label);
            result->setProperty(id, processor.state.getRawParameterValue(id)->load());
        }
        return juce::var(result.release());
    }
    void timerCallback() override {
        if (!isShowing()) {
            stopTimer();
            return;
        }
        juce::String result;
        {
            const std::lock_guard lock(resultMutex);
            result = std::exchange(exportResult, {});
        }
        if (result.isNotEmpty()) {
            busy = false;
            web.emitEventIfBrowserIsVisible("export", result);
        }
        const auto frame = processor.telemetryFrame.load(std::memory_order_acquire);
        silentTicks = frame == lastFrame ? juce::jmin(silentTicks + 1, 15) : 0;
        lastFrame = frame;
        const bool fresh = silentTicks < 15;
        juce::Array<juce::var> fb;
        fb.add(fresh ? processor.level.load(std::memory_order_relaxed) : 0.0f);
        fb.add(processor.bpm.load(std::memory_order_relaxed));
        fb.add(fresh && processor.transportPlaying.load(std::memory_order_relaxed));
        web.emitEventIfBrowserIsVisible("fb", juce::var(fb));
        const auto state = snapshot();
        const auto json = juce::JSON::toString(state, true);
        if (json != lastState) {
            lastState = json;
            web.emitEventIfBrowserIsVisible("params", state);
        }
    }
    Processor& processor;
    unsigned lastFrame = 0;
    int silentTicks = 15;
    Browser web;
    juce::String lastState;
    std::unique_ptr<juce::FileChooser> chooser;
    bool busy = false;
    std::mutex resultMutex;
    juce::String exportResult;
    juce::ThreadPool tasks {1};
};
juce::AudioProcessorEditor* Processor::createEditor() { return new Editor(*this); }
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new Processor(); }
