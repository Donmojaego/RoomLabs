#include "PluginEditor.h"
#include <BinaryData.h>
#include "engine/Presets.h"
#include <juce_dsp/juce_dsp.h>

static const char* kProduct = "SIFLOR";

static const char* mimeFor (const juce::String& p)
{
    if (p.endsWith (".html")) return "text/html; charset=utf-8";
    if (p.endsWith (".js")) return "text/javascript; charset=utf-8";
    if (p.endsWith (".json")) return "application/json; charset=utf-8";
    if (p.endsWith (".webp")) return "image/webp";
    if (p.endsWith (".png")) return "image/png";
    if (p.endsWith (".svg")) return "image/svg+xml";
    return "application/octet-stream";
}

static juce::var presetList()
{
    juce::Array<juce::var> a;
    for (int i = 0; i < sf::kNumPresets; ++i) { auto* o = new juce::DynamicObject(); o->setProperty ("cat", juce::String::fromUTF8 (sf::kPresets[i].cat)); o->setProperty ("name", juce::String::fromUTF8 (sf::kPresets[i].name)); a.add (juce::var (o)); }
    return a;
}

std::optional<juce::WebBrowserComponent::Resource> SiflorEditor::serve (const juce::String& url)
{
    auto path = url.upToFirstOccurrenceOf ("?", false, false);
    if (path == "/" || path.isEmpty()) path = "/index.html";
    const auto name = path.fromLastOccurrenceOf ("/", false, false);
    for (int i = 0; i < BinaryData::namedResourceListSize; ++i)
    {
        if (name != BinaryData::originalFilenames[i]) continue;
        int size = 0; auto* data = BinaryData::getNamedResource (BinaryData::namedResourceList[i], size);
        const bool text = path.endsWith (".html") || path.endsWith (".js"); const size_t off = text ? 3 : 0;
        std::vector<std::byte> bytes ((size_t) size + off);
        if (text) { bytes[0] = std::byte { 0xEF }; bytes[1] = std::byte { 0xBB }; bytes[2] = std::byte { 0xBF }; }
        std::memcpy (bytes.data() + off, data, (size_t) size);
        return juce::WebBrowserComponent::Resource { std::move (bytes), mimeFor (path) };
    }
    return std::nullopt;
}

juce::PropertiesFile& SiflorEditor::prefs()
{
    if (! props)
    {
        juce::PropertiesFile::Options o; o.applicationName = kProduct; o.folderName = juce::String ("Room Labs Audio") + juce::File::getSeparatorString() + kProduct;
        o.filenameSuffix = "settings"; o.osxLibrarySubFolder = "Application Support";
        props = std::make_unique<juce::PropertiesFile> (o);
    }
    return *props;
}

void SiflorEditor::applySize()
{
    if (auto* c = getConstrainer()) c->setFixedAspectRatio ((double) baseW / baseH);
    auto maxScale = 2.0;
    auto openingScale = zoom / 100.0;
    if (const auto* display = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay())
    {
        const auto area = display->userArea;
        const auto fit = juce::jmin (area.getWidth() / double (baseW), area.getHeight() / double (baseH));
        maxScale = juce::jmin (maxScale, fit);
        openingScale = juce::jmin (openingScale, fit, std::sqrt (0.45 * area.getWidth() * area.getHeight() / (baseW * baseH)));
    }
    const auto minScale = juce::jmin (0.6, openingScale);
    setResizeLimits (int (baseW * minScale), int (baseH * minScale),
                     int (baseW * maxScale), int (baseH * maxScale));
    setSize (int (baseW * openingScale), int (baseH * openingScale));
}

