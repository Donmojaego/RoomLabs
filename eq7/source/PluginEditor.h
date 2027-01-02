#pragma once
#include "PluginProcessor.h"
#include <juce_dsp/juce_dsp.h>
#include <juce_gui_extra/juce_gui_extra.h>
#include <map>
#include <set>

class Eq7Editor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit Eq7Editor (Eq7Processor&);
    ~Eq7Editor() override;
    void resized() override { if (web) web->setBounds (getLocalBounds()); }
    void paint (juce::Graphics& g) override { g.fillAll (juce::Colour (0xfff7f1e8)); }
    static constexpr int fullW = 1280, fullH = 720, rackW = 1200, rackH = 197;
private:
    void visibilityChanged() override;
    void parentHierarchyChanged() override;
    void updateTimer();
    void timerCallback() override;
    juce::var stateForUi();
    void setParamFromUi (const juce::String& id, float value);
    juce::var spectrum (const std::array<float, eq7::Scope::N>& src, int w);
    void applySize();
    std::optional<juce::WebBrowserComponent::Resource> serve (const juce::String& url);
    juce::PropertiesFile& prefs();
    juce::File presetDir() const;
    Eq7Processor& proc;
    std::unique_ptr<juce::PropertiesFile> props;
    std::map<juce::String, float> sent; std::set<juce::String> inGesture;
    int fftOrder = 12; std::unique_ptr<juce::dsp::FFT> fft; std::vector<float> fftBuf, window;
    bool rackView = false; int zoom = 100;
    std::unique_ptr<juce::WebBrowserComponent> web;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Eq7Editor)
};
