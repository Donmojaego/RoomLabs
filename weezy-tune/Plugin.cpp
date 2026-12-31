#include <juce_audio_utils/juce_audio_utils.h>
#include "BinaryData.h"
#include "Engine.h"
#include "../common/brand/RoomLabsBadge.h"

namespace {
using namespace juce;
using State = AudioProcessorValueTreeState;
constexpr std::array notes{"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
constexpr std::array skins{"NOIR", "VERRE"};
constexpr std::array effects{"FLANGER", "REVERB", "EQ / PHONE", "DRIVE", "STUTTER", "SLIDE", "GLITCH", "VOICE FOLLOW"};
constexpr std::array modeNames{"CORRECT", "TUNE", "HARD"};
constexpr std::array presetNames{"Default", "Clean Lead", "Mixtape Snap", "Robot R&B", "Ad-lib Phone", "Emerald Harmony"};
constexpr const char* labels[8][3]{
    {"RATE", "DEPTH", "MIX"},
    {"PREDELAY", "DECAY", "MIX"},
    {"LOW CUT", "HIGH CUT", "MIX"},
    {"DRIVE", "TONE", "MIX"},
    {"TIME", "DIVISION", "MIX"},
    {"INTERVAL", "TIME", "AMOUNT"},
    {"PROBABILITY", "RATE", "MIX"},
    {"LEVEL", "DUCK", "MIX"}
};

State::ParameterLayout layout() {
    State::ParameterLayout result;
    result.add(std::make_unique<AudioParameterChoice>(ParameterID{"root", 1}, "Root", StringArray(notes.data(), int(notes.size())), 0));
    result.add(std::make_unique<AudioParameterChoice>(ParameterID{"scale", 1}, "Scale", StringArray{"Chromatic", "Major", "Minor", "Custom"}, 2));
    result.add(std::make_unique<AudioParameterFloat>(ParameterID{"retune", 1}, "Retune Speed", NormalisableRange<float>(0.f, 220.f, 1.f, .55f), 28.f, AudioParameterFloatAttributes{}.withLabel("ms")));
    result.add(std::make_unique<AudioParameterFloat>(ParameterID{"human", 1}, "Humanize", 0.f, 1.f, .25f));
    result.add(std::make_unique<AudioParameterFloat>(ParameterID{"amount", 1}, "Correction", 0.f, 1.f, 1.f));
    result.add(std::make_unique<AudioParameterFloat>(ParameterID{"mix", 1}, "Mix", 0.f, 1.f, 1.f));
    result.add(std::make_unique<AudioParameterBool>(ParameterID{"bypass", 1}, "Bypass", false));
    for (int i = 0; i < 12; ++i)
        result.add(std::make_unique<AudioParameterBool>(ParameterID{"degree" + String(i), 1}, "Scale degree " + String(i), true));
    result.add(std::make_unique<AudioParameterChoice>(ParameterID{"mode", 1}, "Mode", StringArray{"Correct", "Tune", "Hard"}, 0));
    result.add(std::make_unique<AudioParameterFloat>(ParameterID{"master", 1}, "Master", NormalisableRange<float>(-24.f, 6.f, .1f), -.5f));
    for (int i = 0; i < 8; ++i) {
        result.add(std::make_unique<AudioParameterBool>(ParameterID{"fx" + String(i), 1}, effects[i], false));
        for (int k = 0; k < 3; ++k)
            result.add(std::make_unique<AudioParameterFloat>(
                ParameterID{"fx" + String(i) + "_" + String(k), 1}, String(effects[i]) + " " + labels[i][k], 0.f, 1.f, k == 2 ? .5f : .5f));
    }
    return result;
}

class Processor final : public AudioProcessor {
public:
    Processor() : AudioProcessor(BusesProperties().withInput("Input", AudioChannelSet::stereo(), true)
                                     .withOutput("Output", AudioChannelSet::stereo(), true)),
                  state(*this, nullptr, "WeezyTune", layout()) {
        for (int i = 0; i < 12; ++i)
            degrees[i] = state.getRawParameterValue("degree" + String(i));
        for (int i = 0; i < 8; ++i) {
            enabled[i] = state.getRawParameterValue("fx" + String(i));
            for (int k = 0; k < 3; ++k)
                fxValues[i][k] = state.getRawParameterValue("fx" + String(i) + "_" + String(k));
        }
    }
    const String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    bool hasEditor() const override { return true; }
    double getTailLengthSeconds() const override { return .05; }
    int getNumPrograms() override { return 6; }
    int getCurrentProgram() override { return preset.load(); }
    void setCurrentProgram(int i) override { setPreset(i); }
    const String getProgramName(int i) override { return presetNames[size_t(jlimit(0, 5, i))]; }
    void changeProgramName(int, const String&) override {}
    bool isBusesLayoutSupported(const BusesLayout& bus) const override {
        const auto out = bus.getMainOutputChannelSet();
        return out == bus.getMainInputChannelSet() && (out == AudioChannelSet::mono() || out == AudioChannelSet::stereo());
    }
    AudioProcessorParameter* getBypassParameter() const override { return state.getParameter("bypass"); }
    void prepareToPlay(double rate, int) override { sampleRate = rate; engine.prepare(rate); setLatencySamples(engine.latency()); }
    void reset() override { engine.reset(); }
    void releaseResources() override {}
    void processBlock(AudioBuffer<float>& audio, MidiBuffer&) override { process(audio, false); }
    void processBlockBypassed(AudioBuffer<float>& audio, MidiBuffer&) override { process(audio, true); }
    tune::Settings read() const {
        tune::Settings s;
        s.root = int(root->load());
        s.scale = int(scale->load());
        s.bypass = bypass->load() > .5f;
        s.retuneMs = retune->load();
        s.human = human->load();
        s.amount = amount->load();
        s.mix = mix->load();
        s.custom = 0;
        for (int i = 0; i < 12; ++i)
            if (degrees[i]->load() > .5f)
                s.custom |= 1u << i;
        return s;
    }
    void toggleDegree(int key) {
        const auto settings = read();
        if (settings.scale != 3)
            return;
        auto& param = *state.getParameter("degree" + String(tune::pitchClass(key - settings.root)));
        param.beginChangeGesture();
        param.setValueNotifyingHost(param.getValue() > .5f ? 0.f : 1.f);
        param.endChangeGesture();
    }
    void setPreset(int requested) {
        const int i = jlimit(0, 5, requested);
        preset.store(i);
        const auto set = [this](const String& id, float value) {
            auto& param = *state.getParameter(id);
            param.beginChangeGesture();
            param.setValueNotifyingHost(param.convertTo0to1(value));
            param.endChangeGesture();
        };
        if (i == 0) {
            set("mode", 0.f);
            set("retune", 28.f);
            set("human", .25f);
            for (int j = 0; j < 8; ++j) set("fx" + String(j), 0.f);
            return;
        }
        set("mode", float(i == 2 || i == 3 ? 2 : i == 4 ? 1 : 0));
        set("retune", i == 2 ? 4.f : i == 3 ? 8.f : i == 4 ? 65.f : 28.f);
        set("human", i == 4 ? .64f : .25f);
        for (int j = 0; j < 8; ++j)
            set("fx" + String(j), (j == 1 && i == 4) || (j == 2 && i == 4) || (j == 5 && i == 2) || (j == 7 && i == 5) ? 1.f : 0.f);
    }
    void getStateInformation(MemoryBlock& out) override {
        auto snapshot = state.copyState();
        snapshot.setProperty("preset", preset.load(), nullptr);
        snapshot.setProperty("skin", skin.load(), nullptr);
        snapshot.setProperty("width", width.load(), nullptr);
        snapshot.setProperty("drawer", drawer.load(), nullptr);
        if (auto xml = snapshot.createXml())
            copyXmlToBinary(*xml, out);
    }
    void setStateInformation(const void* data, int bytes) override {
        if (auto xml = getXmlFromBinary(data, bytes); xml && xml->hasTagName(state.state.getType())) {
            auto snapshot = ValueTree::fromXml(*xml);
            preset.store(jlimit(0, 5, int(snapshot.getProperty("preset", 0))));
            skin.store(jlimit(0, 1, int(snapshot.getProperty("skin", 0))));
            width.store(jlimit(0, 1200, int(snapshot.getProperty("width", 0))));
            drawer.store(jlimit(-1, 7, int(snapshot.getProperty("drawer", -1))));
            if (snapshot.getNumChildren() > 0) {
                state.replaceState(snapshot);
                for (const auto& item : snapshot) {
                    if (auto* parameter = state.getParameter(item.getProperty("id").toString())) {
                        const auto value = parameter->convertTo0to1(float(item.getProperty("value")));
                        if (parameter->getValue() != value)
                            parameter->setValueNotifyingHost(value);
                    }
                }
            }
        }
    }
    AudioProcessorEditor* createEditor() override;
    State state;
    std::atomic<int> note{-1}, skin{0}, width{0}, preset{0}, drawer{-1};
    std::atomic<float> cents{0.f}, level{0.f};
private:
    void process(AudioBuffer<float>& audio, bool hostBypassed) {
        ScopedNoDenormals noDenormals;
        if (audio.getNumChannels() == 0 || engine.latency() == 0)
            return;
        weezy::Settings s;
        s.pitch = read();
        s.pitch.bypass = s.pitch.bypass || hostBypassed;
        s.mode = int(mode->load());
        s.master = master->load();
        for (size_t fx = 0; fx < enabled.size(); ++fx) {
            s.enabled[fx] = enabled[fx]->load() > .5f && !s.pitch.bypass;
            for (size_t k = 0; k < 3; ++k)
                s.controls[fx][k] = fxValues[fx][k]->load();
        }
        if (s.pitch.bypass) {
            s.master = 0;
            s.mode = 0;
        }
        double bpm = 120;
        if (auto* ph = getPlayHead())
            if (const auto head = ph->getPosition()) {
                bpm = std::clamp(head->getBpm().orFallback(120.), 35., 300.);
                if (head->getIsPlaying())
                    beat = head->getPpqPosition().orFallback(beat);
            }
        const double increment = bpm / (60.0 * sampleRate);
        engine.configure(s);
        auto* left = audio.getWritePointer(0);
        auto* right = audio.getNumChannels() > 1 ? audio.getWritePointer(1) : nullptr;
        float peak = 0.f;
        for (int i = 0; i < audio.getNumSamples(); ++i) {
            const auto v = engine.tick(left[i], right ? right[i] : left[i], beat);
            beat += increment;
            left[i] = v[0];
            if (right)
                right[i] = v[1];
            peak = std::max({peak, std::abs(v[0]), std::abs(v[1])});
        }
        note.store(engine.note(), std::memory_order_relaxed);
        cents.store(engine.cents(), std::memory_order_relaxed);
        level.store(peak, std::memory_order_relaxed);
    }
    std::atomic<float>* root = state.getRawParameterValue("root");
    std::atomic<float>* scale = state.getRawParameterValue("scale");
    std::atomic<float>* retune = state.getRawParameterValue("retune");
    std::atomic<float>* human = state.getRawParameterValue("human");
    std::atomic<float>* amount = state.getRawParameterValue("amount");
    std::atomic<float>* mix = state.getRawParameterValue("mix");
    std::atomic<float>* bypass = state.getRawParameterValue("bypass");
    std::array<std::atomic<float>*, 12> degrees{};
    weezy::Engine engine;
    std::atomic<float>* mode = state.getRawParameterValue("mode");
    std::atomic<float>* master = state.getRawParameterValue("master");
    std::array<std::atomic<float>*, 8> enabled{};
    std::array<std::array<std::atomic<float>*, 3>, 8> fxValues{};
    double sampleRate = 48000, beat = 0;
};

Image bitmap(const String& requested) {
    for (int i = 0; i < BinaryData::namedResourceListSize; ++i)
        if (requested == BinaryData::originalFilenames[i]) {
            int size = 0;
            const auto bytes = BinaryData::getNamedResource(BinaryData::namedResourceList[i], size);
            return ImageCache::getFromMemory(bytes, size);
        }
    return {};
}

class PanelLook final : public LookAndFeel_V4 {
public:
    Image cap, needle, socle, button, seg, gear, toggleOn, toggleOff;
    Colour light{0xffb67dff}, accent2{0xff4de8ff};

    Font getComboBoxFont(ComboBox& b) override {
        return Font(FontOptions(jlimit(10.f, 15.f, b.getHeight() * .48f), Font::bold));
    }
    void drawComboBox(Graphics& g, int w, int h, bool down, int, int, int, int, ComboBox& b) override {
        const auto r = Rectangle<float>(0.f, 0.f, float(w), float(h));
        g.setImageResamplingQuality(Graphics::highResamplingQuality);
        g.setOpacity(1.f);
        g.drawImage(button, r, RectanglePlacement::stretchToFit);
        if (b.isMouseOverOrDragging() || down) {
            g.setColour(light.withAlpha(.55f));
            g.drawRoundedRectangle(r.reduced(1.f), 5.f, 1.2f);
        }
        Path arrow;
        const float ax = float(w) - jmax(10.f, float(h) * .45f), ay = float(h) * .5f;
        arrow.addTriangle(ax - 3.5f, ay - 2.f, ax + 3.5f, ay - 2.f, ax, ay + 2.5f);
        g.setColour(Colours::white.withAlpha(.88f));
        g.fillPath(arrow);
    }
    void positionComboBoxText(ComboBox& b, Label& label) override {
        label.setBounds(8, 1, b.getWidth() - jmax(18, b.getHeight()), b.getHeight() - 2);
        label.setFont(getComboBoxFont(b));
        label.setJustificationType(Justification::centredLeft);
    }
    void drawButtonBackground(Graphics& g, Button& b, const Colour&, bool over, bool down) override {
        const auto bounds = b.getLocalBounds().toFloat();
        const bool isSeg = b.getProperties().getWithDefault("seg", false);
        const bool isGear = b.getProperties().getWithDefault("gear", false);
        const bool isDrawerTab = b.getProperties().getWithDefault("drawerTab", false);
        const bool isSkinBtn = b.getProperties().getWithDefault("skinBtn", false);
        g.setImageResamplingQuality(Graphics::highResamplingQuality);
        if (isGear) {
            g.drawImage(gear, bounds.reduced(1.f), RectanglePlacement::centred);
            return;
        }
        const auto& spr = isSeg ? seg : button;
        g.setOpacity(1.f);
        g.drawImage(spr, bounds, RectanglePlacement::stretchToFit);
        const bool on = b.getToggleState();
        if (on || over || down || isSkinBtn) {
            g.setColour(light.withAlpha(on ? .26f : over ? .12f : 0.f));
            g.fillRoundedRectangle(bounds.reduced(1.5f), 5.f);
            g.setColour(light.withAlpha(on ? .95f : isSkinBtn ? .68f : .48f));
            g.drawRoundedRectangle(bounds.reduced(1.2f), 5.f, on ? 1.7f : 1.1f);
        }
        if (isDrawerTab && on) {
            g.setColour(light);
            g.fillRoundedRectangle(bounds.getX() + 4.f, bounds.getBottom() - 3.f, bounds.getWidth() - 8.f, 2.5f, 1.2f);
        }
    }
    void drawButtonText(Graphics& g, TextButton& b, bool, bool) override {
        if (b.getProperties().getWithDefault("gear", false))
            return;
        const bool on = b.getToggleState();
        g.setColour(on ? Colours::white : Colours::white.withAlpha(.82f));
        g.setFont(Font(FontOptions(jlimit(9.5f, 14.f, b.getHeight() * .44f), Font::bold)));
        g.drawFittedText(b.getButtonText(), b.getLocalBounds().reduced(3, 0), Justification::centred, 1);
    }
    void drawToggleButton(Graphics& g, ToggleButton& b, bool hover, bool) override {
        const auto bounds = b.getLocalBounds().toFloat();
        const bool on = b.getToggleState();
        g.setImageResamplingQuality(Graphics::highResamplingQuality);
        const auto swW = jmin(bounds.getWidth() * .38f, bounds.getHeight() * 1.9f);
        const auto swRect = Rectangle<float>(bounds.getX(), bounds.getCentreY() - swW * .26f, swW, swW * .52f);
        g.drawImage(on ? toggleOn : toggleOff, swRect, RectanglePlacement::centred);
        g.setColour((on ? light : Colours::white.withAlpha(hover ? .9f : .72f)));
        g.setFont(Font(FontOptions(jlimit(9.5f, 13.f, bounds.getHeight() * .48f), Font::bold)));
        g.drawFittedText(b.getButtonText(), bounds.withTrimmedLeft(swW + 5.f).toNearestInt(), Justification::centredLeft, 1);
    }
    void drawRotarySlider(Graphics& g, int x, int y, int w, int h, float value, float lo, float hi, Slider&) override {
        const auto center = Point<float>(x + w * .5f, y + h * .5f);
        const float outerR = std::min(w, h) * .48f;
        const float capR = outerR * .74f;
        g.setImageResamplingQuality(Graphics::highResamplingQuality);
        g.setOpacity(.95f);
        g.drawImage(socle, Rectangle<float>(outerR * 2.15f, outerR * 2.15f).withCentre(center), RectanglePlacement::centred);

        const float arcR = outerR * .85f;
        for (int i = 0; i <= 24; ++i) {
            const float p = float(i) / 24.f;
            const float a = jmap(p, lo, hi);
            const Point<float> dir(std::sin(a), -std::cos(a));
            g.setColour(Colours::white.withAlpha(i % 6 == 0 ? .55f : .22f));
            g.drawLine(Line<float>{center + dir * (arcR * 1.07f), center + dir * (arcR * (i % 6 == 0 ? 1.19f : 1.13f))}, i % 6 == 0 ? 1.4f : 1.f);
        }

        const float angle = jmap(value, lo, hi);
        if (value > 0.004f) {
            Path arc;
            arc.addCentredArc(center.x, center.y, arcR, arcR, 0.f, lo, angle, true);
            g.setColour(light.withAlpha(.28f));
            g.strokePath(arc, PathStrokeType(jmax(5.f, outerR * .11f), PathStrokeType::curved, PathStrokeType::rounded));
            g.setColour(light);
            g.strokePath(arc, PathStrokeType(jmax(2.4f, outerR * .05f), PathStrokeType::curved, PathStrokeType::rounded));
        }

        const auto capBox = Rectangle<float>(capR * 2.f, capR * 2.f).withCentre(center);
        g.setOpacity(1.f);
        g.drawImage(cap, capBox, RectanglePlacement::centred);
        {
            Graphics::ScopedSaveState save(g);
            g.addTransform(AffineTransform::rotation(angle - MathConstants<float>::twoPi, center.x, center.y));
            g.drawImage(needle, capBox, RectanglePlacement::centred);
            g.setColour(Colours::white);
            g.fillRoundedRectangle(center.x - capR * .045f, center.y - capR * .86f, capR * .09f, capR * .34f, 1.f);
        }
    }
};

// FX tab widget cleanly separating circular power toggle vs drawer selection arrow/label
struct FxTabButton final : public Component {
    int idx = 0;
    bool open = false, powered = false, hover = false;
    Colour light{0xffb67dff};
    Image bg;
    std::function<void()> onPower, onOpen;
    void mouseMove(const MouseEvent&) override { if (!hover) { hover = true; repaint(); } }
    void mouseExit(const MouseEvent&) override { hover = false; repaint(); }
    void mouseDown(const MouseEvent& e) override {
        if (e.position.x < getWidth() * .24f) {
            if (onPower) onPower();
        } else {
            if (onOpen) onOpen();
        }
    }
    void paint(Graphics& g) override {
        const auto r = getLocalBounds().toFloat().reduced(1.f);
        g.setImageResamplingQuality(Graphics::highResamplingQuality);
        g.setOpacity(1.f);
        if (bg.isValid())
            g.drawImage(bg, r, RectanglePlacement::stretchToFit);
        else {
            g.setColour(Colour(0xff141923));
            g.fillRoundedRectangle(r, 5.f);
        }
        g.setColour(light.withAlpha(open ? .24f : powered ? .12f : hover ? .08f : 0.f));
        g.fillRoundedRectangle(r, 5.f);
        g.setColour(open ? light : powered ? light.withAlpha(.75f) : Colours::white.withAlpha(hover ? .45f : .22f));
        g.drawRoundedRectangle(r, 5.f, open ? 1.8f : 1.1f);

        // Left circular power button ring
        const float ledR = jmin(7.5f, r.getHeight() * .21f);
        const Point<float> lc(r.getX() + r.getWidth() * .13f, r.getCentreY());
        if (powered) {
            g.setColour(light.withAlpha(.35f));
            g.fillEllipse(Rectangle<float>(ledR * 2.8f, ledR * 2.8f).withCentre(lc));
            g.setColour(light);
            g.fillEllipse(Rectangle<float>(ledR * 1.4f, ledR * 1.4f).withCentre(lc));
        }
        g.setColour(powered ? Colours::white : Colours::white.withAlpha(.58f));
        g.drawEllipse(Rectangle<float>(ledR * 2.f, ledR * 2.f).withCentre(lc), 1.4f);

        // Title & right chevron
        const auto lblRect = r.withTrimmedLeft(r.getWidth() * .20f).withTrimmedRight(r.getWidth() * .13f);
        g.setColour(open || powered ? Colours::white : Colours::white.withAlpha(.84f));
        g.setFont(Font(FontOptions(jlimit(8.5f, 12.f, r.getHeight() * .34f), Font::bold)));
        g.drawFittedText(effects[size_t(idx)], lblRect.toNearestInt(), Justification::centred, 1);

        Path chev;
        const float cx = r.getRight() - r.getWidth() * .08f, cy = r.getCentreY();
        if (open)
            chev.addTriangle(cx - 3.5f, cy + 2.f, cx + 3.5f, cy + 2.f, cx, cy - 2.5f);
        else
            chev.addTriangle(cx - 3.5f, cy - 2.f, cx + 3.5f, cy - 2.f, cx, cy + 2.5f);
        g.setColour((open ? light : Colours::white).withAlpha(.78f));
        g.fillPath(chev);
    }
};

class Editor final : public AudioProcessorEditor, private Timer {
public:
    explicit Editor(Processor& processor) : AudioProcessorEditor(processor), p(processor) {
        for (int i = 0; i < 2; ++i) {
            backgrounds[i] = bitmap("panel" + String(i) + ".png");
            rackBgs[i] = bitmap("rack" + String(i) + ".png");
            caps[i] = bitmap("cap" + String(i) + ".png");
            needles[i] = bitmap("needle" + String(i) + ".png");
            socles[i] = bitmap("socle" + String(i) + ".png");
            buttons[i] = bitmap("button" + String(i) + ".png");
            segs[i] = bitmap("seg" + String(i) + ".png");
            gears[i] = bitmap("gear" + String(i) + ".png");
            toggleOns[i] = bitmap("toggle_on" + String(i) + ".png");
            toggleOffs[i] = bitmap("toggle_off" + String(i) + ".png");
            lockTips[i] = bitmap("lock_tip" + String(i) + ".png");
            spheres[i] = bitmap("sphere" + String(i) + ".png");
        }
        skinBtn.setButtonText("SKIN");
        skinBtn.getProperties().set("skinBtn", true);
        skinBtn.setLookAndFeel(&look);
        skinBtn.setMouseCursor(MouseCursor::PointingHandCursor);
        skinBtn.onClick = [this] { p.skin.store(1 - p.skin.load()); syncSkin(); };
        addAndMakeVisible(skinBtn);

        for (int i = 0; i < 12; ++i) root.addItem(notes[i], i + 1);
        scale.addItemList({"CHROMATIC", "MAJOR", "MINOR", "CUSTOM"}, 1);
        for (int i = 0; i < 6; ++i) presets.addItem(presetNames[i], i + 1);
        for (auto* c : {&root, &scale, &presets}) {
            c->setLookAndFeel(&look);
            addAndMakeVisible(c);
        }
        for (int i = 0; i < 3; ++i) {
            modeBtns[i].setButtonText(modeNames[i]);
            modeBtns[i].getProperties().set("seg", true);
            modeBtns[i].setLookAndFeel(&look);
            modeBtns[i].setMouseCursor(MouseCursor::PointingHandCursor);
            modeBtns[i].onClick = [this, i] {
                if (auto* param = p.state.getParameter("mode")) {
                    param->beginChangeGesture();
                    param->setValueNotifyingHost(param->convertTo0to1(float(i)));
                    param->endChangeGesture();
                }
            };
            addAndMakeVisible(modeBtns[i]);
        }

        settings.getProperties().set("gear", true);
        settings.setLookAndFeel(&look);
        settings.setMouseCursor(MouseCursor::PointingHandCursor);
        settings.onClick = [this] { showSettings = !showSettings; repaint(); };
        addAndMakeVisible(settings);

        close.setLookAndFeel(&look);
        close.setMouseCursor(MouseCursor::PointingHandCursor);
        close.onClick = [this] { changeDrawer(-1); };
        addAndMakeVisible(close);

        rootBinding = std::make_unique<State::ComboBoxAttachment>(p.state, "root", root);
        scaleBinding = std::make_unique<State::ComboBoxAttachment>(p.state, "scale", scale);
        presets.onChange = [this] { p.setPreset(presets.getSelectedItemIndex()); };
        presets.setSelectedItemIndex(p.preset.load(), dontSendNotification);
        const int initMode = jlimit(0, 2, int(p.state.getRawParameterValue("mode")->load()));
        modeBtns[size_t(initMode)].setToggleState(true, dontSendNotification);

        for (int i = 0; i < 3; ++i) {
            setup(dials[i], false);
            bindings[i] = std::make_unique<State::SliderAttachment>(p.state, mainIds[i], dials[i]);
        }
        for (int i = 0; i < 8; ++i) {
            auto& tab = fxTabs[i];
            tab.idx = i;
            tab.setMouseCursor(MouseCursor::PointingHandCursor);
            tab.onPower = [this, i] {
                if (auto* param = p.state.getParameter("fx" + String(i))) {
                    param->beginChangeGesture();
                    param->setValueNotifyingHost(param->getValue() > .5f ? 0.f : 1.f);
                    param->endChangeGesture();
                }
                repaint();
            };
            tab.onOpen = [this, i] { changeDrawer(active == i ? -1 : i); };
            addAndMakeVisible(tab);

            auto& dtab = drawerTabs[i];
            dtab.setButtonText(effects[i]);
            dtab.getProperties().set("drawerTab", true);
            dtab.setLookAndFeel(&look);
            dtab.setMouseCursor(MouseCursor::PointingHandCursor);
            dtab.onClick = [this, i] { changeDrawer(i); };
            addAndMakeVisible(dtab);
        }

        drawerPower.setLookAndFeel(&look);
        drawerPower.setMouseCursor(MouseCursor::PointingHandCursor);
        addAndMakeVisible(drawerPower);
        for (auto& d : fxDials)
            setup(d, false);

        setResizable(true, true);
        setResizeLimits(720, 314, 1200, 900);
        const auto* screen = Desktop::getInstance().getDisplays().getPrimaryDisplay();
        const int room = screen ? jlimit(840, 1100, int(screen->userArea.getWidth() * .62f)) : 1040;
        const int w = jlimit(720, 1200, p.width.load() > 0 ? p.width.load() : room);
        syncSkin();
        setSize(w, int(std::round(w * (p.drawer.load() >= 0 ? 1063.f : 827.f) / 1902.f)));
        changeDrawer(p.drawer.load());
        startTimerHz(30);
    }
    ~Editor() override {
        for (auto* c : {&root, &scale, &presets}) c->setLookAndFeel(nullptr);
        for (auto* c : std::array<Component*, 4>{&close, &settings, &drawerPower, &skinBtn}) c->setLookAndFeel(nullptr);
        for (auto& b : modeBtns) b.setLookAndFeel(nullptr);
        for (auto& b : drawerTabs) b.setLookAndFeel(nullptr);
        for (auto& d : dials) d.setLookAndFeel(nullptr);
        for (auto& d : fxDials) d.setLookAndFeel(nullptr);
    }
    void resized() override {
        p.width.store(getWidth());
        // Top header bar [y=50..104]
        place(presets, 748, 52, 286, 52);
        place(root, 1062, 52, 114, 52);
        place(scale, 1202, 52, 186, 52);
        for (int i = 0; i < 3; ++i)
            place(modeBtns[i], 1414 + i * 140, 52, 134, 52);
        place(settings, 1838, 52, 46, 52);

        // Main rotary controls matching NOIR / VERRE VERT maquettes
        place(dials[0], 54, 158, 186, 182);
        place(dials[1], 54, 388, 186, 182);
        place(dials[2], 1168, 224, 228, 228);

        // Bottom FX strip [y=672..740] + SKIN button on right
        for (int i = 0; i < 8; ++i)
            place(fxTabs[i], 46 + i * 208, 672, 200, 68);
        place(skinBtn, 1732, 672, 124, 68);

        // Opened bottom FX drawer [y=808..1048]
        for (int i = 0; i < 8; ++i)
            place(drawerTabs[i], 130 + i * 162, 814, 156, 40);
        place(drawerPower, 1510, 815, 210, 38);
        place(close, 1732, 815, 136, 38);
        for (int i = 0; i < 3; ++i)
            place(fxDials[i], 854 + i * 320, 884, 134, 122);
    }
    void paint(Graphics& g) override {
        g.fillAll(Colour(0xff0b0f14));
        g.setImageResamplingQuality(Graphics::highResamplingQuality);
        g.drawImage(backgrounds[index], box(0, 0, 1902, 827), RectanglePlacement::stretchToFit);

        // Header brand titles
        const auto titleBox = box(46, 32, 360, 66);
        g.setColour(look.light.withAlpha(.32f));
        g.setFont(Font(FontOptions(jmax(14.f, px(52)), Font::bold)));
        g.drawFittedText("WEEZY TUNE", titleBox.translated(0.f, 1.5f).toNearestInt(), Justification::centredLeft, 1);
        g.setGradientFill(ColourGradient(Colours::white, titleBox.getTopLeft(), look.accent2.interpolatedWith(Colours::white, .45f), titleBox.getBottomRight(), false));
        g.drawFittedText("WEEZY TUNE", titleBox.toNearestInt(), Justification::centredLeft, 1);

        g.setColour(Colours::white.withAlpha(.25f));
        g.fillRect(box(426, 40, 2, 52));
        title(g, "ROOM LABS AUDIO", box(448, 36, 280, 60), 21, Colours::white.withAlpha(.78f), Justification::centredLeft);

        title(g, "PRESETS", box(748, 28, 286, 22), 14, Colours::white.withAlpha(.75f), Justification::centredLeft);
        title(g, "KEY", box(1062, 28, 114, 22), 14, Colours::white.withAlpha(.75f), Justification::centredLeft);
        title(g, "SCALE", box(1202, 28, 186, 22), 14, Colours::white.withAlpha(.75f), Justification::centredLeft);

        // Main rotary captions + subtle formatted values below caption
        title(g, "RETUNE", box(54, 340, 186, 28), 21, Colours::white);
        title(g, "HUMANIZE", box(54, 570, 186, 28), 21, Colours::white);
        title(g, "MASTER", box(1168, 456, 228, 30), 23, Colours::white);

        paintPitch(g);
        paintOrbAndLocks(g);

        if (active >= 0)
            paintDrawer(g);

        if (showSettings) {
            const auto card = box(1420, 112, 462, 138);
            g.setColour(Colour(0xf410161e));
            g.fillRoundedRectangle(card, px(12));
            g.setColour(look.light.withAlpha(.72f));
            g.drawRoundedRectangle(card, px(12), px(2));
            title(g, "PARAMETRES AUDIO / LATENCE", box(1438, 124, 426, 28), 18, look.light, Justification::centredLeft);
            title(g, "Latence : " + String(p.getLatencySamples()) + " echantillons", box(1438, 158, 426, 28), 18, Colours::white, Justification::centredLeft);
            title(g, "Taux interne fixe par l'hote | www.roomlabsaudio.com", box(1438, 194, 426, 28), 15, Colours::white.withAlpha(.72f), Justification::centredLeft);
        }
    }
    void mouseDown(const MouseEvent& e) override {
        const auto kb = box(316, 474, 798, 98);
        if (!kb.contains(e.position))
            return;
        // Map click on 21-white-key piano (3 octaves) to pitchClass 0..11!
        const int numWhite = 21;
        const float kw = kb.getWidth() / float(numWhite);
        const float bw = kw * .62f, bh = kb.getHeight() * .60f;
        static constexpr std::array whiteToPc{0, 2, 4, 5, 7, 9, 11};
        static constexpr std::array sharpAtWhite{1, 3, -1, 6, 8, 10, -1};
        for (int w = 0; w < numWhite; ++w) {
            const int sPc = sharpAtWhite[w % 7];
            if (sPc >= 0 && w < numWhite - 1) {
                const Rectangle<float> br(kb.getX() + (w + 1) * kw - bw * .5f, kb.getY(), bw, bh);
                if (br.contains(e.position)) {
                    p.toggleDegree(sPc);
                    repaint();
                    return;
                }
            }
        }
        const int wIdx = jlimit(0, numWhite - 1, int((e.position.x - kb.getX()) / kw));
        p.toggleDegree(whiteToPc[wIdx % 7]);
        repaint();
    }
private:
    void setup(Slider& d, bool showBox) {
        d.setSliderStyle(Slider::RotaryHorizontalVerticalDrag);
        d.setRotaryParameters(3.92f, 8.64f, true);
        d.setTextBoxStyle(showBox ? Slider::TextBoxBelow : Slider::NoTextBox, false, 78, 19);
        d.setMouseCursor(MouseCursor::PointingHandCursor);
        d.setLookAndFeel(&look);
        addAndMakeVisible(d);
    }
    void changeDrawer(int tab) {
        for (auto& binding : fxBindings) binding.reset();
        drawerBinding.reset();
        active = tab;
        p.drawer.store(tab);
        if (active >= 0) {
            const auto id = "fx" + String(active);
            drawerBinding = std::make_unique<State::ButtonAttachment>(p.state, id, drawerPower);
            for (int i = 0; i < 3; ++i)
                fxBindings[i] = std::make_unique<State::SliderAttachment>(p.state, id + "_" + String(i), fxDials[i]);
        }
        for (int i = 0; i < 8; ++i) {
            fxTabs[i].open = (i == active);
            fxTabs[i].repaint();
            drawerTabs[i].setVisible(active >= 0);
            drawerTabs[i].setToggleState(i == active, dontSendNotification);
        }
        for (auto& d : fxDials)
            d.setVisible(active >= 0);
        drawerPower.setVisible(active >= 0);
        close.setVisible(active >= 0);
        setResizeLimits(720, active >= 0 ? 402 : 314, 1200, 900);
        setSize(getWidth(), int(std::round(px(active >= 0 ? 1063.f : 827.f))));
        repaint();
    }
    float px(float v) const { return getWidth() * v / 1902.f; }
    Rectangle<float> box(float x, float y, float w, float h) const { return {px(x), px(y), px(w), px(h)}; }
    void place(Component& c, float x, float y, float w, float h) { c.setBounds(box(x, y, w, h).toNearestInt()); }
    void title(Graphics& g, String text, Rectangle<float> r, float size, Colour ink, Justification j = Justification::centred) {
        g.setColour(ink);
        g.setFont(Font(FontOptions(jmax(9.f, px(size)), Font::bold)));
        g.drawFittedText(text, r.toNearestInt(), j, 1);
    }
    String formatFxValue(int fxIdx, int pIdx, float v) const {
        if (fxIdx == 2 && pIdx == 0) return String(roundToInt(75.f + v * 1250.f)) + " Hz";
        if (fxIdx == 2 && pIdx == 1) return String((1800.f + v * 10500.f) / 1000.f, 2) + " kHz";
        if (fxIdx == 4 && pIdx == 0) return String(roundToInt(85.f + v * 280.f)) + " ms";
        if (fxIdx == 4 && pIdx == 1) {
            static constexpr std::array divs{"1/2", "1/4", "1/8", "1/16"};
            return divs[size_t(jlimit(0, 3, roundToInt(v * 3.f)))];
        }
        if (fxIdx == 5 && pIdx == 0) return "+" + String(roundToInt(v * 12.f)) + " st";
        if (fxIdx == 5 && pIdx == 1) return String(roundToInt(18.f + v * 350.f)) + " ms";
        if (fxIdx == 7 && pIdx == 0) return String(jmap(v, -24.f, 0.f), 1) + " dB";
        return String(roundToInt(v * 100.f)) + " %";
    }
    void paintPitch(Graphics& g) {
        // CENTS Meter inside [302, 186, 826, 164]
        title(g, "C E N T S", box(326, 198, 120, 26), 17, Colours::white.withAlpha(.78f), Justification::centredLeft);
        const float mx0 = 344.f, mx1 = 1086.f, mw = mx1 - mx0;
        const float baseLineY = 304.f;
        g.setGradientFill(ColourGradient(look.light.withAlpha(.8f), px(mx0), px(baseLineY),
                                         look.accent2.withAlpha(.8f), px(mx1), px(baseLineY), false));
        g.fillRect(box(mx0, baseLineY, mw, 2.f));

        for (int i = 0; i <= 40; ++i) {
            const float x = mx0 + mw * float(i) / 40.f;
            const bool major = (i % 5 == 0);
            const bool zero = (i == 20);
            const float h = zero ? 46.f : major ? 34.f : 18.f;
            g.setColour(zero ? Colours::white : look.light.interpolatedWith(look.accent2, float(i) / 40.f).withAlpha(major ? .85f : .42f));
            g.fillRect(box(x - (zero ? 1.5f : .8f), baseLineY - h, zero ? 3.f : 1.6f, h));
            if (major) {
                const int val = -100 + i * 5;
                const String lbl = (val > 0 ? "+" : "") + String(val);
                title(g, lbl, box(x - 36.f, 224.f, 72.f, 26.f), 17, Colours::white.withAlpha(.86f));
            }
        }
        const float c = p.cents.load();
        const float pos = (mx0 + mw * .5f) + jlimit(-100.f, 100.f, c) * (mw * .5f / 100.f);
        if (note >= 0) {
            g.setColour(look.accent2.withAlpha(.35f));
            g.fillRoundedRectangle(box(pos - 6.f, 250.f, 12.f, 62.f), px(4));
            g.setColour(Colours::white);
            g.fillRoundedRectangle(box(pos - 2.f, 252.f, 4.f, 58.f), px(2));
        } else {
            g.setColour(look.accent2.withAlpha(.42f));
            g.fillRoundedRectangle(box(mx0 + mw * .5f - 4.f, 248.f, 8.f, 64.f), px(3));
        }

        // Giant Target Note + flanking horizontal glow lines
        const auto name = [](int n) { return String(notes[tune::pitchClass(n)]) + String(n / 12 - 1); };
        const String shownNote = note < 0 ? "C4" : name(note);
        const float noteAlpha = note < 0 ? .88f : 1.f;
        g.setGradientFill(ColourGradient(look.light.withAlpha(0.f), px(316), px(406), look.light.withAlpha(.85f), px(616), px(406), false));
        g.fillRect(box(316, 405, 300, 2.5f));
        g.setGradientFill(ColourGradient(look.light.withAlpha(.85f), px(814), px(406), look.light.withAlpha(0.f), px(1114), px(406), false));
        g.fillRect(box(814, 405, 300, 2.5f));
        title(g, shownNote, box(622, 360, 186, 94), 84, Colours::white.withAlpha(noteAlpha));
        if (note >= 0)
            title(g, (c >= 0 ? "+" : "") + String(c, 1) + " ct", box(856, 372, 160, 30), 17, look.accent2);

        // 3-Octave Realistic Piano Keyboard [316, 474, 798, 98]
        const auto kb = box(316, 474, 798, 98);
        const int numWhite = 21;
        const float kw = kb.getWidth() / float(numWhite);
        const float bw = kw * .60f, bh = kb.getHeight() * .60f;
        static constexpr std::array whiteToPc{0, 2, 4, 5, 7, 9, 11};
        static constexpr std::array sharpAtWhite{1, 3, -1, 6, 8, 10, -1};
        const auto pitchSettings = p.read();
        const unsigned mask = tune::mask(pitchSettings);
        const int activePc = note >= 0 ? tune::pitchClass(note) : 0; // Highlight glowing tonic on standby matching maquette!
        const bool isLive = (note >= 0);

        // White keys
        for (int w = 0; w < numWhite; ++w) {
            const int pc = whiteToPc[w % 7];
            const bool allowed = (mask & (1u << tune::pitchClass(pc - pitchSettings.root))) != 0;
            const bool glowing = (w / 7 == 1) && (pc == activePc) && (isLive || note < 0);
            const auto kr = Rectangle<float>(kb.getX() + w * kw, kb.getY(), kw - 1.5f, kb.getHeight());
            if (glowing) {
                g.setColour(look.light.withAlpha(.38f));
                g.fillRoundedRectangle(kr.expanded(2.f), 4.f);
                g.setGradientFill(ColourGradient(Colours::white, kr.getTopLeft(), look.light, kr.getBottomLeft(), false));
            } else {
                g.setGradientFill(ColourGradient(Colour(allowed ? 0xffe4e8ec : 0xff8a9096), kr.getTopLeft(),
                                                 Colour(allowed ? 0xffbfc7cf : 0xff626870), kr.getBottomLeft(), false));
            }
            g.fillRoundedRectangle(kr, 3.f);
            g.setColour(Colour(0x55000000));
            g.drawRoundedRectangle(kr, 3.f, .8f);
        }
        // Raised Black sharp keys
        for (int w = 0; w < numWhite - 1; ++w) {
            const int sPc = sharpAtWhite[w % 7];
            if (sPc < 0) continue;
            const bool allowed = (mask & (1u << tune::pitchClass(sPc - pitchSettings.root))) != 0;
            const bool glowing = isLive && (w / 7 == 1) && (sPc == activePc);
            const auto br = Rectangle<float>(kb.getX() + (w + 1) * kw - bw * .5f, kb.getY(), bw, bh);
            g.setColour(Colour(0x90000000));
            g.fillRoundedRectangle(br.translated(1.f, 2.f), 2.5f);
            if (glowing)
                g.setColour(look.light);
            else
                g.setGradientFill(ColourGradient(Colour(allowed ? 0xff282c34 : 0xff191c22), br.getTopLeft(),
                                                 Colour(allowed ? 0xff101318 : 0xff0d1014), br.getBottomLeft(), false));
            g.fillRoundedRectangle(br, 2.5f);
            g.setColour(Colour(0x66ffffff));
            g.drawHorizontalLine(roundToInt(br.getY() + 1.5f), br.getX() + 2.f, br.getRight() - 2.f);
        }
    }
    void paintOrbAndLocks(Graphics& g) {
        // 1) Rotating Filament Orb inside [1422, 176, 312, 404]
        const auto area = box(1422, 176, 312, 404);
        const auto orb = Rectangle<float>(area.getWidth() * .88f, area.getWidth() * .88f).withCentre(area.getCentre());
        {
            Graphics::ScopedSaveState save(g);
            g.reduceClipRegion(area.reduced(2.f).toNearestInt());
            g.setImageResamplingQuality(Graphics::highResamplingQuality);
            g.addTransform(AffineTransform::rotation(float(phase), orb.getCentreX(), orb.getCentreY()));
            g.setOpacity(.85f + .15f * flash);
            g.drawImage(sphere, orb, RectanglePlacement::centred);
        }
        // Dynamic orbital vocal beam when active
        if (note >= 0 || flash > .05f) {
            const float beamA = float(phase) * 1.4f + float(jmax(0, note)) * .52f;
            Path arc;
            arc.addCentredArc(orb.getCentreX(), orb.getCentreY(), orb.getWidth() * .42f, orb.getWidth() * .42f,
                              0.f, beamA, beamA + 1.65f, true);
            g.setColour(look.accent2.withAlpha(.28f + .45f * flash));
            g.strokePath(arc, PathStrokeType(px(10.f), PathStrokeType::curved, PathStrokeType::rounded));
            g.setColour(Colours::white.withAlpha(.55f * flash));
            g.strokePath(arc, PathStrokeType(px(3.f), PathStrokeType::curved, PathStrokeType::rounded));
        }

        // 2) Full-height prominent animated braids inside right edge [x=1726..1872, y=132..634]
        static constexpr std::array lengths{0.76f, 0.92f, 0.83f, 0.98f, 0.87f, 0.94f, 0.80f};
        static constexpr std::array xs{1726.f, 1746.f, 1766.f, 1786.f, 1806.f, 1826.f, 1844.f};
        static constexpr std::array strandW{48.f, 52.f, 50.f, 54.f, 50.f, 52.f, 46.f};
        static constexpr std::array phases{0.0f, 1.3f, 3.8f, 2.1f, 4.6f, 5.4f, 0.7f};
        static constexpr std::array lane{0, 0, 1, 1, 2, 3, 3, 4, 4, 5, 5, 6};
        const int activeLane = note >= 0 ? lane[tune::pitchClass(note)] : -1;
        const bool accidental = note >= 0 && (tune::pitchClass(note) == 1 || tune::pitchClass(note) == 3 || tune::pitchClass(note) == 6 || tune::pitchClass(note) == 8 || tune::pitchClass(note) == 10);

        Graphics::ScopedSaveState saveLocks(g);
        g.reduceClipRegion(box(1716, 130, 166, 508).toNearestInt());
        g.setImageResamplingQuality(Graphics::highResamplingQuality);

        for (int i = 0; i < 7; ++i) {
            const float sway = std::sin(float(phase) * 1.8f + phases[size_t(i)]) * 4.5f;
            const float hMax = 498.f * lengths[size_t(i)];
            const auto rect = box(xs[size_t(i)] + sway * .55f, 130.f, strandW[size_t(i)], hMax);
            // Soft cast shadow behind braid
            g.setOpacity(.42f);
            g.drawImage(lock, rect.translated(px(4.f), px(4.f)), RectanglePlacement::stretchToFit, true);
            // Natural dark braided fiber
            g.setOpacity(.98f);
            g.drawImage(lock, rect, RectanglePlacement::stretchToFit);
            // Permanent maquette glowing purple / emerald tips + surge on pitch detection
            const bool hit = (i == activeLane);
            const float glowOp = jlimit(0.f, 1.f, (hit ? (.65f + .35f * flash) : .72f));
            g.setOpacity(glowOp);
            g.drawImage(lockTips[index], rect, RectanglePlacement::stretchToFit);
            if (hit && flash > .04f) {
                const float spotY = 128.f + hMax * (accidental ? .82f : .52f);
                const auto pt = box(xs[size_t(i)] + strandW[size_t(i)] * .5f + sway * .55f, spotY, 0, 0).getPosition();
                g.setGradientFill(ColourGradient(look.light.withAlpha(.78f * flash), pt, look.light.withAlpha(0.f),
                                                 pt.translated(px(34.f), 0.f), true));
                g.fillEllipse(Rectangle<float>(px(68.f), px(accidental ? 72.f : 150.f)).withCentre(pt));
            }
        }
    }
    void paintDrawer(Graphics& g) {
        g.setImageResamplingQuality(Graphics::highResamplingQuality);
        g.drawImage(rackBgs[index], box(12, 804, 1878, 246), RectanglePlacement::stretchToFit);
        title(g, "v  FX", box(42, 816, 98, 38), 18, Colours::white, Justification::centredLeft);

        // Recessed left visualizer bay [44, 872, 740, 148] matching Planche FX maquette!
        const auto viz = box(44, 872, 740, 148);
        g.setColour(Colour(0xd8070a10));
        g.fillRoundedRectangle(viz, px(10));
        g.setColour(look.light.withAlpha(.35f));
        g.drawRoundedRectangle(viz, px(10), px(1.5f));

        const float v0 = float(fxDials[0].getValue());
        const float v1 = float(fxDials[1].getValue());
        const float v2 = float(fxDials[2].getValue());

        if (active == 2 || active == 0 || active == 1 || active == 3 || active == 5) {
            // Draw glowing DSP response curve (Bandpass / Flanger / Reverb / Drive / Slide!)
            const auto plot = viz.reduced(px(140), px(18)).translated(px(55), 0);
            title(g, active == 2 ? "BANDPASS" : active == 5 ? "PITCH" : active == 3 ? "DRIVE" : active == 0 ? "FLANGER" : "DECAY",
                  box(62, 884, 128, 30), 15, Colours::white.withAlpha(.68f), Justification::centredLeft);
            Path curve;
            for (int k = 0; k <= 64; ++k) {
                const float t = float(k) / 64.f;
                float y = 0.5f;
                if (active == 2) {
                    const float cPos = jmap(v0, .18f, .48f) * .5f + jmap(v1, .52f, .88f) * .5f;
                    const float bw = jmax(.12f, (jmap(v1, .52f, .88f) - jmap(v0, .18f, .48f)));
                    y = 0.14f + 0.72f * std::exp(-std::pow((t - cPos) / bw, 2.f) * 2.5f);
                } else if (active == 5) {
                    y = 0.16f + 0.68f * std::sin(MathConstants<float>::pi * std::pow(t, .6f + v1 * .8f)) * (.3f + .7f * v0);
                } else if (active == 3) {
                    const float x = (t - .5f) * (2.f + 5.f * v0);
                    y = .5f + .4f * std::tanh(x);
                } else if (active == 0) {
                    y = .5f + .35f * v1 * std::sin(t * 6.283f * (1.f + v0 * 3.f) + float(phase));
                } else {
                    y = .12f + .78f * std::exp(-t * (1.8f + (1.f - v1) * 4.5f));
                }
                const float pxX = plot.getX() + t * plot.getWidth();
                const float pxY = plot.getBottom() - y * plot.getHeight();
                if (k == 0) curve.startNewSubPath(pxX, pxY);
                else curve.lineTo(pxX, pxY);
            }
            g.setColour(look.light.withAlpha(.28f));
            g.strokePath(curve, PathStrokeType(px(9.f), PathStrokeType::curved, PathStrokeType::rounded));
            g.setColour(look.light.brighter(.2f));
            g.strokePath(curve, PathStrokeType(px(3.f), PathStrokeType::curved, PathStrokeType::rounded));
        } else if (active == 4 || active == 6) {
            // 16 BEAT STEPS (Stutter / Glitch) matching Row 2!
            title(g, active == 4 ? "BEAT STEPS" : "GLITCH MATRIX", box(62, 882, 130, 50), 15, Colours::white.withAlpha(.72f), Justification::centredLeft);
            const auto grid = box(196, 902, 560, 84);
            const float sw = grid.getWidth() / 16.f;
            const int cur = int(phase * 4.f) % 16;
            for (int s = 0; s < 16; ++s) {
                const bool on = active == 4 ? (s % jmax(1, 4 - roundToInt(v1 * 3.f)) == 0) : ((s * 7) % 10 < roundToInt(v0 * 10.f));
                const auto pad = Rectangle<float>(grid.getX() + s * sw + px(3), grid.getY(), sw - px(6), grid.getHeight()).reduced(0, px(12));
                g.setColour(s == cur ? look.accent2 : on ? look.light : Colour(0xff1e2430));
                g.fillRoundedRectangle(pad, px(6));
                g.setColour(Colours::white.withAlpha(on ? .45f : .14f));
                g.drawRoundedRectangle(pad, px(6), 1.f);
            }
        } else if (active == 7) {
            // Voice Follow 12 illuminated harmonic LEDs (C..B) matching Row 4!
            title(g, "HARMONY SCALE", box(62, 882, 220, 30), 15, look.light, Justification::centredLeft);
            const auto s = p.read();
            const unsigned mask = tune::mask(s);
            for (int k = 0; k < 12; ++k) {
                const float lx = 78.f + k * 57.f;
                const bool allowed = (mask & (1u << tune::pitchClass(k - s.root))) != 0;
                title(g, notes[size_t(k)], box(lx - 18.f, 916.f, 36.f, 24.f), 14, Colours::white.withAlpha(allowed ? .95f : .42f));
                const auto led = box(lx - 11.f, 954.f, 22.f, 22.f);
                if (allowed) {
                    g.setColour(look.light.withAlpha(.35f));
                    g.fillEllipse(led.expanded(px(6)));
                    g.setColour(look.light);
                } else {
                    g.setColour(Colour(0xff232a36));
                }
                g.fillEllipse(led);
            }
        }

        // Right 3 FX Knobs titles + recessed digital value boxes beside each knob!
        for (int i = 0; i < 3; ++i) {
            const float x = 854.f + i * 320.f;
            title(g, labels[active][i], box(x, 858, 134, 22), 14, Colours::white.withAlpha(.84f));
            const auto valBox = box(x + 144.f, 924.f, 128.f, 44.f);
            g.setColour(Colour(0xff0b0f16));
            g.fillRoundedRectangle(valBox, px(6));
            g.setColour(look.light.withAlpha(.38f));
            g.drawRoundedRectangle(valBox, px(6), 1.f);
            title(g, formatFxValue(active, i, float(fxDials[i].getValue())), valBox, 16, Colours::white);
        }
    }
    void syncSkin() {
        index = p.skin.load();
        sphere = spheres[index];
        look.cap = caps[index];
        look.needle = needles[index];
        look.socle = socles[index];
        look.button = buttons[index];
        look.seg = segs[index];
        look.gear = gears[index];
        look.toggleOn = toggleOns[index];
        look.toggleOff = toggleOffs[index];
        look.light = index == 0 ? Colour(0xffc694ff) : Colour(0xff59f3bc);
        look.accent2 = index == 0 ? Colour(0xff42e3ff) : Colour(0xffa4ffe0);
        for (auto& tab : fxTabs) {
            tab.bg = buttons[index];
            tab.light = look.light;
            tab.repaint();
        }
        for (auto* c : {&root, &scale, &presets}) {
            c->setColour(ComboBox::textColourId, Colours::white);
            c->setColour(ComboBox::backgroundColourId, Colour(0xff141923));
        }
        repaint();
    }
    void timerCallback() override {
        if (index != p.skin.load())
            syncSkin();
        presets.setSelectedItemIndex(p.preset.load(), dontSendNotification);
        const int curMode = int(p.state.getRawParameterValue("mode")->load());
        for (int i = 0; i < 3; ++i)
            modeBtns[i].setToggleState(i == curMode, dontSendNotification);
        for (int i = 0; i < 8; ++i) {
            const bool pw = p.state.getRawParameterValue("fx" + String(i))->load() > .5f;
            if (fxTabs[i].powered != pw) {
                fxTabs[i].powered = pw;
                fxTabs[i].repaint();
            }
        }
        if (!isShowing())
            return;
        const auto next = p.note.load();
        if (next >= 0 && next != note)
            flash = 1.f;
        else
            flash *= .94f;
        note = next;
        phase = std::fmod(phase + .018, MathConstants<double>::twoPi);
        repaint();
    }
    const std::array<const char*, 3> mainIds{"retune", "human", "master"};
    Processor& p;
    PanelLook look;
    std::array<Image, 2> backgrounds, rackBgs, caps, needles, socles, buttons, segs, gears, toggleOns, toggleOffs, lockTips, spheres;
    Image sphere, lock = bitmap("lock.png");
    ComboBox root, scale, presets;
    std::array<TextButton, 3> modeBtns;
    TextButton close{"FERMER"}, settings, skinBtn;
    ToggleButton drawerPower{"ACTIVER"};
    std::array<FxTabButton, 8> fxTabs;
    std::array<TextButton, 8> drawerTabs;
    std::array<Slider, 3> dials, fxDials;
    std::array<std::unique_ptr<State::SliderAttachment>, 3> bindings, fxBindings;
    std::unique_ptr<State::ComboBoxAttachment> rootBinding, scaleBinding;
    std::unique_ptr<State::ButtonAttachment> drawerBinding;
    int index = 0, active = -1, note = -1;
    double phase = 0;
    float flash = 0;
    bool showSettings = false;
};

AudioProcessorEditor* Processor::createEditor() { return new Editor(*this); }
}
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new Processor; }
