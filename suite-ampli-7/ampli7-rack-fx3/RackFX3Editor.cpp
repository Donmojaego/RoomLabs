#include "RackFX3Editor.h"
#include <BinaryData.h>
#include <cmath>

namespace {
constexpr int kRackW = 1040;
constexpr int kRackH = 710;

juce::String midiNoteName(int midi) {
    if (midi < 0) return "--";
    static const char* kNotes[12] = { "C","C#","D","D#","E","F","F#","G","G#","A","A#","B" };
    return juce::String(kNotes[midi % 12]) + juce::String((midi / 12) - 1);
}
} // namespace

Ampli7RackFX3Editor::Ampli7RackFX3Editor(Ampli7RackFX3Processor& p)
    : AudioProcessorEditor(p), proc_(p)
{
    chassis5Mip_.buildFrom(rla::loadBinaryPng("rack_5slot_chassis_png"));
    tuner3UMip_.buildFrom(rla::loadBinaryPng("rack_tuner_3u_png"));
    amp3UMip_.buildFrom(rla::loadBinaryPng("rack_amp_3u_png"));
    stripCleanMip_.buildFrom(rla::loadBinaryPng("rack_global_strip_clean_png"));
    drawer2UMip_.buildFrom(rla::loadBinaryPng("rack_pedal_fx_drawer_bg_png"));
    emptyPedalMip_.buildFrom(rla::loadBinaryPng("rack_empty_pedal_png"));
    pedalMips_[0] = emptyPedalMip_;

    for (int i = 1; i <= 28; ++i) {
        const auto num = juce::String(i).paddedLeft('0', 2);
        pedalMips_[i].buildFrom(rla::loadBinaryPng(("pedal_" + num + "_png").toRawUTF8()));
    }
    for (int i = 0; i < 8; ++i) {
        ampMips_[i].buildFrom(rla::loadBinaryPng(("amp_head_0" + juce::String(i + 1) + "_png").toRawUTF8()));
    }

    rackKnobMip_ = std::make_shared<rla::MipMapImage>(rla::loadBinaryPng("rack_knob_png"));
    pkCream_     = std::make_shared<rla::MipMapImage>(rla::loadBinaryPng("pknob_cream_png"));
    pkOrange_    = std::make_shared<rla::MipMapImage>(rla::loadBinaryPng("pknob_orange_png"));
    pkSilver_    = std::make_shared<rla::MipMapImage>(rla::loadBinaryPng("pknob_silver_png"));
    pkBlack_     = std::make_shared<rla::MipMapImage>(rla::loadBinaryPng("pknob_black_png"));
    pkCopper_    = std::make_shared<rla::MipMapImage>(rla::loadBinaryPng("pknob_copper_png"));
    pkPointer_   = std::make_shared<rla::MipMapImage>(rla::loadBinaryPng("pknob_pointer_png"));

    auto setViewMode = [this](int v) {
        if (auto* prm = proc_.getAPVTS().getParameter("view_mode"))
            prm->setValueNotifyingHost(prm->convertTo0to1(static_cast<float>(v)));
    };

    auto setupTab = [&](juce::TextButton& b, int v) {
        b.setColour(juce::TextButton::buttonColourId, juce::Colour(0xff1a1f26));
        b.setColour(juce::TextButton::buttonOnColourId, juce::Colour(0xff1f5d36));
        b.setColour(juce::TextButton::textColourOffId, juce::Colour(0xffb4c0ce));
        b.setColour(juce::TextButton::textColourOnId, juce::Colour(0xffdcffe8));
        b.onClick = [setViewMode, v] { setViewMode(v); };
        addAndMakeVisible(b);
    };
    setupTab(tabStomp_, 0); setupTab(tabTuner_, 1); setupTab(tabAmp_, 2);
    setupTab(stripStomp_, 0); setupTab(stripAmp_, 2); setupTab(stripTuner_, 1);

    settingsBtn_.setColour(juce::TextButton::buttonColourId, juce::Colour(0xff212731));
    settingsBtn_.setColour(juce::TextButton::textColourOffId, juce::Colour(0xffdce4ee));
    settingsBtn_.onClick = [this] { openSettingsDialog(); };
    addAndMakeVisible(settingsBtn_);

    for (auto* hb : { &syncBtn_, &tapBtn_, &routingBtn_, &muteBtn_, &bypassBtn_ }) {
        hb->setAlpha(0.06f);
        addAndMakeVisible(*hb);
    }
    for (auto* tb : { &tunerRefBtn_, &tunerMuteBtn_ }) {
        tb->setColour(juce::TextButton::buttonColourId, juce::Colour(0xff1c232e));
        tb->setColour(juce::TextButton::textColourOffId, juce::Colour(0xffe2e8f0));
        addAndMakeVisible(*tb);
    }
    syncAtt_    = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(proc_.getAPVTS(), "sync_tempo", syncBtn_);
    routingAtt_ = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(proc_.getAPVTS(), "pre_post",   routingBtn_);
    muteAtt_    = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(proc_.getAPVTS(), "mute",       muteBtn_);
    bypassAtt_  = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(proc_.getAPVTS(), "bypass_all", bypassBtn_);
    tunerMuteAtt_ = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(proc_.getAPVTS(), "tuner_mute", tunerMuteBtn_);

    tapBtn_.onClick = [this] {
        const double now = juce::Time::getMillisecondCounterHiRes();
        if (lastTapMs_ > 0.0) {
            const double diff = now - lastTapMs_;
            if (diff > 240.0 && diff < 1600.0) {
                const float bpm = static_cast<float>(juce::jlimit(40.0, 240.0, 60000.0 / diff));
                if (auto* tp = proc_.getAPVTS().getParameter("tempo_bpm"))
                    tp->setValueNotifyingHost(tp->convertTo0to1(bpm));
            }
        }
        lastTapMs_ = now;
    };
    tunerRefBtn_.onClick = [this] {
        static constexpr float kRefs[7] = { 432.f, 438.f, 440.f, 442.f, 444.f, 448.f, 450.f };
        const float cur = proc_.getAPVTS().getRawParameterValue("tuner_ref_hz")->load();
        int idx = 2;
        for (int i = 0; i < 7; ++i) if (std::abs(kRefs[i] - cur) < 0.6f) { idx = i; break; }
        const float next = kRefs[(idx + 1) % 7];
        if (auto* rp = proc_.getAPVTS().getParameter("tuner_ref_hz"))
            rp->setValueNotifyingHost(rp->convertTo0to1(next));
        rebuildViewState();
    };

    globalInKnob_.setKnobMipMap(rackKnobMip_);  globalInKnob_.setReadoutSuffix(" dB");
    globalOutKnob_.setKnobMipMap(rackKnobMip_); globalOutKnob_.setReadoutSuffix(" dB");
    addAndMakeVisible(globalInKnob_);
    addAndMakeVisible(globalOutKnob_);
    globalInAtt_  = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(proc_.getAPVTS(), "input_db",  globalInKnob_);
    globalOutAtt_ = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(proc_.getAPVTS(), "output_db", globalOutKnob_);

    addAndMakeVisible(stripLedL_);
    addAndMakeVisible(stripLedR_);
    addAndMakeVisible(sideInL_);  addAndMakeVisible(sideInR_);
    addAndMakeVisible(sideOutL_); addAndMakeVisible(sideOutR_);

    for (int s = 0; s < 5; ++s) {
        bayHits_[s].headerTagBtn.setColour(juce::TextButton::buttonColourId, juce::Colour(0xff10141a));
        bayHits_[s].headerTagBtn.setColour(juce::TextButton::textColourOffId, juce::Colour(0xffe4ebf2));
        bayHits_[s].headerTagBtn.setTooltip("Cliquer pour choisir / remplacer la pedale");
        bayHits_[s].headerTagBtn.onClick = [this, s] {
            selectedSlot_ = s;
            openPedalCatalogModal(s);
        };
        addAndMakeVisible(bayHits_[s].headerTagBtn);

        bayHits_[s].footswitchBtn.setAlpha(0.04f);
        bayHits_[s].footswitchBtn.setTooltip("Footswitch : Activer / Bypasser");
        bayHits_[s].footswitchBtn.onClick = [this, s] {
            selectedSlot_ = s;
            const auto pfx = "slot" + juce::String(s) + "_";
            if (auto* bp = proc_.getAPVTS().getParameter(pfx + "bypass")) {
                bp->setValueNotifyingHost(bp->getValue() > 0.5f ? 0.0f : 1.0f);
            }
            rebuildInspectorAttachments();
        };
        addAndMakeVisible(bayHits_[s].footswitchBtn);
    }

    for (int k = 0; k < 6; ++k) {
        inspKnobs_[k] = std::make_unique<rla::MipMapRotaryKnob>();
        inspKnobs_[k]->setKnobMipMap(rackKnobMip_);
        addAndMakeVisible(*inspKnobs_[k]);
    }
    inspBypassBtn_.setColour(juce::TextButton::buttonColourId, juce::Colour(0xff1d232b));
    inspBypassBtn_.onClick = [this] {
        const auto pfx = "slot" + juce::String(selectedSlot_) + "_";
        if (auto* bp = proc_.getAPVTS().getParameter(pfx + "bypass"))
            bp->setValueNotifyingHost(bp->getValue() > 0.5f ? 0.0f : 1.0f);
        rebuildInspectorAttachments();
    };
    inspLeftBtn_.setColour(juce::TextButton::buttonColourId, juce::Colour(0xff262c35));
    inspLeftBtn_.onClick = [this] {
        if (selectedSlot_ > 0) { proc_.swapPedalSlots(selectedSlot_, selectedSlot_ - 1); selectedSlot_--; rebuildInspectorAttachments(); }
    };
    inspRightBtn_.setColour(juce::TextButton::buttonColourId, juce::Colour(0xff262c35));
    inspRightBtn_.onClick = [this] {
        if (selectedSlot_ < 4) { proc_.swapPedalSlots(selectedSlot_, selectedSlot_ + 1); selectedSlot_++; rebuildInspectorAttachments(); }
    };
    inspSwapBtn_.setColour(juce::TextButton::buttonColourId, juce::Colour(0xff262c35));
    inspSwapBtn_.setColour(juce::TextButton::textColourOffId, juce::Colour(0xfff3cf7c));
    inspSwapBtn_.onClick = [this] { openPedalCatalogModal(selectedSlot_); };

    addAndMakeVisible(inspBypassBtn_);
    addAndMakeVisible(inspLeftBtn_);
    addAndMakeVisible(inspRightBtn_);
    addAndMakeVisible(inspSwapBtn_);

    // View 3 controls
    auto styleCombo = [](juce::ComboBox& c) {
        c.setColour(juce::ComboBox::backgroundColourId, juce::Colour(0xff171b20));
        c.setColour(juce::ComboBox::textColourId, juce::Colour(0xffe4eaf0));
        c.setColour(juce::ComboBox::arrowColourId, juce::Colour(0xffd6ab56));
    };
    for (const auto& m : rla::getAmpCatalog()) ampModelBox_.addItem(m.name, m.id);
    cabTypeBox_.addItemList({ "Bypass", "4x12 Brit Closed", "4x12 Modern Recto", "2x12 Open Vintage", "1x12 Tweed Combo", "8x10 Bass Stack", "1x15 Sub Bass" }, 1);
    micTypeBox_.addItemList({ "Dyn 57 / On-Axis", "Cond 87", "Ribbon 121", "Dyn 421" }, 1);
    styleCombo(ampModelBox_); styleCombo(cabTypeBox_); styleCombo(micTypeBox_);
    addAndMakeVisible(ampModelBox_); addAndMakeVisible(cabTypeBox_); addAndMakeVisible(micTypeBox_);
    ampAtt_ = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(proc_.getAPVTS(), "amp_model", ampModelBox_);
    cabAtt_ = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(proc_.getAPVTS(), "cab_type", cabTypeBox_);
    micAtt_ = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(proc_.getAPVTS(), "mic_type", micTypeBox_);

    for (auto* k : { &analogKnob_, &airKnob_, &delayKnob_, &cabVolKnob_, &panKnob_ }) {
        k->setKnobMipMap(rackKnobMip_);
        addAndMakeVisible(*k);
    }
    analogAtt_ = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(proc_.getAPVTS(), "analog",       analogKnob_);
    airAtt_    = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(proc_.getAPVTS(), "cab_air",      airKnob_);
    delayAtt_  = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(proc_.getAPVTS(), "cab_delay_ms", delayKnob_);
    cabVolAtt_ = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(proc_.getAPVTS(), "cab_vol_db",   cabVolKnob_);
    panAtt_    = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(proc_.getAPVTS(), "cab_pan",      panKnob_);

    proc_.getAPVTS().addParameterListener("view_mode", this);
    proc_.getAPVTS().addParameterListener("amp_model", this);
    for (int s = 0; s < 5; ++s) {
        proc_.getAPVTS().addParameterListener("slot" + juce::String(s) + "_id", this);
        proc_.getAPVTS().addParameterListener("slot" + juce::String(s) + "_bypass", this);
    }

    setResizeLimits(760, 520, 1200, 900);
    applyBoundedSize();
    rebuildViewState();
    rebuildInspectorAttachments();
    updateTimer();
}

