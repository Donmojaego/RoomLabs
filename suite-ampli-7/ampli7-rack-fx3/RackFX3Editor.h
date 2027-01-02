#pragma once

#include "RackFX3Processor.h"
#include "../source/ui/Ampli7Catalog.h"
#include "../source/ui/SpriteControls.h"
#include "RoomLabsBadge.h"
#include <array>
#include <memory>

class Ampli7RackFX3Editor : public juce::AudioProcessorEditor,
                            private juce::Timer,
                            private juce::AudioProcessorValueTreeState::Listener {
public:
    explicit Ampli7RackFX3Editor(Ampli7RackFX3Processor& p);
    ~Ampli7RackFX3Editor() override;

    void paint(juce::Graphics& g) override;
    void resized() override;
    void mouseDown(const juce::MouseEvent& e) override;
    void visibilityChanged() override;
    void parentHierarchyChanged() override;

private:
    void timerCallback() override;
    void updateTimer();
    void applyBoundedSize();
    void parameterChanged(const juce::String& paramID, float newValue) override;
    void rebuildViewState();
    void rebuildInspectorAttachments();
    void openPedalCatalogModal(int slotIndex);
    void openSettingsDialog();

    Ampli7RackFX3Processor& proc_;
    juce::TooltipWindow tooltipWin_ { this, 250 };

    // Mip-mapped binary assets
    rla::MipMapImage chassis5Mip_;
    rla::MipMapImage tuner3UMip_;
    rla::MipMapImage amp3UMip_;
    rla::MipMapImage stripCleanMip_;
    rla::MipMapImage drawer2UMip_;
    rla::MipMapImage emptyPedalMip_;
    std::array<rla::MipMapImage, 29> pedalMips_; // index 1..28 + 0=empty
    std::array<rla::MipMapImage, 8> ampMips_;

    std::shared_ptr<rla::MipMapImage> rackKnobMip_;
    std::shared_ptr<rla::MipMapImage> pkCream_, pkOrange_, pkSilver_, pkBlack_, pkCopper_, pkPointer_;

    // Header bar view pills & settings
    juce::TextButton tabStomp_ { "VUE 1 : PEDALES" };
    juce::TextButton tabTuner_ { "VUE 2 : ACCORDEUR" };
    juce::TextButton tabAmp_   { "VUE 3 : AMPLI & CAB" };
    juce::TextButton settingsBtn_ { "Parametres" };

    // Global strip buttons & dials
    juce::TextButton stripStomp_ { "STOMP" };
    juce::TextButton stripAmp_   { "AMP" };
    juce::TextButton stripTuner_ { "TUNER" };
    juce::TextButton syncBtn_    { "" };
    juce::TextButton tapBtn_     { "" };
    juce::TextButton routingBtn_ { "" };
    juce::TextButton muteBtn_    { "" };
    juce::TextButton bypassBtn_  { "" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> syncAtt_, routingAtt_, muteAtt_, bypassAtt_;

    rla::MipMapRotaryKnob globalInKnob_  { "INPUT" };
    rla::MipMapRotaryKnob globalOutKnob_ { "OUTPUT" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> globalInAtt_, globalOutAtt_;

    // Straight LED meters (no fake pre-lit pixels)
    rla::StraightLedMeter stripLedL_ { rla::StraightLedMeter::Orientation::Horizontal, 12 };
    rla::StraightLedMeter stripLedR_ { rla::StraightLedMeter::Orientation::Horizontal, 12 };
    rla::StraightLedMeter sideInL_   { rla::StraightLedMeter::Orientation::Vertical, 18 };
    rla::StraightLedMeter sideInR_   { rla::StraightLedMeter::Orientation::Vertical, 18 };
    rla::StraightLedMeter sideOutL_  { rla::StraightLedMeter::Orientation::Vertical, 18 };
    rla::StraightLedMeter sideOutR_  { rla::StraightLedMeter::Orientation::Vertical, 18 };

    // Stomp View 5 slot hit buttons (select bay / swap tag / footswitch)
    struct BayHitUi {
        juce::TextButton headerTagBtn { "" };
        juce::TextButton footswitchBtn { "" };
    };
    std::array<BayHitUi, 5> bayHits_;

    // Inspector 2U drawer controls (6 parameter knobs + buttons)
    std::array<std::unique_ptr<rla::MipMapRotaryKnob>, 6> inspKnobs_;
    std::array<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>, 6> inspAttaches_;
    juce::TextButton inspBypassBtn_ { "ACTIF" };
    juce::TextButton inspLeftBtn_   { "<" };
    juce::TextButton inspRightBtn_  { ">" };
    juce::TextButton inspSwapBtn_   { "CHANGER PEDALE" };

    // Tuner controls
    juce::TextButton tunerRefBtn_  { "" };
    juce::TextButton tunerMuteBtn_ { "" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> tunerMuteAtt_;

    // Amp & Cab controls (View 3)
    juce::ComboBox ampModelBox_, cabTypeBox_, micTypeBox_;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> ampAtt_, cabAtt_, micAtt_;
    rla::MipMapRotaryKnob analogKnob_ { "ANALOG (< -40 dB)" };
    rla::MipMapRotaryKnob airKnob_    { "AIR" };
    rla::MipMapRotaryKnob delayKnob_  { "DELAY" };
    rla::MipMapRotaryKnob cabVolKnob_ { "VOLUME" };
    rla::MipMapRotaryKnob panKnob_    { "PAN" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> analogAtt_, airAtt_, delayAtt_, cabVolAtt_, panAtt_;

    // Geometry
    juce::Rectangle<float> topBarArea_;
    juce::Rectangle<float> rack3uArea_;
    juce::Rectangle<float> stripArea_;
    juce::Rectangle<float> drawer2uArea_;
    std::array<juce::Rectangle<float>, 5> bayRects_;

    int curView_ = 0; // 0=STOMP, 1=TUNER, 2=AMP
    int selectedSlot_ = 0;
    double lastTapMs_ = 0.0;
    rla::Ampli7Telemetry lastTel_;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(Ampli7RackFX3Editor)
};
