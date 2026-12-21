#include "PluginEditor.h"
#include "BinaryData.h"
#include "RoomLabsBadge.h"

namespace {

void drawRackScrew(juce::Graphics& g, float cx, float cy, float r = 4.2f) {
    g.setColour(juce::Colour(0xaa000000));
    g.fillEllipse(cx - r, cy - r + 0.8f, r * 2.0f, r * 2.0f);

    juce::ColourGradient metal(juce::Colour(0xff4c535e), cx - r, cy - r,
                               juce::Colour(0xff171a20), cx + r, cy + r, true);
    g.setGradientFill(metal);
    g.fillEllipse(cx - r, cy - r, r * 2.0f, r * 2.0f);

    g.setColour(juce::Colour(0xff0b0d10));
    g.drawLine(cx - r * 0.55f, cy, cx + r * 0.55f, cy, 1.1f);
    g.drawLine(cx, cy - r * 0.55f, cx, cy + r * 0.55f, 1.1f);
}

void drawRackEarsAndHandles(juce::Graphics& g, juce::Rectangle<int> bounds) {
    const float w = static_cast<float>(bounds.getWidth());
    const float h = static_cast<float>(bounds.getHeight());

    // Fond global studio sombre
    juce::ColourGradient bg(juce::Colour(0xff0d1117), 0.0f, 0.0f,
                            juce::Colour(0xff07090d), 0.0f, h, false);
    g.setGradientFill(bg);
    g.fillAll();

    // Poignées 19" en haut à gauche et à droite
    auto drawHandle = [&g](float x, float y) {
        g.setColour(juce::Colour(0xff141820));
        g.fillRoundedRectangle(x, y, 36.0f, 16.0f, 4.0f);
        juce::ColourGradient bar(juce::Colour(0xff5b6370), x, y,
                                 juce::Colour(0xff232830), x + 36.0f, y, false);
        g.setGradientFill(bar);
        g.drawRoundedRectangle(x + 2.0f, y + 2.0f, 32.0f, 18.0f, 6.0f, 4.0f);
    };
    drawHandle(22.0f, 4.0f);
    drawHandle(w - 58.0f, 4.0f);

    // Rails latéraux 19"
    const float railW = 16.0f;
    g.setColour(juce::Colour(0xff12161d));
    g.fillRect(0.0f, 16.0f, railW, h - 16.0f);
    g.fillRect(w - railW, 16.0f, railW, h - 16.0f);
    g.setColour(juce::Colour(0xff2a313d));
    g.drawLine(railW, 16.0f, railW, h, 1.0f);
    g.drawLine(w - railW, 16.0f, w - railW, h, 1.0f);
}

void drawBrushedMetalBar(juce::Graphics& g, juce::Rectangle<float> r) {
    juce::ColourGradient grad(juce::Colour(0xff2a2f38), r.getX(), r.getY(),
                              juce::Colour(0xff16191f), r.getX(), r.getBottom(), false);
    g.setGradientFill(grad);
    g.fillRect(r);

    // Lignes horizontales brossées subtiles
    g.setColour(juce::Colour(0x0cffffff));
    for (float y = r.getY() + 2.0f; y < r.getBottom(); y += 3.0f) {
        g.drawHorizontalLine(static_cast<int>(y), r.getX() + 1.0f, r.getRight() - 1.0f);
    }

    g.setColour(juce::Colour(0xff3e4552));
    g.drawRect(r, 1.0f);

    drawRackScrew(g, r.getX() + 12.0f, r.getY() + 12.0f);
    drawRackScrew(g, r.getX() + 12.0f, r.getBottom() - 12.0f);
    drawRackScrew(g, r.getRight() - 12.0f, r.getY() + 12.0f);
    drawRackScrew(g, r.getRight() - 12.0f, r.getBottom() - 12.0f);
}

} // namespace

