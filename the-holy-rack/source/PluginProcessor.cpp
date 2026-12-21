#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace {
juce::File getPluginCacheFile() {
    auto dir = juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory)
                   .getChildFile("Room Labs Audio")
                   .getChildFile("TheHolyRack");
    dir.createDirectory();
    return dir.getChildFile("KnownPlugins.xml");
}
} // namespace

juce::String TheHolyRackProcessor::slotParamId(int slotIndex, const char* suffix) {
    return "slot_" + juce::String(slotIndex + 1).paddedLeft('0', 2) + "_" + suffix;
}

juce::AudioProcessorValueTreeState::ParameterLayout TheHolyRackProcessor::createParameterLayout() {
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;

    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID("master_gain", 1), "Master Output Gain",
        juce::NormalisableRange<float>(-24.0f, 12.0f, 0.1f), 0.0f,
        juce::AudioParameterFloatAttributes().withLabel("dB")));

    params.push_back(std::make_unique<juce::AudioParameterBool>(
        juce::ParameterID("lowcut_on", 1), "Low Cut", false));

    auto freqRange = juce::NormalisableRange<float>(20.0f, 500.0f, 0.5f, 0.45f);
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID("lowcut_freq", 1), "Low Cut Frequency",
        freqRange, 20.0f,
        juce::AudioParameterFloatAttributes().withLabel("Hz")));

    params.push_back(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID("lowcut_slope", 1), "Low Cut Slope",
        juce::StringArray{ "12 dB/oct", "24 dB/oct", "48 dB/oct", "96 dB/oct" }, 1));

    params.push_back(std::make_unique<juce::AudioParameterBool>(
        juce::ParameterID("limiter_on", 1), "Safety Limiter", true));

    for (int i = 0; i < kMaxSlots; ++i) {
        const juce::String prefix = "Slot " + juce::String(i + 1) + " ";
        params.push_back(std::make_unique<juce::AudioParameterBool>(
            juce::ParameterID(slotParamId(i, "bypass"), 1), prefix + "Bypass", false));
        params.push_back(std::make_unique<juce::AudioParameterFloat>(
            juce::ParameterID(slotParamId(i, "in"), 1), prefix + "Input Gain",
            juce::NormalisableRange<float>(-24.0f, 24.0f, 0.1f), 0.0f,
            juce::AudioParameterFloatAttributes().withLabel("dB")));
        params.push_back(std::make_unique<juce::AudioParameterFloat>(
            juce::ParameterID(slotParamId(i, "mix"), 1), prefix + "Mix",
            juce::NormalisableRange<float>(0.0f, 100.0f, 0.5f), 100.0f,
            juce::AudioParameterFloatAttributes().withLabel("%")));
        params.push_back(std::make_unique<juce::AudioParameterFloat>(
            juce::ParameterID(slotParamId(i, "out"), 1), prefix + "Output Gain",
            juce::NormalisableRange<float>(-24.0f, 24.0f, 0.1f), 0.0f,
            juce::AudioParameterFloatAttributes().withLabel("dB")));
    }

    return { params.begin(), params.end() };
}

