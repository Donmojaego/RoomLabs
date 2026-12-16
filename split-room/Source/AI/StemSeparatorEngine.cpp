#include "StemSeparatorEngine.h"
#include <juce_audio_basics/juce_audio_basics.h>
#include <stdexcept>
#ifdef SPLIT_ROOM_ONNX
#define ORT_API_MANUAL_INIT
#include <onnxruntime_cxx_api.h>
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif
#endif

namespace split {
#ifdef SPLIT_ROOM_ONNX
namespace {
void initialiseOrt() {
    static const bool ready = []{
#ifdef _WIN32
        static int moduleAnchor;
        HMODULE module = nullptr;
        if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                               reinterpret_cast<LPCWSTR>(&moduleAnchor), &module))
            return false;
        std::wstring path(32768, L'\0');
        const auto length = GetModuleFileNameW(module, path.data(), DWORD(path.size()));
        if (!length || length == path.size()) return false;
        path.resize(length);
        path.resize(path.find_last_of(L"\\/") + 1);
        path += L"onnxruntime.dll";
        const HMODULE runtime = LoadLibraryExW(path.c_str(), nullptr, LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR | LOAD_LIBRARY_SEARCH_DEFAULT_DIRS);
        if (!runtime) return false;
        const auto getApi = reinterpret_cast<decltype(&OrtGetApiBase)>(GetProcAddress(runtime, "OrtGetApiBase"));
        if (!getApi) return false;
        const auto* api = getApi()->GetApi(ORT_API_VERSION);
        if (!api) return false;
        Ort::InitApi(api);
#else
        Ort::InitApi();
#endif
        return true;
    }();
    if (!ready) throw std::runtime_error("ONNX Runtime could not be loaded next to the plugin.");
}
}
#endif
StemSeparatorEngine::StemSeparatorEngine() : Thread("Split Room separation") { startThread(); }
StemSeparatorEngine::~StemSeparatorEngine() { signalThreadShouldExit(); notify(); waitForThreadToExit(-1); }
bool StemSeparatorEngine::request(juce::File audio, juce::File model) {
    if (busy.exchange(true)) return false;
    { const juce::ScopedLock lock(requestMutex); inputFile = audio; modelFile = model; message = "Decoding audio..."; }
    progress.store(0); notify(); return true;
}
juce::String StemSeparatorEngine::status() { const juce::ScopedLock lock(requestMutex); return message; }
decltype(Bank::waveform) StemSeparatorEngine::previews() { const juce::ScopedLock lock(requestMutex); return display; }
const Bank* StemSeparatorEngine::acquireOnAudioThread() {
    for (int i = 0; i < int(slots.size()); ++i) {
        int expected = ready;
        if (slots[i].state.compare_exchange_strong(expected, playing)) {
            const int retired = audioSlot;
            audioSlot = i;
            if (retired >= 0) slots[retired].state.store(free, std::memory_order_release);
            break;
        }
    }
    return audioSlot < 0 ? nullptr : &slots[audioSlot].bank;
}
void StemSeparatorEngine::run() {
    using namespace juce;
    AudioFormatManager formats; formats.registerBasicFormats();
    while (!threadShouldExit()) {
        File file, model;
        { const ScopedLock lock(requestMutex); file = inputFile; model = modelFile; inputFile = File{}; }
        if (file == File{}) { wait(1000); continue; }
        Slot* slot = nullptr;
        try {
            for (auto& s : slots) {
                int expected = free;
                if (s.state.compare_exchange_strong(expected, writing)) { slot = &s; break; }
            }
            if (!slot) throw std::runtime_error("Play the instrument before loading another bank.");
            std::unique_ptr<AudioFormatReader> reader(formats.createReaderFor(file));
            if (!reader || reader->lengthInSamples < 2 || reader->sampleRate < 8000 || reader->sampleRate > 192000
                || reader->lengthInSamples > reader->sampleRate * 180.0)
                throw std::runtime_error("Unsupported audio or longer than 3 minutes.");
            AudioBuffer<float> original(2, int(reader->lengthInSamples) + 32);
            original.clear();
            if (!reader->read(&original, 0, int(reader->lengthInSamples), 0, true, true))
                throw std::runtime_error("Could not decode audio.");
            if (reader->numChannels == 1) original.copyFrom(1, 0, original, 0, 0, original.getNumSamples());
            const int length = int(reader->lengthInSamples * sourceRate / reader->sampleRate);
            AudioBuffer<float> mix(2, length);
            for (int ch = 0; ch < 2; ++ch) {
                LagrangeInterpolator interpolator;
                interpolator.process(reader->sampleRate / sourceRate, original.getReadPointer(ch), mix.getWritePointer(ch), length);
                for (int i = 0; i < length; ++i)
                    if (!std::isfinite(mix.getSample(ch, i))) mix.setSample(ch, i, 0);
            }
            auto& bank = slot->bank;
            for (auto& stem : bank.stems) { stem.setSize(2, length); stem.clear(); }
            bool inferred = false;
#ifdef SPLIT_ROOM_ONNX
            if (model.existsAsFile()) {
                { const ScopedLock lock(requestMutex); message = "Separating via ONNX Runtime (CPU)..."; }
                initialiseOrt();
                Ort::Env env(ORT_LOGGING_LEVEL_WARNING, "SplitRoom");
                Ort::SessionOptions options; options.SetIntraOpNumThreads(2);
                const auto fullPath = model.getFullPathName();
#ifdef _WIN32
                const auto modelPath = fullPath.toWideCharPointer();
#else
                const auto modelPath = fullPath.toRawUTF8();
#endif
                Ort::Session session(env, modelPath, options);
                Ort::AllocatorWithDefaultOptions allocator;
                auto inputName = session.GetInputNameAllocated(0, allocator);
                auto outputName = session.GetOutputNameAllocated(0, allocator);
                if (session.GetInputCount() != 1 || session.GetOutputCount() != 1)
                    throw std::runtime_error("The graph must have one audio input and one stems output.");
                const auto inputInfo = session.GetInputTypeInfo(0);
                const auto outputInfo = session.GetOutputTypeInfo(0);
                const auto inputType = inputInfo.GetTensorTypeAndShapeInfo();
                const auto outputType = outputInfo.GetTensorTypeAndShapeInfo();
                const auto shape = inputType.GetShape();
                const auto output = outputType.GetShape();
                if (shape.size() != 3 || shape[0] != 1 || shape[1] != 2 || shape[2] < 1024 || shape[2] > 441000)
                    throw std::runtime_error("Expected a fixed float32 graph [1,2,N].");
                const int size = int(shape[2]), hop = size / 2;
                if (inputType.GetElementType() != ONNX_TENSOR_ELEMENT_DATA_TYPE_FLOAT
                    || outputType.GetElementType() != ONNX_TENSOR_ELEMENT_DATA_TYPE_FLOAT
                    || output.size() != 4 || output[0] != 1 || (output[1] != 4 && output[1] != 5 && output[1] != 6)
                    || output[2] != 2 || output[3] != size)
                    throw std::runtime_error("Expected float32 output [1,4/5/6,2,N] in the documented stem order.");
                std::vector<float> input(2 * size), normalization(length, 0.f), window(size);
                std::vector<float> data(size_t(output[1]) * 2 * size);
                for (int i = 0; i < size; ++i) window[i] = std::sin(MathConstants<float>::pi * (i + .5f) / size);
                auto memory = Ort::MemoryInfo::CreateCpu(OrtArenaAllocator, OrtMemTypeDefault);
                auto tensor = Ort::Value::CreateTensor<float>(memory, input.data(), input.size(), shape.data(), shape.size());
                auto result = Ort::Value::CreateTensor<float>(memory, data.data(), data.size(), output.data(), output.size());
                const char* names[]{inputName.get()}, *outputs[]{outputName.get()};
                for (int offset = -hop; offset < length && !threadShouldExit(); offset += hop) {
                    for (int ch = 0; ch < 2; ++ch) for (int i = 0; i < size; ++i) {
                        const int pos = offset + i;
                        input[ch * size + i] = pos >= 0 && pos < length ? mix.getSample(ch, pos) : 0.f;
                    }
                    session.Run(Ort::RunOptions{nullptr}, names, &tensor, 1, outputs, &result, 1);
                    for (int i = 0; i < size; ++i) {
                        const int pos = offset + i;
                        if (pos < 0 || pos >= length) continue;
                        const float weight = window[i]; normalization[pos] += weight;
                        for (int ch = 0; ch < 2; ++ch) for (int s = 0; s < output[1]; ++s) {
                            constexpr int map4[]{0, 1, 2, 4};
                            constexpr int map6[]{0, 1, 2, 4, 2, 2};
                            const int dst = output[1] == 5 ? s : output[1] == 4 ? map4[s] : map6[s];
                            const float value = data[(s * 2 + ch) * size + i];
                            if (std::isfinite(value)) bank.stems[dst].addSample(ch, pos, value * weight);
                        }
                    }
                    progress.store(.99f * float(std::min(length, offset + hop)) / length);
                }
                for (auto& stem : bank.stems) for (int ch = 0; ch < 2; ++ch)
                    for (int i = 0; i < length; ++i) stem.getWritePointer(ch)[i] /= jmax(1e-6f, normalization[i]);
                inferred = true;
            }
#else
            if (model.existsAsFile()) throw std::runtime_error("Build with the ONNX Runtime SDK to load a model.");
#endif
            if (!inferred) {
                // Approximate frequency/side bands for testing the sampler. This is intentionally not source separation.
                for (int ch = 0; ch < 2; ++ch) {
                    float low = 0, mid = 0, high = 0;
                    for (int i = 0; i < length && !threadShouldExit(); ++i) {
                        const float x = mix.getSample(ch, i), other = mix.getSample(1 - ch, i);
                        low += .015f * (x - low); mid += .1f * (x - mid); high += .55f * (x - high);
                        const float parts[]{(x-high)*.45f,low,(x-other)*.5f,(high-mid)*.75f,(x+other)*.35f-low*.55f};
                        for (int s = 0; s < stemCount; ++s) bank.stems[s].setSample(ch,i,parts[s]);
                    }
                }
            }
            if (threadShouldExit()) { slot->state.store(free); break; }
            for (int s = 0; s < stemCount; ++s) for (int i = 0; i < previewSize; ++i) {
                const int start = i * length / previewSize, end = (i + 1) * length / previewSize;
                bank.waveform[s][i] = end > start ? bank.stems[s].getMagnitude(start, end - start) : 0;
            }
            { const ScopedLock lock(requestMutex); display = bank.waveform;
              message = inferred ? "ONNX ready" : "Demo bands ready (no AI model)."; }
            slot->state.store(ready, std::memory_order_release); progress.store(1);
        } catch (const std::exception& e) {
            if (slot) slot->state.store(free);
            { const ScopedLock lock(requestMutex); message = e.what(); }
        }
        busy.store(false);
    }
}
}
