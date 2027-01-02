#include "PluginEditor.h"
#include <BinaryData.h>
#include "engine/Presets.h"

static const char* kProduct = "LA BICRAVE";

static const char* mimeFor (const juce::String& p)
{
    if (p.endsWith (".html")) return "text/html; charset=utf-8";
    if (p.endsWith (".js")) return "text/javascript; charset=utf-8";
    if (p.endsWith (".json")) return "application/json; charset=utf-8";
    if (p.endsWith (".webp")) return "image/webp";
    if (p.endsWith (".png")) return "image/png";
    if (p.endsWith (".svg")) return "image/svg+xml";
    if (p.endsWith (".jpg")) return "image/jpeg";
    return "application/octet-stream";
}

static juce::var presetList()
{
    juce::Array<juce::var> a;
    for (int i = 0; i < bc::kNumPresets; ++i) { auto* o = new juce::DynamicObject(); o->setProperty ("fam", juce::String::fromUTF8 (bc::kPresets[i].family)); o->setProperty ("cat", juce::String::fromUTF8 (bc::kPresets[i].category)); o->setProperty ("name", juce::String::fromUTF8 (bc::kPresets[i].name)); a.add (juce::var (o)); }
    return a;
}

std::optional<juce::WebBrowserComponent::Resource> BicraveEditor::serve (const juce::String& url)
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

juce::PropertiesFile& BicraveEditor::prefs()
{
    if (! props)
    {
        juce::PropertiesFile::Options o; o.applicationName = kProduct; o.folderName = juce::String ("Room Labs Audio") + juce::File::getSeparatorString() + kProduct;
        o.filenameSuffix = "settings"; o.osxLibrarySubFolder = "Application Support";
        props = std::make_unique<juce::PropertiesFile> (o);
    }
    return *props;
}

void BicraveEditor::applySize()
{
    if (auto* c = getConstrainer()) c->setFixedAspectRatio ((double) baseW / baseH);
    auto maximum = 2.0;
    auto scale = zoom / 100.0;
    if (const auto* display = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay())
    {
        const auto area = display->userArea;
        const auto fit = juce::jmin (area.getWidth() / double (baseW), area.getHeight() / double (baseH));
        maximum = juce::jmin (maximum, fit);
        scale = juce::jmin (scale, fit, std::sqrt (0.45 * area.getWidth() * area.getHeight() / (baseW * baseH)));
    }
    const auto minimum = juce::jmin (0.5, scale);
    setResizeLimits (int (baseW * minimum), int (baseH * minimum), int (baseW * maximum), int (baseH * maximum));
    setSize (int (baseW * scale), int (baseH * scale));
}

BicraveEditor::BicraveEditor (BicraveProcessor& p) : AudioProcessorEditor (p), proc (p)
{
    using WBC = juce::WebBrowserComponent;
    auto* pr = new juce::DynamicObject();
    pr->setProperty ("layout", prefs().getValue ("layout", ""));        // layout par défaut des nouvelles instances
    zoom = juce::jlimit (50, 200, prefs().getIntValue ("zoom", defaultZoom));
    pr->setProperty ("zoom", zoom);
    setOpaque (true);
    auto opts = WBC::Options{}
        .withBackend (WBC::Options::Backend::webview2)
        .withWinWebView2Options (WBC::Options::WinWebView2{}.withUserDataFolder (juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile (juce::String ("RoomLabs_LaBicrave"))).withStatusBarDisabled())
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
                if (a[0].toString() == "zoom") { zoom = juce::jlimit (50, 200, (int) a[1]); applySize(); }
            }
            done ({});
        })
        .withNativeFunction ("setUi", [this] (const juce::Array<juce::var>& a, WBC::NativeFunctionCompletion done) { proc.ui = a[0]; done ({}); })
        .withNativeFunction ("loadPreset", [this] (const juce::Array<juce::var>& a, WBC::NativeFunctionCompletion done) { proc.loadPreset ((int) a[0]); done (proc.currentPreset); })
        .withNativeFunction ("openUrl", [] (const juce::Array<juce::var>& a, WBC::NativeFunctionCompletion done)
        { const auto u = a[0].toString(); if (u.startsWith ("https://")) juce::URL (u).launchInDefaultBrowser(); done ({}); })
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

void BicraveEditor::visibilityChanged() { updateTimer(); }
void BicraveEditor::parentHierarchyChanged() { updateTimer(); }

void BicraveEditor::updateTimer()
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

BicraveEditor::~BicraveEditor()
{
    stopTimer(); proc.license.onChanged = nullptr; proc.license.closePanel();
    for (auto& id : inGesture) if (auto* prm = proc.state.getParameter (id)) prm->endChangeGesture();
}

void BicraveEditor::setParamFromUi (const juce::String& id, float value)
{
    auto* prm = dynamic_cast<juce::RangedAudioParameter*> (proc.state.getParameter (id)); if (! prm) return;
    const bool own = ! inGesture.count (id);
    if (own) prm->beginChangeGesture();
    prm->setValueNotifyingHost (prm->convertTo0to1 (value));
    if (own) prm->endChangeGesture();
    sent[id] = prm->convertFrom0to1 (prm->getValue());
}

juce::var BicraveEditor::stateForUi()
{
    auto* o = new juce::DynamicObject(); auto* params = new juce::DynamicObject();
    for (auto* p : proc.getParameters())
        if (auto* r = dynamic_cast<juce::RangedAudioParameter*> (p)) { const float v = r->convertFrom0to1 (r->getValue()); params->setProperty (r->getParameterID(), v); sent[r->getParameterID()] = v; }
    o->setProperty ("params", juce::var (params)); o->setProperty ("ui", proc.ui); o->setProperty ("preset", proc.currentPreset); o->setProperty ("family", proc.family.load());
    return juce::var (o);
}

void BicraveEditor::timerCallback()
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
    // télémétrie : niveau, enveloppe, voix actives, famille / preset (l'animation des sachets en dépend)
    auto& m = proc.engine.meter; auto* f = new juce::DynamicObject();
    f->setProperty ("level", m.level.load()); f->setProperty ("env", m.env.load()); f->setProperty ("notes", m.notes.load());
    f->setProperty ("family", proc.family.load()); f->setProperty ("preset", proc.currentPreset);
    web->emitEventIfBrowserIsVisible ("fb", juce::var (f));
}