TheHolyRackProcessor::TheHolyRackProcessor()
    : AudioProcessor(BusesProperties()
                         .withInput("Input", juce::AudioChannelSet::stereo(), true)
                         .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      apvts_(*this, nullptr, "THE_HOLY_RACK", createParameterLayout()) {
    for (int i = 0; i < kMaxSlots; ++i) {
        slotOrder_[i] = i;
    }

    pMasterGain_ = apvts_.getRawParameterValue("master_gain");
    pLowCutOn_ = apvts_.getRawParameterValue("lowcut_on");
    pLowCutFreq_ = apvts_.getRawParameterValue("lowcut_freq");
    pLowCutSlope_ = apvts_.getRawParameterValue("lowcut_slope");
    pLimiterOn_ = apvts_.getRawParameterValue("limiter_on");

    apvts_.addParameterListener("master_gain", this);
    apvts_.addParameterListener("lowcut_on", this);
    apvts_.addParameterListener("lowcut_freq", this);
    apvts_.addParameterListener("lowcut_slope", this);
    apvts_.addParameterListener("limiter_on", this);

    for (int i = 0; i < kMaxSlots; ++i) {
        slotParamPtrs_[i].bypass = apvts_.getRawParameterValue(slotParamId(i, "bypass"));
        slotParamPtrs_[i].inDb = apvts_.getRawParameterValue(slotParamId(i, "in"));
        slotParamPtrs_[i].mixPct = apvts_.getRawParameterValue(slotParamId(i, "mix"));
        slotParamPtrs_[i].outDb = apvts_.getRawParameterValue(slotParamId(i, "out"));

        apvts_.addParameterListener(slotParamId(i, "bypass"), this);
        apvts_.addParameterListener(slotParamId(i, "in"), this);
        apvts_.addParameterListener(slotParamId(i, "mix"), this);
        apvts_.addParameterListener(slotParamId(i, "out"), this);
    }

#if JUCE_MAJOR_VERSION >= 9
    juce::addDefaultFormatsToManager(formatManager_);
#else
    formatManager_.addDefaultFormats();
#endif
    license_.start();
    loadKnownPluginCache();
    syncEngineFromParams();
}

TheHolyRackProcessor::~TheHolyRackProcessor() {
    alive_->store(false, std::memory_order_release);
    apvts_.removeParameterListener("master_gain", this);
    apvts_.removeParameterListener("lowcut_on", this);
    apvts_.removeParameterListener("lowcut_freq", this);
    apvts_.removeParameterListener("lowcut_slope", this);
    apvts_.removeParameterListener("limiter_on", this);

    for (int i = 0; i < kMaxSlots; ++i) {
        apvts_.removeParameterListener(slotParamId(i, "bypass"), this);
        apvts_.removeParameterListener(slotParamId(i, "in"), this);
        apvts_.removeParameterListener(slotParamId(i, "mix"), this);
        apvts_.removeParameterListener(slotParamId(i, "out"), this);
    }

    const juce::SpinLock::ScopedLockType lock(audioSlotLock_);
    for (auto& s : slots_) {
        if (s.instance) {
            s.instance->releaseResources();
            s.instance.reset();
        }
    }
}

void TheHolyRackProcessor::prepareToPlay(double sampleRate, int samplesPerBlock) {
    currentSampleRate_ = sampleRate > 8000.0 ? sampleRate : 44100.0;
    currentBlockSize_ = samplesPerBlock > 0 ? samplesPerBlock : 512;

    engine_.prepare(currentSampleRate_, currentBlockSize_);
    hostBuffer_.setSize(2, currentBlockSize_, false, true, true);
    currentMidi_.ensureSize(4096);

    {
        const juce::SpinLock::ScopedLockType lock(audioSlotLock_);
        for (auto& s : slots_) {
            if (s.instance) {
                s.instance->setRateAndBufferSizeDetails(currentSampleRate_, currentBlockSize_);
                s.instance->prepareToPlay(currentSampleRate_, currentBlockSize_);
                s.cachedLatency = s.instance->getLatencySamples();
            }
        }
    }

    syncEngineFromParams();
    updateTotalLatency();
}

void TheHolyRackProcessor::releaseResources() {
    const juce::SpinLock::ScopedLockType lock(audioSlotLock_);
    for (auto& s : slots_) {
        if (s.instance) s.instance->releaseResources();
    }
}

bool TheHolyRackProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const {
    const auto out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo()) {
        return false;
    }
    if (layouts.getMainInputChannelSet() != out) {
        return false;
    }
    return true;
}

void TheHolyRackProcessor::parameterChanged(const juce::String&, float) {
    syncEngineFromParams();
}

