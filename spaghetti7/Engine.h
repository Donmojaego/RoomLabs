#pragma once
#include "../roomlabs-studio/Sound.h"

namespace spaghetti {
struct Patch {
    int family=0,source=-1,division=4,steps=16,gate=70;
    unsigned pattern=0xffff;
    float attack=.006f,decay=.11f,sustain=.55f,release=.07f,cutoff=820.f,macro=.15f;
};
constexpr bool compatible(int source,int destination){
    return source>=0&&source<6&&destination>=0&&destination<6&&(source<3)==(destination<3);
}

class Engine {
public:
    void prepare(float newRate){
        rate=newRate;
        effects.prepare(rate);
        for(auto& d:repeat)d.assign(size_t(rate),0.f);
        reset();
    }
    void reset(){
        voices={};pedals={};bends={};effects.reset();sequence=0;write=0;pulse=1.f;lastCell=-1;readHead=0;
        for(auto& d:repeat)std::fill(d.begin(),d.end(),0.f);
    }
    void configure(Patch patch, float bpm, float clock, bool input, bool output, float level, unsigned long long connections) {
        cfg=patch;tempo=bpm;sequence=clock;routes=connections;
        targetGain=input&&output?level:0.f;
    }
    void noteOn(int note,int channel,float vel){
        auto slot=std::find_if(voices.begin(),voices.end(),[](auto& v){return !v.active;});
        if(slot==voices.end())slot=std::min_element(voices.begin(),voices.end(),[](auto& a,auto& b){return a.env<b.env;});
        *slot={};slot->note=note;slot->channel=channel;slot->velocity=vel;slot->active=slot->held=true;
    }
    void noteOff(int note,int channel){
        for(auto& v:voices)if(v.note==note&&v.channel==channel)v.held=false;
    }
    void allOff(int ch,bool hard){
        for(auto& v:voices)if(v.channel==ch){v.held=false;if(hard)v.active=false;}
        pedals[ch]=false;
    }
    void resetControllers(int ch){pedals[ch]=false;bends[ch]=0.f;}
    void releaseAll(bool immediate){
        for(int channel=1;channel<=16;++channel){allOff(channel,immediate);resetControllers(channel);}
    }
    void bend(int ch,float v){bends[ch]=v;}
    void sustain(int ch,bool on){pedals[ch]=on;}
    void pressure(int,float) {}
    std::array<float,2> tick(){
        const int family=cfg.source>=0?cfg.source:cfg.family;
        std::array<float,2> dry{};
        const float lfo=std::sin(sequence*1.41f);
        for(auto& v:voices)if(v.active){
            if(!v.held&&!pedals[v.channel]){
                v.stage=2;v.env*=std::exp(-5.f/(rate*std::max(.007f,cfg.release)));
                if(v.env<.00008f){v.active=false;continue;}
            }else if(v.stage==0){
                v.env+=1.f/(rate*std::max(.002f,cfg.attack));
                if(v.env>=1.f){v.env=1.f;v.stage=1;}
            }else v.env+=(cfg.sustain-v.env)*std::min(1.f,4.f/(rate*cfg.decay));
            const float f=440.f*std::exp2((v.note+bends[v.channel]*2.f-69.f)/12.f);
            v.phase+=f/rate;
            if(v.phase>=4.f)v.phase-=4.f;
            const float a=v.phase,decay=std::exp(-v.time/std::max(.025f,cfg.decay));
            const float macro=std::clamp(cfg.macro+((routes&(1ull<<29))?lfo*.24f:0.f)
                                        +((routes&(1ull<<35))?v.velocity*.25f:0.f),0.f,1.f);
            const float sine=sinWave(a);
            const float saw=tables.wave(1,a-std::floor(a),f,rate);
            const float square=tables.wave(2,a-std::floor(a),f,rate);
            float left=sine,right=sine;
            switch(family){
                case 0:left=right=.64f*saw+.24f*sinWave(a*.5f)+.12f*square;break;
                case 1:left=right=std::lerp(sine,tables.wave(4,a-std::floor(a),f,rate),macro*.82f);break;
                case 2:left=.62f*sine+.23f*sinWave(2*a+.13f)+.14f*sinWave(.5f*a);
                       right=.62f*sine+.23f*sinWave(2*a+.29f)+.14f*sinWave(.5f*a);break;
                case 3:left=right=std::tanh((saw+.33f*square+.15f*sinWave(2*a)+.014f*sinWave(31.73f*a))*(1.3f+2.f*macro))*.78f;break;
                case 4:left=right=(.7f*sine+.26f*decay*sinWave(2.756f*a)+.11f*decay*decay*sinWave(5.1f*a))*decay;break;
                case 5:left=right=.68f*sine+.16f*sinWave(a*.5f)+.07f*sinWave(a*.25f)+.09f*macro*saw;break;
                case 6:left=sinWave(a+sinWave(2*a+sinWave(3*a)*.12f)*macro*v.velocity*decay*.5f);
                       right=left*.75f+.25f*sinWave(a+sinWave(4*a)*macro*decay*.31f);break;
                case 7:left=right=std::lerp(saw,square,macro);break;
            }
            if(routes&0x1c0u){left=right=saw;}
            if(routes&0x7000u){left=right=.64f*square+.24f*sine;}
            float cutoff=cfg.cutoff;
            if(routes&(1ull<<21))cutoff*=std::exp2(lfo*2.f);
            if(routes&(1ull<<27))cutoff*=std::exp2(v.env);
            if(routes&(1ull<<33))cutoff*=std::exp2(v.velocity);
            const float alpha=1.f-std::exp(-6.2831853f*std::min(cutoff,.4f*rate)/rate);
            const float amp=v.env*v.velocity*.19f*((routes&(1ull<<22))?.66f+.34f*lfo:1.f);
            v.low[0]+=(left-v.low[0])*alpha;
            v.low[1]+=(right-v.low[1])*alpha;
            dry[0]+=v.low[0]*amp;dry[1]+=v.low[1]*amp;
            v.time+=1.f/rate;
        }
        if(cfg.family==7){
            const float length=float(cfg.division)*.25f;
            const float grid=sequence*length;
            const int cell=std::max(0,int(grid));
            const int step=cell%cfg.steps;
            const float gate=(grid-std::floor(grid))<float(cfg.gate)*.01f
                &&(cfg.pattern&(1ull<<step))?1.f:0.f;
            pulse+=(gate-pulse)*std::min(1.f,190.f/rate);
            if(cfg.source>=0&&!repeat[0].empty()){
                const size_t size=repeat[0].size();
                const size_t lengthSamples=std::clamp(size_t(rate*60.f/(tempo*length)),size_t(1),size-1);
                if(lastCell!=cell)readHead=(write+size-lengthSamples)%size;
                const float weight=cfg.macro*pulse;
                for(size_t channel=0;channel<2;++channel){
                    const float captured=repeat[channel][readHead];
                    repeat[channel][write]=dry[channel];
                    dry[channel]=std::lerp(dry[channel]*pulse,captured,weight);
                }
                write=(write+1)%size;
                readHead=(readHead+1)%size;
                lastCell=cell;
            }else{
                for(auto& channel:dry)channel*=pulse;
            }
        }
        sequence+=tempo/(60.f*rate);
        const auto wet=effects.process(dry,family==1||family==6?.3f:.08f,
                                        family==6?.23f:.02f,family==2?.40f:.12f,210.f,1.f);
        gain+=(targetGain-gain)*std::min(1.f,175.f/rate);
        return {std::tanh((dry[0]+wet[0])*gain),std::tanh((dry[1]+wet[1])*gain)};
    }
private:
    static float sinWave(float phase){return std::sin(6.2831853f*phase);}
    struct Voice{
        std::array<float,2> low{};
        float phase=0,env=0,velocity=0,time=0;
        int note=60,channel=1,stage=0;
        bool active=false,held=false;
    };
    studio::Tables tables;
    studio::Ambience effects;
    std::array<Voice,32> voices{};
    std::array<bool,17> pedals{};
    std::array<float,17> bends{};
    Patch cfg;
    float rate=48000.f,tempo=120.f,sequence=0.f,targetGain=1.f,gain=1.f,pulse=1.f;
    unsigned long long routes=0;
    std::array<std::vector<float>,2> repeat;
    size_t write=0,readHead=0;
    int lastCell=-1;
};
}
