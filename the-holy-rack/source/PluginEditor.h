#pragma once

#include "PluginProcessor.h"
#include "ui/RackLookAndFeel.h"

#include <array>
#include <memory>

class TheHolyRackEditor : public juce::AudioProcessorEditor,
                          private juce::Timer {
public:
    explicit TheHolyRackEditor(TheHolyRackProcessor& processor);
    ~TheHolyRackEditor() override;

    void paint(juce::Graphics& g) override;
    void resized() override;

    void openPluginMenuForSlot(int slotIndex, juce::Component* anchor);
    void enterExpandedSlot(int slotIndex);
    void closeExpandedSlot();
    void openSettingsOverlay();
    void closeSettingsOverlay();

private:
    class SlotRowComponent;
    class RackListComponent;
    class ExpandedViewComponent;
    class SettingsOverlayComponent;

    void timerCallback() override;
    void rebuildRackRows();
    void showNextEmptyPluginMenu(juce::Component* anchor);

    TheHolyRackProcessor& proc_;
    rla::RackLookAndFeel lnf_;

    // Contrôles Top Bezel
    juce::TextButton scanBtn_{ "SCAN" };
    juce::TextButton settingsBtn_{ juce::String::fromUTF8("PARAM\xC3\x88TRES") };

    juce::ToggleButton lowCutBtn_{ "LOW CUT" };
    juce::Slider lowCutFreqSlider_;
    juce::ComboBox lowCutSlopeBox_;

    juce::ToggleButton limiterBtn_{ "LIMITER" };
    juce::Slider masterGainSlider_;
    rla::LedMeterComponent masterMeter_;

    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> lowCutAttach_;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> lowCutFreqAttach_;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> lowCutSlopeAttach_;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> limiterAttach_;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> masterGainAttach_;

    // Zone centrale : Vue empilée vs Vue déployée
    juce::Viewport rackViewport_;
    std::unique_ptr<RackListComponent> rackList_;
    std::unique_ptr<ExpandedViewComponent> expandedView_;
    int expandedSlotIndex_ = -1;

    // Bottom Bezel
    juce::TextButton insertBottomBtn_{ juce::String::fromUTF8("+ INSERT PLUGIN \xE2\x80\x94 AJOUTER UN VST ROOM LABS") };

    // Overlay Paramètres
    std::unique_ptr<SettingsOverlayComponent> settingsOverlay_;

    std::array<float, rla::RackEngine::kScopeSize> scopeSamples_{};
    float lastMasterGrDb_ = 0.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(TheHolyRackEditor)
};
