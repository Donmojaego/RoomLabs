#pragma once
#include "PluginProcessor.h"
#include <juce_gui_extra/juce_gui_extra.h>
#include <map>
#include <set>

class BurgerEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit BurgerEditor (BurgerProcessor&);
    ~BurgerEditor() override;
    void resized() override;
    void paint (juce::Graphics& g) override { g.fillAll (juce::Colour (0xff0e0c0b)); }
    // vue fermée (burger + macros) et vue ouverte (tiroirs des 4 couches), en coordonnées logiques
    static constexpr int closedW = 600, closedH = 760, openW = 1000, openH = 920;
private:
    void timerCallback() override;
    juce::var stateForUi();
    void setParamFromUi (const juce::String& id, float value);
    void applySize();
    std::optional<juce::WebBrowserComponent::Resource> serve (const juce::String& url);
    juce::PropertiesFile& prefs();
    BurgerProcessor& proc;
    std::unique_ptr<juce::PropertiesFile> props;
    std::map<juce::String, float> sent; std::set<juce::String> inGesture;
    int zoom = 100; bool open = false; bool wasShowing = true, lastFbQuiet = false, lastBypass = false; bool sizing = false;
    std::unique_ptr<juce::WebBrowserComponent> web;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (BurgerEditor)
};
