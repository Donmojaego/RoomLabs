#include <juce_audio_utils/juce_audio_utils.h>
#include "BinaryData.h"
#include "Engine.h"
#include "RLLicense.h"
#include "../../common/brand/RoomLabsBadge.h"

namespace {
using namespace cassette;
using juce::Colour;
using juce::Graphics;
using juce::Rectangle;
constexpr auto tau = juce::MathConstants<float>::twoPi;
constexpr std::array names {"Wow", "Flutter", "Hiss", "Drive", "Crackle", "Dust", "Warp", "Wear",
                            "Tone", "Mix", "Output", "Speed"};
constexpr std::array ids {"wow", "flutter", "hiss", "drive", "crackle", "dust", "warp", "wear",
                          "tone", "mix", "output", "rpm"};
constexpr std::array presetNames {"Clean Deck", "Warm Chrome", "Worn Walkman", "Dusty Vinyl", "Slow Wow", "Lo-Fi Radio"};
constexpr std::array<std::array<float, count>, 6> presets {{
    Settings{}.value,
    {0.17f,0.12f,0.08f,0.39f,0.05f,0.04f,0.13f,0.14f,0.59f,0.84f,0.47f,0},
    {0.38f,0.29f,0.27f,0.48f,0.05f,0.04f,0.15f,0.30f,0.35f,0.91f,0.46f,0},
    {0.08f,0.06f,0.03f,0.16f,0.48f,0.39f,0.28f,0.42f,0.44f,0.89f,0.48f,0},
    {0.73f,0.08f,0.07f,0.24f,0.08f,0.04f,0.70f,0.16f,0.53f,0.72f,0.47f,0},
    {0.18f,0.21f,0.32f,0.58f,0.20f,0.30f,0.13f,0.51f,0.02f,0.92f,0.45f,0}
}};

juce::AudioProcessorValueTreeState::ParameterLayout makeLayout() {
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    for (int i = 0; i < count; ++i) {
        const juce::ParameterID id {ids[i], 1};
        if (i == rpm)
            layout.add(std::make_unique<juce::AudioParameterChoice>(id, names[i], juce::StringArray{"33 RPM", "45 RPM"}, 0));
        else if (i == output)
            layout.add(std::make_unique<juce::AudioParameterFloat>(id, names[i], juce::NormalisableRange<float>{-12, 12, 0.1f}, 0.0f));
        else
            layout.add(std::make_unique<juce::AudioParameterFloat>(id, names[i], juce::NormalisableRange<float>{0, 100, 0.1f},
                                                                  100 * Settings{}.value[i]));
    }
    layout.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{"mode", 1}, "Mode",
                                                            juce::StringArray{"Cassette", "Vinyl"}, 0));
    layout.add(std::make_unique<juce::AudioParameterBool>(juce::ParameterID{"bypass", 1}, "Bypass", false));
    return layout;
}

