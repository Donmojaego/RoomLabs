#include "../Source/PluginProcessor.h"
#include <iostream>

namespace {
bool checkRate(double rate, int block, const juce::File& audio, const juce::File& model) {
    split::Processor p;
    p.prepareToPlay(rate, block);
    if (!(model == juce::File{} ? p.separate(audio) : p.separator.request(audio, model))) return false;
    for (int count = 0; count < 300 && p.separator.progress.load() < 1.f; ++count)
        juce::Thread::sleep(10);
    if (p.separator.progress.load() < 1.f) {
        std::cerr << p.separator.status() << '\n';
        return false;
    }
    if (model != juce::File{} && p.separator.status() != "ONNX ready") return false;
    juce::AudioBuffer<float> out(2, block);
    juce::MidiBuffer midi;
    midi.addEvent(juce::MidiMessage::noteOn(1, 48, 0.9f), 1);
    midi.addEvent(juce::MidiMessage::noteOn(1, 72, 0.8f), 2);
    float peak = 0.f;
    for (int i = 0; i < int(rate / block / 2.0) + 1; ++i) {
        p.processBlock(out, midi);
        midi.clear();
        for (int ch = 0; ch < out.getNumChannels(); ++ch)
            for (int j = 0; j < out.getNumSamples(); ++j)
                if (!std::isfinite(out.getSample(ch, j))) return false;
        peak = std::max(peak, out.getMagnitude(0, block));
    }
    if (peak < .001f) return false;
    if (model != juce::File{}) return true;
    juce::MemoryBlock state;
    p.getStateInformation(state);
    split::Processor restored;
    restored.setStateInformation(state.getData(), int(state.getSize()));
    return restored.state.state.getProperty("sourceFile").toString() == audio.getFullPathName();
}
}

int main(int argc, char** argv) {
    juce::ScopedJuceInitialiser_GUI gui;
    const bool modelCheck = argc == 3 && juce::String(argv[1]) == "--model";
    const auto model = modelCheck ? juce::File::getCurrentWorkingDirectory().getChildFile(argv[2]) : juce::File{};
    if (modelCheck && !model.existsAsFile()) return 7;
    if (argc > 1 && !modelCheck) {
        const auto output = juce::File::getCurrentWorkingDirectory().getChildFile(argv[1]);
        if (output.createDirectory().failed()) return 1;
        for (int skin = 0; skin < 3; ++skin) {
            split::Processor p;
            p.state.getParameter("skin")->setValueNotifyingHost(float(skin) / 2);
            std::unique_ptr<juce::AudioProcessorEditor> editor(p.createEditorAndMakeActive());
            const auto image = editor->createComponentSnapshot(editor->getLocalBounds());
            const auto file = output.getChildFile("skin-" + juce::String(skin + 1) + ".png");
            if (!file.deleteFile()) return 2;
            auto stream = file.createOutputStream();
            if (!stream || !juce::PNGImageFormat().writeImageToStream(image, *stream)) return 3;
        }
        return 0;
    }
    const auto temp = juce::File::getSpecialLocation(juce::File::tempDirectory)
        .getNonexistentChildFile("split-room-dsp-check", ".wav");
    juce::WavAudioFormat format;
    std::unique_ptr<juce::OutputStream> file = temp.createOutputStream();
    const auto options = juce::AudioFormatWriterOptions().withSampleRate(48000).withNumChannels(2).withBitsPerSample(24);
    auto writer = format.createWriterFor(file, options);
    if (!writer) return 4;
    juce::AudioBuffer<float> audio(2, 48000);
    for (int i = 0; i < audio.getNumSamples(); ++i)
        for (int ch = 0; ch < 2; ++ch)
            audio.setSample(ch, i, .4f * std::sin(i * juce::MathConstants<float>::twoPi * 110 / 48000) + .1f * std::sin(i * .49f + ch));
    if (!writer->writeFromAudioSampleBuffer(audio, 0, audio.getNumSamples())) return 5;
    writer.reset();
    bool passed = true;
    for (double rate : {44100.,48000.,96000.})
        for (int block : {32,257,1024}) {
            const bool result = checkRate(rate, block, temp, model);
            std::cout << rate << " Hz / " << block << ": " << (result ? "PASS" : "FAIL") << '\n';
            passed &= result;
        }
    temp.deleteFile();
    return passed ? 0 : 6;
}
