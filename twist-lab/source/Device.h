#pragma once
#include "Controls.h"
#include <vector>

namespace device {
using namespace rlpanel;
constexpr double tail=.02;
constexpr std::array divisions {"1/2","1/4","1/8","1/16","1/32","1/64","1/4 T","1/8 T","1/16 T","1/32 T"};
constexpr std::array beats {2.0,1.0,.5,.25,.125,.0625,2.0/3,1.0/3,1.0/6,1.0/12};
constexpr std::array binary {"Arrêt","Marche"};
constexpr std::array patterns {"Custom","Wind-Up","Vortex","Reverse","Cyclone","Double Vortex","Storm Fill"};
constexpr std::array parameters {
    Parameter{"stutter","Stutter",0,100,1,42,"%"},
    Parameter{"reverse","Reverse",0,100,1,100,"%"},
    Parameter{"gate","Gate",5,100,1,48,"%"},
    Parameter{"pattern","Motif",0,6,1,1,"",patterns.data()},
    Parameter{"mix","Mix",0,100,1,50,"%"},
    Parameter{"division","Division",0,9,1,3,"",divisions.data()},
    Parameter{"tempo","BPM",30,300,.1f,128,""},
    Parameter{"sync","Synchro",0,1,1,1,"",binary.data()},
    Parameter{"swing","Swing",50,75,.1f,50,"%"},
    Parameter{"length","Pas",1,16,1,16,""},
    Parameter{"run","Lecture",0,1,1,1,"",binary.data()},
    Parameter{"maskStutter","Pas stutter",0,65535,1,4369,"",nullptr,false},
    Parameter{"maskReverse","Pas reverse",0,65535,1,8738,"",nullptr,false},
    Parameter{"maskGate","Pas gate",0,65535,1,21845,"",nullptr,false},
    Parameter{"maskActive","Pas actifs",0,65535,1,65535,"",nullptr,false},
    Parameter{"duck","Duck tempo",0,100,1,0,"%"},Parameter{"tremolo","Tremolo",0,100,1,0,"%"},
    Parameter{"time1","Temps 1–4",0,65535,1,0,"",nullptr,false},Parameter{"time2","Temps 5–8",0,65535,1,0,"",nullptr,false},
    Parameter{"time3","Temps 9–12",0,65535,1,0,"",nullptr,false},Parameter{"time4","Temps 13–16",0,65535,1,0,"",nullptr,false},
    Parameter{"amp1","Gain 1–4",0,65535,1,0,"",nullptr,false},Parameter{"amp2","Gain 5–8",0,65535,1,0,"",nullptr,false},
    Parameter{"amp3","Gain 9–12",0,65535,1,0,"",nullptr,false},Parameter{"amp4","Gain 13–16",0,65535,1,0,"",nullptr,false}
};
template<class P> float curvePoint(const P& p,int offset,int step){
    return ((static_cast<unsigned>(p[offset+step/4])>>((step%4)*4))&15u)/15.f;
}
constexpr std::array<std::array<unsigned,4>,6> masks {{
    {{0x4111,0x0018,0x5555,0xffff}},{{0xa095,0x2082,0xffff,0xffff}},{{0x0100,0xeeee,0x4104,0xffff}},
    {{0x0101,0x0800,0xffff,0xffff}},{{0x5555,0xaaaa,0xdddd,0xffff}},{{0xf0f0,0xff00,0x8080,0xffff}}
}};
constexpr std::array presets {
    Preset<25>{"Wind-Up",{45,67,48,1,55,3,128,1,50,16,1,4369,8738,21845,65535}},
    Preset<25>{"Vortex 1/8",{69,58,65,2,63,2,128,1,55,16,1,4369,8738,21845,65535}},
    Preset<25>{"Reverse Gust",{55,100,76,3,72,3,116,1,50,16,1,4369,8738,21845,65535}},
    Preset<25>{"Cyclone Gate",{24,25,26,4,68,3,128,1,58,16,1,4369,8738,21845,65535}},
    Preset<25>{"Double Vortex",{70,83,60,5,65,7,128,1,50,12,1,4369,8738,21845,65535}},
    Preset<25>{"Storm Fill",{80,90,51,6,75,4,140,1,50,8,1,4369,8738,21845,65535}},
    Preset<25>{"Offbeat Pump",{0,0,85,0,100,3,128,1,50,16,1,0,0,0,65535,78,0,0,0,0,0,0,0,0,0}},
    Preset<25>{"Tremolo Steps",{14,0,100,0,78,2,114,1,54,16,1,4369,0,0,65535,0,68,0,0,0,0,0x6210,0x3100,0x6210,0x3100}},
    Preset<25>{"Time Shards",{65,35,60,0,78,3,132,1,50,16,1,0x8888,0x4020,0x1010,65535,18,0,0x0420,0x0601,0x0013,0x0840,0x1030,0,0x3100,0x0010}}
};
constexpr std::array skinNames {"Storm Chaser","Gravure","Vortex"};
constexpr std::array skinRatio {1.7097f,1.7097f,1.7097f};
constexpr std::array<unsigned,3> accent{0xffffba52,0xffed9956,0xff6ee4ff};
constexpr std::array<std::array<Slot,5>,3> slots {{
    {{{0,.0698f,.7645f,.0264f},{1,.1679f,.7645f,.0264f},{2,.2660f,.7645f,.0264f},{3,.3642f,.7645f,.0264f},{4,.4623f,.7645f,.0264f}}},
    {{{0,.0698f,.7645f,.0264f},{1,.1679f,.7645f,.0264f},{2,.2660f,.7645f,.0264f},{3,.3642f,.7645f,.0264f},{4,.4623f,.7645f,.0264f}}},
    {{{0,.0698f,.7645f,.0264f},{1,.1679f,.7645f,.0264f},{2,.2660f,.7645f,.0264f},{3,.3642f,.7645f,.0264f},{4,.4623f,.7645f,.0264f}}}
}};

template<class P> std::array<unsigned,4> pattern(const P& p) {
    const auto selected=std::clamp(static_cast<int>(p[3]),0,6);
    if(selected>0) return masks[static_cast<size_t>(selected-1)];
    return {static_cast<unsigned>(p[11]),static_cast<unsigned>(p[12]),
            static_cast<unsigned>(p[13]),static_cast<unsigned>(p[14])};
}

class Engine {
public:
    void prepare(double sr) {
        rate=std::max(sr,1.0);
        for(auto& channel:loops)
            for(auto& slice:channel) slice.assign(static_cast<size_t>(rate*5.25)+4,0.0f);
        sizes.fill(0); slot=0; lastStep=sentinel; freePhase=0; wetMix=-1; prev={}; transition={};
    }
    template<class P> Meter process(float* const* audio,int channels,int samples,const P& p,const Transport& clock,bool bypass) {
        Meter meter;
        if(channels<1||loops[0][0].empty()) return meter;
        const auto mask=pattern(p);
        const int length=std::clamp(static_cast<int>(p[9]),1,16);
        const double divisor=beats[static_cast<size_t>(std::clamp(static_cast<int>(p[5]),0,9))];
        const double tempo=std::clamp(p[7]>.5f&&clock.hasPpq?clock.bpm:static_cast<double>(p[6]),30.0,300.0);
        const double delta=tempo/(60.0*rate*divisor);
        const bool sync=p[7]>.5f&&clock.hasPpq&&clock.playing;
        const bool running=p[10]>.5f;
        const float blend=running&&!bypass?p[4]*.01f:0;
        const float smooth=static_cast<float>(-std::expm1(-1.0/(rate*.012)));
        if(wetMix<0) wetMix=blend;
        const double first=p[8]*.02;
        for(int i=0;i<samples;++i) {
            const double phase=sync?clock.ppq/divisor+i*delta:freePhase;
            if(!sync&&running) freePhase+=delta;
            const auto pair=static_cast<long long>(std::floor(phase*.5));
            const double pairPos=phase-2*pair;
            const bool odd=pairPos>=first;
            const auto step=pair*2+(odd?1:0);
            const int index=static_cast<int>(((step%length)+length)%length);
            const float progress=static_cast<float>((pairPos-(odd?first:0.0))/(odd?2.0-first:first));
            if(lastStep!=step) {
                if(lastStep!=sentinel&&step!=lastStep+1)
                    sizes.fill(0);
                slot=1-slot;
                sizes[slot]=0;
                lastStep=step;
                transition=prev;
            }
            const int old=1-slot;
            const bool enabled=(mask[3]&(1u<<index))!=0;
            const bool repeats=enabled&&(mask[0]&(1u<<index))!=0;
            const bool reverse=enabled&&(mask[1]&(1u<<index))!=0;
            const bool gate=enabled&&(mask[2]&(1u<<index))!=0;
            const float forward=repeats?std::fmod(progress*(1+std::floor(p[0]*.05f)),1.0f):progress;
            const float gateEdge=std::max(.02f,static_cast<float>(delta*rate*.005));
            const float gateEnv=gate?std::clamp((p[2]*.01f-progress)/gateEdge,0.0f,1.0f):1.0f;
            const float switchBlend=std::clamp(progress/gateEdge,0.0f,1.0f);
            wetMix+=smooth*(blend-wetMix);
            for(int ch=0;ch<channels;++ch) {
                const float dry=audio[ch][i];
                auto& recent=loops[ch][old];
                auto& current=loops[ch][slot];
                if(sizes[slot]<current.size()) current[sizes[slot]]=dry;
                float wet=dry;
                const int next=(index+1)%length;
                const float timeOffset=std::lerp(curvePoint(p,17,index),curvePoint(p,17,next),progress);
                if((reverse||repeats||timeOffset>0)&&sizes[old]>1) {
                    const auto sample=[&](float t) {
                        const float pos=std::clamp(t,0.0f,1.0f)*static_cast<float>(sizes[old]-1);
                        const auto a=static_cast<size_t>(pos), b=std::min(a+1,sizes[old]-1);
                        return std::lerp(recent[a],recent[b],pos-static_cast<float>(a));
                    };
                    const float position=std::clamp(forward-timeOffset,0.f,1.f);
                    wet=reverse?std::lerp(repeats||timeOffset>0?sample(position):dry,sample(1-position),p[1]*.01f):sample(position);
                    if(repeats) {
                        const float t=std::clamp(std::min(forward,1-forward)/.075f,0.0f,1.0f);
                        wet=std::lerp(dry,wet,t);
                    }
                }
                const double beat=phase*divisor;
                const float quarter=static_cast<float>(beat-std::floor(beat));
                const float duck=1.f-p[15]*.01f*std::exp(-quarter*7.f);
                const float tremolo=1.f-p[16]*.005f*(1.f-std::cos(progress*2*pi));
                const float gainCurve=1.f-std::lerp(curvePoint(p,21,index),curvePoint(p,21,next),progress);
                wet=std::lerp(transition[ch],wet*gateEnv*duck*tremolo*gainCurve,switchBlend);
                prev[ch]=wet;
                audio[ch][i]=std::lerp(dry,wet,wetMix);
                if(ch==0) meter.left=std::max(meter.left,std::abs(audio[ch][i]));
                else meter.right=std::max(meter.right,std::abs(audio[ch][i]));
            }
            if(sizes[slot]<loops[0][slot].size()) ++sizes[slot];
            meter.activity=std::max(meter.activity,enabled?wetMix:0);
            meter.step=running?index:-1;
        }
        if(channels==1) meter.right=meter.left;
        return meter;
    }
private:
    static constexpr long long sentinel=-9223372036854775807LL;
    std::array<std::array<std::vector<float>,2>,2> loops;
    std::array<size_t,2> sizes {};
    std::array<float,2> prev {},transition {};
    int slot=0;
    long long lastStep=sentinel;
    double rate=48000,freePhase=0;
    float wetMix=-1;
};
}