// ============================================================================
// Tranche de module slim (occupée ou vide) avec glisser-déposer
// ============================================================================
class TheHolyRackEditor::SlotRowComponent : public juce::Component,
                                            public juce::DragAndDropTarget {
public:
    SlotRowComponent(TheHolyRackEditor& editor, TheHolyRackProcessor& proc, int displayPos, int slotIndex)
        : editor_(editor), proc_(proc), displayPos_(displayPos), slotIndex_(slotIndex) {
        const bool occupied = proc_.isSlotOccupied(slotIndex_);
        const auto& skin = proc_.getSkinRegistry().getSkinById(proc_.getSlotEffectiveSkinId(slotIndex_));
        accent_ = skin.accentColour;

        if (!occupied) {
            emptyBtn_.setButtonText("+ INSERT PLUGIN  (Slot " + juce::String(displayPos_ + 1) + ")");
            emptyBtn_.setColour(juce::TextButton::buttonColourId, juce::Colour(0x00000000));
            emptyBtn_.setColour(juce::TextButton::buttonOnColourId, juce::Colour(0x22ffffff));
            emptyBtn_.setColour(juce::TextButton::textColourOffId, juce::Colour(0xff9aa5b4));
            emptyBtn_.setColour(juce::TextButton::textColourOnId, juce::Colours::white);
            emptyBtn_.onClick = [this]() { editor_.openPluginMenuForSlot(slotIndex_, &emptyBtn_); };
            addAndMakeVisible(emptyBtn_);
            return;
        }

        // Tranche occupée : contrôles complets
        bypassBtn_.setButtonText("BYPASS");
        bypassBtn_.setClickingTogglesState(true);
        bypassBtn_.setColour(juce::TextButton::buttonColourId, accent_.withAlpha(0.85f));
        bypassBtn_.setColour(juce::TextButton::buttonOnColourId, juce::Colour(0xff2b303a));
        bypassBtn_.setColour(juce::TextButton::textColourOffId, juce::Colours::white);
        bypassBtn_.setColour(juce::TextButton::textColourOnId, juce::Colour(0xff9aa5b4));
        addAndMakeVisible(bypassBtn_);
        bypassAttach_ = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(
            proc_.getAPVTS(), TheHolyRackProcessor::slotParamId(slotIndex_, "bypass"), bypassBtn_);

        auto setupKnob = [this](juce::Slider& s, const juce::String& suffix, const juce::String& unit) {
            s.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
            s.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
            s.setColour(juce::Slider::rotarySliderFillColourId, accent_);
            s.setTextValueSuffix(unit);
            s.setPopupDisplayEnabled(true, true, &editor_);
            addAndMakeVisible(s);
            return std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
                proc_.getAPVTS(), TheHolyRackProcessor::slotParamId(slotIndex_, suffix.toRawUTF8()), s);
        };

        inAttach_ = setupKnob(inSlider_, "in", " dB");
        mixAttach_ = setupKnob(mixSlider_, "mix", " %");
        outAttach_ = setupKnob(outSlider_, "out", " dB");

        enterBtn_.setButtonText("ENTER");
        enterBtn_.setTooltip(juce::String::fromUTF8("Ouvrir l'interface compl\xC3\xA8te du plugin dans le rack"));
        enterBtn_.setColour(juce::TextButton::buttonColourId, juce::Colour(0xff1b212b));
        enterBtn_.setColour(juce::TextButton::buttonOnColourId, accent_.withAlpha(0.4f));
        enterBtn_.setColour(juce::TextButton::textColourOffId, accent_.brighter(0.45f));
        enterBtn_.onClick = [this]() { editor_.enterExpandedSlot(slotIndex_); };
        addAndMakeVisible(enterBtn_);

        gearBtn_.setButtonText(juce::String::fromUTF8("\xE2\x9A\x99")); // ⚙
        gearBtn_.setTooltip(juce::String::fromUTF8("Options du module (plugin, skin, d\xC3\xA9placer, retirer)"));
        gearBtn_.setColour(juce::TextButton::buttonColourId, juce::Colour(0xff1b2028));
        gearBtn_.setColour(juce::TextButton::textColourOffId, juce::Colour(0xffcbd5e1));
        gearBtn_.onClick = [this]() { showSlotOptionsMenu(); };
        addAndMakeVisible(gearBtn_);

        inMeter_.setAccentColour(accent_);
        outMeter_.setAccentColour(accent_);
        addAndMakeVisible(inMeter_);
        addAndMakeVisible(outMeter_);
    }

    void updateTelemetry(const rla::SlotTelemetry& st, const float* scope, int scopeLen) {
        if (!proc_.isSlotOccupied(slotIndex_)) return;
        inMeter_.setLevels(st.inPeakL, st.inPeakR);
        outMeter_.setLevels(st.outPeakL, st.outPeakR);
        scopePtr_ = scope;
        scopeLen_ = scopeLen;
        repaint(scopeRect_);
    }

    void paint(juce::Graphics& g) override {
        const auto b = getLocalBounds().toFloat();
        const bool occupied = proc_.isSlotOccupied(slotIndex_);

        if (!occupied) {
            juce::ColourGradient blank(juce::Colour(0xff232730), 0.0f, 0.0f,
                                       juce::Colour(0xff15181e), 0.0f, b.getHeight(), false);
            g.setGradientFill(blank);
            g.fillRoundedRectangle(b.reduced(1.0f), 3.0f);
            g.setColour(juce::Colour(0xff343b46));
            g.drawRoundedRectangle(b.reduced(1.0f), 3.0f, 1.0f);
            drawRackScrew(g, 14.0f, b.getCentreY(), 3.6f);
            drawRackScrew(g, b.getRight() - 14.0f, b.getCentreY(), 3.6f);
            if (dragOver_) {
                g.setColour(juce::Colour(0xff38bdf8).withAlpha(0.45f));
                g.drawRoundedRectangle(b.reduced(1.5f), 3.0f, 2.5f);
            }
            return;
        }

        const int skinId = proc_.getSlotEffectiveSkinId(slotIndex_);
        const auto& skin = proc_.getSkinRegistry().getSkinById(skinId);
        const auto skinImg = rla::SkinRegistry::getSkinImage(skinId);

        if (skinImg.isValid()) {
            g.setImageResamplingQuality(juce::Graphics::highResamplingQuality);
            g.drawImage(skinImg, b, juce::RectanglePlacement::stretchToFit);
        } else {
            g.setColour(juce::Colour(0xff1d232d));
            g.fillRoundedRectangle(b, 3.0f);
        }

        // Assombrissement subtil si bypassé
        const bool bypassed = proc_.getAPVTS().getRawParameterValue(
            TheHolyRackProcessor::slotParamId(slotIndex_, "bypass"))->load() >= 0.5f;

        // Poignée glisser-déposer à gauche
        g.setColour(juce::Colour(0xbb0a0d12));
        g.fillRoundedRectangle(22.0f, 10.0f, 16.0f, b.getHeight() - 20.0f, 3.0f);
        g.setColour(juce::Colour(0xffcbd5e1).withAlpha(0.75f));
        for (int dy = -12; dy <= 12; dy += 6) {
            g.fillEllipse(26.5f, b.getCentreY() + static_cast<float>(dy) - 1.2f, 2.5f, 2.5f);
            g.fillEllipse(31.5f, b.getCentreY() + static_cast<float>(dy) - 1.2f, 2.5f, 2.5f);
        }

        // Cartouche titre lisible à gauche de la fenêtre (texte >= 12 px)
        const auto titleBox = juce::Rectangle<float>(168.0f, 11.0f, 206.0f, b.getHeight() - 22.0f);
        g.setColour(juce::Colour(0xd90b0f16));
        g.fillRoundedRectangle(titleBox, 4.0f);
        g.setColour(skin.accentColour.withAlpha(0.65f));
        g.drawRoundedRectangle(titleBox, 4.0f, 1.0f);

        g.setColour(bypassed ? juce::Colour(0xff94a3b8) : juce::Colours::white);
        g.setFont(juce::Font(juce::FontOptions(13.5f, juce::Font::bold)));
        g.drawFittedText(proc_.getSlotPluginName(slotIndex_).toUpperCase(),
                         titleBox.reduced(8.0f, 4.0f).removeFromTop(24.0f).toNearestInt(),
                         juce::Justification::centredLeft, 1);

        g.setColour(skin.accentColour.brighter(0.25f));
        g.setFont(juce::Font(juce::FontOptions(12.0f)));
        g.drawFittedText(skin.code + " - " + skin.name,
                         titleBox.reduced(8.0f, 4.0f).removeFromBottom(20.0f).toNearestInt(),
                         juce::Justification::centredLeft, 1);

        // Fenêtre spectre / onde en temps réel au centre
        const auto sr = scopeRect_.toFloat();
        g.setColour(juce::Colour(0xee070a0f));
        g.fillRoundedRectangle(sr, 4.0f);
        g.setColour(skin.accentColour.withAlpha(0.55f));
        g.drawRoundedRectangle(sr, 4.0f, 1.2f);

        // Grille fine
        g.setColour(juce::Colour(0x18ffffff));
        g.drawHorizontalLine(static_cast<int>(sr.getCentreY()), sr.getX() + 3.0f, sr.getRight() - 3.0f);

        if (scopePtr_ != nullptr && scopeLen_ > 4) {
            juce::Path wave;
            const float x0 = sr.getX() + 4.0f;
            const float w = sr.getWidth() - 8.0f;
            const float cy = sr.getCentreY();
            const float amp = (sr.getHeight() - 10.0f) * 0.45f;
            const int step = juce::jmax(1, scopeLen_ / 96);

            bool started = false;
            for (int i = 0; i < scopeLen_; i += step) {
                const float px = x0 + (static_cast<float>(i) / static_cast<float>(scopeLen_ - 1)) * w;
                const float py = cy - juce::jlimit(-1.0f, 1.0f, scopePtr_[i] * (bypassed ? 0.15f : 1.0f)) * amp;
                if (!started) { wave.startNewSubPath(px, py); started = true; }
                else { wave.lineTo(px, py); }
            }
            g.setColour(bypassed ? juce::Colour(0xff64748b) : skin.accentColour.brighter(0.35f));
            g.strokePath(wave, juce::PathStrokeType(1.7f));
        }

        // Panneau sombre derrière les 4 commandes de droite pour garantir des labels >= 12 px nets
        const auto rightDock = juce::Rectangle<float>(594.0f, 8.0f, b.getRight() - 624.0f, b.getHeight() - 16.0f);
        g.setColour(juce::Colour(0xc80a0d13));
        g.fillRoundedRectangle(rightDock, 5.0f);
        g.setColour(juce::Colour(0x44ffffff));
        g.drawRoundedRectangle(rightDock, 5.0f, 0.8f);

        g.setFont(juce::Font(juce::FontOptions(12.0f, juce::Font::bold)));
        g.setColour(juce::Colour(0xffcbd5e1));
        g.drawText("INPUT",  684, static_cast<int>(b.getBottom()) - 22, 54, 14, juce::Justification::centred);
        g.drawText("MIX",    746, static_cast<int>(b.getBottom()) - 22, 54, 14, juce::Justification::centred);
        g.drawText("OUTPUT", 808, static_cast<int>(b.getBottom()) - 22, 58, 14, juce::Justification::centred);

        if (bypassed) {
            g.setColour(juce::Colour(0x38000000));
            g.fillRoundedRectangle(b.reduced(2.0f), 3.0f);
        }

        if (dragOver_) {
            g.setColour(juce::Colour(0xff38bdf8));
            g.drawRoundedRectangle(b.reduced(1.5f), 3.0f, 2.5f);
        }
    }

    void resized() override {
        if (!proc_.isSlotOccupied(slotIndex_)) {
            emptyBtn_.setBounds(getLocalBounds().reduced(36, 4));
            return;
        }
        const int h = getHeight();
        bypassBtn_.setBounds(44, (h - 28) / 2, 74, 28);
        inMeter_.setBounds(126, 12, 26, h - 24);

        scopeRect_ = juce::Rectangle<int>(382, 14, 204, h - 28);

        enterBtn_.setBounds(602, (h - 32) / 2, 74, 32);
        inSlider_.setBounds(689, 8, 44, 44);
        mixSlider_.setBounds(751, 8, 44, 44);
        outSlider_.setBounds(815, 8, 44, 44);
        outMeter_.setBounds(875, 12, 26, h - 24);
        gearBtn_.setBounds(910, (h - 30) / 2, 30, 30);
    }

    void mouseDown(const juce::MouseEvent& e) override {
        dragOrigin_ = e.getPosition();
    }

    void mouseDrag(const juce::MouseEvent& e) override {
        if (e.getDistanceFromDragStart() > 8) {
            if (auto* dnd = juce::DragAndDropContainer::findParentDragContainerFor(this)) {
                dnd->startDragging("SLOT_POS:" + juce::String(displayPos_), this);
            }
        }
    }

    bool isInterestedInDragSource(const SourceDetails& details) override {
        return details.description.toString().startsWith("SLOT_POS:");
    }

    void itemDragEnter(const SourceDetails&) override { dragOver_ = true; repaint(); }
    void itemDragExit(const SourceDetails&) override { dragOver_ = false; repaint(); }

    void itemDropped(const SourceDetails& details) override {
        dragOver_ = false;
        repaint();
        const int fromPos = details.description.toString().fromFirstOccurrenceOf("SLOT_POS:", false, false).getIntValue();
        if (fromPos != displayPos_) {
            proc_.moveSlotOrder(fromPos, displayPos_);
        }
    }

