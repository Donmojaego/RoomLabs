#pragma once
#include "PluginProcessor.h"
#include <juce_gui_extra/juce_gui_extra.h>
#include <map>
#include <set>

class BicraveEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit BicraveEditor (BicraveProcessor&);
    ~BicraveEditor() override;
    void resized() override { if (web) web->setBounds (getLocalBounds()); }
    void paint (juce::Graphics& g) override { g.fillAll (juce::Colour (0xff141414)); }
    static constexpr int baseW = 960, baseH = 720;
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
    BicraveProcessor& proc;
    std::unique_ptr<juce::PropertiesFile> props;
    std::map<juce::String, float> sent; std::set<juce::String> inGesture;
    static constexpr int defaultZoom = 55;
    int zoom = defaultZoom;
    std::unique_ptr<juce::WebBrowserComponent> web;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (BicraveEditor)
};
