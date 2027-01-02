#include "PluginProcessor.h"
#include "PluginEditor.h"

using PID = juce::ParameterID; using NR = juce::NormalisableRange<float>;
static const char* kTrackNames[5] = { "Drums", "Top", "Bass", "Perc", "Instru" };

static juce::AudioProcessorValueTreeState::ParameterLayout makeLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout l;
    auto db = juce::AudioParameterFloatAttributes().withLabel ("dB");
    for (int t = 0; t < 5; ++t)
    {
        const juce::String n (t), nm = kTrackNames[t];
        NR vr (-60.f, 6.f, 0.1f); vr.setSkewForCentre (-12.f);
        l.add (std::make_unique<juce::AudioParameterFloat> (PID { "v" + n, 1 }, nm + " Volume", vr, 0.f, db));
        l.add (std::make_unique<juce::AudioParameterFloat> (PID { "p" + n, 1 }, nm + " Pan", NR (-1.f, 1.f, 0.01f), 0.f));
        l.add (std::make_unique<juce::AudioParameterBool> (PID { "m" + n, 1 }, nm + " Mute", false));
        l.add (std::make_unique<juce::AudioParameterBool> (PID { "s" + n, 1 }, nm + " Solo", false));
        l.add (std::make_unique<juce::AudioParameterBool> (PID { "f" + n, 1 }, nm + " FX", t == 4));
        l.add (std::make_unique<juce::AudioParameterInt> (PID { "k" + n, 1 }, nm + " Transpose", -12, 12, 0));
    }
    l.add (std::make_unique<juce::AudioParameterFloat> (PID { "master", 1 }, "Master", NR (-24.f, 12.f, 0.1f), 0.f, db));
    l.add (std::make_unique<juce::AudioParameterChoice> (PID { "key", 1 }, "Key",
        juce::StringArray { "Original", "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" }, 0));
    l.add (std::make_unique<juce::AudioParameterBool> (PID { "original", 1 }, "A/B Original", false));
    l.add (std::make_unique<juce::AudioParameterBool> (PID { "stOn", 1 }, "Stutter", false));
    l.add (std::make_unique<juce::AudioParameterChoice> (PID { "stDiv", 1 }, "Stutter Rate", juce::StringArray { "1/4", "1/8", "1/16", "1/32" }, 2));
    l.add (std::make_unique<juce::AudioParameterBool> (PID { "rvOn", 1 }, "Reverse", false));
    l.add (std::make_unique<juce::AudioParameterChoice> (PID { "rvMode", 1 }, "Reverse Mode", juce::StringArray { "Boucle", "1 temps", "1/2 mesure" }, 0));
    l.add (std::make_unique<juce::AudioParameterBool> (PID { "chOn", 1 }, "Chorus", false));
    NR cr (0.05f, 5.f, 0.01f); cr.setSkewForCentre (0.8f);
    l.add (std::make_unique<juce::AudioParameterFloat> (PID { "chRate", 1 }, "Chorus Rate", cr, 0.8f, juce::AudioParameterFloatAttributes().withLabel ("Hz")));
    l.add (std::make_unique<juce::AudioParameterFloat> (PID { "chDepth", 1 }, "Chorus Depth", NR (0.f, 1.f, 0.01f), 0.5f));
    l.add (std::make_unique<juce::AudioParameterFloat> (PID { "chMix", 1 }, "Chorus Mix", NR (0.f, 1.f, 0.01f), 0.35f));
    l.add (std::make_unique<juce::AudioParameterBool> (PID { "mdOn", 1 }, "Melody Design", false));
    l.add (std::make_unique<juce::AudioParameterFloat> (PID { "mdAmt", 1 }, "Melody Amount", NR (0.f, 1.f, 0.01f), 0.4f));
    l.add (std::make_unique<juce::AudioParameterInt> (PID { "mdSeed", 1 }, "Melody Variation", 1, 999, 1));
    l.add (std::make_unique<juce::AudioParameterFloat> (PID { "bpm", 1 }, "Tempo (sans hôte)", NR (60.f, 180.f, 0.1f), 120.f, juce::AudioParameterFloatAttributes().withLabel ("BPM")));
    return l;
}