SiflorEditor::SiflorEditor (SiflorProcessor& p) : AudioProcessorEditor (p), proc (p)
{
    using WBC = juce::WebBrowserComponent;
    auto* pr = new juce::DynamicObject();
    pr->setProperty ("layout", prefs().getValue ("layout", ""));        // layout par défaut des nouvelles instances
    pr->setProperty ("zoom", prefs().getIntValue ("zoom", 100));
    zoom = juce::jlimit (60, 200, prefs().getIntValue ("zoom", 100));
    auto opts = WBC::Options{}
        .withBackend (WBC::Options::Backend::webview2)
        .withWinWebView2Options (WBC::Options::WinWebView2{}.withUserDataFolder (juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile (juce::String ("RoomLabs_SiflorDSR"))).withStatusBarDisabled())
        .withNativeIntegrationEnabled()
        .withInitialisationData ("prefs", juce::var (pr))
        .withInitialisationData ("product", kProduct)
        .withInitialisationData ("presets", presetList())
        .withInitialisationData ("version", RL_VERSION_STRING)
        .withResourceProvider ([this] (const juce::String& u) { return serve (u); })
        .withNativeFunction ("getState", [this] (const juce::Array<juce::var>&, WBC::NativeFunctionCompletion done) { done (stateForUi()); })
        .withNativeFunction ("setParam", [this] (const juce::Array<juce::var>& a, WBC::NativeFunctionCompletion done) { if (a.size() >= 2) setParamFromUi (a[0].toString(), (float) (double) a[1]); done ({}); })
        .withNativeFunction ("gesture", [this] (const juce::Array<juce::var>& a, WBC::NativeFunctionCompletion done)
        {
            if (a.size() >= 2) if (auto* prm = proc.state.getParameter (a[0].toString()))
            {
                const auto id = a[0].toString();
                if ((bool) a[1] && ! inGesture.count (id)) { inGesture.insert (id); prm->beginChangeGesture(); }
                else if (! (bool) a[1] && inGesture.count (id)) { inGesture.erase (id); prm->endChangeGesture(); }
            }
            done ({});
        })
        .withNativeFunction ("setPref", [this] (const juce::Array<juce::var>& a, WBC::NativeFunctionCompletion done)
        {
            if (a.size() >= 2)
            {
                prefs().setValue (a[0].toString(), a[1]); prefs().saveIfNeeded();
                if (a[0].toString() == "zoom") { zoom = juce::jlimit (60, 200, (int) a[1]); applySize(); }
            }
            done ({});
        })
        .withNativeFunction ("setUi", [this] (const juce::Array<juce::var>& a, WBC::NativeFunctionCompletion done) { proc.ui = a[0]; done ({}); })
        .withNativeFunction ("loadPreset", [this] (const juce::Array<juce::var>& a, WBC::NativeFunctionCompletion done) { proc.loadPreset ((int) a[0]); done (proc.currentPreset); })
        .withNativeFunction ("openUrl", [] (const juce::Array<juce::var>& a, WBC::NativeFunctionCompletion done)
        { const auto u = a[0].toString(); if (u.startsWith ("https://")) juce::URL (u).launchInDefaultBrowser(); done ({}); })
        .withNativeFunction ("scanReset", [this] (const juce::Array<juce::var>&, WBC::NativeFunctionCompletion done) { proc.engine.scanReset(); proc.engine.meter.suggestConf.store (0); done ({}); })
        .withNativeFunction ("license", [this] (const juce::Array<juce::var>&, WBC::NativeFunctionCompletion done) { done (proc.license.status()); })
        .withNativeFunction ("licensePanel", [this] (const juce::Array<juce::var>&, WBC::NativeFunctionCompletion done) { proc.license.showPanel (*this); done ({}); });
    web = std::make_unique<WBC> (opts);
    addAndMakeVisible (*web);
    proc.license.onChanged = [this] { if (web) web->emitEventIfBrowserIsVisible ("license", proc.license.status()); };
    setResizable (true, true);
    applySize();
    web->goToURL (WBC::getResourceProviderRoot());
    updateTimer();
}

void SiflorEditor::visibilityChanged() { updateTimer(); }
void SiflorEditor::parentHierarchyChanged() { updateTimer(); }

void SiflorEditor::updateTimer()
{
    if (web && isShowing())
    {
        if (! isTimerRunning()) startTimerHz (25);
    }
    else
    {
        stopTimer();
    }
}

SiflorEditor::~SiflorEditor()
{
    stopTimer(); proc.license.onChanged = nullptr; proc.license.closePanel();
    for (auto& id : inGesture) if (auto* prm = proc.state.getParameter (id)) prm->endChangeGesture();
}

void SiflorEditor::setParamFromUi (const juce::String& id, float value)
{
    auto* prm = dynamic_cast<juce::RangedAudioParameter*> (proc.state.getParameter (id)); if (! prm) return;
    const bool own = ! inGesture.count (id);
    if (own) prm->beginChangeGesture();
    prm->setValueNotifyingHost (prm->convertTo0to1 (value));
    if (own) prm->endChangeGesture();
    sent[id] = prm->convertFrom0to1 (prm->getValue());
}

