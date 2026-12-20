#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "engine/Presets.h"

using APF = juce::AudioParameterFloat; using APB = juce::AudioParameterBool; using APC = juce::AudioParameterChoice; using PID = juce::ParameterID; using NR = juce::NormalisableRange<float>;
static NR skew (float a, float b, float c, float step = 0.f) { NR r (a, b, step); r.setSkewForCentre (c); return r; }

// identifiants figés (ne jamais renommer après publication) — 14 par couche, puis les réglages globaux
static const char* kLayerKeys[14] = { "on", "engine", "wave", "shape", "tune", "detune", "cutoff", "res", "attack", "decay", "sustain", "release", "level", "pan" };
static const char* kGlobalKeys[] = { "bun", "meat", "stutter", "sidechain", "filterType", "tone", "res", "envAmt", "bite", "juice", "lfoRate", "lfoSync", "lfoDiv", "lfoDest",
                                     "mix", "mayo", "ketchup", "chorus", "reverb", "reverbSize", "tomato", "delay", "delayDiv", "delayFb", "salad", "width",
                                     "friedOnion", "vinyl", "rawOnion", "hiss", "glide", "velocity", "bendRange", "level" };
enum G { G_BUN = 56, G_MEAT, G_STUT, G_SC, G_FTYPE, G_TONE, G_RES, G_ENV, G_BITE, G_JUICE, G_LFORATE, G_LFOSYNC, G_LFODIV, G_LFODEST,
         G_MIX, G_MAYO, G_KETCHUP, G_CHORUS, G_REVERB, G_RVSIZE, G_TOMATO, G_DELAY, G_DELAYDIV, G_DELAYFB, G_SALAD, G_WIDTH,
         G_FRIED, G_VINYL, G_RAW, G_HISS, G_GLIDE, G_VELO, G_BEND, G_LEVEL, G_COUNT };
static juce::String lid (int l, int k) { return "layer" + juce::String (l + 1) + "." + kLayerKeys[k]; }

const juce::StringArray& BurgerProcessor::paramIds()
{
    static const juce::StringArray ids = []
    {
        juce::StringArray a;
        for (int l = 0; l < 4; ++l) for (int k = 0; k < 14; ++k) a.add (lid (l, k));
        for (auto* g : kGlobalKeys) a.add (g);
        return a;
    }();
    return ids;
}

