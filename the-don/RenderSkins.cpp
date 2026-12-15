#include <juce_audio_utils/juce_audio_utils.h>
#include "MojoOrbit.h"
#include <memory>

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter();

namespace {
bool write(juce::Image image, const juce::File& destination) {
    if (!destination.deleteFile())
        return false;
    juce::FileOutputStream stream(destination);
    return stream.openedOk() && juce::PNGImageFormat().writeImageToStream(image, stream);
}
}

int main(int argc, char** argv) {
    juce::ScopedJuceInitialiser_GUI gui;
    const auto folder = juce::File::getCurrentWorkingDirectory().getChildFile(argc > 1 ? argv[1] : "previews");
    if (folder.createDirectory().failed())
        return 1;
    std::unique_ptr<juce::AudioProcessor> processor(createPluginFilter());
    std::unique_ptr<juce::AudioProcessorEditor> editor(processor->createEditorAndMakeActive());
    const auto panel = editor->createComponentSnapshot(editor->getLocalBounds(), true, 1.0f);
    if (!write(panel, folder.getChildFile("skin-1.png")))
        return 2;

    don::MojoOrbit orbit;
    juce::Image comparison(juce::Image::RGB, 720, 270, true);
    const auto start = juce::Time::getMillisecondCounterHiRes();
    {
    juce::Graphics g(comparison);
    g.fillAll(juce::Colour(0xff171822));
    constexpr std::array drives{0.f, .55f, 1.f};
    constexpr std::array levels{0.f, .3f, .8f};
    for (int i = 0; i < 3; ++i) {
        for (int frame = 0; frame < 24; ++frame)
            orbit.advance(drives[i], levels[i], 1.f / 30.f);
        orbit.paint(g, {float(i * 240 + 8), 3.f, 224.f, 224.f}, drives[i]);
        g.setColour(juce::Colours::white);
        g.drawText("Mojo " + juce::String(int(drives[i] * 100.f)) + " %",
                   i * 240, 230, 240, 29, juce::Justification::centred);
    }
    }
    const double renderMs = juce::Time::getMillisecondCounterHiRes() - start;
    if (!write(comparison, folder.getChildFile("mojo-orbits.png")))
        return 3;
    const auto report = folder.getChildFile("RAPPORT-ANIMATION.txt");
    return report.replaceWithText("3 états rendus à 224 px. Temps total hors écriture PNG : "
                                  + juce::String(renderMs, 2) + " ms.\n") ? 0 : 4;
}