class Processor final : public juce::AudioProcessor {
public:
    Processor() : AudioProcessor(BusesProperties().withInput("Input", juce::AudioChannelSet::stereo(), true)
                                                   .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
                  state(*this, nullptr, "CassettePlayer", makeLayout()) {
        for (int i = 0; i < count; ++i)
            values[i] = state.getRawParameterValue(ids[i]);
    }

    const juce::String getName() const override { return "Cassette Player"; }
    double getTailLengthSeconds() const override { return 0.05; }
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
    void prepareToPlay(double rate, int) override { engine.prepare(rate); }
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

    float read(const char* id) const { return state.getRawParameterValue(id)->load(); }
    void set(const char* id, float normalised) {
        if (auto* parameter = state.getParameter(id)) {
            parameter->beginChangeGesture();
            parameter->setValueNotifyingHost(normalised);
            parameter->endChangeGesture();
        }
    }
    void loadPreset(int index) {
        for (int i = 0; i < count; ++i)
            set(ids[i], presets[static_cast<size_t>(index)][i]);
        set("mode", index == 3 ? 1.0f : 0.0f);
    }

    juce::AudioProcessorValueTreeState state;
    std::atomic<int> skin {0};
    std::array<std::atomic<float>, 2> levels {};
    rl::License license;

private:
    void render(juce::AudioBuffer<float>& buffer, bool hostBypass) {
        juce::ScopedNoDenormals noDenormals;
        Settings settings;
        for (int i = 0; i < count; ++i)
            settings.value[i] = values[i]->load() / 100.0f;
        settings.value[output] = (values[output]->load() + 12.0f) / 24.0f;
        settings.value[rpm] = values[rpm]->load();
        settings.vinyl = read("mode") > 0.5f;
        settings.bypass = hostBypass || read("bypass") > 0.5f || !license.allowed();
        const int channels = juce::jmin(buffer.getNumChannels(), 2);
        engine.process(buffer.getArrayOfWritePointers(), channels, buffer.getNumSamples(), settings);
        if (channels > 0 && buffer.getNumSamples() > 0) {
            for (int ch = 0; ch < 2; ++ch)
                levels[ch].store(buffer.getRMSLevel(juce::jmin(ch, channels - 1), 0, buffer.getNumSamples()));
        }
    }

    Engine engine;
    std::array<std::atomic<float>*, count> values {};
};

class KnobLook final : public juce::LookAndFeel_V4 {
public:
    Colour metal {0xffb39269}, lamp {0xffffcd79};
    void drawButtonBackground(Graphics& g, juce::Button& button, const Colour& colour,
                              bool hover, bool down) override {
        const auto shape = button.getLocalBounds().toFloat().reduced(1);
        const auto face = hover ? colour.brighter(0.14f) : colour;
        g.setColour(Colour(0xff17120e));
        g.fillRoundedRectangle(shape, 4);
        const auto insert = shape.reduced(2);
        g.setGradientFill(juce::ColourGradient(face.brighter(down ? 0.10f : 0.35f), insert.getX(), insert.getY(),
                                               face.darker(0.36f), insert.getX(), insert.getBottom(), false));
        g.fillRoundedRectangle(insert, 3);
        g.setColour(Colour(0xffddbe91).withAlpha(0.6f));
        g.drawRoundedRectangle(insert, 3, 0.8f);
    }
    void drawRotarySlider(Graphics& g, int x, int y, int width, int height, float position,
                          float start, float end, juce::Slider&) override {
        const auto area = Rectangle<float>(static_cast<float>(x), static_cast<float>(y),
                                           static_cast<float>(width), static_cast<float>(height));
        const auto centre = area.getCentre();
        const float radius = area.getWidth() * 0.47f;
        const float heightScale = area.getHeight() / area.getWidth();
        const auto oval = [&](float r) {
            return Rectangle<float>(2*r, 2*r*heightScale).withCentre(centre);
        };
        g.setColour(Colour(0xff100c09));
        g.fillEllipse(oval(radius));
        g.setColour(metal.brighter(0.5f));
        g.drawEllipse(oval(radius * 0.91f), radius * 0.035f);
        const auto face = oval(radius * 0.87f);
        juce::Graphics::ScopedSaveState save(g);
        juce::Path clip;
        clip.addEllipse(face);
        g.reduceClipRegion(clip);
        g.setColour(metal);
        g.fillEllipse(face);
        constexpr int rays = 128;
        for (int ray = 0; ray < rays; ++ray) {
            const float a = tau * static_cast<float>(ray) / rays;
            const auto edge = [&](float angle) {
                return centre + juce::Point<float>(std::cos(angle) * radius, std::sin(angle) * radius * heightScale);
            };
            juce::Path wedge;
            wedge.addTriangle(centre, edge(a), edge(a + tau / rays + 0.012f));
            const float light = std::cos(2*a - 0.75f) * 0.24f + std::cos(5*a) * 0.06f + (ray % 2) * 0.035f;
            g.setColour(light >= 0 ? metal.brighter(light * 2.8f) : metal.darker(-light * 3.8f));
            g.fillPath(wedge);
        }
        const float a = juce::jmap(position, start, end);
        const auto point = [&](float fraction) {
            return centre + juce::Point<float>(std::sin(a) * radius * fraction,
                                                -std::cos(a) * radius * fraction * heightScale);
        };
        g.setColour(lamp.withAlpha(0.28f));
        g.drawLine({point(0.50f), point(0.87f)}, radius * 0.15f);
        g.setColour(lamp);
        g.drawLine({point(0.51f), point(0.87f)}, radius * 0.055f);
    }
};

class Editor final : public juce::AudioProcessorEditor, private juce::Timer {
public:
    explicit Editor(Processor& processor)
        : AudioProcessorEditor(processor), p(processor),
          backgrounds {load(BinaryData::hifi_png, BinaryData::hifi_pngSize),
                       load(BinaryData::vinyl_png, BinaryData::vinyl_pngSize),
                       load(BinaryData::portable_png, BinaryData::portable_pngSize)},
          record(load(BinaryData::record_png, BinaryData::record_pngSize)),
          arm(load(BinaryData::tonearm_png, BinaryData::tonearm_pngSize)) {
        for (int i = 0; i < rpm; ++i) {
            auto& knob = knobs[i];
            knob.setSliderStyle(juce::Slider::RotaryVerticalDrag);
            knob.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
            knob.setName(names[i]);
            knob.setTitle(names[i]);
            knob.setLookAndFeel(&knobLook);
            knob.setPopupDisplayEnabled(true, true, this);
            addChildComponent(knob);
            attachments[i] = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(p.state, ids[i], knob);
            knob.setDoubleClickReturnValue(true, i == output ? 0.0 : Settings{}.value[i] * 100.0);
            knob.textFromValueFunction = [i](double value) { return juce::String(value, 1) + (i == output ? " dB" : " %"); };
        }
        addAndMakeVisible(skins);
        skins.addItem("Hi-Fi Tape Deck", 1);
        skins.addItem("DJ Record Player", 2);
        skins.addItem("Portable Cassette", 3);
        skins.onChange = [this] { p.skin.store(skins.getSelectedId() - 1); syncLayout(); };
        addAndMakeVisible(preset);
        for (size_t i = 0; i < presetNames.size(); ++i)
            preset.addItem(presetNames[i], static_cast<int>(i + 1));
        preset.setTextWhenNothingSelected("Presets");
        preset.onChange = [this] {
            if (const int index = preset.getSelectedId(); index > 0)
                p.loadPreset(index - 1);
            preset.setSelectedId(0, juce::dontSendNotification);
        };

        setupButton(tape, "Cassette", [this] { p.set("mode", 0); });
        setupButton(vinyl, "Vinyl", [this] { p.set("mode", 1); });
        setupButton(power, "Bypass", [this] { p.set("bypass", p.read("bypass") < 0.5f ? 1.0f : 0.0f); });
        setupButton(speed, "33 / 45 RPM", [this] { p.set("rpm", p.read("rpm") < 0.5f ? 1.0f : 0.0f); });
        setupButton(license, "License", [this] { p.license.showPanel(*this); });
        tape.setLookAndFeel(&knobLook);
        vinyl.setLookAndFeel(&knobLook);
        license.setVisible(RL_LICENSING != 0);
        p.license.start();

        setResizable(true, true);
        setResizeLimits(720, 472, 1440, 944);
        getConstrainer()->setFixedAspectRatio(980.0 / 642.0);
        setSize(980, 642);
        syncLayout();
        syncButtons();
        startTimerHz(30);
    }
    ~Editor() override {
        stopTimer();
        p.license.closePanel();
        tape.setLookAndFeel(nullptr);
        vinyl.setLookAndFeel(nullptr);
        for (auto& knob : knobs)
            knob.setLookAndFeel(nullptr);
    }