private:
    void showSlotOptionsMenu() {
        juce::PopupMenu menu;
        menu.addItem(1, "Ouvrir l'interface (ENTER)");
        menu.addItem(2, "Changer de plugin...");

        juce::PopupMenu skinMenu;
        const int curManual = proc_.getSlotManualSkinId(slotIndex_);
        skinMenu.addItem(100, "Automatique (Registre Room Labs)", true, curManual == 0);
        skinMenu.addSeparator();

        juce::PopupMenu page1, page2;
        for (const auto& s : proc_.getSkinRegistry().getSkins()) {
            const juce::String label = s.code + juce::String::fromUTF8(" \xE2\x80\x94 ") + s.name;
            if (s.page == 1) page1.addItem(100 + s.id, label, true, curManual == s.id);
            else page2.addItem(100 + s.id, label, true, curManual == s.id);
        }
        skinMenu.addSubMenu("Page 1 (Caches 01..10)", page1);
        skinMenu.addSubMenu("Page 2 (Caches 11..20)", page2);
        menu.addSubMenu("Skin / Cache du module", skinMenu);

        menu.addSeparator();
        if (displayPos_ > 0) menu.addItem(3, "Monter d'un cran");
        if (displayPos_ + 1 < proc_.getVisibleSlotCount()) menu.addItem(4, "Descendre d'un cran");
        menu.addSeparator();
        menu.addItem(5, "Retirer ce plugin du rack");

        menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&gearBtn_), [this](int res) {
            if (res == 1) editor_.enterExpandedSlot(slotIndex_);
            else if (res == 2) editor_.openPluginMenuForSlot(slotIndex_, &gearBtn_);
            else if (res == 3) proc_.moveSlotOrder(displayPos_, displayPos_ - 1);
            else if (res == 4) proc_.moveSlotOrder(displayPos_, displayPos_ + 1);
            else if (res == 5) proc_.unloadSlot(slotIndex_);
            else if (res == 100) proc_.setSlotManualSkin(slotIndex_, 0);
            else if (res >= 101 && res <= 120) proc_.setSlotManualSkin(slotIndex_, res - 100);
        });
    }

    TheHolyRackEditor& editor_;
    TheHolyRackProcessor& proc_;
    int displayPos_ = 0;
    int slotIndex_ = 0;
    juce::Colour accent_{ 0xff38bdf8 };

    juce::TextButton emptyBtn_;
    juce::TextButton bypassBtn_;
    juce::TextButton enterBtn_;
    juce::TextButton gearBtn_;
    juce::Slider inSlider_, mixSlider_, outSlider_;
    rla::LedMeterComponent inMeter_, outMeter_;

    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> bypassAttach_;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> inAttach_, mixAttach_, outAttach_;

    juce::Rectangle<int> scopeRect_;
    const float* scopePtr_ = nullptr;
    int scopeLen_ = 0;
    juce::Point<int> dragOrigin_;
    bool dragOver_ = false;
};

