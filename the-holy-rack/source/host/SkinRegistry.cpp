#include "SkinRegistry.h"
#include "BinaryData.h"

namespace rla {

namespace {
juce::String stripDiacriticsAndPunct(const juce::String& s) {
    juce::String lower = s.toLowerCase();
    lower = lower.replace("é", "e").replace("è", "e").replace("ê", "e").replace("ë", "e")
                 .replace("à", "a").replace("â", "a").replace("ä", "a")
                 .replace("î", "i").replace("ï", "i")
                 .replace("ô", "o").replace("ö", "o")
                 .replace("ù", "u").replace("û", "u").replace("ü", "u")
                 .replace("ç", "c");
    juce::String out;
    for (int i = 0; i < lower.length(); ++i) {
        const auto ch = lower[i];
        if (juce::CharacterFunctions::isLetterOrDigit(ch)) {
            out << ch;
        }
    }
    return out;
}
} // namespace

juce::String SkinRegistry::normalizeKey(const juce::String& s) {
    return stripDiacriticsAndPunct(s);
}

SkinRegistry::SkinRegistry() {
    initBuiltinDefaults();

    // Charger le RoomLabsRegistry.json embarqué
    int size = 0;
    if (const char* data = BinaryData::getNamedResource("RoomLabsRegistry_json", size)) {
        reloadFromJson(juce::String::fromUTF8(data, size));
    }
    loadUserOverrideIfPresent();
}

void SkinRegistry::initBuiltinDefaults() {
    manufacturerFilters_ = { "Room Labs Audio", "Room Labs Audio / ToonToy", "ToonToy", "RLA" };

    auto add = [this](int id, int page, const char* name, juce::uint32 hex, std::initializer_list<const char*> list) {
        RackSkinInfo info;
        info.id = id;
        info.page = page;
        info.code = juce::String(id).paddedLeft('0', 2);
        info.name = name;
        info.accentColour = juce::Colour(hex);
        for (const char* p : list) info.plugins.add(p);
        skins_.push_back(std::move(info));
    };

    skins_.clear();
    add(1,  1, "Ocean Blue & Water Glass",        0xff3cb4e5, { "Surgical EQ 12-Band", "Surgical EQ", "EQ chirurgical" });
    add(2,  1, "Vintage Navy Console & Red Knobs",0xffd43f3a, { "1073", "EQ Vintage Labs" });
    add(3,  1, "Warm Cream & Optical Amber VU",   0xffd99b4e, { "C7", "RLA Opto 7" });
    add(4,  1, "Deep Cobalt Blue & Tube Glow",    0xfff5a623, { "Tube7", "Maximiser M77" });
    add(5,  1, "Dark Slate Console & RGB EQ Knobs",0xff5ec2f2,{ "SRL 7000", "SRL 7Q" });
    add(6,  1, "Brushed Graphite & Warm VU",      0xff9bb6cc, { "SRL G7", "SIFLOR" });
    add(7,  1, "Obsidian Spectral & Neon Curve",  0xffd946ef, { "7Q Pro", "EQ7" });
    add(8,  1, "Crimson Tube & Industrial Steel", 0xffe03a3a, { "Headshot", "Redshot", "The Don", "The Big Don" });
    add(9,  1, "Clean Ice Blue & Platinum",       0xff7dd3fc, { "Spectrum 7", "L7", "L701" });
    add(10, 1, "Precision Emerald Green",         0xff22c55e, { "Spectrum Max", "Ampli Solo", "Ampli Rack" });
    add(11, 2, "Dark Obsidian Cyan/Orange",       0xff38bdf8, { "Endoscope", "Audio Analyzer", "Rack", "7 Room Rack", "The Holy Rack" });
    add(12, 2, "Obsidian Cyan-Purple Glow",       0xff818cf8, { "7th Surgical Labs", "Noise Tools", "Noise" });
    add(13, 2, "Cyber Dark & Acid Neon",          0xffa855f7, { "Swingum Gate", "Chewing Gum Gate", "X-Ray", "Voco Punk" });
    add(14, 2, "Titanium & Neon Violet",          0xffc084fc, { "Audio 7 to MIDI", "Audio to MIDI", "Vocoder FX7", "7Tune", "Weezy Tune" });
    add(15, 2, "Vintage Tape Cream & Wood",       0xffe5c185, { "Cassette Player", "Retro Tape", "Sunset Sampler" });
    add(16, 2, "Cyber Dark & Gold Hardware",      0xfff59e0b, { "LOOPY", "Chop & Screw", "Tempo Lab", "Key Lab", "Loop Remix Lab" });
    add(17, 2, "Bronze, Copper & Emerald",        0xff34d399, { "7Reverb", "A7 Chorus / Flanger", "NASA7 Panner", "NASA7 Spatializer" });
    add(18, 2, "Bruce Lay Gold & Dragon Black",   0xfffbbf24, { "Bruce Lay", "Kaméhaméha", "Tortue Génial", "Zulu Nation" });
    add(19, 2, "Pop Gloss Pink & Pastel Neon",    0xfff472b6, { "Lips Gloss", "Twins Doubler", "The Vox", "Shake It", "La Mojance Synth" });
    add(20, 2, "ToonToy Street & FoodPlug Warm",  0xfffb923c, { "Le Juge", "ZigZag", "African Riddim", "Desperado", "Kaleidoscope", "La Bicrave", "Manneken Pis Synth", "Smoke", "Windup Dog", "Windup Dogs", "Burger Tronic", "Candy Shop", "Durum Labs", "Ma Petite Soupe Ouselem", "Mon petit ramen", "Spaghetti 7" });
}

void SkinRegistry::reloadFromJson(const juce::String& jsonText) {
    const auto parsed = juce::JSON::parse(jsonText);
    if (!parsed.isObject()) return;

    if (const auto* filters = parsed.getProperty("manufacturerFilters", {}).getArray()) {
        if (!filters->isEmpty()) {
            manufacturerFilters_.clear();
            for (const auto& f : *filters) manufacturerFilters_.add(f.toString());
        }
    }

    if (const auto* arr = parsed.getProperty("skins", {}).getArray()) {
        if (arr->size() >= 20) {
            std::vector<RackSkinInfo> loaded;
            for (const auto& item : *arr) {
                RackSkinInfo info;
                info.id = static_cast<int>(item.getProperty("id", 1));
                info.page = static_cast<int>(item.getProperty("page", info.id <= 10 ? 1 : 2));
                info.code = item.getProperty("code", juce::String(info.id).paddedLeft('0', 2)).toString();
                info.name = item.getProperty("name", "").toString();
                const auto hexStr = item.getProperty("accentHex", "#3CB4E5").toString().trimCharactersAtStart("#");
                info.accentColour = juce::Colour::fromString("ff" + hexStr);
                if (const auto* plugs = item.getProperty("plugins", {}).getArray()) {
                    for (const auto& p : *plugs) info.plugins.add(p.toString());
                }
                loaded.push_back(std::move(info));
            }
            if (!loaded.empty()) skins_ = std::move(loaded);
        }
    }
}

void SkinRegistry::loadUserOverrideIfPresent() {
    auto appDir = juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory)
                      .getChildFile("Room Labs Audio")
                      .getChildFile("RoomLabsRegistry.json");
    if (appDir.existsAsFile()) {
        reloadFromJson(appDir.loadFileAsString());
    }
}

