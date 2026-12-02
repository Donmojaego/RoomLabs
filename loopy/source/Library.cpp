#include "Library.h"

static const char* kRoles[5] = { "drums", "top", "bass", "perc", "instru" };

juce::File Library::root()
{
   #if JUCE_WINDOWS
    auto d = juce::File::getSpecialLocation (juce::File::commonApplicationDataDirectory).getChildFile ("Room Labs Audio").getChildFile ("LOOPY").getChildFile ("Library");
    if (! d.isDirectory() && ! d.createDirectory())   // ProgramData non accessible : dossier de l'utilisateur
        d = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory).getChildFile ("Room Labs Audio").getChildFile ("LOOPY").getChildFile ("Library");
   #else
    auto d = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory).getChildFile ("Application Support").getChildFile ("Room Labs Audio").getChildFile ("LOOPY").getChildFile ("Library");
   #endif
    d.createDirectory();
    return d;
}

juce::Array<juce::File> Library::roots()
{
    juce::Array<juce::File> r { root() };
   #if JUCE_MAC
    auto sys = juce::File ("/Library/Application Support/Room Labs Audio/LOOPY/Library");
    if (sys.isDirectory()) r.add (sys);
   #endif
    return r;
}

void Library::scan()
{
    std::map<juce::String, LoopInfo> L; std::map<juce::String, juce::StringArray> F;
    juce::Array<juce::var> packs, fams, lps;
    juce::StringArray seen;
    for (auto& base : roots()) for (auto& dir : base.findChildFiles (juce::File::findDirectories, false))
    {
        if (seen.contains (dir.getFileName())) continue;   // un pack importé remplace celui de l'installeur
        seen.add (dir.getFileName());
        auto jf = dir.getChildFile ("library.json"); if (! jf.existsAsFile()) continue;
        auto j = juce::JSON::parse (jf); if (! j.isObject()) continue;
        const auto pack = dir.getFileName();
        std::map<juce::String, int> famRoot;
        int nLoops = 0;
        if (auto* fa = j["families"].getArray())
            for (auto& f : *fa)
            {
                auto* o = new juce::DynamicObject(); const auto fid = pack + "/" + f["id"].toString();
                o->setProperty ("id", fid); o->setProperty ("name", f["id"]); o->setProperty ("pack", pack);
                for (auto k : { "bpm", "keyName", "scale", "style", "bars", "keySource" }) o->setProperty (k, f[k]);
                o->setProperty ("root", f["root"].isVoid() ? juce::var() : f["root"]);
                famRoot[fid] = f["root"].isVoid() ? -1 : (int) f["root"];
                fams.add (juce::var (o));
            }
        if (auto* la = j["loops"].getArray())
            for (auto& l : *la)
            {
                LoopInfo li; li.id = pack + "/" + l["id"].toString(); li.family = pack + "/" + l["family"].toString(); li.role = l["role"].toString();
                li.file = dir.getChildFile (l["file"].toString()).getFullPathName(); li.pack = pack; li.bpm = (double) l["bpm"]; li.bars = (int) l["bars"];
                li.familyRoot = famRoot.count (li.family) ? famRoot[li.family] : -1;
                L[li.id] = li; ++nLoops;
                auto* o = new juce::DynamicObject();
                o->setProperty ("id", li.id); o->setProperty ("family", li.family); o->setProperty ("role", li.role); o->setProperty ("bpm", li.bpm);
                o->setProperty ("bars", li.bars); o->setProperty ("wave", l["wave"]); o->setProperty ("rms", l["rmsDb"]); o->setProperty ("suggestShift", l["suggestShift"]);
                lps.add (juce::var (o));
            }
        auto* p = new juce::DynamicObject(); p->setProperty ("name", j["name"].toString().isNotEmpty() ? j["name"].toString() : pack); p->setProperty ("folder", pack);
        p->setProperty ("loops", nLoops); p->setProperty ("path", dir.getFullPathName()); packs.add (juce::var (p));
    }
    for (auto& [id, li] : L) F[li.family].add (id);
    for (auto& [fid, arr] : F)
    {   // ordre des rôles
        juce::StringArray sorted;
        for (auto* r : kRoles) for (auto& id : arr) if (L[id].role == r) sorted.add (id);
        arr = sorted;
    }
    auto* o = new juce::DynamicObject(); o->setProperty ("packs", packs); o->setProperty ("families", fams); o->setProperty ("loops", lps);
    o->setProperty ("root", root().getFullPathName());
    std::lock_guard<std::mutex> lk (m); loops = std::move (L); families = std::move (F); uiJson = juce::var (o);
}

