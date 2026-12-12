#pragma once
#include "PluginProcessor.h"
#include <juce_gui_extra/juce_gui_extra.h>
#include <map>
#include <set>

class LimiterEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit LimiterEditor (LimiterProcessor&);
    ~LimiterEditor() override;
    void resized() override { if (web) web->setBounds (getLocalBounds()); }
    void paint (juce::Graphics& g) override { g.fillAll (juce::Colour (0xff141414)); }
    static constexpr int baseW = RL_IS_L701 ? 468 : 476, baseH = RL_IS_L701 ? 468 : 389; // canevas 1100 × 1100 (L701) ou 1120 × 916 (L7) à 50 %
private:
    void timerCallback() override;
    juce::var stateForUi();
    void setParamFromUi (const juce::String& id, float value);
    void applySize();
    std::optional<juce::WebBrowserComponent::Resource> serve (const juce::String& url);
    juce::PropertiesFile& prefs();
    LimiterProcessor& proc;
    std::unique_ptr<juce::PropertiesFile> props;
    std::map<juce::String, float> sent; std::set<juce::String> inGesture;
    int zoom = 100;
    std::unique_ptr<juce::WebBrowserComponent> web;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (LimiterEditor)
};