LoopyProcessor::LoopyProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      Thread ("LOOPY stretch"),
      state (*this, nullptr, "LOOPY", makeLayout())
{
    constexpr const char* prefixes[] = { "v", "p", "m", "s", "f" };
    for (size_t t = 0; t < trackParams.size(); ++t)
        for (size_t i = 0; i < trackParams[t].size(); ++i)
            trackParams[t][i] = state.getRawParameterValue (prefixes[i] + juce::String (int (t)));
    constexpr std::array<const char*, blockParamCount> ids {
        "bpm", "master", "original", "stOn", "stDiv", "rvOn", "rvMode",
        "chOn", "chRate", "chDepth", "chMix", "mdOn", "mdAmt", "mdSeed"
    };
    for (size_t i = 0; i < ids.size(); ++i)
        blockParams[i] = state.getRawParameterValue (ids[i]);
    for (int t = 0; t < 5; ++t) transpose[(size_t) t] = state.getRawParameterValue ("k" + juce::String (t));
    keyParam = state.getRawParameterValue ("key");
    for (auto& b : loading) b = false;
    library.scan();
    license.start();
    startThread (juce::Thread::Priority::normal);
    startTimerHz (10);
    // première ouverture : la première famille de la bibliothèque est chargée
    auto lib = library.toVar();
    if (auto* fa = lib["families"].getArray()) if (! fa->isEmpty()) loadFamily ((*fa)[0]["id"].toString());
}

LoopyProcessor::~LoopyProcessor()
{
    stopTimer(); signalThreadShouldExit(); wake.signal(); stopThread (4000);
    for (int t = 0; t < 5; ++t) engine.setTrack (t, nullptr);
    engine.setPreview (nullptr);
}

void LoopyProcessor::prepareToPlay (double sr, int bs)
{
    const bool rateChanged = std::abs (sr - rate.load()) > 1;
    rate = sr; engine.prepare (sr, juce::jmax (64, bs));
    for (int s = 0; s < 6; ++s) if (rateChanged || done[(size_t) s].rate != sr) request (s);
}

double LoopyProcessor::semisFor (int slot, const juce::String& id) const
{
    LoopInfo li; if (! library.find (id, li)) return 0;
    double s = slot < 5 ? (double) transpose[(size_t) slot]->load() : 0.0;
    const int key = (int) keyParam->load();
    const bool tonal = li.role == "bass" || li.role == "instru";
    if (key > 0 && tonal && li.familyRoot >= 0) s += ((key - 1 - li.familyRoot) % 12 + 18) % 12 - 6;   // vers la tonalité choisie, au plus proche
    return s;
}

void LoopyProcessor::request (int slot)
{
    const juce::ScopedLock l (lock);
    const auto id = assigned[(size_t) slot];
    if (id.isEmpty()) return;
    Job j { slot, id, hostBpm.load(), semisFor (slot, id), rate.load() };
    queue.erase (std::remove_if (queue.begin(), queue.end(), [&] (const Job& q) { return q.slot == slot; }), queue.end());
    if (slot == 5) queue.push_front (j); else queue.push_back (j);
    loading[(size_t) slot] = true; wake.signal();
}

void LoopyProcessor::run()
{
    while (! threadShouldExit())
    {
        Job j; bool have = false;
        { const juce::ScopedLock l (lock); if (! queue.empty()) { j = queue.front(); queue.pop_front(); have = true; } }
        if (! have) { wake.wait (200); continue; }
        LoopInfo li; loopy::Audio src; double srcRate = 44100;
        std::unique_ptr<loopy::Rendered> r;
        if (library.find (j.id, li) && library.decode (li, src, srcRate))
        {
            r = std::make_unique<loopy::Rendered>();
            r->a = loopy::stretchLoop (src, srcRate, li.bpm, li.bars, j.bpm, j.semis, j.rate); r->bars = li.bars;
        }
        publish (j.slot, std::move (r), j);
    }
}

