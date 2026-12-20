#pragma once
#include "Controls.h"

namespace device {
using namespace rlpanel;
constexpr double tail=0;
constexpr std::array parameters {
    Parameter{"trim","Trim",-12,12,.1f,0,"dB"},
    Parameter{"threshold","Seuil",-60,0,.1f,-24,"dB"},
    Parameter{"ceiling","Cible",-12,0,.1f,-1,"dB"},
    Parameter{"release","Retour",10,650,1,125,"ms"},
    Parameter{"output","Sortie",-12,0,.1f,0,"dB"}
};
constexpr std::array presets {
    Preset<5>{"Gentle Trim",{-1,-21,-4,115,0}},
    Preset<5>{"Vocal Tamer",{-2,-29,-6,145,0}},
    Preset<5>{"Peak Control",{0,-20,-7,68,-1}},
    Preset<5>{"Firm Trim",{-4,-32,-9,195,-1}}
};
constexpr std::array skinNames {"Tribunal","Greffe","Verdict"};
constexpr std::array skinRatio {1.1724f,1.1724f,1.1724f};
constexpr std::array<unsigned,3> accent{0xffe6af61,0xff7a5b36,0xffff524d};
constexpr std::array<std::array<Slot,3>,3> slots {{
    {{{0,.144f,.697f,.059f},{1,.322f,.697f,.059f},{2,.500f,.697f,.059f}}},
    {{{0,.144f,.697f,.059f},{1,.322f,.697f,.059f},{2,.500f,.697f,.059f}}},
    {{{0,.144f,.697f,.059f},{1,.322f,.697f,.059f},{2,.500f,.697f,.059f}}}
}};

class Engine {
public:
    void prepare(double sr) {
        rate=static_cast<float>(std::max(sr,1.0)); peak=0; attenuation=0; bypassMix=-1; trimGain=1; outputGain=1;
    }
    template<class P> Meter process(float* const* audio,int channels,int samples,const P& p,const Transport&,bool bypass) {
        Meter meter;
        if(channels<1) return meter;
        constexpr float dbLog=8.685889638f;
        const float targetTrim=gain(p[0]),threshold=gain(p[1]),ceiling=gain(p[2]),targetOutput=gain(p[4]);
        const float fall=std::exp(-1.0f/(rate*.022f));
        const float rise=-std::expm1(-1.0f/(rate*.006f));
        const float release=-std::expm1(-1.0f/(rate*.001f*p[3]));
        const float slew=-std::expm1(-1.0f/(rate*.018f));
        if(bypassMix<0) {
            bypassMix=bypass?0:1; trimGain=targetTrim; outputGain=targetOutput;
        }
        float strongest=0;
        for(int i=0;i<samples;++i) {
            bypassMix+=slew*((bypass?0.0f:1.0f)-bypassMix);
            trimGain+=slew*(targetTrim-trimGain);
            outputGain+=slew*(targetOutput-outputGain);
            float incoming=0;
            for(int ch=0;ch<channels;++ch) incoming=std::max(incoming,std::abs(audio[ch][i]));
            peak=std::max(incoming,peak*fall);
            const float tracked=peak*trimGain;
            const float goal=peak>threshold&&tracked>ceiling ? std::min(.75f,1.0f-ceiling/tracked):0.0f;
            attenuation+=(goal>attenuation?rise:release)*(goal-attenuation);
            const float factor=std::lerp(1.0f,trimGain*(1.0f-attenuation)*outputGain,bypassMix);
            strongest=std::max(strongest,attenuation*bypassMix);
            meter.left=std::max(meter.left,incoming);
            for(int ch=0;ch<channels;++ch) {
                audio[ch][i]*=factor;
                meter.right=std::max(meter.right,std::abs(audio[ch][i]));
            }
        }
        meter.activity=-dbLog*std::log(std::max(.01f,1.0f-strongest));
        return meter;
    }
private:
    float rate=48000,peak=0,attenuation=0,bypassMix=-1,trimGain=1,outputGain=1;
};
}
