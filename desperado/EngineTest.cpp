#include "Guitar.h"
#include <fstream>
#include <iostream>

int main(int argc,char** argv){
    std::ofstream report(argc>1?argv[1]:"RAPPORT-TESTS.md");
    report<<"# Desperado DSP\n\n";
    for(float rate:{44100.f,48000.f,96000.f}){
        for(int type=0;type<3;++type){
            for(int mode=0;mode<3;++mode){
                desperado::Guitar guitar;
                guitar.prepare(rate);
                guitar.configure({type,mode,.3f,.2f,.2f,.4f,.55f,.5f,.7f,1,1,1,1,1});
                guitar.noteOn(48,1,.85f);
                guitar.noteOn(67,1,.72f);
                float peak=0.f;
                for(int i=0;i<int(rate);++i){
                    if(i==rate/2){guitar.noteOff(48,1);guitar.noteOff(67,1);}
                    const auto output=guitar.tick();
                    if(!std::isfinite(output[0])||!std::isfinite(output[1]))return 1;
                    peak=std::max({peak,std::abs(output[0]),std::abs(output[1])});
                }
                if(peak<.01f||peak>1.f)return 2;
                report<<"- "<<rate<<" Hz, guitar "<<type<<", mode "<<mode<<", peak "<<peak<<"\n";
            }
        }
    }
}
