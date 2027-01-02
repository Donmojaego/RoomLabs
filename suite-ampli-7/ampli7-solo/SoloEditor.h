#pragma once

#include "SoloProcessor.h"
#include "../source/ui/Ampli7Catalog.h"
#include "../source/ui/SpriteControls.h"
#include "RoomLabsBadge.h"
#include <array>
#include <memory>

class Ampli7SoloEditor : public juce::AudioProcessorEditor,
                         private juce::Timer,
                         private juce::AudioProcessorValueTreeState::Listener {
public:
    explicit Ampli7SoloEditor(Ampli7SoloProcessor& p);
    ~Ampli7SoloEditor() override;

    void paint(juce::Graphics& g) override;
    void resized() override;
    void visibilityChanged() override;
    void parentHierarchyChanged() override;

private:
    void timerCallback() override;
    void updateTimer();
    void applyBoundedSize();
    void parameterChanged(const juce::String& paramID, float newValue) override;
    void rebuildModelView();
    void openFxPickerForSlot(int slotIndex, juce::Component* anchor);
    void openSettingsDialog();

    Ampli7SoloProcessor& proc_;
    juce::TooltipWindow tooltipWin_ { this, 250 };

    // Mip-mapped binary assets
    rla::MipMapImage headerMip_;
    std::array<rla::MipMapImage, 8> ampMips_;
    std::array<std::shared_ptr<rla::MipMapImage>, 8> knobMips_;
    std::array<rla::MipMapImage, 8> fxMips_;

    // Header interactive controls
    juce::TextButton fxToggleBtn_ { "" };
    juce::ComboBox modelBox_;
    juce::ComboBox presetBox_;
    juce::TextButton settingsBtn_ { "" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> modelAttach_;

    // Amp faceplate controls (rebuilt positions per model)
    std::array<std::unique_ptr<rla::MipMapRotaryKnob>, 7> ampKnobs_;
    std::array<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>, 7> ampKnobAttaches_;

    // FX 3 slots controls (up to 3 knobs + bypass LED + slot button per slot)
    struct FxSlotUi {
        juce::TextButton nameBtn { "" };
        juce::TextButton ledBtn { "" };
        std::array<std::unique_ptr<rla::MipMapRotaryKnob>, 3> knobs;
        std::array<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>, 3> attaches;
    };
    std::array<FxSlotUi, 3> fxSlots_;

    // Bottom I/O strip + protection + meters
    rla::MipMapRotaryKnob inKnob_  { "INPUT" };
    rla::MipMapRotaryKnob analogKnob_ { "ANALOG (< -40 dB)" };
    rla::MipMapRotaryKnob outKnob_ { "OUTPUT" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> inAttach_, analogAttach_, outAttach_;
    juce::TextButton powerBtn_ { "POWER: ON" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> powerAttach_;

    rla::StraightLedMeter meterIn_  { rla::StraightLedMeter::Orientation::Vertical, 16 };
    rla::StraightLedMeter meterOut_ { rla::StraightLedMeter::Orientation::Vertical, 16 };

    juce::Rectangle<float> ampArea_;
    juce::Rectangle<float> fxArea_;
    juce::Rectangle<float> stripArea_;
    juce::Rectangle<float> headerArea_;

    int curModelIdx_ = 0;
    bool fxDrawerOpen_ = true;
    float outLevelForVu_ = 0.0f;
    float compGrDb_ = 0.0f;
    float lim1GrDb_ = 0.0f;
    float brickGrDb_ = 0.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(Ampli7SoloEditor)
};