void Ampli7RackFX3Editor::visibilityChanged() { updateTimer(); }
void Ampli7RackFX3Editor::parentHierarchyChanged() { updateTimer(); }
void Ampli7RackFX3Editor::updateTimer() {
    if (isShowing()) startTimerHz(25);
    else stopTimer();
}

void Ampli7RackFX3Editor::applyBoundedSize() {
    int w = kRackW, h = kRackH;
    if (const auto* d = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay()) {
        const auto ua = d->userArea;
        if (!ua.isEmpty()) {
            const float maxArea = static_cast<float>(ua.getWidth()) * static_cast<float>(ua.getHeight()) * 0.45f;
            float s = std::min(1.0f, std::sqrt(maxArea / static_cast<float>(w * h)));
            s = std::min(s, (ua.getWidth() * 0.90f) / static_cast<float>(w));
            s = std::min(s, (ua.getHeight() * 0.90f) / static_cast<float>(h));
            w = juce::jmax(760, static_cast<int>(std::floor(w * s)));
            h = juce::jmax(520, static_cast<int>(std::floor(h * s)));
        }
    }
    setSize(w, h);
}

Ampli7RackFX3Editor::~Ampli7RackFX3Editor() {
    stopTimer();
    proc_.getAPVTS().removeParameterListener("view_mode", this);
    proc_.getAPVTS().removeParameterListener("amp_model", this);
    for (int s = 0; s < 5; ++s) {
        proc_.getAPVTS().removeParameterListener("slot" + juce::String(s) + "_id", this);
        proc_.getAPVTS().removeParameterListener("slot" + juce::String(s) + "_bypass", this);
    }
}

