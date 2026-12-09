#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "engine/Presets.h"

using APF = juce::AudioParameterFloat; using APB = juce::AudioParameterBool; using APC = juce::AudioParameterChoice; using PID = juce::ParameterID; using NR = juce::NormalisableRange<float>;
static NR skew (float a, float b, float c) { NR r (a, b, 0.f); r.setSkewForCentre (c); return r; }
// identifiants figés (ne jamais renommer après publication)
static juce::StringArray ids()
{
    juce::StringArray a;
    for (int o = 1; o <= 5; ++o) for (auto s : { "Lvl", "Oct", "Det", "Pan", "Pha" }) a.add ("o" + juce::String (o) + s);
    for (auto s : { "pluck", "breath", "attack", "decay", "sustain", "release", "cutoff", "reso", "env", "drive", "tune", "master", "level",
                    "arpOn", "arpRate", "arpMode", "arpOct", "detOn", "detHold", "detMode", "detDiv", "detMix",
                    "semiOn", "semiSync", "semiPP", "semiDiv", "semiMs", "semiFb", "semiMix", "pieceOn", "pieceMix",
                    "c1x", "c1y", "c2x", "c2y", "c3x", "c3y", "c4x", "c4y" }) a.add (s);
    return a;
}
static const juce::StringArray kIds = ids();
enum { P_PLUCK = 25, P_BREATH, P_A, P_D, P_S, P_R, P_CUT, P_RESO, P_ENV, P_DRIVE, P_TUNE, P_MASTER, P_LEVEL, P_ARPON, P_ARPRATE, P_ARPMODE, P_ARPOCT,
       P_DETON, P_DETHOLD, P_DETMODE, P_DETDIV, P_DETMIX, P_SEMION, P_SEMISYNC, P_SEMIPP, P_SEMIDIV, P_SEMIMS, P_SEMIFB, P_SEMIMIX, P_PIECEON, P_PIECEMIX, P_C1X };
static const juce::StringArray kDiv { "1/4", "1/8", "1/8T", "1/16", "1/16T", "1/32" };