// ============================================================================
// Conteneur empilable (DragAndDropContainer)
// ============================================================================
class TheHolyRackEditor::RackListComponent : public juce::Component,
                                             public juce::DragAndDropContainer {
public:
    RackListComponent(TheHolyRackEditor& ed, TheHolyRackProcessor& p) : editor_(ed), proc_(p) {}

    void rebuild() {
        rows_.clear();
        const int vis = proc_.getVisibleSlotCount();
        int totalH = 8;
        for (int pos = 0; pos < vis; ++pos) {
            const int slotIdx = proc_.getSlotIdAtDisplayPos(pos);
            auto row = std::make_unique<SlotRowComponent>(editor_, proc_, pos, slotIdx);
            const int rowH = proc_.isSlotOccupied(slotIdx) ? 80 : 48;
            row->setBounds(6, totalH, juce::jmax(956, getWidth() - 12), rowH);
            addAndMakeVisible(*row);
            rows_.push_back(std::move(row));
            totalH += rowH + 6;
        }
        setSize(juce::jmax(968, getWidth()), juce::jmax(totalH + 8, 500));
        resized();
    }

    void resized() override {
        int y = 8;
        const int w = getWidth() - 12;
        for (auto& r : rows_) {
            const int h = r->getHeight() > 0 ? r->getHeight() : 48;
            r->setBounds(6, y, w, h);
            y += h + 6;
        }
    }

    void updateTelemetry(const rla::RackTelemetry& t, const float* scope, int scopeLen) {
        const int vis = proc_.getVisibleSlotCount();
        for (int pos = 0; pos < vis && pos < static_cast<int>(rows_.size()); ++pos) {
            const int slotIdx = proc_.getSlotIdAtDisplayPos(pos);
            rows_[pos]->updateTelemetry(t.slots[slotIdx], scope, scopeLen);
        }
    }

private:
    TheHolyRackEditor& editor_;
    TheHolyRackProcessor& proc_;
    std::vector<std::unique_ptr<SlotRowComponent>> rows_;
};

// ============================================================================
// Vue Déployée (ENTER / CLOSE) hébergeant l'UI complète du plugin enfant
// ============================================================================
class TheHolyRackEditor::ExpandedViewComponent : public juce::Component {
public:
    ExpandedViewComponent(TheHolyRackEditor& ed, TheHolyRackProcessor& p, int slotIndex)
        : editor_(ed), proc_(p), slotIndex_(slotIndex) {
        const auto& skin = proc_.getSkinRegistry().getSkinById(proc_.getSlotEffectiveSkinId(slotIndex_));
        accent_ = skin.accentColour;

        closeBtn_.setButtonText("CLOSE");
        closeBtn_.setColour(juce::TextButton::buttonColourId, juce::Colour(0xffc0392b));
        closeBtn_.setColour(juce::TextButton::buttonOnColourId, juce::Colour(0xffe74c3c));
        closeBtn_.setColour(juce::TextButton::textColourOffId, juce::Colours::white);
        closeBtn_.onClick = [this]() { editor_.closeExpandedSlot(); };
        addAndMakeVisible(closeBtn_);

        bypassBtn_.setButtonText("BYPASS");
        bypassBtn_.setClickingTogglesState(true);
        bypassBtn_.setColour(juce::TextButton::buttonColourId, accent_.withAlpha(0.85f));
        bypassBtn_.setColour(juce::TextButton::buttonOnColourId, juce::Colour(0xff2b303a));
        addAndMakeVisible(bypassBtn_);
        bypassAttach_ = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(
            proc_.getAPVTS(), TheHolyRackProcessor::slotParamId(slotIndex_, "bypass"), bypassBtn_);

        auto initSlider = [this](juce::Slider& s, const char* suf, const char* unit) {
            s.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
            s.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
            s.setColour(juce::Slider::rotarySliderFillColourId, accent_);
            s.setTextValueSuffix(unit);
            s.setPopupDisplayEnabled(true, true, &editor_);
            addAndMakeVisible(s);
            return std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
                proc_.getAPVTS(), TheHolyRackProcessor::slotParamId(slotIndex_, suf), s);
        };
        inAttach_ = initSlider(inKnob_, "in", " dB");
        mixAttach_ = initSlider(mixKnob_, "mix", " %");
        outAttach_ = initSlider(outKnob_, "out", " dB");

        addAndMakeVisible(pluginViewport_);
        pluginViewport_.setScrollBarsShown(true, true);

