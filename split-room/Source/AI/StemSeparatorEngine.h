#pragma once
#include <juce_audio_formats/juce_audio_formats.h>
#include <array>
#include <atomic>

namespace split {
constexpr int stemCount = 5, previewSize = 192, sourceRate = 44100;
struct Bank {
    std::array<juce::AudioBuffer<float>, stemCount> stems;
    std::array<std::array<float, previewSize>, stemCount> waveform{};
    juce::String status;
};
class StemSeparatorEngine final : private juce::Thread {
public:
    StemSeparatorEngine();
    ~StemSeparatorEngine() override;
    bool request(juce::File audio, juce::File model);
    const Bank* acquireOnAudioThread();
    int audioSlot = -1;
    juce::String status();
    std::array<std::array<float, previewSize>, stemCount> previews();
    std::atomic<float> progress{0};
private:
    void run() override;
    // The producer only writes a free slot. The audio thread returns the retired slot after its voices are reset.
    enum SlotState { free, writing, ready, playing };
    struct Slot { std::atomic<int> state{free}; Bank bank; };
    std::array<Slot, 3> slots;
    juce::CriticalSection requestMutex;
    juce::File inputFile, modelFile;
    juce::String message;
    decltype(Bank::waveform) display{};
    std::atomic<bool> busy{false};
};
}
