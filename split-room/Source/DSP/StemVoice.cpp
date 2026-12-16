#include "StemVoice.h"
namespace split {
void StemVoice::start(int key,int midiChannel,int row,float strength,double rate,const juce::ADSR::Parameters& adsr,int length,bool reverse) {
    reset(); note=key; channel=midiChannel; stem=row; velocity=strength;
    position=reverse?length-1:0; envelope.setSampleRate(rate); envelope.setParameters(adsr); envelope.noteOn();
}
void StemVoice::reset(){note=-1;envelope.reset();}
void StemVoice::setPitch(float semitones,double rate){
    increment=std::exp2((note-36-12*stem+semitones)/12.0)*sourceRate/rate;
}
std::array<float,2> StemVoice::tick(const Bank& bank,VoiceSettings p,double rate,bool stutter,int division,int reverseMode,double beat,double bar){
    if(note<0)return {};
    const auto& audio=bank.stems[stem];const int n=audio.getNumSamples();
    if(n<2||!envelope.isActive()){reset();return {};}
    const double step=increment;
    double read=position;
    const double beatFrames=beat*rate*step;
    double previous=read;
    float crossfade=1.f;
    if(stutter&&p.fx&&beatFrames>=2) {
        const double cell=beatFrames/(1<<division), half=cell*.5;
        if(half>=2) {
            const double travel=p.reverse?n-1-position:position;
            const double local=std::fmod(std::max(0.0,travel),cell);
            if(local>=half){
                read+=p.reverse?half:-half;
                crossfade=float(std::clamp((local-half)/std::min(half*.1,64.),0.,1.));
            }
        }
    }
    if(reverseMode>0&&p.fx&&beatFrames>=2) {
        const double length=beatFrames*(reverseMode==2?bar*.5:1);
        const double base=std::floor(read/length)*length;
        read=base+length-1-(read-base);
    }
    const auto sample=[&](int ch,double index){
        index=std::clamp(index,0.0,double(n-1));
        const int i=int(index),j=std::min(n-1,i+1);
        return std::lerp(audio.getSample(ch,i),audio.getSample(ch,j),float(index-i));
    };
    const float fade=float(std::clamp(std::min(position,n-1-position)/128.0,0.0,1.0));
    const float gain=envelope.getNextSample()*velocity*p.gain*fade;
    position+=p.reverse?-step:step;
    if(position<0||position>=n)reset();
    return {gain*std::lerp(sample(0,previous),sample(0,read),crossfade),
            gain*std::lerp(sample(1,previous),sample(1,read),crossfade)};
}
}