void Ampli7RackFX3Editor::parameterChanged(const juce::String&, float) {
    juce::MessageManager::callAsync([safe = juce::Component::SafePointer<Ampli7RackFX3Editor>(this)] {
        if (safe) { safe->rebuildViewState(); safe->rebuildInspectorAttachments(); }
    });
}

void Ampli7RackFX3Editor::rebuildViewState() {
    curView_ = juce::jlimit(0, 2, static_cast<int>(proc_.getAPVTS().getRawParameterValue("view_mode")->load()));
    auto setAct = [this](juce::TextButton& b, bool act) {
        b.setColour(juce::TextButton::buttonColourId, act ? juce::Colour(0xff23693d) : juce::Colour(0xff1a1f26));
        b.setColour(juce::TextButton::textColourOffId, act ? juce::Colour(0xffdcffe8) : juce::Colour(0xffb4c0ce));
    };
    setAct(tabStomp_, curView_ == 0);   setAct(stripStomp_, curView_ == 0);
    setAct(tabTuner_, curView_ == 1);   setAct(stripTuner_, curView_ == 1);
    setAct(tabAmp_,   curView_ == 2);   setAct(stripAmp_,   curView_ == 2);

    const bool isStomp = (curView_ == 0);
    const bool isTuner = (curView_ == 1);
    const bool isAmp   = (curView_ == 2);

    const auto& pCat = rla::getPedalCatalog();
    for (int s = 0; s < 5; ++s) {
        const auto pfx = "slot" + juce::String(s) + "_";
        const int pid = juce::jlimit(0, 28, static_cast<int>(proc_.getAPVTS().getRawParameterValue(pfx + "id")->load()));
        const auto& pm = pCat[pid];
        bayHits_[s].headerTagBtn.setButtonText(pid > 0 ? (juce::String(pid).paddedLeft('0', 2) + juce::String::fromUTF8(" \xC2\xB7 ") + juce::String(pm.name).toUpperCase()) : "+ SELECT");
        bayHits_[s].headerTagBtn.setVisible(isStomp);
        bayHits_[s].footswitchBtn.setVisible(isStomp && pid > 0);
        const bool sel = (s == selectedSlot_);
        bayHits_[s].headerTagBtn.setColour(juce::TextButton::buttonColourId, sel ? juce::Colour(0xff3e3115) : juce::Colour(0xff10141a));
        bayHits_[s].headerTagBtn.setColour(juce::TextButton::textColourOffId, sel ? juce::Colour(0xfff6d78b) : juce::Colour(0xffe4ebf2));
    }

    for (auto& kn : inspKnobs_) kn->setVisible(isStomp);
    inspBypassBtn_.setVisible(isStomp); inspLeftBtn_.setVisible(isStomp);
    inspRightBtn_.setVisible(isStomp);  inspSwapBtn_.setVisible(isStomp);

    const float refHz = proc_.getAPVTS().getRawParameterValue("tuner_ref_hz")->load();
    const bool tMute = proc_.getAPVTS().getRawParameterValue("tuner_mute")->load() > 0.5f;
    tunerRefBtn_.setButtonText("REF : " + juce::String(static_cast<int>(std::round(refHz))) + " Hz");
    tunerMuteBtn_.setButtonText(tMute ? "MUTE WHILE TUNING : ON" : "MUTE WHILE TUNING : OFF");
    tunerMuteBtn_.setColour(juce::TextButton::buttonColourId, tMute ? juce::Colour(0xff23693d) : juce::Colour(0xff1c232e));
    tunerMuteBtn_.setColour(juce::TextButton::textColourOffId, tMute ? juce::Colour(0xffdcffe8) : juce::Colour(0xffe2e8f0));
    tunerRefBtn_.setVisible(isTuner);
    tunerMuteBtn_.setVisible(isTuner);

    ampModelBox_.setVisible(isAmp); cabTypeBox_.setVisible(isAmp); micTypeBox_.setVisible(isAmp);
    analogKnob_.setVisible(isAmp);  airKnob_.setVisible(isAmp);    delayKnob_.setVisible(isAmp);
    cabVolKnob_.setVisible(isAmp);  panKnob_.setVisible(isAmp);

    const bool showSideMeters = (isTuner || isAmp);
    sideInL_.setVisible(showSideMeters);  sideInR_.setVisible(showSideMeters);
    sideOutL_.setVisible(showSideMeters); sideOutR_.setVisible(showSideMeters);

    resized();
    repaint();
}

void Ampli7RackFX3Editor::rebuildInspectorAttachments() {
    for (auto& a : inspAttaches_) a.reset();
    const auto pfx = "slot" + juce::String(selectedSlot_) + "_";
    const int pid = juce::jlimit(0, 28, static_cast<int>(proc_.getAPVTS().getRawParameterValue(pfx + "id")->load()));
    const bool byp = proc_.getAPVTS().getRawParameterValue(pfx + "bypass")->load() > 0.5f;
    const auto& pm = rla::getPedalCatalog()[pid];

    std::shared_ptr<rla::MipMapImage> sprite = rackKnobMip_;
    if (std::strcmp(pm.knobSprite, "pknob_cream_png") == 0)        sprite = pkCream_;
    else if (std::strcmp(pm.knobSprite, "pknob_orange_png") == 0)  sprite = pkOrange_;
    else if (std::strcmp(pm.knobSprite, "pknob_silver_png") == 0)  sprite = pkSilver_;
    else if (std::strcmp(pm.knobSprite, "pknob_black_png") == 0)   sprite = pkBlack_;
    else if (std::strcmp(pm.knobSprite, "pknob_copper_png") == 0)  sprite = pkCopper_;
    else if (std::strcmp(pm.knobSprite, "pknob_pointer_png") == 0) sprite = pkPointer_;

    for (int k = 0; k < 6; ++k) {
        const bool vis = (curView_ == 0 && pid > 0 && k < pm.numParams);
        inspKnobs_[k]->setVisible(vis);
        inspKnobs_[k]->setKnobMipMap(sprite);
        if (k < pm.numParams) inspKnobs_[k]->setLabel(pm.paramLabels[k]);
        if (vis) {
            inspAttaches_[k] = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
                proc_.getAPVTS(), pfx + "p" + juce::String(k + 1), *inspKnobs_[k]);
        }
    }

    inspBypassBtn_.setVisible(curView_ == 0 && pid > 0);
    inspBypassBtn_.setButtonText(byp ? "BYPASS" : "ACTIF");
    inspBypassBtn_.setColour(juce::TextButton::textColourOffId, byp ? juce::Colour(0xff9aa7b8) : juce::Colour(0xff49f080));
    inspLeftBtn_.setEnabled(selectedSlot_ > 0);
    inspRightBtn_.setEnabled(selectedSlot_ < 4);
    resized();
    repaint();
}