const RackSkinInfo& SkinRegistry::getSkinById(int skinId) const noexcept {
    for (const auto& s : skins_) {
        if (s.id == skinId) return s;
    }
    return skins_.front();
}

int SkinRegistry::resolveSkinForPlugin(const juce::String& pluginIdentifier,
                                       const juce::String& pluginName) const noexcept {
    const auto normId = normalizeKey(pluginIdentifier);
    const auto normName = normalizeKey(pluginName);

    // Correspondance exacte d'abord
    for (const auto& skin : skins_) {
        for (const auto& p : skin.plugins) {
            const auto np = normalizeKey(p);
            if (np.isNotEmpty() && (normName == np || normId == np)) {
                return skin.id;
            }
        }
    }

    // Correspondance partielle ensuite (du plus spécifique au plus court)
    int bestSkin = 11; // défaut rack obsidian
    int bestLen = 0;
    for (const auto& skin : skins_) {
        for (const auto& p : skin.plugins) {
            const auto np = normalizeKey(p);
            if (np.length() >= 2 && (normName.contains(np) || normId.contains(np))) {
                if (np.length() > bestLen) {
                    bestLen = np.length();
                    bestSkin = skin.id;
                }
            }
        }
    }
    return bestSkin;
}

bool SkinRegistry::isRoomLabsManufacturer(const juce::String& manufacturer) const noexcept {
    const auto nm = normalizeKey(manufacturer);
    if (nm.isEmpty()) return false;
    for (const auto& f : manufacturerFilters_) {
        const auto nf = normalizeKey(f);
        if (nm.contains(nf) || nf.contains(nm)) return true;
    }
    return nm.contains("roomlabs") || nm.contains("toontoy");
}

juce::Image SkinRegistry::getSkinImage(int skinId) {
    const int clamped = juce::jlimit(1, 20, skinId);
    const auto resName = "skin_" + juce::String(clamped).paddedLeft('0', 2) + "_png";
    int size = 0;
    if (const char* data = BinaryData::getNamedResource(resName.toRawUTF8(), size)) {
        return juce::ImageCache::getFromMemory(data, size);
    }
    return {};
}

} // namespace rla
