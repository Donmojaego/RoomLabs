// Audio to MIDI — sortie MIDI en temps réel + capture des notes exportable en fichier .mid.
#include "RLCommon.h"
#include "A2MDSP.h"
namespace {
using APF = juce::AudioParameterFloat; using API = juce::AudioParameterInt; using PID = juce::ParameterID; using NR = juce::NormalisableRange<float>;
juce::AudioProcessorValueTreeState::ParameterLayout makeLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout l;
    l.add (std::make_unique<juce::AudioParameterChoice> (PID { "mode", 1 }, "Mode", juce::StringArray { "Mélodie", "Batterie", "Accords" }, 0));
    l.add (std::make_unique<APF> (PID { "thresh", 1 }, "Threshold", NR (-70.f, -10.f, 0.1f), -45.f, juce::AudioParameterFloatAttributes().withLabel ("dB")));
    l.add (std::make_unique<APF> (PID { "minlen", 1 }, "Min Length", NR (20.f, 400.f, 1.f), 60.f, juce::AudioParameterFloatAttributes().withLabel ("ms")));
    l.add (std::make_unique<API> (PID { "transpose", 1 }, "Transpose", -24, 24, 0));
    l.add (std::make_unique<API> (PID { "low", 1 }, "Lowest Note", 0, 127, 28));
    l.add (std::make_unique<API> (PID { "high", 1 }, "Highest Note", 0, 127, 96));
    l.add (std::make_unique<APF> (PID { "velsens", 1 }, "Velocity", NR (0.f, 1.f, 0.001f), 0.7f));
    l.add (std::make_unique<juce::AudioParameterBool> (PID { "rec", 1 }, "Capture", true));
    return l;
}
struct Cap { double t; int note, vel; };
struct Wave { double t; float minimum, maximum; };
}
class A2MProcessor : public rl::Processor
{
public:
    A2MProcessor() : rl::Processor (BusesProperties().withInput ("Input", juce::AudioChannelSet::stereo(), true).withOutput ("Output", juce::AudioChannelSet::stereo(), true), makeLayout(), "vst/audio_to_midi")
    {
        fifoBuf.resize (4096); cap.reserve (20000);
        pMode      = state.getRawParameterValue ("mode");
        pThresh    = state.getRawParameterValue ("thresh");
        pMinLen    = state.getRawParameterValue ("minlen");
        pTranspose = state.getRawParameterValue ("transpose");
        pLow       = state.getRawParameterValue ("low");
        pHigh      = state.getRawParameterValue ("high");
        pVelSens   = state.getRawParameterValue ("velsens");
        pRec       = state.getRawParameterValue ("rec");
    }
    bool isBusesLayoutSupported (const BusesLayout& l) const override { const auto o = l.getMainOutputChannelSet(); return (o == juce::AudioChannelSet::mono() || o == juce::AudioChannelSet::stereo()) && l.getMainInputChannelSet() == o; }
    void prepareToPlay (double sr, int) override { eng.prepare (sr); rate = sr; waveCount = 0; waveMin = waveMax = 0; }
    double getTailLengthSeconds() const override { return 0; }
    void processBlock (juce::AudioBuffer<float>& b, juce::MidiBuffer& midi) override
    {
        juce::ScopedNoDenormals nd;
        auto load = [] (const std::atomic<float>* a, float def = 0.f) noexcept { return a ? a->load (std::memory_order_relaxed) : def; };
        rl::a2m::Params q; q.mode = (int) load (pMode); q.threshDb = load (pThresh, -45.f); q.minLenMs = load (pMinLen, 60.f); q.transpose = (int) load (pTranspose);
        q.lowNote = (int) load (pLow, 28.f); q.highNote = (int) load (pHigh, 96.f); q.velSens = load (pVelSens, 0.7f);
        eng.setParams (q);
        midi.clear();
        if (auto* ph = getPlayHead()) if (auto pos = ph->getPosition()) if (auto v = pos->getBpm(); v && std::isfinite (*v) && *v > 0) bpm.store (*v);
        if (b.getNumChannels() == 0 || b.getNumSamples() == 0) return;
        rl::a2m::Event ev[rl::a2m::Engine::kMaxEvents];
        const int n = eng.process (b.getArrayOfReadPointers(), b.getNumChannels(), b.getNumSamples(), ev);
        const bool rec = load (pRec, 1.f) > .5f;
        for (int i = 0; i < n; ++i)
        {
            const auto& e = ev[i]; const int off = juce::jlimit (0, b.getNumSamples() - 1, e.offset);
            midi.addEvent (e.vel > 0 ? juce::MidiMessage::noteOn (1, e.note, (juce::uint8) e.vel) : juce::MidiMessage::noteOff (1, e.note), off);
            if (rec) { int s1, n1, s2, n2; fifo.prepareToWrite (1, s1, n1, s2, n2); if (n1 > 0) { fifoBuf[(size_t) s1] = { elapsed + off / rate, e.note, e.vel }; fifo.finishedWrite (1); } }
        }
        const auto* left = b.getReadPointer (0);
        const auto* right = b.getNumChannels() > 1 ? b.getReadPointer (1) : left;
        const int bucket = juce::jmax (1, juce::roundToInt (rate / 80));
        for (int i = 0; i < b.getNumSamples(); ++i)
        {
            const auto sample = .5f * (left[i] + right[i]);
            if (std::isfinite (sample)) { waveMin = std::min (waveMin, sample); waveMax = std::max (waveMax, sample); }
            if (++waveCount < bucket) continue;
            const auto available = waveFifo.write (1);
            if (available.blockSize1) waveQueue[available.startIndex1] = { elapsed + i / rate, waveMin, waveMax };
            waveCount = 0; waveMin = waveMax = 0;
        }
        elapsed += b.getNumSamples() / rate;
        displayTime.store (elapsed);
        licenseGate (b);
    }
    juce::var feedback() override
    {
        drain();
        auto* o = new juce::DynamicObject(); auto& m = eng.meter;
        o->setProperty ("note", m.note.load()); o->setProperty ("hz", m.hz.load()); o->setProperty ("conf", m.conf.load()); o->setProperty ("db", m.levelDb.load());
        const auto now = displayTime.load();
        o->setProperty ("t", now); o->setProperty ("count", capturedNotes);
        o->setProperty ("chord", m.chord.load());
        juce::Array<juce::var> r; const int from = juce::jmax (0, (int) cap.size() - 512);
        for (int i = from; i < (int) cap.size(); ++i) { juce::Array<juce::var> e { cap[(size_t) i].t, cap[(size_t) i].note, cap[(size_t) i].vel }; r.add (e); }
        o->setProperty ("roll", r);
        const auto available = waveFifo.read (waveFifo.getNumReady());
        for (int i = 0; i < available.blockSize1 + available.blockSize2; ++i)
        {
            const auto index = i < available.blockSize1 ? available.startIndex1 + i : available.startIndex2 + i - available.blockSize1;
            waveHistory[waveCursor++ % waveHistory.size()] = waveQueue[index];
        }
        juce::Array<juce::var> points;
        const auto first = waveCursor > waveHistory.size() ? waveCursor - waveHistory.size() : 0;
        for (auto i = first; i < waveCursor; ++i)
        {
            const auto& w = waveHistory[i % waveHistory.size()];
            if (w.t >= now - 8) points.add (juce::Array<juce::var>{w.t, w.minimum, w.maximum});
        }
        o->setProperty ("wave", points);
        return juce::var (o);
    }
    juce::var call (const juce::String& name, const juce::Array<juce::var>&) override
    {
        if (name == "clear") { drain(); cap.clear(); capturedNotes = 0; return true; }
        if (name == "export")
        {
            drain(); if (cap.empty()) return false;
            chooser = std::make_unique<juce::FileChooser> ("Exporter les notes en MIDI", juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("Audio 7 to MIDI.mid"), "*.mid");
            chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles | juce::FileBrowserComponent::warnAboutOverwriting,
                [this] (const juce::FileChooser& fc) { auto f = fc.getResult(); if (f != juce::File()) writeMidi (f.withFileExtension ("mid")); });
            return true;
        }
        return {};
    }