void Ampli7RackFX3Editor::mouseDown(const juce::MouseEvent& e) {
    if (curView_ == 0) {
        const auto pt = e.position;
        for (int s = 0; s < 5; ++s) {
            if (bayRects_[s].contains(pt)) {
                selectedSlot_ = s;
                const int pid = static_cast<int>(proc_.getAPVTS().getRawParameterValue("slot" + juce::String(s) + "_id")->load());
                rebuildViewState();
                rebuildInspectorAttachments();
                if (pid == 0) openPedalCatalogModal(s);
                return;
            }
        }
    }
}

void Ampli7RackFX3Editor::openPedalCatalogModal(int slotIndex) {
    juce::PopupMenu menu;
    menu.addItem(99, "+ SLOT VIDE (+ SELECT PEDAL)");
    menu.addSeparator();

    const auto& pCat = rla::getPedalCatalog();
    juce::PopupMenu page1, page2, page3;
    for (int i = 1; i <= 28; ++i) {
        const auto label = juce::String(i).paddedLeft('0', 2) + ". " + pCat[i].name + " (" + pCat[i].category + ")";
        if (pCat[i].page == 0) page1.addItem(i, label);
        else if (pCat[i].page == 1) page2.addItem(i, label);
        else page3.addItem(i, label);
    }
    menu.addSubMenu("Feuille 1 (1-10 : Saturations, Wah & Mod)", page1);
    menu.addSubMenu("Feuille 2 (11-20 : Pitch, Delay & Reverb)", page2);
    menu.addSubMenu("Feuille 3 (21-28 : Dynamique, Harm & EQ)", page3);

    menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&bayHits_[slotIndex].headerTagBtn),
        [safe = juce::Component::SafePointer<Ampli7RackFX3Editor>(this), slotIndex](int chosen) {
            if (!safe || chosen == 0) return;
            const int pid = (chosen == 99) ? 0 : chosen;
            const auto pfx = "slot" + juce::String(slotIndex) + "_";
            if (auto* idP = safe->proc_.getAPVTS().getParameter(pfx + "id"))
                idP->setValueNotifyingHost(idP->convertTo0to1(static_cast<float>(pid)));
            if (auto* bpP = safe->proc_.getAPVTS().getParameter(pfx + "bypass"))
                bpP->setValueNotifyingHost(0.0f);
            safe->selectedSlot_ = slotIndex;
            safe->rebuildViewState();
            safe->rebuildInspectorAttachments();
        });
}

void Ampli7RackFX3Editor::openSettingsDialog() {
    auto* comp = new juce::Label("info",
        juce::String::fromUTF8("Suite Ampli 7 \xE2\x80\x94 Ampli 7 Rack FX 3\n"
        "Editeur : Room Labs Audio\n"
        "Rack 19\" 3 Vues (5 Slots parmi 28 pedales + Tiroir 2U reglage + Accordeur + 8 Amplis/Cab)\n"
        "Souffle analogique < -40 dB strict  \xE2\x80\xA2  Comp Doux + Limiteur -0,2 dB + Brickwall -0,1 dB\n"
        "Rendu graphique : JUCE HighResamplingQuality + MipMapImage\n\n"
        "(C) 2026 Room Labs Audio  |  (P) 2026 Room Labs Audio"));
    comp->setJustificationType(juce::Justification::centredLeft);
    comp->setColour(juce::Label::textColourId, juce::Colour(0xffe6ecf2));
    comp->setFont(juce::Font(juce::FontOptions(13.0f)));
    comp->setSize(450, 195);
    juce::CallOutBox::launchAsynchronously(std::unique_ptr<juce::Component>(comp),
                                           settingsBtn_.getScreenBounds(), nullptr);
}

