#pragma once
// Bibliothèque de boucles LOOPY : packs installés (un dossier = un pack avec library.json + loops/*.ogg).
#include <juce_audio_formats/juce_audio_formats.h>
#include "engine/Stretch.h"
#include <map>
#include <mutex>

struct LoopInfo
{
    juce::String id, family, role, file, pack; double bpm = 120; int bars = 4; int familyRoot = -1;
};

class Library
{
public:
    static juce::File root();                         // dossier des packs importés par l'utilisateur (créé au besoin)
    static juce::Array<juce::File> roots();           // + dossier installé par l'installeur (Mac : /Library/Application Support)
    void scan();                                      // relit tous les packs
    juce::var toVar() const { std::lock_guard<std::mutex> l (m); return uiJson; }
    bool find (const juce::String& id, LoopInfo& out) const;
    juce::StringArray familyLoops (const juce::String& familyId) const;   // ids des 5 stems d'une famille (ordre des rôles)
    juce::String importPack (const juce::File& folderOrZip, juce::String& error);   // renvoie le nom du pack installé
    // décodage (cache des dernières boucles décodées)
    bool decode (const LoopInfo& li, loopy::Audio& out, double& rate);
private:
    mutable std::mutex m;
    juce::var uiJson;
    std::map<juce::String, LoopInfo> loops;
    std::map<juce::String, juce::StringArray> families;
    std::map<juce::String, std::pair<loopy::Audio, double>> cache; juce::StringArray cacheOrder;
};
