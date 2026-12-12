#pragma once
#include "Controls.h"
#include <vector>

namespace device {
using namespace rlpanel;
constexpr double tail=.19;
constexpr std::array parameters {
    Parameter{"detuneA","Detune A",-50,50,0.1f,-8,"ct"},
    Parameter{"delayA","Retard A",0,100,0.1f,16,"ms"},
    Parameter{"panA","Pan A",-100,100,1,-65,"%"},
    Parameter{"detuneB","Detune B",-50,50,0.1f,8,"ct"},
    Parameter{"delayB","Retard B",0,100,0.1f,24,"ms"},
    Parameter{"panB","Pan B",-100,100,1,65,"%"},
    Parameter{"mix","Mix",0,100,0.1f,30,"%"},
    Parameter{"voices","Voix",1,4,1,2,""},
    Parameter{"width","Largeur",0,150,1,100,"%"},
    Parameter{"variation","Variation",0,100,1,15,"%"},
    Parameter{"output","Sortie",-24,12,0.1f,0,"dB"},
    Parameter{"sync","Synchro",0,1,1,0,""},
    Parameter{"link","Lier A et B",0,1,1,0,""}
};
constexpr std::array presets {
    Preset<13>{"Tight Double",{-5,10,-32,5,16,32,28,2,75,12,0,0,0}},
    Preset<13>{"Wide Twins",{-10,18,-88,10,26,88,36,2,100,25,0,0,0}},
    Preset<13>{"Slap Pair",{-2,62,-55,4,88,55,33,2,100,9,0,0,0}},
    Preset<13>{"Quad Chorus",{-13,20,-72,14,30,72,41,4,110,44,0,0,0}},
    Preset<13>{"Mono Safe",{-5,20,-18,6,31,18,22,2,28,15,0,0,0}}
};
constexpr std::array skinNames {"Lab Jumeaux","Chambre Cryo","Lab Analogique"};
constexpr std::array skinRatio {0.87f,0.86f,0.88f};
constexpr std::array<unsigned,3> accent {0xff63e8ff,0xffff79af,0xfff0b660};
constexpr std::array<std::array<Slot,7>,3> slots {{
    {{{0,.224f,.600f,.052f},{1,.224f,.708f,.052f},{2,.224f,.825f,.052f},{3,.802f,.600f,.052f},{4,.802f,.708f,.052f},{5,.802f,.825f,.052f},{6,.510f,.770f,.082f}}},
    {{{0,.235f,.838f,.053f},{1,.500f,.838f,.053f},{2,0,0,0},{3,0,0,0},{4,0,0,0},{5,0,0,0},{6,.769f,.840f,.069f}}},
    {{{0,.123f,.853f,.041f},{1,.260f,.853f,.041f},{2,.399f,.853f,.041f},{3,.606f,.853f,.041f},{4,.745f,.853f,.041f},{5,.889f,.853f,.041f},{6,.503f,.636f,.078f}}}
}};
constexpr std::array<Area,3> displays {{{.06f,.484f,.86f,.11f},{.16f,.604f,.68f,.083f},{.05f,.556f,.895f,.106f}}};

class Engine {
public:
    void prepare(double sr) {
        rate=static_cast<float>(std::max(sr,1.0));
        history.assign(static_cast<size_t>(rate*.19f)+4,0);
        write=0;
        phase={.15f,.63f,.38f,.84f};
        initial=true;
    }
    template<class P> Meter process(float* const* audio,int channels,int samples,const P& p,const Transport& clock,bool bypass) {
        Meter meter;
        if(history.empty()||channels==0) return meter;
        const int voices=std::clamp(static_cast<int>(p[7]),1,4);
        const float tempoScale=p[11]>.5f?120.0f/static_cast<float>(std::clamp(clock.bpm,30.0,300.0)):1;
        const float window=rate*.024f;
        const float output=gain(p[10]);
        const float blend=p[6]*.01f;
        const float slew=-std::expm1(-1.0f/(rate*.020f));
        if(initial) {
            wetMix=bypass?0:blend;
            for(size_t i=0;i<6;++i) smooth[i]=p[i];
            initial=false;
        }
        for(int i=0;i<samples;++i) {
            wetMix+=slew*((bypass?0:blend)-wetMix);
            for(size_t j=0;j<6;++j) smooth[j]+=slew*(p[j]-smooth[j]);
            const float left=audio[0][i], right=channels==2?audio[1][i]:left;
            history[write]=(left+right)*.5f;
            float wetL=0, wetR=0, a=0, b=0;
            for(int voice=0;voice<voices;++voice) {
                const bool sideB=voice%2==1;
                const int base=sideB?3:0;
                const bool linked=sideB&&p[12]>.5f;
                const float cents=(linked?-smooth[0]:smooth[base])+(voice>=2?(sideB?1:-1)*p[9]*.13f:0);
                const float millis=std::clamp((linked?smooth[1]:smooth[base+1])*tempoScale+(voice>=2?7.0f:0.0f),0.0f,150.0f);
                const float delay=millis*.001f*rate;
                const float increment=(1.0f-std::exp2(cents/1200.0f))/window;
                auto& ph=phase[voice];
                ph+=increment;
                ph-=std::floor(ph);
                const float other=ph<.5f?ph+.5f:ph-.5f;
                const float weight=.5f-.5f*std::cos(2*pi*ph);
                const float shifted=std::lerp(read(delay+other*window),read(delay+ph*window),weight);
                const float shiftedMix=std::clamp(std::abs(cents)*.45f,0.0f,1.0f);
                const float signal=std::lerp(read(delay),shifted,shiftedMix);
                const float pan=std::clamp((linked?-smooth[2]:smooth[base+2])*p[8]*.0001f,-1.0f,1.0f);
                wetL+=signal*std::cos((pan+1)*pi/4);
                wetR+=signal*std::sin((pan+1)*pi/4);
                if(sideB) b=std::max(b,std::abs(signal)); else a=std::max(a,std::abs(signal));
            }
            const float norm=1.0f/static_cast<float>(voices);
            const float gainOut=bypass?1.0f:output;
            if(wetMix>1.0e-6f) {
                // Keep the delayed voices broadband, including their consonants.
                audio[0][i]=std::lerp(left,(channels==1?(wetL+wetR)*.7071f:wetL)*norm,wetMix)*gainOut;
                if(channels==2) audio[1][i]=std::lerp(right,wetR*norm,wetMix)*gainOut;
            } else if(!bypass) {
                audio[0][i]=left*gainOut;
                if(channels==2) audio[1][i]=right*gainOut;
            }
            meter.left=std::max(meter.left,a);meter.right=std::max(meter.right,b);
            write=(write+1)%history.size();
        }
        return meter;
    }
private:
    float read(float delay) const {
        const auto whole=static_cast<size_t>(delay);
        const auto index=(write+history.size()-whole)%history.size();
        return std::lerp(history[index],history[(index+history.size()-1)%history.size()],delay-static_cast<float>(whole));
    }
    std::vector<float> history;
    std::array<float,4> phase {};
    std::array<float,6> smooth {};
    size_t write=0;
    float rate=48000,wetMix=0;
    bool initial=true;
};
}
