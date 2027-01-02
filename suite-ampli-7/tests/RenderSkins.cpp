#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include <memory>

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter();

static void setParam(juce::AudioProcessor& proc, const char* targetId, float rawValue) {
    for (auto* param : proc.getParameters()) {
        if (auto* pWithId = dynamic_cast<juce::AudioProcessorParameterWithID*>(param)) {
            if (pWithId->getParameterID() == targetId) {
                if (auto* ranged = dynamic_cast<juce::RangedAudioParameter*>(param))
                    param->setValueNotifyingHost(ranged->convertTo0to1(rawValue));
                return;
            }
        }
    }
}

static bool saveSnapshot(juce::AudioProcessor& proc, const juce::File& outFile) {
    std::unique_ptr<juce::AudioProcessorEditor> ed(proc.createEditorAndMakeActive());
    if (!ed) return false;
    ed->setSize(ed->getWidth(), ed->getHeight());
    ed->resized();
    const auto img = ed->createComponentSnapshot(ed->getLocalBounds(), true, 1.0f);
    outFile.deleteFile();
    juce::FileOutputStream stream(outFile);
    const bool ok = stream.openedOk() && juce::PNGImageFormat().writeImageToStream(img, stream);
    proc.editorBeingDeleted(ed.get());
    ed.reset();
    return ok;
}

int main(int argc, char** argv) {
    juce::ScopedJuceInitialiser_GUI gui;
    const juce::File dir(argc > 1 ? juce::String(argv[1]) : juce::File::getCurrentWorkingDirectory().getFullPathName());
    dir.createDirectory();
    const juce::String prefix = (argc > 2) ? juce::String(argv[2]) : "shot";

    std::unique_ptr<juce::AudioProcessor> proc(createPluginFilter());
    proc->prepareToPlay(48000.0, 512);

#if AMPLI7_RENDER_RACK
    for (int view = 0; view < 3; ++view) {
        setParam(*proc, "view_mode", static_cast<float>(view));
        if (!saveSnapshot(*proc, dir.getChildFile(prefix + "_view" + juce::String(view + 1) + ".png")))
            return 2;
    }
#else
    for (int amp : {0, 3}) {
        setParam(*proc, "amp_model", static_cast<float>(amp));
        if (!saveSnapshot(*proc, dir.getChildFile(prefix + "_amp" + juce::String(amp + 1) + ".png")))
            return 2;
    }
#endif
    return 0;
}
