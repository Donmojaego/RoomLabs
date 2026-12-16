#include "EffectsRack.h"
namespace split {
void EffectsRack::prepare(double sr){rate=sr;delay.setSize(2,int(rate*.05)+4);delay.clear();cursor=0;phase=0;}
std::array<float,2> EffectsRack::tick(std::array<float,2> input,float speed,float depth,float mix){
    const int n=delay.getNumSamples();if(n<4)return input;
    for(int ch=0;ch<2;++ch){
        delay.setSample(ch,cursor,input[ch]);
        double read=cursor-rate*(.012+.006*depth*std::sin(phase+ch*1.57));
        if(read<0)read+=n;
        const int i=int(read);const float tap=std::lerp(delay.getSample(ch,i),delay.getSample(ch,(i+1)%n),float(read-i));
        input[ch]=std::lerp(input[ch],tap,mix*.5f);
    }
    cursor=(cursor+1)%n;phase+=juce::MathConstants<double>::twoPi*speed/rate;
    if(phase>=juce::MathConstants<double>::twoPi)phase-=juce::MathConstants<double>::twoPi;
    return input;
}
}
