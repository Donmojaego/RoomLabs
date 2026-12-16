#pragma once
#include <juce_audio_basics/juce_audio_basics.h>
namespace split {
class EffectsRack {
public:
    void prepare(double rate);
    std::array<float,2> tick(std::array<float,2> input,float speed,float depth,float mix);
private:
    juce::AudioBuffer<float> delay;
    double rate=44100,phase=0;
    int cursor=0;
};
}
