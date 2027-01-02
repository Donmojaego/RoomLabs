// 7 Rack — 3 emplacements chaînés (Noise, Reverb, Compresseur, De-esser, Delay, Chorus, Flanger, Phaser, Distorsion, Autotune, Expander, Gate).
#include "RLCommon.h"
#include "RackDSP.h"
namespace {
using APF = juce::AudioParameterFloat; using PID = juce::ParameterID; using NR = juce::NormalisableRange<float>;
juce::AudioProcessorValueTreeState::ParameterLayout makeLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout l;
    const float defA[3] = { .5f, .4f, .3f };
    for (int k = 1; k <= 3; ++k)
    {
        const juce::String n (k), s = "Slot " + n + " ";
        l.add (std::make_unique<juce::AudioParameterChoice> (PID { "m" + n, 1 }, s + "Module", juce::StringArray { "Vide", "Noise", "Reverb", "Compresseur", "De-esser", "Delay", "Chorus", "Flanger", "Phaser", "Distorsion", "Autotune", "Expander", "Gate" }, k == 1 ? 2 : 0));
        l.add (std::make_unique<juce::AudioParameterBool> (PID { "on" + n, 1 }, s + "On", true));
        l.add (std::make_unique<APF> (PID { "a" + n, 1 }, s + "Macro 1", NR (0.f, 1.f, 0.001f), defA[k - 1]));
        l.add (std::make_unique<APF> (PID { "b" + n, 1 }, s + "Macro 2", NR (0.f, 1.f, 0.001f), 0.5f));
        l.add (std::make_unique<APF> (PID { "c" + n, 1 }, s + "Macro 3", NR (0.f, 1.f, 0.001f), 0.5f));
        l.add (std::make_unique<APF> (PID { "x" + n, 1 }, s + "Mix", NR (0.f, 1.f, 0.001f), k == 1 ? 0.3f : 1.f));
        l.add (std::make_unique<APF> (PID { "o" + n, 1 }, s + "Output", NR (-24.f, 12.f, 0.1f), 0.f, juce::AudioParameterFloatAttributes().withLabel ("dB")));   // 02/01/2027
    }
    l.add (std::make_unique<APF> (PID { "out", 1 }, "Output", NR (-24.f, 6.f, 0.1f), 0.f, juce::AudioParameterFloatAttributes().withLabel ("dB")));
    return l;
}
}
class RackProcessor : public rl::Processor
{
    std::array<std::atomic<float>*, 22> prm {};
public:
    RackProcessor() : rl::Processor (BusesProperties().withInput ("Input", juce::AudioChannelSet::stereo(), true).withOutput ("Output", juce::AudioChannelSet::stereo(), true), makeLayout(), "rack/chassis")
    {
        // optimisation 02/01 : pointeurs des paramètres mis en cache une fois (avant : 18 chaînes créées à chaque bloc audio)
        const char* k[6] = { "m", "on", "a", "b", "c", "x" };
        for (int s = 0; s < 3; ++s) for (int i = 0; i < 6; ++i)
            prm[(size_t) (s * 6 + i)] = state.getRawParameterValue (juce::String (k[i]) + juce::String (s + 1));
        prm[18] = state.getRawParameterValue ("out");
        for (int s = 0; s < 3; ++s) prm[(size_t) (19 + s)] = state.getRawParameterValue ("o" + juce::String (s + 1));
        juce::addDefaultFormatsToManager (formats);   // VST3 (+ AU sur macOS) : plugins hébergés
    }
    ~RackProcessor() override { for (auto& w : wins) w.reset(); const juce::SpinLock::ScopedLockType l (hostLock); for (auto& h : hosted) h.reset(); }
    bool isBusesLayoutSupported (const BusesLayout& l) const override { const auto o = l.getMainOutputChannelSet(); return (o == juce::AudioChannelSet::mono() || o == juce::AudioChannelSet::stereo()) && l.getMainInputChannelSet() == o; }
    void prepareToPlay (double sr, int bs) override
    {
        eng.prepare (sr, juce::jmax (64, bs)); maxBlock = juce::jmax (64, bs);
        const juce::SpinLock::ScopedLockType l (hostLock);
        for (auto& h : hosted) if (h) { h->setRateAndBufferSizeDetails (sr, bs); h->prepareToPlay (sr, bs); }
        hostBuf.setSize (8, juce::jmax (64, bs), false, true, true);
    }
    double getTailLengthSeconds() const override { return 20.0; }
    void processBlock (juce::AudioBuffer<float>& b, juce::MidiBuffer&) override
    {
        juce::ScopedNoDenormals nd;
        rl::rack::Params q;
        auto v = [this] (int i) { return prm[(size_t) i]->load (std::memory_order_relaxed); };
        for (int k = 0; k < 3; ++k)
        {
            auto& s = q.slot[(size_t) k]; const int o = k * 6;
            s.module = (int) v (o); s.on = v (o + 1) > .5f; s.a = v (o + 2); s.b = v (o + 3); s.c = v (o + 4); s.mix = v (o + 5); s.outDb = v (19 + k);
        }
        q.outDb = v (18); eng.setParams (q);
        if (const int lat = eng.latency() + hostLatency.load(); lat != getLatencySamples()) setLatencySamples (lat);   // Autotune + plugins hébergés
        double bpm = 120, ppq = 0; bool play = false;
        if (auto* ph = getPlayHead()) if (auto pos = ph->getPosition())
        { if (auto v = pos->getBpm()) bpm = *v; if (auto v = pos->getPpqPosition()) ppq = *v; play = pos->getIsPlaying(); }
        const int total = b.getNumSamples(), ch = b.getNumChannels();
        for (int o = 0; o < total; o += maxBlock)
        {
            const int n = juce::jmin (maxBlock, total - o);
            float* io[2] = { b.getWritePointer (0, o), b.getWritePointer (ch > 1 ? 1 : 0, o) };
            eng.setTransport (bpm, ppq + o * bpm / 60.0 / getSampleRate(), play);
            eng.process (io, ch, n);
        }
        // plugins hébergés (bouton +), en série après les 3 emplacements ; jamais bloquant : si la liste change, on saute ce bloc
        {
            const juce::SpinLock::ScopedTryLockType tl (hostLock);
            if (tl.isLocked())
                for (auto& h : hosted)
                    if (h && ! hostBypass[(size_t) (&h - hosted.data())].load())
                    {
                        const int need = juce::jmax (h->getTotalNumInputChannels(), h->getTotalNumOutputChannels(), 2);
                        if (need > hostBuf.getNumChannels() || total > hostBuf.getNumSamples()) continue;   // tampon préparé trop petit : on saute
                        juce::AudioBuffer<float> hb (hostBuf.getArrayOfWritePointers(), need, total);
                        for (int c = 0; c < need; ++c) { if (c < ch) hb.copyFrom (c, 0, b, c, 0, total); else if (c < 2) hb.copyFrom (c, 0, b, 0, 0, total); else hb.clear (c, 0, total); }
                        hostMidi.clear(); h->processBlock (hb, hostMidi);
                        for (int c = 0; c < ch; ++c) b.copyFrom (c, 0, hb, c, 0, total);
                    }
        }
        licenseGate (b);
    }
    juce::var feedback() override
    {
        auto* o = new juce::DynamicObject(); auto db = [] (float a) { return a > 1e-6f ? 20.f * std::log10 (a) : -120.f; };
        juce::Array<juce::var> l; for (auto& v : eng.meter.lvl) l.add (db (v.load())); o->setProperty ("lvl", l); o->setProperty ("out", db (eng.meter.out.load()));
        return juce::var (o);
    }
    // ---- hébergement de plugins (VST3 / AU installés sur l'ordinateur) ---------------------------------
    juce::var call (const juce::String& name, const juce::Array<juce::var>& a) override
    {
        if (name == "hostList") return hostList (a.size() > 0 && (bool) a[0]);
        if (name == "hostState") return hostState();
        const int k = a.size() > 0 ? juce::jlimit (0, 2, (int) a[0]) : 0;
        if (name == "hostLoad" && a.size() > 1) { juce::String err; load (k, a[1].toString(), {}, err); if (err.isEmpty()) openWin (k); return err; }
        if (name == "hostOpen") { openWin (k); return {}; }
        if (name == "hostRemove") { wins[(size_t) k].reset(); juce::SpinLock::ScopedLockType l (hostLock); hosted[(size_t) k].reset(); updateLatency(); return {}; }
        if (name == "hostBypass") { hostBypass[(size_t) k] = a.size() > 1 && (bool) a[1]; return {}; }
        return {};
    }
    void writeExtraState (juce::ValueTree& t) override
    {
        for (int k = 0; k < 3; ++k)
            if (auto& h = hosted[(size_t) k])
            {
                juce::ValueTree c ("HOST"); c.setProperty ("slot", k, nullptr);
                if (auto x = h->getPluginDescription().createXml()) c.setProperty ("desc", x->toString(), nullptr);
                juce::MemoryBlock mb; h->getStateInformation (mb); c.setProperty ("state", mb.toBase64Encoding(), nullptr);
                c.setProperty ("bypass", hostBypass[(size_t) k].load(), nullptr);
                t.appendChild (c, nullptr);
            }
    }
    void readExtraState (const juce::ValueTree& t) override
    {
        juce::Array<juce::ValueTree> items; for (auto c : t) if (c.hasType ("HOST")) items.add (c.createCopy());
        juce::MessageManager::callAsync ([this, items, alive = juce::WeakReference<RackProcessor> (this)]
        {
            if (alive == nullptr) return;
            for (auto& c : items)
            {
                const int k = juce::jlimit (0, 2, (int) c.getProperty ("slot"));
                juce::MemoryBlock mb; mb.fromBase64Encoding (c.getProperty ("state").toString());
                juce::String err; loadXml (k, c.getProperty ("desc").toString(), mb, err);
                hostBypass[(size_t) k] = (bool) c.getProperty ("bypass", false);
            }
        });
    }
private:
    juce::var hostList (bool rescan)
    {
        if (rescan || known.getNumTypes() == 0)
            for (auto* fmt : formats.getFormats())
            {
                juce::PluginDirectoryScanner sc (known, *fmt, fmt->getDefaultLocationsToSearch(), true, {}, true);
                juce::String nm; while (sc.scanNextFile (true, nm)) {}
            }
        juce::Array<juce::var> out;
        auto types = known.getTypes();
        std::stable_sort (types.begin(), types.end(), [] (const auto& x, const auto& y) {
            const bool rx = x.manufacturerName.containsIgnoreCase ("Room Labs"), ry = y.manufacturerName.containsIgnoreCase ("Room Labs");
            return rx != ry ? rx : x.name.compareIgnoreCase (y.name) < 0; });
        for (auto& d : types)
        {
            if (d.isInstrument || d.name.containsIgnoreCase ("7 Rack") || d.name.containsIgnoreCase ("7 Room Rack")) continue;   // effets seulement, jamais le rack lui-même
            auto* o = new juce::DynamicObject();
            o->setProperty ("id", d.createIdentifierString()); o->setProperty ("name", d.name); o->setProperty ("vendor", d.manufacturerName);
            o->setProperty ("format", d.pluginFormatName); o->setProperty ("rl", d.manufacturerName.containsIgnoreCase ("Room Labs"));
            out.add (juce::var (o));
        }
        return out;
    }
    juce::var hostState()
    {
        juce::Array<juce::var> out;
        for (int k = 0; k < 3; ++k)
        {
            auto* o = new juce::DynamicObject(); auto& h = hosted[(size_t) k];
            o->setProperty ("name", h ? h->getName() : juce::String()); o->setProperty ("vendor", h ? h->getPluginDescription().manufacturerName : juce::String());
            o->setProperty ("bypass", hostBypass[(size_t) k].load()); out.add (juce::var (o));
        }
        return out;
    }
    void load (int k, const juce::String& id, const juce::MemoryBlock& st, juce::String& err)
    {
        for (auto& d : known.getTypes()) if (d.createIdentifierString() == id) { if (auto x = d.createXml()) loadXml (k, x->toString(), st, err); return; }
        err = "Plugin introuvable : relance la recherche.";
    }
    void loadXml (int k, const juce::String& xml, const juce::MemoryBlock& st, juce::String& err)
    {
        juce::PluginDescription d; auto x = juce::parseXML (xml); if (! x || ! d.loadFromXml (*x)) { err = "Description invalide"; return; }
        const double sr = getSampleRate() > 0 ? getSampleRate() : 48000.0; const int bs = juce::jmax (64, getBlockSize());
        auto inst = formats.createPluginInstance (d, sr, bs, err);
        if (! inst) { if (err.isEmpty()) err = "Impossible de charger " + d.name; return; }
        auto stereo = juce::AudioChannelSet::stereo(); BusesLayout lay; lay.inputBuses.add (stereo); lay.outputBuses.add (stereo);
        if (inst->checkBusesLayoutSupported (lay)) inst->setBusesLayout (lay);
        inst->enableAllBuses();
        inst->setRateAndBufferSizeDetails (sr, bs); inst->prepareToPlay (sr, bs);
        if (st.getSize() > 0) inst->setStateInformation (st.getData(), (int) st.getSize());
        const int need = juce::jmax (inst->getTotalNumInputChannels(), inst->getTotalNumOutputChannels(), 2);
        wins[(size_t) k].reset();
        {
            const juce::SpinLock::ScopedLockType l (hostLock);
            if (need > hostBuf.getNumChannels() || bs > hostBuf.getNumSamples()) hostBuf.setSize (juce::jmax (need, hostBuf.getNumChannels()), juce::jmax (bs, hostBuf.getNumSamples()), true, true, true);
            hosted[(size_t) k] = std::move (inst);
        }
        updateLatency();
    }
    void updateLatency() { int l = 0; for (auto& h : hosted) if (h) l += h->getLatencySamples(); hostLatency = l; }
    struct HostWindow : juce::DocumentWindow
    {
        HostWindow (const juce::String& n, juce::AudioProcessorEditor* e) : DocumentWindow (n + " — 7 Rack", juce::Colour (0xff15171a), closeButton | minimiseButton)
        { setUsingNativeTitleBar (true); setContentOwned (e, true); setResizable (e->isResizable(), false); centreWithSize (getWidth(), getHeight()); setVisible (true); setAlwaysOnTop (true); }
        void closeButtonPressed() override { setVisible (false); }
    };
    void openWin (int k)
    {
        auto& h = hosted[(size_t) k]; if (! h) return;
        if (! wins[(size_t) k])
        {
            auto* e = h->hasEditor() ? h->createEditorIfNeeded() : nullptr;
            if (e == nullptr) e = new juce::GenericAudioProcessorEditor (*h);
            wins[(size_t) k] = std::make_unique<HostWindow> (h->getName(), e);
        }
        wins[(size_t) k]->setVisible (true); wins[(size_t) k]->toFront (true);
    }
    rl::rack::Engine eng; int maxBlock = 512;
    juce::AudioPluginFormatManager formats; juce::KnownPluginList known;
    std::array<std::unique_ptr<juce::AudioPluginInstance>, 3> hosted;
    std::array<std::unique_ptr<HostWindow>, 3> wins;
    std::array<std::atomic<bool>, 3> hostBypass {};
    std::atomic<int> hostLatency { 0 };
    juce::SpinLock hostLock; juce::AudioBuffer<float> hostBuf { 8, 512 }; juce::MidiBuffer hostMidi;
    JUCE_DECLARE_WEAK_REFERENCEABLE (RackProcessor)
};
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new RackProcessor(); }
