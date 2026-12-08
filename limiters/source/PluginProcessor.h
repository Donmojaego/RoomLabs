#pragma once
// L7 / L701 — même code, deux plugins : RL_IS_L701 = 1 pour le L701 (loudness + 4 modes de réponse).
#include <juce_audio_processors/juce_audio_processors.h>
#include "RLLicense.h"
#include "engine/LimiterEngine.h"

#ifndef RL_IS_L701
 #define RL_IS_L701 0
#endif

class LimiterProcessor : public juce::AudioProcessor
{
public:
    LimiterProcessor();
    void prepareToPlay (double sampleRate, int block) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& l) const override
    { const auto o = l.getMainOutputChannelSet(); return (o == juce::AudioChannelSet::stereo() || o == juce::AudioChannelSet::mono()) && l.getMainInputChannelSet() == o; }
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    void processBlockBypassed (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return RL_IS_L701 ? "L701" : "L7"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0.01; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return getName(); }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;
    juce::AudioParameterBool* getBypassParameter() const override { return dynamic_cast<juce::AudioParameterBool*> (state.getParameter ("bypass")); }

    juce::AudioProcessorValueTreeState state;
    rl7::Engine engine;
    rl::License license;
    juce::var ui;                         // état d'interface du projet (layout) — hors paramètres audio
    std::atomic<bool> resetLoudness { false };
private:
    std::atomic<float> *inP, *ceilP, *relP, *loudOnP = nullptr, *targetP = nullptr, *modeP = nullptr;
    bool wasLicensed = true, wasPlaying = false, wasBypassed = false;
    juce::AudioBuffer<float> delayBypass; int dbW = 0;
};
