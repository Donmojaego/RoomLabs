#pragma once
// BURGER TRONIC — processeur JUCE (instrument MIDI : paramètres automatisables, presets d'usine, recette, état versionné)
#include <juce_audio_processors/juce_audio_processors.h>
#include "RLLicense.h"
#include "engine/BurgerEngine.h"

class BurgerProcessor : public juce::AudioProcessor
{
public:
    BurgerProcessor();
    void prepareToPlay (double sr, int block) override;
    void releaseResources() override {}
    void reset() override { hostResetPending.store (true); }   // l'hôte (Logic : stop / locate, VST3 : arrêt du traitement) → notes relâchées au bloc suivant
    void processBlockBypassed (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "BURGER TRONIC"; }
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

    void loadPreset (int index);                       // fil de l'interface : écrit les paramètres (automatisation et annulation possibles)
    void loadLayerFromPreset (int layer, int index);   // « preset par couche » : copie la couche correspondante d'un autre preset
    static const juce::StringArray& paramIds();
    juce::AudioProcessorValueTreeState state;
    rl::License license;
    bt::Engine engine;
    int currentPreset = 0;
    juce::var ui;                                      // vue (fermée / ouverte), onglet, préférences de ce projet
    std::atomic<bool> bypassed { false };              // lu par l'interface : animations en pause pendant le bypass
    static constexpr int kStateVersion = 1;
private:
    std::vector<std::atomic<float>*> raw;              // pointeurs mis en cache, dans l'ordre de paramIds() (aucune chaîne dans processBlock)
    bt::Params current;
    bool licOk = true;
    std::atomic<bool> hostResetPending { false };
    float bypassGain = 1.f;                            // fondu de 20 ms à l'entrée / sortie du bypass (aucun clic)
    void readParams();
    void handleMidi (juce::AudioBuffer<float>&, juce::MidiBuffer&, bool notesAllowed);
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (BurgerProcessor)
};