static juce::AudioProcessorValueTreeState::ParameterLayout layout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout lay;
    const auto db = juce::AudioParameterFloatAttributes().withLabel ("dB"), sec = juce::AudioParameterFloatAttributes().withLabel ("s"),
               hz = juce::AudioParameterFloatAttributes().withLabel ("Hz"), st = juce::AudioParameterFloatAttributes().withLabel ("st");
    const auto pct = juce::AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return juce::String (juce::roundToInt (v * 100)) + " %"; });
    const auto p0 = bt::toParams (bt::kPresets[0]);
    for (int l = 0; l < 4; ++l)
    {
        const auto& q = p0.layer[l]; const juce::String n = "Couche " + juce::String (l + 1) + " ";
        lay.add (std::make_unique<APB> (PID { lid (l, 0), 1 }, n + "active", q.on));
        lay.add (std::make_unique<APC> (PID { lid (l, 1), 1 }, n + "moteur", juce::StringArray { "VA", "Wavetable", "FM" }, q.engine));
        lay.add (std::make_unique<APC> (PID { lid (l, 2), 1 }, n + "forme d'onde", juce::StringArray { "Onde 1", "Onde 2", "Onde 3", "Onde 4", "Onde 5", "Onde 6", "Onde 7", "Onde 8" }, q.wave));
        lay.add (std::make_unique<APF> (PID { lid (l, 3), 1 }, n + "shape", NR (0.f, 1.f, .001f), q.shape, pct));
        lay.add (std::make_unique<APF> (PID { lid (l, 4), 1 }, n + "tune", NR (-24.f, 24.f, .01f), q.tune, st));
        lay.add (std::make_unique<APF> (PID { lid (l, 5), 1 }, n + "detune", NR (0.f, 50.f, .1f), q.detune, juce::AudioParameterFloatAttributes().withLabel ("cents")));
        lay.add (std::make_unique<APF> (PID { lid (l, 6), 1 }, n + "cutoff", skew (20.f, 20000.f, 1000.f), q.cutoff, hz));
        lay.add (std::make_unique<APF> (PID { lid (l, 7), 1 }, n + "resonance", NR (0.f, 1.f, .001f), q.res, pct));
        lay.add (std::make_unique<APF> (PID { lid (l, 8), 1 }, n + "attack", skew (.001f, 10.f, .2f), q.a, sec));
        lay.add (std::make_unique<APF> (PID { lid (l, 9), 1 }, n + "decay", skew (.005f, 10.f, .6f), q.d, sec));
        lay.add (std::make_unique<APF> (PID { lid (l, 10), 1 }, n + "sustain", NR (0.f, 1.f, .001f), q.s, pct));
        lay.add (std::make_unique<APF> (PID { lid (l, 11), 1 }, n + "release", skew (.005f, 10.f, .6f), q.r, sec));
        lay.add (std::make_unique<APF> (PID { lid (l, 12), 1 }, n + "level", NR (0.f, 1.f, .001f), q.level, pct));
        lay.add (std::make_unique<APF> (PID { lid (l, 13), 1 }, n + "pan", NR (-1.f, 1.f, .01f), q.pan));
    }
    lay.add (std::make_unique<APC> (PID { "bun", 1 }, "Pain", juce::StringArray { "Classique (4 couches)", "Brioche (2 couches + sidechain)" }, p0.bun));
    lay.add (std::make_unique<APC> (PID { "meat", 1 }, "Viande", juce::StringArray { "Steak", "Chicken (stutter)", "Veggie (sidechain)" }, p0.meat));
    lay.add (std::make_unique<APC> (PID { "stutter", 1 }, "Stutter", juce::StringArray { "x2", "x4", "x8" }, p0.stutter));
    lay.add (std::make_unique<APF> (PID { "sidechain", 1 }, "Sidechain", NR (0.f, 1.f, .001f), p0.scAmount, pct));
    lay.add (std::make_unique<APC> (PID { "filterType", 1 }, "Filtre", juce::StringArray { "LP12", "LP24", "HP", "BP", "Notch" }, p0.filterType));
    lay.add (std::make_unique<APF> (PID { "tone", 1 }, "Tone (cutoff global)", NR (-4.f, 4.f, .001f), p0.tone, juce::AudioParameterFloatAttributes().withLabel ("oct")));
    lay.add (std::make_unique<APF> (PID { "res", 1 }, "Resonance globale", NR (0.f, 1.f, .001f), p0.res, pct));
    lay.add (std::make_unique<APF> (PID { "envAmt", 1 }, "Enveloppe filtre", NR (-1.f, 1.f, .001f), p0.envAmt));
    lay.add (std::make_unique<APF> (PID { "bite", 1 }, "Bite (drive)", NR (0.f, 1.f, .001f), p0.bite, pct));
    lay.add (std::make_unique<APF> (PID { "juice", 1 }, "Juice (modulation)", NR (0.f, 1.f, .001f), p0.juice, pct));
    lay.add (std::make_unique<APF> (PID { "lfoRate", 1 }, "LFO vitesse", skew (.02f, 20.f, 2.f), p0.lfoRate, hz));
    lay.add (std::make_unique<APB> (PID { "lfoSync", 1 }, "LFO synchro", p0.lfoSync));
    lay.add (std::make_unique<APC> (PID { "lfoDiv", 1 }, "LFO division", juce::StringArray { "1/1", "1/2", "1/4", "1/8", "1/16", "1/4T", "1/8T" }, p0.lfoDiv));
    lay.add (std::make_unique<APC> (PID { "lfoDest", 1 }, "LFO destination", juce::StringArray { "Vibrato", "Filtre", "Volume", "Pan" }, p0.lfoDest));
    lay.add (std::make_unique<APF> (PID { "mix", 1 }, "Mix (couches)", NR (0.f, 1.f, .001f), p0.mix, pct));
    lay.add (std::make_unique<APF> (PID { "mayo", 1 }, "Mayo (master)", NR (-36.f, 12.f, .1f), 0.f, db));
    lay.add (std::make_unique<APF> (PID { "ketchup", 1 }, "Ketchup (effets)", NR (0.f, 1.f, .001f), .5f, pct));
    lay.add (std::make_unique<APF> (PID { "chorus", 1 }, "Fromage (chorus)", NR (0.f, 1.f, .001f), p0.chorus, pct));
    lay.add (std::make_unique<APF> (PID { "reverb", 1 }, "Reverb", NR (0.f, 1.f, .001f), p0.reverb, pct));
    lay.add (std::make_unique<APF> (PID { "reverbSize", 1 }, "Reverb taille", NR (0.f, 1.f, .001f), p0.reverbSize, pct));
    lay.add (std::make_unique<APB> (PID { "tomato", 1 }, "Tomate (delay)", p0.tomato));
    lay.add (std::make_unique<APF> (PID { "delay", 1 }, "Delay", NR (0.f, 1.f, .001f), p0.delay, pct));
    lay.add (std::make_unique<APC> (PID { "delayDiv", 1 }, "Delay division", juce::StringArray { "1/4", "1/8 pointee", "1/8", "1/8T", "1/16" }, p0.delayDiv));
    lay.add (std::make_unique<APF> (PID { "delayFb", 1 }, "Delay feedback", NR (0.f, .9f, .001f), p0.delayFb, pct));
    lay.add (std::make_unique<APB> (PID { "salad", 1 }, "Salade (largeur)", p0.salad));
    lay.add (std::make_unique<APF> (PID { "width", 1 }, "Largeur", NR (0.f, 2.f, .001f), p0.width, pct));
    lay.add (std::make_unique<APB> (PID { "friedOnion", 1 }, "Oignon frit (vinyle)", p0.friedOnion));
    lay.add (std::make_unique<APF> (PID { "vinyl", 1 }, "Grain vinyle", NR (0.f, 1.f, .001f), p0.vinyl, pct));
    lay.add (std::make_unique<APB> (PID { "rawOnion", 1 }, "Oignon cru (souffle)", p0.rawOnion));
    lay.add (std::make_unique<APF> (PID { "hiss", 1 }, "Souffle analogique", NR (0.f, 1.f, .001f), p0.hiss, pct));
    lay.add (std::make_unique<APF> (PID { "glide", 1 }, "Glide", skew (0.f, 1.f, .15f), p0.glide, sec));
    lay.add (std::make_unique<APF> (PID { "velocity", 1 }, "Velocite", NR (0.f, 1.f, .001f), p0.velo, pct));
    lay.add (std::make_unique<APF> (PID { "bendRange", 1 }, "Pitch bend", NR (0.f, 12.f, 1.f), 2.f, st));
    lay.add (std::make_unique<APF> (PID { "level", 1 }, "Niveau du preset", NR (-24.f, 24.f, .01f), p0.level, db));
    return lay;
}

