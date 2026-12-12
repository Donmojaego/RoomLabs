#include "Synth.h"
#include <fstream>
#include <vector>

int main(int argc,char** argv) {
    std::ofstream out(argc>1?argv[1]:"RAPPORT-TESTS.md");
    out<<"# Retro Tape — validation de la banque\n\n";
    for(double rate:{44100.,48000.,96000.,192000.}) {
        for(int game=0;game<retro::games;++game) for(int key=0;key<retro::patches;++key) {
            retro::Synth synth;synth.prepare(rate);
            retro::Params parameters;parameters.game=game;parameters.preset=key;
            for(int note:{48,55,60,67})synth.noteOn(note,0,.85f,false);
            float peak=0;
            for(int i=0;i<4096;++i) {
                for(float s:synth.sample(parameters)){
                    if(!std::isfinite(s)||std::abs(s)>.89f)return 1;
                    peak=std::max(peak,std::abs(s));
                }
            }
            if(peak<.0008f)return 2;
            synth.allOff(true);
            if(synth.sample(parameters)!=std::array<float,2>{})return 3;
        }
        out<<"- [OK] "<<rate<<" Hz : 400 combinaisons jouables, accord de quatre notes, crêtes sous -1 dBFS, extinction.\n";
    }
}
