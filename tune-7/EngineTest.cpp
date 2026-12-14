#include "Engine.h"
#include <chrono>
#include <fstream>
#include <limits>
#include <iostream>

int main(int argc,char** argv){
    std::ofstream report(argc>1?argv[1]:"RAPPORT-TESTS.md");
    report<<"# Tune 7 DSP\n\n";
    for(const double rate:{44100.,48000.,96000.}){
        for(const int block:{32,127,512,1024}){
            tune::Engine engine;
            engine.prepare(rate);
            tune::Settings s;
            s.human=0;s.retuneMs=12.f;
            const auto begin=std::chrono::steady_clock::now();
            float downward=0.f,upward=0.f,dc=0.f;
            int samples=0;
            for(int offset=0;offset<int(rate)*3;offset+=block){
                for(int i=0;i<block;++i){
                    const int frame=offset+i;
                    const float input=frame==21?std::numeric_limits<float>::quiet_NaN()
                      :float(.3*std::sin(2.*std::numbers::pi*430.*frame/rate));
                    const auto out=engine.tick(input,input*.9f,s);
                    if(!std::isfinite(out[0])||!std::isfinite(out[1]))return 1;
                    if(frame>=int(rate)&&frame<int(rate)*2){
                        const double t=2.*std::numbers::pi*frame/rate;
                        downward+=out[0]*float(std::sin(t*430.));
                        upward+=out[0]*float(std::sin(t*440.));
                        dc+=out[0]*float(std::cos(t*440.));
                        ++samples;
                    }
                }
                if(offset>int(rate)*2)s.bypass=!s.bypass;
            }
            const auto wall=std::chrono::duration<double>(std::chrono::steady_clock::now()-begin).count();
            const auto corrected=std::hypot(upward,dc);
            report<<rate<<" Hz, buffers "<<block<<", A4, input component "<<std::abs(downward)/samples
                  <<", corrected "<<corrected/samples<<", CPU realtime fraction "<<wall/3.
                  <<", latency "<<engine.latency()<<" samples\n";
            if(engine.targetNote()!=69||std::abs(engine.deviation()+40.f)>18.f||corrected/samples<.045f)return 2;
            engine.reset();s.bypass=true;
            for(int i=0;i<engine.latency()+2;++i){
                const auto out=engine.tick(i==0?.4f:0.f,0,s);
                if(std::abs(out[0]-(i==engine.latency()?.4f:0.f))>1.e-5f)return 3;
            }
        }
    }
    tune::Settings s;
    s.scale=3;s.root=7;s.custom=1;
    if(tune::nearest(68.f,s)!=67||tune::nearest(77.f,s)!=79)return 4;
    return report.good()?0:5;
}
