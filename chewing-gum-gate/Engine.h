#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

namespace chewing {
struct Settings {
    float threshold=-35, attack=7, hold=55, release=115, range=45, ratio=2, filter=85, output=0;
    bool expand=false, bypass=false, listen=false;
};
inline float db(float x){return 20.f*std::log10(std::max(std::abs(x),1.e-8f));}
inline float gain(float x){return std::exp(.11512925465f*x);}

class Engine {
public:
    void prepare(double hz){
        rate=static_cast<float>(std::max(1000.,hz));
        delaySamples=std::max(1,int(rate*.002f+.5f));
        for(auto& d:delays)d.assign(size_t(delaySamples)+1,0.f);
        for(auto& d:detectorDelays)d.assign(size_t(delaySamples)+1,0.f);
        reset();
    }
    void reset(){
        for(auto* bank:{&delays,&detectorDelays})for(auto& channel:*bank)std::fill(channel.begin(),channel.end(),0.f);
        filterMemory={};cursor=0;envelope=0;attenuation=0;holdSamples=0;
        open=false;configured=false;wet=1;monitor=0;level=0;inputPeak=0;outputPeak=0;
    }
    void configure(Settings s){
        settings=s;
        openCoefficient=coefficient(s.attack);
        closeCoefficient=coefficient(s.release);
        detectorCoefficient=coefficient(1.2f);
        smoothing=coefficient(12.f);
        thresholdGain=gain(s.threshold);
        closingThreshold=thresholdGain*gain(-3.f);
        outputTarget=gain(s.output);
        filterCoefficient=1.f-std::exp(-6.28318530718f*std::max(1.f,s.filter)/rate);
        if(!configured){
            level=outputTarget;wet=s.bypass?0.f:1.f;monitor=s.listen?1.f:0.f;
            attenuation=s.expand?0.f:s.range;configured=true;
        }
    }
    int latency()const{return delaySamples;}
    float opening()const{return settings.range>.01f?std::clamp(1.f-attenuation/settings.range,0.f,1.f):1.f;}
    float reduction()const{return attenuation;}
    std::array<float,2> tick(float left,float right){
        const std::array<float,2> input{clean(left),clean(right)};
        std::array<float,2> detected{};
        float power=0;
        for(int ch=0;ch<2;++ch){
            filterMemory[ch]+=filterCoefficient*(input[ch]-filterMemory[ch]);
            detected[ch]=settings.filter>1.f?input[ch]-filterMemory[ch]:input[ch];
            power=std::max(power,detected[ch]*detected[ch]);
        }
        envelope+=detectorCoefficient*(power-envelope);
        const float amplitude=std::sqrt(std::max(0.f,envelope));
        if(amplitude>=thresholdGain){
            open=true;
            holdSamples=int(settings.hold*.001f*rate);
        }else if(amplitude<closingThreshold){
            if(holdSamples>0)--holdSamples;
            else open=false;
        }

        const float below=std::max(0.f,settings.threshold-db(amplitude));
        const float target=settings.expand ? std::min(settings.range,below*(settings.ratio-1.f))
                                           : open ? 0.f : settings.range;
        attenuation+=(target-attenuation)*(target<attenuation?openCoefficient:closeCoefficient);
        wet+=smoothing*((settings.bypass?0.f:1.f)-wet);
        monitor+=smoothing*((settings.listen?1.f:0.f)-monitor);
        level+=smoothing*(outputTarget-level);
        const float g=gain(-attenuation)*level;
        const size_t read=(cursor+1)%delays[0].size();
        std::array<float,2> output{};
        inputPeak=outputPeak=0.f;
        for(int ch=0;ch<2;++ch){
            delays[ch][cursor]=input[ch];
            detectorDelays[ch][cursor]=detected[ch];
            const float dry=delays[ch][read];
            const float processed=std::lerp(dry*g,detectorDelays[ch][read],monitor);
            output[ch]=std::lerp(dry,processed,wet);
            inputPeak=std::max(inputPeak,std::abs(input[ch]));
            outputPeak=std::max(outputPeak,std::abs(output[ch]));
        }
        cursor=read;
        return output;
    }
    float inputPeak=0,outputPeak=0;
private:
    static float clean(float x){return std::isfinite(x)?std::clamp(x,-32.f,32.f):0.f;}
    float coefficient(float ms)const{return 1.f-std::exp(-1.f/(rate*.001f*std::max(.01f,ms)));}
    Settings settings;
    std::array<std::vector<float>,2> delays,detectorDelays;
    std::array<float,2> filterMemory{};
    float rate=48000, envelope=0, attenuation=0, wet=1, monitor=0, level=1;
    float openCoefficient=0,closeCoefficient=0,detectorCoefficient=0,filterCoefficient=0,smoothing=0,
          thresholdGain=0,closingThreshold=0,outputTarget=1;
    int delaySamples=0,holdSamples=0;
    size_t cursor=0;
    bool open=false,configured=false;
};
}
