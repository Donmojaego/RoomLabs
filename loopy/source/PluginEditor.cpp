#include "PluginEditor.h"
#include <BinaryData.h>

static const char* mimeFor (const juce::String& p)
{
    if (p.endsWith (".html")) return "text/html; charset=utf-8";
    if (p.endsWith (".js")) return "text/javascript; charset=utf-8";
    if (p.endsWith (".webp")) return "image/webp";
    if (p.endsWith (".png")) return "image/png";
    if (p.endsWith (".svg")) return "image/svg+xml";
    return "application/octet-stream";
}

std::optional<juce::WebBrowserComponent::Resource> LoopyEditor::serve (const juce::String& url)
{
    auto path = url.upToFirstOccurrenceOf ("?", false, false);
    if (path == "/" || path.isEmpty()) path = "/index.html";
    const auto name = path.fromLastOccurrenceOf ("/", false, false);
    for (int i = 0; i < BinaryData::namedResourceListSize; ++i)
    {
        if (name != BinaryData::originalFilenames[i]) continue;
        int size = 0; auto* data = BinaryData::getNamedResource (BinaryData::namedResourceList[i], size);
        const bool text = path.endsWith (".html") || path.endsWith (".js");
        const size_t off = text ? 3 : 0;
        std::vector<std::byte> bytes ((size_t) size + off);
        if (text) { bytes[0] = std::byte { 0xEF }; bytes[1] = std::byte { 0xBB }; bytes[2] = std::byte { 0xBF }; }
        std::memcpy (bytes.data() + off, data, (size_t) size);
        return juce::WebBrowserComponent::Resource { std::move (bytes), mimeFor (path) };
    }
    return std::nullopt;
}

juce::PropertiesFile& LoopyEditor::prefs()
{
    if (! props)
    {
        juce::PropertiesFile::Options o; o.applicationName = "LOOPY"; o.folderName = "Room Labs Audio" + juce::File::getSeparatorString() + "LOOPY";
        o.filenameSuffix = "settings"; o.osxLibrarySubFolder = "Application Support";
        props = std::make_unique<juce::PropertiesFile> (o);
    }
    return *props;
}

LoopyEditor::LoopyEditor (LoopyProcessor& p) : AudioProcessorEditor (p), proc (p)
{
    using WBC = juce::WebBrowserComponent;
    auto* pr = new juce::DynamicObject();
    pr->setProperty ("theme", prefs().getValue ("theme", "colore"));
    pr->setProperty ("skin", prefs().getValue ("skin", "prestige"));
    pr->setProperty ("zoom", prefs().getIntValue ("zoom", 100));
    auto opts = WBC::Options{}
        .withBackend (WBC::Options::Backend::webview2)
        .withWinWebView2Options (WBC::Options::WinWebView2{}.withUserDataFolder (juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("RoomLabs_LOOPY")).withStatusBarDisabled())
        .withNativeIntegrationEnabled()
        .withInitialisationData ("prefs", juce::var (pr))
        .withInitialisationData ("version", LOOPY_VERSION_STRING)
        .withResourceProvider ([this] (const juce::String& u) { return serve (u); })
        .withNativeFunction ("getState", [this] (const juce::Array<juce::var>&, WBC::NativeFunctionCompletion done) { done (stateForUi()); })
        .withNativeFunction ("setParam", [this] (const juce::Array<juce::var>& a, WBC::NativeFunctionCompletion done)
        { if (a.size() >= 2) setParamFromUi (a[0].toString(), (float) (double) a[1]); done ({}); })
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
        .withNativeFunction ("loadFamily", [this] (const juce::Array<juce::var>& a, WBC::NativeFunctionCompletion done) { proc.loadFamily (a[0].toString()); done (tracksVar()); })
        .withNativeFunction ("loadLoop", [this] (const juce::Array<juce::var>& a, WBC::NativeFunctionCompletion done) { proc.loadLoop ((int) a[0], a[1].toString()); done (tracksVar()); })
        .withNativeFunction ("stepLoop", [this] (const juce::Array<juce::var>& a, WBC::NativeFunctionCompletion done) { proc.stepLoop ((int) a[0], (int) a[1]); done (tracksVar()); })
        .withNativeFunction ("preview", [this] (const juce::Array<juce::var>& a, WBC::NativeFunctionCompletion done) { proc.setPreview (a.isEmpty() ? juce::String() : a[0].toString()); done ({}); })
        .withNativeFunction ("play", [this] (const juce::Array<juce::var>& a, WBC::NativeFunctionCompletion done) { proc.setPlaying ((bool) a[0]); done ({}); })
        .withNativeFunction ("setPref", [this] (const juce::Array<juce::var>& a, WBC::NativeFunctionCompletion done)
        {
            if (a.size() >= 2) { prefs().setValue (a[0].toString(), a[1]); prefs().saveIfNeeded();
                if (a[0].toString() == "zoom") { const int z = juce::jlimit (60, 160, (int) a[1]); setSize (baseW * z / 100, baseH * z / 100); } }
            done ({});
        })
        .withNativeFunction ("importPack", [this] (const juce::Array<juce::var>& a, WBC::NativeFunctionCompletion done)
        {
            const bool zip = a.size() > 0 && (bool) a[0];
            chooser = std::make_unique<juce::FileChooser> (zip ? "Choisir le pack (.zip)" : "Choisir le dossier du pack", juce::File(), zip ? "*.zip" : "");
            const int flags = juce::FileBrowserComponent::openMode | (zip ? juce::FileBrowserComponent::canSelectFiles : juce::FileBrowserComponent::canSelectDirectories);
            chooser->launchAsync (flags, [this] (const juce::FileChooser& fc)
            {
                auto f = fc.getResult(); if (f == juce::File()) return;
                juce::String err; auto name = proc.library.importPack (f, err);
                auto* o = new juce::DynamicObject(); o->setProperty ("name", name); o->setProperty ("error", err); o->setProperty ("library", proc.library.toVar());
                web->emitEventIfBrowserIsVisible ("imported", juce::var (o));
            });
            done ({});
        })
        .withNativeFunction ("rescan", [this] (const juce::Array<juce::var>&, WBC::NativeFunctionCompletion done) { proc.library.scan(); done (proc.library.toVar()); })
        .withNativeFunction ("openFolder", [this] (const juce::Array<juce::var>&, WBC::NativeFunctionCompletion done) { Library::root().startAsProcess(); done ({}); })
        .withNativeFunction ("openUrl", [] (const juce::Array<juce::var>& a, WBC::NativeFunctionCompletion done)
        { const auto u = a[0].toString(); if (u.startsWith ("https://") || u.startsWith ("http://")) juce::URL (u).launchInDefaultBrowser(); done ({}); })
        .withNativeFunction ("license", [this] (const juce::Array<juce::var>&, WBC::NativeFunctionCompletion done) { done (proc.license.status()); })
        .withNativeFunction ("licensePanel", [this] (const juce::Array<juce::var>&, WBC::NativeFunctionCompletion done) { proc.license.showPanel (*this); done ({}); });
    web = std::make_unique<WBC> (opts);
    addAndMakeVisible (*web);
    proc.license.onChanged = [this] { if (web) web->emitEventIfBrowserIsVisible ("license", proc.license.status()); };
    setResizable (true, true);
    if (auto* c = getConstrainer()) c->setFixedAspectRatio ((double) baseW / baseH);
    const int z = juce::jlimit (60, 160, prefs().getIntValue ("zoom", 100));
    auto maximum = 1.6;
    auto scale = z / 100.0;
    if (const auto* display = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay())
    {
        const auto area = display->userArea;
        const auto fit = juce::jmin (area.getWidth() / double (baseW), area.getHeight() / double (baseH));
        maximum = juce::jmin (maximum, fit);
        scale = juce::jmin (scale, fit, std::sqrt (0.45 * area.getWidth() * area.getHeight() / (baseW * baseH)));
    }
    const auto minimum = juce::jmin (0.6, scale);
    setResizeLimits (int (baseW * minimum), int (baseH * minimum), int (baseW * maximum), int (baseH * maximum));
    setSize (int (baseW * scale), int (baseH * scale));
    web->goToURL (WBC::getResourceProviderRoot());
    updateTimer();
}

