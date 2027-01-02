#include "SoloEditor.h"
#include <BinaryData.h>
#include <cmath>

namespace {
constexpr int kSoloW = 1040;
constexpr int kSoloH = 688;
}

Ampli7SoloEditor::Ampli7SoloEditor(Ampli7SoloProcessor& p)
    : AudioProcessorEditor(p), proc_(p)
{
    headerMip_.buildFrom(rla::loadBinaryPng("header_01_png"));
    for (int i = 0; i < 8; ++i) {
        const auto s = juce::String(i + 1);
        ampMips_[i].buildFrom(rla::loadBinaryPng(("amp_head_0" + s + "_png").toRawUTF8()));
        knobMips_[i] = std::make_shared<rla::MipMapImage>(rla::loadBinaryPng(("knob_0" + s + "_png").toRawUTF8()));
        fxMips_[i].buildFrom(rla::loadBinaryPng(("fx_clean_0" + s + "_png").toRawUTF8()));
    }

    auto styleDarkBox = [](juce::ComboBox& cb) {
        cb.setColour(juce::ComboBox::backgroundColourId, juce::Colour(0xff1b1f25));
        cb.setColour(juce::ComboBox::textColourId, juce::Colour(0xffe6ecf2));
        cb.setColour(juce::ComboBox::outlineColourId, juce::Colour(0x28ffffff));
        cb.setColour(juce::ComboBox::arrowColourId, juce::Colour(0xffd6ab56));
    };

    const auto& cat = rla::getAmpCatalog();
    for (int i = 0; i < 8; ++i) modelBox_.addItem(cat[i].name, i + 1);
    styleDarkBox(modelBox_);
    addAndMakeVisible(modelBox_);
    modelAttach_ = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(proc_.getAPVTS(), "amp_model", modelBox_);

    presetBox_.addItem("DEFAULT", 1);
    presetBox_.addItem("CLEAN BOUTIQUE", 2);
    presetBox_.addItem("CRUNCH ROCK", 3);
    presetBox_.addItem("SOLO SUSTAIN", 4);
    presetBox_.addItem("METAL TIGHT", 5);
    presetBox_.setSelectedId(proc_.getCurrentProgram() + 1, juce::dontSendNotification);
    presetBox_.onChange = [this] { proc_.setCurrentProgram(presetBox_.getSelectedId() - 1); };
    styleDarkBox(presetBox_);
    addAndMakeVisible(presetBox_);

    fxToggleBtn_.setClickingTogglesState(false);
    fxToggleBtn_.setAlpha(0.05f);
    fxToggleBtn_.setTooltip("Ouvrir / Fermer le tiroir FX 3 Slots");
    fxToggleBtn_.onClick = [this] {
        auto* prm = proc_.getAPVTS().getParameter("fx_open");
        const bool next = !fxDrawerOpen_;
        prm->setValueNotifyingHost(next ? 1.0f : 0.0f);
    };
    addAndMakeVisible(fxToggleBtn_);

    settingsBtn_.setAlpha(0.05f);
    settingsBtn_.setTooltip(juce::String::fromUTF8("Param\xC3\xA8tres & Licence Room Labs Audio"));
    settingsBtn_.onClick = [this] { openSettingsDialog(); };
    addAndMakeVisible(settingsBtn_);

    const char* ampParamIds[7] = { "gain", "bass", "middle", "treble", "presence", "master", "extra" };
    for (int i = 0; i < 7; ++i) {
        ampKnobs_[i] = std::make_unique<rla::MipMapRotaryKnob>();
        addAndMakeVisible(*ampKnobs_[i]);
        ampKnobAttaches_[i] = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
            proc_.getAPVTS(), ampParamIds[i], *ampKnobs_[i]);
    }

    for (int s = 0; s < 3; ++s) {
        const auto pfx = "fx" + juce::String(s) + "_";
        auto& slot = fxSlots_[s];
        slot.ledBtn.setTooltip("Activer / Bypasser ce slot FX");
        slot.ledBtn.onClick = [this, s, pfx] {
            auto* bp = proc_.getAPVTS().getParameter(pfx + "bypass");
            const bool nowByp = bp->getValue() > 0.5f;
            bp->setValueNotifyingHost(nowByp ? 0.0f : 1.0f);
            repaint();
        };
        addAndMakeVisible(slot.ledBtn);

        slot.nameBtn.setTooltip("Cliquer pour choisir ou vider cet effet");
        slot.nameBtn.onClick = [this, s] { openFxPickerForSlot(s, &fxSlots_[s].nameBtn); };
        addAndMakeVisible(slot.nameBtn);

        const char* pIds[3] = { "p1", "p2", "p3" };
        for (int k = 0; k < 3; ++k) {
            slot.knobs[k] = std::make_unique<rla::MipMapRotaryKnob>();
            addAndMakeVisible(*slot.knobs[k]);
            slot.attaches[k] = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
                proc_.getAPVTS(), pfx + pIds[k], *slot.knobs[k]);
        }
    }

    inKnob_.setReadoutSuffix(" dB");
    analogKnob_.setReadoutSuffix(" (< -40 dB)");
    outKnob_.setReadoutSuffix(" dB");
    addAndMakeVisible(inKnob_);
    addAndMakeVisible(analogKnob_);
    addAndMakeVisible(outKnob_);
    inAttach_     = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(proc_.getAPVTS(), "input_db",  inKnob_);
    analogAttach_ = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(proc_.getAPVTS(), "analog",    analogKnob_);
    outAttach_    = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(proc_.getAPVTS(), "output_db", outKnob_);

    powerBtn_.setColour(juce::TextButton::buttonColourId, juce::Colour(0xff2c1a1c));
    powerBtn_.setColour(juce::TextButton::buttonOnColourId, juce::Colour(0xff4a181d));
    powerBtn_.setColour(juce::TextButton::textColourOffId, juce::Colour(0xfff5b9b9));
    powerBtn_.setColour(juce::TextButton::textColourOnId, juce::Colour(0xffffdede));
    powerBtn_.setClickingTogglesState(true);
    addAndMakeVisible(powerBtn_);
    powerAttach_ = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(proc_.getAPVTS(), "power", powerBtn_);

    addAndMakeVisible(meterIn_);
    addAndMakeVisible(meterOut_);

    proc_.getAPVTS().addParameterListener("amp_model", this);
    proc_.getAPVTS().addParameterListener("fx_open", this);
    for (int s = 0; s < 3; ++s) {
        proc_.getAPVTS().addParameterListener("fx" + juce::String(s) + "_type", this);
        proc_.getAPVTS().addParameterListener("fx" + juce::String(s) + "_bypass", this);
    }

    setResizeLimits(720, 476, 1200, 900);
    applyBoundedSize();
    rebuildModelView();
    updateTimer();
}

