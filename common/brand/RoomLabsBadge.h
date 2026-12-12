#pragma once
#include <juce_gui_basics/juce_gui_basics.h>

namespace rl {
inline void paintBadge(juce::Graphics& g, juce::Rectangle<float> area, juce::Colour ink,
                       const void* bytes, int size) {
    const auto logo = juce::ImageCache::getFromMemory(bytes, size);
    const auto fontSize = area.getHeight() * .62f;
    const auto right = area.getRight();
    const float textWidth = fontSize * 10.1f;
    const auto label = juce::Rectangle<float>(right - textWidth, area.getY(), textWidth, area.getHeight());
    const float iconSize = area.getHeight() * .87f;
    const auto icon = juce::Rectangle<float>(label.getX() - iconSize - fontSize * .2f,
                                             area.getCentreY() - iconSize * .5f, iconSize, iconSize);
    g.setColour(ink);
    g.setImageResamplingQuality(juce::Graphics::highResamplingQuality);
    g.drawImage(logo, icon, juce::RectanglePlacement::centred, true);
    g.setFont(juce::Font(juce::FontOptions(fontSize, juce::Font::bold)));
    g.drawFittedText("ROOM LABS AUDIO", label.toNearestInt(), juce::Justification::centredRight, 1);
}
}