bool Library::find (const juce::String& id, LoopInfo& out) const
{
    std::lock_guard<std::mutex> l (m); auto it = loops.find (id); if (it == loops.end()) return false; out = it->second; return true;
}

juce::StringArray Library::familyLoops (const juce::String& fid) const
{
    std::lock_guard<std::mutex> l (m); auto it = families.find (fid); return it == families.end() ? juce::StringArray() : it->second;
}

bool Library::decode (const LoopInfo& li, loopy::Audio& out, double& rate)
{
    {
        std::lock_guard<std::mutex> l (m);
        auto it = cache.find (li.id); if (it != cache.end()) { out = it->second.first; rate = it->second.second; return true; }
    }
    juce::AudioFormatManager fm; fm.registerBasicFormats();
    std::unique_ptr<juce::AudioFormatReader> r (fm.createReaderFor (juce::File (li.file)));
    if (! r) return false;
    const int n = (int) juce::jmin<juce::int64> (r->lengthInSamples, (juce::int64) r->sampleRate * 120);
    juce::AudioBuffer<float> b (2, n); b.clear();
    r->read (&b, 0, n, 0, true, true);
    if (r->numChannels == 1) b.copyFrom (1, 0, b, 0, 0, n);
    out.l.assign (b.getReadPointer (0), b.getReadPointer (0) + n); out.r.assign (b.getReadPointer (1), b.getReadPointer (1) + n); rate = r->sampleRate;
    // longueur exacte : mesures entières au tempo de la boucle
    const int exact = loopy::loopLengthSamples (li.bars, li.bpm, rate);
    out.l.resize ((size_t) exact, 0.f); out.r.resize ((size_t) exact, 0.f);
    std::lock_guard<std::mutex> l (m);
    cache[li.id] = { out, rate }; cacheOrder.add (li.id);
    while (cacheOrder.size() > 30) { cache.erase (cacheOrder[0]); cacheOrder.remove (0); }
    return true;
}

juce::String Library::importPack (const juce::File& src, juce::String& error)
{
    juce::File dir = src;
    juce::File tmp;
    if (src.existsAsFile() && src.hasFileExtension ("zip"))
    {
        tmp = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("loopy_import_" + juce::String (juce::Random::getSystemRandom().nextInt()));
        juce::ZipFile z (src);
        if (z.uncompressTo (tmp).failed()) { error = "Archive illisible."; return {}; }
        dir = tmp;
    }
    // le dossier peut contenir library.json directement ou un sous-dossier qui le contient
    auto found = dir.getChildFile ("library.json").existsAsFile() ? dir : juce::File();
    if (found == juce::File())
        for (auto& f : dir.findChildFiles (juce::File::findFiles, true, "library.json")) { found = f.getParentDirectory(); break; }
    if (found == juce::File()) { error = "Aucun fichier library.json dans ce pack."; if (tmp.exists()) tmp.deleteRecursively(); return {}; }
    auto j = juce::JSON::parse (found.getChildFile ("library.json"));
    juce::String name = j["name"].toString().isNotEmpty() ? j["name"].toString() : found.getFileName();
    auto folder = juce::File::createLegalFileName (name).replaceCharacter (' ', '_');
    auto dst = root().getChildFile (folder);
    if (dst.exists()) dst.deleteRecursively();
    if (! found.copyDirectoryTo (dst)) { error = "Copie impossible vers " + dst.getFullPathName(); if (tmp.exists()) tmp.deleteRecursively(); return {}; }
    if (tmp.exists()) tmp.deleteRecursively();
    // vérification : chaque fichier annoncé doit exister
    int missing = 0;
    if (auto* la = j["loops"].getArray()) for (auto& l : *la) if (! dst.getChildFile (l["file"].toString()).existsAsFile()) ++missing;
    if (missing) error = juce::String (missing) + " fichier(s) manquant(s) dans le pack.";
    scan();
    return name;
}
