#include "Devices.h"
#include <fstream>
#include <memory>
#include <vector>

int main(int argc,char** argv){
    std::ofstream report(argc>1?argv[1]:"RAPPORT-TESTS.md");
    report<<"# Validation du moteur DSP\n\n";
    toon::Values factory{};
    for(size_t i=0;i<factory.size();++i)factory[i]=toon::parameters[i].initial;
    for(float rate:{44100.f,48000.f,96000.f,192000.f})for(int count:{1,2}) {
        std::vector<float> sample(9221);
        for(size_t i=0;i<sample.size();++i)
            sample[i]=(.2f+.5f*(i%3200<1400))*std::sin(float(i)*1540/rate);
        for(bool stress:{false,true}){
            auto values=factory;
            if(stress)for(size_t i=0;i<values.size();++i){
                const auto& d=toon::parameters[i];
                const auto id=std::string_view(d.id);
                if(id.starts_with("band_gain_")||id=="drive"||id=="mode"||id=="width")values[i]=d.maximum;
                if(id=="threshold"||id=="highpass")values[i]=d.minimum;
            }
            auto run=[&](size_t block){
                auto engine=std::make_unique<toon::Engine>();engine->prepare(rate);
                auto left=sample,right=sample;
                const auto cfg=toon::configure(values);
                for(size_t k=0;k<left.size();k+=block){
                    float* buffer[]{left.data()+k,right.data()+k};
                    const auto reading=engine->process(toon::product,buffer,count,int(std::min(block,left.size()-k)),cfg);
                    if(!std::isfinite(reading.peak)||!std::isfinite(reading.reduction))left[k]=NAN;
                }
                return std::array{left,right};
            };
            const auto render=run(71);
            if(render!=run(512))return 1;
            for(const auto& ch:render)for(float x:ch)if(!std::isfinite(x)||std::abs(x)>16.0f)return 2;
        }
        report<<"- [OK] "<<rate<<" Hz, "<<count<<" canal(aux) : valeurs par défaut et réglages extrêmes, sortie finie, cohérence des blocs.\n";
    }
}
