#include "PluginEditor.h"
#include <BinaryData.h>
#include "engine/Presets.h"

static const char* kProduct = "BURGER TRONIC";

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
    for (int i = 0; i < bt::kNumPresets; ++i) { auto* o = new juce::DynamicObject(); o->setProperty ("cat", juce::String::fromUTF8 (bt::kPresets[i].category)); o->setProperty ("name", juce::String::fromUTF8 (bt::kPresets[i].name)); a.add (juce::var (o)); }
    return a;
}

std::optional<juce::WebBrowserComponent::Resource> BurgerEditor::serve (const juce::String& url)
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

juce::PropertiesFile& BurgerEditor::prefs()
{
    if (! props)
    {
        juce::PropertiesFile::Options o; o.applicationName = kProduct; o.folderName = juce::String ("Room Labs Audio") + juce::File::getSeparatorString() + kProduct;
        o.filenameSuffix = "settings"; o.osxLibrarySubFolder = "Application Support";
        props = std::make_unique<juce::PropertiesFile> (o);
    }
    return *props;
}

void BurgerEditor::applySize()
{   // première ouverture : jamais plus de 45 % de la surface de l'écran ; ratio fixe, coin redimensionnable, zoom mémorisé
    const int bw = open ? openW : closedW, bh = open ? openH : closedH;
    if (auto* d = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay())
    {
        const auto a = d->userArea;
        while (zoom > 60 && (double) bw * bh * zoom * zoom / 10000.0 > 0.45 * a.getWidth() * a.getHeight()) zoom -= 5;
        while (zoom > 60 && (bh * zoom / 100 > a.getHeight() || bw * zoom / 100 > a.getWidth())) zoom -= 5;
    }
    sizing = true;
    setResizeLimits (bw * 6 / 10, bh * 6 / 10, bw * 2, bh * 2);
    if (auto* c = getConstrainer()) c->setFixedAspectRatio ((double) bw / bh);
    setSize (bw * zoom / 100, bh * zoom / 100);
    sizing = false;
}

void BurgerEditor::resized()
{
    if (web) web->setBounds (getLocalBounds());
    if (! sizing && getWidth() > 0)
    {   // redimensionnement par le coin : on retient le zoom (pas de boucle de redimensionnement)
        const int z = juce::jlimit (60, 200, juce::roundToInt (100.0 * getWidth() / (open ? openW : closedW)));
        if (z != zoom) { zoom = z; prefs().setValue ("zoom", zoom); }
    }
}

BurgerEditor::BurgerEditor (BurgerProcessor& p) : AudioProcessorEditor (p), proc (p)
{
    using WBC = juce::WebBrowserComponent;
    zoom = juce::jlimit (60, 200, prefs().getIntValue ("zoom", 100));
    open = proc.ui.isObject() && (bool) proc.ui.getProperty ("open", false);
    auto* pr = new juce::DynamicObject();
    pr->setProperty ("zoom", zoom); pr->setProperty ("motion", prefs().getValue ("motion", "fluide")); pr->setProperty ("favs", prefs().getValue ("favs", ""));
    auto opts = WBC::Options{}
        .withBackend (WBC::Options::Backend::webview2)
        .withWinWebView2Options (WBC::Options::WinWebView2{}.withUserDataFolder (juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile (juce::String ("RoomLabs_BurgerTronic"))).withStatusBarDisabled())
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
        .withNativeFunction ("setMode", [this] (const juce::Array<juce::var>& a, WBC::NativeFunctionCompletion done)
        {   // vue ouverte / fermée : seule la taille de la fenêtre change, jamais le son
            const bool o = a.size() > 0 && (bool) a[0];
            if (o != open) { open = o; if (auto* obj = proc.ui.getDynamicObject()) obj->setProperty ("open", open); applySize(); }
            done (open);
        })
        .withNativeFunction ("setUi", [this] (const juce::Array<juce::var>& a, WBC::NativeFunctionCompletion done) { if (a.size() > 0 && a[0].isObject()) proc.ui = a[0]; done ({}); })
        .withNativeFunction ("loadPreset", [this] (const juce::Array<juce::var>& a, WBC::NativeFunctionCompletion done) { proc.loadPreset ((int) a[0]); done (proc.currentPreset); })
        .withNativeFunction ("loadLayer", [this] (const juce::Array<juce::var>& a, WBC::NativeFunctionCompletion done) { if (a.size() >= 2) proc.loadLayerFromPreset ((int) a[0], (int) a[1]); done ({}); })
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
    startTimerHz (25);
}

