#include "Engine.h"
#include <fstream>

int main(int argc,char** argv){
    std::ofstream out(argc>1?argv[1]:"RAPPORT-TESTS.md");
    out<<"# Weezy Tune\n\n";
    for(float rate:{44100.f,48000.f,96000.f}){
        weezy::Engine e;e.prepare(rate);
        weezy::Settings s;s.pitch.human=0;s.pitch.retuneMs=4;
        for(auto& a:s.controls)a={.4f,.55f,.5f};
        for(int mode=0;mode<3;++mode){
            s.mode=mode;s.enabled.fill(mode!=0);e.configure(s);
            float peak=0.f;
            for(int i=0;i<int(rate);++i){
                const float x=.28f*std::sin(6.2831853f*430.f*float(i)/rate);
                const auto v=e.tick(x,x*.85f,double(i)*2./rate);
                if(!std::isfinite(v[0])||!std::isfinite(v[1]))return 1;
                peak=std::max(peak,std::abs(v[0]));
            }
            if(peak<.01f||peak>1.f||e.note()!=69)return 2;
            out<<rate<<" Hz | mode "<<mode<<" | note A4 | peak "<<peak<<" | "<<e.latency()<<" samples\n";
        }
    }
    return out.good()?0:3;
}
