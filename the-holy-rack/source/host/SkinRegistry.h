#pragma once

#include <juce_core/juce_core.h>
#include <juce_graphics/juce_graphics.h>
#include <vector>

namespace rla {

struct RackSkinInfo {
    int id = 1; // 1 .. 20
    int page = 1; // 1 ou 2
    juce::String code; // "01" .. "20"
    juce::String name;
    juce::Colour accentColour;
    juce::StringArray plugins;
};

class SkinRegistry {
public:
    SkinRegistry();

    void reloadFromJson(const juce::String& jsonText);
    void loadUserOverrideIfPresent();

    const std::vector<RackSkinInfo>& getSkins() const noexcept { return skins_; }
    const RackSkinInfo& getSkinById(int skinId) const noexcept;

    int resolveSkinForPlugin(const juce::String& pluginIdentifier,
                             const juce::String& pluginName) const noexcept;

    bool isRoomLabsManufacturer(const juce::String& manufacturer) const noexcept;

    static juce::Image getSkinImage(int skinId);
    static juce::String normalizeKey(const juce::String& s);

private:
    void initBuiltinDefaults();

    std::vector<RackSkinInfo> skins_;
    juce::StringArray manufacturerFilters_;
};

} // namespace rla
