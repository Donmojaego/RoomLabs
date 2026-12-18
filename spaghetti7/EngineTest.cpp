#include "Engine.h"
#include <fstream>

int main(int argc,char** argv){
    static_assert(spaghetti::compatible(0,0)&&spaghetti::compatible(3,3));
    static_assert(!spaghetti::compatible(0,5)&&!spaghetti::compatible(4,2));
    std::ofstream report(argc>1?argv[1]:"RAPPORT-TESTS.md");
    report<<"# Spaghetti 7 DSP\n\n";
    spaghetti::Engine engine;
    for(float rate:{44100.f,48000.f,96000.f}){
        engine.prepare(rate);
        for(int family=0;family<8;++family){
            engine.reset();
            spaghetti::Patch patch;
            patch.family=family;
            engine.configure(patch,120.f,0.f,true,true,.75f,2);
            engine.noteOn(48,1,.85f);
            float peak=0.f;
            for(int i=0;i<int(rate);++i){
                const auto audio=engine.tick();
                if(!std::isfinite(audio[0])||!std::isfinite(audio[1]))return 1;
                peak=std::max({peak,std::abs(audio[0]),std::abs(audio[1])});
            }
            if(peak<.01f||peak>1.f)return 2;
            engine.configure(patch,120.f,0.f,false,false,.75f,0);
            std::array<float,2> end{};
            for(int i=0;i<int(rate/4);++i)end=engine.tick();
            if(std::abs(end[0])>1.e-5||std::abs(end[1])>1.e-5)return 3;
            report<<"- "<<rate<<" Hz, family "<<family<<", peak "<<peak<<"\n";
        }
        engine.reset();
        engine.configure({},120.f,0.f,true,true,.75f,2);
        engine.noteOn(48,1,.85f);
        engine.sustain(1,true);
        engine.noteOff(48,1);
        auto peakOver=[&](int samples){
            float peak=0.f;
            while(samples-->0){const auto pair=engine.tick();peak=std::max({peak,std::abs(pair[0]),std::abs(pair[1])});}
            return peak;
        };
        if(peakOver(int(rate/2))<.01f)return 4;
        engine.resetControllers(1);
        peakOver(int(rate*2));
        if(peakOver(int(rate/4))>.0005f)return 5;
        engine.noteOn(48,1,.85f);
        engine.noteOn(64,2,.75f);
        if(peakOver(int(rate/4))<.01f)return 6;
        engine.releaseAll(true);
        peakOver(int(rate*2));
        if(peakOver(int(rate/4))>.0005f)return 7;
        report<<"- "<<rate<<" Hz, sustain reset and all-channel MIDI stop passed\n";
    }
}
