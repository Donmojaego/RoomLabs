#include <juce_audio_utils/juce_audio_utils.h>
#include "BinaryData.h"
#include "Engine.h"
#include "RLLicense.h"
#include "../../common/brand/RoomLabsBadge.h"

namespace {
using juce::Colour;
using juce::Graphics;
using juce::Rectangle;
constexpr auto pi = juce::MathConstants<float>::pi;
constexpr std::array modeNames {"Harmonic", "Sonic", "Loudness"};
constexpr std::array skinNames {"Studio 77", "Champagne", "Rack Rouge"};

struct Parameter {
    const char* id;
    const char* name;
    const char* unit;
    float minimum, maximum, initial;
};
enum ParameterIndex { driveIndex, harmonicIndex, sonicIndex, loudnessIndex, outputIndex, ceilingIndex, mixIndex };
constexpr std::array parameters {
    Parameter{"drive", "Drive", "%", 0, 100, 0},
    Parameter{"harmonicAmount", "Harmonic intensity", "%", 0, 100, 0},
    Parameter{"sonicAmount", "Sonic intensity", "%", 0, 100, 0},
    Parameter{"loudnessAmount", "Loudness intensity", "%", 0, 100, 0},
    Parameter{"output", "Output", "dB", -12, 12, 0},
    Parameter{"ceiling", "Ceiling", "dBTP", -12, 0, -0.8f},
    Parameter{"mix", "Mix", "%", 0, 100, 100}
};
struct Preset {
    const char* name;
    int mode;
    std::array<float, parameters.size()> values;
};
constexpr std::array presets {
    Preset{"Arena Warmth", m77::harmonic, {22,37,0,0,-0.5f,-0.8f,85}},
    Preset{"Maximus Harmonics", m77::harmonic, {36,66,0,0,-1.2f,-1,88}},
    Preset{"Sonic Focus", m77::sonic, {12,0,32,0,-0.8f,-0.8f,88}},
    Preset{"Clean Loudness", m77::loudness, {34,0,0,19,-0.2f,-0.8f,100}},
    Preset{"Mix Bus Guard", m77::sonic, {0,0,0,0,0,-1,100}}
};

juce::AudioProcessorValueTreeState::ParameterLayout makeLayout() {
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    for (const auto& p : parameters)
        layout.add(std::make_unique<juce::AudioParameterFloat>(
            juce::ParameterID{p.id, 1}, p.name, juce::NormalisableRange<float>{p.minimum, p.maximum, 0.1f},
            p.initial, juce::AudioParameterFloatAttributes{}.withLabel(p.unit)));
    layout.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{"mode", 1}, "Mode",
               juce::StringArray{modeNames[0], modeNames[1], modeNames[2]}, m77::sonic));
    layout.add(std::make_unique<juce::AudioParameterBool>(juce::ParameterID{"bypass", 1}, "Bypass", false));
    return layout;
}

class Processor final : public juce::AudioProcessor {
public:
    Processor() : AudioProcessor(BusesProperties().withInput("Input", juce::AudioChannelSet::stereo(), true)
                 .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
                  state(*this, nullptr, "MaximiserM77", makeLayout()) {
        for (size_t i = 0; i < parameters.size(); ++i)
            values[i] = state.getRawParameterValue(parameters[i].id);
        mode = state.getRawParameterValue("mode");
        bypass = state.getRawParameterValue("bypass");
    }
    const juce::String getName() const override { return "MAXIMISER M77"; }
    double getTailLengthSeconds() const override { return 0; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return "Current"; }
    void changeProgramName(int, const juce::String&) override {}
    bool hasEditor() const override { return true; }
    juce::AudioProcessorEditor* createEditor() override;
    juce::AudioProcessorParameter* getBypassParameter() const override { return state.getParameter("bypass"); }
    bool isBusesLayoutSupported(const BusesLayout& layout) const override {
        const auto in = layout.getMainInputChannelSet();
        return in == layout.getMainOutputChannelSet() &&
               (in == juce::AudioChannelSet::mono() || in == juce::AudioChannelSet::stereo());
    }
    void prepareToPlay(double rate, int) override {
        engine.prepare(rate);
        setLatencySamples(engine.latency());
        for (auto& level : levels)
            level.store(0);
    }
    void releaseResources() override {}
    void processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer&) override { render(buffer, false); }
    void processBlockBypassed(juce::AudioBuffer<float>& buffer, juce::MidiBuffer&) override { render(buffer, true); }
    void getStateInformation(juce::MemoryBlock& block) override {
        auto tree = state.copyState();
        tree.setProperty("skin", skin.load(), nullptr);
        if (auto xml = tree.createXml())
            copyXmlToBinary(*xml, block);
    }
    void setStateInformation(const void* data, int bytes) override {
        if (auto xml = getXmlFromBinary(data, bytes); xml && xml->hasTagName(state.state.getType())) {
            auto tree = juce::ValueTree::fromXml(*xml);
            skin.store(juce::jlimit(0, 2, static_cast<int>(tree.getProperty("skin", 0))));
            state.replaceState(tree);
        }
    }