        if (auto* inst = proc_.getSlotPluginInstance(slotIndex_)) {
            if (inst->hasEditor()) {
#if JUCE_MAJOR_VERSION >= 9
                hostedEditor_.reset(inst->createEditorAndMakeActive());
#else
                hostedEditor_.reset(inst->createEditorIfNeeded());
#endif
                if (hostedEditor_) {
                    pluginViewport_.setViewedComponent(hostedEditor_.get(), false);
                }
            }
        }
    }

    ~ExpandedViewComponent() override {
        pluginViewport_.setViewedComponent(nullptr, false);
        hostedEditor_.reset();
    }

    void paint(juce::Graphics& g) override {
        auto b = getLocalBounds().toFloat();
        g.setColour(juce::Colour(0xff10141b));
        g.fillRoundedRectangle(b, 6.0f);
        g.setColour(juce::Colour(0xff38404d));
        g.drawRoundedRectangle(b, 6.0f, 1.5f);

        // En-tête du conteneur déployé
        auto header = b.removeFromTop(52.0f);
        drawBrushedMetalBar(g, header);

        g.setColour(juce::Colour(0xffe8ae58));
        g.setFont(juce::Font(juce::FontOptions(14.0f, juce::Font::bold)));
        g.drawText("ROOM LABS AUDIO", 24, 8, 170, 18, juce::Justification::centredLeft);

        g.setColour(juce::Colours::white);
        g.setFont(juce::Font(juce::FontOptions(14.5f, juce::Font::bold)));
        g.drawText(proc_.getSlotPluginName(slotIndex_).toUpperCase(),
                   24, 24, 340, 20, juce::Justification::centredLeft);

        g.setColour(juce::Colour(0xffcbd5e1));
        g.setFont(juce::Font(juce::FontOptions(12.0f)));
        g.drawText("IN",  610, 34, 42, 14, juce::Justification::centred);
        g.drawText("MIX", 662, 34, 42, 14, juce::Justification::centred);
        g.drawText("OUT", 714, 34, 42, 14, juce::Justification::centred);

        if (!hostedEditor_) {
            g.setColour(juce::Colour(0xff94a3b8));
            g.setFont(juce::Font(juce::FontOptions(15.0f)));
            g.drawText(juce::String::fromUTF8("Ce plugin ne fournit pas d'interface graphique personnalis\xC3\xA9" "e."),
                       getLocalBounds().withTrimmedTop(52), juce::Justification::centred);
        }
    }

    void resized() override {
        bypassBtn_.setBounds(520, 12, 74, 28);
        inKnob_.setBounds(612, 2, 36, 34);
        mixKnob_.setBounds(664, 2, 36, 34);
        outKnob_.setBounds(716, 2, 36, 34);
        closeBtn_.setBounds(getWidth() - 118, 10, 92, 32);

        const auto area = getLocalBounds().withTrimmedTop(56).reduced(10, 8);
        pluginViewport_.setBounds(area);
        if (hostedEditor_) {
            const int ew = hostedEditor_->getWidth();
            const int eh = hostedEditor_->getHeight();
            if (ew > 0 && eh > 0) {
                hostedEditor_->setTopLeftPosition(juce::jmax(0, (area.getWidth() - ew) / 2),
                                                  juce::jmax(0, (area.getHeight() - eh) / 2));
            }
        }
    }

private:
    TheHolyRackEditor& editor_;
    TheHolyRackProcessor& proc_;
    int slotIndex_ = 0;
    juce::Colour accent_{ 0xff38bdf8 };

    juce::TextButton closeBtn_;
    juce::TextButton bypassBtn_;
    juce::Slider inKnob_, mixKnob_, outKnob_;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> bypassAttach_;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> inAttach_, mixAttach_, outAttach_;

    juce::Viewport pluginViewport_;
    std::unique_ptr<juce::AudioProcessorEditor> hostedEditor_;
};

// ============================================================================
// Panneau Paramètres (Scan, Filtre Manufacturer, Licence, © et ℗)
// ============================================================================
class TheHolyRackEditor::SettingsOverlayComponent : public juce::Component {
public:
    SettingsOverlayComponent(TheHolyRackEditor& ed, TheHolyRackProcessor& p) : editor_(ed), proc_(p) {
        closeBtn_.setButtonText("FERMER");
        closeBtn_.onClick = [this]() { editor_.closeSettingsOverlay(); };
        addAndMakeVisible(closeBtn_);

        rescanBtn_.setButtonText("Scanner les plugins VST3 / AU");
        rescanBtn_.onClick = [this]() {
            proc_.scanSystemPluginsAsync(true);
            refreshStatus();
        };
        addAndMakeVisible(rescanBtn_);

        showAllToggle_.setButtonText("Afficher aussi les plugins tiers (hors Room Labs Audio / ToonToy)");
        showAllToggle_.setToggleState(proc_.isShowAllPluginsEnabled(), juce::dontSendNotification);
        showAllToggle_.onClick = [this]() {
            proc_.setShowAllPluginsEnabled(showAllToggle_.getToggleState());
            refreshStatus();
        };
        addAndMakeVisible(showAllToggle_);

        siteBtn_.setButtonText("roomlabsaudio.com/plugins");
        siteBtn_.setURL(juce::URL("https://roomlabsaudio.com/plugins"));
        addAndMakeVisible(siteBtn_);

        refreshStatus();
    }

    void refreshStatus() {
        const auto rlaList = proc_.getAvailablePlugins(true);
        const auto allList = proc_.getAvailablePlugins(false);
        statusText_ = juce::String::fromUTF8("Plugins Room Labs Audio / ToonToy d\xC3\xA9tect\xC3\xA9s : ") + juce::String(rlaList.size())
                    + juce::String::fromUTF8("   |   Total VST3/AU syst\xC3\xA8me : ") + juce::String(allList.size())
                    + (proc_.isScanning() ? "   (Scan en cours...)" : "");
        repaint();
    }