BurgerProcessor::BurgerProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      state (*this, nullptr, "BurgerTronic", layout())
{
    jassert (paramIds().size() == G_COUNT);
    license.start();
    for (auto& id : paramIds()) raw.push_back (state.getRawParameterValue (id));
    auto* o = new juce::DynamicObject(); o->setProperty ("open", false); o->setProperty ("tab", "MAIN"); ui = juce::var (o);
    loadPreset (0);
}

bool BurgerProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    const auto o = l.getMainOutputChannelSet();
    return o == juce::AudioChannelSet::mono() || o == juce::AudioChannelSet::stereo();
}

void BurgerProcessor::prepareToPlay (double sr, int block)
{
    engine.prepare (sr, block);
}

void BurgerProcessor::readParams()
{
    auto v = [this] (int i) { return raw[(size_t) i]->load (std::memory_order_relaxed); };
    bt::Params& q = current;
    for (int l = 0; l < 4; ++l)
    {
        auto& L = q.layer[l]; const int o = l * 14;
        L.on = v (o) > .5f; L.engine = (int) v (o + 1); L.wave = (int) v (o + 2); L.shape = v (o + 3); L.tune = v (o + 4); L.detune = v (o + 5);
        L.cutoff = v (o + 6); L.res = v (o + 7); L.a = v (o + 8); L.d = v (o + 9); L.s = v (o + 10); L.r = v (o + 11); L.level = v (o + 12); L.pan = v (o + 13);
    }
    q.bun = (int) v (G_BUN); q.meat = (int) v (G_MEAT); q.stutter = (int) v (G_STUT); q.scAmount = v (G_SC); q.filterType = (int) v (G_FTYPE);
    q.tone = v (G_TONE); q.res = v (G_RES); q.envAmt = v (G_ENV); q.bite = v (G_BITE); q.juice = v (G_JUICE); q.lfoRate = v (G_LFORATE); q.lfoSync = v (G_LFOSYNC) > .5f;
    q.lfoDiv = (int) v (G_LFODIV); q.lfoDest = (int) v (G_LFODEST); q.mix = v (G_MIX); q.mayo = v (G_MAYO); q.ketchup = v (G_KETCHUP); q.chorus = v (G_CHORUS);
    q.reverb = v (G_REVERB); q.reverbSize = v (G_RVSIZE); q.tomato = v (G_TOMATO) > .5f; q.delay = v (G_DELAY); q.delayDiv = (int) v (G_DELAYDIV); q.delayFb = v (G_DELAYFB);
    q.salad = v (G_SALAD) > .5f; q.width = v (G_WIDTH); q.friedOnion = v (G_FRIED) > .5f; q.vinyl = v (G_VINYL); q.rawOnion = v (G_RAW) > .5f; q.hiss = v (G_HISS);
    q.glide = v (G_GLIDE); q.velo = v (G_VELO); q.bendRange = v (G_BEND); q.level = v (G_LEVEL);
    if (auto* ph = getPlayHead()) if (auto pos = ph->getPosition())
        if (auto bpm = pos->getBpm()) q.bpm = juce::jlimit (20.0, 400.0, *bpm);
    engine.setParams (q);
}

