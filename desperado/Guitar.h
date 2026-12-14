#pragma once
#include "../roomlabs-studio/Sound.h"

namespace desperado {
struct Settings {
    int type,mode;
    float human,slide,vib,gain,tone,presence,mix,comp,eq,mod,delay,reverb;
};

class Guitar {
public:
    void prepare(float rate) {
        sampleRate=rate;
        for(auto& voice:voices)voice.line.resize(size_t(std::ceil(rate/7.5f))+4);
        ambience.prepare(rate);
        reset();
    }
    void reset() {
        for(auto& v:voices)v.active=false;
        pedals.fill(false);
        bends.fill(0.f);
        ambience.reset();
        phase=0;
        previousNote=60;
        serial=0;
        body=0;
    }
    void configure(Settings s) { cfg=s; }
    void noteOn(int note,int ch,float velocity) {
        if(cfg.mode==2){
            pluck(note,ch,note,velocity,0);
            pluck(note+7,ch,note,velocity*.72f,.009f);
            pluck(note+12,ch,note,velocity*.60f,.018f);
        }else{
            const float wait=cfg.mode==0?float(serial%6)*(.002f+cfg.human*.006f):0.f;
            pluck(note,ch,note,velocity,wait);
        }
        previousNote=note;
    }
    void noteOff(int note,int ch) {
        for(auto& v:voices)if(v.active&&v.key==note&&v.channel==ch)v.held=false;
    }
    void sustain(int ch,bool on) {pedals[ch]=on;}
    void bend(int ch,float v) {bends[ch]=v;}
    void pressure(int,float) {}
    void allOff(int ch,bool sound) {
        for(auto& v:voices)if(v.channel==ch){v.held=false;if(sound)v.active=false;}
        pedals[ch]=false;
    }
    std::array<float,2> tick() {
        phase+=5.2f/sampleRate;
        if(phase>=1.f)phase-=1.f;
        const float vibrato=std::sin(phase*6.2831853f)*cfg.vib*.17f;
        float mono=0;
        for(auto& v:voices)if(v.active){
            if(v.wait>0){--v.wait;continue;}
            if(!v.held&&!pedals[v.channel])v.gain*=1.f-14.f/sampleRate;
            if(v.gain<.00012f){v.active=false;continue;}
            v.pitch+=(v.target-v.pitch)*(.004f+(.04f-cfg.slide*.035f));
            const float hz=440.f*std::exp2((v.pitch+vibrato+bends[v.channel]*2.f-69.f)/12.f);
            const float size=float(v.line.size());
            const float delay=std::clamp(sampleRate/hz-.5f,2.f,size-2.f);
            float head=float(v.write)-delay;
            if(head<0)head+=size;
            const size_t a=size_t(head),b=(a+1)%v.line.size();
            const float wave=std::lerp(v.line[a],v.line[b],head-float(a));
            const float damping=std::clamp((cfg.type==0?.50f:cfg.type==1?.25f:.14f)+(.5f-cfg.tone)*.22f,.05f,.75f);
            v.filter=std::lerp(wave,v.filter,damping);
            const float excite=v.excite>0?noise()*.42f:0.f;
            if(v.excite>0)--v.excite;
            v.line[v.write]=v.filter*(cfg.type==2?.9982f:cfg.type==1?.995f:.991f)+excite;
            v.write=(v.write+1)%v.line.size();
            mono+=wave*v.gain*.48f;
        }
        body+=(mono-body)*(.018f+cfg.tone*.14f);
        const float high=mono-body;
        float amp=std::tanh((body+high*(.65f+cfg.presence))*(1.f+cfg.gain*(cfg.type==2?8.f:2.4f)));
        if(cfg.comp>.5f)amp=std::tanh(amp*2.35f)*.71f;
        if(cfg.eq>.5f)amp=(amp+.34f*high)*.90f;
        const float dry=std::lerp(mono,amp,cfg.mix)*.72f;
        const auto wet=ambience.process({dry,dry},cfg.mod*.35f,cfg.delay*.35f,cfg.reverb*.25f,165.f,1.f);
        return {std::tanh(dry+wet[0]),std::tanh(dry+wet[1])};
    }
private:
    struct Voice {
        std::vector<float> line;
        size_t write=0;
        int key=0,channel=0,wait=0,excite=0;
        float gain=0,filter=0,pitch=0,target=0;
        bool active=false,held=false;
        unsigned age=0;
    };
    void pluck(int note,int ch,int key,float velocity,float wait) {
        auto slot=std::find_if(voices.begin(),voices.end(),[](auto& v){return !v.active;});
        if(slot==voices.end())
            slot=std::min_element(voices.begin(),voices.end(),[](auto& a,auto& b){return a.age<b.age;});
        auto& v=*slot;
        const size_t clearLength=std::min(v.line.size(),size_t(sampleRate/(440.f*std::exp2((std::min(note,previousNote)-71.f)/12.f)))+8);
        std::fill(v.line.end()-static_cast<std::ptrdiff_t>(clearLength),v.line.end(),0.f);
        v.write=0;
        v.channel=ch;
        v.key=key;
        v.wait=int(wait*sampleRate);
        v.excite=int(sampleRate/(440.f*std::exp2((note-69.f)/12.f))*.35f)+1;
        v.gain=velocity*(.9f+noise()*cfg.human*.08f);
        v.filter=0;
        v.target=float(note);
        v.pitch=std::lerp(v.target,float(previousNote),cfg.slide*.85f);
        v.age=++serial;
        v.active=v.held=true;
    }
    float noise() {
        rng=rng*1664525u+1013904223u;
        return float(rng>>8)/8388608.f-1.f;
    }
    std::array<Voice,24> voices;
    std::array<bool,17> pedals{};
    std::array<float,17> bends{};
    studio::Ambience ambience;
    Settings cfg{};
    float sampleRate=48000,phase=0,body=0;
    int previousNote=60;
    unsigned serial=0,rng=0x9fe38517u;
};
}