    void paint(juce::Graphics& g) override {
        g.setColour(juce::Colour(0xd805070b));
        g.fillAll();

        const auto card = getLocalBounds().reduced(90, 70).toFloat();
        g.setColour(juce::Colour(0xff151a22));
        g.fillRoundedRectangle(card, 10.0f);
        g.setColour(juce::Colour(0xffe8ae58));
        g.drawRoundedRectangle(card, 10.0f, 1.5f);

        auto inner = card.reduced(26.0f);
        g.setColour(juce::Colour(0xffe8ae58));
        g.setFont(juce::Font(juce::FontOptions(18.0f, juce::Font::bold)));
        g.drawText(juce::String::fromUTF8("PARAM\xC3\x88TRES \xE2\x80\x94 THE HOLY RACK"), inner.removeFromTop(28.0f).toNearestInt(),
                   juce::Justification::centredLeft);

        inner.removeFromTop(10.0f);
        g.setColour(juce::Colours::white);
        g.setFont(juce::Font(juce::FontOptions(13.0f)));
        g.drawText(statusText_, inner.removeFromTop(24.0f).toNearestInt(), juce::Justification::centredLeft);

        inner.removeFromTop(90.0f);
        g.setColour(juce::Colour(0xffcbd5e1));
        g.setFont(juce::Font(juce::FontOptions(13.0f, juce::Font::bold)));
        g.drawText(juce::String::fromUTF8("Syst\xC3\xA8me de licence Moonbase (common/licensing) :"),
                   inner.removeFromTop(22.0f).toNearestInt(), juce::Justification::centredLeft);

        g.setColour(juce::Colour(0xff94a3b8));
        g.setFont(juce::Font(juce::FontOptions(12.5f)));
        const juce::String licState = (RL_LICENSING != 0)
            ? (juce::String::fromUTF8("Licence Moonbase active (jusqu'\xC3\xA0 ") + juce::String(rl::licensecfg::maxDevices) + " ordinateurs)")
            : juce::String::fromUTF8("Mode d\xC3\xA9veloppement (activation Moonbase d\xC3\xA9sactiv\xC3\xA9" "e dans licensing.json \xE2\x80\x94 jusqu'\xC3\xA0 3 ordinateurs).");
        g.drawText(licState, inner.removeFromTop(22.0f).toNearestInt(), juce::Justification::centredLeft);

        inner.removeFromTop(14.0f);
        g.setColour(juce::Colour(0xff94a3b8));
        g.drawFittedText(juce::String::fromUTF8("Catalogue : 20 fa\xC3\xA7" "ades/caches (Page 1 : 01-10 Legendary/Console/EQ, Page 2 : 11-20 Originals/ToonToy/FoodPlug) "
                         "avec correspondance automatique via RoomLabsRegistry.json."),
                         inner.removeFromTop(42.0f).toNearestInt(), juce::Justification::topLeft, 2);

        // © et ℗ obligatoires dans Paramètres
        auto footer = card.reduced(26.0f).removeFromBottom(52.0f);
        g.setColour(juce::Colour(0xffcbd5e1));
        g.setFont(juce::Font(juce::FontOptions(12.5f)));
        g.drawText(juce::String::fromUTF8("\xC2\xA9 2026 Room Labs Audio   |   \xE2\x84\x97 2026 Room Labs Audio   —   Ghislain Paluku Bwamandege (DonMoja), Bruxelles"),
                   footer.removeFromTop(24.0f).toNearestInt(), juce::Justification::centredLeft);
    }

    void resized() override {
        const auto card = getLocalBounds().reduced(90, 70);
        closeBtn_.setBounds(card.getRight() - 116, card.getY() + 20, 92, 30);
        rescanBtn_.setBounds(card.getX() + 26, card.getY() + 92, 240, 32);
        showAllToggle_.setBounds(card.getX() + 26, card.getY() + 134, card.getWidth() - 52, 26);
        siteBtn_.setBounds(card.getX() + 26, card.getBottom() - 46, 230, 26);
    }

private:
    TheHolyRackEditor& editor_;
    TheHolyRackProcessor& proc_;
    juce::TextButton closeBtn_;
    juce::TextButton rescanBtn_;
    juce::ToggleButton showAllToggle_;
    juce::HyperlinkButton siteBtn_;
    juce::String statusText_;
};

// ============================================================================
// Éditeur Principal The Holy Rack
// ============================================================================
TheHolyRackEditor::TheHolyRackEditor(TheHolyRackProcessor& processor)
    : AudioProcessorEditor(&processor), proc_(processor) {
    setLookAndFeel(&lnf_);

    // Top Bezel
    scanBtn_.setButtonText("SCAN VST");
    scanBtn_.setColour(juce::TextButton::buttonColourId, juce::Colour(0xff232933));
    scanBtn_.setColour(juce::TextButton::textColourOffId, juce::Colour(0xffe2e8f0));
    scanBtn_.onClick = [this]() { proc_.scanSystemPluginsAsync(true); };
    addAndMakeVisible(scanBtn_);

    settingsBtn_.setButtonText(juce::String::fromUTF8("\xE2\x9A\x99"));
    settingsBtn_.setTooltip(juce::String::fromUTF8("Param\xC3\xA8tres, scan VST3/AU, licence et cr\xC3\xA9" "dits"));
    settingsBtn_.setColour(juce::TextButton::buttonColourId, juce::Colour(0xff232933));
    settingsBtn_.setColour(juce::TextButton::textColourOffId, juce::Colour(0xffe2e8f0));
    settingsBtn_.onClick = [this]() { openSettingsOverlay(); };
    addAndMakeVisible(settingsBtn_);

    lowCutBtn_.setButtonText("LOW CUT");
    lowCutBtn_.setColour(juce::ToggleButton::textColourId, juce::Colour(0xffcbd5e1));
    lowCutBtn_.setColour(juce::ToggleButton::tickColourId, juce::Colour(0xff38bdf8));
    addAndMakeVisible(lowCutBtn_);
    lowCutAttach_ = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(
        proc_.getAPVTS(), "lowcut_on", lowCutBtn_);

    lowCutFreqSlider_.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
    lowCutFreqSlider_.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
    lowCutFreqSlider_.setColour(juce::Slider::rotarySliderFillColourId, juce::Colour(0xff38bdf8));
    lowCutFreqSlider_.setTextValueSuffix(" Hz");
    lowCutFreqSlider_.setPopupDisplayEnabled(true, true, this);
    addAndMakeVisible(lowCutFreqSlider_);
    lowCutFreqAttach_ = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
        proc_.getAPVTS(), "lowcut_freq", lowCutFreqSlider_);

    lowCutSlopeBox_.addItemList({ "12 dB/oct", "24 dB/oct", "48 dB/oct", "96 dB/oct" }, 1);
    lowCutSlopeBox_.setColour(juce::ComboBox::backgroundColourId, juce::Colour(0xff181d25));
    lowCutSlopeBox_.setColour(juce::ComboBox::textColourId, juce::Colour(0xffe2e8f0));
    lowCutSlopeBox_.setColour(juce::ComboBox::outlineColourId, juce::Colour(0xff3b4454));
    addAndMakeVisible(lowCutSlopeBox_);
    lowCutSlopeAttach_ = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(
        proc_.getAPVTS(), "lowcut_slope", lowCutSlopeBox_);

    limiterBtn_.setButtonText("LIMITER");
    limiterBtn_.setColour(juce::ToggleButton::textColourId, juce::Colour(0xffcbd5e1));
    limiterBtn_.setColour(juce::ToggleButton::tickColourId, juce::Colour(0xfff59e0b));
    addAndMakeVisible(limiterBtn_);
    limiterAttach_ = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(
        proc_.getAPVTS(), "limiter_on", limiterBtn_);

    masterGainSlider_.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
    masterGainSlider_.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
    masterGainSlider_.setColour(juce::Slider::rotarySliderFillColourId, juce::Colour(0xffe8ae58));
    masterGainSlider_.setTextValueSuffix(" dB");
    masterGainSlider_.setPopupDisplayEnabled(true, true, this);
    addAndMakeVisible(masterGainSlider_);
    masterGainAttach_ = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
        proc_.getAPVTS(), "master_gain", masterGainSlider_);

    masterMeter_.setAccentColour(juce::Colour(0xff22c55e));
    addAndMakeVisible(masterMeter_);

    // Zone centrale empilable
    rackList_ = std::make_unique<RackListComponent>(*this, proc_);
    rackViewport_.setViewedComponent(rackList_.get(), false);
    rackViewport_.setScrollBarsShown(true, false);
    addAndMakeVisible(rackViewport_);

    // Bottom Bezel
    insertBottomBtn_.setColour(juce::TextButton::buttonColourId, juce::Colour(0xff191e26));
    insertBottomBtn_.setColour(juce::TextButton::buttonOnColourId, juce::Colour(0xff27303d));
    insertBottomBtn_.setColour(juce::TextButton::textColourOffId, juce::Colour(0xffe2e8f0));
    insertBottomBtn_.onClick = [this]() { showNextEmptyPluginMenu(&insertBottomBtn_); };
    addAndMakeVisible(insertBottomBtn_);

    proc_.onRackChanged = [safe = juce::Component::SafePointer<TheHolyRackEditor>(this)]() {
        juce::MessageManager::callAsync([safe]() {
            if (safe) safe->rebuildRackRows();
        });
    };
    proc_.onPluginListUpdated = [safe = juce::Component::SafePointer<TheHolyRackEditor>(this)]() {
        if (safe && safe->settingsOverlay_) safe->settingsOverlay_->refreshStatus();
    };

    if (proc_.getAvailablePlugins(false).empty()) {
        proc_.scanSystemPluginsAsync(false);
    }

    setResizable(true, true);
    setResizeLimits(920, 560, 1440, 1080);
    setSize(1020, 760);

    rebuildRackRows();
    startTimerHz(30);
}

