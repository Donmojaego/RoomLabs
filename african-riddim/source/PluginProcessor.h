#pragma once
#include "NoteGuard.h"
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_utils/juce_audio_utils.h>
#include "engine/AfricanEngine.h"
#include "RLLicense.h"
#include <array>

class AfricanProcessor : public juce::AudioProcessor
{
public:
    AfricanProcessor();
    void prepareToPlay (double sampleRate, int) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override;
    const juce::String getName() const override { return "African Riddim"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 4.0; }

    // un programme par instrument (106), dans l'ordre figé du catalogue
    int getNumPrograms() override { return afr::kNumInst; }
    int getCurrentProgram() override;
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState state;
    juce::MidiKeyboardState keyboard;            // notes jouées depuis l'interface
    afr::Feedback& feedback() { return engine.fb; }
    rl::License license;                        // Moonbase (réglages : licensing.json)
    juce::var getProjectUi() const;
    void setProjectUi (const juce::String& key, const juce::var& value);
    void setMultiPerc (bool on, int count, const std::array<int, 4>& slots);
    juce::var getMultiPerc() const;
    // banques de samples : CC0 intégrée + banque de test installée à part
    juce::var bankInfo() const;
    bool instrumentAvailable (int i) const { return engine.instrumentAvailable (i); }
    static juce::Array<juce::File> testBankLocations();

private:
    afr::SampleLib libCc0, libTest;   // déclarées avant l'engine : elles vivent plus longtemps que lui
    juce::File testBankFile;
    afr::Engine engine;
    std::array<std::atomic<float>*, 9> rp {};
    int lastInstrument = -1;
    NoteGuard guard;
    bool wasLicensed = true;
    std::atomic<bool> multiMode { false };
    std::atomic<int> multiCount { 3 };
    std::array<std::atomic<int>, 4> multiInst { 8, 10, 20, 24 };
    juce::CriticalSection uiLock;
    juce::NamedValueSet projectUi;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AfricanProcessor)
};
