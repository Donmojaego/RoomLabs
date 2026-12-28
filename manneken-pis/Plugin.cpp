#include "../roomlabs-studio/Interface.h"
#include "../roomlabs-studio/Sound.h"
#include "Presets.h"
#include "RLLicense.h"
#include "../common/brand/RoomLabsBadge.h"
#include <array>
#include <atomic>
#include <cmath>
#include <vector>

namespace {
using namespace studio;

struct Def { const char* id; const char* name; float min, max, def, step; };
// Identifiants 0..15 figés pour compatibilité descendante ; 16..26 étendent la synthèse & l'arpège.
constexpr std::array definitions {
    Def{"oscA","Oscillator A",0,4,1,1},         Def{"oscB","Oscillator B",0,4,4,1},
    Def{"fm","FM",0,1,.14f,.001f},              Def{"cut","Filter",0,1,.52f,.001f},
    Def{"mix","Mix A/B",0,1,.48f,.001f},        Def{"fx","FX",0,1,.32f,.001f},
    Def{"motion","Motion",0,1,.31f,.001f},      Def{"level","Output",0,1,.74f,.001f},
    Def{"spread","Unison Spread",0,1,.20f,.001f}, Def{"attack","Attack",.002f,2,.014f,.001f},
    Def{"decay","Decay",.02f,2.4f,.30f,.001f},  Def{"sustain","Sustain",0,1,.73f,.001f},
    Def{"release","Release",.012f,3.8f,.59f,.001f}, Def{"sub","Sub",0,1,.21f,.001f},
    Def{"cutMode","Filter mode",0,2,0,1},       Def{"sync","LFO sync",0,2,0,1},
    Def{"reso","Resonance",0,.95f,.32f,.001f},  Def{"emotion","Emotion",0,4,0,1},
    Def{"chorus","Chorus",0,1,.31f,.001f},      Def{"delay","Delay",0,1,.19f,.001f},
    Def{"morph","Morph",0,1,0,.001f},           Def{"noise","Noise",0,.4f,0,.001f},
    Def{"glide","Glide",0,.2f,0,.001f},         Def{"modFilter","LFO > Filter",0,1,.22f,.001f},
    Def{"modPitch","LFO > Pitch",0,.4f,.02f,.001f}, Def{"arpMode","Arpeggiator",0,6,0,1},
    Def{"arpRate","Arp Rate",0,3,1,1}
};

constexpr std::array skins {"Fountain Core","Brussels Lab","Porcelain Flux"};
constexpr std::array skinShort {"Fountain","Lab","Porcelain"};
constexpr std::array waves {"Sine","Saw","Pulse","Triangle","Wavetable"};
constexpr std::array filters {"LP","BP","HP"};
constexpr std::array syncModes {"Free","Bar","Beat"};
constexpr std::array emotions {"Brussels","Bronze","Crystal","Fountain","Midnight"};
constexpr std::array arpNames {"Off","Up","Down","UpDown","OctUp","Fifth","Bounce"};
constexpr std::array arpDivNames {"1/8","1/16","1/8T","1/4"};
constexpr std::array<float, 4> arpBeats {0.5f, 0.25f, 1.0f / 3.0f, 1.0f};

juce::AudioProcessorValueTreeState::ParameterLayout makeLayout() {
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    for (size_t i = 0; i < definitions.size(); ++i) {
        const auto& d = definitions[i];
        juce::StringArray labels;
        if (i < 2) for (auto* n : waves) labels.add(n);
        else if (i == 14) for (auto* n : filters) labels.add(n);
        else if (i == 15) for (auto* n : syncModes) labels.add(n);
        else if (i == 17) for (auto* n : emotions) labels.add(n);
        else if (i == 25) for (auto* n : arpNames) labels.add(n);
        else if (i == 26) for (auto* n : arpDivNames) labels.add(n);

        if (!labels.isEmpty())
            layout.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{d.id, 1}, d.name, labels, int(d.def)));
        else
            layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{d.id, 1}, d.name,
                juce::NormalisableRange<float>(d.min, d.max, d.step), d.def));
    }
    return layout;
}

class Processor final : public juce::AudioProcessor {
public:
    Processor()
        : juce::AudioProcessor(BusesProperties().withOutput("Output", juce::AudioChannelSet::stereo(), true)),
          state(*this, nullptr, "MannekenPis", makeLayout()) {
        for (size_t i = 0; i < definitions.size(); ++i)
            values[i] = state.getRawParameterValue(definitions[i].id);
        resetLfoCurve(0);
    }

