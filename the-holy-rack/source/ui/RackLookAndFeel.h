#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace rla {

class RackLookAndFeel : public juce::LookAndFeel_V4 {
public:
    RackLookAndFeel() {
        setColour(juce::PopupMenu::backgroundColourId, juce::Colour(0xff16191f));
        setColour(juce::PopupMenu::textColourId, juce::Colour(0xffe6edf3));
        setColour(juce::PopupMenu::highlightedBackgroundColourId, juce::Colour(0xff2b384c));
        setColour(juce::PopupMenu::highlightedTextColourId, juce::Colours::white);
        setColour(juce::ScrollBar::thumbColourId, juce::Colour(0xff3a4250));
    }

    void drawRotarySlider(juce::Graphics& g, int x, int y, int width, int height,
                          float sliderPos, float rotaryStartAngle, float rotaryEndAngle,
                          juce::Slider& slider) override {
        const auto bounds = juce::Rectangle<float>(static_cast<float>(x), static_cast<float>(y),
                                                   static_cast<float>(width), static_cast<float>(height)).reduced(2.0f);
        const float radius = juce::jmin(bounds.getWidth(), bounds.getHeight()) * 0.5f;
        const auto centre = bounds.getCentre();
        const float angle = rotaryStartAngle + sliderPos * (rotaryEndAngle - rotaryStartAngle);

        const auto accent = slider.findColour(juce::Slider::rotarySliderFillColourId);

        // Arc de graduations / valeur
        const float arcR = radius - 1.5f;
        juce::Path trackArc;
        trackArc.addCentredArc(centre.x, centre.y, arcR, arcR, 0.0f, rotaryStartAngle, rotaryEndAngle, true);
        g.setColour(juce::Colour(0x66000000));
        g.strokePath(trackArc, juce::PathStrokeType(2.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        juce::Path valArc;
        valArc.addCentredArc(centre.x, centre.y, arcR, arcR, 0.0f, rotaryStartAngle, angle, true);
        g.setColour(accent);
        g.strokePath(valArc, juce::PathStrokeType(2.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        // Corps métallique du potard
        const float knobR = radius * 0.76f;
        const auto knobRect = juce::Rectangle<float>(centre.x - knobR, centre.y - knobR, knobR * 2.0f, knobR * 2.0f);

        g.setColour(juce::Colour(0x99000000));
        g.fillEllipse(knobRect.translated(0.0f, 1.8f));

        juce::ColourGradient metal(juce::Colour(0xff525864), centre.x, centre.y - knobR,
                                   juce::Colour(0xff1d2026), centre.x, centre.y + knobR, false);
        g.setGradientFill(metal);
        g.fillEllipse(knobRect);

        g.setColour(juce::Colour(0xff788190).withAlpha(0.55f));
        g.drawEllipse(knobRect, 1.0f);

        // Calotte intérieure brossée
        const float innerR = knobR * 0.72f;
        juce::ColourGradient cap(juce::Colour(0xff343942), centre.x - innerR, centre.y - innerR,
                                 juce::Colour(0xff16191e), centre.x + innerR, centre.y + innerR, true);
        g.setGradientFill(cap);
        g.fillEllipse(centre.x - innerR, centre.y - innerR, innerR * 2.0f, innerR * 2.0f);

        // Repère d'aiguille net
        juce::Path ptr;
        const float pLen = knobR * 0.82f;
        const float pIn = knobR * 0.25f;
        ptr.addRoundedRectangle(-1.3f, -pLen, 2.6f, pLen - pIn, 1.0f);
        ptr.applyTransform(juce::AffineTransform::rotation(angle).translated(centre.x, centre.y));
        g.setColour(juce::Colours::white.withAlpha(0.95f));
        g.fillPath(ptr);
    }

    juce::Font getPopupMenuFont() override {
        return juce::Font(juce::FontOptions(13.0f));
    }
};

class LedMeterComponent : public juce::Component {
public:
    void setLevels(float peakL, float peakR) noexcept {
        levelL_ = juce::jlimit(0.0f, 1.5f, peakL);
        levelR_ = juce::jlimit(0.0f, 1.5f, peakR);
        repaint();
    }

    void setAccentColour(juce::Colour c) noexcept { accent_ = c; }

    void paint(juce::Graphics& g) override {
        const auto b = getLocalBounds().toFloat().reduced(1.0f);
        g.setColour(juce::Colour(0xdd090b0f));
        g.fillRoundedRectangle(b, 2.0f);
        g.setColour(juce::Colour(0x55ffffff));
        g.drawRoundedRectangle(b, 2.0f, 0.75f);

        const float gap = 2.0f;
        const float colW = (b.getWidth() - gap - 2.0f) * 0.5f;
        drawColumn(g, juce::Rectangle<float>(b.getX() + 1.0f, b.getY() + 1.5f, colW, b.getHeight() - 3.0f), levelL_);
        drawColumn(g, juce::Rectangle<float>(b.getX() + 1.0f + colW + gap, b.getY() + 1.5f, colW, b.getHeight() - 3.0f), levelR_);
    }

private:
    void drawColumn(juce::Graphics& g, juce::Rectangle<float> r, float lin) const {
        const float db = lin <= 1.0e-5f ? -60.0f : 20.0f * std::log10(lin);
        const float norm = juce::jlimit(0.0f, 1.0f, (db + 54.0f) / 54.0f);
        constexpr int kSegs = 10;
        const float segH = (r.getHeight() - (kSegs - 1) * 1.2f) / kSegs;
        const int lit = static_cast<int>(std::round(norm * kSegs));

        for (int i = 0; i < kSegs; ++i) {
            const float y = r.getBottom() - (i + 1) * segH - i * 1.2f;
            const juce::Rectangle<float> seg(r.getX(), y, r.getWidth(), segH);
            juce::Colour col = juce::Colour(0xff22c55e);
            if (i >= 8) col = juce::Colour(0xffef4444);
            else if (i >= 6) col = juce::Colour(0xfff59e0b);
            else if (accent_.isOpaque() && i < 6) col = col.interpolatedWith(accent_, 0.15f);

            g.setColour(i < lit ? col : col.withAlpha(0.16f));
            g.fillRoundedRectangle(seg, 0.8f);
        }
    }

    float levelL_ = 0.0f;
    float levelR_ = 0.0f;
    juce::Colour accent_{ 0xff22c55e };
};

} // namespace rla