void TheHolyRackProcessor::syncEngineFromParams() {
    rla::RackGlobalParams gp{};
    gp.masterOutputDb = pMasterGain_->load(std::memory_order_relaxed);
    gp.lowCutEnabled = pLowCutOn_->load(std::memory_order_relaxed) >= 0.5f;
    gp.lowCutFreqHz = pLowCutFreq_->load(std::memory_order_relaxed);
    gp.lowCutSlope = static_cast<rla::LowCutSlope>(
        juce::jlimit(0, 3, static_cast<int>(std::round(pLowCutSlope_->load(std::memory_order_relaxed)))));
    gp.limiterEnabled = pLimiterOn_->load(std::memory_order_relaxed) >= 0.5f;
    gp.limiterCeilingDb = -1.0f;
    engine_.setGlobalParams(gp);

    for (int i = 0; i < kMaxSlots; ++i) {
        rla::RackSlotParams sp{};
        sp.active = slots_[i].hasPlugin;
        sp.bypassed = slotParamPtrs_[i].bypass->load(std::memory_order_relaxed) >= 0.5f;
        sp.inputGainDb = slotParamPtrs_[i].inDb->load(std::memory_order_relaxed);
        sp.mix = slotParamPtrs_[i].mixPct->load(std::memory_order_relaxed) * 0.01f;
        sp.outputGainDb = slotParamPtrs_[i].outDb->load(std::memory_order_relaxed);
        sp.latencySamples = slots_[i].cachedLatency;
        engine_.setSlotParams(i, sp);
    }

    engine_.setSlotOrder(slotOrder_);
    updateTotalLatency();
}

void TheHolyRackProcessor::updateTotalLatency() {
    setLatencySamples(engine_.getTotalLatencySamples());
}

void TheHolyRackProcessor::processHostedSlotStatic(void* userData, int slotIndex, float* left, float* right, int numSamples) {
    static_cast<TheHolyRackProcessor*>(userData)->processHostedSlot(slotIndex, left, right, numSamples);
}

void TheHolyRackProcessor::processHostedSlot(int slotIndex, float* left, float* right, int numSamples) {
    if (slotIndex < 0 || slotIndex >= kMaxSlots) return;
    if (numSamples > hostBuffer_.getNumSamples()) return;

    const juce::SpinLock::ScopedTryLockType tryLock(audioSlotLock_);
    if (!tryLock.isLocked()) return;

    auto& slot = slots_[slotIndex];
    if (!slot.hasPlugin || !slot.instance) return;

    auto* dstL = hostBuffer_.getWritePointer(0);
    auto* dstR = hostBuffer_.getWritePointer(1);
    std::memcpy(dstL, left, sizeof(float) * static_cast<size_t>(numSamples));
    if (right) {
        std::memcpy(dstR, right, sizeof(float) * static_cast<size_t>(numSamples));
    } else {
        std::memcpy(dstR, left, sizeof(float) * static_cast<size_t>(numSamples));
    }

    juce::AudioBuffer<float> view(hostBuffer_.getArrayOfWritePointers(),
                                  juce::jmin(2, slot.instance->getTotalNumOutputChannels() > 0
                                                    ? juce::jmax(slot.instance->getTotalNumInputChannels(),
                                                                 slot.instance->getTotalNumOutputChannels())
                                                    : 2),
                                  numSamples);
    // Sécurité: limiter à 2 canaux max dans hostBuffer_
    juce::AudioBuffer<float> stereoView(hostBuffer_.getArrayOfWritePointers(), 2, numSamples);
    slot.instance->processBlock(stereoView, currentMidi_);

    std::memcpy(left, stereoView.getReadPointer(0), sizeof(float) * static_cast<size_t>(numSamples));
    if (right) {
        std::memcpy(right, stereoView.getReadPointer(1), sizeof(float) * static_cast<size_t>(numSamples));
    }
}

void TheHolyRackProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages) {
    juce::ScopedNoDenormals noDenormals;

    const int numSamples = buffer.getNumSamples();
    const int numChannels = buffer.getNumChannels();
    if (numSamples <= 0 || numChannels <= 0) return;

    for (int ch = getTotalNumInputChannels(); ch < numChannels; ++ch) {
        buffer.clear(ch, 0, numSamples);
    }

    // Resynchroniser les paramètres atomiques vers le moteur sans allocation
    rla::RackGlobalParams gp{};
    gp.masterOutputDb = pMasterGain_->load(std::memory_order_relaxed);
    gp.lowCutEnabled = pLowCutOn_->load(std::memory_order_relaxed) >= 0.5f;
    gp.lowCutFreqHz = pLowCutFreq_->load(std::memory_order_relaxed);
    gp.lowCutSlope = static_cast<rla::LowCutSlope>(
        juce::jlimit(0, 3, static_cast<int>(std::round(pLowCutSlope_->load(std::memory_order_relaxed)))));
    gp.limiterEnabled = pLimiterOn_->load(std::memory_order_relaxed) >= 0.5f;
    gp.limiterCeilingDb = -1.0f;
    engine_.setGlobalParams(gp);

    for (int i = 0; i < kMaxSlots; ++i) {
        rla::RackSlotParams sp{};
        sp.active = slots_[i].hasPlugin;
        sp.bypassed = slotParamPtrs_[i].bypass->load(std::memory_order_relaxed) >= 0.5f;
        sp.inputGainDb = slotParamPtrs_[i].inDb->load(std::memory_order_relaxed);
        sp.mix = slotParamPtrs_[i].mixPct->load(std::memory_order_relaxed) * 0.01f;
        sp.outputGainDb = slotParamPtrs_[i].outDb->load(std::memory_order_relaxed);
        sp.latencySamples = slots_[i].cachedLatency;
        engine_.setSlotParams(i, sp);
    }

    currentMidi_.clear();
    currentMidi_.addEvents(midiMessages, 0, numSamples, 0);

    float* left = buffer.getWritePointer(0);
    float* right = numChannels > 1 ? buffer.getWritePointer(1) : nullptr;
    engine_.process(left, right, numSamples, &TheHolyRackProcessor::processHostedSlotStatic, this);
}

void TheHolyRackProcessor::loadKnownPluginCache() {
    auto file = getPluginCacheFile();
    if (!file.existsAsFile()) return;
    if (auto xml = juce::XmlDocument::parse(file)) {
        const juce::ScopedLock sl(pluginListLock_);
        knownPlugins_.recreateFromXml(*xml);
    }
}

void TheHolyRackProcessor::saveKnownPluginCache() {
    const juce::ScopedLock sl(pluginListLock_);
    if (auto xml = knownPlugins_.createXml()) {
        xml->writeTo(getPluginCacheFile());
    }
}

void TheHolyRackProcessor::scanSystemPluginsAsync(bool forceRescan) {
    if (scanning_.exchange(true)) return;

    auto aliveFlag = alive_;
    std::thread([aliveFlag, this, forceRescan]() {
        if (!aliveFlag->load(std::memory_order_acquire)) return;
        juce::KnownPluginList tempList;
        if (!forceRescan) {
            const juce::ScopedLock sl(pluginListLock_);
            if (auto xml = knownPlugins_.createXml()) {
                tempList.recreateFromXml(*xml);
            }
        }

        for (int f = 0; f < formatManager_.getNumFormats(); ++f) {
            if (!aliveFlag->load(std::memory_order_acquire)) return;
            auto* format = formatManager_.getFormat(f);
            if (!format) continue;

            const auto paths = format->getDefaultLocationsToSearch();
            juce::PluginDirectoryScanner scanner(tempList, *format, paths, true, juce::File());
            juce::String pluginName;
            while (scanner.scanNextFile(true, pluginName)) {
                if (!aliveFlag->load(std::memory_order_acquire)) return;
            }
        }

        // Filtrer pour retirer The Holy Rack lui-même
        for (int i = tempList.getNumTypes() - 1; i >= 0; --i) {
            const auto d = tempList.getTypes()[i];
            if (d.name == JucePlugin_Name || d.uniqueId == JucePlugin_PluginCode) {
                tempList.removeType(d);
            }
        }

        if (!aliveFlag->load(std::memory_order_acquire)) return;
        {
            const juce::ScopedLock sl(pluginListLock_);
            knownPlugins_.clear();
            for (const auto& t : tempList.getTypes()) {
                knownPlugins_.addType(t);
            }
        }
        saveKnownPluginCache();
        scanning_.store(false);

        juce::MessageManager::callAsync([aliveFlag, this]() {
            if (aliveFlag->load(std::memory_order_acquire) && onPluginListUpdated) {
                onPluginListUpdated();
            }
        });
    }).detach();
}