BurgerEditor::~BurgerEditor()
{
    stopTimer(); proc.license.onChanged = nullptr; proc.license.closePanel();
    for (auto& id : inGesture) if (auto* prm = proc.state.getParameter (id)) prm->endChangeGesture();
}

void BurgerEditor::setParamFromUi (const juce::String& id, float value)
{
    auto* prm = dynamic_cast<juce::RangedAudioParameter*> (proc.state.getParameter (id)); if (! prm) return;
    const bool own = ! inGesture.count (id);
    if (own) prm->beginChangeGesture();
    prm->setValueNotifyingHost (prm->convertTo0to1 (value));
    if (own) prm->endChangeGesture();
    sent[id] = prm->convertFrom0to1 (prm->getValue());
}

juce::var BurgerEditor::stateForUi()
{
    auto* o = new juce::DynamicObject(); auto* params = new juce::DynamicObject();
    for (auto* p : proc.getParameters())
        if (auto* r = dynamic_cast<juce::RangedAudioParameter*> (p)) { const float v = r->convertFrom0to1 (r->getValue()); params->setProperty (r->getParameterID(), v); sent[r->getParameterID()] = v; }
    o->setProperty ("params", juce::var (params)); o->setProperty ("ui", proc.ui); o->setProperty ("preset", proc.currentPreset); o->setProperty ("open", open);
    return juce::var (o);
}

void BurgerEditor::timerCallback()
{   // fenêtre cachée ou réduite (FL Studio garde l'éditeur ouvert en arrière-plan) : aucun travail, l'audio continue normalement
    if (! isShowing()) { wasShowing = false; return; }
    if (! wasShowing) { wasShowing = true; lastFbQuiet = false; }   // retour à l'écran : un état complet est renvoyé
    auto* changed = new juce::DynamicObject();
    for (auto* p : proc.getParameters())
        if (auto* r = dynamic_cast<juce::RangedAudioParameter*> (p))
        {
            const float v = r->convertFrom0to1 (r->getValue()); auto it = sent.find (r->getParameterID());
            if (it == sent.end() || std::abs (it->second - v) > 1e-5f) { sent[r->getParameterID()] = v; changed->setProperty (r->getParameterID(), v); }
        }
    if (! changed->getProperties().isEmpty()) web->emitEventIfBrowserIsVisible ("params", juce::var (changed)); else delete changed;
    // télémétrie pour l'écran, les vumètres et les voyants de couches (lecture seule, sans verrou)
    auto& m = proc.engine.meter;
    const bool byp = proc.bypassed.load();
    const bool quiet = byp || (m.idle.load() && m.notes.load() == 0);
    if (quiet && lastFbQuiet && byp == lastBypass) return;   // rien ne bouge : on n'envoie rien, l'interface peut dormir
    lastFbQuiet = quiet; lastBypass = byp;
    auto* f = new juce::DynamicObject();
    f->setProperty ("bypass", byp); f->setProperty ("idle", quiet);
    f->setProperty ("level", m.level.load()); f->setProperty ("notes", m.notes.load()); f->setProperty ("duck", m.duck.load()); f->setProperty ("lfo", m.lfo.load());
    f->setProperty ("owner", m.stutterOwner.load()); f->setProperty ("preset", proc.currentPreset);
    juce::Array<juce::var> lv; for (auto& x : m.layerLevel) lv.add (x.load()); f->setProperty ("layers", lv);
    juce::Array<juce::var> sc; for (auto& x : m.scope) sc.add (x.load()); f->setProperty ("scope", sc);
    web->emitEventIfBrowserIsVisible ("fb", juce::var (f));
}
