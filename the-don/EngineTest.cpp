#include "Engine.h"
#include <chrono>
#include <fstream>
#include <iostream>

int main(int argc,char** argv){
    std::ofstream out(argc>1?argv[1]:"RAPPORT-TESTS.md");
    out<<"# The Don DSP\n\n";
    for(float rate:{44100.f,48000.f,96000.f}){
        don::Engine e;
        e.prepare(rate);
        don::Settings s;
        s.bypass=true;
        e.configure(s);
        for(int i=0;i<e.latency()+4;++i){
            const auto v=e.tick({i==0?.5f:0.f,0.f},2);
            if(std::abs(v[0]-(i==e.latency()?.5f:0.f))>1.e-6f)return 1;
        }
        e.reset();
        s.bypass=false;
        e.configure(s);
        for(int i=0;i<e.latency()+4;++i){
            const auto v=e.tick({i==0?.25f:0.f,0.f},2);
            if(std::abs(v[0]-(i==e.latency()?.25f:0.f))>1.e-6f)return 2;
        }
        e.reset();e.configure(s);
        for(int i=0;i<int(rate);++i){
            const float amplitude=.1f*std::sin(2.f*toon::pi*997.f*float(i)/rate);
            e.tick({amplitude,amplitude},2);
        }
        const float referenceLufs=e.lufs;
        out<<rate<<" Hz | 997 Hz stereo at -20 dBFS peak: "<<referenceLufs<<" LUFS\n";
        if(std::abs(referenceLufs+20.f)>.35f)return 3;
        for(bool four:{false,true}){
            e.reset();
            s.input=12;s.output=5;s.mojo=.71f;s.loudness=.55f;s.density=.70f;s.warmth=.60f;
            s.width=1.44f;s.field=.64f;s.low=2.3f;s.mid=-1.9f;s.high=1.6f;
            s.clip=true;s.four=four;s.punch=!four;s.ceiling=-1.f;
            const auto start=std::chrono::steady_clock::now();
            float maxGr=0;
            for(int offset=0;offset<int(rate)*3;){
                const int block=offset%3==0?17:offset%3==1?127:512;
                e.configure(s);
                for(int i=0;i<block;++i){
                    const float t=float(offset+i)/rate;
                    const float x=.72f*std::sin(2.f*toon::pi*997.f*t)+.18f*std::sin(2.f*toon::pi*9161.f*t);
                    const float y=.87f*std::sin(2.f*toon::pi*1031.f*t)+.24f*std::sin(2.f*toon::pi*10731.f*t);
                    const auto v=e.tick({x,y},2);
                    if(!std::isfinite(v[0])||!std::isfinite(v[1]))return 4;
                    maxGr=std::max(maxGr,e.reduction);
                }
                offset+=block;
            }
            const double wall=std::chrono::duration<double>(std::chrono::steady_clock::now()-start).count();
            out<<rate<<" Hz | "<<(four?"4x":"2x")<<" | true peak "<<toon::toDb(e.truePeak)
                <<" dBTP | gain reduction "<<maxGr<<" dB | realtime fraction "<<wall/3.
                <<" | latency "<<e.latency()<<" samples\n";
            if(toon::toDb(e.truePeak)>-.75f||maxGr<1.f||!std::isfinite(e.lufs))return 5;
        }
        s={};
    }
    return out.good()?0:6;
}
