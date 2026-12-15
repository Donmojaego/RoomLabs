#include <juce_audio_utils/juce_audio_utils.h>
#include <cmath>
#include <fstream>

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter();
using State=juce::AudioProcessorValueTreeState;

int main(int argc,char** argv){
    juce::ScopedJuceInitialiser_GUI gui;
    std::ofstream log(argc>1?argv[1]:"RAPPORT-SESSION.md");
    std::unique_ptr<juce::AudioProcessor> original(createPluginFilter());
    std::unique_ptr<juce::AudioProcessor> restored(createPluginFilter());
    const auto& params=original->getParameters();
    for(int i=0;i<params.size();++i){
        auto* p=dynamic_cast<juce::RangedAudioParameter*>(params[i]);
        p->setValueNotifyingHost(p->convertTo0to1(p->convertFrom0to1(float(i%4)/3.f)));
    }
    juce::MemoryBlock state;
    original->getStateInformation(state);
    restored->setStateInformation(state.getData(),int(state.getSize()));
    for(int i=0;i<params.size();++i)
        if(std::abs(params[i]->getValue()-restored->getParameters()[i]->getValue())>1.e-6f){
            log<<"Parameter mismatch "<<params[i]->getName(80)<<" "<<params[i]->getValue()
               <<" "<<restored->getParameters()[i]->getValue()<<"\n";
            return 1;
        }
    log<<"Chewing-Gum Gate session restored ("<<params.size()<<" parameters)\n";
    for(double rate:{44100.,48000.,96000.}){
        restored->prepareToPlay(rate,511);
        juce::MidiBuffer midi;
        for(int size:{17,127,511}){
            juce::AudioBuffer<float> audio(2,size);
            for(int block=0;block<40;++block){
                for(auto* param:restored->getParameters())param->setValueNotifyingHost(float(block%9)/8.f);
                for(int channel=0;channel<2;++channel)
                    for(int i=0;i<size;++i)
                        audio.setSample(channel,i,.15f*std::sin(float(440.*6.28318530718*(block*size+i)/rate)));
                restored->processBlock(audio,midi);
                for(int channel=0;channel<2;++channel)for(int i=0;i<size;++i)
                    if(!std::isfinite(audio.getSample(channel,i)))return 2;
            }
            log<<rate<<" Hz, "<<size<<" samples | parameter automation OK\n";
        }
    }
    return log.good()?0:3;
}