void LoopyEditor::visibilityChanged() { updateTimer(); }
void LoopyEditor::parentHierarchyChanged() { updateTimer(); }

void LoopyEditor::updateTimer()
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

LoopyEditor::~LoopyEditor()
{
    stopTimer(); proc.license.onChanged = nullptr; proc.license.closePanel();
    for (auto& id : inGesture) if (auto* prm = proc.state.getParameter (id)) prm->endChangeGesture();
    proc.setPreview ({});
}

void LoopyEditor::setParamFromUi (const juce::String& id, float value)
{
    auto* prm = dynamic_cast<juce::RangedAudioParameter*> (proc.state.getParameter (id)); if (! prm) return;
    const bool own = ! inGesture.count (id);
    if (own) prm->beginChangeGesture();
    prm->setValueNotifyingHost (prm->convertTo0to1 (value));
    if (own) prm->endChangeGesture();
    sent[id] = prm->convertFrom0to1 (prm->getValue());
}

juce::var LoopyEditor::tracksVar() const
{
    juce::Array<juce::var> a; for (int t = 0; t < 5; ++t) a.add (proc.trackLoop (t)); return a;
}

juce::var LoopyEditor::stateForUi() const
{
    auto* o = new juce::DynamicObject(); auto* params = new juce::DynamicObject();
    for (auto* p : proc.getParameters())
        if (auto* r = dynamic_cast<juce::RangedAudioParameter*> (p)) params->setProperty (r->getParameterID(), r->convertFrom0to1 (r->getValue()));
    o->setProperty ("params", juce::var (params)); o->setProperty ("tracks", tracksVar()); o->setProperty ("library", proc.library.toVar());
    o->setProperty ("version", LOOPY_VERSION_STRING); o->setProperty ("native", true);
    return juce::var (o);
}

void LoopyEditor::timerCallback()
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
    juce::var cv (changed);
    if (! changed->getProperties().isEmpty()) web->emitEventIfBrowserIsVisible ("params", cv);
    const auto tj = juce::JSON::toString (tracksVar(), true);
    if (tj != lastTracks) { lastTracks = tj; web->emitEventIfBrowserIsVisible ("tracks", tracksVar()); }
    auto& m = proc.engine.meter;
    auto* f = new juce::DynamicObject();
    juce::Array<juce::var> lv, ld, gt; for (int t = 0; t < 5; ++t) { lv.add (m.lvl[(size_t) t].load()); ld.add (proc.isLoading (t)); gt.add (m.gate[(size_t) t].load()); }
    f->setProperty ("lvl", lv); f->setProperty ("gate", gt); f->setProperty ("loading", ld); f->setProperty ("outL", m.outL.load()); f->setProperty ("outR", m.outR.load());
    f->setProperty ("beat", m.beat.load()); f->setProperty ("running", m.running.load()); f->setProperty ("bpm", proc.currentBpm());
    f->setProperty ("host", proc.hostIsPlaying()); f->setProperty ("play", proc.internalPlaying()); f->setProperty ("preview", proc.previewLoop());
    web->emitEventIfBrowserIsVisible ("fb", juce::var (f));
}
