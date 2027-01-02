#include "PluginEditor.h"
#include <BinaryData.h>

static const char* mimeFor (const juce::String& p)
{
    if (p.endsWith (".html")) return "text/html; charset=utf-8";
    if (p.endsWith (".js")) return "text/javascript; charset=utf-8";
    if (p.endsWith (".webp")) return "image/webp";
    if (p.endsWith (".png")) return "image/png";
    return "application/octet-stream";
}

std::optional<juce::WebBrowserComponent::Resource> Eq7Editor::serve (const juce::String& url)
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

juce::PropertiesFile& Eq7Editor::prefs()
{
    if (! props)
    {
        juce::PropertiesFile::Options o; o.applicationName = "EQ7"; o.folderName = "Room Labs Audio" + juce::File::getSeparatorString() + "EQ7";
        o.filenameSuffix = "settings"; o.osxLibrarySubFolder = "Application Support";
        props = std::make_unique<juce::PropertiesFile> (o);
    }
    return *props;
}

juce::File Eq7Editor::presetDir() const
{
    auto d = juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("Room Labs Audio").getChildFile ("EQ7").getChildFile ("Presets");
    d.createDirectory(); return d;
}

void Eq7Editor::applySize()
{
    const int w = rackView ? rackW : fullW, h = rackView ? rackH : fullH;
    if (auto* c = getConstrainer()) c->setFixedAspectRatio ((double) w / h);
    auto maximum = 2.0;
    auto scale = zoom / 100.0;
    if (const auto* display = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay())
    {
        const auto area = display->userArea;
        const auto fit = juce::jmin (area.getWidth() / double (w), area.getHeight() / double (h));
        maximum = juce::jmin (maximum, fit);
        scale = juce::jmin (scale, fit, std::sqrt (0.45 * area.getWidth() * area.getHeight() / (w * h)));
    }
    const auto minimum = juce::jmin (0.6, scale);
    setResizeLimits (int (w * minimum), int (h * minimum), int (w * maximum), int (h * maximum));
    setSize (int (w * scale), int (h * scale));
}

Eq7Editor::Eq7Editor (Eq7Processor& p) : AudioProcessorEditor (p), proc (p)
{
    using WBC = juce::WebBrowserComponent;
    auto* pr = new juce::DynamicObject();
    pr->setProperty ("design", prefs().getValue ("design", "multicolor"));   // valeur par défaut des nouvelles instances
    pr->setProperty ("zoom", prefs().getIntValue ("zoom", 100));
    zoom = juce::jlimit (60, 200, prefs().getIntValue ("zoom", 100));
    rackView = (bool) proc.ui.getProperty ("rack", false);
    auto opts = WBC::Options{}
        .withBackend (WBC::Options::Backend::webview2)
        .withWinWebView2Options (WBC::Options::WinWebView2{}.withUserDataFolder (juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("RoomLabs_EQ7")).withStatusBarDisabled())
        .withNativeIntegrationEnabled()
        .withInitialisationData ("prefs", juce::var (pr))
        .withInitialisationData ("version", EQ7_VERSION_STRING)
        .withResourceProvider ([this] (const juce::String& u) { return serve (u); })
        .withNativeFunction ("getState", [this] (const juce::Array<juce::var>&, WBC::NativeFunctionCompletion done) { done (stateForUi()); })
        .withNativeFunction ("setParam", [this] (const juce::Array<juce::var>& a, WBC::NativeFunctionCompletion done) { if (a.size() >= 2) setParamFromUi (a[0].toString(), (float) (double) a[1]); done ({}); })
        .withNativeFunction ("setParams", [this] (const juce::Array<juce::var>& a, WBC::NativeFunctionCompletion done)
        {   // plusieurs paramètres d'un coup (preset, A/B, annuler…)
            if (auto* o = a[0].getDynamicObject()) for (auto& kv : o->getProperties()) setParamFromUi (kv.name.toString(), (float) (double) kv.value);
            done ({});
        })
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
                if (a[0].toString() == "fft") { fftOrder = juce::jlimit (11, 13, (int) a[1]); fft.reset(); }
            }
            done ({});
        })
        .withNativeFunction ("setUi", [this] (const juce::Array<juce::var>& a, WBC::NativeFunctionCompletion done)
        {   // état d'interface sauvé dans le projet (design, vue rack, A/B) — pas un paramètre audio
            proc.ui = a[0];
            const bool r = (bool) a[0].getProperty ("rack", false);
            if (r != rackView) { rackView = r; applySize(); }
            done ({});
        })
        .withNativeFunction ("listPresets", [this] (const juce::Array<juce::var>&, WBC::NativeFunctionCompletion done)
        {
            juce::StringArray sa; for (auto& f : presetDir().findChildFiles (juce::File::findFiles, false, "*.eq7.json")) sa.add (f.getFileName().upToFirstOccurrenceOf (".eq7.json", false, true));
            sa.sortNatural(); juce::Array<juce::var> names; for (auto& n : sa) names.add (n); done (names);
        })
        .withNativeFunction ("savePreset", [this] (const juce::Array<juce::var>& a, WBC::NativeFunctionCompletion done)
        {
            const auto name = juce::File::createLegalFileName (a[0].toString()).trim();
            if (name.isNotEmpty()) presetDir().getChildFile (name + ".eq7.json").replaceWithText (juce::JSON::toString (a[1]));
            done (name);
        })
        .withNativeFunction ("loadPreset", [this] (const juce::Array<juce::var>& a, WBC::NativeFunctionCompletion done)
        { done (juce::JSON::parse (presetDir().getChildFile (juce::File::createLegalFileName (a[0].toString()) + ".eq7.json"))); })
        .withNativeFunction ("deletePreset", [this] (const juce::Array<juce::var>& a, WBC::NativeFunctionCompletion done)
        { presetDir().getChildFile (juce::File::createLegalFileName (a[0].toString()) + ".eq7.json").deleteFile(); done ({}); })
        .withNativeFunction ("openPresetFolder", [this] (const juce::Array<juce::var>&, WBC::NativeFunctionCompletion done) { presetDir().startAsProcess(); done ({}); })
        .withNativeFunction ("openUrl", [] (const juce::Array<juce::var>& a, WBC::NativeFunctionCompletion done)
        { const auto u = a[0].toString(); if (u.startsWith ("https://")) juce::URL (u).launchInDefaultBrowser(); done ({}); })
        .withNativeFunction ("license", [this] (const juce::Array<juce::var>&, WBC::NativeFunctionCompletion done) { done (proc.license.status()); })
        .withNativeFunction ("licensePanel", [this] (const juce::Array<juce::var>&, WBC::NativeFunctionCompletion done) { proc.license.showPanel (*this); done ({}); });
    web = std::make_unique<WBC> (opts);
    addAndMakeVisible (*web);
    proc.license.onChanged = [this] { if (web) web->emitEventIfBrowserIsVisible ("license", proc.license.status()); };
    fftOrder = juce::jlimit (11, 13, prefs().getIntValue ("fft", 12));
    setResizable (true, true);
    applySize();
    web->goToURL (WBC::getResourceProviderRoot());
    updateTimer();
}