    int selectedMode() const noexcept { return juce::jlimit(0, 2, static_cast<int>(mode->load())); }
    void selectMode(int index) {
        auto* parameter = state.getParameter("mode");
        parameter->beginChangeGesture();
        parameter->setValueNotifyingHost(parameter->convertTo0to1(static_cast<float>(index)));
        parameter->endChangeGesture();
    }
    void loadPreset(size_t index) {
        const auto& preset = presets[index];
        for (size_t i = 0; i < parameters.size(); ++i) {
            auto* parameter = state.getParameter(parameters[i].id);
            parameter->beginChangeGesture();
            parameter->setValueNotifyingHost(parameter->convertTo0to1(preset.values[i]));
            parameter->endChangeGesture();
        }
        selectMode(preset.mode);
    }

    juce::AudioProcessorValueTreeState state;
    std::array<std::atomic<float>, 3> levels {};
    std::atomic<int> skin {0};
    rl::License license;

private:
    void render(juce::AudioBuffer<float>& buffer, bool hostBypass) {
        juce::ScopedNoDenormals noDenormals;
        m77::Settings settings;
        settings.drive = values[driveIndex]->load() / 100.0f;
        settings.outputDb = values[outputIndex]->load();
        settings.ceilingDb = values[ceilingIndex]->load();
        settings.mix = values[mixIndex]->load() / 100.0f;
        for (int i = 0; i < 3; ++i)
            settings.amount[i] = values[harmonicIndex+i]->load() / 100.0f;
        settings.mode = static_cast<m77::Mode>(selectedMode());
        settings.bypass = hostBypass || bypass->load() > 0.5f || !license.allowed();
        const auto result = engine.process(buffer.getArrayOfWritePointers(), juce::jmin(buffer.getNumChannels(), 2),
                                           buffer.getNumSamples(), settings);
        const float decay = std::exp(-static_cast<float>(buffer.getNumSamples()) /
                                     static_cast<float>(std::max(1.0, getSampleRate() * 0.14)));
        levels[0].store(std::max(result.peak[0], levels[0].load() * decay));
        levels[1].store(std::max(result.peak[1], levels[1].load() * decay));
        levels[2].store(std::max(result.reduction, levels[2].load() * decay));
    }
    m77::Engine engine;
    std::array<std::atomic<float>*, parameters.size()> values {};
    std::atomic<float>* mode = nullptr;
    std::atomic<float>* bypass = nullptr;
};

struct Dial { int x, y, radius; };
struct Face {
    Rectangle<int> crop;
    std::array<Dial, 3> dials;
    std::array<Rectangle<int>, 3> buttons;
};
const std::array faces {
    Face{{10, 130, 667, 516}, {{{156,506,55},{344,506,55},{533,506,55}}},
          {{{172,342,122,34},{316,342,121,34},{462,342,125,34}}}},
    Face{{693, 130, 607, 516}, {{{818,487,42},{997,528,51},{1174,487,41}}},
          {{{795,370,123,36},{936,370,121,36},{1075,370,123,36}}}},
    Face{{1317, 130, 673, 516}, {{{0,0,0},{1669,478,76},{1890,461,39}}},
          {{{1463,416,77,25},{1463,449,77,25},{1463,483,77,25}}}}
};

