#pragma once

#include "MipMapImage.h"
#include <juce_gui_basics/juce_gui_basics.h>
#include <BinaryData.h>
#include <cmath>
#include <memory>

namespace rla {

inline juce::Image loadBinaryPng(const char* nameNoExt) {
    for (int i = 0; i < BinaryData::namedResourceListSize; ++i) {
        if (std::strcmp(BinaryData::namedResourceList[i], nameNoExt) == 0) {
            int dataSize = 0;
            if (const char* data = BinaryData::getNamedResource(nameNoExt, dataSize)) {
                return juce::ImageFileFormat::loadFrom(data, static_cast<size_t>(dataSize));
            }
        }
    }
    return {};
}

class MipMapRotaryKnob : public juce::Slider {
public:
    explicit MipMapRotaryKnob(juce::String labelText = {}) : label_(std::move(labelText)) {
        setSliderStyle(juce::Slider::RotaryVerticalDrag);
        setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
        setRotaryParameters(-juce::MathConstants<float>::pi * 0.75f,
                            juce::MathConstants<float>::pi * 0.75f, true);
        setMouseDragSensitivity(130);
    }

    void setKnobMipMap(std::shared_ptr<MipMapImage> mip) {
        knobMip_ = std::move(mip);
        repaint();
    }

    void setLabel(juce::String lbl) {
        label_ = std::move(lbl);
        repaint();
    }

    void setReadoutSuffix(juce::String sfx) { suffix_ = std::move(sfx); }

    void paint(juce::Graphics& g) override {
        auto b = getLocalBounds().toFloat();
        if (b.isEmpty()) return;

        const float prop = static_cast<float>(valueToProportionOfLength(getValue()));
        const float angle = (-0.75f + prop * 1.5f) * juce::MathConstants<float>::pi;
        const auto sz = juce::jmin(b.getWidth(), b.getHeight());
        const auto sq = b.withSizeKeepingCentre(sz, sz);

        if (knobMip_ && knobMip_->isValid()) {
            const auto& img = knobMip_->selectLevelForTarget(static_cast<int>(std::ceil(sz)),
                                                              static_cast<int>(std::ceil(sz)));
            const float cx = sq.getCentreX();
            const float cy = sq.getCentreY();
            const float sx = sq.getWidth() / static_cast<float>(img.getWidth());
            const float sy = sq.getHeight() / static_cast<float>(img.getHeight());

            juce::AffineTransform tx = juce::AffineTransform::translation(-img.getWidth() * 0.5f, -img.getHeight() * 0.5f)
                                           .scaled(sx, sy)
                                           .rotated(angle)
                                           .translated(cx, cy);
            g.setImageResamplingQuality(juce::Graphics::highResamplingQuality);
            g.drawImageTransformed(img, tx, false);
        } else {
            g.setColour(juce::Colour(0xff2c3138));
            g.fillEllipse(sq.reduced(2.0f));
            g.setColour(juce::Colour(0xffe2be76));
            const float r = sz * 0.4f;
            g.drawLine(sq.getCentreX(), sq.getCentreY(),
                       sq.getCentreX() + std::sin(angle) * r,
                       sq.getCentreY() - std::cos(angle) * r, 2.0f);
        }

        if (isMouseOverOrDragging()) {
            juce::String txt;
            if (label_.isNotEmpty()) txt << label_ << ": ";
            txt << juce::String(getValue(), 1) << suffix_;
            setTooltip(txt);
        }
    }

private:
    std::shared_ptr<MipMapImage> knobMip_;
    juce::String label_;
    juce::String suffix_;
};

class StraightLedMeter : public juce::Component {
public:
    enum class Orientation { Vertical, Horizontal };

    StraightLedMeter(Orientation o, int numSegments)
        : orientation_(o), segments_(numSegments) {}

    void setLevel(float peak01) {
        const float clamped = juce::jlimit(0.0f, 1.0f, peak01);
        const float smoothed = clamped > level_ ? clamped : (level_ * 0.82f + clamped * 0.18f);
        const float finalLvl = smoothed < 0.002f ? 0.0f : smoothed;
        if (std::abs(finalLvl - level_) > 0.004f || (finalLvl == 0.0f && level_ != 0.0f)) {
            level_ = finalLvl;
            repaint();
        }
    }

    void paint(juce::Graphics& g) override {
        if (level_ <= 0.002f) return; // Zéro fausse lumière quand il n'y a pas de signal
        const int active = static_cast<int>(std::round(level_ * static_cast<float>(segments_)));
        if (active <= 0) return;

        auto b = getLocalBounds().toFloat();
        if (orientation_ == Orientation::Horizontal) {
            const float gap = 2.0f;
            const float segW = (b.getWidth() - gap * (segments_ - 1)) / static_cast<float>(segments_);
            for (int i = 0; i < active; ++i) {
                const float ratio = static_cast<float>(i + 1) / static_cast<float>(segments_);
                g.setColour(colorForRatio(ratio));
                g.fillRect(b.getX() + i * (segW + gap), b.getY(), juce::jmax(1.0f, segW), b.getHeight());
            }
        } else {
            const float gap = 1.5f;
            const float segH = (b.getHeight() - gap * (segments_ - 1)) / static_cast<float>(segments_);
            for (int i = 0; i < active; ++i) {
                const float ratio = static_cast<float>(i + 1) / static_cast<float>(segments_);
                g.setColour(colorForRatio(ratio));
                const float y = b.getBottom() - (i + 1) * segH - i * gap;
                g.fillRect(b.getX(), y, b.getWidth(), juce::jmax(1.0f, segH));
            }
        }
    }

private:
    static juce::Colour colorForRatio(float r) {
        if (r >= 0.85f) return juce::Colour(0xffef4444);
        if (r >= 0.65f) return juce::Colour(0xfff59e0b);
        return juce::Colour(0xff38e26e);
    }

    Orientation orientation_;
    int segments_;
    float level_ = 0.0f;
};

} // namespace rla
