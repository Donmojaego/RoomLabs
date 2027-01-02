#pragma once

#include "../source/engine/Ampli7Engine.h"
#include "RLLicense.h"
#include <juce_audio_processors/juce_audio_processors.h>

class Ampli7RackFX3Processor : public juce::AudioProcessor {
public:
    static constexpr int kNumSlots = 5;

    Ampli7RackFX3Processor();
    ~Ampli7RackFX3Processor() override = default;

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
    double getTailLengthSeconds() const override { return 0.9; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return "Default"; }
    void changeProgramName(int, const juce::String&) override {}

    void getStateInformation(juce::MemoryBlock& destData) override;
    void setStateInformation(const void* data, int sizeInBytes) override;

    void swapPedalSlots(int a, int b);

    juce::AudioProcessorValueTreeState& getAPVTS() noexcept { return apvts_; }
    rla::Ampli7Telemetry getTelemetry() const noexcept { return engine_.getTelemetry(); }
    rl::License& getLicense() noexcept { return license_; }

    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

private:
    void syncEngineFromParams();

    struct SlotPtrs {
        std::atomic<float>* id = nullptr;
        std::atomic<float>* bypass = nullptr;
        std::atomic<float>* p1 = nullptr;
        std::atomic<float>* p2 = nullptr;
        std::atomic<float>* p3 = nullptr;
        std::atomic<float>* p4 = nullptr;
        std::atomic<float>* p5 = nullptr;
        std::atomic<float>* p6 = nullptr;
    };

    struct CachedParams {
        std::atomic<float>* inputDb = nullptr;
        std::atomic<float>* outputDb = nullptr;
        std::atomic<float>* mute = nullptr;
        std::atomic<float>* bypassAll = nullptr;
        std::atomic<float>* prePost = nullptr;
        std::atomic<float>* syncTempo = nullptr;
        std::atomic<float>* tempoBpm = nullptr;
        std::atomic<float>* viewMode = nullptr;
        std::atomic<float>* tunerMute = nullptr;
        std::atomic<float>* tunerRefHz = nullptr;
        std::atomic<float>* ampModel = nullptr;
        std::atomic<float>* analog = nullptr;
        std::atomic<float>* cabType = nullptr;
        std::atomic<float>* micType = nullptr;
        std::atomic<float>* cabAir = nullptr;
        std::atomic<float>* cabDelayMs = nullptr;
        std::atomic<float>* cabVolDb = nullptr;
        std::atomic<float>* cabPan = nullptr;
        std::array<SlotPtrs, kNumSlots> slots{};
    } p_;

    juce::AudioProcessorValueTreeState apvts_;
    rla::Ampli7Engine engine_;
    rl::License license_;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(Ampli7RackFX3Processor)
};
