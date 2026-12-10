#pragma once
// A7 CHORUS FLANGER — processeur JUCE (paramètres automatisables, presets d'usine, télémétrie pour l'animation)
#include <juce_audio_processors/juce_audio_processors.h>
#include "RLLicense.h"
#include "engine/A7Engine.h"

class A7Processor : public juce::AudioProcessor
{
public:
    A7Processor();
    void prepareToPlay (double sr, int block) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "A7 CHORUS FLANGER"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0.5; }
    int getNumPrograms() override;
    int getCurrentProgram() override { return currentPreset; }
    void setCurrentProgram (int) override;
    const juce::String getProgramName (int) override;
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    void loadPreset (int index);              // fil de l'interface : écrit les paramètres (automatisation et annulation possibles)
    juce::AudioProcessorValueTreeState state;
    rl::License license;
    a7::Engine engine;
    int currentPreset = 0;
    juce::var ui;                              // layout choisi pour ce projet
private:
    std::vector<float> scratch[2];
    std::vector<std::atomic<float>*> raw;   // pointeurs mis en cache (ordre de kIds)
    bool licOk = true;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (A7Processor)
};
