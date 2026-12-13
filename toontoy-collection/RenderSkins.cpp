#include <juce_audio_utils/juce_audio_utils.h>
#include <memory>
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter();
int main(int argc,char** argv) {
    juce::ScopedJuceInitialiser_GUI gui;
    const auto directory=juce::File::getCurrentWorkingDirectory().getChildFile(argc>1?argv[1]:"previews");
    if(directory.createDirectory().failed())return 1;
    constexpr int variants=TOON_DEVICE==9?4:TOON_DEVICE==7?2:1;
    for(int variant=0;variant<variants;++variant){
        std::unique_ptr<juce::AudioProcessor> processor(createPluginFilter());
        juce::ValueTree state("RoomLabsToonToy");
        state.setProperty("skin",variant,nullptr);
        juce::ValueTree mode("PARAM");mode.setProperty("id","mode",nullptr);mode.setProperty("value",variant,nullptr);state.appendChild(mode,nullptr);
        juce::MemoryBlock bytes;juce::AudioProcessor::copyXmlToBinary(*state.createXml(),bytes);
        processor->setStateInformation(bytes.getData(),static_cast<int>(bytes.getSize()));
        processor->setPlayConfigDetails(2,2,48000,512);
        processor->prepareToPlay(48000,512);
        std::unique_ptr<juce::AudioProcessorEditor> editor(processor->createEditorAndMakeActive());
        const auto capture=[&](const juce::String& suffix) {
            const auto image=editor->createComponentSnapshot(editor->getLocalBounds(),true,1.0f);
            const auto file=directory.getChildFile("skin-"+juce::String(variant+1)+suffix+".png");
            if(!file.deleteFile())return false;
            juce::FileOutputStream stream(file);
            return stream.openedOk()&&juce::PNGImageFormat().writeImageToStream(image,stream);
        };
        if(!capture(""))return 2;
        juce::AudioBuffer<float> signal(2,512);
        juce::MidiBuffer midi;
        for(int block=0;block<22;++block){
            for(int i=0;i<512;++i){
                const float angle=juce::MathConstants<float>::twoPi*(i+block*512)/48000.0f;
                signal.setSample(0,i,.55f*std::sin(angle*437)+.22f*std::sin(angle*2904));
                signal.setSample(1,i,.43f*std::sin(angle*330)+.18f*std::sin(angle*5750));
            }
            processor->processBlock(signal,midi);
        }
        juce::Thread::sleep(110);
        juce::Timer::callPendingTimersSynchronously();
        if(!capture("-signal"))return 3;
        processor->releaseResources();
    }
}