void Ampli7SoloEditor::visibilityChanged() { updateTimer(); }
void Ampli7SoloEditor::parentHierarchyChanged() { updateTimer(); }
void Ampli7SoloEditor::updateTimer() {
    if (isShowing()) startTimerHz(25);
    else stopTimer();
}

void Ampli7SoloEditor::applyBoundedSize() {
    int w = kSoloW, h = kSoloH;
    if (const auto* d = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay()) {
        const auto ua = d->userArea;
        if (!ua.isEmpty()) {
            const float maxArea = static_cast<float>(ua.getWidth()) * static_cast<float>(ua.getHeight()) * 0.45f;
            float s = std::min(1.0f, std::sqrt(maxArea / static_cast<float>(w * h)));
            s = std::min(s, (ua.getWidth() * 0.90f) / static_cast<float>(w));
            s = std::min(s, (ua.getHeight() * 0.90f) / static_cast<float>(h));
            w = juce::jmax(720, static_cast<int>(std::floor(w * s)));
            h = juce::jmax(476, static_cast<int>(std::floor(h * s)));
        }
    }
    setSize(w, h);
}

Ampli7SoloEditor::~Ampli7SoloEditor() {
    stopTimer();
    proc_.getAPVTS().removeParameterListener("amp_model", this);
    proc_.getAPVTS().removeParameterListener("fx_open", this);
    for (int s = 0; s < 3; ++s) {
        proc_.getAPVTS().removeParameterListener("fx" + juce::String(s) + "_type", this);
        proc_.getAPVTS().removeParameterListener("fx" + juce::String(s) + "_bypass", this);
    }
}

void Ampli7SoloEditor::parameterChanged(const juce::String& paramID, float) {
    juce::MessageManager::callAsync([safeThis = juce::Component::SafePointer<Ampli7SoloEditor>(this), paramID] {
        if (!safeThis) return;
        safeThis->rebuildModelView();
    });
}