void BurgerProcessor::processBlock (juce::AudioBuffer<float>& b, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals nd;
    if (hostResetPending.exchange (false)) engine.allNotesOff();
    readParams();
    const bool wasBypassed = bypassed.exchange (false);
    handleMidi (b, midi, true);
    if (wasBypassed || bypassGain < 1.f)
    {   // sortie du bypass : fondu d'entrée de 20 ms
        const float step = (float) (1.0 / (0.02 * juce::jmax (1.0, getSampleRate()))); const int n = b.getNumSamples();
        for (int c = 0; c < b.getNumChannels(); ++c) { float g = bypassGain; auto* d = b.getWritePointer (c); for (int i = 0; i < n; ++i) { g = juce::jmin (1.f, g + step); d[i] *= g; } }
        bypassGain = juce::jmin (1.f, bypassGain + step * (float) n);
    }
    if (! license.allowed()) { if (licOk) b.applyGainRamp (0, b.getNumSamples(), 1.f, 0.f); else b.clear(); licOk = false; } else licOk = true;
}

void BurgerProcessor::processBlockBypassed (juce::AudioBuffer<float>& b, juce::MidiBuffer& midi)
{   // bypass d'un instrument : on ne lance plus de notes, mais les relâchements et All Notes Off passent toujours
    // (avant : les Note Off envoyés pendant le bypass étaient perdus → notes bloquées au retour). Le moteur termine ses queues
    // en silence puis s'endort ; la sortie descend à zéro en 20 ms, sans clic.
    juce::ScopedNoDenormals nd;
    if (! bypassed.exchange (true)) engine.allNotesOff();
    if (hostResetPending.exchange (false)) engine.allNotesOff();
    readParams();
    handleMidi (b, midi, false);
    const float step = (float) (1.0 / (0.02 * juce::jmax (1.0, getSampleRate()))); const int n = b.getNumSamples();
    for (int c = 0; c < b.getNumChannels(); ++c) { float g = bypassGain; auto* d = b.getWritePointer (c); for (int i = 0; i < n; ++i) { g = juce::jmax (0.f, g - step); d[i] *= g; } }
    bypassGain = juce::jmax (0.f, bypassGain - step * (float) n);
}