std::vector<juce::PluginDescription> TheHolyRackProcessor::getAvailablePlugins(bool onlyRoomLabs) const {
    const juce::ScopedLock sl(pluginListLock_);
    std::vector<juce::PluginDescription> out;
    for (const auto& d : knownPlugins_.getTypes()) {
        if (d.name == JucePlugin_Name) continue;
        if (!onlyRoomLabs || skinRegistry_.isRoomLabsManufacturer(d.manufacturerName)) {
            out.push_back(d);
        }
    }
    std::sort(out.begin(), out.end(), [](const auto& a, const auto& b) {
        return a.name.compareIgnoreCase(b.name) < 0;
    });
    return out;
}

void TheHolyRackProcessor::setShowAllPluginsEnabled(bool showAll) {
    showAllPlugins_.store(showAll);
    if (onPluginListUpdated) onPluginListUpdated();
}

bool TheHolyRackProcessor::loadPluginIntoSlot(int slotIndex, const juce::PluginDescription& desc) {
    if (slotIndex < 0 || slotIndex >= kMaxSlots) return false;

    juce::String errorMsg;
    auto instance = formatManager_.createPluginInstance(desc, currentSampleRate_, currentBlockSize_, errorMsg);
    if (!instance) return false;

    instance->setRateAndBufferSizeDetails(currentSampleRate_, currentBlockSize_);
    instance->prepareToPlay(currentSampleRate_, currentBlockSize_);

    const int autoSkin = skinRegistry_.resolveSkinForPlugin(desc.fileOrIdentifier, desc.name);
    const int lat = instance->getLatencySamples();

    std::unique_ptr<juce::AudioPluginInstance> oldInstance;
    {
        const juce::SpinLock::ScopedLockType lock(audioSlotLock_);
        oldInstance = std::move(slots_[slotIndex].instance);
        slots_[slotIndex].instance = std::move(instance);
        slots_[slotIndex].description = desc;
        slots_[slotIndex].hasPlugin = true;
        slots_[slotIndex].autoSkinId = autoSkin;
        slots_[slotIndex].manualSkinId = 0;
        slots_[slotIndex].cachedLatency = lat;
    }

    if (oldInstance) {
        oldInstance->releaseResources();
        oldInstance.reset();
    }

    // S'assurer que le slot est visible
    for (int pos = 0; pos < kMaxSlots; ++pos) {
        if (slotOrder_[pos] == slotIndex && pos >= visibleSlots_.load()) {
            visibleSlots_.store(pos + 1);
            break;
        }
    }

    syncEngineFromParams();
    if (onRackChanged) onRackChanged();
    return true;
}

void TheHolyRackProcessor::unloadSlot(int slotIndex) {
    if (slotIndex < 0 || slotIndex >= kMaxSlots) return;
    std::unique_ptr<juce::AudioPluginInstance> oldInstance;
    {
        const juce::SpinLock::ScopedLockType lock(audioSlotLock_);
        oldInstance = std::move(slots_[slotIndex].instance);
        slots_[slotIndex].hasPlugin = false;
        slots_[slotIndex].description = {};
        slots_[slotIndex].autoSkinId = 11;
        slots_[slotIndex].manualSkinId = 0;
        slots_[slotIndex].cachedLatency = 0;
    }
    if (oldInstance) {
        oldInstance->releaseResources();
        oldInstance.reset();
    }
    syncEngineFromParams();
    if (onRackChanged) onRackChanged();
}

