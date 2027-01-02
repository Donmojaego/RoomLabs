#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "RLLicense.h"
#include "Library.h"
#include "engine/LoopEngine.h"
#include <deque>

class LoopyProcessor : public juce::AudioProcessor, private juce::Timer, private juce::Thread
{
public:
    LoopyProcessor();
    ~LoopyProcessor() override;
    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& l) const override { return l.getMainOutputChannelSet() == juce::AudioChannelSet::stereo(); }
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "LOOPY"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return "LOOPY"; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    // ---- interface
    void loadFamily (const juce::String& familyId);
    void loadLoop (int track, const juce::String& loopId);
    void stepLoop (int track, int dir);                       // boucle suivante / précédente du même rôle
    void setPreview (const juce::String& loopId);             // "" = arrêt
    void setPlaying (bool b) { internalPlay = b; }
    juce::String trackLoop (int t) const { const juce::ScopedLock l (lock); return assigned[(size_t) t]; }
    juce::String previewLoop() const { const juce::ScopedLock l (lock); return previewId; }
    bool isLoading (int t) const { return loading[(size_t) t].load(); }
    double currentBpm() const { return hostBpm.load(); }
    bool hostIsPlaying() const { return hostPlaying.load(); }
    bool internalPlaying() const { return internalPlay.load(); }

    juce::AudioProcessorValueTreeState state;
    Library library;
    loopy::Engine engine;
    rl::License license;
    juce::var projectUi;                                      // préférences propres au projet (thème…)
    static const char* roleName (int t) { static const char* r[5] = { "drums", "top", "bass", "perc", "instru" }; return r[t]; }

private:
    std::array<std::array<std::atomic<float>*, 5>, 5> trackParams {};
    enum BlockParam { bpmParam, masterParam, originalParam, stOn, stDiv, rvOn, rvMode,
                      chOn, chRate, chDepth, chMix, mdOn, mdAmt, mdSeed, blockParamCount };
    std::array<std::atomic<float>*, blockParamCount> blockParams {};
    struct Job { int slot; juce::String id; double bpm; double semis; double rate; };   // slot 5 = écoute
    void run() override;                                       // fil de calage (time-stretch)
    void timerCallback() override;                             // relances, libération des anciennes boucles
    double semisFor (int slot, const juce::String& id) const;
    void request (int slot);
    void publish (int slot, std::unique_ptr<loopy::Rendered> r, const Job& j);

    juce::CriticalSection lock;
    std::array<juce::String, 6> assigned;                      // 0..4 pistes, 5 = écoute
    juce::String& previewId = assigned[5];
    std::array<Job, 6> done {};                                // ce qui est réellement en place
    std::array<std::atomic<bool>, 6> loading {};
    std::deque<Job> queue; juce::WaitableEvent wake;
    std::vector<std::pair<juce::uint32, std::unique_ptr<loopy::Rendered>>> retired;
    std::array<std::unique_ptr<loopy::Rendered>, 6> live;
    std::atomic<double> hostBpm { 120 }, rate { 48000 };
    std::atomic<bool> hostPlaying { false }, internalPlay { false }, wasLicensed { true }, previewOn { false };
    bool wasHostPlaying = false;
    double lastBpmSeen = 120; juce::uint32 bpmChangedAt = 0;
    std::array<std::atomic<float>*, 5> transpose {}; std::atomic<float>* keyParam = nullptr;
};
