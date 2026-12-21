#pragma once
#include "PluginProcessor.h"
#include <juce_gui_extra/juce_gui_extra.h>
#include <map>
#include <optional>
#include <set>
#include <array>

// Préférences d'interface (thème, taille, mode visuel, tenue) : communes à tous
// les projets, séparées du son, des presets et de l'automation.
struct UiPrefs
{
    UiPrefs();
    juce::PropertiesFile& file() { return *props; }
    juce::var toVar() const;
private:
    std::unique_ptr<juce::PropertiesFile> props;
};

class AfricanEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit AfricanEditor (AfricanProcessor&);
    ~AfricanEditor() override;
    void resized() override;
    void paint (juce::Graphics& g) override { g.fillAll (juce::Colour (0xff121826)); }
    void visibilityChanged() override;
    void parentHierarchyChanged() override;

    static constexpr int baseW = 1536, baseH = 1024;

private:
    void updateTimer();
    void timerCallback() override;
    juce::var stateForUi (bool full) const;
    juce::var mergedPrefs() const;
    void setParamFromUi (const juce::String& id, float value);
    void applyZoom (int percent);
    std::optional<juce::WebBrowserComponent::Resource> serve (const juce::String& url);

    AfricanProcessor& proc;
    juce::SharedResourcePointer<UiPrefs> prefs;
    std::map<juce::String, float> sent;          // dernières valeurs envoyées à l'interface
    std::set<juce::String> inGesture;
    int tick = 0, idleTicks = 0, lastOnsets = -1;
    std::array<uint8_t, 128> lastHeld {};
    std::unique_ptr<juce::WebBrowserComponent> web;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AfricanEditor)
};
