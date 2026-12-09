#pragma once
// SIFLOR DSR — processeur JUCE (paramètres automatisables, presets d'usine, télémétrie pour l'animation)
#include <juce_audio_processors/juce_audio_processors.h>
#include "RLLicense.h"
#include "engine/SiflorEngine.h"

class SiflorProcessor : public juce::AudioProcessor
{
public:
    SiflorProcessor();
    void prepareToPlay (double sr, int block) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "SIFLOR DSR"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }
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
    sf::Engine engine;
    int currentPreset = 0;
    juce::var ui;                              // layout choisi pour ce projet
private:
    std::vector<float> scratch[2];
    std::atomic<float>* pThr {}, * pRange {}, * pFocus {}, * pMode {}, * pDelta {}, * pHq {}; bool latHq = false;   // pointeurs mis en cache
    bool licOk = true;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SiflorProcessor)
};