void TheHolyRackProcessor::moveSlotOrder(int fromDisplayPos, int toDisplayPos) {
    const int vis = visibleSlots_.load();
    if (fromDisplayPos < 0 || fromDisplayPos >= vis || toDisplayPos < 0 || toDisplayPos >= vis) return;
    if (fromDisplayPos == toDisplayPos) return;

    const int moved = slotOrder_[fromDisplayPos];
    if (fromDisplayPos < toDisplayPos) {
        for (int i = fromDisplayPos; i < toDisplayPos; ++i) slotOrder_[i] = slotOrder_[i + 1];
    } else {
        for (int i = fromDisplayPos; i > toDisplayPos; --i) slotOrder_[i] = slotOrder_[i - 1];
    }
    slotOrder_[toDisplayPos] = moved;
    syncEngineFromParams();
    if (onRackChanged) onRackChanged();
}

void TheHolyRackProcessor::setSlotManualSkin(int slotIndex, int skinId) {
    if (slotIndex < 0 || slotIndex >= kMaxSlots) return;
    slots_[slotIndex].manualSkinId = juce::jlimit(0, 20, skinId);
    if (onRackChanged) onRackChanged();
}

int TheHolyRackProcessor::getSlotIdAtDisplayPos(int displayPos) const noexcept {
    if (displayPos < 0 || displayPos >= kMaxSlots) return 0;
    return slotOrder_[displayPos];
}

void TheHolyRackProcessor::addVisibleSlot() {
    const int cur = visibleSlots_.load();
    if (cur < kMaxSlots) {
        visibleSlots_.store(cur + 1);
        if (onRackChanged) onRackChanged();
    }
}

bool TheHolyRackProcessor::isSlotOccupied(int slotIndex) const noexcept {
    if (slotIndex < 0 || slotIndex >= kMaxSlots) return false;
    return slots_[slotIndex].hasPlugin;
}

juce::String TheHolyRackProcessor::getSlotPluginName(int slotIndex) const {
    if (slotIndex < 0 || slotIndex >= kMaxSlots) return {};
    return slots_[slotIndex].description.name;
}

juce::String TheHolyRackProcessor::getSlotManufacturer(int slotIndex) const {
    if (slotIndex < 0 || slotIndex >= kMaxSlots) return {};
    return slots_[slotIndex].description.manufacturerName;
}

int TheHolyRackProcessor::getSlotEffectiveSkinId(int slotIndex) const noexcept {
    if (slotIndex < 0 || slotIndex >= kMaxSlots) return 11;
    const auto& s = slots_[slotIndex];
    return (s.manualSkinId >= 1 && s.manualSkinId <= 20) ? s.manualSkinId : s.autoSkinId;
}

int TheHolyRackProcessor::getSlotManualSkinId(int slotIndex) const noexcept {
    if (slotIndex < 0 || slotIndex >= kMaxSlots) return 0;
    return slots_[slotIndex].manualSkinId;
}

juce::AudioPluginInstance* TheHolyRackProcessor::getSlotPluginInstance(int slotIndex) const noexcept {
    if (slotIndex < 0 || slotIndex >= kMaxSlots) return nullptr;
    return slots_[slotIndex].instance.get();
}

void TheHolyRackProcessor::getStateInformation(juce::MemoryBlock& destData) {
    auto state = apvts_.copyState();

    // Sauvegarder métadonnées du rack (ordre, visibleSlots, plugins chargés + leurs états)
    auto rackMeta = state.getOrCreateChildWithName("RACK_META", nullptr);
    rackMeta.removeAllChildren(nullptr);
    rackMeta.setProperty("visibleSlots", visibleSlots_.load(), nullptr);
    rackMeta.setProperty("showAllPlugins", showAllPlugins_.load(), nullptr);

    juce::String orderStr;
    for (int i = 0; i < kMaxSlots; ++i) {
        if (i > 0) orderStr << ",";
        orderStr << slotOrder_[i];
    }
    rackMeta.setProperty("slotOrder", orderStr, nullptr);

    for (int i = 0; i < kMaxSlots; ++i) {
        const auto& s = slots_[i];
        if (!s.hasPlugin && s.manualSkinId == 0) continue;

        juce::ValueTree slotTree("SLOT");
        slotTree.setProperty("index", i, nullptr);
        slotTree.setProperty("hasPlugin", s.hasPlugin, nullptr);
        slotTree.setProperty("manualSkinId", s.manualSkinId, nullptr);

        if (s.hasPlugin) {
            if (auto xml = s.description.createXml()) {
                slotTree.setProperty("descXml", xml->toString(), nullptr);
            }
            if (s.instance) {
                juce::MemoryBlock pluginState;
                s.instance->getStateInformation(pluginState);
                slotTree.setProperty("pluginStateB64", pluginState.toBase64Encoding(), nullptr);
            }
        }
        rackMeta.addChild(slotTree, -1, nullptr);
    }

    if (auto xml = state.createXml()) {
        copyXmlToBinary(*xml, destData);
    }
}

