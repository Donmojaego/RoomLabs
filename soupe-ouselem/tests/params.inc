// conversion d'une ligne de factory_presets.inc en soup::Params (partagé par les outils de test)
static soup::Params toParams (const float* v)
{
    soup::Params q;
    q.inst = (soup::Inst) (int) v[0]; q.fx = (soup::Fx) (int) v[1]; q.division = (int) v[2]; q.reverseOn = v[3] > 0.5f; q.stutterOn = v[4] > 0.5f;
    q.mix = v[5]; q.feedback = v[6]; q.stretch = v[7]; q.tone = v[8]; q.damp = v[9]; q.space = v[10]; q.levelDb = v[11];
    q.attackMs = v[12]; q.decayMs = v[13]; q.sustain = v[14]; q.releaseMs = v[15]; q.brightness = v[16]; q.tune = v[17];
    q.arpOn = v[18] > 0.5f; q.arpMode = (int) v[19]; q.arpOct = (int) v[20];
    return q;
}

// sons de Ghislain : décodage Ogg (stb_vorbis) pour les tests et l'étalonnage — le plugin, lui, utilise JUCE
#ifdef SOUP_SAMPLE_DIR
 #include "third_party/stb_vorbis.c"
 #undef L
 #undef C
 #undef R
 #include "../source/SampleList.h"
 #include <map>
 #include <memory>
 #include <string>
static const soup::SampleData* testSample (int id)
{
    static std::map<int, std::unique_ptr<soup::SampleData>> cache;
    auto& slot = cache[id];
    if (! slot)
    {
        slot = std::make_unique<soup::SampleData>();
        int ch = 0, rate = 0; short* out = nullptr;
        const std::string path = std::string (SOUP_SAMPLE_DIR) + soup::kSampleFiles[id];
        const int n = stb_vorbis_decode_filename (path.c_str(), &ch, &rate, &out);
        if (n > 0 && out) { slot->data.resize ((size_t) n); for (int i = 0; i < n; ++i) { float s = 0; for (int c = 0; c < ch; ++c) s += out[i * ch + c]; slot->data[(size_t) i] = s / (32768.f * (float) ch); } free (out); }
        slot->sampleRate = rate > 0 ? rate : 44100; slot->rootNote = soup::kSampleRoots[id]; slot->rootHz = 440.0 * std::pow (2.0, (slot->rootNote - 69) / 12.0);
    }
    return slot.get();
}
static void attachSample (soup::SoupEngine& e, const float* v) { if ((int) v[0] == (int) soup::Inst::Sample) e.setSample (testSample ((int) v[21])); }
#else
static void attachSample (soup::SoupEngine&, const float*) {}
#endif