private:
    void drain()
    {
        const auto ready = fifo.read (fifo.getNumReady());
        for (int i = 0; i < ready.blockSize1 + ready.blockSize2; ++i)
        {
            const auto index = i < ready.blockSize1 ? ready.startIndex1 + i : ready.startIndex2 + i - ready.blockSize1;
            const auto event = fifoBuf[(size_t) index];
            cap.push_back (event);
            if (event.vel > 0) ++capturedNotes;
        }
    }
    void writeMidi (const juce::File& f)
    {
        if (cap.empty()) return;
        const auto bpm = this->bpm.load();
        juce::MidiMessageSequence seq; const double tpq = 960, t0 = cap.front().t;
        seq.addEvent (juce::MidiMessage::tempoMetaEvent ((int) (60000000.0 / bpm)), 0);
        std::array<bool,128> active{};
        for (const auto& c : cap)
        {
            const double tick = (c.t - t0) * bpm / 60.0 * tpq;
            if (c.vel == 0 && !active[c.note]) continue;
            if (active[c.note]) seq.addEvent (juce::MidiMessage::noteOff (1, c.note), tick);
            if (c.vel > 0) seq.addEvent (juce::MidiMessage::noteOn (1, c.note, (juce::uint8) c.vel), tick);
            active[c.note] = c.vel > 0;
        }
        const double endTick = (std::max (cap.back().t, displayTime.load()) - t0) * bpm / 60.0 * tpq + 1;
        for (int note = 0; note < 128; ++note)
            if (active[note]) seq.addEvent (juce::MidiMessage::noteOff (1, note), endTick);
        seq.updateMatchedPairs();
        juce::MidiFile mf; mf.setTicksPerQuarterNote ((int) tpq); mf.addTrack (seq);
        f.deleteFile(); juce::FileOutputStream os (f); if (os.openedOk()) mf.writeTo (os);
    }
    rl::a2m::Engine eng; double rate = 48000, elapsed = 0;
    std::atomic<double> bpm {120}, displayTime {0};
    juce::AbstractFifo waveFifo {1024};
    std::array<Wave,1024> waveQueue{}, waveHistory{};
    size_t waveCursor = 0;
    int waveCount = 0;
    float waveMin = 0, waveMax = 0;
    juce::AbstractFifo fifo { 4096 }; std::vector<Cap> fifoBuf, cap;
    int capturedNotes = 0;
    std::unique_ptr<juce::FileChooser> chooser;
    std::atomic<float> *pMode{}, *pThresh{}, *pMinLen{}, *pTranspose{}, *pLow{}, *pHigh{}, *pVelSens{}, *pRec{};
};
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new A2MProcessor(); }