void TheHolyRackProcessor::setStateInformation(const void* data, int sizeInBytes) {
    auto xml = getXmlFromBinary(data, sizeInBytes);
    if (!xml || !xml->hasTagName(apvts_.state.getType())) return;

    auto tree = juce::ValueTree::fromXml(*xml);
    apvts_.replaceState(tree);

    // Resynchronisation obligatoire des paramètres booléens/choix pour pluginval niveau 7
    const juce::StringArray resyncIds{ "lowcut_on", "lowcut_slope", "limiter_on" };
    for (const auto& pid : resyncIds) {
        if (auto* p = apvts_.getParameter(pid)) {
            p->setValueNotifyingHost(p->getValue());
        }
    }
    for (int i = 0; i < kMaxSlots; ++i) {
        if (auto* p = apvts_.getParameter(slotParamId(i, "bypass"))) {
            p->setValueNotifyingHost(p->getValue());
        }
    }

    // Restaurer les métadonnées et instances de plugins
    const auto rackMeta = tree.getChildWithName("RACK_META");
    if (rackMeta.isValid()) {
        visibleSlots_.store(juce::jlimit(1, kMaxSlots, static_cast<int>(rackMeta.getProperty("visibleSlots", 8))));
        showAllPlugins_.store(static_cast<bool>(rackMeta.getProperty("showAllPlugins", false)));

        const auto orderTokens = juce::StringArray::fromTokens(rackMeta.getProperty("slotOrder", "").toString(), ",", "");
        if (orderTokens.size() == kMaxSlots) {
            for (int i = 0; i < kMaxSlots; ++i) {
                slotOrder_[i] = juce::jlimit(0, kMaxSlots - 1, orderTokens[i].getIntValue());
            }
        }

        // Décharger les slots actuels puis recharger
        for (int i = 0; i < kMaxSlots; ++i) {
            unloadSlot(i);
        }

        for (int c = 0; c < rackMeta.getNumChildren(); ++c) {
            const auto slotTree = rackMeta.getChild(c);
            if (!slotTree.hasType("SLOT")) continue;
            const int idx = static_cast<int>(slotTree.getProperty("index", -1));
            if (idx < 0 || idx >= kMaxSlots) continue;

            const bool hasPlug = static_cast<bool>(slotTree.getProperty("hasPlugin", false));
            const int manualSkin = static_cast<int>(slotTree.getProperty("manualSkinId", 0));

            if (hasPlug) {
                const auto descStr = slotTree.getProperty("descXml", "").toString();
                if (auto descXml = juce::XmlDocument::parse(descStr)) {
                    juce::PluginDescription desc;
                    if (desc.loadFromXml(*descXml)) {
                        if (loadPluginIntoSlot(idx, desc)) {
                            const auto b64 = slotTree.getProperty("pluginStateB64", "").toString();
                            if (b64.isNotEmpty() && slots_[idx].instance) {
                                juce::MemoryBlock mb;
                                if (mb.fromBase64Encoding(b64)) {
                                    slots_[idx].instance->setStateInformation(mb.getData(), static_cast<int>(mb.getSize()));
                                }
                            }
                        }
                    }
                }
            }
            slots_[idx].manualSkinId = manualSkin;
        }
    }

    syncEngineFromParams();
    if (onRackChanged) onRackChanged();
}

juce::AudioProcessorEditor* TheHolyRackProcessor::createEditor() {
    return new TheHolyRackEditor(*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() {
    return new TheHolyRackProcessor();
}
