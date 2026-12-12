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
    Parameter{"maskActive","Pas actifs",0,65535,1,65535,"",nullptr,false}
};
constexpr std::array<std::array<unsigned,4>,6> masks {{
    {{0x4111,0x0018,0x5555,0xffff}},{{0xa095,0x2082,0xffff,0xffff}},{{0x0100,0xeeee,0x4104,0xffff}},
    {{0x0101,0x0800,0xffff,0xffff}},{{0x5555,0xaaaa,0xdddd,0xffff}},{{0xf0f0,0xff00,0x8080,0xffff}}
}};
constexpr std::array presets {
    Preset<15>{"Wind-Up",{45,67,48,1,55,3,128,1,50,16,1,4369,8738,21845,65535}},
    Preset<15>{"Vortex 1/8",{69,58,65,2,63,2,128,1,55,16,1,4369,8738,21845,65535}},
    Preset<15>{"Reverse Gust",{55,100,76,3,72,3,116,1,50,16,1,4369,8738,21845,65535}},
    Preset<15>{"Cyclone Gate",{24,25,26,4,68,3,128,1,58,16,1,4369,8738,21845,65535}},
    Preset<15>{"Double Vortex",{70,83,60,5,65,7,128,1,50,12,1,4369,8738,21845,65535}},
    Preset<15>{"Storm Fill",{80,90,51,6,75,4,140,1,50,8,1,4369,8738,21845,65535}}
};
constexpr std::array skinNames {"Storm Chaser","Gravure","Vortex"};
constexpr std::array skinRatio {.745f,.728f,.743f};
constexpr std::array<unsigned,3> accent{0xffffba52,0xffed9956,0xff6ee4ff};
constexpr std::array<std::array<Slot,5>,3> slots {{
    {{{0,.147f,.888f,.046f},{1,.323f,.888f,.046f},{2,.496f,.888f,.046f},{3,.667f,.888f,.046f},{4,.852f,.888f,.057f}}},
    {{{0,.113f,.617f,.047f},{1,.280f,.617f,.047f},{2,.716f,.617f,.047f},{3,.499f,.616f,.094f},{4,.883f,.617f,.047f}}},
    {{{0,.170f,.835f,.025f},{1,.338f,.835f,.025f},{2,.501f,.835f,.025f},{3,.670f,.835f,.025f},{4,.840f,.835f,.025f}}}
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
                if((reverse||repeats)&&sizes[old]>1) {
                    const auto sample=[&](float t) {
                        const float pos=std::clamp(t,0.0f,1.0f)*static_cast<float>(sizes[old]-1);
                        const auto a=static_cast<size_t>(pos), b=std::min(a+1,sizes[old]-1);
                        return std::lerp(recent[a],recent[b],pos-static_cast<float>(a));
                    };
                    wet=reverse?std::lerp(repeats?sample(forward):dry,sample(1-forward),p[1]*.01f):sample(forward);
                    if(repeats) {
                        const float t=std::clamp(std::min(forward,1-forward)/.075f,0.0f,1.0f);
                        wet=std::lerp(dry,wet,t);
                    }
                }
                wet=std::lerp(transition[ch],wet*gateEnv,switchBlend);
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