void BurgerProcessor::handleMidi (juce::AudioBuffer<float>& b, juce::MidiBuffer& midi, bool notesAllowed)
{
    double ppq = -1; bool playing = false;
    if (auto* ph = getPlayHead()) if (auto pos = ph->getPosition())
    {
        playing = pos->getIsPlaying(); if (auto p = pos->getPpqPosition()) ppq = *p;
    }
    const int n = b.getNumSamples();
    float* L = b.getWritePointer (0);
    float* R = b.getNumChannels() > 1 ? b.getWritePointer (1) : nullptr;
    int done = 0;
    auto render = [&] (int from, int count)
    {
        if (count <= 0) return;
        if (R) engine.process (L + from, R + from, count, from == 0 ? ppq : -1.0, playing);
        else
        {   // mono : on rend par petits morceaux dans un tampon de pile (aucune allocation)
            float tmp[256];
            for (int k = 0; k < count; k += 256)
            {
                const int c = juce::jmin (256, count - k);
                engine.process (L + from + k, tmp, c, (from + k) == 0 ? ppq : -1.0, playing);
                for (int i = 0; i < c; ++i) L[from + k + i] = 0.5f * (L[from + k + i] + tmp[i]);
            }
        }
    };
    for (const auto m : midi)
    {   // évènements MIDI à l'échantillon près
        const int at = juce::jlimit (0, n, m.samplePosition);
        if (at > done) { render (done, at - done); done = at; }
        const auto msg = m.getMessage();
        if (msg.isNoteOn()) { if (notesAllowed) engine.noteOn (msg.getNoteNumber(), msg.getFloatVelocity()); }
        else if (msg.isNoteOff()) engine.noteOff (msg.getNoteNumber());
        else if (msg.isPitchWheel()) engine.setPitchBend ((float) (msg.getPitchWheelValue() - 8192) / 8192.f);
        else if (msg.isControllerOfType (1)) engine.setModWheel ((float) msg.getControllerValue() / 127.f);
        else if (msg.isSustainPedalOn()) engine.setSustain (true);
        else if (msg.isSustainPedalOff()) engine.setSustain (false);
        else if (msg.isAllNotesOff() || msg.isAllSoundOff()) engine.allNotesOff();
    }
    if (done < n) render (done, n - done);
    for (int c = 2; c < b.getNumChannels(); ++c) b.clear (c, 0, n);
}

int BurgerProcessor::getNumPrograms() { return bt::kNumPresets; }
const juce::String BurgerProcessor::getProgramName (int i) { return juce::isPositiveAndBelow (i, bt::kNumPresets) ? juce::String::fromUTF8 (bt::kPresets[i].name) : juce::String(); }
void BurgerProcessor::setCurrentProgram (int i) { loadPreset (i); }

static void setP (juce::AudioProcessorValueTreeState& s, const juce::String& id, float val)
{
    if (auto* prm = dynamic_cast<juce::RangedAudioParameter*> (s.getParameter (id)))
    { prm->beginChangeGesture(); prm->setValueNotifyingHost (prm->convertTo0to1 (val)); prm->endChangeGesture(); }
}

static void writeLayer (juce::AudioProcessorValueTreeState& s, int l, const bt::LayerParams& q)
{
    const float vals[14] = { q.on ? 1.f : 0.f, (float) q.engine, (float) q.wave, q.shape, q.tune, q.detune, q.cutoff, q.res, q.a, q.d, q.s, q.r, q.level, q.pan };
    for (int k = 0; k < 14; ++k) setP (s, lid (l, k), vals[k]);
}

