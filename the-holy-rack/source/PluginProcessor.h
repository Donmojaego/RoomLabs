#pragma once

#include "engine/RackEngine.h"
#include "host/SkinRegistry.h"
#include "RLLicense.h"

#include <juce_audio_processors/juce_audio_processors.h>
#include <array>
#include <atomic>
#include <memory>

class TheHolyRackProcessor : public juce::AudioProcessor,
                             private juce::AudioProcessorValueTreeState::Listener {
public:
    static constexpr int kMaxSlots = rla::RackEngine::kMaxSlots;

    struct SlotState {
        bool hasPlugin = false;
        juce::PluginDescription description;
        std::unique_ptr<juce::AudioPluginInstance> instance;
        int autoSkinId = 11;
        int manualSkinId = 0; // 0 = auto, 1..20 = override manuel
        int cachedLatency = 0;
    };

    TheHolyRackProcessor();
    ~TheHolyRackProcessor() override;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;

    bool isBusesLayoutSupported(const BusesLayout& layouts) const override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.5; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return "Default"; }
    void changeProgramName(int, const juce::String&) override {}

    void getStateInformation(juce::MemoryBlock& destData) override;
    void setStateInformation(const void* data, int sizeInBytes) override;

    // API Rack & Hosting (Message Thread)
    juce::AudioProcessorValueTreeState& getAPVTS() noexcept { return apvts_; }
    const rla::SkinRegistry& getSkinRegistry() const noexcept { return skinRegistry_; }
    rla::SkinRegistry& getSkinRegistry() noexcept { return skinRegistry_; }

    void scanSystemPluginsAsync(bool forceRescan = false);
    bool isScanning() const noexcept { return scanning_.load(std::memory_order_relaxed); }

    std::vector<juce::PluginDescription> getAvailablePlugins(bool onlyRoomLabs) const;
    bool isShowAllPluginsEnabled() const noexcept { return showAllPlugins_.load(std::memory_order_relaxed); }
    void setShowAllPluginsEnabled(bool showAll);

    bool loadPluginIntoSlot(int slotIndex, const juce::PluginDescription& desc);
    void unloadSlot(int slotIndex);
    void moveSlotOrder(int fromDisplayPos, int toDisplayPos);
    void setSlotManualSkin(int slotIndex, int skinId);

    int getSlotIdAtDisplayPos(int displayPos) const noexcept;
    int getVisibleSlotCount() const noexcept { return visibleSlots_.load(std::memory_order_relaxed); }
    void addVisibleSlot();

    bool isSlotOccupied(int slotIndex) const noexcept;
    juce::String getSlotPluginName(int slotIndex) const;
    juce::String getSlotManufacturer(int slotIndex) const;
    int getSlotEffectiveSkinId(int slotIndex) const noexcept;
    int getSlotManualSkinId(int slotIndex) const noexcept;
    juce::AudioPluginInstance* getSlotPluginInstance(int slotIndex) const noexcept;

    rla::RackTelemetry getTelemetry() const noexcept { return engine_.getTelemetry(); }
    void copyScopeData(float* dest, int numSamples) const noexcept { engine_.copyScopeData(dest, numSamples); }
    int getTotalLatencySamples() const noexcept { return engine_.getTotalLatencySamples(); }

    rl::License& getLicense() noexcept { return license_; }

    std::function<void()> onRackChanged;
    std::function<void()> onPluginListUpdated;

    static juce::String slotParamId(int slotIndex, const char* suffix);

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();
    void parameterChanged(const juce::String& parameterID, float newValue) override;
    void syncEngineFromParams();
    void updateTotalLatency();
    void loadKnownPluginCache();
    void saveKnownPluginCache();

    static void processHostedSlotStatic(void* userData, int slotIndex, float* left, float* right, int numSamples);
    void processHostedSlot(int slotIndex, float* left, float* right, int numSamples);

    juce::AudioProcessorValueTreeState apvts_;
    rla::RackEngine engine_;
    rla::SkinRegistry skinRegistry_;
    rl::License license_;

    juce::AudioPluginFormatManager formatManager_;
    juce::KnownPluginList knownPlugins_;
    mutable juce::CriticalSection pluginListLock_;
    std::atomic<bool> scanning_{false};
    std::atomic<bool> showAllPlugins_{false};
    std::atomic<int> visibleSlots_{8};

    std::array<SlotState, kMaxSlots> slots_{};
    std::array<int, kMaxSlots> slotOrder_{};
    mutable juce::SpinLock audioSlotLock_;

    // Pointeurs de paramètres mis en cache (zéro recherche dans processBlock)
    std::atomic<float>* pMasterGain_ = nullptr;
    std::atomic<float>* pLowCutOn_ = nullptr;
    std::atomic<float>* pLowCutFreq_ = nullptr;
    std::atomic<float>* pLowCutSlope_ = nullptr;
    std::atomic<float>* pLimiterOn_ = nullptr;

    struct SlotParamPtrs {
        std::atomic<float>* bypass = nullptr;
        std::atomic<float>* inDb = nullptr;
        std::atomic<float>* mixPct = nullptr;
        std::atomic<float>* outDb = nullptr;
    };
    std::array<SlotParamPtrs, kMaxSlots> slotParamPtrs_{};

    // Buffers pré-alloués pour l'exécution des plugins hébergés (zéro alloc audio thread)
    juce::AudioBuffer<float> hostBuffer_;
    juce::MidiBuffer currentMidi_;
    double currentSampleRate_ = 44100.0;
    int currentBlockSize_ = 512;

    std::shared_ptr<std::atomic<bool>> alive_ = std::make_shared<std::atomic<bool>>(true);

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(TheHolyRackProcessor)
};