void lettering(Graphics& g, const juce::String& text, Rectangle<int> area, float size, Colour colour,
               juce::Justification alignment = juce::Justification::centred) {
    g.setColour(colour);
    g.setFont(juce::Font(juce::FontOptions(size, juce::Font::bold)));
    g.drawFittedText(text, area, alignment, 1);
}

class HardwareLook final : public juce::LookAndFeel_V4 {
public:
    std::array<juce::Image, 6> caps;
    Colour light {0xffffb947};
    bool champagne = false;

    void drawRotarySlider(Graphics& g, int x, int y, int w, int h, float value, float start, float end,
                          juce::Slider& slider) override {
        const int index = slider.getComponentID().getIntValue();
        const auto rect = Rectangle<float>(static_cast<float>(x), static_cast<float>(y),
                                          static_cast<float>(w), static_cast<float>(h));
        const auto centre = rect.getCentre();
        const float a = juce::jmap(value, start, end) - 2*pi - (index == 5 ? 0.65f : 0.0f);
        if (index >= 0 && index < static_cast<int>(caps.size()) && caps[index].isValid()) {
            const auto& cap = caps[index];
            juce::Path aperture;
            aperture.addEllipse(rect);
            Graphics::ScopedSaveState save(g);
            g.reduceClipRegion(aperture);
            g.drawImageTransformed(cap, juce::AffineTransform::translation(-cap.getWidth() * 0.5f, -cap.getHeight() * 0.5f)
                .scaled(w / static_cast<float>(cap.getWidth()), h / static_cast<float>(cap.getHeight()))
                .rotated(a).translated(centre.x, centre.y));
            return;
        }

        g.setColour(Colour(0xff211b16));
        g.fillEllipse(rect);
        g.setGradientFill(juce::ColourGradient(Colour(0xff9f9688), rect.getTopLeft(),
                                               Colour(0xff242019), rect.getBottomRight(), false));
        g.fillEllipse(rect.reduced(w * 0.08f));
        const juce::Point<float> direction(std::sin(a), -std::cos(a));
        g.setColour(light);
        g.drawLine({centre + direction * w * 0.23f, centre + direction * w * 0.38f}, w * 0.05f);
    }

    void drawButtonBackground(Graphics& g, juce::Button& button, const Colour&, bool over, bool down) override {
        const bool active = button.getToggleState();
        const auto box = button.getLocalBounds().toFloat().reduced(1);
        const Colour top = active ? Colour(0xff624016) : (champagne ? Colour(0xffe6cfaa) : Colour(0xff403a35));
        const Colour bottom = active ? Colour(0xff211309) : (champagne ? Colour(0xffad8b61) : Colour(0xff171513));
        if (active) {
            g.setColour(light.withAlpha(0.25f));
            g.drawRoundedRectangle(box, 5, 3);
        }
        g.setGradientFill(juce::ColourGradient(top.brighter(over ? 0.16f : 0.0f), box.getTopLeft(),
                                               bottom.darker(down ? 0.2f : 0.0f), box.getBottomLeft(), false));
        g.fillRoundedRectangle(box.reduced(1), 4);
        g.setColour(active ? light : Colour(0xff836b53));
        g.drawRoundedRectangle(box.reduced(1), 4, active ? 1.5f : 0.75f);
    }
};

