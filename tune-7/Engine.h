#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <numbers>
#include <vector>

namespace tune {
constexpr unsigned major=0b101010110101,minor=0b010110101101,chromatic=0xfff;
struct Settings {
    float retuneMs=32.f,human=0.25f,amount=1.f,mix=1.f;
    int root=0,scale=0;
    unsigned custom=chromatic;
    bool bypass=false;
};
inline unsigned mask(const Settings& s) {
    return s.scale==0?chromatic:s.scale==1?major:s.scale==2?minor:s.custom?s.custom:chromatic;
}
inline int pitchClass(int note) {return (note%12+12)%12;}
inline int nearest(float pitch,const Settings& s) {
    const int center=int(std::round(pitch));
    int best=center;
    float distance=100.f;
    for(int test=center-7;test<=center+7;++test){
        if(!(mask(s)&(1u<<pitchClass(test-s.root))))continue;
        if(const float d=std::abs(float(test)-pitch);d<distance){
            distance=d;best=test;
        }
    }
    return best;
}

class Yin {
public:
    void prepare(float rate) {
        factor=std::max(2,int(std::ceil(rate/25000.f)));
        rateReduced=rate/float(factor);
        const float cutoff=rateReduced*.26f;
        alpha=1.f-std::exp(-2.f*std::numbers::pi_v<float>*cutoff/rate);
        minLag=int(rateReduced/1100.f);
        maxLag=int(rateReduced/65.f);
        hop=int(.012f*rateReduced);
        reset();
    }
    void reset(){ring={};smooth={};index=0;count=0;decimation=0;until=hop;}
    bool push(float sample,float& hz){
        for(auto& stage:smooth){stage+=alpha*(sample-stage);sample=stage;}
        if(++decimation<factor)return false;
        decimation=0;ring[index]=sample;index=(index+1)&(size-1);
        count=std::min(count+1,size);
        if(--until>0||count<size)return false;
        until=hop;hz=estimate();return true;
    }
private:
    float estimate(){
        constexpr int span=560;
        std::array<float,424> curve{};
        float energy=0;
        for(int i=0;i<span;++i){const auto x=at(i);energy+=x*x;}
        if(energy<float(span)*2.e-7f)return 0.f;
        float sum=0;
        for(int lag=1;lag<=maxLag;++lag){
            float difference=0;
            for(int i=0;i<span;++i){
                const float d=at(i)-at(i+lag);
                difference+=d*d;
            }
            sum+=difference;
            curve[lag]=difference*float(lag)/std::max(sum,1.e-12f);
        }
        int peak=minLag;
        while(peak<maxLag&&curve[peak]>.18f)++peak;
        if(peak==maxLag)return 0.f;
        while(peak<maxLag-1&&curve[peak+1]<curve[peak])++peak;
        const float delta=curve[peak-1]-2.f*curve[peak]+curve[peak+1];
        const float fraction=std::abs(delta)>1.e-7f
            ?std::clamp(.5f*(curve[peak-1]-curve[peak+1])/delta,-.5f,.5f):0.f;
        return rateReduced/(float(peak)+fraction);
    }
    float at(int n)const{return ring[(index-1-n)&(size-1)];}
    static constexpr int size=1024;
    std::array<float,size> ring{};
    std::array<float,4> smooth{};
    int index=0,count=0,decimation=0,until=0,factor=2,minLag=20,maxLag=345,hop=260;
    float alpha=.2f,rateReduced=24000.f;
};

class Engine {
public:
    void prepare(double newRate){
        rate=float(std::clamp(newRate,32000.,192000.));
        base=int(.043f*rate);
        size=base*2+128;
        for(auto& c:delay)c.assign(size,0.f);
        detector.prepare(rate);
        reset();
    }
    void reset(){
        for(auto& c:delay)std::fill(c.begin(),c.end(),0.f);
        detector.reset();write=0;phase=.5f;correction=0.f;f=0.f;note=-1;cents=0.f;period=320.f;
        voiced=0.f;blend=0.f;grain=2.f*period;stationary=0;previousPitch=-100.f;
    }
    int latency()const{return base;}
    int targetNote()const{return note;}
    float deviation()const{return cents;}
    std::array<float,2> tick(float left,float right,const Settings& settings){
        left=sanitize(left);right=sanitize(right);
        float hz;
        const float mono=std::abs(left+right)<.2f*std::abs(left-right)?left:.5f*(left+right);
        if(detector.push(mono,hz))update(hz,settings);
        const float ms=.001f*(2.f+std::max(0.f,settings.retuneMs)+settings.human*std::min(stationary,25)*4.f);
        correction+=(f-correction)/(std::max(.0005f,ms)*rate);
        const float alignedGrain=2.f*period*std::clamp(std::round(.015f*rate/(2.f*period)),1.f,12.f);
        grain+=(std::clamp(alignedGrain,.007f*rate,.036f*rate)-grain)*.0015f;
        const float ratio=std::exp2(correction/12.f);
        phase+=(1.f-ratio)/grain;
        phase-=std::floor(phase);
        const float alternate=phase<.5f?phase+.5f:phase-.5f;
        const float fade=.5f-.5f*std::cos(2.f*std::numbers::pi_v<float>*phase);
        const float targetMix=settings.bypass?0.f:settings.mix*voiced*std::clamp(std::abs(correction)*16.f,0.f,1.f);
        blend+=(targetMix-blend)*std::min(1.f,220.f/rate);
        std::array<float,2> output{};
        const std::array<float,2> in{left,right};
        for(int ch=0;ch<2;++ch){
            delay[ch][write]=in[ch];
            const float dry=read(ch,float(base));
            const float shifted=fade*read(ch,float(base)+(phase-.5f)*grain)
                +(1.f-fade)*read(ch,float(base)+(alternate-.5f)*grain);
            output[ch]=std::lerp(dry,shifted,blend);
        }
        write=(write+1)%size;
        return output;
    }
private:
    static float sanitize(float v){return std::isfinite(v)?std::clamp(v,-32.f,32.f):0.f;}
    float read(int channel,float age)const{
        float pos=float(write)-age;
        if(pos<0.f)pos+=float(size);
        const int center=int(pos);
        const float frac=pos-float(center);
        const auto& d=delay[channel];
        const float a=d[(center+size-1)%size],b=d[center],c=d[(center+1)%size],e=d[(center+2)%size];
        return b+.5f*frac*(c-a+frac*(2.f*a-5.f*b+4.f*c-e+frac*(3.f*(b-c)+e-a)));
    }
    void update(float hz,const Settings& settings){
        if(hz<1.f){
            note=-1;cents=0.f;f=0.f;voiced=0.f;stationary=0;previousPitch=-100.f;
            return;
        }
        const float pitch=69.f+12.f*std::log2(hz/440.f);
        const int best=nearest(pitch,settings);
        stationary=std::abs(pitch-previousPitch)<.25f?std::min(stationary+1,25):0;
        previousPitch=pitch;
        note=best;cents=(pitch-float(best))*100.f;
        period=rate/hz;
        const float retain=1.f-.35f*settings.human*float(stationary)/25.f;
        f=std::clamp((float(best)-pitch)*settings.amount*retain,-6.f,6.f);
        voiced=1.f;
    }
    Yin detector;
    std::array<std::vector<float>,2> delay;
    int size=0,write=0,base=0,note=-1,stationary=0;
    float rate=48000.f,f=0.f,correction=0.f,cents=0.f,voiced=0.f,blend=0.f,
          phase=.5f,period=320.f,grain=640.f,previousPitch=-100.f;
};
}
