#pragma once
#include "PluginProcessor.h"
#include <juce_gui_extra/juce_gui_extra.h>
#include <map>
#include <set>

class LoopyEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit LoopyEditor (LoopyProcessor&);
    ~LoopyEditor() override;
    void resized() override { if (web) web->setBounds (getLocalBounds()); }
    void paint (juce::Graphics& g) override { g.fillAll (juce::Colour (0xff0f1724)); }
    static constexpr int baseW = 1280, baseH = 720;
private:
    void visibilityChanged() override;
    void parentHierarchyChanged() override;
    void updateTimer();
    void timerCallback() override;
    juce::var stateForUi() const;
    juce::var tracksVar() const;
    void setParamFromUi (const juce::String& id, float value);
    std::optional<juce::WebBrowserComponent::Resource> serve (const juce::String& url);
    juce::PropertiesFile& prefs();
    LoopyProcessor& proc;
    std::unique_ptr<juce::PropertiesFile> props;
    std::map<juce::String, float> sent; std::set<juce::String> inGesture;
    juce::String lastTracks;
    std::unique_ptr<juce::FileChooser> chooser;
    std::unique_ptr<juce::WebBrowserComponent> web;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (LoopyEditor)
};