juce::var SiflorEditor::stateForUi()
{
    auto* o = new juce::DynamicObject(); auto* params = new juce::DynamicObject();
    for (auto* p : proc.getParameters())
        if (auto* r = dynamic_cast<juce::RangedAudioParameter*> (p)) { const float v = r->convertFrom0to1 (r->getValue()); params->setProperty (r->getParameterID(), v); sent[r->getParameterID()] = v; }
    o->setProperty ("params", juce::var (params)); o->setProperty ("ui", proc.ui); o->setProperty ("preset", proc.currentPreset);
    return juce::var (o);
}

void SiflorEditor::timerCallback()
{
    if (! isShowing())
    {
        stopTimer();
        return;
    }

    auto* changed = new juce::DynamicObject();
    for (auto* p : proc.getParameters())
        if (auto* r = dynamic_cast<juce::RangedAudioParameter*> (p))
        {
            const float v = r->convertFrom0to1 (r->getValue()); auto it = sent.find (r->getParameterID());
            if (it == sent.end() || std::abs (it->second - v) > 1e-5f) { sent[r->getParameterID()] = v; changed->setProperty (r->getParameterID(), v); }
        }
    if (! changed->getProperties().isEmpty()) web->emitEventIfBrowserIsVisible ("params", juce::var (changed)); else delete changed;
    // télémétrie : réduction, spectres entrée/sortie (FFT 2048 sur le fil UI), forme d'onde + enveloppe de réduction, zone sifflante détectée
    auto& m = proc.engine.meter; auto* f = new juce::DynamicObject();
    f->setProperty ("gr", m.grDb.load()); f->setProperty ("grPk", m.grPk.exchange (0.f)); f->setProperty ("in", m.in.load()); f->setProperty ("out", m.out.load());
    f->setProperty ("suggest", m.suggestHz.load()); f->setProperty ("conf", m.suggestConf.load());
    const double sr = juce::jmax (8000.0, proc.getSampleRate()); f->setProperty ("sr", sr);
    constexpr int order = 11, N = 1 << order, bins = 96;
    static juce::dsp::FFT fft (order); static juce::dsp::WindowingFunction<float> win (N, juce::dsp::WindowingFunction<float>::hann);
    const int rp = m.ringPos.load (std::memory_order_acquire);
    auto spectrum = [&] (const float* ring)
    {
        std::vector<float> buf ((size_t) N * 2, 0.f);
        for (int i = 0; i < N; ++i) buf[(size_t) i] = ring[(rp - N + i + sf::kRing) & (sf::kRing - 1)];
        win.multiplyWithWindowingTable (buf.data(), N); fft.performFrequencyOnlyForwardTransform (buf.data());
        juce::Array<juce::var> out;
        for (int k = 0; k < bins; ++k)
        {   // échelle log de 1 kHz à 20 kHz (zone utile d'un de-esser), avec un peu de bas pour le contexte
            const double f0 = 200.0 * std::pow (100.0, k / (double) bins), f1 = 200.0 * std::pow (100.0, (k + 1) / (double) bins);
            int a = (int) (f0 / sr * N), b2 = juce::jmax (a + 1, (int) (f1 / sr * N)); float mx = 0;
            for (int j = a; j < b2 && j < N / 2; ++j) mx = juce::jmax (mx, buf[(size_t) j]);
            out.add (juce::Decibels::gainToDecibels (mx * 4.f / N, -100.f));
        }
        return out;
    };
    f->setProperty ("specIn", spectrum (m.ringIn)); f->setProperty ("specOut", spectrum (m.ringOut));
    const int hp = m.histPos.load (std::memory_order_acquire); juce::Array<juce::var> hg, hi, ha;
    for (int i = 0; i < 240; ++i) { const int k = (hp - 240 + i + sf::kHist) % sf::kHist; hg.add (m.histGr[k]); hi.add (m.histIn[k]); ha.add ((int) m.histAtk[k]); }
    f->setProperty ("hGr", hg); f->setProperty ("hIn", hi); f->setProperty ("hAtk", ha);
    web->emitEventIfBrowserIsVisible ("fb", juce::var (f));
}
