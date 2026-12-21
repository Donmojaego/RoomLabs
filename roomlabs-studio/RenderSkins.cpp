#include <juce_audio_utils/juce_audio_utils.h>
#include <memory>
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter();
int main(int argc,char** argv){
    juce::ScopedJuceInitialiser_GUI gui;
    const auto folder=juce::File::getCurrentWorkingDirectory().getChildFile(argc>1?argv[1]:"previews");
    if(folder.createDirectory().failed())return 1;
    const bool withDemo=argc>2&&juce::String(argv[2])=="--demo";
    auto snap=[&](int i,bool demo,bool detail,const juce::String& name)->int{
        std::unique_ptr<juce::AudioProcessor> p(createPluginFilter());
        juce::XmlElement state(LAB_DEVICE<2?"RoomLabsAnalysis":"RoomLabsStudio");
        state.setAttribute("skin",i);
        if(demo)state.setAttribute("demo",true);
        if(detail)state.setAttribute("detail",true);
        juce::MemoryBlock data;juce::AudioProcessor::copyXmlToBinary(state,data);p->setStateInformation(data.getData(),int(data.getSize()));
        std::unique_ptr<juce::AudioProcessorEditor> editor(p->createEditorAndMakeActive());
        const auto frame=editor->createComponentSnapshot(editor->getLocalBounds(),true,1.0f);
        auto path=folder.getChildFile(name);if(!path.deleteFile())return 2;
        juce::FileOutputStream stream(path);if(!stream.openedOk()||!juce::PNGImageFormat().writeImageToStream(frame,stream))return 3;
        return 0;
    };
    for(int i=0;i<(LAB_DEVICE<2?3:2);++i){
        if(const int rc=snap(i,false,false,"skin-"+juce::String(i+1)+".png"))return rc;
        if(withDemo&&LAB_DEVICE==0){
            if(const int rc=snap(i,true,false,"demo-"+juce::String(i+1)+".png"))return rc;
            if(const int rc=snap(i,true,true,"detail-"+juce::String(i+1)+".png"))return rc;
        }
    }
}
