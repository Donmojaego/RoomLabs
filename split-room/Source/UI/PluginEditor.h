#pragma once
#include "../PluginProcessor.h"

namespace split {
class Editor final : public juce::AudioProcessorEditor, public juce::FileDragAndDropTarget,
                     private juce::Timer, private juce::MidiKeyboardState::Listener {
public:
    explicit Editor(Processor&);
    ~Editor() override;
    void paint(juce::Graphics&) override;
    void resized() override;
    bool isInterestedInFileDrag(const juce::StringArray&) override;
    void filesDropped(const juce::StringArray&, int, int) override;
private:
    using ButtonAttachment=juce::AudioProcessorValueTreeState::ButtonAttachment;
    using ComboAttachment=juce::AudioProcessorValueTreeState::ComboBoxAttachment;
    using SliderAttachment=juce::AudioProcessorValueTreeState::SliderAttachment;
    struct Row {
        juce::Slider pitch,volume;
        juce::ToggleButton mute{"M"}, solo{"S"}, fx{"FX"}, reverse{"REV"};
    };
    struct RotaryLook final : juce::LookAndFeel_V4 {
        const std::array<juce::Image,9>* caps = nullptr;
        void drawRotarySlider(juce::Graphics&,int,int,int,int,float,float,float,juce::Slider&) override;
    };
    struct VisibilityWatcher final : juce::ComponentMovementWatcher {
        explicit VisibilityWatcher(Editor& target) : ComponentMovementWatcher(&target), editor(target) {}
        void componentMovedOrResized(bool, bool) override { editor.updateTimer(); }
        void componentPeerChanged() override { editor.updateTimer(); }
        void componentVisibilityChanged() override { editor.updateTimer(); }
        Editor& editor;
    };
    void timerCallback() override;
    void handleNoteOn(juce::MidiKeyboardState*,int,int,float) override;
    void handleNoteOff(juce::MidiKeyboardState*,int,int,float) override;
    void setFile(juce::File);
    void updateTimer();
    void refreshDisplay();
    void cacheImages();
    juce::Rectangle<int> at(int,int,int,int) const;
    Processor& p;
    juce::File selected;
    std::unique_ptr<juce::FileChooser> chooser;
    juce::TextButton drop{"DRAG & DROP AUDIO"}, separate{"SEPARATE STEMS"};
    juce::ComboBox skins, division, reverse, melody;
    juce::ToggleButton stutter{"STUTTER"}, ab{"A/B"};
    RotaryLook rotaryLook;
    juce::Slider speed,depth,mix,attack,decay,sustain,release,masterA,masterB;
    std::array<Row,stemCount> rows{};
    juce::MidiKeyboardState keyboardState;
    juce::MidiKeyboardComponent keyboard{keyboardState,juce::MidiKeyboardComponent::horizontalKeyboard};
    std::vector<std::unique_ptr<ButtonAttachment>> buttons;
    std::vector<std::unique_ptr<ComboAttachment>> choices;
    std::vector<std::unique_ptr<SliderAttachment>> sliders;
    std::array<juce::Image,3> headers{}, bezels{}, caps{};
    std::array<juce::Image,3> cachedHeaders{}, cachedBezels{};
    std::array<std::array<juce::Image,9>,3> cachedCaps{};
    juce::Image logo, cachedLogo;
    double cachedScale = 0;
    juce::Point<int> cachedSize;
    int displayedSkin = -1;
    std::array<int,2> meterPixels{};
    int progressPixels = 0;
    juce::String displayedStatus;
    decltype(Bank::waveform) waveform{};
    std::unique_ptr<VisibilityWatcher> visibility;
};
}