class Editor final : public juce::AudioProcessorEditor, private juce::Timer {
public:
    explicit Editor(Processor& processor)
        : AudioProcessorEditor(processor), p(processor),
          artwork(juce::ImageCache::getFromMemory(BinaryData::panels_png, BinaryData::panels_pngSize)) {
        for (size_t i = 0; i < knobs.size(); ++i) {
            auto& knob = knobs[i];
            knob.setComponentID(juce::String(static_cast<int>(i)));
            knob.setSliderStyle(juce::Slider::RotaryVerticalDrag);
            knob.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
            knob.setLookAndFeel(&hardware);
            knob.setPopupDisplayEnabled(true, true, this);
            addAndMakeVisible(knob);
            knob.onValueChange = [this] { repaint(); };
        }
        bindKnob(0, driveIndex);
        bindKnob(2, outputIndex);
        bindKnob(3, ceilingIndex);
        bindKnob(4, mixIndex);
        for (size_t i = 0; i < modes.size(); ++i) {
            auto& button = modes[i];
            button.setLookAndFeel(&hardware);
            button.setButtonText(modeNames[i]);
            button.onClick = [this, i] { p.selectMode(static_cast<int>(i)); syncMode(); };
            addAndMakeVisible(button);
        }
        skins.setName("Skin");
        for (size_t i = 0; i < skinNames.size(); ++i)
            skins.addItem(skinNames[i], static_cast<int>(i + 1));
        skins.onChange = [this] {
            p.skin.store(skins.getSelectedId() - 1);
            applySkin();
        };
        addAndMakeVisible(skins);
        presetsBox.setTextWhenNothingSelected("Presets");
        for (size_t i = 0; i < presets.size(); ++i)
            presetsBox.addItem(presets[i].name, static_cast<int>(i + 1));
        presetsBox.onChange = [this] {
            if (const int index = presetsBox.getSelectedId(); index > 0)
                p.loadPreset(static_cast<size_t>(index - 1));
            presetsBox.setSelectedId(0, juce::dontSendNotification);
            syncMode();
        };
        addAndMakeVisible(presetsBox);
        modeSelector.setName("Mode");
        modeSelector.setTitle("Mode");
        modeSelector.setComponentID("5");
        modeSelector.setSliderStyle(juce::Slider::RotaryVerticalDrag);
        modeSelector.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
        modeSelector.setRotaryParameters(2*pi-1.6f, 2*pi+1.6f, true);
        modeSelector.setLookAndFeel(&hardware);
        modeSelector.setPopupDisplayEnabled(true, true, this);
        addChildComponent(modeSelector);
        modeAttachment = std::make_unique<Attachment>(p.state, "mode", modeSelector);
        addAndMakeVisible(bypass);
        bypassAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(p.state, "bypass", bypass);
        addChildComponent(license);
        license.setVisible(RL_LICENSING != 0);
        license.onClick = [this] { p.license.showPanel(*this); };
        p.license.start();

        setResizable(true, true);
        setResizeLimits(610, 519, 1200, 1024);
        getConstrainer()->setFixedAspectRatio(680.0 / 579.0);
        setSize(816, 695);
        applySkin();
        startTimerHz(30);
    }
    ~Editor() override {
        stopTimer();
        p.license.closePanel();
        modeSelector.setLookAndFeel(nullptr);
        for (auto& knob : knobs)
            knob.setLookAndFeel(nullptr);
        for (auto& mode : modes)
            mode.setLookAndFeel(nullptr);
    }

    void resized() override {
        const auto& f = faces[skin];
        for (size_t i = 0; i < f.dials.size(); ++i) {
            const auto& d = f.dials[i];
            knobs[i].setBounds(d.radius == 0 ? scaled({312, 520, 25, 25}) :
                Rectangle<int>{d.x-d.radius, d.y-d.radius, 2*d.radius, 2*d.radius}.toFloat()
                    .transformedBy(faceTransform()).toNearestInt());
        }
        knobs[3].setBounds(scaled({147, 520, 25, 25}));
        knobs[4].setBounds(scaled({234, 520, 25, 25}));
        for (size_t i = 0; i < modes.size(); ++i)
            modes[i].setBounds(f.buttons[i].toFloat().transformedBy(faceTransform()).toNearestInt());
        modeSelector.setBounds(Rectangle<int>{1359, 421, 71, 71}.toFloat()
                                   .transformedBy(faceTransform()).toNearestInt());
        skins.setBounds(scaled({11, 519, 125, 26}));
        presetsBox.setBounds(scaled({464, 519, 113, 26}));
        bypass.setBounds(scaled({590, 520, 80, 25}));
        license.setBounds(scaled({397, 520, 64, 25}));
    }

