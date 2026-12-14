#include "Analysis.h"
#include "Sound.h"
#include <fstream>

int main(int argc,char** argv){
    std::ofstream report(argc>1?argv[1]:"RAPPORT-TESTS.md");
    report<<"# Validation des moteurs Room Labs Studio\n\n";
    for(const float rate:{44100.f,48000.f,96000.f}){
        auto analysis=std::make_unique<studio::Analysis>();
        analysis->reset(rate);
        std::vector<float> audio(static_cast<size_t>(rate*7.0f));
        for(size_t i=0;i<audio.size();++i){
            const auto time=i/rate,onset=std::fmod(time,60.f/102);
            audio[i]=.7f*std::exp(-onset*58)*std::sin(time*2*studio::pi*80);
        }
        for(size_t i=0;i<audio.size();i+=511)analysis->push(audio.data()+i,nullptr,static_cast<int>(std::min<size_t>(511,audio.size()-i)),false);
        const auto tempo=analysis->result().tempo;
        if(std::abs(tempo-102)>1.5f)return 1;
        analysis->reset(rate);
        for(size_t i=0;i<audio.size();++i){
            const auto time=i/rate;
            audio[i]=.28f*std::sin(time*2*studio::pi*130.8128f)+.15f*std::sin(time*2*studio::pi*164.8138f)+.14f*std::sin(time*2*studio::pi*195.9977f);
        }
        for(size_t i=0;i<audio.size();i+=487)analysis->push(audio.data()+i,nullptr,static_cast<int>(std::min<size_t>(487,audio.size()-i)),true);
        const auto keys=analysis->result().keys;
        if(keys[0].root!=0||keys[0].minor)return 2;
        report<<"- [OK] "<<rate<<" Hz : 102 BPM détectés ("<<tempo<<"), do majeur reconnu.\n";
        auto synth=std::make_unique<studio::Synth>();synth->prepare(rate);synth->configure({},120);
        auto vox=std::make_unique<studio::Vox>();vox->prepare(rate);vox->configure({});
        for(int i=0;i<8;++i)synth->noteOn(44+i,1,.85f);
        float peak=0,wetDelta=0,tail=0;
        const int half=static_cast<int>(rate*.7f),end=static_cast<int>(rate*5.2f);
        for(int i=0;i<end;++i){
            if(i==half)for(int note=44;note<52;++note)synth->noteOff(note,1);
            const auto s=synth->tick();
            peak=std::max(peak,std::abs(s[0]));
            if(i>end-256)tail=std::max(tail,std::abs(s[0]));
            const float voice=.34f*std::sin(i*2*studio::pi*467/rate);
            const auto x=vox->process({voice,voice});
            wetDelta=std::max(wetDelta,std::abs(x[0]-voice));
            if(!std::isfinite(s[0])||!std::isfinite(x[0])||std::abs(s[0])>1)return 3;
        }
        if(peak<.025||wetDelta<.003||tail>.001)return 4;
        report<<"- [OK] "<<rate<<" Hz : huit voix, extinction des notes, chaîne vocale active et sortie finie.\n";
    }
}
