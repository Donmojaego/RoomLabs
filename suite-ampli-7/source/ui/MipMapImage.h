#pragma once

#include <juce_graphics/juce_graphics.h>
#include <vector>

namespace rla {

// Chaîne mip-map pré-filtrée en haute qualité pour éviter le crénelage
// lors du redimensionnement d'assets HD dans une interface <= 1200x900,
// couplée à juce::Graphics::highResamplingQuality.
class MipMapImage {
public:
    MipMapImage() = default;

    explicit MipMapImage(const juce::Image& source) {
        buildFrom(source);
    }

    void buildFrom(const juce::Image& source) {
        levels_.clear();
        if (!source.isValid()) return;

        levels_.push_back(source);
        juce::Image cur = source;

        while (cur.getWidth() > 32 && cur.getHeight() > 32 && levels_.size() < 6) {
            const int nw = juce::jmax(16, cur.getWidth() / 2);
            const int nh = juce::jmax(16, cur.getHeight() / 2);
            juce::Image down(juce::Image::ARGB, nw, nh, true);
            {
                juce::Graphics g(down);
                g.setImageResamplingQuality(juce::Graphics::highResamplingQuality);
                g.drawImage(cur, 0, 0, nw, nh, 0, 0, cur.getWidth(), cur.getHeight(), false);
            }
            levels_.push_back(down);
            cur = down;
        }
    }

    bool isValid() const noexcept { return !levels_.empty(); }

    const juce::Image& selectLevelForTarget(int targetWidth, int targetHeight) const noexcept {
        for (size_t i = 0; i + 1 < levels_.size(); ++i) {
            const auto& next = levels_[i + 1];
            if (next.getWidth() >= targetWidth && next.getHeight() >= targetHeight) {
                continue;
            }
            return levels_[i];
        }
        return levels_.back();
    }

    void draw(juce::Graphics& g, juce::Rectangle<float> dest,
              juce::RectanglePlacement placement = juce::RectanglePlacement::centred) const {
        if (levels_.empty() || dest.isEmpty()) return;
        const auto& mip = selectLevelForTarget(static_cast<int>(std::ceil(dest.getWidth())),
                                               static_cast<int>(std::ceil(dest.getHeight())));
        g.setImageResamplingQuality(juce::Graphics::highResamplingQuality);
        g.drawImage(mip, dest, placement);
    }

private:
    std::vector<juce::Image> levels_;
};

} // namespace rla