void Ampli7SoloEditor::rebuildModelView() {
    curModelIdx_ = juce::jlimit(0, 7, static_cast<int>(proc_.getAPVTS().getRawParameterValue("amp_model")->load()));
    fxDrawerOpen_ = proc_.getAPVTS().getRawParameterValue("fx_open")->load() > 0.5f;

    const auto& meta = rla::getAmpCatalog()[curModelIdx_];
    for (int i = 0; i < 7; ++i) {
        ampKnobs_[i]->setKnobMipMap(knobMips_[curModelIdx_]);
        ampKnobs_[i]->setLabel(meta.knobLabels[i]);
        ampKnobs_[i]->setVisible(i < meta.numKnobs);
    }
    inKnob_.setKnobMipMap(knobMips_[curModelIdx_]);
    analogKnob_.setKnobMipMap(knobMips_[curModelIdx_]);
    outKnob_.setKnobMipMap(knobMips_[curModelIdx_]);

    const auto& pCat = rla::getPedalCatalog();
    for (int s = 0; s < 3; ++s) {
        const auto pfx = "fx" + juce::String(s) + "_";
        const int fxType = juce::jlimit(0, 28, static_cast<int>(proc_.getAPVTS().getRawParameterValue(pfx + "type")->load()));
        const bool byp = proc_.getAPVTS().getRawParameterValue(pfx + "bypass")->load() > 0.5f;
        const auto& pMeta = pCat[fxType];

        fxSlots_[s].ledBtn.setVisible(fxType > 0);
        fxSlots_[s].nameBtn.setButtonText(fxType > 0 ? juce::String(pMeta.name).toUpperCase() : "+ SELECT EFFECT");
        fxSlots_[s].nameBtn.setColour(juce::TextButton::buttonColourId, juce::Colour(0xff14171d));
        fxSlots_[s].nameBtn.setColour(juce::TextButton::textColourOffId, fxType > 0 ? juce::Colour(0xfff0cf86) : juce::Colour(0xff9bb0c9));
        fxSlots_[s].nameBtn.setAlpha(0.94f);
        fxSlots_[s].ledBtn.setAlpha(byp ? 0.25f : 0.90f);

        for (int k = 0; k < 3; ++k) {
            fxSlots_[s].knobs[k]->setKnobMipMap(knobMips_[curModelIdx_]);
            fxSlots_[s].knobs[k]->setVisible(fxType > 0 && k < juce::jmax(2, juce::jmin(3, pMeta.numParams)));
            if (k < pMeta.numParams) fxSlots_[s].knobs[k]->setLabel(pMeta.paramLabels[k]);
        }
    }

    const bool pwr = proc_.getAPVTS().getRawParameterValue("power")->load() > 0.5f;
    powerBtn_.setButtonText(pwr ? "POWER: ON" : "POWER: OFF");

    resized();
    repaint();
}

void Ampli7SoloEditor::openFxPickerForSlot(int slotIndex, juce::Component* anchor) {
    juce::PopupMenu menu;
    menu.addItem(99, "+ Vider ce slot (+ SELECT EFFECT)");
    menu.addSeparator();
    const int choices[] = { 1, 2, 4, 21, 25, 12, 7, 16, 18, 28 };
    const auto& pCat = rla::getPedalCatalog();
    for (int id : choices) {
        menu.addItem(id, pCat[id].name);
    }
    menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(anchor),
        [safeThis = juce::Component::SafePointer<Ampli7SoloEditor>(this), slotIndex](int chosen) {
            if (!safeThis || chosen == 0) return;
            const auto pfx = "fx" + juce::String(slotIndex) + "_";
            auto* prm = safeThis->proc_.getAPVTS().getParameter(pfx + "type");
            const int val = (chosen == 99) ? 0 : chosen;
            prm->setValueNotifyingHost(prm->convertTo0to1(static_cast<float>(val)));
        });
}

void Ampli7SoloEditor::openSettingsDialog() {
    auto* comp = new juce::Label("info",
        juce::String::fromUTF8("Suite Ampli 7 \xE2\x80\x94 Ampli 7 Solo\n"
        "Editeur : Room Labs Audio\n"
        "Moteur DSP : 8 amplis sans marque deposee + 3 slots FX\n"
        "Souffle analogique calibre strictement < -40 dB\n"
        "Protection dynamique : Compresseur doux + Limiteur -0,2 dB + Brickwall -0,1 dB\n"
        "Rendu graphique : JUCE HighResamplingQuality + MipMapImage\n\n"
        "(C) 2026 Room Labs Audio  |  (P) 2026 Room Labs Audio"));
    comp->setJustificationType(juce::Justification::centredLeft);
    comp->setColour(juce::Label::textColourId, juce::Colour(0xffe6ecf2));
    comp->setFont(juce::Font(juce::FontOptions(13.0f)));
    comp->setSize(420, 195);
    juce::CallOutBox::launchAsynchronously(std::unique_ptr<juce::Component>(comp),
                                           settingsBtn_.getScreenBounds(), nullptr);
}

