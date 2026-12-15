#include <juce_audio_utils/juce_audio_utils.h>

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter();

int main(int argc, char** argv) {
    juce::ScopedJuceInitialiser_GUI gui;
    const auto output = juce::File::getCurrentWorkingDirectory().getChildFile(argc > 1 ? argv[1] : "previews");
    if (output.createDirectory().failed())
        return 1;
    for (int skin = 0; skin < 4; ++skin) {
        std::unique_ptr<juce::AudioProcessor> processor(createPluginFilter());
        juce::MemoryBlock state;
        processor->getStateInformation(state);
        const auto xml = juce::AudioProcessor::getXmlFromBinary(state.getData(), int(state.getSize()));
        if (!xml)
            return 2;
        xml->setAttribute("skin", skin);
        juce::AudioProcessor::copyXmlToBinary(*xml, state);
        processor->setStateInformation(state.getData(), int(state.getSize()));
        std::unique_ptr<juce::AudioProcessorEditor> editor(processor->createEditorAndMakeActive());
        const auto snapshot = editor->createComponentSnapshot(editor->getLocalBounds());
        const auto path = output.getChildFile("skin-" + juce::String(skin + 1) + ".png");
        if (!path.deleteFile())
            return 3;
        auto stream = path.createOutputStream();
        if (!stream || !juce::PNGImageFormat().writeImageToStream(snapshot, *stream))
            return 4;
    }
}