void Ampli7RackFX3Editor::resized() {
    if (!inspKnobs_[0]) return;
    const float w = static_cast<float>(getWidth());
    const float h = static_cast<float>(getHeight());
    const float pad = 12.0f;
    const float footerH = 26.0f;

    topBarArea_ = { pad, 8.0f, w - pad * 2.0f, 34.0f };
    tabStomp_.setBounds(static_cast<int>(w * 0.34f), 11, 134, 28);
    tabTuner_.setBounds(static_cast<int>(w * 0.34f + 140), 11, 134, 28);
    tabAmp_.setBounds(static_cast<int>(w * 0.34f + 280), 11, 140, 28);
    settingsBtn_.setBounds(static_cast<int>(w - pad - 96), 11, 90, 28);

    const float availH = h - topBarArea_.getBottom() - footerH - 12.0f;
    // Uniform 3U stack aspect: 908 / (244 + 69 + 208) = 908 / 521 when in Stomp view
    const float totalUnitsH = 244.0f + 69.0f + 208.0f;
    const float rackW = juce::jmin(w - pad * 2.0f, availH * (908.0f / totalUnitsH));
    const float rx = (w - rackW) * 0.5f;
    const float ry = topBarArea_.getBottom() + 6.0f;

    const float h3U = rackW * (244.0f / 908.0f);
    const float hStrip = rackW * (69.0f / 908.0f);
    const float h2U = rackW * (208.0f / 908.0f);

    rack3uArea_   = { rx, ry, rackW, h3U };
    stripArea_    = { rx, rack3uArea_.getBottom() - 2.0f, rackW, hStrip };
    drawer2uArea_ = { rx, stripArea_.getBottom() - 2.0f, rackW, h2U };

    // Vue 1 Bays
    const float baysX[5] = { 0.0885f, 0.2405f, 0.3925f, 0.5445f, 0.6965f };
    for (int s = 0; s < 5; ++s) {
        bayRects_[s] = { rack3uArea_.getX() + rackW * baysX[s], rack3uArea_.getY() + h3U * 0.158f,
                         rackW * 0.137f, h3U * 0.735f };
        const float tagH = juce::jmax(18.0f, bayRects_[s].getHeight() * 0.16f);
        bayHits_[s].headerTagBtn.setBounds(bayRects_[s].getX(), bayRects_[s].getY(), bayRects_[s].getWidth(), tagH);
        bayHits_[s].footswitchBtn.setBounds(bayRects_[s].getX() + bayRects_[s].getWidth() * 0.25f,
                                            bayRects_[s].getBottom() - bayRects_[s].getHeight() * 0.24f,
                                            bayRects_[s].getWidth() * 0.5f,
                                            bayRects_[s].getHeight() * 0.22f);
    }

    // Drawer 2U Knobs & Actions
    const auto& pm = rla::getPedalCatalog()[juce::jlimit(0, 28,
        static_cast<int>(proc_.getAPVTS().getRawParameterValue("slot" + juce::String(selectedSlot_) + "_id")->load()))];
    const int nPrm = juce::jmax(1, pm.numParams);
    const float panelX = drawer2uArea_.getX() + rackW * 0.32f;
    const float panelW = rackW * 0.474f;
    const float dialSz = juce::jmin(52.0f, h2U * 0.30f);
    for (int k = 0; k < 6; ++k) {
        const float cx = panelX + panelW * ((static_cast<float>(k) + 0.5f) / static_cast<float>(nPrm));
        const float cy = drawer2uArea_.getY() + h2U * 0.55f;
        inspKnobs_[k]->setBounds(juce::Rectangle<float>(cx - dialSz * 0.5f, cy - dialSz * 0.5f, dialSz, dialSz).toNearestInt());
    }
    const float actX = drawer2uArea_.getX() + rackW * 0.810f;
    const float actW = rackW * 0.118f;
    inspBypassBtn_.setBounds(static_cast<int>(actX), static_cast<int>(drawer2uArea_.getY() + h2U * 0.15f), static_cast<int>(actW), static_cast<int>(h2U * 0.20f));
    inspLeftBtn_.setBounds(static_cast<int>(actX), static_cast<int>(drawer2uArea_.getY() + h2U * 0.40f), static_cast<int>(actW * 0.48f), static_cast<int>(h2U * 0.18f));
    inspRightBtn_.setBounds(static_cast<int>(actX + actW * 0.52f), static_cast<int>(drawer2uArea_.getY() + h2U * 0.40f), static_cast<int>(actW * 0.48f), static_cast<int>(h2U * 0.18f));
    inspSwapBtn_.setBounds(static_cast<int>(actX), static_cast<int>(drawer2uArea_.getY() + h2U * 0.64f), static_cast<int>(actW), static_cast<int>(h2U * 0.21f));

    // Shared Strip Controls
    stripStomp_.setBounds(stripArea_.getX() + rackW * 0.258f, stripArea_.getY() + hStrip * 0.29f, rackW * 0.056f, hStrip * 0.39f);
    stripAmp_.setBounds(  stripArea_.getX() + rackW * 0.318f, stripArea_.getY() + hStrip * 0.29f, rackW * 0.050f, hStrip * 0.39f);
    stripTuner_.setBounds(stripArea_.getX() + rackW * 0.372f, stripArea_.getY() + hStrip * 0.29f, rackW * 0.056f, hStrip * 0.39f);

    syncBtn_.setBounds(stripArea_.getX() + rackW * 0.142f, stripArea_.getY() + hStrip * 0.29f, rackW * 0.044f, hStrip * 0.26f);
    tapBtn_.setBounds(stripArea_.getX() + rackW * 0.191f, stripArea_.getY() + hStrip * 0.29f, rackW * 0.044f, hStrip * 0.26f);
    routingBtn_.setBounds(stripArea_.getX() + rackW * 0.144f, stripArea_.getY() + hStrip * 0.69f, rackW * 0.040f, hStrip * 0.21f);
    muteBtn_.setBounds(stripArea_.getX() + rackW * 0.592f, stripArea_.getY() + hStrip * 0.31f, rackW * 0.039f, hStrip * 0.36f);
    bypassBtn_.setBounds(stripArea_.getX() + rackW * 0.635f, stripArea_.getY() + hStrip * 0.31f, rackW * 0.046f, hStrip * 0.36f);

    stripLedL_.setBounds(stripArea_.getX() + rackW * 0.702f, stripArea_.getY() + hStrip * 0.29f, rackW * 0.102f, hStrip * 0.13f);
    stripLedR_.setBounds(stripArea_.getX() + rackW * 0.702f, stripArea_.getY() + hStrip * 0.58f, rackW * 0.102f, hStrip * 0.13f);

    const float gkSz = rackW * 0.033f;
    globalInKnob_.setBounds(juce::Rectangle<float>(stripArea_.getX() + rackW * 0.843f - gkSz * 0.5f,
                                                   stripArea_.getY() + hStrip * 0.545f - gkSz * 0.5f, gkSz, gkSz).toNearestInt());
    globalOutKnob_.setBounds(juce::Rectangle<float>(stripArea_.getX() + rackW * 0.897f - gkSz * 0.5f,
                                                    stripArea_.getY() + hStrip * 0.545f - gkSz * 0.5f, gkSz, gkSz).toNearestInt());

    // Side Vertical LEDs & Drawer 2U bindings for View 2 & View 3
    if (curView_ == 1) {
        sideInL_.setBounds(rack3uArea_.getX() + rackW * 0.087f, rack3uArea_.getY() + h3U * 0.205f, rackW * 0.010f, h3U * 0.533f);
        sideInR_.setBounds(rack3uArea_.getX() + rackW * 0.106f, rack3uArea_.getY() + h3U * 0.205f, rackW * 0.010f, h3U * 0.533f);
        sideOutL_.setBounds(rack3uArea_.getX() + rackW * 0.884f, rack3uArea_.getY() + h3U * 0.205f, rackW * 0.009f, h3U * 0.533f);
        sideOutR_.setBounds(rack3uArea_.getX() + rackW * 0.903f, rack3uArea_.getY() + h3U * 0.205f, rackW * 0.009f, h3U * 0.533f);
        tunerRefBtn_.setBounds(drawer2uArea_.getX() + rackW * 0.085f, drawer2uArea_.getY() + h2U * 0.62f, rackW * 0.180f, h2U * 0.22f);
        tunerMuteBtn_.setBounds(drawer2uArea_.getX() + rackW * 0.725f, drawer2uArea_.getY() + h2U * 0.62f, rackW * 0.195f, h2U * 0.22f);
    } else if (curView_ == 2) {
        sideInL_.setBounds(rack3uArea_.getX() + rackW * 0.086f, rack3uArea_.getY() + h3U * 0.414f, rackW * 0.009f, h3U * 0.398f);
        sideInR_.setBounds(rack3uArea_.getX() + rackW * 0.105f, rack3uArea_.getY() + h3U * 0.414f, rackW * 0.009f, h3U * 0.398f);
        sideOutL_.setBounds(rack3uArea_.getX() + rackW * 0.887f, rack3uArea_.getY() + h3U * 0.414f, rackW * 0.009f, h3U * 0.398f);
        sideOutR_.setBounds(rack3uArea_.getX() + rackW * 0.905f, rack3uArea_.getY() + h3U * 0.414f, rackW * 0.009f, h3U * 0.398f);

        const float ak = rackW * 0.032f;
        analogKnob_.setBounds(juce::Rectangle<float>(rack3uArea_.getX() + rackW * 0.172f - ak * 0.5f, rack3uArea_.getY() + h3U * 0.720f - ak * 0.5f, ak, ak).toNearestInt());
        const float ck = rackW * 0.029f;
        airKnob_.setBounds(juce::Rectangle<float>(rack3uArea_.getX() + rackW * 0.631f - ck * 0.5f, rack3uArea_.getY() + h3U * 0.712f - ck * 0.5f, ck, ck).toNearestInt());
        delayKnob_.setBounds(juce::Rectangle<float>(rack3uArea_.getX() + rackW * 0.684f - ck * 0.5f, rack3uArea_.getY() + h3U * 0.712f - ck * 0.5f, ck, ck).toNearestInt());
        cabVolKnob_.setBounds(juce::Rectangle<float>(rack3uArea_.getX() + rackW * 0.738f - ck * 0.5f, rack3uArea_.getY() + h3U * 0.712f - ck * 0.5f, ck, ck).toNearestInt());
        panKnob_.setBounds(juce::Rectangle<float>(rack3uArea_.getX() + rackW * 0.790f - ck * 0.5f, rack3uArea_.getY() + h3U * 0.712f - ck * 0.5f, ck, ck).toNearestInt());

        // Selecteurs pleine largeur sans troncature dans le tiroir 2U
        const float dy = drawer2uArea_.getY() + h2U * 0.42f;
        const float dh = juce::jmax(28.0f, h2U * 0.17f);
        ampModelBox_.setBounds(drawer2uArea_.getX() + rackW * 0.340f, dy, rackW * 0.195f, dh);
        cabTypeBox_.setBounds( drawer2uArea_.getX() + rackW * 0.545f, dy, rackW * 0.195f, dh);
        micTypeBox_.setBounds( drawer2uArea_.getX() + rackW * 0.750f, dy, rackW * 0.170f, dh);
    }
}