void Ampli7SoloEditor::resized() {
    if (!ampKnobs_[0] || !fxSlots_[0].knobs[0]) return;
    const float w = static_cast<float>(getWidth());
    const float h = static_cast<float>(getHeight());
    const float pad = 12.0f;

    headerArea_ = { pad, pad, w - pad * 2.0f, juce::jmax(40.0f, (w - pad * 2.0f) * (45.0f / 922.0f)) };
    fxToggleBtn_.setBounds(headerArea_.getX() + headerArea_.getWidth() * 0.448f,
                           headerArea_.getY() + headerArea_.getHeight() * 0.16f,
                           headerArea_.getWidth() * 0.098f,
                           headerArea_.getHeight() * 0.68f);
    modelBox_.setBounds(headerArea_.getX() + headerArea_.getWidth() * 0.610f,
                        headerArea_.getY() + headerArea_.getHeight() * 0.18f,
                        headerArea_.getWidth() * 0.128f,
                        headerArea_.getHeight() * 0.64f);
    presetBox_.setBounds(headerArea_.getX() + headerArea_.getWidth() * 0.810f,
                         headerArea_.getY() + headerArea_.getHeight() * 0.18f,
                         headerArea_.getWidth() * 0.098f,
                         headerArea_.getHeight() * 0.64f);
    settingsBtn_.setBounds(headerArea_.getX() + headerArea_.getWidth() * 0.916f,
                           headerArea_.getY() + headerArea_.getHeight() * 0.16f,
                           headerArea_.getWidth() * 0.032f,
                           headerArea_.getHeight() * 0.68f);

    const float stripH = 74.0f;
    const float footerH = 30.0f;
    const float stageH = h - headerArea_.getBottom() - stripH - footerH - 22.0f;

    const float maxStageW = w - pad * 2.0f;
    const float ampAspect = 486.0f / 204.0f;
    const float fxAspect  = 242.0f / 72.0f;
    const float totalRatio = fxDrawerOpen_ ? (1.0f / ampAspect + 0.96f / fxAspect) : (1.0f / ampAspect);
    const float stageW = juce::jmin(maxStageW, juce::jmax(360.0f, stageH / totalRatio));

    const float ampH = stageW / ampAspect;
    ampArea_ = { (w - stageW) * 0.5f, headerArea_.getBottom() + 8.0f, stageW, ampH };

    const auto& meta = rla::getAmpCatalog()[curModelIdx_];
    for (int i = 0; i < meta.numKnobs; ++i) {
        const float ksz = ampArea_.getWidth() * (meta.knobSize / 100.0f);
        const float kx  = ampArea_.getX() + ampArea_.getWidth() * (meta.knobXs[i] / 100.0f);
        const float ky  = ampArea_.getY() + ampArea_.getHeight() * (meta.knobY / 100.0f);
        ampKnobs_[i]->setBounds(juce::Rectangle<float>(kx - ksz * 0.5f, ky - ksz * 0.5f, ksz, ksz).toNearestInt());
    }

    if (fxDrawerOpen_) {
        const float fw = stageW * 0.985f;
        const float fh = fw / fxAspect;
        fxArea_ = { (w - fw) * 0.5f, ampArea_.getBottom() - 8.0f, fw, fh };
        const float slotXs[3] = { 0.097f, 0.369f, 0.641f };
        for (int s = 0; s < 3; ++s) {
            juce::Rectangle<float> sr(fxArea_.getX() + fw * slotXs[s], fxArea_.getY() + fh * 0.155f,
                                      fw * 0.262f, fh * 0.675f);
            fxSlots_[s].ledBtn.setBounds(sr.getX() + 4, sr.getY() + 4, 14, 14);
            fxSlots_[s].nameBtn.setBounds(sr.getX() + 20, sr.getY() + 2, sr.getWidth() - 24, sr.getHeight() * 0.28f);

            const int nVis = (fxSlots_[s].knobs[2]->isVisible() ? 3 : 2);
            for (int k = 0; k < nVis; ++k) {
                const float xp = (nVis == 3) ? (0.255f + k * 0.245f) : (0.355f + k * 0.290f);
                const float ksz = sr.getWidth() * 0.175f;
                fxSlots_[s].knobs[k]->setBounds(
                    juce::Rectangle<float>(sr.getX() + sr.getWidth() * xp - ksz * 0.5f,
                                           sr.getY() + sr.getHeight() * 0.54f - ksz * 0.5f, ksz, ksz).toNearestInt());
            }
        }
    } else {
        fxArea_ = {};
        for (int s = 0; s < 3; ++s) {
            fxSlots_[s].ledBtn.setBounds(0, 0, 0, 0);
            fxSlots_[s].nameBtn.setBounds(0, 0, 0, 0);
            for (auto& kn : fxSlots_[s].knobs) kn->setBounds(0, 0, 0, 0);
        }
    }

    stripArea_ = { pad, h - footerH - stripH - 6.0f, w - pad * 2.0f, stripH };
    const float dialSz = 42.0f;
    inKnob_.setBounds(static_cast<int>(stripArea_.getX() + 20), static_cast<int>(stripArea_.getCentreY() - 18), static_cast<int>(dialSz), static_cast<int>(dialSz));
    analogKnob_.setBounds(static_cast<int>(stripArea_.getX() + 100), static_cast<int>(stripArea_.getCentreY() - 18), static_cast<int>(dialSz), static_cast<int>(dialSz));
    outKnob_.setBounds(static_cast<int>(stripArea_.getX() + 180), static_cast<int>(stripArea_.getCentreY() - 18), static_cast<int>(dialSz), static_cast<int>(dialSz));

    powerBtn_.setBounds(static_cast<int>(stripArea_.getRight() - 102), static_cast<int>(stripArea_.getCentreY() - 16), 90, 32);
    meterOut_.setBounds(static_cast<int>(stripArea_.getRight() - 122), static_cast<int>(stripArea_.getY() + 10), 10, static_cast<int>(stripH - 24));
    meterIn_.setBounds(static_cast<int>(stripArea_.getRight() - 140), static_cast<int>(stripArea_.getY() + 10), 10, static_cast<int>(stripH - 24));
}

