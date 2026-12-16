#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "DSP/StemVoice.h"
#include "DSP/EffectsRack.h"

namespace split {
const std::array<juce::String,stemCount>& stemNames();
juce::String stemId(int stem, juce::StringRef suffix);
class Processor final : public juce::AudioProcessor {
public:
    Processor();
    const juce::String getName() const override { return "SPLIT ROOM"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 2; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return {}; }
    void changeProgramName(int,const juce::String&) override {}
    bool hasEditor() const override { return true; }
    juce::AudioProcessorEditor* createEditor() override;
    bool isBusesLayoutSupported(const BusesLayout&) const override;
    void prepareToPlay(double,int) override;
    void releaseResources() override {}
    void processBlock(juce::AudioBuffer<float>&,juce::MidiBuffer&) override;
    void getStateInformation(juce::MemoryBlock&) override;
    void setStateInformation(const void*,int) override;
    bool separate(const juce::File&);
    void trigger(int note,float velocity,bool start);
    juce::AudioProcessorValueTreeState state;
    StemSeparatorEngine separator;
    std::array<std::atomic<float>,2> levels{};
private:
    struct KeyboardEvent { int note; float velocity; bool on; };
    void dispatch(int channel,int note,float velocity,bool on,const Bank*,const std::array<VoiceSettings,5>&,const juce::ADSR::Parameters&);
    juce::AbstractFifo keyboardQueue{128};
    std::array<KeyboardEvent,128> keys{};
    std::atomic<bool> clearKeys{false};
    std::array<StemVoice,32> voices{};
    EffectsRack rack;
    std::array<std::atomic<float>*,5> reverseParams{};
    double rate=44100,standaloneBeat=0;
    int nextVoice=0;
    bool stuttering=false;
    int currentDivision=0;
    long long previousCell=-1;
    std::array<std::array<std::atomic<float>*,5>,5> trackParams{};
    std::array<std::atomic<float>*,15> controls{};
    juce::SmoothedValue<float> master;
    const Bank* loaded=nullptr;
};
}
