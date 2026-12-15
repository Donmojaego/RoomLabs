#pragma once
#include "../tune-7/Engine.h"
#include <cstdint>

namespace weezy {
struct Settings {
    tune::Settings pitch;
    std::array<bool,8> enabled{};
    std::array<std::array<float,3>,8> controls{};
    float master=-.5f;
    int mode=0;
};
class Engine {
public:
    void prepare(double newRate){
        rate=float(std::clamp(newRate,32000.,192000.));pitch.prepare(rate);
        for(auto& d:delay)d.assign(size_t(rate*2.f)+8,0.f);
        for(auto& d:dry)d.assign(size_t(pitch.latency())+1,0.f);
        reset();
    }
    void reset(){
        pitch.reset();
        for(auto& d:delay)std::fill(d.begin(),d.end(),0.f);
        for(auto& d:dry)std::fill(d.begin(),d.end(),0.f);
        dryWrite=0;bypassBlend=0;
        write=0;flange=0;osc=0;slidePhase=0;wet={};high={};low={};driveLow={};last={};held={};noise=0x8be51a21;
        previousGlitchStep=-1.;glitchKeep=true;
    }
    void configure(Settings requested){cfg=requested;}
    int latency()const{return pitch.latency();}
    int note()const{return pitch.targetNote();}
    float cents()const{return pitch.deviation();}
    std::array<float,2> tick(float left,float right,double beat){
        auto correction=cfg.pitch;
        correction.retuneMs=cfg.mode==2?1.f:cfg.mode==0?std::max(28.f,correction.retuneMs):correction.retuneMs;
        correction.human=cfg.mode==2?0.f:correction.human;
        auto audio=pitch.tick(left,right,correction);
        const size_t dryRead=(dryWrite+1)%dry[0].size();
        dry[0][dryWrite]=std::isfinite(left)?left:0.f;
        dry[1][dryWrite]=std::isfinite(right)?right:0.f;
        bypassBlend+=(float(cfg.pitch.bypass)-bypassBlend)*std::min(1.f,200.f/rate);
        for(size_t i=0;i<wet.size();++i)
            wet[i]+=((cfg.enabled[i]?1.f:0.f)-wet[i])*(140.f/rate);
        const auto& c=cfg.controls;
        flange+=6.2831853f*(.08f+c[0][0]*2.1f)/rate;
        if(flange>6.2831853f)flange-=6.2831853f;
        const int pitchNote=pitch.targetNote();
        if(pitchNote>=0){
            const float hz=440.f*std::exp2(float(pitchNote-69)/12.f);
            osc+=hz/rate;osc-=std::floor(osc);
        }
        const float follower=pitchNote>=0?std::sin(osc*6.2831853f)*c[7][0]*.15f:0.f;
        const float gatePhase=float(beat*std::exp2(1.f+std::round(c[4][1]*3.f)));
        const float step=gatePhase-std::floor(gatePhase);
        const float pulse=std::clamp((.88f-step)*18.f,0.f,1.f);
        const float glide=.5f-.5f*std::cos(float(beat)*6.2831853f);
        slidePhase+=(1.f-std::exp2(glide*c[5][0]*.5f))/std::max(2.f,rate*(.018f+c[5][1]*.050f));
        slidePhase-=std::floor(slidePhase);
        const float slideMix=.5f-.5f*std::cos(slidePhase*6.2831853f);
        const float master=std::exp(.11512925f*cfg.master);
        const float hp=1.f-std::exp(-6.2831853f*(75.f+c[2][0]*1250.f)/rate);
        const float lp=1.f-std::exp(-6.2831853f*(1800.f+c[2][1]*10500.f)/rate);
        const double glitchPhase=beat*std::exp2(1.f+std::round(c[6][1]*3.f));
        const double glitchStep=std::floor(glitchPhase);
        const float glitchPulse=std::clamp(float(.88-(glitchPhase-glitchStep))*18.f,0.f,1.f);
        if(glitchStep!=previousGlitchStep){
            previousGlitchStep=glitchStep;
            noise=noise*1664525u+1013904223u;
            glitchKeep=float(noise>>8)/16777216.f > c[6][0]*.8f;
        }
        for(int ch=0;ch<2;++ch){
            float v=audio[ch];
            if(cfg.mode==2)v=std::lerp(v,std::tanh(v*1.35f)/1.16f,.48f);
            const float b=slidePhase<.5f?slidePhase+.5f:slidePhase-.5f;
            const float span=rate*(.018f+c[5][1]*.050f);
            const float shifted=std::lerp(read(ch,2.f+b*span),read(ch,2.f+slidePhase*span),slideMix);
            v=std::lerp(v,shifted,wet[5]*c[5][2]);
            driveLow[ch]+=std::min(1.f,4200.f/rate)*(v-driveLow[ch]);
            const float tone=v+(c[3][1]-.5f)*(v-driveLow[ch]);
            const float driven=std::tanh(tone*(1.f+4.f*c[3][0]));
            v=std::lerp(v,driven,wet[3]*c[3][2]);
            low[ch]+=hp*(v-low[ch]);high[ch]+=lp*(v-low[ch]-high[ch]);
            v=std::lerp(v,high[ch],wet[2]*c[2][2]);
            const float tap=read(ch,rate*(.004f+(.003f+c[0][1]*.010f)*(.5f+.5f*std::sin(flange+ch*1.45f))));
            v=std::lerp(v,v*.74f+tap*.62f,wet[0]*c[0][2]);
            const float stutter=read(ch,rate*(.085f+c[4][0]*.28f))*pulse;
            v=std::lerp(v,stutter,wet[4]*c[4][2]);
            if(glitchKeep)held[ch]=v;
            v=std::lerp(v,held[ch]*glitchPulse,wet[6]*c[6][2]);
            const float room=(read(ch,rate*(.033f+c[1][0]*.09f))+read(1-ch,rate*(.074f+c[1][1]*.12f)))*.32f;
            delay[ch][write]=v+room*wet[1]*.35f+last[ch]*wet[0]*.08f;
            last[ch]=tap;
            const float accompaniment=follower*(1.f-c[7][1]*std::min(1.f,4.f*std::abs(v)));
            audio[ch]=std::lerp(std::clamp((v+room*wet[1]*c[1][2]+accompaniment*wet[7]*c[7][2])*master,-.986f,.986f),dry[ch][dryRead],bypassBlend);
        }
        write=(write+1)%delay[0].size(); dryWrite=dryRead;
        return audio;
    }
private:
    float read(int channel,float age)const{
        float pos=float(write)-age;
        if(pos<0)pos+=float(delay[channel].size());
        const auto index=size_t(pos);
        return std::lerp(delay[channel][index],delay[channel][(index+1)%delay[channel].size()],pos-float(index));
    }
    tune::Engine pitch;
    Settings cfg;
    float rate=48000,flange=0,osc=0,slidePhase=0;
    std::array<std::vector<float>,2> delay,dry;
    std::array<float,8> wet{};
    std::array<float,2> high{},low{},driveLow{},last{},held{};
    size_t write=0,dryWrite=0;
    float bypassBlend=0.f;
    uint32_t noise=0x8be51a21;
    double previousGlitchStep=-1.;
    bool glitchKeep=true;
};
}
