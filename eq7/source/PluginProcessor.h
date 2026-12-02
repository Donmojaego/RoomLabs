#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "RLLicense.h"
#include "engine/EqEngine.h"

class Eq7Processor : public juce::AudioProcessor
{
public:
    Eq7Processor();
    void prepareToPlay (double sampleRate, int) override { engine.prepare (sampleRate); readParams(); engine.reset(); }
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& l) const override
    { const auto o = l.getMainOutputChannelSet(); return (o == juce::AudioChannelSet::stereo() || o == juce::AudioChannelSet::mono()) && l.getMainInputChannelSet() == o; }
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    void processBlockBypassed (juce::AudioBuffer<float>&, juce::MidiBuffer&) override {}
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "EQ7"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0.1; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return "EQ7"; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;
    juce::AudioParameterBool* getBypassParameter() const override { return dynamic_cast<juce::AudioParameterBool*> (state.getParameter ("bypass")); }

    juce::AudioProcessorValueTreeState state;
    eq7::Engine engine;
    rl::License license;
    juce::var ui;                         // état d'interface propre au projet (design, vue, A/B…) — hors paramètres audio
    double rate() const { return getSampleRate() > 0 ? getSampleRate() : 48000; }
private:
    void readParams();
    struct BandPtr { std::atomic<float>* f[13] {}; };
    std::array<BandPtr, eq7::kMaxBands> bp;
    std::atomic<float> *lcOn, *lcF, *lcS, *hcOn, *hcF, *hcS, *out, *autoG, *byp;
    bool wasLicensed = true;
};
