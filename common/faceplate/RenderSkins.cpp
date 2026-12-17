#include <juce_audio_utils/juce_audio_utils.h>
#include <memory>

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter();

int main(int argc, char** argv) {
    juce::ScopedJuceInitialiser_GUI gui;
    const auto directory = juce::File::getCurrentWorkingDirectory().getChildFile(argc > 1 ? argv[1] : "skin-renders");
    if (directory.createDirectory().failed())
        return 1;
#if RL_VINTAGE_EQ_FACE
    const char* labels[] {"a", "b", "c", "d", "e", "f", "g", "h", "i"};
#else
    const char* labels[] {"a", "b", "c"};
#endif
    for (int skin = 0; skin < static_cast<int>(std::size(labels)); ++skin) {
        std::unique_ptr<juce::AudioProcessor> processor(createPluginFilter());
        juce::ValueTree state("RoomLabsEffect");
        state.setProperty("skin", skin, nullptr);
        juce::MemoryBlock data;
        juce::AudioProcessor::copyXmlToBinary(*state.createXml(), data);
        processor->setStateInformation(data.getData(), static_cast<int>(data.getSize()));
        std::unique_ptr<juce::AudioProcessorEditor> editor(processor->createEditorAndMakeActive());
        auto image = editor->createComponentSnapshot(editor->getLocalBounds(), true, 1.0f);
        auto file = directory.getChildFile(juce::String(labels[skin]) + ".png");
        if (!file.deleteFile())
            return 2;
        juce::FileOutputStream stream(file);
        if (!stream.openedOk() || !juce::PNGImageFormat().writeImageToStream(image, stream))
            return 3;
    }
}