    void resized() override { syncLayout(); }
    void paint(Graphics& g) override {
        g.fillAll(Colour(0xff151518));
        const float scale = getWidth() / 1960.0f;
        g.addTransform(juce::AffineTransform::translation(0, -315).scaled(scale));
        g.setImageResamplingQuality(Graphics::highResamplingQuality);
        g.drawImageAt(backgrounds[skin], 0, 0);
        const auto ink = skin == 0 ? Colour(0xff251a11) : Colour(0xffffe8be);
        const int titleX = skin == 2 ? 395 : 263;
        const int titleY = skin == 2 ? 475 : (skin == 1 ? 394 : 437);
        text(g, "R O O M   L A B S   A U D I O   /   T O O N T O Y",
             {titleX, titleY, 800, 42}, 26, ink, juce::Justification::centredLeft);
        text(g, "CASSETTE PLAYER", {titleX, titleY + 45, 870, 70}, 60, ink, juce::Justification::centredLeft);

        if (skin == 0) {
            drawReel(g, 538, 803, 103, 76);
            drawReel(g, 925, 805, 103, 76);
            drawMeters(g);
        } else if (skin == 1) {
            drawVinyl(g);
        } else {
            drawReel(g, 598, 805, 104, 76);
            drawReel(g, 977, 805, 104, 76);
        }
        for (const auto& item : controls[skin]) {
            if (item.id == count)
                continue;
            const bool horizontal = skin == 0;
            const auto title = skin == 2 && item.id == wear ? "AGE"
                              : skin == 2 && item.id == wow ? "WOBBLE"
                              : skin == 2 && item.id == hiss ? "NOISE"
                              : juce::String(names[item.id]).toUpperCase();
            const auto box = horizontal ? Rectangle<int>{item.x - 86, 1283, 172, 44}
                                        : Rectangle<int>{item.x + (skin == 2 ? 127 : 101), item.y - 26, 220, 52};
            if (horizontal) {
                g.setColour(Colour(0xff231b14));
                g.fillRoundedRectangle(box.toFloat(), 9);
            }
            text(g, title, box, 34, Colour(0xffffe2ac),
                 horizontal ? juce::Justification::centred : juce::Justification::centredLeft);
        }
        g.setColour(Colour(0xff1a1b20));
        g.fillRect(0, 1450, 1960, 149);
        g.setColour(Colour(0xff484441));
        g.drawHorizontalLine(1450, 0, 1960);
        for (const auto& item : extra[skin]) {
            if (item.id != count)
                text(g, juce::String(names[item.id]).toUpperCase(), {item.x + 33, 1473, 86, 50}, 20,
                     Colour(0xfff4e3ca), juce::Justification::centredLeft);
        }
        rl::paintBadge(g, {1450,1551,466,39}, knobLook.lamp,
                       BinaryData::rl_eprouvette_mask_png, BinaryData::rl_eprouvette_mask_pngSize);
    }

private:
    struct Placement { Control id; int x, y, w, h; };
    static constexpr std::array<std::array<Placement,5>,3> controls {{
        {{{wow,307,1179,206,160},{flutter,644,1179,206,160},{hiss,982,1179,206,160},
          {drive,1325,1179,206,160},{mix,1664,1179,206,160}}},
        {{{crackle,1495,616,145,116},{dust,1495,771,145,116},{warp,1495,926,145,116},
          {wear,1495,1081,145,116},{mix,1495,1236,145,116}}},
        {{{wear,1467,680,183,148},{wow,1467,842,183,148},{hiss,1467,1005,183,148},
          {mix,1467,1169,183,148},{count,0,0,0,0}}}
    }};
    static constexpr std::array<std::array<Placement,7>,3> extra {{
        {{{crackle,678,1498,55,55},{dust,830,1498,55,55},{warp,982,1498,55,55},
          {wear,1134,1498,55,55},{tone,1286,1498,55,55},{output,1438,1498,55,55},{count,0,0,0,0}}},
        {{{wow,678,1498,55,55},{flutter,830,1498,55,55},{hiss,982,1498,55,55},
          {drive,1134,1498,55,55},{tone,1286,1498,55,55},{output,1438,1498,55,55},{count,0,0,0,0}}},
        {{{flutter,678,1498,55,55},{drive,830,1498,55,55},{crackle,982,1498,55,55},
          {dust,1134,1498,55,55},{warp,1286,1498,55,55},{tone,1438,1498,55,55},{output,1590,1498,55,55}}}
    }};
    using SliderAttachment = juce::AudioProcessorValueTreeState::SliderAttachment;
    static juce::Image load(const void* data, int size) { return juce::ImageCache::getFromMemory(data, size); }
    static void text(Graphics& g, const juce::String& value, Rectangle<int> box, float size,
                     Colour colour, juce::Justification align) {
        g.setColour(colour);
        g.setFont(juce::Font(juce::FontOptions(size, juce::Font::bold)));
        g.drawFittedText(value, box, align, 1);
    }
    void setupButton(juce::TextButton& button, const char* title, std::function<void()> action) {
        button.setButtonText(title);
        button.onClick = std::move(action);
        addAndMakeVisible(button);
    }
    void place(juce::Component& component, Rectangle<float> box) const {
        component.setBounds(box.translated(0, -315).transformedBy(juce::AffineTransform::scale(getWidth()/1960.0f))
                               .toNearestInt());
    }
    void syncLayout() {
        skin = juce::jlimit(0, 2, p.skin.load());
        skins.setSelectedId(skin + 1, juce::dontSendNotification);
        knobLook.metal = skin == 1 ? Colour(0xffb47650) : (skin == 2 ? Colour(0xff969b9e) : Colour(0xffb8a693));
        knobLook.lamp = skin == 2 ? Colour(0xff78e6ff) : Colour(0xffffd18b);
        for (auto& knob : knobs)
            knob.setVisible(false);
        for (const auto* row : {&controls[skin][0], &extra[skin][0]}) {
            const size_t size = row == controls[skin].data() ? controls[skin].size() : extra[skin].size();
            for (size_t i = 0; i < size; ++i) {
                const auto& item = row[i];
                if (item.id == count)
                    continue;
                auto& knob = knobs[item.id];
                place(knob, {item.x - item.w/2.0f, item.y - item.h/2.0f,
                             static_cast<float>(item.w), static_cast<float>(item.h)});
                knob.setVisible(true);
            }
        }
        const float y = skin == 1 ? 435.0f : 476.0f;
        const float x = skin == 0 ? 1215.0f : 1210.0f;
        place(tape, {x, y, skin == 0 ? 190.0f : 254.0f, 66});
        place(vinyl, {skin == 0 ? 1540.0f : 1600.0f, y, 212, 66});
        place(skins, {22, 1472, 265, 55});
        place(preset, {301, 1472, 217, 55});
        place(license, {532, 1472, 104, 55});
        speed.setVisible(skin == 1);
        place(speed, {107, 1200, 151, 53});
        place(power, skin == 1 ? Rectangle<float>{104, 630, 161, 52} : Rectangle<float>{1740, 1472, 186, 55});
        repaint();
    }