static juce::AudioProcessorValueTreeState::ParameterLayout layout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout l;
    const auto db = juce::AudioParameterFloatAttributes().withLabel ("dB"), sec = juce::AudioParameterFloatAttributes().withLabel ("s");
    const char* oscNames[5] = { "Saw", "Sinus", "Triangle", "Pulse", "Onde modulee" };
    for (int o = 0; o < 5; ++o)
    {
        const juce::String n (oscNames[o]), p = "o" + juce::String (o + 1);
        l.add (std::make_unique<APF> (PID { p + "Lvl", 1 }, n + " niveau", NR (0.f, 1.f, .001f), o == 0 ? .6f : 0.f));
        l.add (std::make_unique<APF> (PID { p + "Oct", 1 }, n + " octave", NR (-2.f, 2.f, 1.f), 0.f));
        l.add (std::make_unique<APF> (PID { p + "Det", 1 }, n + " accordage", NR (-50.f, 50.f, .1f), 0.f, juce::AudioParameterFloatAttributes().withLabel ("cents")));
        l.add (std::make_unique<APF> (PID { p + "Pan", 1 }, n + " pan", NR (-1.f, 1.f, .01f), 0.f));
        l.add (std::make_unique<APF> (PID { p + "Pha", 1 }, n + " phase", NR (0.f, 1.f, .01f), 0.f));
    }
    l.add (std::make_unique<APF> (PID { "pluck", 1 }, "Corde pincee", NR (0.f, 1.f, .001f), 0.f));
    l.add (std::make_unique<APF> (PID { "breath", 1 }, "Souffle", NR (0.f, 1.f, .001f), 0.f));
    l.add (std::make_unique<APF> (PID { "attack", 1 }, "Attack", skew (.001f, 5.f, .1f), .005f, sec));
    l.add (std::make_unique<APF> (PID { "decay", 1 }, "Decay", skew (.005f, 8.f, .5f), .3f, sec));
    l.add (std::make_unique<APF> (PID { "sustain", 1 }, "Sustain", NR (0.f, 1.f, .001f), .8f));
    l.add (std::make_unique<APF> (PID { "release", 1 }, "Release", skew (.005f, 8.f, .5f), .3f, sec));
    l.add (std::make_unique<APF> (PID { "cutoff", 1 }, "Cutoff", skew (40.f, 18000.f, 1500.f), 12000.f, juce::AudioParameterFloatAttributes().withLabel ("Hz")));
    l.add (std::make_unique<APF> (PID { "reso", 1 }, "Resonance", NR (0.f, 1.f, .001f), .1f));
    l.add (std::make_unique<APF> (PID { "env", 1 }, "Envelope", NR (-1.f, 1.f, .001f), 0.f));
    l.add (std::make_unique<APF> (PID { "drive", 1 }, "Drive", NR (0.f, 1.f, .001f), 0.f));
    l.add (std::make_unique<APF> (PID { "tune", 1 }, "Tune", NR (-24.f, 24.f, .01f), 0.f, juce::AudioParameterFloatAttributes().withLabel ("st")));
    l.add (std::make_unique<APF> (PID { "master", 1 }, "Master", NR (-36.f, 12.f, .1f), 0.f, db));
    l.add (std::make_unique<APF> (PID { "level", 1 }, "Niveau du preset", NR (-24.f, 18.f, .01f), 0.f, db));
    l.add (std::make_unique<APB> (PID { "arpOn", 1 }, "Arpegiateur", false));
    l.add (std::make_unique<APC> (PID { "arpRate", 1 }, "Arp vitesse", kDiv, 3));
    l.add (std::make_unique<APC> (PID { "arpMode", 1 }, "Arp mode", juce::StringArray { "Montant", "Descendant", "Aller-retour", "Aleatoire" }, 0));
    l.add (std::make_unique<APF> (PID { "arpOct", 1 }, "Arp octaves", NR (1.f, 3.f, 1.f), 1.f));
    l.add (std::make_unique<APB> (PID { "detOn", 1 }, "Detail (stutter)", false));
    l.add (std::make_unique<APB> (PID { "detHold", 1 }, "Detail declenche", false));
    l.add (std::make_unique<APC> (PID { "detMode", 1 }, "Detail mode", juce::StringArray { "Temporaire", "Verrouille" }, 0));
    l.add (std::make_unique<APC> (PID { "detDiv", 1 }, "Detail taille", kDiv, 3));
    l.add (std::make_unique<APF> (PID { "detMix", 1 }, "Detail mix", NR (0.f, 1.f, .001f), 1.f));
    l.add (std::make_unique<APB> (PID { "semiOn", 1 }, "Semi (delay)", false));
    l.add (std::make_unique<APB> (PID { "semiSync", 1 }, "Semi synchro", true));
    l.add (std::make_unique<APB> (PID { "semiPP", 1 }, "Semi ping-pong", false));
    l.add (std::make_unique<APC> (PID { "semiDiv", 1 }, "Semi division", juce::StringArray { "1/4", "1/8 pointee", "1/8", "1/8T", "1/16 pointee", "1/16" }, 2));
    l.add (std::make_unique<APF> (PID { "semiMs", 1 }, "Semi temps", skew (10.f, 2000.f, 350.f), 350.f, juce::AudioParameterFloatAttributes().withLabel ("ms")));
    l.add (std::make_unique<APF> (PID { "semiFb", 1 }, "Semi feedback", NR (0.f, .9f, .001f), .35f));
    l.add (std::make_unique<APF> (PID { "semiMix", 1 }, "Semi mix", NR (0.f, 1.f, .001f), .25f));
    l.add (std::make_unique<APB> (PID { "pieceOn", 1 }, "Piece (reverb)", false));
    l.add (std::make_unique<APF> (PID { "pieceMix", 1 }, "Piece mix", NR (0.f, 1.f, .001f), .25f));
    const float cx[4] = { .3f, .7f, .7f, .3f }, cy[4] = { .3f, .3f, .7f, .7f };
    for (int c = 0; c < 4; ++c)
    {
        l.add (std::make_unique<APF> (PID { "c" + juce::String (c + 1) + "x", 1 }, "Piece coin " + juce::String (c + 1) + " X", NR (0.f, 1.f, .001f), cx[c]));
        l.add (std::make_unique<APF> (PID { "c" + juce::String (c + 1) + "y", 1 }, "Piece coin " + juce::String (c + 1) + " Y", NR (0.f, 1.f, .001f), cy[c]));
    }
    return l;
}

BicraveProcessor::BicraveProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      state (*this, nullptr, "LaBicrave", layout())
{
    license.start();
    for (auto& id : kIds) raw.push_back (state.getRawParameterValue (id));
    loadPreset (0);
}