    void paint(Graphics& g) override {
        g.fillAll(Colour(0xff151416));
        const auto f = faces[skin];
        {
            Graphics::ScopedSaveState scene(g);
            g.addTransform(faceTransform());
            g.reduceClipRegion(f.crop);
            g.setImageResamplingQuality(Graphics::highResamplingQuality);
            g.drawImageAt(artwork, 0, 0);
            drawBrand(g);
            if (skin == 1) {
                drawNeedle(g);
                g.setGradientFill(juce::ColourGradient(Colour(0xffcfb69a), 756, 551,
                                                       Colour(0xffdec6a8), 882, 585, false));
                g.fillRect(759, 552, 120, 26);
                lettering(g, "THICKNESS", {759,552,120,26}, 18, Colour(0xff282019));
            } else {
                drawBars(g);
            }
            if (skin == 2)
                drawModeDial(g);
        }
        g.addTransform(juce::AffineTransform::scale(getWidth() / 680.0f));
        g.setColour(Colour(0xff19181b));
        g.fillRect(0, 515, 680, 64);
        const auto warm = Colour(0xffeddbbd);
        lettering(g, "CEILING", {180, 518, 76, 15}, 10, warm, juce::Justification::centredLeft);
        lettering(g, knobs[3].getTextFromValue(knobs[3].getValue()), {180, 532, 84, 15}, 11, warm,
                  juce::Justification::centredLeft);
        lettering(g, "MIX", {266, 518, 47, 15}, 10, warm, juce::Justification::centredLeft);
        lettering(g, knobs[4].getTextFromValue(knobs[4].getValue()), {266, 532, 47, 15}, 11, warm,
                  juce::Justification::centredLeft);
        if (skin == 2) {
            lettering(g, "DRIVE", {343, 518, 49, 15}, 10, warm, juce::Justification::centredLeft);
            lettering(g, knobs[0].getTextFromValue(knobs[0].getValue()), {343, 532, 49, 15}, 11, warm,
                      juce::Justification::centredLeft);
        }
        rl::paintBadge(g, {450,555,218,21}, Colour(0xffedc58e),
                       BinaryData::rl_eprouvette_mask_png, BinaryData::rl_eprouvette_mask_pngSize);
    }

private:
    using Attachment = juce::AudioProcessorValueTreeState::SliderAttachment;
    juce::AffineTransform faceTransform() const {
        const auto crop = faces[skin].crop;
        return juce::AffineTransform::translation((680.0f - crop.getWidth()) * 0.5f - crop.getX(),
                                                  -static_cast<float>(crop.getY()))
                                    .scaled(getWidth() / 680.0f);
    }
    Rectangle<int> scaled(Rectangle<int> box) const {
        return box.toFloat().transformedBy(juce::AffineTransform::scale(getWidth() / 680.0f)).toNearestInt();
    }
    void bindKnob(size_t knobIndex, int parameterIndex) {
        const auto& info = parameters[parameterIndex];
        auto& knob = knobs[knobIndex];
        attachments[knobIndex].reset();
        knob.setName(info.name);
        knob.setTitle(info.name);
        attachments[knobIndex] = std::make_unique<Attachment>(p.state, info.id, knob);
        knob.setDoubleClickReturnValue(true, info.initial);
        knob.textFromValueFunction = [info](double value) { return juce::String(value, 1) + " " + info.unit; };
    }
    void applySkin() {
        skin = juce::jlimit(0, 2, p.skin.load());
        skins.setSelectedId(skin + 1, juce::dontSendNotification);
        hardware.champagne = skin == 1;
        for (size_t i = 0; i < faces[skin].dials.size(); ++i) {
            const auto& d = faces[skin].dials[i];
            hardware.caps[i] = d.radius == 0 ? juce::Image{} :
                artwork.getClippedImage({d.x-d.radius, d.y-d.radius, 2*d.radius, 2*d.radius});
        }
        hardware.caps[5] = artwork.getClippedImage({1359,421,71,71});
        modeSelector.setVisible(skin == 2);
        syncMode();
        resized();
        repaint();
    }
    void syncMode() {
        const int selected = p.selectedMode();
        if (boundMode != selected && !knobs[1].isMouseButtonDown()) {
            bindKnob(1, harmonicIndex + selected);
            boundMode = selected;
        }
        for (int i = 0; i < 3; ++i) {
            modes[i].setToggleState(i == selected, juce::dontSendNotification);
            const Colour text(i == selected ? 0xffffe4a8 : (skin == 1 ? 0xff241a11 : 0xffe8ddce));
            modes[i].setColour(juce::TextButton::textColourOnId, text);
            modes[i].setColour(juce::TextButton::textColourOffId, text);
        }
    }
    void drawBrand(Graphics& g) const {
        const std::array<Rectangle<int>, 3> plates {{{337,141,127,61},{950,142,123,59},{1616,141,130,62}}};
        const auto plate = plates[skin].toFloat();
        const Colour top(skin == 1 ? 0xffe8d2b4 : (skin == 2 ? 0xff2e1d18 : 0xff292727));
        const Colour bottom(skin == 1 ? 0xffcfb498 : 0xff201c1a);
        const Colour ink(skin == 1 ? 0xff21160f : 0xffefe3d5);
        g.setGradientFill(juce::ColourGradient(top, plate.getTopLeft(), bottom, plate.getBottomLeft(), false));
        g.fillRoundedRectangle(plate, 3);
        lettering(g, "M77", plates[skin].withHeight(39), 38, ink);
        lettering(g, "M A X I M I S E R", {plates[skin].getX(), plates[skin].getY()+37, plates[skin].getWidth(), 24}, 14, ink);
        if (skin == 0) {
            g.setColour(Colour(0xff252220));
            g.fillRoundedRectangle(516, 161, 98, 21, 3);
            lettering(g, "STUDIO 77", {516, 159, 98, 25}, 14, ink);
        }
    }
    void drawBars(Graphics& g) const {
        const bool stereo = skin == 2;
        const int x = stereo ? 1460 : 202, y = stereo ? 263 : 284, width = stereo ? 410 : 372;
        const auto window = stereo ? Rectangle<float>{1415,229,486,96} : Rectangle<float>{186,227,412,86};
        g.setGradientFill(juce::ColourGradient(Colour(0xff11130d), window.getCentreX(), window.getBottom(),
                                               Colour(0xff0a0907), window.getCentreX(), window.getY(), false));
        g.fillRoundedRectangle(window, 4);
        const int left = stereo ? 1421 : 182;
        if (stereo) {
            lettering(g, "L", {left, 260, 20, 23}, 14, Colour(0xffdfd4c2));
            lettering(g, "R", {left, 291, 20, 23}, 14, Colour(0xffdfd4c2));
        }
        g.setColour(Colour(0xff13130f));
        g.fillRect(x-9, stereo ? 231 : 234, width+34, 24);
        for (int tick : {-30, -24, -18, -12, -6, -3, 0, 3}) {
            const int pos = x + (tick + 30) * width / 33;
            lettering(g, (tick > 0 ? "+" : "") + juce::String(tick), {pos-17, stereo ? 232 : 234, 34, 19},
                      12, Colour(tick > 0 ? 0xffdf8b7b : 0xffe6dccc));
        }
        lettering(g, "dBTP", {x+width+11, stereo ? 231 : 233, 37, 20}, 10, Colour(0xffd5c6b3));
        constexpr int segments = 36;
        for (int channel = 0; channel < (stereo ? 2 : 1); ++channel) {
            const float peak = stereo ? display[channel] : std::max(display[0], display[1]);
            const float db = juce::Decibels::gainToDecibels(peak, -60.0f);
            for (int segment = 0; segment < segments; ++segment) {
                const float f = static_cast<float>(segment) / segments;
                const Colour colour = Colour::fromHSV(0.36f * (1-f), 1.0f, db >= -30.0f+33*f ? 0.95f : 0.17f, 1.0f);
                const float step = static_cast<float>(width)/segments;
                g.setColour(colour);
                g.fillRect(x+step*segment, static_cast<float>(y+channel*31), step-2, stereo ? 18.0f : 21.0f);
            }
        }
    }
    void drawNeedle(Graphics& g) const {
        const auto dark = Colour(0xff38210c);
        juce::Path bezel;
        bezel.addRoundedRectangle(816, 219, 366, 119, 13);
        Graphics::ScopedSaveState save(g);
        g.reduceClipRegion(bezel);
        g.setGradientFill(juce::ColourGradient(Colour(0xffffefae), 1000, 324, Colour(0xffbe6e20), 815, 224, true));
        g.fillPath(bezel);
        constexpr juce::Point<float> pivot(999, 396);
        constexpr float radius = 123;
        const auto point = [pivot](float a, float length) {
            return pivot + juce::Point<float>(std::sin(a), -std::cos(a)) * length;
        };
        juce::Path scale;
        scale.addCentredArc(pivot.x, pivot.y, radius, radius, 0, -1.02f, 1.02f, true);
        g.setColour(dark);
        g.strokePath(scale, juce::PathStrokeType(2.0f));
        for (int tick = 0; tick <= 20; ++tick) {
            const auto a = -1.02f + tick * (2.04f / 20);
            const auto top = point(a, radius + (tick % 5 == 0 ? 12 : 6));
            g.drawLine({point(a, radius), top}, tick % 5 == 0 ? 1.8f : 0.8f);
            if (tick % 5 == 0) {
                const auto label = point(a, radius+25);
                lettering(g, juce::String(tick-20), {static_cast<int>(label.x)-14, static_cast<int>(label.y)-8, 28, 16}, 13, dark);
            }
        }
        lettering(g, "GAIN REDUCTION", {886,225,230,25}, 14, dark);
        const float a = juce::jmap(juce::jlimit(0.0f, 20.0f, display[2]), 0.0f, 20.0f, 1.02f, -1.02f);
        g.setColour(dark);
        const juce::Point<float> axle(999, 340);
        g.drawLine({axle, point(a, radius+10)}, 3.2f);
        g.fillEllipse(993.0f, 335.0f, 12.0f, 9.0f);
        lettering(g, "dB", {981,308,36,23}, 15, dark);
    }
    void drawModeDial(Graphics& g) const {
        const int mode = p.selectedMode();
        const auto plate = Rectangle<float>{1440, 414, 103, 93};
        g.setColour(Colour(0xff241e1b));
        g.fillRoundedRectangle(plate, 2);
        for (int i = 0; i < 3; ++i) {
            const auto lamp = Colour(i == mode ? 0xffffbc45 : 0xff49413a);
            g.setColour(lamp.withAlpha(0.25f));
            g.fillEllipse(1444.0f, 419.0f+i*33, 17, 17);
            g.setColour(lamp);
            g.fillEllipse(1448.0f, 423.0f+i*33, 9, 9);
        }
    }
    void timerCallback() override {
        if (skin != p.skin.load())
            applySkin();
        syncMode();
        for (size_t i = 0; i < display.size(); ++i)
            display[i] += (p.levels[i].load() - display[i]) * 0.5f;
        repaint();
    }

    Processor& p;
    juce::Image artwork;
    HardwareLook hardware;
    std::array<juce::Slider, 5> knobs;
    std::array<std::unique_ptr<Attachment>, 5> attachments;
    std::array<juce::TextButton, 3> modes;
    juce::ComboBox skins, presetsBox;
    juce::Slider modeSelector;
    std::unique_ptr<Attachment> modeAttachment;
    juce::ToggleButton bypass {"Bypass"};
    juce::TextButton license {"License"};
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> bypassAttachment;
    std::array<float, 3> display {};
    int skin = 0, boundMode = -1;
};

juce::AudioProcessorEditor* Processor::createEditor() { return new Editor(*this); }
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new Processor; }
