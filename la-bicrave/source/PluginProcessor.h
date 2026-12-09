#pragma once
// LA BICRAVE — processeur JUCE (instrument MIDI : paramètres automatisables, presets d'usine liés à une famille / un skin)
#include <juce_audio_processors/juce_audio_processors.h>
#include "RLLicense.h"
#include "engine/BicraveEngine.h"

class BicraveProcessor : public juce::AudioProcessor
{
public:
    BicraveProcessor();
    void prepareToPlay (double sr, int block) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "LA BICRAVE"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 8.0; }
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
    bc::Engine engine;
    int currentPreset = 0;
    std::atomic<int> family { 0 };            // famille = skin (suit toujours le preset chargé)
    juce::var ui;                              // layout choisi pour ce projet
private:
    std::vector<float> scratch[2];
    std::vector<std::atomic<float>*> raw;   // pointeurs mis en cache, dans l'ordre de kIds (aucune chaîne dans processBlock)
    bc::Params current;
    bool licOk = true;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (BicraveProcessor)
};