    const juce::String getName() const override { return "Manneken Pis Synth"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    bool hasEditor() const override { return true; }
    double getTailLengthSeconds() const override { return 6.0; }
    bool isBusesLayoutSupported(const BusesLayout& layout) const override {
        const auto out = layout.getMainOutputChannelSet();
        return out == juce::AudioChannelSet::mono() || out == juce::AudioChannelSet::stereo();
    }
    int getNumPrograms() override { return mps::kPresetCount; }
    int getCurrentProgram() override { return preset.load(); }
    void setCurrentProgram(int index) override { selectPreset(index); }
    const juce::String getProgramName(int index) override {
        const auto& all = mps::allPresets();
        if (index >= 0 && index < int(all.size()))
            return juce::String(mps::kCategoryNames[size_t(all[size_t(index)].category)]) + " - " + all[size_t(index)].name;
        return "Current";
    }
    void changeProgramName(int, const juce::String&) override {}

    void prepareToPlay(double rate, int) override {
        sampleRate = float(std::max(1000.0, rate));
        engine.prepare(sampleRate);
        arpPhase = 0; arpIndex = -1; arpDir = 1; activeArpNote = -1;
        heldCount = 0; customLfoPhase = 0;
    }
    void reset() override {
        engine.reset();
        arpPhase = 0; arpIndex = -1; arpDir = 1; activeArpNote = -1; heldCount = 0;
    }
    void releaseResources() override {}

    void resetLfoCurve(int style) {
        for (int i = 0; i < 16; ++i) {
            const float ph = float(i) / 16.0f;
            float v = 0.0f;
            if (style == 1) v = 1.0f - 4.0f * std::abs(ph - 0.5f);                     // Triangle
            else if (style == 2) v = 1.0f - 2.0f * ph;                                  // Ramp Down
            else if (style == 3) v = (i % 4 == 0 ? 0.9f : (i % 4 == 2 ? -0.8f : 0.15f));// Stepped
            else v = std::sin(2.0f * studio::soundPi * ph);                             // Sine
            lfoCurve[size_t(i)].store(std::clamp(v, -1.0f, 1.0f), std::memory_order_relaxed);
        }
    }

    void processBlock(juce::AudioBuffer<float>& out, juce::MidiBuffer& midi) override {
        juce::ScopedNoDenormals guard;
        out.clear();
        const int channels = out.getNumChannels();
        if (channels < 1 || !license.allowed()) return;

        float tempo = 120.0f;
        if (auto* clock = getPlayHead())
            if (const auto pos = clock->getPosition())
                tempo = std::clamp(float(pos->getBpm().orFallback(120.0)), 35.f, 300.f);

        const int emo = std::clamp(int(std::lround(read(17))), 0, 4);
        const int arpMode = std::clamp(int(std::lround(read(25))), 0, 6);
        const int arpDiv = std::clamp(int(std::lround(read(26))), 0, 3);
        const bool arpActive = (arpMode > 0);
        if (!arpActive && activeArpNote >= 0) {
            engine.noteOff(activeArpNote, arpChannel);
            activeArpNote = -1;
        }

        const float baseBody = std::clamp(0.46f + emo * 0.11f, 0.25f, 0.95f);
        const float syncVal = read(15);
        const float motion = read(6);
        const float baseRateHz = syncVal < 0.5f ? (0.14f + motion * 4.3f) : (tempo / 60.0f) * (syncVal < 1.5f ? 0.25f : 1.0f);
        const double stepSec = (60.0 / double(tempo)) * double(arpBeats[size_t(arpDiv)]);
        const double arpStepSamples = std::max(64.0, stepSec * double(sampleRate));

        ToneSettings cfg;
        cfg.a = int(std::lround(read(0))); cfg.b = int(std::lround(read(1)));
        cfg.fm = read(2);
        const float baseCut = read(3);
        cfg.blend = read(4); cfg.space = read(5);
        cfg.motion = motion; cfg.level = read(7); cfg.detune = read(8) * 34.0f;
        cfg.attack = read(9); cfg.decay = read(10); cfg.sustain = read(11); cfg.release = read(12);
        cfg.sub = read(13); cfg.filter = int(std::lround(read(14))); cfg.lfo = int(std::lround(syncVal));
        cfg.resonance = read(16); cfg.body = baseBody;
        cfg.chorus = read(18); cfg.delay = read(19);
        const float baseMorph = read(20);
        cfg.noise = read(21); cfg.glide = read(22);
        cfg.modFilter = read(23); cfg.modPitch = read(24);

        auto it = midi.begin();
        float result = 0.0f;
        const int numSamples = out.getNumSamples();

        for (int i = 0; i < numSamples; ++i) {
            while (it != midi.end() && (*it).samplePosition <= i) {
                const auto data = *it++;
                if (data.numBytes > 3) continue;
                const auto m = data.getMessage();
                const int ch = m.getChannel();
                if (m.isNoteOn()) {
                    const int nn = m.getNoteNumber();
                    const float vel = m.getFloatVelocity();
                    if (arpActive) {
                        addHeld(nn, ch, vel);
                    } else {
                        engine.noteOn(nn, ch, vel);
                    }
                } else if (m.isNoteOff()) {
                    const int nn = m.getNoteNumber();
                    if (arpActive) removeHeld(nn);
                    else engine.noteOff(nn, ch);
                } else if (m.isSustainPedalOn() || m.isSustainPedalOff()) {
                    engine.sustain(ch, m.isSustainPedalOn());
                } else if (m.isAllNotesOff() || m.isAllSoundOff()) {
                    heldCount = 0; activeArpNote = -1;
                    engine.allOff(ch, m.isAllSoundOff());
                } else if (m.isPitchWheel()) {
                    engine.bend(ch, (m.getPitchWheelValue() - 8192) / 8192.0f);
                } else if (m.isChannelPressure()) {
                    engine.pressure(ch, m.getChannelPressureValue() / 127.0f);
                }
            }

            if (arpActive) {
                if (heldCount > 0) {
                    const double before = arpPhase;
                    arpPhase += 1.0 / arpStepSamples;
                    if (before < 0.72 && arpPhase >= 0.72 && activeArpNote >= 0) {
                        engine.noteOff(activeArpNote, arpChannel);
                        activeArpNote = -1;
                    }
                    if (arpPhase >= 1.0 || activeArpNote < 0 && before == 0.0) {
                        if (arpPhase >= 1.0) arpPhase -= std::floor(arpPhase);
                        triggerArpStep(arpMode);
                    }
                } else if (activeArpNote >= 0) {
                    engine.noteOff(activeArpNote, arpChannel);
                    activeArpNote = -1;
                    arpPhase = 0.0;
                }
            }

            if ((i & 31) == 0) {
                customLfoPhase = std::fmod(customLfoPhase + baseRateHz * 32.0f / sampleRate, 1.0f);
                const float fIdx = customLfoPhase * 16.0f;
                const int i0 = int(fIdx) & 15;
                const int i1 = (i0 + 1) & 15;
                const float lfoVal = std::lerp(lfoCurve[size_t(i0)].load(std::memory_order_relaxed),
                                               lfoCurve[size_t(i1)].load(std::memory_order_relaxed),
                                               fIdx - std::floor(fIdx));
                cfg.tone = std::clamp(baseCut + lfoVal * cfg.modFilter * 0.24f * (0.25f + motion), 0.02f, 1.0f);
                cfg.morph = std::clamp(baseMorph + (0.5f + 0.5f * lfoVal) * (0.18f + emo * 0.06f) * motion, 0.0f, 1.0f);
                engine.configure(cfg, tempo);
            }

            const auto v = engine.tick();
            if (channels == 1) out.setSample(0, i, (v[0] + v[1]) * 0.5f);
            else { out.setSample(0, i, v[0]); out.setSample(1, i, v[1]); }
            result = std::max({result, std::abs(v[0]), std::abs(v[1])});
        }
        energy.store(std::max(result, energy.load(std::memory_order_relaxed) * std::exp(-numSamples / (sampleRate * 0.21f))),
                     std::memory_order_relaxed);
        midi.clear();
    }

    float read(int i) const { return values[size_t(i)]->load(std::memory_order_relaxed); }

    void set(int i, float v) {
        if (i < 0 || i >= int(definitions.size())) return;
        if (auto* parameter = state.getParameter(definitions[size_t(i)].id)) {
            parameter->beginChangeGesture();
            parameter->setValueNotifyingHost(parameter->convertTo0to1(v));
            parameter->endChangeGesture();
        }
    }

    void selectPreset(int i) {
        const auto& all = mps::allPresets();
        if (i < 0 || i >= int(all.size())) return;
        const auto& p = all[size_t(i)];
        set(0, float(p.oscA));      set(1, float(p.oscB));
        set(2, p.fm);               set(3, p.cut);
        set(4, p.mix);              set(5, p.fx);
        set(6, p.motion);           set(7, p.level);
        set(8, p.spread);           set(9, p.attack);
        set(10, p.decay);           set(11, p.sustain);
        set(12, p.release);         set(13, p.sub);
        set(14, float(p.cutMode));  set(15, float(p.sync));
        set(16, p.resonance);       set(17, float(p.category == mps::CatPads ? 3 : (p.category == mps::CatLeads ? 1 : (p.category == mps::CatArps ? 2 : 0))));
        set(18, p.chorus);          set(19, p.delay);
        set(20, p.morph);           set(21, p.noise);
        set(22, p.glide);           set(23, p.modFilter);
        set(24, p.modPitch);
        set(25, float(p.arpMode >= 0 ? (p.arpMode + 1) : 0));
        set(26, float(p.arpRateDiv));
        resetLfoCurve(p.category == mps::CatArps ? 3 : (p.category == mps::CatLeads ? 2 : (p.category == mps::CatPads ? 1 : 0)));
        preset.store(i, std::memory_order_relaxed);
    }

    void getStateInformation(juce::MemoryBlock& b) override {
        auto tree = state.copyState();
        tree.setProperty("skin", skin.load(), nullptr);
        tree.setProperty("preset", preset.load(), nullptr);
        juce::String lfoStr;
        for (int i = 0; i < 16; ++i) {
            if (i > 0) lfoStr << ",";
            lfoStr << juce::String(lfoCurve[size_t(i)].load(std::memory_order_relaxed), 3);
        }
        tree.setProperty("lfoCurve", lfoStr, nullptr);
        if (auto xml = tree.createXml()) copyXmlToBinary(*xml, b);
    }

    void setStateInformation(const void* data, int n) override {
        if (auto xml = getXmlFromBinary(data, n); xml && xml->hasTagName(state.state.getType())) {
            auto tree = juce::ValueTree::fromXml(*xml);
            skin.store(juce::jlimit(0, 2, int(tree.getProperty("skin", 0))));
            preset.store(juce::jlimit(0, mps::kPresetCount - 1, int(tree.getProperty("preset", 0))));
            const auto lfoStr = tree.getProperty("lfoCurve", "").toString();
            if (lfoStr.isNotEmpty()) {
                auto parts = juce::StringArray::fromTokens(lfoStr, ",", "");
                for (int i = 0; i < 16 && i < parts.size(); ++i)
                    lfoCurve[size_t(i)].store(std::clamp(parts[i].getFloatValue(), -1.0f, 1.0f), std::memory_order_relaxed);
            }
            state.replaceState(tree);
        }
    }

    juce::AudioProcessorEditor* createEditor() override;
    float oscillator(int i, float phase) const { return engine.displayWave(int(std::lround(read(i))), phase); }

    juce::AudioProcessorValueTreeState state;
    rl::License license;
    std::atomic<int> skin{0}, preset{0};
    std::atomic<float> energy{0.0f};
    std::array<std::atomic<float>, 16> lfoCurve{};

private:
    void addHeld(int note, int ch, float vel) {
        for (int k = 0; k < heldCount; ++k) if (heldNotes[size_t(k)] == note) { heldVels[size_t(k)] = vel; return; }
        if (heldCount < 16) {
            heldNotes[size_t(heldCount)] = note;
            heldVels[size_t(heldCount)] = vel;
            arpChannel = ch;
            ++heldCount;
            if (heldCount == 1 && activeArpNote < 0) {
                arpPhase = 0.0; arpIndex = -1; arpDir = 1;
                triggerArpStep(std::clamp(int(std::lround(read(25))), 1, 6));
            }
        }
    }
    void removeHeld(int note) {
        int w = 0;
        for (int k = 0; k < heldCount; ++k) {
            if (heldNotes[size_t(k)] != note) { heldNotes[size_t(w)] = heldNotes[size_t(k)]; heldVels[size_t(w)] = heldVels[size_t(k)]; ++w; }
        }
        heldCount = w;
        if (heldCount == 0 && activeArpNote >= 0) {
            engine.noteOff(activeArpNote, arpChannel);
            activeArpNote = -1;
            arpPhase = 0.0;
        }
    }
    void triggerArpStep(int mode) {
        if (heldCount <= 0) return;
        std::array<int, 32> seq{}; int len = 0;
        std::array<int, 16> sorted = heldNotes;
        std::sort(sorted.begin(), sorted.begin() + heldCount);
        for (int k = 0; k < heldCount && len < 30; ++k) seq[size_t(len++)] = sorted[size_t(k)];
        if (mode == 4) { // OctUp
            for (int k = 0; k < heldCount && len < 30; ++k) seq[size_t(len++)] = std::min(127, sorted[size_t(k)] + 12);
        } else if (mode == 5) { // Fifth
            for (int k = 0; k < heldCount && len < 30; ++k) seq[size_t(len++)] = std::min(127, sorted[size_t(k)] + 7);
        }
        if (len == 0) return;
        if (mode == 2) { // Down
            arpIndex = arpIndex <= 0 ? len - 1 : arpIndex - 1;
        } else if (mode == 3 || mode == 6) { // UpDown / Bounce
            if (len == 1) arpIndex = 0;
            else {
                if (arpIndex < 0) { arpIndex = 0; arpDir = 1; }
                else {
                    if (arpIndex + arpDir >= len || arpIndex + arpDir < 0) arpDir = -arpDir;
                    arpIndex = std::clamp(arpIndex + arpDir, 0, len - 1);
                }
            }
        } else {
            arpIndex = (arpIndex + 1) % len;
        }
        if (activeArpNote >= 0) engine.noteOff(activeArpNote, arpChannel);
        const int target = seq[size_t(std::clamp(arpIndex, 0, len - 1))];
        engine.noteOn(target, arpChannel, heldVels[0]);
        activeArpNote = target;
    }

    std::array<std::atomic<float>*, definitions.size()> values{};
    Synth engine;
    float sampleRate = 48000.0f, customLfoPhase = 0.0f;
    std::array<int, 16> heldNotes{};
    std::array<float, 16> heldVels{};
    int heldCount = 0, arpIndex = -1, arpDir = 1, activeArpNote = -1, arpChannel = 1;
    double arpPhase = 0.0;
};

struct SkinRects {
    Rectangle<float> flagL, flagR;
    Rectangle<float> oscA, oscB;
    Rectangle<float> fm, lfo, mode;
    Rectangle<float> uni, env, fx;
    Rectangle<float> filter;
    Rectangle<float> presetBar, gearBtn;
    std::array<float, 8> knobX;
    int knobCount;
    float knobY;
};

const std::array<SkinRects, 3> kLayout {{
    // 0 : Fountain Core (Pierre & Bronze) — 7 emplacements de potards en bas + drapeaux gauche MIX & droite OUT
    {
        {69, 92, 50, 48}, {357, 92, 50, 48},
        {42, 174, 76, 74}, {357, 174, 77, 74},
        {42, 290, 64, 40}, {42, 357, 64, 40}, {42, 418, 64, 41},
        {368, 290, 64, 40}, {369, 357, 65, 39}, {369, 418, 65, 41},
        {173, 382, 130, 71},
        {35, 559, 358, 29}, {410, 556, 36, 34},
        {57.f, 117.f, 176.5f, 236.f, 295.5f, 355.f, 414.5f, 0.f}, 7, 506.f
    },
    // 1 : Brussels Lab (Acier brossé & Cyan) — 8 potards + 2 drapeaux acier
    {
        {41, 74, 56, 62}, {380, 72, 56, 64},
        {34, 174, 77, 74}, {365, 171, 78, 76},
        {34, 288, 66, 41}, {34, 355, 64, 40}, {35, 416, 65, 41},
        {376, 287, 67, 42}, {378, 356, 65, 39}, {377, 416, 65, 41},
        {170, 382, 135, 64},
        {32, 558, 371, 29}, {414, 556, 34, 34},
        {46.f, 100.5f, 155.f, 209.5f, 264.f, 318.5f, 373.f, 427.5f}, 8, 504.f
    },
    // 2 : Porcelain Flux (Porcelaine ivoire & Bleu de Delft) — 8 potards + 2 drapeaux porcelaine
    {
        {50, 99, 44, 40}, {381, 99, 44, 40},
        {28, 155, 75, 78}, {372, 155, 75, 78},
        {28, 275, 64, 41}, {28, 344, 61, 41}, {28, 408, 63, 45},
        {382, 275, 66, 41}, {385, 344, 62, 41}, {385, 408, 62, 45},
        {161, 372, 154, 77},
        {38, 558, 361, 30}, {414, 556, 34, 34},
        {50.0f, 104.0f, 158.0f, 211.0f, 264.0f, 316.5f, 370.5f, 424.5f}, 8, 502.f
    }
}};

class PanelLook final : public juce::LookAndFeel_V4 {
public:
    int theme = 0;
    void drawRotarySlider(Graphics& g, int x, int y, int w, int h, float pos, float lo, float hi, juce::Slider&) override {
        const auto center = juce::Point<float>(x + w * 0.5f, y + h * 0.5f);
        const float radius = std::min(w, h) * 0.42f;
        const auto cap = Rectangle<float>(radius * 2.0f, radius * 2.0f).withCentre(center);

        Colour bodyA, bodyB, rim, ptr;
        if (theme == 0) { // Bronze doré sculpté
            bodyA = Colour(0xffe0b26a); bodyB = Colour(0xff593b18); rim = Colour(0xffffe2a8); ptr = Colour(0xff1e1208);
        } else if (theme == 1) { // Acier usiné + lueur cyan
            bodyA = Colour(0xffb4c4ce); bodyB = Colour(0xff2c363e); rim = Colour(0xff58e2ff); ptr = Colour(0xff0b1922);
        } else { // Porcelaine ivoire & or de Delft
            bodyA = Colour(0xfff7f2e8); bodyB = Colour(0xffc9bea9); rim = Colour(0xff255aa8); ptr = Colour(0xff17376b);
        }
        g.setColour(Colour(0xaa0b0d11));
        g.fillEllipse(cap.translated(0, 1.5f).expanded(1.5f));
        g.setGradientFill(juce::ColourGradient(bodyA, cap.getTopLeft(), bodyB, cap.getBottomRight(), false));
        g.fillEllipse(cap);

        // Bague intérieure discrète et repère rotatif
        g.setColour(rim.withAlpha(0.78f));
        g.drawEllipse(cap, 1.3f);

        // Arc de valeur subtil autour du bouton
        const float angle = juce::jmap(pos, lo, hi);
        juce::Path arc;
        arc.addCentredArc(center.x, center.y, radius + 2.4f, radius + 2.4f, 0.0f, lo, angle, true);
        g.setColour(theme == 2 ? Colour(0xff1f68cf) : Colour(0xff52dcff));
        g.strokePath(arc, juce::PathStrokeType(1.7f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        const auto arm = juce::Point<float>(std::sin(angle), -std::cos(angle)) * radius;
        g.setColour(ptr);
        g.drawLine({center + arm * 0.32f, center + arm * 0.86f}, 2.2f);
    }
};

class Editor final : public LabEditor, private juce::Timer {
public:
    explicit Editor(Processor& processor) : LabEditor(processor, 475.0f / 619.0f), p(processor) {
        design(475.0f, 619.0f);
        for (int i = 0; i < 3; ++i) images[size_t(i)] = asset("panel", i);

        for (size_t i = 0; i < definitions.size(); ++i) {
            auto& c = controls[i]; const auto& d = definitions[i];
            c.setName(d.name); c.setTooltip(d.name);
            c.setLookAndFeel(&look); c.setSliderStyle(juce::Slider::RotaryVerticalDrag);
            c.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
            c.setPopupDisplayEnabled(true, true, this);
            addChildComponent(c);
            attach[i] = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(p.state, d.id, c);
            c.setDoubleClickReturnValue(true, d.def);
        }
        addChildComponent(license);
        license.setVisible(RL_LICENSING != 0);
        license.onClick = [this] { p.license.showPanel(*this); };
        p.license.start();

        // Fenêtre d'ouverture compacte sans bande noire inutile
        const auto* screen = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay();
        const auto area = screen ? screen->userArea : juce::Rectangle<int>(0, 0, 1280, 800);
        const int maxH = juce::jmin(560, juce::roundToInt(area.getHeight() * 0.72f));
        const int openW = juce::jlimit(340, 430, juce::roundToInt(maxH * (475.0f / 619.0f)));
        setResizeLimits(320, 417, 950, 1238);
        setSize(openW, juce::roundToInt(openW * (619.0f / 475.0f)));

        displaySkin = p.skin.load();
        look.theme = displaySkin;
        resized();
        startTimerHz(30);
    }

    ~Editor() override {
        stopTimer();
        p.license.closePanel();
        for (auto& c : controls) c.setLookAndFeel(nullptr);
    }

    void visibilityChanged() override {
        if (isShowing()) { if (!isTimerRunning()) startTimerHz(30); }
        else stopTimer();
    }

    void resized() override {
        const int s = std::clamp(p.skin.load(), 0, 2);
        const auto& L = kLayout[size_t(s)];
        const bool showBottom = !browserOpen;
        const float ks = (s == 2) ? 33.0f : 36.0f;
        for (size_t i = 0; i < 8; ++i) {
            const bool onPanel = showBottom && (int(i) < L.knobCount);
            controls[i].setVisible(onPanel);
            if (onPanel)
                place(controls[i], L.knobX[i] - ks * 0.5f, L.knobY + (s == 2 ? 1.5f : 0.f), ks, ks);
        }
        place(license, 188, 72, 99, 17);
        for (size_t i = 8; i < controls.size(); ++i) {
            controls[i].setVisible(advanced);
            const int n = int(i) - 8;
            place(controls[i], 80.f + (n % 5) * 63.f, 200.f + (n / 5) * 56.f, 40.f, 38.f);
        }
    }

    void paint(Graphics& g) override {
        const int s = std::clamp(p.skin.load(), 0, 2);
        const auto& L = kLayout[size_t(s)];
        const bool white = (s == 2);
        const Colour ink = white ? Colour(0xff14345c) : (s == 0 ? Colour(0xffffdfa8) : Colour(0xffe6f4ff));
        const Colour aqua{0xff54ddff};
        const Colour screenInk{0xffe8f6ff};

        // Fond raccord ajusté exactement au contour du panneau (aucune bande noire vide)
        g.fillAll(white ? Colour(0xffebe6dc) : (s == 0 ? Colour(0xff231b14) : Colour(0xff14181e)));
        g.setImageResamplingQuality(Graphics::highResamplingQuality);
        g.drawImage(images[size_t(s)], getLocalBounds().toFloat(), juce::RectanglePlacement::stretchToFit);

        // Titre sculpté / hiérarchisé par design
        const float titleY = (s == 1) ? 20.f : (s == 2 ? 26.f : 19.f);
        if (s == 0) {
            write(g, "MANNEKEN PIS", at(118, titleY, 240, 26), font(21), Colour(0xffffd88a));
            write(g, "ROOM LABS SYNTH", at(138, titleY + 23, 200, 14), font(9.5f), Colour(0xffe3b566));
        } else if (s == 1) {
            write(g, "MANNEKEN PIS", at(118, titleY, 240, 24), font(20), Colour(0xffe4f5ff));
            write(g, "BRUSSELS LAB SYNTH", at(130, titleY + 22, 216, 13), font(9.5f), aqua);
        } else {
            write(g, "MANNEKEN PIS", at(118, titleY, 240, 25), font(20), Colour(0xff153f75));
            write(g, "PORCELAIN WAVETABLE", at(126, titleY + 23, 224, 13), font(9.5f), Colour(0xff2c63ab));
        }

        // Deux drapeaux belges fonctionnels (gauche = MIX, droite = OUT) sur TOUS les 3 layouts
        paintFlagControl(g, L.flagL, "MIX", p.read(4), hoverZone == Zone::FlagMix, s);
        paintFlagControl(g, L.flagR, "OUT", p.read(7), hoverZone == Zone::FlagOut, s);

        // Oscilloscopes Osc A & Osc B (cliquables pour défiler l'onde, glissables à droite pour Sub / Mix)
        paintOsc(g, L.oscA, 0, aqua, hoverZone == Zone::OscA);
        paintOsc(g, L.oscB, 1, s == 1 ? Colour(0xffb87cff) : aqua, hoverZone == Zone::OscB);

        // Case FM (glisser vertical pour %)
        paintValueBox(g, L.fm, "FM", juce::String(int(std::lround(p.read(2) * 100))) + " %",
                      p.read(2), aqua, screenInk, hoverZone == Zone::Fm);

        // Case LFO interactive (mode sync haut gauche + vitesse % haut droit + courbe LFO dessinable bas)
        paintLfoBox(g, L.lfo, aqua, screenInk, hoverZone == Zone::Lfo);

        // Case MODE / EMOTION (clic change mode, glisser vertical règle Morph %)
        const int emoIdx = std::clamp(int(std::lround(p.read(17))), 0, 4);
        paintModeBox(g, L.mode, emotions[size_t(emoIdx)],
                     juce::String(int(std::lround(p.read(20) * 100))) + " %",
                     p.read(20), aqua, screenInk, hoverZone == Zone::Mode);

        // Case UNISON (glisser vertical ct)
        paintValueBox(g, L.uni, "UNISON", juce::String(int(std::lround(p.read(8) * 34))) + " ct",
                      p.read(8), aqua, screenInk, hoverZone == Zone::Unison);

        // Case ENV interactive (courbe ADSR éditable + release en s)
        paintEnvBox(g, L.env, aqua, screenInk, hoverZone == Zone::Env);

        // Case FX (glisser vertical %)
        paintValueBox(g, L.fx, "FX", juce::String(int(std::lround(p.read(5) * 100))) + " %",
                      p.read(5), aqua, screenInk, hoverZone == Zone::Fx);

        // Écran central FILTER interactif (clic mode LP/BP/HP + courbe glissable X=cutoff Y=reso)
        paintFilterBox(g, L.filter, aqua, screenInk, hoverZone == Zone::Filter);

        // Jet d'eau lumineux animé pendant le jeu
        if (heat > 0.003f) {
            for (int j = 0; j < 11; ++j) {
                const float f = std::fmod(phase + j * 0.098f, 1.0f);
                const float x = 237.0f + 43.0f * std::sin(f * 1.56f);
                const float y = (white ? 185.0f : 200.0f) + f * 123.0f;
                const auto p0 = at(x, y, 0, 0).getPosition();
                const float r = font(1.7f + heat * 8.5f);
                g.setGradientFill(juce::ColourGradient(aqua.withAlpha(heat * 0.82f), p0, aqua.withAlpha(0.f), p0.translated(r * 2.f, 0), true));
                g.fillEllipse(Rectangle<float>(r * 3.f, r * 3.f).withCentre(p0));
            }
        }

        // Étiquettes des potards du bas
        constexpr std::array<const char*, 8> shortNames {"OSC A","OSC B","FM","FILTER","MIX","FX","MOTION","OUT"};
        for (int i = 0; i < L.knobCount; ++i) {
            const auto b = controls[size_t(i)].getBounds().toFloat();
            write(g, shortNames[size_t(i)], b.withY(b.getBottom() - 2).withHeight(font(12)).expanded(font(7), 0), font(9.2f), ink);
        }

        // Navigateur de presets sculpté dans l'encoche du bas + skin + engrenage
        paintPresetBar(g, L.presetBar, L.gearBtn, s, aqua);
        rl::paintBadge(g, at(375, 597, 86, 11), ink.withAlpha(0.7f), BinaryData::rl_eprouvette_mask_png, BinaryData::rl_eprouvette_mask_pngSize);

        // Superposition optionnelle : Tiroir Réglages avancés OU Navigateur 240 presets
        if (advanced) paintAdvancedOverlay(g, s, aqua);
        if (browserOpen) paintBrowserOverlay(g, s, aqua);
    }

    void mouseMove(const juce::MouseEvent& e) override {
        const auto pt = toDesign(e.position);
        const auto next = hitTestDesign(pt);
        if (next != hoverZone) {
            hoverZone = next;
            setMouseCursor(cursorFor(next));
            repaint();
        }
    }

    void mouseDown(const juce::MouseEvent& e) override {
        const auto pt = toDesign(e.position);
        if (browserOpen) { handleBrowserClick(pt); return; }

        const int s = std::clamp(p.skin.load(), 0, 2);
        const auto& L = kLayout[size_t(s)];

        if (L.gearBtn.contains(pt)) {
            advanced = !advanced; resized(); repaint(); return;
        }
        if (advanced && !at(56, 168, 363, 290).contains(pt) && !L.gearBtn.contains(pt)) {
            advanced = false; resized(); repaint();
        }

        // Barre du bas : [◀] [Preset] [▶] [Skin]
        if (L.presetBar.contains(pt)) {
            const float x = pt.x - L.presetBar.getX(), w = L.presetBar.getWidth();
            const int cur = p.preset.load();
            if (x < 28.f) {
                p.selectPreset((cur - 1 + mps::kPresetCount) % mps::kPresetCount);
            } else if (x > w - 82.f) {
                const int nextSkin = (s + 1) % 3;
                p.skin.store(nextSkin);
                displaySkin = nextSkin; look.theme = nextSkin; resized();
            } else if (x > w - 110.f) {
                p.selectPreset((cur + 1) % mps::kPresetCount);
            } else {
                browserCat = mps::allPresets()[size_t(std::clamp(cur, 0, mps::kPresetCount - 1))].category;
                browserScroll = 0;
                browserOpen = true;
                resized();
            }
            repaint();
            return;
        }

        activeDrag = DragTarget::None;
        dragStartDesign = pt;

        if (L.flagL.expanded(4, 10).contains(pt)) {
            activeDrag = DragTarget::FlagMix; dragStartVal = p.read(4); beginParamGesture(4);
        } else if (L.flagR.expanded(4, 10).contains(pt)) {
            activeDrag = DragTarget::FlagOut; dragStartVal = p.read(7); beginParamGesture(7);
        } else if (L.oscA.contains(pt)) {
            if (pt.x > L.oscA.getRight() - 16.f) { activeDrag = DragTarget::Sub; dragStartVal = p.read(13); beginParamGesture(13); }
            else { p.set(0, float((int(std::lround(p.read(0))) + 1) % 5)); }
        } else if (L.oscB.contains(pt)) {
            if (pt.x > L.oscB.getRight() - 16.f) { activeDrag = DragTarget::MixOsc; dragStartVal = p.read(4); beginParamGesture(4); }
            else { p.set(1, float((int(std::lround(p.read(1))) + 1) % 5)); }
        } else if (L.fm.contains(pt)) {
            activeDrag = DragTarget::Fm; dragStartVal = p.read(2); beginParamGesture(2);
        } else if (L.lfo.contains(pt)) {
            const float relY = pt.y - L.lfo.getY();
            if (relY < L.lfo.getHeight() * 0.45f) {
                if (pt.x < L.lfo.getCentreX()) { p.set(15, float((int(std::lround(p.read(15))) + 1) % 3)); }
                else { activeDrag = DragTarget::LfoRate; dragStartVal = p.read(6); beginParamGesture(6); }
            } else {
                activeDrag = DragTarget::LfoDraw;
                paintLfoCurveAt(pt, L.lfo);
            }
        } else if (L.mode.contains(pt)) {
            if (pt.y < L.mode.getCentreY()) {
                p.set(17, float((int(std::lround(p.read(17))) + 1) % 5));
            } else {
                activeDrag = DragTarget::ModeMorph; dragStartVal = p.read(20); beginParamGesture(20);
            }
        } else if (L.uni.contains(pt)) {
            activeDrag = DragTarget::Unison; dragStartVal = p.read(8); beginParamGesture(8);
        } else if (L.env.contains(pt)) {
            const float relY = pt.y - L.env.getY(), relX = (pt.x - L.env.getX()) / L.env.getWidth();
            if (relY < L.env.getHeight() * 0.42f && relX > 0.45f) {
                activeDrag = DragTarget::EnvRelVal; dragStartVal = p.read(12); beginParamGesture(12);
            } else {
                // Sélection du point ADSR le plus proche : <0.35 Attack, 0.35..0.72 Decay/Sustain, >0.72 Release
                if (relX < 0.35f) { activeDrag = DragTarget::EnvA; dragStartVal = p.read(9); beginParamGesture(9); }
                else if (relX < 0.72f) { activeDrag = DragTarget::EnvDS; dragStartVal = p.read(10); dragStartVal2 = p.read(11); beginParamGesture(10); beginParamGesture(11); }
                else { activeDrag = DragTarget::EnvRelVal; dragStartVal = p.read(12); beginParamGesture(12); }
            }
        } else if (L.fx.contains(pt)) {
            activeDrag = DragTarget::Fx; dragStartVal = p.read(5); beginParamGesture(5);
        } else if (L.filter.contains(pt)) {
            if (pt.y < L.filter.getY() + 20.f) {
                p.set(14, float((int(std::lround(p.read(14))) + 1) % 3));
            } else {
                activeDrag = DragTarget::FilterXY;
                applyFilterAt(pt, L.filter);
            }
        }
        repaint();
    }

    void mouseDrag(const juce::MouseEvent& e) override {
        if (activeDrag == DragTarget::None) return;
        const auto pt = toDesign(e.position);
        const float dy = dragStartDesign.y - pt.y;
        const float scale = e.mods.isShiftDown() ? 0.002f : 0.007f;
        const int s = std::clamp(p.skin.load(), 0, 2);
        const auto& L = kLayout[size_t(s)];

        switch (activeDrag) {
            case DragTarget::FlagMix:
            case DragTarget::MixOsc:  setInGesture(4, std::clamp(dragStartVal + dy * scale, 0.f, 1.f)); break;
            case DragTarget::FlagOut: setInGesture(7, std::clamp(dragStartVal + dy * scale, 0.f, 1.f)); break;
            case DragTarget::Sub:     setInGesture(13, std::clamp(dragStartVal + dy * scale, 0.f, 1.f)); break;
            case DragTarget::Fm:      setInGesture(2, std::clamp(dragStartVal + dy * scale, 0.f, 1.f)); break;
            case DragTarget::LfoRate: setInGesture(6, std::clamp(dragStartVal + dy * scale, 0.f, 1.f)); break;
            case DragTarget::LfoDraw: paintLfoCurveAt(pt, L.lfo); break;
            case DragTarget::ModeMorph: setInGesture(20, std::clamp(dragStartVal + dy * scale, 0.f, 1.f)); break;
            case DragTarget::Unison:  setInGesture(8, std::clamp(dragStartVal + dy * scale, 0.f, 1.f)); break;
            case DragTarget::Fx:      setInGesture(5, std::clamp(dragStartVal + dy * scale, 0.f, 1.f)); break;
            case DragTarget::EnvRelVal:
                setInGesture(12, std::clamp(dragStartVal + dy * scale * 3.8f, 0.012f, 3.8f)); break;
            case DragTarget::EnvA: {
                const float nx = std::clamp((pt.x - L.env.getX()) / (L.env.getWidth() * 0.35f), 0.f, 1.f);
                setInGesture(9, std::clamp(0.002f + nx * 1.998f, 0.002f, 2.0f));
                break;
            }
            case DragTarget::EnvDS: {
                const float dx = (pt.x - dragStartDesign.x) / 60.f;
                setInGesture(10, std::clamp(dragStartVal + dx * 2.0f, 0.02f, 2.4f));
                setInGesture(11, std::clamp(dragStartVal2 + dy * scale * 1.5f, 0.f, 1.f));
                break;
            }
            case DragTarget::FilterXY: applyFilterAt(pt, L.filter); break;
            default: break;
        }
        repaint();
    }

    void mouseUp(const juce::MouseEvent&) override {
        endActiveGestures();
        activeDrag = DragTarget::None;
    }

    void mouseDoubleClick(const juce::MouseEvent& e) override {
        const auto pt = toDesign(e.position);
        const int s = std::clamp(p.skin.load(), 0, 2);
        const auto& L = kLayout[size_t(s)];
        if (L.flagL.expanded(4, 10).contains(pt)) p.set(4, definitions[4].def);
        else if (L.flagR.expanded(4, 10).contains(pt)) p.set(7, definitions[7].def);
        else if (L.fm.contains(pt)) p.set(2, definitions[2].def);
        else if (L.uni.contains(pt)) p.set(8, definitions[8].def);
        else if (L.fx.contains(pt)) p.set(5, definitions[5].def);
        else if (L.lfo.contains(pt)) p.resetLfoCurve(0);
        else if (L.filter.contains(pt)) { p.set(3, definitions[3].def); p.set(16, definitions[16].def); }
        repaint();
    }

    void mouseWheelMove(const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel) override {
        const auto pt = toDesign(e.position);
        if (browserOpen) {
            browserScroll = std::clamp(browserScroll + (wheel.deltaY < 0 ? 2 : -2), 0, mps::kPresetsPerCategory - 14);
            repaint(); return;
        }
        const int s = std::clamp(p.skin.load(), 0, 2);
        const auto& L = kLayout[size_t(s)];
        const float d = (wheel.deltaY > 0 ? 0.04f : -0.04f);
        if (L.flagL.expanded(4, 10).contains(pt)) p.set(4, std::clamp(p.read(4) + d, 0.f, 1.f));
        else if (L.flagR.expanded(4, 10).contains(pt)) p.set(7, std::clamp(p.read(7) + d, 0.f, 1.f));
        else if (L.fm.contains(pt)) p.set(2, std::clamp(p.read(2) + d, 0.f, 1.f));
        else if (L.uni.contains(pt)) p.set(8, std::clamp(p.read(8) + d, 0.f, 1.f));
        else if (L.fx.contains(pt)) p.set(5, std::clamp(p.read(5) + d, 0.f, 1.f));
        else if (L.filter.contains(pt)) p.set(3, std::clamp(p.read(3) + d, 0.f, 1.f));
        repaint();
    }

private:
    enum class Zone { None, FlagMix, FlagOut, OscA, OscB, Fm, Lfo, Mode, Unison, Env, Fx, Filter, PresetBar, Gear };
    enum class DragTarget { None, FlagMix, FlagOut, Sub, MixOsc, Fm, LfoRate, LfoDraw, ModeMorph, Unison, EnvA, EnvDS, EnvRelVal, Fx, FilterXY };

    juce::Point<float> toDesign(juce::Point<float> pUi) const {
        return { pUi.x * 475.0f / std::max(1, getWidth()), pUi.y * 619.0f / std::max(1, getHeight()) };
    }

    Zone hitTestDesign(juce::Point<float> pt) const {
        const int s = std::clamp(p.skin.load(), 0, 2);
        const auto& L = kLayout[size_t(s)];
        if (L.flagL.expanded(4, 10).contains(pt)) return Zone::FlagMix;
        if (L.flagR.expanded(4, 10).contains(pt)) return Zone::FlagOut;
        if (L.oscA.contains(pt)) return Zone::OscA;
        if (L.oscB.contains(pt)) return Zone::OscB;
        if (L.fm.contains(pt)) return Zone::Fm;
        if (L.lfo.contains(pt)) return Zone::Lfo;
        if (L.mode.contains(pt)) return Zone::Mode;
        if (L.uni.contains(pt)) return Zone::Unison;
        if (L.env.contains(pt)) return Zone::Env;
        if (L.fx.contains(pt)) return Zone::Fx;
        if (L.filter.contains(pt)) return Zone::Filter;
        if (L.presetBar.contains(pt)) return Zone::PresetBar;
        if (L.gearBtn.contains(pt)) return Zone::Gear;
        return Zone::None;
    }

    juce::MouseCursor cursorFor(Zone z) const {
        switch (z) {
            case Zone::FlagMix: case Zone::FlagOut: case Zone::Fm: case Zone::Unison: case Zone::Fx:
                return juce::MouseCursor::UpDownResizeCursor;
            case Zone::OscA: case Zone::OscB: case Zone::PresetBar: case Zone::Gear:
                return juce::MouseCursor::PointingHandCursor;
            case Zone::Lfo: case Zone::Env: case Zone::Filter: case Zone::Mode:
                return juce::MouseCursor::CrosshairCursor;
            default: return juce::MouseCursor::NormalCursor;
        }
    }

    void beginParamGesture(int idx) {
        if (auto* prm = p.state.getParameter(definitions[size_t(idx)].id)) prm->beginChangeGesture();
        gesturing.push_back(idx);
    }
    void setInGesture(int idx, float v) {
        if (auto* prm = p.state.getParameter(definitions[size_t(idx)].id)) prm->setValueNotifyingHost(prm->convertTo0to1(v));
    }
    void endActiveGestures() {
        for (int idx : gesturing)
            if (auto* prm = p.state.getParameter(definitions[size_t(idx)].id)) prm->endChangeGesture();
        gesturing.clear();
    }

    void paintLfoCurveAt(juce::Point<float> pt, Rectangle<float> box) {
        const float graphTop = box.getY() + box.getHeight() * 0.44f;
        const float graphH = std::max(8.f, box.getBottom() - graphTop - 3.f);
        const int idx = std::clamp(int(std::floor((pt.x - (box.getX() + 4.f)) / std::max(8.f, box.getWidth() - 8.f) * 16.0f)), 0, 15);
        const float val = std::clamp(1.0f - 2.0f * (pt.y - graphTop) / graphH, -1.0f, 1.0f);
        p.lfoCurve[size_t(idx)].store(val, std::memory_order_relaxed);
    }

    void applyFilterAt(juce::Point<float> pt, Rectangle<float> box) {
        const float gx = std::clamp((pt.x - (box.getX() + 6.f)) / std::max(10.f, box.getWidth() - 12.f), 0.0f, 1.0f);
        const float gy = std::clamp(1.0f - (pt.y - (box.getY() + 18.f)) / std::max(10.f, box.getHeight() - 24.f), 0.0f, 0.94f);
        p.set(3, gx);
        p.set(16, gy);
    }

    void paintFlagControl(Graphics& g, Rectangle<float> fr, const char* tag, float val, bool hover, int s) {
        const auto box = at(fr.getX(), fr.getY(), fr.getWidth(), fr.getHeight());
        if (hover) {
            g.setColour(Colour(0x5554ddff));
            g.drawRoundedRectangle(box.expanded(font(2)), font(5), 1.6f);
        }
        // Barre de jauge aux couleurs belges (noir - jaune - rouge) sous le blason + étiquette de valeur lisible
        const auto pill = at(fr.getX() - 4.f, fr.getBottom() + 1.5f, fr.getWidth() + 8.f, 14.0f);
        g.setColour(s == 2 ? Colour(0xe815335b) : Colour(0xe012141a));
        g.fillRoundedRectangle(pill, font(4));
        const float barW = pill.getWidth() * std::clamp(val, 0.0f, 1.0f);
        if (barW > 1.f) {
            const float third = barW / 3.0f;
            g.setColour(Colour(0xff25252b)); g.fillRect(pill.getX(), pill.getBottom() - font(2.2f), third, font(2.2f));
            g.setColour(Colour(0xfff5cb24)); g.fillRect(pill.getX() + third, pill.getBottom() - font(2.2f), third, font(2.2f));
            g.setColour(Colour(0xffe6372e)); g.fillRect(pill.getX() + third * 2.f, pill.getBottom() - font(2.2f), third, font(2.2f));
        }
        g.setColour(hover ? Colour(0xff72e6ff) : Colour(0x88ffd97a));
        g.drawRoundedRectangle(pill, font(4), 1.0f);
        write(g, juce::String(tag) + " " + juce::String(int(std::lround(val * 100))) + "%",
              pill.withTrimmedBottom(font(2)), font(8.2f), Colour(0xfffff2d4));
    }

    void paintOsc(Graphics& g, Rectangle<float> r, int index, Colour light, bool hover) {
        const auto box = at(r.getX(), r.getY(), r.getWidth(), r.getHeight());
        if (hover) { g.setColour(light.withAlpha(0.28f)); g.drawRoundedRectangle(box.reduced(font(1.5f)), font(5), 1.4f); }
        write(g, index == 0 ? "OSC A" : "OSC B", box.withHeight(font(15)).translated(0, font(2)), font(10.5f), light);
        write(g, waves[size_t(std::clamp(int(std::lround(p.read(index))), 0, 4))],
              box.withTrimmedTop(box.getHeight() * 0.72f), font(10.2f), Colour(0xffe8f6ff));
        juce::Path trace;
        for (int j = 0; j < 72; ++j) {
            const float s = j / 71.0f;
            const float x = box.getX() + font(5) + s * (box.getWidth() - font(10));
            const float y = box.getCentreY() - p.oscillator(index, s * 2.0f + phase * 0.18f) * box.getHeight() * 0.22f;
            if (j == 0) trace.startNewSubPath(x, y); else trace.lineTo(x, y);
        }
        g.setColour(light); g.strokePath(trace, juce::PathStrokeType(1.4f));
    }

    void paintValueBox(Graphics& g, Rectangle<float> r, const char* title, const juce::String& valStr, float norm, Colour aqua, Colour ink, bool hover) {
        const auto b = at(r.getX() + 4.f, r.getY() + 4.f, r.getWidth() - 8.f, r.getHeight() - 8.f);
        if (hover) { g.setColour(aqua.withAlpha(0.24f)); g.drawRoundedRectangle(b, font(4), 1.2f); }
        write(g, title, b.withHeight(b.getHeight() * 0.36f), font(8.0f), aqua);
        write(g, valStr, b.withTrimmedTop(b.getHeight() * 0.34f).withTrimmedBottom(font(5)), font(10.0f), ink);
        const auto meter = b.withTrimmedTop(b.getHeight() - font(4.2f)).reduced(font(5), font(0.8f));
        g.setColour(aqua.withAlpha(0.22f)); g.fillRoundedRectangle(meter, font(1.2f));
        g.setColour(aqua); g.fillRoundedRectangle(meter.withWidth(meter.getWidth() * std::clamp(norm, 0.f, 1.f)), font(1.2f));
    }

    void paintLfoBox(Graphics& g, Rectangle<float> r, Colour aqua, Colour ink, bool hover) {
        const auto b = at(r.getX() + 4.f, r.getY() + 4.f, r.getWidth() - 8.f, r.getHeight() - 8.f);
        if (hover) { g.setColour(aqua.withAlpha(0.24f)); g.drawRoundedRectangle(b, font(4), 1.2f); }
        const int syncIdx = std::clamp(int(std::lround(p.read(15))), 0, 2);
        const auto topRow = b.withHeight(b.getHeight() * 0.36f);
        g.setFont(juce::Font(juce::FontOptions(font(7.0f), juce::Font::bold)));
        g.setColour(aqua);
        g.drawText(syncModes[size_t(syncIdx)], topRow.withWidth(topRow.getWidth() * 0.54f).translated(font(2), 0), juce::Justification::centredLeft, false);
        g.setColour(ink);
        g.drawText(juce::String(int(std::lround(p.read(6) * 100))) + "%", topRow.withTrimmedLeft(topRow.getWidth() * 0.52f).translated(-font(2), 0), juce::Justification::centredRight, false);
        const float gx = b.getX() + font(3), gw = b.getWidth() - font(6);
        const float gy = b.getY() + b.getHeight() * 0.42f, gh = b.getBottom() - gy - font(2);
        g.setColour(aqua.withAlpha(0.18f));
        g.drawHorizontalLine(int(gy + gh * 0.5f), gx, gx + gw);
        juce::Path curve;
        for (int i = 0; i < 16; ++i) {
            const float px = gx + (i / 15.0f) * gw;
            const float py = gy + (0.5f - 0.45f * p.lfoCurve[size_t(i)].load(std::memory_order_relaxed)) * gh;
            if (i == 0) curve.startNewSubPath(px, py); else curve.lineTo(px, py);
        }
        g.setColour(aqua); g.strokePath(curve, juce::PathStrokeType(1.3f));
    }

    void paintModeBox(Graphics& g, Rectangle<float> r, const char* emoName, const juce::String& morphStr, float norm, Colour aqua, Colour ink, bool hover) {
        const auto b = at(r.getX() + 4.f, r.getY() + 4.f, r.getWidth() - 8.f, r.getHeight() - 8.f);
        if (hover) { g.setColour(aqua.withAlpha(0.24f)); g.drawRoundedRectangle(b, font(4), 1.2f); }
        write(g, emoName, b.withHeight(b.getHeight() * 0.36f), font(7.8f), aqua);
        write(g, "MOD " + morphStr, b.withTrimmedTop(b.getHeight() * 0.34f).withTrimmedBottom(font(5)), font(9.2f), ink);
        const auto meter = b.withTrimmedTop(b.getHeight() - font(4.2f)).reduced(font(5), font(0.8f));
        g.setColour(aqua.withAlpha(0.22f)); g.fillRoundedRectangle(meter, font(1.2f));
        g.setColour(aqua); g.fillRoundedRectangle(meter.withWidth(meter.getWidth() * std::clamp(norm, 0.f, 1.f)), font(1.2f));
    }

    void paintEnvBox(Graphics& g, Rectangle<float> r, Colour aqua, Colour ink, bool hover) {
        const auto b = at(r.getX() + 4.f, r.getY() + 4.f, r.getWidth() - 8.f, r.getHeight() - 8.f);
        if (hover) { g.setColour(aqua.withAlpha(0.24f)); g.drawRoundedRectangle(b, font(4), 1.2f); }
        const auto topRow = b.withHeight(b.getHeight() * 0.36f);
        g.setFont(juce::Font(juce::FontOptions(font(7.0f), juce::Font::bold)));
        g.setColour(aqua);
        g.drawText("ENV", topRow.withWidth(topRow.getWidth() * 0.45f).translated(font(2), 0), juce::Justification::centredLeft, false);
        g.setColour(ink);
        g.drawText(juce::String(p.read(12), 2) + "s", topRow.withTrimmedLeft(topRow.getWidth() * 0.44f).translated(-font(2), 0), juce::Justification::centredRight, false);
        const float gx = b.getX() + font(3), gw = b.getWidth() - font(6);
        const float gy = b.getY() + b.getHeight() * 0.42f, gh = b.getBottom() - gy - font(2);
        const float aN = std::clamp((p.read(9) - 0.002f) / 1.998f, 0.03f, 1.0f);
        const float dN = std::clamp((p.read(10) - 0.02f) / 2.38f, 0.05f, 1.0f);
        const float sN = std::clamp(p.read(11), 0.0f, 1.0f);
        const float rN = std::clamp((p.read(12) - 0.012f) / 3.788f, 0.04f, 1.0f);
        const float xA = gx + gw * (0.04f + 0.28f * aN);
        const float xD = xA + gw * (0.08f + 0.28f * dN);
        const float xS = std::min(gx + gw * 0.78f, xD + gw * 0.14f);
        const float xR = std::min(gx + gw, xS + gw * (0.06f + 0.22f * rN));
        const float yBase = gy + gh, yTop = gy + 2.f, ySus = yBase - sN * gh * 0.9f;
        juce::Path env;
        env.startNewSubPath(gx, yBase);
        env.lineTo(xA, yTop); env.lineTo(xD, ySus); env.lineTo(xS, ySus); env.lineTo(xR, yBase);
        g.setColour(aqua); g.strokePath(env, juce::PathStrokeType(1.4f));
        for (auto pt : {juce::Point<float>{xA, yTop}, juce::Point<float>{xD, ySus}, juce::Point<float>{xR, yBase}}) {
            g.setColour(Colour(0xffffffff));
            g.fillEllipse(Rectangle<float>(font(3.6f), font(3.6f)).withCentre(pt));
        }
    }

    void paintFilterBox(Graphics& g, Rectangle<float> r, Colour aqua, Colour ink, bool hover) {
        const auto h = at(r.getX(), r.getY(), r.getWidth(), r.getHeight());
        if (hover) { g.setColour(aqua.withAlpha(0.24f)); g.drawRoundedRectangle(h.reduced(font(1.5f)), font(6), 1.4f); }
        const int mode = std::clamp(int(std::lround(p.read(14))), 0, 2);
        const float cut = p.read(3), res = p.read(16);
        write(g, "FILTER " + juce::String(filters[size_t(mode)]) + "  " + juce::String(int(std::lround(cut * 100))) + "%",
              h.withHeight(font(18)).translated(0, font(2)), font(11.5f), aqua);
        juce::Path response;
        const float gx = h.getX() + font(6), gw = h.getWidth() - font(12);
        const float gy = h.getY() + font(18), gh = h.getHeight() - font(24);
        for (int i = 0; i < 80; ++i) {
            const float x = i / 79.0f;
            const float low = 1.0f / (1.0f + std::exp((x - cut) * 11.0f));
            const float peak = res * 0.55f * std::exp(-std::pow((x - cut) * 11.0f, 2.0f));
            const float base = (mode == 0 ? low : (mode == 1 ? std::exp(-std::pow((x - cut) * 4.5f, 2.0f)) : 1.0f - low));
            const float v = std::clamp(base * 0.72f + peak, 0.0f, 1.0f);
            const float py = gy + gh * (0.95f - 0.85f * v);
            if (i == 0) response.startNewSubPath(gx, py); else response.lineTo(gx + x * gw, py);
        }
        g.setColour(aqua); g.strokePath(response, juce::PathStrokeType(1.7f));
        const auto dot = juce::Point<float>(gx + cut * gw, gy + gh * (0.95f - 0.85f * std::clamp(0.45f + res * 0.45f, 0.05f, 0.98f)));
        g.setColour(ink); g.fillEllipse(Rectangle<float>(font(4.5f), font(4.5f)).withCentre(dot));
    }

    void paintPresetBar(Graphics& g, Rectangle<float> barR, Rectangle<float> gearR, int s, Colour aqua) {
        const auto bar = at(barR.getX(), barR.getY(), barR.getWidth(), barR.getHeight());
        const auto gear = at(gearR.getX(), gearR.getY(), gearR.getWidth(), gearR.getHeight());
        const auto& all = mps::allPresets();
        const int idx = std::clamp(p.preset.load(), 0, int(all.size()) - 1);
        const auto& cur = all[size_t(idx)];

        const Colour txt = (s == 2) ? Colour(0xffeaf4ff) : (s == 0 ? Colour(0xffffe2ac) : Colour(0xffe0f5ff));
        const Colour pillBg = (s == 0) ? Colour(0xff2c2116) : (s == 1 ? Colour(0xff1b242c) : Colour(0xff1c365c));
        const Colour rim = (s == 0) ? Colour(0xffc99e57) : (s == 1 ? aqua.withAlpha(0.7f) : Colour(0xffd0b068));

        // Flèche Précédent
        const auto prevB = bar.withWidth(font(24)).reduced(font(1), font(3));
        g.setColour(pillBg); g.fillRoundedRectangle(prevB, font(5));
        g.setColour(rim); g.drawRoundedRectangle(prevB, font(5), 1.0f);
        write(g, "<", prevB, font(11), txt);

        // Badge Skin (droite de l'encoche)
        const auto skinB = bar.withTrimmedLeft(bar.getWidth() - font(78)).reduced(font(2), font(3));
        g.setColour(pillBg); g.fillRoundedRectangle(skinB, font(5));
        g.setColour(rim); g.drawRoundedRectangle(skinB, font(5), 1.0f);
        write(g, skinShort[size_t(s)], skinB, font(10.5f), txt);

        // Flèche Suivant
        const auto nextB = Rectangle<float>(skinB.getX() - font(27), prevB.getY(), font(24), prevB.getHeight());
        g.setColour(pillBg); g.fillRoundedRectangle(nextB, font(5));
        g.setColour(rim); g.drawRoundedRectangle(nextB, font(5), 1.0f);
        write(g, ">", nextB, font(13), txt);

        // Nom du preset central sculpté
        const auto nameB = Rectangle<float>(prevB.getRight() + font(4), prevB.getY(), nextB.getX() - prevB.getRight() - font(8), prevB.getHeight());
        const juce::String label = juce::String(mps::kCategoryNames[size_t(cur.category)]) + "  -  " + cur.name
                                   + "  (" + juce::String(idx + 1) + "/" + juce::String(mps::kPresetCount) + ")";
        write(g, label, nameB, font(10.5f), txt);

        if (advanced || hoverZone == Zone::Gear) {
            g.setColour(aqua.withAlpha(0.45f));
            g.drawEllipse(gear.reduced(font(2)), 1.6f);
        }
    }

    void paintAdvancedOverlay(Graphics& g, int s, Colour aqua) {
        const auto panel = at(56, 168, 363, 290);
        g.setColour(s == 2 ? Colour(0xf2152842) : Colour(0xf2131b26));
        g.fillRoundedRectangle(panel, font(10));
        g.setColour(aqua); g.drawRoundedRectangle(panel, font(10), 1.5f);
        write(g, "MODULATION  |  ADSR  |  FX  |  ARP", at(66, 174, 343, 20), font(11.5f), aqua);
        for (size_t i = 8; i < definitions.size(); ++i) {
            if (!controls[i].isVisible()) continue;
            const auto b = controls[i].getBounds().toFloat();
            write(g, definitions[i].name, b.withY(b.getBottom() - 2).withHeight(font(12)).expanded(font(9), 0), font(8.0f), Colour(0xffe7f7ff));
        }
    }

    void paintBrowserOverlay(Graphics& g, int s, Colour aqua) {
        const auto box = at(26, 84, 423, 412);
        const Colour bg = (s == 0) ? Colour(0xf41e1812) : (s == 1 ? Colour(0xf4111820) : Colour(0xf4132640));
        const Colour rim = (s == 0) ? Colour(0xffd4a85a) : (s == 1 ? aqua : Colour(0xffe0be74));
        g.setColour(bg); g.fillRoundedRectangle(box, font(12));
        g.setColour(rim); g.drawRoundedRectangle(box, font(12), 1.8f);

        write(g, "BANQUE MANNEKEN PIS - 240 PRESETS", at(36, 92, 355, 22), font(12), rim, juce::Justification::centredLeft);
        // Bouton fermer X
        const auto closeB = at(412, 91, 26, 22);
        g.setColour(Colour(0x44ffffff)); g.fillRoundedRectangle(closeB, font(5));
        write(g, "X", closeB, font(11), Colour(0xffffffff));

        // 4 onglets categories
        for (int c = 0; c < mps::NumCategories; ++c) {
            const auto tabB = at(34.f + c * 101.f, 120.f, 96.f, 24.f);
            const bool active = (browserCat == c);
            g.setColour(active ? rim : Colour(0x28ffffff));
            g.fillRoundedRectangle(tabB, font(6));
            write(g, juce::String(mps::kCategoryNames[size_t(c)]) + " (60)", tabB, font(9.5f),
                  active ? Colour(0xff111418) : Colour(0xffeef6ff));
        }

        // Grille 2 colonnes x 12 lignes (24 visibles a la fois, au-dessus de la rangee de potards)
        const int cur = p.preset.load();
        const int baseIdx = browserCat * mps::kPresetsPerCategory;
        const auto& all = mps::allPresets();
        const int perCol = 12, visible = perCol * 2;
        const int startOff = std::clamp(browserScroll, 0, mps::kPresetsPerCategory - visible);

        for (int i = 0; i < visible && startOff + i < mps::kPresetsPerCategory; ++i) {
            const int presetIdx = baseIdx + startOff + i;
            const int col = i / perCol, row = i % perCol;
            const auto cell = at(36.f + col * 202.f, 152.f + row * 25.f, 196.f, 22.f);
            const bool sel = (presetIdx == cur);
            g.setColour(sel ? rim : Colour(0x20ffffff));
            g.fillRoundedRectangle(cell, font(4));
            write(g, juce::String(startOff + i + 1) + ". " + all[size_t(presetIdx)].name,
                  cell.reduced(font(5), 0), font(10.0f), sel ? Colour(0xff111418) : Colour(0xfff0f6ff),
                  juce::Justification::centredLeft);
        }

        // Barre pagination bas du navigateur (proprement au-dessus des potards)
        const auto pgUp = at(36, 460, 110, 26), pgDn = at(328, 460, 110, 26);
        g.setColour(Colour(0x30ffffff)); g.fillRoundedRectangle(pgUp, font(6)); g.fillRoundedRectangle(pgDn, font(6));
        write(g, "< Page prec.", pgUp, font(10), Colour(0xffeef6ff));
        write(g, "Page suiv. >", pgDn, font(10), Colour(0xffeef6ff));
        write(g, juce::String(startOff + 1) + "-" + juce::String(std::min(mps::kPresetsPerCategory, startOff + visible)) + " / 60",
              at(156, 460, 162, 26), font(10), rim);
    }

    void handleBrowserClick(juce::Point<float> pt) {
        if (Rectangle<float>(410, 89, 32, 28).contains(pt) || !Rectangle<float>(26, 84, 423, 412).contains(pt)) {
            browserOpen = false; resized(); repaint(); return;
        }
        for (int c = 0; c < mps::NumCategories; ++c) {
            if (Rectangle<float>(34.f + c * 101.f, 120.f, 96.f, 24.f).contains(pt)) {
                browserCat = c; browserScroll = 0; repaint(); return;
            }
        }
        const int perCol = 12, visible = perCol * 2;
        const int startOff = std::clamp(browserScroll, 0, mps::kPresetsPerCategory - visible);
        if (Rectangle<float>(36, 460, 110, 26).contains(pt)) { browserScroll = std::max(0, startOff - 12); repaint(); return; }
        if (Rectangle<float>(328, 460, 110, 26).contains(pt)) { browserScroll = std::min(mps::kPresetsPerCategory - visible, startOff + 12); repaint(); return; }

        const int baseIdx = browserCat * mps::kPresetsPerCategory;
        for (int i = 0; i < visible && startOff + i < mps::kPresetsPerCategory; ++i) {
            const int col = i / perCol, row = i % perCol;
            if (Rectangle<float>(36.f + col * 202.f, 152.f + row * 25.f, 196.f, 22.f).contains(pt)) {
                p.selectPreset(baseIdx + startOff + i);
                browserOpen = false;
                resized();
                repaint();
                return;
            }
        }
    }

    void timerCallback() override {
        if (!isShowing()) return;
        const int s = std::clamp(p.skin.load(), 0, 2);
        if (s != displaySkin) {
            displaySkin = s; look.theme = s; resized();
        }
        const float target = std::clamp(p.energy.load(std::memory_order_relaxed) * 5.0f, 0.0f, 1.0f);
        heat += (target - heat) * (target > heat ? 0.45f : 0.14f);
        if (heat > 0.003f) {
            phase = std::fmod(phase + 0.014f + 0.035f * p.read(6), 100.0f);
            repaint();
        } else if (lastEnergyShown > 0.003f || s != lastPaintedSkin) {
            repaint();
        }
        lastEnergyShown = heat;
        lastPaintedSkin = s;
    }

    Processor& p;
    PanelLook look;
    std::array<juce::Image, 3> images;
    std::array<juce::Slider, definitions.size()> controls;
    std::array<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>, definitions.size()> attach;
    juce::TextButton license{"Licence"};
    int displaySkin = -1, lastPaintedSkin = -1;
    bool advanced = false, browserOpen = false;
    int browserCat = 0, browserScroll = 0;
    float phase = 0.0f, heat = 0.0f, lastEnergyShown = 0.0f;
    Zone hoverZone = Zone::None;
    DragTarget activeDrag = DragTarget::None;
    juce::Point<float> dragStartDesign;
    float dragStartVal = 0.0f, dragStartVal2 = 0.0f;
    std::vector<int> gesturing;
};

juce::AudioProcessorEditor* Processor::createEditor() { return new Editor(*this); }
} // namespace

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new Processor(); }
