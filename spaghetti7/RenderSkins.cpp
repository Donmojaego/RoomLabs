#include <juce_audio_utils/juce_audio_utils.h>
#include <memory>

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter();

static bool saveShot(juce::AudioProcessorEditor& editor, const juce::File& path) {
    const auto frame = editor.createComponentSnapshot(editor.getLocalBounds(), true, 1.0f);
    if (!path.deleteFile()) return false;
    juce::FileOutputStream stream(path);
    return stream.openedOk() && juce::PNGImageFormat().writeImageToStream(frame, stream);
}

int main(int argc, char** argv) {
    juce::ScopedJuceInitialiser_GUI gui;
    const auto folder = juce::File::getCurrentWorkingDirectory().getChildFile(argc > 1 ? argv[1] : "previews");
    if (folder.createDirectory().failed()) return 1;

    for (int i = 0; i < 8; ++i) {
        std::unique_ptr<juce::AudioProcessor> p(createPluginFilter());
        p->setCurrentProgram(i * 20 + 1);
        std::unique_ptr<juce::AudioProcessorEditor> editor(p->createEditorAndMakeActive());
        if (!saveShot(*editor, folder.getChildFile("skin-" + juce::String(i + 1) + ".png"))) return 2;
    }

    // Extra render showing EFFETS drawer toggle + Synth preset verification
    {
        std::unique_ptr<juce::AudioProcessor> p(createPluginFilter());
        p->setCurrentProgram(21); // Carbonara Velluto PPG
        std::unique_ptr<juce::AudioProcessorEditor> editor(p->createEditorAndMakeActive());
        if (!saveShot(*editor, folder.getChildFile("spaghetti7-main.png"))) return 3;
    }
    {
        std::unique_ptr<juce::AudioProcessor> p(createPluginFilter());
        p->setCurrentProgram(21); // Carbonara Velluto PPG
        juce::MemoryBlock stateBlock;
        p->getStateInformation(stateBlock);
        if (auto xml = juce::AudioProcessor::getXmlFromBinary(stateBlock.getData(), int(stateBlock.getSize()))) {
            xml->setAttribute("showEffects", "1");
            juce::MemoryBlock modified;
            juce::AudioProcessor::copyXmlToBinary(*xml, modified);
            p->setStateInformation(modified.getData(), int(modified.getSize()));
        }
        std::unique_ptr<juce::AudioProcessorEditor> editor(p->createEditorAndMakeActive());
        if (!saveShot(*editor, folder.getChildFile("spaghetti7-effects.png"))) return 4;
    }
    return 0;
}
