#pragma once
#include "../AI/StemSeparatorEngine.h"
namespace split {
struct VoiceSettings { float pitch, gain; bool reverse, fx; };
struct StemVoice {
    juce::ADSR envelope;
    int note = -1, triggerNote = -1, channel = 0, stem = 0;
    double position = 0, increment = 1;
    float velocity = 0;
    void start(int key, int midiChannel, int row, float strength, double rate, const juce::ADSR::Parameters& adsr, int length, bool reverse);
    void reset();
    void setPitch(float semitones, double rate);
    std::array<float, 2> tick(const Bank&, VoiceSettings, double rate, bool stutter, int division, int reverseMode, double beat, double bar);
};
}
