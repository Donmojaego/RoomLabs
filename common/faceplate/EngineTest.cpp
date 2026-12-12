#include "Device.h"
#include <fstream>
#include <vector>

int main(int argc,char** argv) {
    std::ofstream out(argc>1?argv[1]:"RAPPORT-TESTS.md");
    out<<"# Validation du traitement\n\n";
    for(double rate : {44100.,48000.,96000.,192000.}) {
        for(int channels:{1,2}) {
            std::vector<float> signal(16000);
            for(size_t i=0;i<signal.size();++i)
                signal[i]=(i%4000<380?0.76f:0.23f)*std::sin(static_cast<float>(i*1741.02/rate));
            const rlpanel::Transport clock {120,0,false,false};
            for(const auto& preset:device::presets) {
                auto run=[&](size_t block,bool bypass) {
                    device::Engine engine;
                    engine.prepare(rate);
                    auto left=signal,right=signal;
                    for(size_t i=0;i<left.size();i+=block) {
                        float* buffer[]{left.data()+i,right.data()+i};
                        engine.process(buffer,channels,static_cast<int>(std::min(block,left.size()-i)),preset.values,clock,bypass);
                    }
                    return std::array {left,right};
                };
                const auto wet=run(61,false);
                if(wet!=run(512,false)||wet[0]==signal||run(64,true)[0]!=signal)
                    return 1;
                for(const auto& channel:wet)
                    for(float sample:channel)
                        if(!std::isfinite(sample)||std::abs(sample)>1.0f)
                            return 2;
            }
            out<<"- [OK] "<<rate<<" Hz, "<<channels<<" canal(aux) : presets actifs, crêtes sous 0 dBFS, bypass et tailles de bloc.\n";
        }
    }
}