TheHolyRackEditor::~TheHolyRackEditor() {
    stopTimer();
    proc_.onRackChanged = nullptr;
    proc_.onPluginListUpdated = nullptr;
    expandedView_.reset();
    rackViewport_.setViewedComponent(nullptr, false);
    rackList_.reset();
    setLookAndFeel(nullptr);
}

void TheHolyRackEditor::paint(juce::Graphics& g) {
    drawRackEarsAndHandles(g, getLocalBounds());

    const auto w = static_cast<float>(getWidth());
    const auto h = static_cast<float>(getHeight());

    // Armature supérieure (Top Bezel noir brossé)
    const auto topBezel = juce::Rectangle<float>(16.0f, 18.0f, w - 32.0f, 68.0f);
    drawBrushedMetalBar(g, topBezel);

    // Logo & titre gravé/illuminé
    g.setColour(juce::Colour(0xffe8ae58));
    g.setFont(juce::Font(juce::FontOptions(17.5f, juce::Font::bold)));
    g.drawText("THE HOLY RACK", 36, 30, 175, 24, juce::Justification::centredLeft);

    g.setColour(juce::Colour(0xffcbd5e1));
    g.setFont(juce::Font(juce::FontOptions(13.5f, juce::Font::bold)));
    g.drawText(juce::String::fromUTF8("\xE2\x80\x94 ROOM LABS AUDIO"), 208, 32, 185, 20, juce::Justification::centredLeft);

    const float freqHz = proc_.getAPVTS().getRawParameterValue("lowcut_freq")->load();
    g.setColour(juce::Colour(0xff94a3b8));
    g.setFont(juce::Font(juce::FontOptions(12.0f)));
    g.drawText(juce::String(static_cast<int>(std::round(freqHz))) + " Hz", 552, 66, 54, 15, juce::Justification::centred);

    // LED Limiteur + GR
    const bool limOn = proc_.getAPVTS().getRawParameterValue("limiter_on")->load() >= 0.5f;
    g.setColour(limOn ? juce::Colour(0xfff59e0b) : juce::Colour(0xff334155));
    g.fillEllipse(765.0f, 34.0f, 8.0f, 8.0f);
    if (limOn && lastMasterGrDb_ > 0.1f) {
        g.setColour(juce::Colour(0xfff59e0b));
        g.setFont(juce::Font(juce::FontOptions(12.0f)));
        g.drawText("-" + juce::String(lastMasterGrDb_, 1) + " dB", 726, 66, 62, 15, juce::Justification::centred);
    }

    g.setColour(juce::Colour(0xffcbd5e1));
    g.setFont(juce::Font(juce::FontOptions(12.0f, juce::Font::bold)));
    g.drawText("OUTPUT GAIN", static_cast<int>(w) - 166, 66, 94, 15, juce::Justification::centred);

    // Armature inférieure (Bottom Bezel noir brossé)
    const auto bottomBezel = juce::Rectangle<float>(16.0f, h - 54.0f, w - 32.0f, 44.0f);
    drawBrushedMetalBar(g, bottomBezel);

    // Motif grille perforée gauche/droite sur le bottom bezel
    g.setColour(juce::Colour(0x55000000));
    for (float gx = 42.0f; gx < 240.0f; gx += 7.0f) {
        for (float gy = bottomBezel.getY() + 11.0f; gy < bottomBezel.getBottom() - 10.0f; gy += 6.0f) {
            g.fillEllipse(gx, gy, 2.5f, 2.5f);
        }
    }
    for (float gx = w - 240.0f; gx < w - 185.0f; gx += 7.0f) {
        for (float gy = bottomBezel.getY() + 11.0f; gy < bottomBezel.getBottom() - 10.0f; gy += 6.0f) {
            g.fillEllipse(gx, gy, 2.5f, 2.5f);
        }
    }

    // Badge officiel Room Labs Audio (éprouvette + "ROOM LABS AUDIO") en bas à droite
    int badgeSize = 0;
    if (const char* badgeBytes = BinaryData::getNamedResource("rl_eprouvette_mask_png", badgeSize)) {
        const auto badgeArea = juce::Rectangle<float>(w - 196.0f, h - 42.0f, 160.0f, 20.0f);
        rl::paintBadge(g, badgeArea, juce::Colour(0xffe8ae58), badgeBytes, badgeSize);
    }
}