void Ampli7RackFX3Editor::paint(juce::Graphics& g) {
    juce::ColourGradient bg(juce::Colour(0xff1a2430), 0.0f, 0.0f,
                            juce::Colour(0xff0d131b), 0.0f, static_cast<float>(getHeight()), false);
    g.setGradientFill(bg);
    g.fillAll();

    g.setColour(juce::Colour(0xffe6ecf2));
    g.setFont(juce::Font(juce::FontOptions(13.0f, juce::Font::bold)));
    g.drawFittedText("/// ROOM LABS AUDIO  |  AMPLI 7 RACK FX 3", 14, 11, static_cast<int>(getWidth() * 0.33f - 18), 28, juce::Justification::centredLeft, 1);

    if (curView_ == 0) {
        for (int s = 0; s < 5; ++s) {
            const auto& br = bayRects_[s];
            g.setColour(juce::Colour(0xff0d1015));
            g.fillRect(br);
            const auto pfx = "slot" + juce::String(s) + "_";
            const int pid = juce::jlimit(0, 28, static_cast<int>(proc_.getAPVTS().getRawParameterValue(pfx + "id")->load()));
            const bool byp = proc_.getAPVTS().getRawParameterValue(pfx + "bypass")->load() > 0.5f;
            auto stage = br.withTrimmedTop(br.getHeight() * 0.17f).reduced(br.getWidth() * 0.08f, br.getHeight() * 0.03f);
            g.saveState();
            g.reduceClipRegion(br.toNearestInt());
            g.setOpacity((pid > 0 && byp) ? 0.45f : 1.0f);
            pedalMips_[pid].draw(g, stage, juce::RectanglePlacement::centred);
            g.setOpacity(1.0f);
            g.restoreState();
            if (s == selectedSlot_) {
                g.setColour(juce::Colour(0xd9f3cf7c));
                g.drawRect(br, 2.0f);
            }
        }
        chassis5Mip_.draw(g, rack3uArea_, juce::RectanglePlacement::stretchToFit);
    } else if (curView_ == 1) {
        tuner3UMip_.draw(g, rack3uArea_, juce::RectanglePlacement::stretchToFit);

        // Live dynamic tuner display dans la fenetre LCD nettoyee (x=582..728 / 908)
        const float rx = rack3uArea_.getX(), ry = rack3uArea_.getY();
        const float rw = rack3uArea_.getWidth(), rh = rack3uArea_.getHeight();
        juce::Rectangle<float> noteArea(rx + rw * 0.642f, ry + rh * 0.31f, rw * 0.156f, rh * 0.43f);
        g.setColour(juce::Colour(0xff54ff8a));
        g.setFont(juce::Font(juce::FontOptions(28.0f, juce::Font::bold)));
        g.drawFittedText(lastTel_.tunerValid ? midiNoteName(lastTel_.tunerMidiNote) : "--",
                         noteArea.removeFromLeft(noteArea.getWidth() * 0.46f).toNearestInt(), juce::Justification::centred, 1);
        g.setFont(juce::Font(juce::FontOptions(12.5f, juce::Font::bold)));
        const juce::String hzTxt = (lastTel_.tunerValid ? juce::String(lastTel_.tunerFreqHz, 1) : "--.-") + " Hz\n"
                                 + (lastTel_.tunerValid ? ((lastTel_.tunerCents >= 0.f ? "+" : "") + juce::String(lastTel_.tunerCents, 1)) : "0.0") + " cts";
        g.drawFittedText(hzTxt, noteArea.toNearestInt(), juce::Justification::centredLeft, 2);

        const float pivX = rx + rw * 0.502f;
        const float pivY = ry + rh * 0.72f;
        const float len  = rh * 0.30f;
        const float angle = juce::jlimit(-0.6f, 0.6f, lastTel_.tunerValid ? (lastTel_.tunerCents * 0.012f) : 0.0f);
        g.setColour(std::abs(lastTel_.tunerCents) < 3.0f ? juce::Colour(0xff54ff8a) : juce::Colour(0xfff59e0b));
        g.drawLine(pivX, pivY, pivX + std::sin(angle) * len, pivY - std::cos(angle) * len, 2.5f);
    } else {
        const float rx = rack3uArea_.getX(), ry = rack3uArea_.getY();
        const float rw = rack3uArea_.getWidth(), rh = rack3uArea_.getHeight();
        juce::Rectangle<float> bay(rx + rw * 0.223f, ry + rh * 0.405f, rw * 0.331f, rh * 0.432f);
        g.saveState();
        g.reduceClipRegion(bay.toNearestInt());
        const int ampIdx = juce::jlimit(0, 7, static_cast<int>(proc_.getAPVTS().getRawParameterValue("amp_model")->load()));
        ampMips_[ampIdx].draw(g, bay.expanded(rw * 0.015f, rh * 0.04f), juce::RectanglePlacement::fillDestination);
        g.restoreState();
        amp3UMip_.draw(g, rack3uArea_, juce::RectanglePlacement::stretchToFit);

        // Masquer proprement les 3 anciens cadres texte miniatures et afficher le modele actif sans troncature
        const auto& cat = rla::getAmpCatalog();
        const auto& am = cat[ampIdx];
        auto drawSmallPlate = [&](juce::Rectangle<float> r, const juce::String& txt) {
            g.setColour(juce::Colour(0xff14181e));
            g.fillRoundedRectangle(r, 3.0f);
            g.setColour(juce::Colour(0x44ffffff));
            g.drawRoundedRectangle(r, 3.0f, 1.0f);
            g.setColour(juce::Colour(0xffe4ebf2));
            g.setFont(juce::Font(juce::FontOptions(12.0f, juce::Font::bold)));
            g.drawFittedText(txt, r.toNearestInt().reduced(3, 1), juce::Justification::centred, 1);
        };
        drawSmallPlate({ rx + rw * 0.132f, ry + rh * 0.435f, rw * 0.078f, rh * 0.125f }, "#" + juce::String(am.id));
        const int cabIdx = juce::jlimit(0, 6, cabTypeBox_.getSelectedId() - 1);
        static const char* kShortCab[7] = { "BYP", "4x12B", "4x12M", "2x12", "1x12", "8x10", "1x15" };
        drawSmallPlate({ rx + rw * 0.625f, ry + rh * 0.435f, rw * 0.103f, rh * 0.115f }, kShortCab[cabIdx]);
        const int micIdx = juce::jlimit(0, 3, micTypeBox_.getSelectedId() - 1);
        static const char* kShortMic[4] = { "DYN 57", "CON 87", "RIB 121", "DYN 421" };
        drawSmallPlate({ rx + rw * 0.754f, ry + rh * 0.435f, rw * 0.099f, rh * 0.115f }, kShortMic[micIdx]);
    }

    stripCleanMip_.draw(g, stripArea_, juce::RectanglePlacement::stretchToFit);

    if (curView_ == 0) {
        drawer2UMip_.draw(g, drawer2uArea_, juce::RectanglePlacement::stretchToFit);

        const auto pfx = "slot" + juce::String(selectedSlot_) + "_";
        const int pid = juce::jlimit(0, 28, static_cast<int>(proc_.getAPVTS().getRawParameterValue(pfx + "id")->load()));
        const auto& pm = rla::getPedalCatalog()[pid];

        juce::Rectangle<float> thumbRect(drawer2uArea_.getX() + drawer2uArea_.getWidth() * 0.076f,
                                         drawer2uArea_.getY() + drawer2uArea_.getHeight() * 0.16f,
                                         drawer2uArea_.getWidth() * 0.088f,
                                         drawer2uArea_.getHeight() * 0.68f);
        pedalMips_[pid].draw(g, thumbRect, juce::RectanglePlacement::centred);

        g.setFont(juce::Font(juce::FontOptions(14.0f, juce::Font::bold)));
        g.setColour(juce::Colour(0xfff3cf7c));
        g.drawFittedText(pid > 0 ? (juce::String(pid).paddedLeft('0', 2) + ". " + pm.name) : "Slot Vide",
                         static_cast<int>(drawer2uArea_.getX() + drawer2uArea_.getWidth() * 0.172f),
                         static_cast<int>(drawer2uArea_.getY() + drawer2uArea_.getHeight() * 0.33f),
                         static_cast<int>(drawer2uArea_.getWidth() * 0.125f), 20, juce::Justification::centredLeft, 1);

        g.setFont(juce::Font(juce::FontOptions(12.0f)));
        g.setColour(juce::Colour(0xffb9c5d3));
        g.drawFittedText("Slot " + juce::String(selectedSlot_ + 1) + juce::String::fromUTF8("  \xE2\x80\xA2  ") + pm.category,
                         static_cast<int>(drawer2uArea_.getX() + drawer2uArea_.getWidth() * 0.172f),
                         static_cast<int>(drawer2uArea_.getY() + drawer2uArea_.getHeight() * 0.49f),
                         static_cast<int>(drawer2uArea_.getWidth() * 0.125f), 18, juce::Justification::centredLeft, 1);

        if (pid > 0) {
            for (int k = 0; k < pm.numParams; ++k) {
                auto kb = inspKnobs_[k]->getBounds();
                g.setFont(juce::Font(juce::FontOptions(12.0f, juce::Font::bold)));
                g.setColour(juce::Colour(0xffdce4ee));
                g.drawFittedText(pm.paramLabels[k], kb.getX() - 16, kb.getY() - 18, kb.getWidth() + 32, 16, juce::Justification::centred, 1);

                g.setFont(juce::Font(juce::FontOptions(12.0f, juce::Font::bold)));
                g.setColour(juce::Colour(0xfff3cf7c));
                const int pct = static_cast<int>(std::round(inspKnobs_[k]->getValue() * 100.0));
                g.drawFittedText(juce::String(pct) + "%", kb.getX() - 14, kb.getBottom() + 4, kb.getWidth() + 28, 16, juce::Justification::centred, 1);
            }
        }
    } else if (curView_ == 1) {
        drawer2UMip_.draw(g, drawer2uArea_, juce::RectanglePlacement::stretchToFit);
        const float dx = drawer2uArea_.getX(), dy = drawer2uArea_.getY();
        const float dw = drawer2uArea_.getWidth(), dh = drawer2uArea_.getHeight();

        // Masquer le texte grave STOMPBOX PARAMETERS et placer le stroboscope en haut
        g.setColour(juce::Colour(0xff14171d));
        g.fillRoundedRectangle(dx + dw * 0.305f, dy + dh * 0.045f, dw * 0.430f, dh * 0.115f, 3.0f);
        juce::Rectangle<float> panel(dx + dw * 0.078f, dy + dh * 0.075f, dw * 0.844f, dh * 0.485f);
        g.setColour(juce::Colour(0xff0b0f14));
        g.fillRoundedRectangle(panel, 6.0f);
        g.setColour(juce::Colour(0x28ffffff));
        g.drawRoundedRectangle(panel, 6.0f, 1.0f);

        g.setFont(juce::Font(juce::FontOptions(12.5f, juce::Font::bold)));
        g.setColour(juce::Colour(0xffe0c178));
        g.drawFittedText("ACCORDEUR STROBOSCOPIQUE & CALIBRATION CHROMATIQUE",
                         panel.getX() + 12, panel.getY() + 6, panel.getWidth() - 24, 18, juce::Justification::centredLeft, 1);

        // Ruban stroboscopique 25 LEDs
        juce::Rectangle<float> strobe(panel.getX() + 14.0f, panel.getY() + 30.0f, panel.getWidth() - 28.0f, 22.0f);
        constexpr int kSegs = 25;
        const float gap = 3.0f;
        const float segW = (strobe.getWidth() - gap * (kSegs - 1)) / static_cast<float>(kSegs);
        const float cNorm = juce::jlimit(-1.0f, 1.0f, lastTel_.tunerValid ? (lastTel_.tunerCents / 50.0f) : 0.0f);
        const int activeIdx = lastTel_.tunerValid ? static_cast<int>(std::round((cNorm * 0.5f + 0.5f) * (kSegs - 1))) : -1;
        for (int i = 0; i < kSegs; ++i) {
            const float x = strobe.getX() + i * (segW + gap);
            const bool isCenter = (i == kSegs / 2);
            const bool lit = (i == activeIdx);
            juce::Colour col = isCenter ? juce::Colour(0xff38e26e)
                              : (std::abs(i - kSegs / 2) <= 3 ? juce::Colour(0xfff59e0b) : juce::Colour(0xffef4444));
            g.setColour(lit ? col : col.withAlpha(isCenter ? 0.25f : 0.12f));
            g.fillRoundedRectangle(x, strobe.getY(), segW, strobe.getHeight(), 2.0f);
        }

        const juce::String statusTxt = !lastTel_.tunerValid ? "EN ATTENTE D'UN SIGNAL GUITARE / BASSE"
            : (std::abs(lastTel_.tunerCents) < 3.0f ? "ACCORDE (JUSTE)"
            : (lastTel_.tunerCents < 0.0f ? "TROP BAS (MONTER LA CORDE)" : "TROP HAUT (DETENDRE LA CORDE)"));
        g.setFont(juce::Font(juce::FontOptions(13.0f, juce::Font::bold)));
        g.setColour(!lastTel_.tunerValid ? juce::Colour(0xff9bb0c9)
                  : (std::abs(lastTel_.tunerCents) < 3.0f ? juce::Colour(0xff54ff8a) : juce::Colour(0xfff59e0b)));
        g.drawFittedText(statusTxt,
                         static_cast<int>(dx + dw * 0.28f), static_cast<int>(dy + dh * 0.62f),
                         static_cast<int>(dw * 0.43f), static_cast<int>(dh * 0.22f), juce::Justification::centred, 1);
    } else {
        drawer2UMip_.draw(g, drawer2uArea_, juce::RectanglePlacement::stretchToFit);
        const float dx = drawer2uArea_.getX(), dy = drawer2uArea_.getY();
        const float dw = drawer2uArea_.getWidth(), dh = drawer2uArea_.getHeight();

        const int ampIdx = juce::jlimit(0, 7, static_cast<int>(proc_.getAPVTS().getRawParameterValue("amp_model")->load()));
        const auto& am = rla::getAmpCatalog()[ampIdx];

        // Grande vignette HD de la tete d'ampli dans le tiroir 2U
        juce::Rectangle<float> thumb(dx + dw * 0.082f, dy + dh * 0.14f, dw * 0.235f, dh * 0.72f);
        g.setColour(juce::Colour(0xff0b0f14));
        g.fillRoundedRectangle(thumb, 6.0f);
        ampMips_[ampIdx].draw(g, thumb.reduced(6.0f), juce::RectanglePlacement::centred);

        // Masquer le texte grave STOMPBOX PARAMETERS
        g.setColour(juce::Colour(0xff14171d));
        g.fillRoundedRectangle(dx + dw * 0.305f, dy + dh * 0.045f, dw * 0.430f, dh * 0.115f, 3.0f);
        // Cartouche selection Ampli / Cabinet / Micro sans troncature
        juce::Rectangle<float> ctrlBox(dx + dw * 0.330f, dy + dh * 0.075f, dw * 0.600f, dh * 0.785f);
        g.setColour(juce::Colour(0xff0b0f14));
        g.fillRoundedRectangle(ctrlBox, 6.0f);
        g.setColour(juce::Colour(0x28ffffff));
        g.drawRoundedRectangle(ctrlBox, 6.0f, 1.0f);

        g.setFont(juce::Font(juce::FontOptions(14.0f, juce::Font::bold)));
        g.setColour(juce::Colour(0xfff3cf7c));
        g.drawFittedText(juce::String(am.name).toUpperCase() + juce::String::fromUTF8("  \xE2\x80\x94  ") + am.subtitle,
                         static_cast<int>(ctrlBox.getX() + 12), static_cast<int>(ctrlBox.getY() + 8),
                         static_cast<int>(ctrlBox.getWidth() - 24), 20, juce::Justification::centredLeft, 1);

        g.setFont(juce::Font(juce::FontOptions(12.0f, juce::Font::bold)));
        g.setColour(juce::Colour(0xffb9c5d3));
        g.drawFittedText("AMPLI",   ampModelBox_.getX(), ampModelBox_.getY() - 18, ampModelBox_.getWidth(), 16, juce::Justification::centredLeft, 1);
        g.drawFittedText("CABINET", cabTypeBox_.getX(),  cabTypeBox_.getY() - 18,  cabTypeBox_.getWidth(),  16, juce::Justification::centredLeft, 1);
        g.drawFittedText("MICRO",   micTypeBox_.getX(),  micTypeBox_.getY() - 18,  micTypeBox_.getWidth(),  16, juce::Justification::centredLeft, 1);

        g.setFont(juce::Font(juce::FontOptions(12.0f)));
        g.setColour(juce::Colour(0xff8fa3ba));
        g.drawFittedText(juce::String::fromUTF8("Protection 3 \xC3\x89tages : Comp Doux \xE2\x80\xA2 Limiteur -0,2 dB \xE2\x80\xA2 Brickwall -0,1 dB"),
                         static_cast<int>(ctrlBox.getX() + 12), static_cast<int>(ctrlBox.getBottom() - 24),
                         static_cast<int>(ctrlBox.getWidth() - 24), 18, juce::Justification::centredLeft, 1);
    }

    int badgeSize = 0;
    if (const char* badgeBytes = BinaryData::getNamedResource("rl_eprouvette_mask_png", badgeSize)) {
        const auto badgeRect = juce::Rectangle<float>(static_cast<float>(getWidth()) - 196.0f,
                                                      static_cast<float>(getHeight()) - 25.0f, 184.0f, 20.0f);
        rl::paintBadge(g, badgeRect, juce::Colour(0xffe0c178), badgeBytes, badgeSize);
    }
    g.setFont(juce::Font(juce::FontOptions(12.0f)));
    g.setColour(juce::Colour(0xff8e9bae));
    g.drawFittedText(juce::String::fromUTF8("Ampli 7 Rack FX 3  \xE2\x80\xA2  3 Vues 3U + Tiroir 2U  \xE2\x80\xA2  Comp Doux / Limiteur -0,2 dB / Brickwall -0,1 dB"),
                     14, getHeight() - 24, getWidth() - 220, 18, juce::Justification::centredLeft, 1);
}

void Ampli7RackFX3Editor::timerCallback() {
    if (!isShowing()) return;
    lastTel_ = proc_.getTelemetry();
    stripLedL_.setLevel(lastTel_.outPeakL);
    stripLedR_.setLevel(lastTel_.outPeakR);
    sideInL_.setLevel(lastTel_.inPeakL);
    sideInR_.setLevel(lastTel_.inPeakR);
    sideOutL_.setLevel(lastTel_.outPeakL);
    sideOutR_.setLevel(lastTel_.outPeakR);
    if (curView_ == 1) repaint();
}