void BurgerProcessor::loadPreset (int i)
{   // les paramètres changent d'un coup, le moteur les lisse (aucun son déclenché, aucun clic) ; Mayo et Ketchup restent ceux du compositeur
    if (! juce::isPositiveAndBelow (i, bt::kNumPresets)) return;
    currentPreset = i;
    const auto p = bt::toParams (bt::kPresets[i]);
    for (int l = 0; l < 4; ++l) writeLayer (state, l, p.layer[l]);
    setP (state, "bun", (float) p.bun); setP (state, "meat", (float) p.meat); setP (state, "stutter", (float) p.stutter); setP (state, "sidechain", p.scAmount);
    setP (state, "filterType", (float) p.filterType); setP (state, "tone", p.tone); setP (state, "res", p.res); setP (state, "envAmt", p.envAmt); setP (state, "bite", p.bite);
    setP (state, "juice", p.juice); setP (state, "lfoRate", p.lfoRate); setP (state, "lfoSync", p.lfoSync ? 1.f : 0.f); setP (state, "lfoDiv", (float) p.lfoDiv); setP (state, "lfoDest", (float) p.lfoDest);
    setP (state, "mix", p.mix); setP (state, "chorus", p.chorus); setP (state, "reverb", p.reverb); setP (state, "reverbSize", p.reverbSize);
    setP (state, "tomato", p.tomato ? 1.f : 0.f); setP (state, "delay", p.delay); setP (state, "delayDiv", (float) p.delayDiv); setP (state, "delayFb", p.delayFb);
    setP (state, "salad", p.salad ? 1.f : 0.f); setP (state, "width", p.width); setP (state, "friedOnion", p.friedOnion ? 1.f : 0.f); setP (state, "vinyl", p.vinyl);
    setP (state, "rawOnion", p.rawOnion ? 1.f : 0.f); setP (state, "hiss", p.hiss); setP (state, "glide", p.glide); setP (state, "velocity", p.velo); setP (state, "level", p.level);
}

void BurgerProcessor::loadLayerFromPreset (int layer, int i)
{
    if (! juce::isPositiveAndBelow (i, bt::kNumPresets) || ! juce::isPositiveAndBelow (layer, 4)) return;
    const auto p = bt::toParams (bt::kPresets[i]);
    auto q = p.layer[layer]; if (! q.on || q.level <= 0.001f) q = p.layer[0];   // couche vide dans ce preset : on prend sa couche principale
    q.on = true; writeLayer (state, layer, q);
}

void BurgerProcessor::getStateInformation (juce::MemoryBlock& d)
{
    auto t = state.copyState(); t.setProperty ("ui", juce::JSON::toString (ui, true), nullptr); t.setProperty ("preset", currentPreset, nullptr); t.setProperty ("version", kStateVersion, nullptr);
    if (auto x = t.createXml()) copyXmlToBinary (*x, d);
}
void BurgerProcessor::setStateInformation (const void* data, int size)
{
    auto x = getXmlFromBinary (data, size); if (! x) return; auto t = juce::ValueTree::fromXml (*x); if (! t.hasType (state.state.getType())) return;
    const auto u = juce::JSON::parse (t.getProperty ("ui", "{}").toString()); if (u.isObject()) ui = u;
    currentPreset = (int) t.getProperty ("preset", 0);
    t.removeProperty ("ui", nullptr); t.removeProperty ("preset", nullptr); t.removeProperty ("version", nullptr); state.replaceState (t);
    // les paramètres à crans (bool, choix) gardent sinon leur valeur normalisée intermédiaire quand la valeur réelle ne change pas
    for (auto* prm : getParameters())
        if (auto* r = dynamic_cast<juce::RangedAudioParameter*> (prm))
            if (auto* rv = state.getRawParameterValue (r->getParameterID()))
                if (std::abs (r->getValue() - r->convertTo0to1 (rv->load())) > 1e-6f) r->setValueNotifyingHost (r->convertTo0to1 (rv->load()));
}
juce::AudioProcessorEditor* BurgerProcessor::createEditor() { return new BurgerEditor (*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new BurgerProcessor(); }