void TheHolyRackEditor::resized() {
    const int w = getWidth();
    const int h = getHeight();

    scanBtn_.setBounds(38, 56, 78, 22);
    settingsBtn_.setBounds(122, 56, 28, 22);

    // Section Low Cut
    lowCutBtn_.setBounds(442, 24, 96, 24);
    lowCutSlopeBox_.setBounds(442, 52, 102, 24);
    lowCutFreqSlider_.setBounds(556, 22, 46, 44);

    // Section Limiter
    limiterBtn_.setBounds(696, 36, 92, 26);

    // Section Master Output Gain + Vumètre
    masterGainSlider_.setBounds(w - 144, 22, 46, 44);
    masterMeter_.setBounds(w - 86, 26, 28, 52);

    const auto centerArea = juce::Rectangle<int>(20, 92, w - 40, h - 152);
    rackViewport_.setBounds(centerArea);
    if (rackList_) {
        rackList_->setSize(centerArea.getWidth() - 12, juce::jmax(rackList_->getHeight(), centerArea.getHeight()));
    }
    if (expandedView_) {
        expandedView_->setBounds(centerArea);
    }

    insertBottomBtn_.setBounds((w - 380) / 2, h - 46, 380, 28);

    if (settingsOverlay_) {
        settingsOverlay_->setBounds(getLocalBounds());
    }
}

void TheHolyRackEditor::rebuildRackRows() {
    if (expandedSlotIndex_ >= 0 && !proc_.isSlotOccupied(expandedSlotIndex_)) {
        closeExpandedSlot();
    }
    if (rackList_) {
        rackList_->rebuild();
    }
}

void TheHolyRackEditor::enterExpandedSlot(int slotIndex) {
    if (!proc_.isSlotOccupied(slotIndex)) return;
    expandedSlotIndex_ = slotIndex;
    expandedView_ = std::make_unique<ExpandedViewComponent>(*this, proc_, slotIndex);
    rackViewport_.setVisible(false);
    addAndMakeVisible(*expandedView_);
    expandedView_->setBounds(rackViewport_.getBounds());
    if (settingsOverlay_) settingsOverlay_->toFront(false);
}

void TheHolyRackEditor::closeExpandedSlot() {
    expandedSlotIndex_ = -1;
    expandedView_.reset();
    rackViewport_.setVisible(true);
    rebuildRackRows();
}

void TheHolyRackEditor::openSettingsOverlay() {
    if (!settingsOverlay_) {
        settingsOverlay_ = std::make_unique<SettingsOverlayComponent>(*this, proc_);
        addAndMakeVisible(*settingsOverlay_);
        settingsOverlay_->setBounds(getLocalBounds());
    }
    settingsOverlay_->refreshStatus();
    settingsOverlay_->toFront(true);
}

void TheHolyRackEditor::closeSettingsOverlay() {
    settingsOverlay_.reset();
}

void TheHolyRackEditor::openPluginMenuForSlot(int slotIndex, juce::Component* anchor) {
    const bool onlyRla = !proc_.isShowAllPluginsEnabled();
    const auto list = proc_.getAvailablePlugins(onlyRla);

    juce::PopupMenu menu;
    if (list.empty()) {
        menu.addItem(1, proc_.isScanning() ? "Scan VST3/AU en cours..." : juce::String::fromUTF8("Aucun plugin Room Labs Audio d\xC3\xA9tect\xC3\xA9 \xE2\x80\x94 Cliquer pour scanner"));
        menu.addItem(2, juce::String::fromUTF8("Afficher tous les plugins VST3/AU du syst\xC3\xA8me"));
    } else {
        int id = 100;
        for (const auto& d : list) {
            const int skinId = proc_.getSkinRegistry().resolveSkinForPlugin(d.fileOrIdentifier, d.name);
            const auto& skin = proc_.getSkinRegistry().getSkinById(skinId);
            menu.addItem(id++, d.name + "   [" + skin.code + juce::String::fromUTF8(" \xE2\x80\xA2 ") + d.pluginFormatName + "]");
        }
        menu.addSeparator();
        menu.addItem(1, "Rescanner les dossiers VST3 / AU");
        menu.addItem(2, onlyRla ? "Afficher aussi les plugins tiers" : "Filtrer Room Labs Audio uniquement");
    }

    if (proc_.isSlotOccupied(slotIndex)) {
        menu.addSeparator();
        menu.addItem(3, "Retirer le plugin du slot");
    }

    menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(anchor), [this, slotIndex, list, onlyRla](int res) {
        if (res == 1) {
            proc_.scanSystemPluginsAsync(true);
        } else if (res == 2) {
            proc_.setShowAllPluginsEnabled(onlyRla);
        } else if (res == 3) {
            proc_.unloadSlot(slotIndex);
        } else if (res >= 100) {
            const size_t idx = static_cast<size_t>(res - 100);
            if (idx < list.size()) {
                proc_.loadPluginIntoSlot(slotIndex, list[idx]);
            }
        }
    });
}

void TheHolyRackEditor::showNextEmptyPluginMenu(juce::Component* anchor) {
    const int vis = proc_.getVisibleSlotCount();
    for (int pos = 0; pos < vis; ++pos) {
        const int slotIdx = proc_.getSlotIdAtDisplayPos(pos);
        if (!proc_.isSlotOccupied(slotIdx)) {
            openPluginMenuForSlot(slotIdx, anchor);
            return;
        }
    }
    if (vis < TheHolyRackProcessor::kMaxSlots) {
        proc_.addVisibleSlot();
        const int newSlot = proc_.getSlotIdAtDisplayPos(proc_.getVisibleSlotCount() - 1);
        openPluginMenuForSlot(newSlot, anchor);
    }
}

void TheHolyRackEditor::timerCallback() {
    if (!isShowing()) return;
    const auto t = proc_.getTelemetry();
    masterMeter_.setLevels(t.masterOutPeakL, t.masterOutPeakR);
    lastMasterGrDb_ = t.limiterGainReductionDb;

    proc_.copyScopeData(scopeSamples_.data(), static_cast<int>(scopeSamples_.size()));
    if (rackList_ && rackViewport_.isVisible()) {
        rackList_->updateTelemetry(t, scopeSamples_.data(), static_cast<int>(scopeSamples_.size()));
    }
    repaint(550, 62, 260, 22);
}