Eq7Editor::~Eq7Editor()
{
    stopTimer(); proc.license.onChanged = nullptr; proc.license.closePanel();
    for (auto& id : inGesture) if (auto* prm = proc.state.getParameter (id)) prm->endChangeGesture();
}

void Eq7Editor::setParamFromUi (const juce::String& id, float value)
{
    auto* prm = dynamic_cast<juce::RangedAudioParameter*> (proc.state.getParameter (id)); if (! prm) return;
    const bool own = ! inGesture.count (id);
    if (own) prm->beginChangeGesture();
    prm->setValueNotifyingHost (prm->convertTo0to1 (value));
    if (own) prm->endChangeGesture();
    sent[id] = prm->convertFrom0to1 (prm->getValue());
}

juce::var Eq7Editor::stateForUi()
{
    auto* o = new juce::DynamicObject(); auto* params = new juce::DynamicObject();
    for (auto* p : proc.getParameters())
        if (auto* r = dynamic_cast<juce::RangedAudioParameter*> (p)) { const float v = r->convertFrom0to1 (r->getValue()); params->setProperty (r->getParameterID(), v); sent[r->getParameterID()] = v; }
    o->setProperty ("params", juce::var (params)); o->setProperty ("ui", proc.ui); o->setProperty ("rate", proc.rate()); o->setProperty ("version", EQ7_VERSION_STRING);
    return juce::var (o);
}

// spectre : FFT fenêtrée sur les derniers échantillons, ramené à 240 points log (20 Hz – 20 kHz), en dB
juce::var Eq7Editor::spectrum (const std::array<float, eq7::Scope::N>& src, int w)
{
    const int N = 1 << fftOrder;
    if (! fft || (int) window.size() != N)
    {
        fft = std::make_unique<juce::dsp::FFT> (fftOrder); fftBuf.assign ((size_t) N * 2, 0.f); window.resize ((size_t) N);
        for (int i = 0; i < N; ++i) window[(size_t) i] = 0.5f - 0.5f * std::cos (2 * juce::MathConstants<float>::pi * i / (N - 1));
    }
    std::fill (fftBuf.begin(), fftBuf.end(), 0.f);
    for (int i = 0; i < N; ++i) fftBuf[(size_t) i] = src[(size_t) ((w - N + i + eq7::Scope::N) & (eq7::Scope::N - 1))] * window[(size_t) i];
    fft->performFrequencyOnlyForwardTransform (fftBuf.data(), true);
    const double sr = proc.rate(); juce::Array<juce::var> out; const int P = 240;
    for (int k = 0; k < P; ++k)
    {
        const double f0 = 20 * std::pow (1000.0, (double) k / P), f1 = 20 * std::pow (1000.0, (double) (k + 1) / P);
        int b0 = (int) (f0 / sr * N), b1 = std::max (b0 + 1, (int) (f1 / sr * N)); b1 = std::min (b1, N / 2);
        float m = 0; for (int b = b0; b < b1; ++b) m = std::max (m, fftBuf[(size_t) b]);
        out.add (juce::roundToInt (juce::Decibels::gainToDecibels (m * 4.f / N, -120.f) * 10) / 10.0);
    }
    return out;
}

void Eq7Editor::visibilityChanged() { updateTimer(); }
void Eq7Editor::parentHierarchyChanged() { updateTimer(); }

void Eq7Editor::updateTimer()
{
    if (web && isShowing())
    {
        if (! isTimerRunning()) startTimerHz (30);
    }
    else
    {
        stopTimer();
    }
}

void Eq7Editor::timerCallback()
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
    auto& sc = proc.engine.scope; const int w = sc.w.load (std::memory_order_acquire);
    auto* f = new juce::DynamicObject();
    f->setProperty ("pre", spectrum (sc.pre, w)); f->setProperty ("post", spectrum (sc.post, w));
    f->setProperty ("pl", proc.engine.meter.peakL.load()); f->setProperty ("pr", proc.engine.meter.peakR.load()); f->setProperty ("auto", proc.engine.meter.autoDb.load());
    juce::Array<juce::var> dyn; for (auto& d : proc.engine.meter.dynDb) dyn.add (d.load()); f->setProperty ("dyn", dyn);
    web->emitEventIfBrowserIsVisible ("fb", juce::var (f));
}