bool BicraveProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    const auto o = l.getMainOutputChannelSet();
    return o == juce::AudioChannelSet::mono() || o == juce::AudioChannelSet::stereo();
}

void BicraveProcessor::prepareToPlay (double sr, int block)
{
    engine.prepare (sr, block);
    for (auto& s : scratch) s.assign ((size_t) juce::jmax (1, block), 0.f);
}

void BicraveProcessor::processBlock (juce::AudioBuffer<float>& b, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals nd;
    auto v = [this] (int i) { return raw[(size_t) i]->load (std::memory_order_relaxed); };
    bc::Params& q = current;
    for (int o = 0; o < 5; ++o) { q.osc[o].level = v (o * 5); q.osc[o].oct = v (o * 5 + 1); q.osc[o].detune = v (o * 5 + 2); q.osc[o].pan = v (o * 5 + 3); q.osc[o].phase = v (o * 5 + 4); }
    q.pluck = v (P_PLUCK); q.breath = v (P_BREATH); q.attack = v (P_A); q.decay = v (P_D); q.sustain = v (P_S); q.release = v (P_R);
    q.cutoff = v (P_CUT); q.reso = v (P_RESO); q.envAmt = v (P_ENV); q.drive = v (P_DRIVE); q.tune = v (P_TUNE); q.master = v (P_MASTER); q.level = v (P_LEVEL);
    q.arpOn = v (P_ARPON) > .5f; q.arpRate = (int) v (P_ARPRATE); q.arpMode = (int) v (P_ARPMODE); q.arpOct = (int) v (P_ARPOCT);
    q.detOn = v (P_DETON) > .5f; q.detHold = v (P_DETHOLD) > .5f; q.detMode = (int) v (P_DETMODE); q.detDiv = (int) v (P_DETDIV); q.detMix = v (P_DETMIX);
    q.semiOn = v (P_SEMION) > .5f; q.semiSync = v (P_SEMISYNC) > .5f; q.semiPP = v (P_SEMIPP) > .5f; q.semiDiv = (int) v (P_SEMIDIV); q.semiMs = v (P_SEMIMS); q.semiFb = v (P_SEMIFB); q.semiMix = v (P_SEMIMIX);
    q.pieceOn = v (P_PIECEON) > .5f; q.pieceMix = v (P_PIECEMIX);
    float cx[4], cy[4]; for (int c = 0; c < 4; ++c) { cx[c] = v (P_C1X + c * 2); cy[c] = v (P_C1X + c * 2 + 1); }
    const auto g = bc::geometryFromCorners (cx, cy); q.size = g.size; q.decaySec = g.decaySec; q.diffusion = g.diffusion; q.damping = g.damping;
    if (auto* ph = getPlayHead()) if (auto pos = ph->getPosition()) if (auto bpm = pos->getBpm()) q.bpm = *bpm;
    engine.setParams (q);

    const int n = b.getNumSamples();
    float* L = b.getWritePointer (0); float* R = b.getNumChannels() > 1 ? b.getWritePointer (1) : scratch[1].data();
    if (b.getNumChannels() < 2 && (int) scratch[1].size() < n) { b.clear(); return; }
    int done = 0;
    for (const auto m : midi)
    {   // évènements MIDI à l'échantillon près
        const int at = juce::jlimit (0, n, m.samplePosition);
        if (at > done) { engine.process (L + done, R + done, at - done); done = at; }
        const auto msg = m.getMessage();
        if (msg.isNoteOn()) engine.noteOn (msg.getNoteNumber(), msg.getFloatVelocity());
        else if (msg.isNoteOff()) engine.noteOff (msg.getNoteNumber());
        else if (msg.isAllNotesOff() || msg.isAllSoundOff()) engine.allNotesOff();
    }
    if (done < n) engine.process (L + done, R + done, n - done);
    for (int c = 2; c < b.getNumChannels(); ++c) b.clear (c, 0, n);
    if (! license.allowed()) { if (licOk) b.applyGainRamp (0, n, 1.f, 0.f); else b.clear(); licOk = false; } else licOk = true;
}

int BicraveProcessor::getNumPrograms() { return bc::kNumPresets; }
const juce::String BicraveProcessor::getProgramName (int i) { return juce::isPositiveAndBelow (i, bc::kNumPresets) ? juce::String::fromUTF8 (bc::kPresets[i].name) : juce::String(); }
void BicraveProcessor::setCurrentProgram (int i) { loadPreset (i); }

