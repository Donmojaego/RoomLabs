#include <juce_audio_utils/juce_audio_utils.h>
#include <memory>
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter();
int main(int argc,char** argv){
    juce::ScopedJuceInitialiser_GUI gui;
    const auto folder=juce::File::getCurrentWorkingDirectory().getChildFile(argc>1?argv[1]:"previews");
    if(folder.createDirectory().failed())return 1;
    for(int i=0;i<2;++i){
        std::unique_ptr<juce::AudioProcessor> p(createPluginFilter());
        juce::MemoryBlock data;
        p->getStateInformation(data);
        auto state=juce::AudioProcessor::getXmlFromBinary(data.getData(),int(data.getSize()));
        if(!state)return 2;
        state->setAttribute("skin",i);
        state->setAttribute("drawer",-1);
        juce::AudioProcessor::copyXmlToBinary(*state,data);
        p->setStateInformation(data.getData(),int(data.getSize()));
        std::unique_ptr<juce::AudioProcessorEditor> editor(p->createEditorAndMakeActive());
        const auto frame=editor->createComponentSnapshot(editor->getLocalBounds(),true,1.0f);
        auto path=folder.getChildFile("skin-"+juce::String(i+1)+".png");if(!path.deleteFile())return 2;
        juce::FileOutputStream stream(path);if(!stream.openedOk()||!juce::PNGImageFormat().writeImageToStream(frame,stream))return 3;
    }
    for(const int fxIdx : {2, 4, 5, 7}){
        std::unique_ptr<juce::AudioProcessor> p(createPluginFilter());
        juce::MemoryBlock data; p->getStateInformation(data);
        auto state=juce::AudioProcessor::getXmlFromBinary(data.getData(),int(data.getSize()));
        if(!state)return 2;
        state->setAttribute("skin",0);
        state->setAttribute("drawer",fxIdx);
        juce::AudioProcessor::copyXmlToBinary(*state,data);
        p->setStateInformation(data.getData(),int(data.getSize()));
        std::unique_ptr<juce::AudioProcessorEditor> editor(p->createEditorAndMakeActive());
        const auto frame=editor->createComponentSnapshot(editor->getLocalBounds(),true,1.0f);
        auto path=folder.getChildFile("drawer-"+juce::String(fxIdx)+".png");(void)path.deleteFile();
        juce::FileOutputStream stream(path);if(!stream.openedOk()||!juce::PNGImageFormat().writeImageToStream(frame,stream))return 3;
    }
}
