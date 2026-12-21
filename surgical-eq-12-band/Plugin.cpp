#include "Engine.h"
#include "BinaryData.h"
#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_dsp/juce_dsp.h>

namespace {
using namespace juce;
using State = AudioProcessorValueTreeState;
constexpr auto count = surgical_eq::Engine::bandCount;
constexpr std::array frequencies{30., 55., 90., 160., 280., 450., 750., 1250., 2200., 3800., 6800., 12000.};
constexpr std::array fields{"freq", "gain", "q", "threshold", "attack", "range", "type", "slope", "bandBypass", "dynamic"};
constexpr std::array skins{"ocean", "moss", "wood", "carrara"};
constexpr std::array skinLabels{"Ciel & Vagues", "Mousse & Pierre", "Noyer & Erable", "Carrare & Champagne"};
constexpr std::array accent{0xff7dd9ffu, 0xffa4ef8cu, 0xffffb455u, 0xffffe0a1u};
constexpr int fftSize = 2048;

String bandId(int band, int field) {
    return "b" + String(band + 1) + "_" + fields[field];
}

State::ParameterLayout parameters() {
    State::ParameterLayout result;
    for (int band = 0; band < count; ++band) {
        const auto label = "Band " + String(band + 1) + " ";
        const auto add = [&](int field, const String& name, NormalisableRange<float> range, float initial) {
            result.add(std::make_unique<AudioParameterFloat>(ParameterID{bandId(band, field), 1}, label + name, range, initial));
        };
        add(0, "Frequency", {20.f, 22000.f, 1.f, .26f}, float(frequencies[band]));
        add(1, "Gain", {-18.f, 18.f, .1f}, 0.f);
        add(2, "Q", {.15f, 18.f, .01f, .35f}, 1.f);
        add(3, "Threshold", {-72.f, 0.f, .1f}, -24.f);
        add(4, "Attack", {.1f, 200.f, .1f, .35f}, 20.f);
        add(5, "Range", {0.f, 24.f, .1f}, 6.f);
        result.add(std::make_unique<AudioParameterChoice>(ParameterID{bandId(band, 6), 1}, label + "Filter",
            StringArray{"Bell", "High Pass", "Low Pass"}, 0));
        result.add(std::make_unique<AudioParameterChoice>(ParameterID{bandId(band, 7), 1}, label + "Slope",
            StringArray{"12", "24", "36", "48", "60", "72", "84", "96"}, 0));
        result.add(std::make_unique<AudioParameterBool>(ParameterID{bandId(band, 8), 1}, label + "Bypass", false));
        result.add(std::make_unique<AudioParameterBool>(ParameterID{bandId(band, 9), 1}, label + "Dynamic", false));
    }
    result.add(std::make_unique<AudioParameterBool>(ParameterID{"bypass", 1}, "Bypass", false));
    return result;
}

class Processor final : public AudioProcessor {
public:
    Processor() : AudioProcessor(BusesProperties().withInput("Input", AudioChannelSet::stereo(), true)
                                  .withOutput("Output", AudioChannelSet::stereo(), true)),
                  state(*this, nullptr, "SurgicalEQ12Band", parameters()) {
        for (int band = 0; band < count; ++band)
            for (int field = 0; field < int(fields.size()); ++field)
                values[band][field] = state.getRawParameterValue(bandId(band, field));
    }
    const String getName() const override { return "Surgical EQ 12-Band"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const String getProgramName(int) override { return {}; }
    void changeProgramName(int, const String&) override {}
    bool hasEditor() const override { return true; }
    AudioProcessorEditor* createEditor() override;
    AudioProcessorParameter* getBypassParameter() const override { return state.getParameter("bypass"); }
    bool isBusesLayoutSupported(const BusesLayout& layout) const override {
        const auto in = layout.getMainInputChannelSet();
        return in == layout.getMainOutputChannelSet() && (in == AudioChannelSet::stereo() || in == AudioChannelSet::mono());
    }
    void prepareToPlay(double sampleRate, int) override {
        rate.store(sampleRate);
        engine.prepare(sampleRate);
        blend.reset(sampleRate, .012);
        blend.setCurrentAndTargetValue(bypass->load() < .5f ? 1.f : 0.f);
    }
    void releaseResources() override {}
    void processBlock(AudioBuffer<float>& buffer, MidiBuffer&) override { process(buffer, false); }
    void processBlockBypassed(AudioBuffer<float>& buffer, MidiBuffer&) override { process(buffer, true); }
    void getStateInformation(MemoryBlock& data) override {
        auto snapshot = state.copyState();
        snapshot.setProperty("skin", skin.load(), nullptr);
        snapshot.setProperty("pre", pre.load(), nullptr);
        if (auto xml = snapshot.createXml())
            copyXmlToBinary(*xml, data);
    }
    void setStateInformation(const void* data, int bytes) override {
        if (const auto xml = getXmlFromBinary(data, bytes); xml && xml->hasTagName(state.state.getType())) {
            auto snapshot = ValueTree::fromXml(*xml);
            skin.store(jlimit(0, 3, int(snapshot.getProperty("skin", 0))));
            pre.store(bool(snapshot.getProperty("pre", false)));
            state.replaceState(snapshot);
        }
    }
    surgical_eq::Settings settings(int band) const {
        const auto& p = values[band];
        return {p[0]->load(), p[1]->load(), p[2]->load(), p[3]->load(), p[4]->load(), p[5]->load(),
                surgical_eq::Type(jlimit(0, 2, int(p[6]->load()))), 1 + jlimit(0, 7, int(p[7]->load())),
                p[9]->load() >= .5f, p[8]->load() < .5f};
    }
    bool popSpectrum(float* destination) {
        if (fifo.getNumReady() < fftSize)
            return false;
        const auto read = fifo.read(fftSize);
        std::copy_n(samples.data() + read.startIndex1, read.blockSize1, destination);
        std::copy_n(samples.data() + read.startIndex2, read.blockSize2, destination + read.blockSize1);
        return true;
    }
    State state;
    std::atomic<double> rate{48000.};
    std::atomic<int> skin{0}, solo{-1};
    std::atomic<bool> pre{false};
    std::array<std::atomic<float>, 4> peak{};
    std::array<std::atomic<float>, count> reduction{};
private:
    void process(AudioBuffer<float>& buffer, bool hostBypass) {
        ScopedNoDenormals noDenormals;
        if (buffer.getNumChannels() == 0)
            return;
        const int soloBand = solo.load();
        for (int band = 0; band < count; ++band) {
            auto bandSettings = settings(band);
            bandSettings.enabled &= soloBand < 0 || soloBand == band;
            engine.configure(band, bandSettings);
        }
        blend.setTargetValue(!hostBypass && bypass->load() < .5f ? 1.f : 0.f);
        auto* left = buffer.getWritePointer(0);
        auto* right = buffer.getNumChannels() > 1 ? buffer.getWritePointer(1) : nullptr;
        const bool showPre = pre.load();
        std::array<float, 4> levels{};
        const auto capture = fifo.write(std::min(buffer.getNumSamples(), fifo.getFreeSpace()));
        for (int i = 0; i < buffer.getNumSamples(); ++i) {
            const auto l = std::isfinite(left[i]) ? left[i] : 0.f;
            const auto r = right && std::isfinite(right[i]) ? right[i] : l;
            const auto wet = engine.tick(l, r);
            const auto mix = blend.getNextValue();
            left[i] = std::lerp(l, wet[0], mix);
            const auto outR = std::lerp(r, wet[1], mix);
            if (right)
                right[i] = outR;
            levels[0] = std::max(levels[0], std::abs(l));
            levels[1] = std::max(levels[1], std::abs(r));
            levels[2] = std::max(levels[2], std::abs(left[i]));
            levels[3] = std::max(levels[3], std::abs(outR));
            const auto mono = showPre ? .5f * (l + r) : .5f * (left[i] + outR);
            if (i < capture.blockSize1)
                samples[capture.startIndex1 + i] = mono;
            else if (i < capture.blockSize1 + capture.blockSize2)
                samples[capture.startIndex2 + i - capture.blockSize1] = mono;
        }
        for (int ch = 0; ch < 4; ++ch)
            peak[ch].store(std::max(levels[ch], peak[ch].load() * .85f));
        for (int band = 0; band < count; ++band)
            reduction[band].store(float(engine.reduction(band)), std::memory_order_relaxed);
    }
    std::array<std::array<std::atomic<float>*, fields.size()>, count> values{};
    std::atomic<float>* bypass = state.getRawParameterValue("bypass");
    surgical_eq::Engine engine;
    SmoothedValue<float> blend;
    AbstractFifo fifo{fftSize * 2};
    std::array<float, fftSize * 2> samples{};
};

struct Layout {
    Point<float> size;
    Rectangle<float> graph;
    std::array<Point<float>, 6> knobs{};
    std::array<Point<float>, count> lamps{};
    std::array<Rectangle<float>, 2> meters{}, readouts{};
};

std::pair<const char*, int> resource(const String& name) {
    for (int i = 0; i < BinaryData::namedResourceListSize; ++i) {
        if (name == BinaryData::originalFilenames[i]) {
            int bytes = 0;
            const auto* data = BinaryData::getNamedResource(BinaryData::namedResourceList[i], bytes);
            return {data, bytes};
        }
    }
    return {nullptr, 0};
}

Image asset(const String& name) {
    const auto [data, bytes] = resource(name);
    return data ? ImageCache::getFromMemory(data, bytes) : Image{};
}

Layout readLayout(const var& entry) {
    const auto point = [](const var& v) { return Point<float>{float(v[0]), float(v[1])}; };
    const auto rect = [](const var& v) { return Rectangle<float>{float(v[0]), float(v[1]), float(v[2]), float(v[3])}; };
    Layout result;
    result.size = point(entry.getProperty("size", {}));
    result.graph = rect(entry.getProperty("graph", {}));
    constexpr std::array keys{"frequency", "gain", "q", "threshold", "attack", "range"};
    for (int i = 0; i < 6; ++i)
        result.knobs[i] = point(entry.getProperty("knobCenters", {}).getProperty(keys[i], {}));
    for (int i = 0; i < count; ++i)
        result.lamps[i] = point(entry.getProperty("bandLedCenters", {})[i]);
    for (int i = 0; i < 2; ++i) {
        result.meters[i] = rect(entry.getProperty("meterWindows", {})[i]);
        result.readouts[i] = rect(entry.getProperty("meterReadouts", {})[i]);
    }
    return result;
}

class Editor final : public AudioProcessorEditor, private Timer {
public:
    explicit Editor(Processor& processor) : AudioProcessorEditor(processor), p(processor) {
        const auto [data, bytes] = resource("layout.json");
        const auto layout = JSON::parse(String::fromUTF8(data, bytes));
        for (int skin = 0; skin < 4; ++skin) {
            const String key(skins[skin]);
            layouts[skin] = readLayout(layout.getProperty(key, {}));
            panels[skin] = asset(key + "-chassis.png");
            for (int i = 0; i < 6; ++i)
                caps[skin][i] = asset(key + "-" + fields[i] + "-cap.png");
            for (int i = 0; i < count; ++i)
                leds[skin][i] = asset(key + "-led-" + String(i + 1).paddedLeft('0', 2) + ".png");
            skinMenu.addItem(skinLabels[skin], skin + 1);
        }
        logo = asset("rl_eprouvette_mask.png");
        for (int i = 0; i < 6; ++i) {
            knobs[i].setSliderStyle(Slider::RotaryVerticalDrag);
            knobs[i].setTextBoxStyle(Slider::NoTextBox, false, 0, 0);
            knobs[i].setLookAndFeel(&knobLook);
            knobs[i].onValueChange = [this] { repaint(); };
            addAndMakeVisible(knobs[i]);
        }
        for (int i = 0; i < count; ++i) {
            lamps[i].setTitle("Band " + String(i + 1));
            lamps[i].onClick = [this, i] { selectBand(i); };
            addAndMakeVisible(lamps[i]);
        }
        for (auto* control : std::array<Component*, 7>{&skinMenu, &type, &slope, &bandBypass, &dynamic, &solo, &pre})
            addAndMakeVisible(control);
        type.addItemList({"Bell", "HP", "LP"}, 1);
        for (int i = 1; i <= 8; ++i)
            slope.addItem(String(i * 12) + " dB/oct", i);
        bandBypass.setTitle("Band Bypass");
        dynamic.setTitle("Dynamic EQ");
        solo.setTitle("Solo Band");
        pre.setTitle("Spectrum Pre or Post EQ");
        addAndMakeVisible(bypass);
        bypassAttachment = std::make_unique<State::ButtonAttachment>(p.state, "bypass", bypass);
        skinMenu.onChange = [this] { p.skin.store(jlimit(0, 3, skinMenu.getSelectedItemIndex())); applySkin(); };
        solo.onClick = [this] { p.solo.store(solo.getToggleState() ? selected : -1); repaint(); };
        pre.onClick = [this] { p.pre.store(pre.getToggleState()); };
        pre.setToggleState(p.pre.load(), dontSendNotification);
        setResizable(true, true);
        setResizeLimits(720, 440, 1450, 885);
        getConstrainer()->setFixedAspectRatio(960. / 586.);
        applySkin();
        selectBand(0);
        setSize(960, 586);
        startTimerHz(30);
    }
    ~Editor() override {
        p.solo.store(-1);
        for (auto& knob : knobs)
            knob.setLookAndFeel(nullptr);
    }
    void resized() override {
        const auto& l = layouts[skin];
        skinMenu.setBounds(getWidth() - 208, 7, 196, 25);
        bypass.setBounds(getWidth() - 310, 7, 92, 25);
        type.setBounds(box({195, 211, 51, 13}).toNearestInt());
        slope.setBounds(box({195, 228, 51, 13}).toNearestInt());
        bandBypass.setBounds(box({249, 227, 9, 9}).toNearestInt());
        solo.setBounds(box({249, 211, 9, 9}).toNearestInt());
        pre.setBounds(box({249, 243, 9, 9}).toNearestInt());
        dynamic.setBounds(box({308, 225, 11, 13}).toNearestInt());
        for (int i = 0; i < count; ++i)
            lamps[i].setBounds(box(Rectangle<float>{12, 13}.withCentre(l.lamps[i])).toNearestInt());
        for (int i = 0; i < 6; ++i) {
            const float size = i == 2 ? 22.f : i < 2 ? 39.f : 27.f;
            knobs[i].setBounds(box(Rectangle<float>{size, size}.withCentre(l.knobs[i])).toNearestInt());
            knobs[i].getProperties().set("cap", i);
        }
    }
    void paint(Graphics& g) override {
        const auto& l = layouts[skin];
        g.fillAll(Colour(0xff141820));
        g.setColour(Colours::white);
        g.setFont(FontOptions(17.f, Font::bold));
        g.drawText("SURGICAL EQ 12-BAND", 42, 4, 310, 31, Justification::centredLeft);
        g.setColour(colour());
        g.setFont(FontOptions(11.f, Font::bold));
        g.drawText("ROOM LABS AUDIO / TOONTOY", 277, 4, 260, 31, Justification::centredLeft);
        if (logo.isValid())
            g.drawImage(logo, Rectangle<float>{13, 6, 24, 26}, RectanglePlacement::centred);
        const auto panel = box({0, 0, l.size.x, l.size.y});
        g.drawImage(panels[skin], panel);
        const auto graph = box(l.graph);
        drawGraph(g, graph);
        for (int i = 0; i < count; ++i) {
            const auto lamp = box(Rectangle<float>{9, 9}.withCentre(l.lamps[i]));
            g.setOpacity(selected == i ? 1.f : p.settings(i).enabled ? .72f : .22f);
            g.drawImage(leds[skin][i], lamp);
            g.setOpacity(1.f);
            if (selected == i) {
                g.setColour(colour());
                g.drawEllipse(lamp.expanded(1.f), 1.f);
            }
        }
        for (int i = 0; i < 2; ++i)
            drawMeter(g, box(l.meters[i]), box(l.readouts[i]), i);
        constexpr std::array units{" Hz", " dB", "", " dB", " ms", " dB"};
        for (int i = 0; i < 6; ++i) {
            const auto readout = box(Rectangle<float>{36, 10}.withCentre({l.knobs[i].x, 263.f}));
            g.setColour(Colour(0xff151b20));
            g.fillRoundedRectangle(readout, 2.f);
            g.setColour(colour());
            g.setFont(FontOptions(jmax(9.f, readout.getHeight() * .75f)));
            g.drawText(String(knobs[i].getValue(), i == 0 ? 0 : 1) + units[i], readout, Justification::centred);
        }
    }
    void mouseDown(const MouseEvent& event) override {
        const auto graph = box(layouts[skin].graph);
        if (!graph.contains(event.position))
            return;
        float distance = 18.f;
        dragging = -1;
        for (int band = 0; band < count; ++band) {
            const auto d = bandPoint(graph, p.settings(band)).getDistanceFrom(event.position);
            if (d < distance) {
                distance = d;
                dragging = band;
            }
        }
        if (dragging < 0)
            return;
        selectBand(dragging);
        p.state.getParameter(bandId(dragging, 0))->beginChangeGesture();
        p.state.getParameter(bandId(dragging, 1))->beginChangeGesture();
    }
    void mouseDrag(const MouseEvent& event) override {
        if (dragging < 0)
            return;
        const auto graph = box(layouts[skin].graph);
        const auto x = jlimit(0.f, 1.f, (event.position.x - graph.getX()) / graph.getWidth());
        const auto y = jlimit(0.f, 1.f, (event.position.y - graph.getY()) / graph.getHeight());
        setBandValue(dragging, 0, 20.f * std::pow(1000.f, x));
        setBandValue(dragging, 1, 18.f - y * 36.f);
    }
    void mouseUp(const MouseEvent&) override {
        if (dragging < 0)
            return;
        p.state.getParameter(bandId(dragging, 0))->endChangeGesture();
        p.state.getParameter(bandId(dragging, 1))->endChangeGesture();
        dragging = -1;
    }
private:
    struct KnobLook : LookAndFeel_V4 {
        const std::array<Image, 6>* caps = nullptr;
        void drawRotarySlider(Graphics& g, int x, int y, int w, int h, float position, float start, float end, Slider& slider) override {
            if (!caps)
                return;
            const auto cap = (*caps)[int(slider.getProperties()["cap"])];
            if (!cap.isValid())
                return;
            const auto centre = Point<float>{x + w * .5f, y + h * .5f};
            const auto scale = float(jmin(w, h)) / float(cap.getWidth());
            auto transform = AffineTransform::translation(-cap.getWidth() * .5f, -cap.getHeight() * .5f)
                .scaled(scale).rotated(jmap(position, start, end) - MathConstants<float>::twoPi).translated(centre.x, centre.y);
            Graphics::ScopedSaveState save(g);
            g.setOpacity(slider.isEnabled() ? 1.f : .55f);
            g.drawImageTransformed(cap, transform);
        }
    };
    using SliderAttachment = State::SliderAttachment;
    using ButtonAttachment = State::ButtonAttachment;
    using ComboAttachment = State::ComboBoxAttachment;
    struct LampButton : Button {
        LampButton() : Button(String{}) {}
        void paintButton(Graphics&, bool, bool) override {}
    };
    struct Indicator : ToggleButton {
        Colour light{0xff7dd9ff};
        void paintButton(Graphics& g, bool hover, bool) override {
            const auto body = getLocalBounds().toFloat().reduced(1.f);
            g.setColour(getToggleState() ? light : Colour(0xff171c20));
            g.fillEllipse(body);
            g.setColour(light.withAlpha(hover ? 1.f : .45f));
            g.drawEllipse(body, 1.f);
        }
    };
    void selectBand(int band) {
        selected = band;
        for (int i = 0; i < 6; ++i) {
            knobAttachments[i].reset();
            knobAttachments[i] = std::make_unique<SliderAttachment>(p.state, bandId(band, i), knobs[i]);
        }
        typeAttachment.reset();
        slopeAttachment.reset();
        bandBypassAttachment.reset();
        dynamicAttachment.reset();
        typeAttachment = std::make_unique<ComboAttachment>(p.state, bandId(band, 6), type);
        slopeAttachment = std::make_unique<ComboAttachment>(p.state, bandId(band, 7), slope);
        bandBypassAttachment = std::make_unique<ButtonAttachment>(p.state, bandId(band, 8), bandBypass);
        dynamicAttachment = std::make_unique<ButtonAttachment>(p.state, bandId(band, 9), dynamic);
        if (solo.getToggleState())
            p.solo.store(band);
        syncFilterControls();
        repaint();
    }
    void syncFilterControls() {
        const auto band = p.settings(selected);
        const bool bell = band.type == surgical_eq::Type::bell;
        slope.setEnabled(!bell);
        dynamic.setEnabled(bell);
        knobs[1].setEnabled(bell);
        knobs[2].setEnabled(bell);
        for (int i = 3; i < 6; ++i)
            knobs[i].setEnabled(bell && band.dynamic);
    }
    void setBandValue(int band, int field, float value) {
        auto* parameter = p.state.getParameter(bandId(band, field));
        parameter->setValueNotifyingHost(parameter->convertTo0to1(value));
    }
    void applySkin() {
        skin = p.skin.load();
        skinMenu.setSelectedItemIndex(skin, dontSendNotification);
        knobLook.caps = &caps[skin];
        bandBypass.light = dynamic.light = solo.light = pre.light = colour();
        resized();
        repaint();
    }
    Colour colour() const { return Colour(accent[skin]); }
    Rectangle<float> box(Rectangle<float> local) const {
        const auto size = layouts[skin].size;
        return local.transformedBy(AffineTransform::scale(getWidth() / jmax(1.f, size.x),
                                                           (getHeight() - 37.f) / jmax(1.f, size.y))
                                       .translated(0.f, 37.f));
    }
    float xFor(Rectangle<float> graph, float hz) const {
        return graph.getX() + graph.getWidth() * std::log10(hz / 20.f) / 3.f;
    }
    Point<float> bandPoint(Rectangle<float> graph, const surgical_eq::Settings& setting) const {
        return {xFor(graph, float(setting.frequency)), graph.getCentreY() - float(setting.gain / 36.) * graph.getHeight()};
    }
    void drawGraph(Graphics& g, Rectangle<float> graph) {
        Graphics::ScopedSaveState save(g);
        g.reduceClipRegion(graph.toNearestInt());
        g.setColour(Colour(0xff10212a));
        g.fillRect(graph);
        g.setFont(FontOptions(11.f));
        for (const int hz : {20, 50, 100, 200, 500, 1000, 2000, 5000, 10000, 20000}) {
            const auto x = xFor(graph, float(hz));
            g.setColour(Colours::white.withAlpha(.18f));
            g.drawVerticalLine(roundToInt(x), graph.getY(), graph.getBottom());
            if (hz > 20 && hz < 20000) {
                g.setColour(Colours::white.withAlpha(.66f));
                g.drawText(hz < 1000 ? String(hz) : String(hz / 1000) + "k",
                    Rectangle<float>{x - 14, graph.getBottom() - 13, 28, 12}, Justification::centred);
            }
        }
        for (int db = -18; db <= 18; db += 6) {
            const auto y = graph.getCentreY() - float(db) * graph.getHeight() / 36.f;
            g.setColour(Colours::white.withAlpha(db == 0 ? .4f : .18f));
            g.drawHorizontalLine(roundToInt(y), graph.getX(), graph.getRight());
            g.setColour(Colours::white.withAlpha(.66f));
            const auto labelY = jlimit(graph.getY() + 1, graph.getBottom() - 14, y + 1);
            g.drawText(String(db), Rectangle<float>{graph.getX() + 2, labelY, 23, 12}, Justification::centredLeft);
        }
        g.drawText("20 Hz", Rectangle<float>{graph.getX() + 25, graph.getBottom() - 13, 36, 12}, Justification::centredLeft);
        g.drawText("20 kHz", Rectangle<float>{graph.getRight() - 50, graph.getBottom() - 13, 48, 12}, Justification::centredRight);
        std::array<surgical_eq::Settings, count> settings;
        std::array<std::array<surgical_eq::Coefficients, 8>, count> filters;
        std::array<int, count> sections{};
        const auto soloBand = p.solo.load();
        const double rate = p.rate.load();
        for (int i = 0; i < count; ++i) {
            settings[i] = p.settings(i);
            const auto& band = settings[i];
            if (!band.enabled || (soloBand >= 0 && soloBand != i))
                continue;
            sections[i] = band.type == surgical_eq::Type::bell ? 1 : band.sections;
            const auto gain = band.gain - p.reduction[i].load(std::memory_order_relaxed);
            for (int section = 0; section < sections[i]; ++section)
                filters[i][section] = surgical_eq::design(band.type, rate, band.frequency,
                                                          surgical_eq::sectionQ(band, section), gain);
        }
        Path response, spectrum;
        constexpr int points = 180;
        for (int x = 0; x <= points; ++x) {
            const double frequency = 20. * std::pow(1000., double(x) / points);
            if (frequency >= .499 * rate)
                break;
            const auto xPos = xFor(graph, float(frequency));
            double magnitude = 1.0;
            const auto radians = 2.0 * std::numbers::pi * frequency / rate;
            for (int index = 0; index < count; ++index)
                for (int section = 0; section < sections[index]; ++section)
                    magnitude *= filters[index][section].magnitude(radians);
            const auto db = jlimit(-18.0, 18.0, 20. * std::log10(std::max(magnitude, 1e-12)));
            const auto yPos = graph.getCentreY() - float(db / 36.) * graph.getHeight();
            const auto bin = jlimit(0, fftSize / 2 - 1, roundToInt(frequency / rate * fftSize));
            const auto specY = graph.getBottom() - graph.getHeight() * jlimit(0.f, 1.f, (spectrumDb[bin] + 90.f) / 90.f);
            if (x == 0) {
                response.startNewSubPath(xPos, yPos);
                spectrum.startNewSubPath(xPos, specY);
            } else {
                response.lineTo(xPos, yPos);
                spectrum.lineTo(xPos, specY);
            }
        }
        g.setColour(colour().withAlpha(.35f));
        g.strokePath(spectrum, PathStrokeType(1.f));
        g.setColour(colour());
        g.strokePath(response, PathStrokeType(2.f));
        for (int i = 0; i < count; ++i) {
            const auto position = bandPoint(graph, settings[i]);
            const auto marker = Rectangle<float>{16, 16}.withCentre(position);
            g.setColour(i == selected ? colour() : Colour(0xff1a3342));
            g.fillEllipse(marker);
            g.setColour(i == selected ? Colour(0xff10212a) : colour());
            g.drawText(String(i + 1), marker, Justification::centred);
        }
    }
    void drawMeter(Graphics& g, Rectangle<float> meter, Rectangle<float> readout, int pair) {
        g.setColour(Colour(0xff101718));
        g.fillRoundedRectangle(meter, 2.f);
        g.fillRoundedRectangle(readout, 2.f);
        float display = -60.f;
        for (int ch = 0; ch < 2; ++ch) {
            const auto level = Decibels::gainToDecibels(p.peak[2 * pair + ch].load(), -60.f);
            display = std::max(display, level);
            constexpr int segments = 25;
            const auto strip = meter.getWidth() * .35f;
            const auto height = meter.getHeight() / segments;
            for (int s = 0; s < segments; ++s) {
                const auto db = -60.f + 66.f * (s + 1.f) / segments;
                g.setColour(colour().withAlpha(level >= db ? .92f : .14f));
                g.fillRect(meter.getX() + .13f * meter.getWidth() + ch * strip, meter.getBottom() - height * (s + 1),
                           strip - 1.f, jmax(1.f, height - 1.f));
            }
        }
        g.setColour(colour());
        g.setFont(FontOptions(11.f));
        g.drawText(String(display, 1) + " dB", readout, Justification::centred);
    }
    void timerCallback() override {
        if (!isShowing()) return;
        if (skin != p.skin.load())
            applySkin();
        pre.setToggleState(p.pre.load(), dontSendNotification);
        syncFilterControls();
        if (p.popSpectrum(fftData.data())) {
            window.multiplyWithWindowingTable(fftData.data(), fftSize);
            fft.performFrequencyOnlyForwardTransform(fftData.data());
            for (int i = 0; i < fftSize / 2; ++i) {
                const auto level = Decibels::gainToDecibels(fftData[i] / (fftSize * .5f), -90.f);
                spectrumDb[i] = std::max(level, spectrumDb[i] - 3.f);
            }
        }
        repaint();
    }
    Processor& p;
    int skin = 0, selected = 0, dragging = -1;
    std::array<Layout, 4> layouts{};
    std::array<Image, 4> panels{};
    std::array<std::array<Image, 6>, 4> caps;
    std::array<std::array<Image, count>, 4> leds;
    Image logo;
    KnobLook knobLook;
    std::array<Slider, 6> knobs;
    std::array<LampButton, count> lamps;
    ComboBox skinMenu, type, slope;
    Indicator bandBypass, dynamic, solo, pre;
    ToggleButton bypass{"BYPASS"};
    std::array<std::unique_ptr<SliderAttachment>, 6> knobAttachments;
    std::unique_ptr<ComboAttachment> typeAttachment, slopeAttachment;
    std::unique_ptr<ButtonAttachment> bypassAttachment, bandBypassAttachment, dynamicAttachment;
    dsp::FFT fft{11};
    dsp::WindowingFunction<float> window{fftSize, dsp::WindowingFunction<float>::hann, false};
    std::array<float, fftSize * 2> fftData{};
    std::array<float, fftSize / 2> spectrumDb = [] { std::array<float, fftSize / 2> db; db.fill(-90.f); return db; }();
};

AudioProcessorEditor* Processor::createEditor() { return new Editor(*this); }
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new Processor; }