void Ampli7SoloEditor::paint(juce::Graphics& g) {
    juce::ColourGradient bgGrad(juce::Colour(0xff1a2532), 0.0f, 0.0f,
                                juce::Colour(0xff0d131b), 0.0f, static_cast<float>(getHeight()), false);
    g.setGradientFill(bgGrad);
    g.fillAll();

    headerMip_.draw(g, headerArea_, juce::RectanglePlacement::stretchToFit);

    if (fxDrawerOpen_ && !fxArea_.isEmpty()) {
        fxMips_[curModelIdx_].draw(g, fxArea_, juce::RectanglePlacement::stretchToFit);
        for (int s = 0; s < 3; ++s) {
            const auto pfx = "fx" + juce::String(s) + "_";
            const int fxType = static_cast<int>(proc_.getAPVTS().getRawParameterValue(pfx + "type")->load());
            const bool byp = proc_.getAPVTS().getRawParameterValue(pfx + "bypass")->load() > 0.5f;
            auto lb = fxSlots_[s].ledBtn.getBounds().toFloat().reduced(2.5f);
            if (fxType > 0) {
                g.setColour(byp ? juce::Colour(0xff2a1414) : juce::Colour(0xffff5d2a));
                g.fillEllipse(lb);
            }
        }
    }

    ampMips_[curModelIdx_].draw(g, ampArea_, juce::RectanglePlacement::stretchToFit);

    // VU-metre analogique sur modeles 1 & 2
    const auto& meta = rla::getAmpCatalog()[curModelIdx_];
    if (meta.hasVu) {
        const float px = ampArea_.getX() + ampArea_.getWidth() * (meta.vuLeftPct / 100.0f);
        const float py = ampArea_.getY() + ampArea_.getHeight() * (1.0f - meta.vuBottomPct / 100.0f);
        const float len = ampArea_.getHeight() * 0.14f;
        const float angle = (-0.52f + juce::jlimit(0.0f, 1.0f, outLevelForVu_) * 0.96f);
        g.setColour(juce::Colour(0xff1a120b));
        g.drawLine(px, py, px + std::sin(angle) * len, py - std::cos(angle) * len, 2.0f);
    }

    // Bande inferieure hardware
    g.setColour(juce::Colour(0xff15191f));
    g.fillRoundedRectangle(stripArea_, 7.0f);
    g.setColour(juce::Colour(0x22ffffff));
    g.drawRoundedRectangle(stripArea_, 7.0f, 1.0f);

    g.setFont(juce::Font(juce::FontOptions(12.0f, juce::Font::bold)));
    g.setColour(juce::Colour(0xffc5ced9));
    g.drawFittedText("INPUT",  inKnob_.getX() - 8,     static_cast<int>(stripArea_.getY() + 3), inKnob_.getWidth() + 16, 14, juce::Justification::centred, 1);
    g.drawFittedText("ANALOG", analogKnob_.getX() - 8, static_cast<int>(stripArea_.getY() + 3), analogKnob_.getWidth() + 16, 14, juce::Justification::centred, 1);
    g.drawFittedText("OUTPUT", outKnob_.getX() - 8,    static_cast<int>(stripArea_.getY() + 3), outKnob_.getWidth() + 16, 14, juce::Justification::centred, 1);

    const float analogVal = proc_.getAPVTS().getRawParameterValue("analog")->load();
    const float analogDb = -65.0f + analogVal * 24.0f;
    g.setFont(juce::Font(juce::FontOptions(12.0f)));
    g.setColour(juce::Colour(0xffe2be76));
    g.drawFittedText(juce::String(analogDb, 1) + " dB", analogKnob_.getX() - 14, analogKnob_.getBottom() - 2, analogKnob_.getWidth() + 28, 14, juce::Justification::centred, 1);

    // Chaine de protection dynamique 3 etages
    juce::Rectangle<float> chainBox(stripArea_.getX() + 250.0f, stripArea_.getY() + 12.0f,
                                    stripArea_.getWidth() - 410.0f, stripArea_.getHeight() - 24.0f);
    g.setColour(juce::Colour(0x99080b10));
    g.fillRoundedRectangle(chainBox, 5.0f);
    g.setColour(juce::Colour(0x18ffffff));
    g.drawRoundedRectangle(chainBox, 5.0f, 1.0f);

    g.setFont(juce::Font(juce::FontOptions(12.0f, juce::Font::bold)));
    g.setColour(juce::Colour(0xffdce5ef));
    const juce::String chainTxt =
        "Protection 3 Etages :  [1] Comp Doux (" + juce::String(compGrDb_, 1) + " dB)"
        "  |  [2] Limiteur -0,2 dB (" + juce::String(lim1GrDb_, 1) + " dB)"
        "  |  [3] Brickwall -0,1 dB";
    g.drawFittedText(chainTxt, chainBox.toNearestInt().reduced(6, 2), juce::Justification::centred, 1);

    // Badge Room Labs Audio en bas a droite
    int badgeSize = 0;
    if (const char* badgeBytes = BinaryData::getNamedResource("rl_eprouvette_mask_png", badgeSize)) {
        const auto badgeRect = juce::Rectangle<float>(static_cast<float>(getWidth()) - 196.0f,
                                                      static_cast<float>(getHeight()) - 28.0f, 184.0f, 22.0f);
        rl::paintBadge(g, badgeRect, juce::Colour(0xffe0c178), badgeBytes, badgeSize);
    }

    g.setFont(juce::Font(juce::FontOptions(12.0f)));
    g.setColour(juce::Colour(0xff8e9bae));
    g.drawFittedText(juce::String::fromUTF8("Ampli 7 Solo  \xE2\x80\xA2  Rendu MipMap + HighResamplingQuality  \xE2\x80\xA2  Analog < -40 dB"),
                     14, getHeight() - 26, getWidth() - 220, 18, juce::Justification::centredLeft, 1);
}

void Ampli7SoloEditor::timerCallback() {
    if (!isShowing()) return;
    const auto t = proc_.getTelemetry();
    const float inPk  = juce::jmax(t.inPeakL, t.inPeakR);
    const float outPk = juce::jmax(t.outPeakL, t.outPeakR);
    meterIn_.setLevel(inPk);
    meterOut_.setLevel(outPk);
    outLevelForVu_ = outLevelForVu_ * 0.72f + outPk * 0.28f;
    compGrDb_  = t.compGrDb;
    lim1GrDb_  = t.lim1GrDb;
    brickGrDb_ = t.brickwallGrDb;
    repaint();
}