void BicraveProcessor::loadPreset (int i)
{   // le skin suit la famille du preset (rappel de l'hôte compris) ; aucun son n'est déclenché
    if (! juce::isPositiveAndBelow (i, bc::kNumPresets)) return;
    currentPreset = i; family = bc::familyIndex (bc::kPresets[i].family);
    const auto p = bc::toParams (bc::kPresets[i]);
    auto set = [this] (const juce::String& id, float val) { if (auto* prm = dynamic_cast<juce::RangedAudioParameter*> (state.getParameter (id))) { prm->beginChangeGesture(); prm->setValueNotifyingHost (prm->convertTo0to1 (val)); prm->endChangeGesture(); } };
    for (int o = 0; o < 5; ++o)
    {
        const juce::String s = "o" + juce::String (o + 1);
        set (s + "Lvl", p.osc[o].level); set (s + "Oct", p.osc[o].oct); set (s + "Det", p.osc[o].detune); set (s + "Pan", p.osc[o].pan); set (s + "Pha", 0.f);
    }
    set ("pluck", p.pluck); set ("breath", p.breath); set ("attack", p.attack); set ("decay", p.decay); set ("sustain", p.sustain); set ("release", p.release);
    set ("cutoff", p.cutoff); set ("reso", p.reso); set ("env", p.envAmt); set ("drive", p.drive); set ("tune", 0.f); set ("level", p.level);
    set ("arpOn", p.arpOn ? 1.f : 0.f); set ("arpRate", (float) p.arpRate); set ("arpMode", (float) p.arpMode); set ("arpOct", (float) p.arpOct);
    set ("detOn", p.detOn ? 1.f : 0.f); set ("detHold", 0.f); set ("detMode", (float) p.detMode); set ("detDiv", (float) p.detDiv); set ("detMix", p.detMix);
    set ("semiOn", p.semiOn ? 1.f : 0.f); set ("semiSync", 1.f); set ("semiPP", 0.f); set ("semiDiv", (float) p.semiDiv); set ("semiFb", p.semiFb); set ("semiMix", p.semiMix);
    set ("pieceOn", p.pieceOn ? 1.f : 0.f); set ("pieceMix", p.pieceMix);
    float x[4], y[4]; bc::cornersForSize (bc::kPresets[i].rvSize < 0 ? .5f : bc::kPresets[i].rvSize, x, y);
    for (int c = 0; c < 4; ++c) { set ("c" + juce::String (c + 1) + "x", x[c]); set ("c" + juce::String (c + 1) + "y", y[c]); }
}

void BicraveProcessor::getStateInformation (juce::MemoryBlock& d)
{
    auto t = state.copyState(); t.setProperty ("ui", juce::JSON::toString (ui, true), nullptr); t.setProperty ("preset", currentPreset, nullptr); t.setProperty ("family", family.load(), nullptr);
    if (auto x = t.createXml()) copyXmlToBinary (*x, d);
}
void BicraveProcessor::setStateInformation (const void* data, int size)
{
    auto x = getXmlFromBinary (data, size); if (! x) return; auto t = juce::ValueTree::fromXml (*x); if (! t.hasType (state.state.getType())) return;
    ui = juce::JSON::parse (t.getProperty ("ui", "{}").toString()); currentPreset = (int) t.getProperty ("preset", 0); family = (int) t.getProperty ("family", juce::isPositiveAndBelow (currentPreset, bc::kNumPresets) ? bc::familyIndex (bc::kPresets[currentPreset].family) : 0);
    t.removeProperty ("ui", nullptr); t.removeProperty ("preset", nullptr); t.removeProperty ("family", nullptr); state.replaceState (t);
    // les paramètres à crans (bool, choix) gardent sinon leur valeur normalisée intermédiaire quand la valeur réelle ne change pas
    for (auto* prm : getParameters())
        if (auto* r = dynamic_cast<juce::RangedAudioParameter*> (prm))
            if (auto* raw = state.getRawParameterValue (r->getParameterID()))
                if (std::abs (r->getValue() - r->convertTo0to1 (raw->load())) > 1e-6f) r->setValueNotifyingHost (r->convertTo0to1 (raw->load()));
}
juce::AudioProcessorEditor* BicraveProcessor::createEditor() { return new BicraveEditor (*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new BicraveProcessor(); }
