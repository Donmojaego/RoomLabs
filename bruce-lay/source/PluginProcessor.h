#pragma once
// Bruce Lay — processeur JUCE (paramètres automatisables, tempo de l'hôte, presets d'usine, télémétrie pour l'animation)
#include <juce_audio_processors/juce_audio_processors.h>
#include "RLLicense.h"
#include "engine/BruceEngine.h"

class BruceProcessor : public juce::AudioProcessor
{
public:
    BruceProcessor();
    void prepareToPlay (double sr, int block) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "Bruce Lay"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 20.0; }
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
    bl::Engine engine;
    std::atomic<double> hostBpm { 120.0 };
    std::atomic<bool> hostPlaying { false };
    int currentPreset = 0;
    juce::var ui;                              // layout choisi pour ce projet
private:
    float p (const char* id) const { return state.getRawParameterValue (id)->load (std::memory_order_relaxed); }
    std::vector<float> scratch[2];
    std::atomic<float>* tapP[bl::kTaps] {}; std::atomic<float>* fxP[bl::kTaps] {};   // pointeurs mis en cache : aucune chaîne créée dans processBlock
    bool licOk = true;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (BruceProcessor)
};