    void drawReel(Graphics& g, float x, float y, int rx, int ry) const {
        const auto crop = backgrounds[skin].getClippedImage({static_cast<int>(x)-rx, static_cast<int>(y)-ry, 2*rx, 2*ry});
        juce::Path boundary;
        boundary.addEllipse(x-rx, y-ry, static_cast<float>(2*rx), static_cast<float>(2*ry));
        Graphics::ScopedSaveState save(g);
        g.reduceClipRegion(boundary);
        g.drawImageTransformed(crop, juce::AffineTransform::translation(-rx, -ry)
              .scaled(1.0f, static_cast<float>(rx)/ry).rotated(reelAngle)
              .scaled(1.0f, static_cast<float>(ry)/rx).translated(x, y));
    }
    void drawMeters(Graphics& g) const {
        const auto scale = backgrounds[0].getClippedImage({1328, 632, 457, 157});
        g.drawImageAt(scale, 1328, 821);
        for (int channel = 0; channel < 2; ++channel) {
            const float y = channel == 0 ? 782.0f : 971.0f;
            const float db = juce::Decibels::gainToDecibels(meters[channel], -24.0f);
            const float angle = juce::jmap(juce::jlimit(-24.0f, 3.0f, db), -24.0f, 3.0f, -1.02f, 1.02f);
            const juce::Point<float> centre(1558.0f, y);
            const auto tip = centre + juce::Point<float>(188.0f*std::sin(angle), -104.0f*std::cos(angle));
            g.setColour(Colour(0xff4b220b));
            g.drawLine({centre, tip}, 4);
            text(g, channel == 0 ? "L" : "R", {1510, static_cast<int>(y) - 46, 96, 28}, 22,
                 Colour(0xff45220e), juce::Justification::centred);
        }
    }
    void drawVinyl(Graphics& g) const {
        const float rx = 450.0f, ry = 374.0f;
        const auto rotation = juce::AffineTransform::translation(-rx,-ry)
            .scaled(1.0f,rx/ry).rotated(recordAngle).scaled(1.0f,ry/rx).translated(674,900);
        {
            Graphics::ScopedSaveState save(g);
            g.addTransform(rotation);
            g.drawImageAt(record, 0, 0);
            text(g, "ROOM LABS AUDIO", {315, 281, 270, 42}, 26, Colour(0xff352519), juce::Justification::centred);
            text(g, "VINYL", {365, 429, 170, 45}, 32, Colour(0xff352519), juce::Justification::centred);
        }
        g.setColour(Colour(0xff191614));
        g.fillEllipse(1113, 557, 191, 157);
        g.setColour(Colour(0xff7c6d59));
        g.drawEllipse(1113, 557, 191, 157, 3.0f);
        g.drawImageTransformed(arm, juce::AffineTransform::scale(2.42f, 2.04f)
            .translated(855, 512).rotated(armAngle, 1207, 632));
        const auto steel = Colour(0xffc7aa85);
        g.setGradientFill(juce::ColourGradient(steel.brighter(0.6f), 1472, 443, steel.darker(1.0f), 1515, 503, false));
        g.fillEllipse(1461, 438, 83, 67);
        const bool vinylActive = p.read("mode") > 0.5f;
        const juce::Point<float> switchEnd(vinylActive ? 1528.0f : 1481.0f, 439.0f);
        g.setColour(steel.darker(0.70f));
        g.drawLine({{1502, 472}, switchEnd}, 24);
        g.setColour(steel.brighter(0.85f));
        g.fillEllipse(switchEnd.x - 12, switchEnd.y - 12, 24, 24);
        const auto lamp = Colour(p.read("bypass") < 0.5f ? 0xffffbc63 : 0xff5d4c38);
        g.setGradientFill(juce::ColourGradient(lamp, 181, 585, lamp.withAlpha(0.0f), 218, 585, true));
        g.fillEllipse(144, 548, 74, 74);
        g.setColour(lamp);
        g.fillEllipse(166, 570, 30, 30);
        g.setColour(Colour(0xff705743));
        g.drawVerticalLine(1380, 557, 1310);
        for (const auto& item : controls[1]) {
            for (int tick = 0; tick <= 10; ++tick) {
                const float a = -2.35f + tick * 0.47f;
                const float x = std::sin(a), y = -std::cos(a) * 0.8f;
                g.setColour(Colour(0xffdfbb85).withAlpha(tick % 5 == 0 ? 0.90f : 0.60f));
                g.drawLine(item.x+78*x, item.y+78*y, item.x+88*x, item.y+88*y, 3);
            }
        }
    }
    void syncButtons() {
        const bool vinylMode = p.read("mode") > 0.5f;
        const auto inactive = Colour(0xff242019);
        const auto active = Colour(0xffd99d4e);
        tape.setColour(juce::TextButton::buttonColourId, vinylMode ? inactive : active);
        vinyl.setColour(juce::TextButton::buttonColourId, vinylMode ? active : inactive);
        tape.setColour(juce::TextButton::textColourOffId, Colour(vinylMode ? 0xffffe8be : 0xff251a11));
        vinyl.setColour(juce::TextButton::textColourOffId, Colour(vinylMode ? 0xff251a11 : 0xffffe8be));
        power.setToggleState(p.read("bypass") > 0.5f, juce::dontSendNotification);
        const bool fast = p.read("rpm") > 0.5f;
        if (speed.getButtonText() != (fast ? "45 RPM" : "33 RPM"))
            speed.setButtonText(fast ? "45 RPM" : "33 RPM");
    }
    void timerCallback() override {
        if (skin != p.skin.load())
            syncLayout();
        syncButtons();
        const bool vinylMode = p.read("mode") > 0.5f;
        const bool enabled = p.read("bypass") < 0.5f;
        const bool fast = p.read("rpm") > 0.5f;
        for (int i = 0; i < 2; ++i)
            meters[i] += (p.levels[i].load() - meters[i]) * (p.levels[i].load() > meters[i] ? 0.48f : 0.14f);
        if (enabled && vinylMode)
            recordAngle = std::fmod(recordAngle + tau * (fast ? 45.0f : 33.3333f) / 1800.0f, tau);
        if (enabled && !vinylMode)
            reelAngle = std::fmod(reelAngle + 0.17f, tau);
        armAngle += (((enabled && vinylMode) ? 0.0f : -0.22f) - armAngle) * 0.15f;
        repaint();
    }

    Processor& p;
    std::array<juce::Image, 3> backgrounds;
    juce::Image record, arm;
    KnobLook knobLook;
    std::array<juce::Slider, rpm> knobs;
    std::array<std::unique_ptr<SliderAttachment>, rpm> attachments;
    juce::ComboBox skins, preset;
    juce::TextButton tape, vinyl, power, speed, license;
    std::array<float, 2> meters {};
    int skin = 0;
    float reelAngle = 0, recordAngle = 0, armAngle = -0.22f;
};

juce::AudioProcessorEditor* Processor::createEditor() { return new Editor(*this); }
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new Processor; }
