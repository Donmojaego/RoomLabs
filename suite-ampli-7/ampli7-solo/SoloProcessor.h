#pragma once

#include "../source/engine/Ampli7Engine.h"
#include "RLLicense.h"
#include <juce_audio_processors/juce_audio_processors.h>
#include <atomic>

class Ampli7SoloProcessor : public juce::AudioProcessor {
public:
    static constexpr int kNumFxSlots = 3;

    Ampli7SoloProcessor();
    ~Ampli7SoloProcessor() override = default;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}

    bool isBusesLayoutSupported(const BusesLayout& layouts) const override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.6; }

    int getNumPrograms() override { return 5; }
    int getCurrentProgram() override { return currentPreset_.load(); }
    void setCurrentProgram(int index) override;
    const juce::String getProgramName(int index) override;
    void changeProgramName(int, const juce::String&) override {}

    void getStateInformation(juce::MemoryBlock& destData) override;
    void setStateInformation(const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState& getAPVTS() noexcept { return apvts_; }
    rla::Ampli7Telemetry getTelemetry() const noexcept { return engine_.getTelemetry(); }
    rl::License& getLicense() noexcept { return license_; }

    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

private:
    void syncEngineFromParams();

    struct FxSlotPtrs {
        std::atomic<float>* type = nullptr;
        std::atomic<float>* bypass = nullptr;
        std::atomic<float>* p1 = nullptr;
        std::atomic<float>* p2 = nullptr;
        std::atomic<float>* p3 = nullptr;
    };

    struct CachedParams {
        std::atomic<float>* inputDb = nullptr;
        std::atomic<float>* outputDb = nullptr;
        std::atomic<float>* ampModel = nullptr;
        std::atomic<float>* power = nullptr;
        std::atomic<float>* analog = nullptr;
        std::atomic<float>* gain = nullptr;
        std::atomic<float>* bass = nullptr;
        std::atomic<float>* middle = nullptr;
        std::atomic<float>* treble = nullptr;
        std::atomic<float>* presence = nullptr;
        std::atomic<float>* master = nullptr;
        std::array<FxSlotPtrs, kNumFxSlots> fx{};
    } p_;

    juce::AudioProcessorValueTreeState apvts_;
    rla::Ampli7Engine engine_;
    rl::License license_;
    std::atomic<int> currentPreset_ { 0 };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(Ampli7SoloProcessor)
};