void LoopyProcessor::publish (int slot, std::unique_ptr<loopy::Rendered> r, const Job& j)
{
    const juce::ScopedLock l (lock);
    // une demande plus récente pour ce même emplacement : on jette ce résultat
    const bool stale = assigned[(size_t) slot] != j.id || std::any_of (queue.begin(), queue.end(), [&] (const Job& q) { return q.slot == slot; });
    if (stale) { if (r) retired.push_back ({ juce::Time::getMillisecondCounter(), std::move (r) }); return; }
    if (slot == 5) engine.setPreview (r.get()); else engine.setTrack (slot, r.get());
    if (live[(size_t) slot]) retired.push_back ({ juce::Time::getMillisecondCounter(), std::move (live[(size_t) slot]) });
    live[(size_t) slot] = std::move (r); done[(size_t) slot] = j; loading[(size_t) slot] = false;
}

void LoopyProcessor::timerCallback()
{
    // tempo de l'hôte changé (stable depuis 250 ms) ou transposition / tonalité changées : nouveau calage
    const double b = hostBpm.load(); const auto now = juce::Time::getMillisecondCounter();
    if (std::abs (b - lastBpmSeen) > 0.005) { lastBpmSeen = b; bpmChangedAt = now; }
    for (int s = 0; s < 6; ++s)
    {
        juce::String id; Job d;
        { const juce::ScopedLock l (lock); id = assigned[(size_t) s]; d = done[(size_t) s]; }
        if (id.isEmpty() || loading[(size_t) s]) continue;
        const bool bpmDiff = std::abs (d.bpm - b) > 0.005 && now - bpmChangedAt > 250;
        if (bpmDiff || std::abs (d.semis - semisFor (s, id)) > 1e-6 || d.id != id || std::abs (d.rate - rate.load()) > 1) request (s);
    }
    const juce::ScopedLock l (lock);
    retired.erase (std::remove_if (retired.begin(), retired.end(), [&] (auto& p) { return now - p.first > 3000; }), retired.end());
}

void LoopyProcessor::loadFamily (const juce::String& fid)
{
    auto ids = library.familyLoops (fid);
    for (int t = 0; t < 5; ++t)
    {
        juce::String id;
        for (auto& x : ids) { LoopInfo li; if (library.find (x, li) && li.role == roleName (t)) { id = x; break; } }
        { const juce::ScopedLock l (lock); assigned[(size_t) t] = id; }
        if (id.isEmpty()) { engine.setTrack (t, nullptr); const juce::ScopedLock l (lock); if (live[(size_t) t]) retired.push_back ({ juce::Time::getMillisecondCounter(), std::move (live[(size_t) t]) }); done[(size_t) t] = {}; }
        else request (t);
    }
}

void LoopyProcessor::loadLoop (int t, const juce::String& id)
{
    if (t < 0 || t > 4) return;
    { const juce::ScopedLock l (lock); assigned[(size_t) t] = id; }
    if (id.isEmpty()) { engine.setTrack (t, nullptr); const juce::ScopedLock l (lock); if (live[(size_t) t]) retired.push_back ({ juce::Time::getMillisecondCounter(), std::move (live[(size_t) t]) }); done[(size_t) t] = {}; }
    else request (t);
}

void LoopyProcessor::stepLoop (int t, int dir)
{
    auto lib = library.toVar(); juce::StringArray same;
    if (auto* la = lib["loops"].getArray()) for (auto& l : *la) if (l["role"].toString() == roleName (t)) same.add (l["id"].toString());
    if (same.isEmpty()) return;
    const int i = same.indexOf (trackLoop (t));
    loadLoop (t, same[((i < 0 ? 0 : i + dir) % same.size() + same.size()) % same.size()]);
}

void LoopyProcessor::setPreview (const juce::String& id)
{
    { const juce::ScopedLock l (lock); previewId = id; } previewOn = id.isNotEmpty();
    if (id.isEmpty()) { engine.setPreview (nullptr); const juce::ScopedLock l (lock); if (live[5]) retired.push_back ({ juce::Time::getMillisecondCounter(), std::move (live[5]) }); done[5] = {}; loading[5] = false; }
    else request (5);
}

void LoopyProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals nd;
    const auto f = [this] (BlockParam param) { return blockParams[param]->load(); };
    double bpm = f (bpmParam), ppq = 0; bool playing = false;
    if (auto* ph = getPlayHead()) if (auto pos = ph->getPosition())
    {
        if (auto v = pos->getBpm()) bpm = *v;
        if (auto v = pos->getPpqPosition()) ppq = *v;
        playing = pos->getIsPlaying();
    }
    hostBpm = bpm; hostPlaying = playing;
    loopy::Params p;
    for (size_t t = 0; t < trackParams.size(); ++t)
    {
        const auto& inputs = trackParams[t];
        auto& tp = p.t[t];
        tp.volDb = inputs[0]->load(); tp.pan = inputs[1]->load(); tp.mute = inputs[2]->load() > .5f;
        tp.solo = inputs[3]->load() > .5f; tp.fx = inputs[4]->load() > .5f;
    }
    p.masterDb = f (masterParam); p.original = f (originalParam) > .5f;
    p.stutterOn = f (stOn) > .5f; p.stutterDiv = (int) f (stDiv); p.reverseOn = f (rvOn) > .5f; p.reverseMode = (int) f (rvMode);
    p.chorusOn = f (chOn) > .5f; p.chorusRate = f (chRate); p.chorusDepth = f (chDepth); p.chorusMix = f (chMix);
    p.melodyOn = f (mdOn) > .5f; p.melodyAmount = f (mdAmt); p.melodySeed = (uint32_t) f (mdSeed);
    engine.setParams (p);
    const bool own = internalPlay.load() || previewOn.load();     // lecture de LOOPY (écoute manuelle)
    const int n = buffer.getNumSamples();
    float* L = buffer.getWritePointer (0); float* R = buffer.getWritePointer (buffer.getNumChannels() > 1 ? 1 : 0);
    // notes du piano roll : Do Ré Mi Fa Sol -> Drums, Top, Bass, Perc, Instru, à l'échantillon près
    int o = 0;
    auto run = [&] (int upto)
    {
        while (o < upto)
        {
            const int k = juce::jmin (upto - o, 2048);
            engine.setTransport (bpm, ppq + o * bpm / 60.0 / getSampleRate(), playing, own);
            engine.process (L + o, R + o, k); o += k;
        }
    };
    for (const auto m : midi)
    {
        if (m.numBytes > 3) continue;
        const auto msg = m.getMessage(); const int at = juce::jlimit (0, n, m.samplePosition);
        run (at);
        if (msg.isNoteOn()) engine.noteOn (msg.getNoteNumber());
        else if (msg.isNoteOff()) engine.noteOff (msg.getNoteNumber());
        else if (msg.isAllNotesOff() || msg.isAllSoundOff()) engine.allNotesOff();
    }
    midi.clear();
    run (n);
    if (wasHostPlaying && ! playing) engine.allNotesOff();          // arrêt de l'hôte : plus aucun stem tenu
    wasHostPlaying = playing;
    for (int c = 2; c < buffer.getNumChannels(); ++c) buffer.clear (c, 0, n);
    if (! license.allowed()) { if (wasLicensed) buffer.applyGainRamp (0, n, 1.f, 0.f); else buffer.clear(); wasLicensed = false; }
    else wasLicensed = true;
}

void LoopyProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    auto s = state.copyState();
    juce::ValueTree tr ("TRACKS");
    { const juce::ScopedLock l (lock); for (int t = 0; t < 5; ++t) tr.setProperty ("t" + juce::String (t), assigned[(size_t) t], nullptr); }
    s.removeChild (s.getChildWithName ("TRACKS"), nullptr); s.appendChild (tr, nullptr);
    s.setProperty ("ui", juce::JSON::toString (projectUi, true), nullptr);
    if (auto xml = s.createXml()) copyXmlToBinary (*xml, dest);
}

void LoopyProcessor::setStateInformation (const void* data, int size)
{
    auto xml = getXmlFromBinary (data, size); if (! xml) return;
    auto s = juce::ValueTree::fromXml (*xml); if (! s.isValid()) return;
    projectUi = juce::JSON::parse (s.getProperty ("ui").toString());
    auto tr = s.getChildWithName ("TRACKS");
    state.replaceState (s);
    if (tr.isValid()) for (int t = 0; t < 5; ++t) loadLoop (t, tr.getProperty ("t" + juce::String (t)).toString());
}

juce::AudioProcessorEditor* LoopyProcessor::createEditor() { return new LoopyEditor (*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new LoopyProcessor(); }
