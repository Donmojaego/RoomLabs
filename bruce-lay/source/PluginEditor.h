#pragma once
#include "PluginProcessor.h"
#include <juce_gui_extra/juce_gui_extra.h>
#include <map>
#include <set>

class BruceEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit BruceEditor (BruceProcessor&);
    ~BruceEditor() override;
    void resized() override { if (web) web->setBounds (getLocalBounds()); }
    void paint (juce::Graphics& g) override { g.fillAll (juce::Colour (0xff141414)); }
    static constexpr int baseW = 952, baseH = 595;          // canevas 1586 × 992 affiché à 60 %
private:
    void visibilityChanged() override;
    void parentHierarchyChanged() override;
    void updateTimer();
    void timerCallback() override;
    juce::var stateForUi();
    void setParamFromUi (const juce::String& id, float value);
    void applySize();
    std::optional<juce::WebBrowserComponent::Resource> serve (const juce::String& url);
    juce::PropertiesFile& prefs();
    BruceProcessor& proc;
    std::unique_ptr<juce::PropertiesFile> props;
    std::map<juce::String, float> sent; std::set<juce::String> inGesture;
    int zoom = 100;
    std::unique_ptr<juce::WebBrowserComponent> web;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (BruceEditor)
};
