#include "Engine.h"
#include <fstream>
#include <iostream>

int main(int argc,char** argv){
    std::ofstream out(argc>1?argv[1]:"RAPPORT-TESTS.md");
    out<<"# Chewing-Gum Gate DSP\n\n";
    for(float rate:{44100.f,48000.f,96000.f}){
        chewing::Settings s;
        s.threshold=-20;s.filter=0;s.attack=2;s.hold=60;s.release=25;s.range=40;
        chewing::Engine engine;
        engine.prepare(rate);engine.configure(s);
        for(int i=0;i<int(rate*.15f);++i)engine.tick(.6f,.2f);
        if(engine.opening()<.98f)return 1;
        for(int i=0;i<int(rate*.044f);++i)engine.tick(.005f,.005f);
        if(engine.opening()<.98f)return 2;
        for(int i=0;i<int(rate*.25f);++i)engine.tick(.005f,.005f);
        if(engine.reduction()<39.f)return 3;
        s.expand=true;s.ratio=2;engine.configure(s);
        std::array<float,2> audio{};
        for(int i=0;i<int(rate*.25f);++i)audio=engine.tick(.01f,.005f);
        const float reduction=chewing::db(audio[0]/.01f);
        if(std::abs(reduction+20.f)>.08f||std::abs(audio[0]/audio[1]-2.f)>.001f)return 4;
        s.bypass=true;engine.reset();engine.configure(s);
        for(int i=0;i<engine.latency()+4;++i){
            const auto v=engine.tick(i==0?.5f:0.f,0.f);
            if(std::abs(v[0]-(i==engine.latency()?.5f:0.f))>1.e-6f)return 5;
        }
        out<<rate<<" Hz : maintien et fermeture OK, expansion "<<reduction
           <<" dB, stéréo liée, bypass aligné, délai "<<engine.latency()<<" échantillons\n";
        // Same input and configuration must produce the same result across block boundaries.
        chewing::Engine a,b;a.prepare(rate);b.prepare(rate);s.bypass=false;
        a.configure(s);b.configure(s);
        for(int block=0;block<40;++block){
            b.configure(s);
            for(int i=0;i<127;++i){
                const float v=.21f*std::sin(float(block*127+i)*.12f);
                if(a.tick(v,.6f*v)!=b.tick(v,.6f*v))return 6;
            }
        }
    }
    return out.good()?0:7;
}
