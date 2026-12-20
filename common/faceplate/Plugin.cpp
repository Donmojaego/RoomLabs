#include <juce_audio_utils/juce_audio_utils.h>
#include "BinaryData.h"
#include "Device.h"
#include "RLLicense.h"
#include "../brand/RoomLabsBadge.h"

namespace {
using namespace rlpanel;
using juce::Colour;
using juce::Graphics;
using juce::Rectangle;
constexpr size_t parameterCount = device::parameters.size();

juce::AudioProcessorValueTreeState::ParameterLayout parameters() {
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    for (const auto& p : device::parameters)
        layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{p.id,1},juce::String::fromUTF8(p.name),
                   juce::NormalisableRange<float>{p.low,p.high,p.step},p.initial,
                   juce::AudioParameterFloatAttributes{}.withLabel(p.unit)));
    layout.add(std::make_unique<juce::AudioParameterBool>(juce::ParameterID{"bypass",1},"Bypass",false));
    return layout;
}

class Processor final : public juce::AudioProcessor {
public:
    Processor() : AudioProcessor(BusesProperties().withInput("Input",juce::AudioChannelSet::stereo(),true)
                                                  .withOutput("Output",juce::AudioChannelSet::stereo(),true)),
                  state(*this,nullptr,"RoomLabsEffect",parameters()) {
        for(size_t i=0;i<parameterCount;++i)
            values[i]=state.getRawParameterValue(device::parameters[i].id);
        bypass=state.getRawParameterValue("bypass");
    }
    const juce::String getName() const override { return JucePlugin_Name; }
    double getTailLengthSeconds() const override { return device::tail; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return "Current"; }
    void changeProgramName(int,const juce::String&) override {}
    bool hasEditor() const override { return true; }
    juce::AudioProcessorEditor* createEditor() override;
    juce::AudioProcessorParameter* getBypassParameter() const override {return state.getParameter("bypass");}
    bool isBusesLayoutSupported(const BusesLayout& layout) const override {
        const auto input=layout.getMainInputChannelSet();
        return input==layout.getMainOutputChannelSet()&&
               (input==juce::AudioChannelSet::mono()||input==juce::AudioChannelSet::stereo());
    }
    void prepareToPlay(double rate,int) override { engine.prepare(rate); }
    void releaseResources() override {}
    void processBlock(juce::AudioBuffer<float>& buffer,juce::MidiBuffer&) override { process(buffer,false); }
    void processBlockBypassed(juce::AudioBuffer<float>& buffer,juce::MidiBuffer&) override { process(buffer,true); }
    void getStateInformation(juce::MemoryBlock& block) override {
        auto tree=state.copyState();
        tree.setProperty("skin",skin.load(),nullptr);
        if(auto xml=tree.createXml()) copyXmlToBinary(*xml,block);
    }
    void setStateInformation(const void* data,int bytes) override {
        if(auto xml=getXmlFromBinary(data,bytes);xml&&xml->hasTagName(state.state.getType())) {
            auto tree=juce::ValueTree::fromXml(*xml);
            skin.store(juce::jlimit(0,static_cast<int>(device::skinNames.size())-1,static_cast<int>(tree.getProperty("skin",0))));
            state.replaceState(tree);
            auto* param=getBypassParameter();
            param->setValueNotifyingHost(param->getValue());
        }
    }

    std::array<float,parameterCount> controls() const noexcept {
        std::array<float,parameterCount> result;
        for(size_t i=0;i<parameterCount;++i) result[i]=values[i]->load(std::memory_order_relaxed);
        return result;
    }
    void change(int index,float value) {
        auto* param=state.getParameter(device::parameters[static_cast<size_t>(index)].id);
        param->beginChangeGesture();
        param->setValueNotifyingHost(param->convertTo0to1(value));
        param->endChangeGesture();
    }
    void loadPreset(size_t index) {
        const auto& preset=device::presets[index];
        for(size_t i=0;i<parameterCount;++i) change(static_cast<int>(i),preset.values[i]);
    }

    juce::AudioProcessorValueTreeState state;
    rl::License license;
    std::atomic<int> skin {0}, step {-1};
    std::array<std::atomic<float>,3> readings {};

private:
    void process(juce::AudioBuffer<float>& buffer,bool hostBypass) {
        juce::ScopedNoDenormals noDenormals;
        Transport clock;
        if(auto* playhead=getPlayHead()) {
            if(auto position=playhead->getPosition()) {
                clock.bpm=position->getBpm().orFallback(120.0);
                if(auto ppq=position->getPpqPosition()) {
                    clock.ppq=*ppq;
                    clock.hasPpq=true;
                }
                clock.playing=position->getIsPlaying();
            }
        }
        const auto meter=engine.process(buffer.getArrayOfWritePointers(),juce::jmin(buffer.getNumChannels(),2),
                                        buffer.getNumSamples(),controls(),clock,hostBypass||
                                        bypass->load(std::memory_order_relaxed)>.5f||!license.allowed());
        const float decay=std::exp(-buffer.getNumSamples()/static_cast<float>(std::max(1.0,getSampleRate()*.10)));
        const std::array transient {meter.left,meter.right,meter.activity};
        for(size_t i=0;i<readings.size();++i)
            readings[i].store(std::max(transient[i],readings[i].load(std::memory_order_relaxed)*decay),std::memory_order_relaxed);
        step.store(meter.step,std::memory_order_relaxed);
    }
    device::Engine engine;
    std::array<std::atomic<float>*,parameterCount> values {};
    std::atomic<float>* bypass=nullptr;
};

void text(Graphics& g,const juce::String& value,Rectangle<float> box,float size,Colour ink) {
    g.setColour(ink);
    g.setFont(juce::Font(juce::FontOptions(size,juce::Font::bold)));
    g.drawFittedText(value,box.toNearestInt(),juce::Justification::centred,1);
}

inline thread_local bool g_rlBypassed=false;
#include "Visual.h"

class PanelLook final : public juce::LookAndFeel_V4 {
public:
    std::array<juce::Image,parameterCount> caps;
    Colour accent{0xffe6b07f};
#if RL_JUDGE_FACE
    juce::Image judgeKnobBase,judgeKnobNeedle,judgeBypassOff,judgeBypassOn;
    bool judgeLightTheme=false;
#endif
#if RL_TWIST_CURVES
    juce::Image twistKnobBase,twistKnobNeedle,twistBypassOff,twistBypassOn;
#endif
#if RL_VINTAGE_EQ_FACE || RL_JUDGE_FACE || RL_TWIST_CURVES
    Colour metal{0xff382d22};
    void key(Graphics& g,Rectangle<float> r,bool active) const {
        r=r.reduced(.7f);
        g.setColour(Colour(0xff171413));
        g.fillRoundedRectangle(r,4);
        r=r.reduced(1.3f);
        const auto top=active?accent.darker(.45f):metal.brighter(.25f);
        g.setGradientFill(juce::ColourGradient(top,r.getTopLeft(),metal.darker(.5f),r.getBottomLeft(),false));
        g.fillRoundedRectangle(r,3);
        g.setColour(accent.withAlpha(active?.95f:.42f));
        g.drawRoundedRectangle(r,3,.8f);
    }
    void drawComboBox(Graphics& g,int width,int height,bool down,int,int,int,int,juce::ComboBox&) override {
        key(g,{0,0,float(width),float(height)},down);
        juce::Path arrow;
        const auto x=float(width-14),y=float(height)*.5f;
        arrow.startNewSubPath(x-3,y-2);arrow.lineTo(x,y+2);arrow.lineTo(x+3,y-2);
        g.setColour(accent);g.strokePath(arrow,juce::PathStrokeType(1.2f));
    }
    void drawToggleButton(Graphics& g,juce::ToggleButton& button,bool,bool pressed) override {
#if RL_JUDGE_FACE
        const auto area=button.getLocalBounds().toFloat();
        const bool on=button.getToggleState();
        const auto& sprite=on?judgeBypassOn:judgeBypassOff;
        if(sprite.isValid()){
            g.setImageResamplingQuality(Graphics::highResamplingQuality);
            g.drawImage(sprite,area,juce::RectanglePlacement::stretchToFit);
            text(g,button.getButtonText(),area.withTrimmedLeft(area.getHeight()*.85f),11.5f,
                 on?Colour(0xff18100a):(judgeLightTheme?Colour(0xfff5e8d6):Colour(0xffffe2b8)));
            return;
        }
#elif RL_TWIST_CURVES
        const auto area=button.getLocalBounds().toFloat();
        const bool on=button.getToggleState();
        const auto& sprite=on?twistBypassOn:twistBypassOff;
        if(sprite.isValid()){
            g.setImageResamplingQuality(Graphics::highResamplingQuality);
            g.drawImage(sprite,area,juce::RectanglePlacement::stretchToFit);
            text(g,button.getButtonText(),area,12.f,on?Colour(0xff140f0c):Colour(0xfff3e5d1));
            return;
        }
#endif
        key(g,button.getLocalBounds().toFloat(),pressed||button.getToggleState());
        text(g,button.getButtonText(),button.getLocalBounds().toFloat(),11,
             button.getToggleState()?Colour(0xffffefc9):accent.brighter(.4f));
    }
#endif
    void drawRotarySlider(Graphics& g,int x,int y,int width,int height,float pos,float lo,float hi,juce::Slider& slider) override {
        const auto& cap=caps[static_cast<size_t>(slider.getComponentID().getIntValue())];
        const Rectangle<float> box(static_cast<float>(x),static_cast<float>(y),static_cast<float>(width),static_cast<float>(height));
        const auto centre=box.getCentre();
        const float angle=juce::jmap(pos,lo,hi)-2*pi;
#if RL_JUDGE_FACE
        if(judgeKnobBase.isValid()&&judgeKnobNeedle.isValid()){
            g.setImageResamplingQuality(Graphics::highResamplingQuality);
            const float side=std::min(box.getWidth(),box.getHeight());
            g.drawImage(judgeKnobBase,Rectangle<float>(side,side).withCentre(centre),juce::RectanglePlacement::stretchToFit);
            g.drawImageTransformed(judgeKnobNeedle,
                juce::AffineTransform::translation(-judgeKnobNeedle.getWidth()*.5f,-judgeKnobNeedle.getHeight()*.5f)
                    .scaled(side/static_cast<float>(judgeKnobNeedle.getWidth()),side/static_cast<float>(judgeKnobNeedle.getHeight()))
                    .rotated(angle).translated(centre.x,centre.y));
            return;
        }
#elif RL_TWIST_CURVES
        if(twistKnobBase.isValid()&&twistKnobNeedle.isValid()){
            g.setImageResamplingQuality(Graphics::highResamplingQuality);
            const float side=std::min(box.getWidth(),box.getHeight());
            g.drawImage(twistKnobBase,Rectangle<float>(side,side).withCentre(centre),juce::RectanglePlacement::stretchToFit);
            g.drawImageTransformed(twistKnobNeedle,
                juce::AffineTransform::translation(-twistKnobNeedle.getWidth()*.5f,-twistKnobNeedle.getHeight()*.5f)
                    .scaled(side/static_cast<float>(twistKnobNeedle.getWidth()),side/static_cast<float>(twistKnobNeedle.getHeight()))
                    .rotated(angle).translated(centre.x,centre.y));
            return;
        }
#endif
        if(cap.isValid()) {
            juce::Path aperture;
            aperture.addEllipse(box);
            Graphics::ScopedSaveState save(g);
            g.reduceClipRegion(aperture);
            g.drawImageTransformed(cap,juce::AffineTransform::translation(-cap.getWidth()*.5f,-cap.getHeight()*.5f)
                                   .scaled(width/static_cast<float>(cap.getWidth()),height/static_cast<float>(cap.getHeight()))
                                   .rotated(angle).translated(centre.x,centre.y));
        } else {
            g.setColour(Colour(0xff141214));
            g.fillEllipse(box);
            g.setGradientFill(juce::ColourGradient(accent.darker(.35f),box.getTopLeft(),
                                                   Colour(0xff302924),box.getBottomRight(),false));
            g.fillEllipse(box.reduced(width*.08f));
            const juce::Point<float> axis(std::sin(angle),-std::cos(angle));
            g.setColour(accent.brighter(.3f));
            g.drawLine({centre+axis*width*.24f,centre+axis*width*.40f},width*.047f);
        }
    }
};

class Editor final : public juce::AudioProcessorEditor, private juce::Timer {
public:
    explicit Editor(Processor& processor)
        : AudioProcessorEditor(processor),p(processor) {
        for(size_t i=0;i<skinCount;++i) { // panel_a.png, panel_b.png… selon le nombre de façades
            int size=0;
            const juce::String name=juce::String("panel_")+juce::String::charToString(static_cast<juce::juce_wchar>('a'+i))+"_png";
            if(const char* data=BinaryData::getNamedResource(name.toRawUTF8(),size))
                images[i]=juce::ImageCache::getFromMemory(data,size);
        }
        for(size_t i=0;i<parameterCount;++i) {
            auto& knob=knobs[i];
            const auto param=device::parameters[i];
            knob.setName(juce::String::fromUTF8(param.name));
            knob.setTitle(knob.getName());
            knob.setComponentID(juce::String(static_cast<int>(i)));
            knob.setSliderStyle(juce::Slider::RotaryVerticalDrag);
            knob.setTextBoxStyle(juce::Slider::NoTextBox,false,0,0);
            knob.setLookAndFeel(&look);
            knob.setPopupDisplayEnabled(true,true,this);
#if RL_VINTAGE_EQ_FACE
            if(param.show&&i!=0) addAndMakeVisible(knob);
#else
            if(param.show) addAndMakeVisible(knob);
#endif
            attachments[i]=std::make_unique<Attachment>(p.state,param.id,knob);
            knob.setDoubleClickReturnValue(true,param.initial);
            knob.textFromValueFunction=[param](double value) {
                if(param.choices!=nullptr)
                    return juce::String::fromUTF8(param.choices[static_cast<int>(value-param.low)]);
                return juce::String(value,param.step<1?1:0)+" "+param.unit;
            };
            knob.onValueChange=[this]{ repaint(); };
        }
        for(int i=0;i<static_cast<int>(skinCount);++i) skinMenu.addItem(juce::String::fromUTF8(device::skinNames[i]),i+1);
        for(size_t i=0;i<device::presets.size();++i)
            presetMenu.addItem(device::presets[i].name,static_cast<int>(i+1));
        presetMenu.setTextWhenNothingSelected("Presets");
        skinMenu.onChange=[this] {
            const int chosen=skinMenu.getSelectedId()-1;
            if(chosen<0)return;
            p.skin.store(chosen);
#ifdef RL_SKIN_MODEL
            if(const int model=device::skinModel[static_cast<size_t>(chosen)];model>=0){
                p.change(0,static_cast<float>(model));
#if RL_VINTAGE_EQ_FACE
                shownModel=model;
                modelMenu.setSelectedId(model+1,juce::dontSendNotification);
#endif
            }
#endif
            loadSkin();
        };
        presetMenu.onChange=[this] {
            if(int selected=presetMenu.getSelectedId();selected>0)
                p.loadPreset(static_cast<size_t>(selected-1));
            presetMenu.setSelectedId(0,juce::dontSendNotification);
        };
        addAndMakeVisible(skinMenu);
        addAndMakeVisible(presetMenu);
        addAndMakeVisible(bypass);
#if RL_VINTAGE_EQ_FACE
        setOpaque(true);
        for(size_t i=0;i<device::models.size();++i)
            modelMenu.addItem(juce::String("Console  ")+device::models[i],static_cast<int>(i)+1);
        modelMenu.setTitle("Modèle de console");
        modelMenu.onChange=[this]{
            const int model=modelMenu.getSelectedId()-1;
            if(model<0)return;
            p.change(0,static_cast<float>(model));
            selectModelSkin(model);
        };
        shownModel=juce::roundToInt(p.controls()[0]);
        modelMenu.setSelectedId(shownModel+1,juce::dontSendNotification);
        for(auto* menu:{&modelMenu,&skinMenu,&presetMenu}){
            menu->setLookAndFeel(&look);
            menu->setColour(juce::ComboBox::textColourId,Colour(0xfff8ead6));
        }
        bypass.setLookAndFeel(&look);
        analog.setLookAndFeel(&look);
        addAndMakeVisible(modelMenu);
#endif
        bypassAttachment=std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(p.state,"bypass",bypass);
#if RL_JUDGE_FACE
        setOpaque(true);
        skinMenu.setLookAndFeel(&look); presetMenu.setLookAndFeel(&look); bypass.setLookAndFeel(&look);
        gavels=visuals::loadGavels();
        blocks=visuals::loadBlocks();
        knobBases=visuals::loadKnobBases();
        knobNeedles=visuals::loadKnobNeedles();
        bypassOff=visuals::loadBypassOff();
        bypassOn=visuals::loadBypassOn();
        bypass.setButtonText("BYPASS");
#endif
#if RL_TWIST_CURVES
        setOpaque(true);
        skinMenu.setLookAndFeel(&look);presetMenu.setLookAndFeel(&look);bypass.setLookAndFeel(&look);
        twistKnobBases=visuals::loadKnobBases();twistKnobNeedles=visuals::loadKnobNeedles();
        twistTabOff=visuals::loadTabOff();twistTabOn=visuals::loadTabOn();
        twistBypassOff=visuals::loadBypassOff();twistBypassOn=visuals::loadBypassOn();
        bypass.setButtonText("BYPASS");
        knobs[5].setVisible(false);knobs[6].setVisible(false);
        knobs[7].setVisible(false);knobs[10].setVisible(false);
#endif
        if(p.state.getParameter("analog")!=nullptr) { // Analogique / Neutre (EQ Vintage Labs)
            analog.setTooltip(juce::String::fromUTF8("Analogique : couleur de la console et souffle très léger. Coupé = neutre."));
            addAndMakeVisible(analog);
            analogAttachment=std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(p.state,"analog",analog);
        }
        addChildComponent(license);
        license.setVisible(RL_LICENSING!=0);
        license.onClick=[this]{p.license.showPanel(*this);};
        p.license.start();
        auto screen=juce::Desktop::getInstance().getDisplays().getPrimaryDisplay();
        const int maxWidth=screen==nullptr?590:juce::jmin(620,static_cast<int>(screen->userArea.getWidth()*.62f));
        const int maxHeight=screen==nullptr?760:static_cast<int>(screen->userArea.getHeight()*.82f);
        setResizable(true,true);
        setResizeLimits(370,420,1080,1100);
#if RL_VINTAGE_EQ_FACE
        const int openingWidth=screen==nullptr?850:juce::jlimit(520,940,screen->userArea.getWidth()-72);
        setSize(openingWidth,juce::jmin(maxHeight,juce::roundToInt(openingWidth/device::skinRatio[0])+128));
#elif RL_TWIST_CURVES
        if(auto* c=getConstrainer())c->setFixedAspectRatio(double(device::skinRatio[0]));
        setResizeLimits(740,433,1480,866);
        setSize(1060,620);
#else
        setSize(maxWidth,juce::jmin(maxHeight,static_cast<int>(maxWidth/device::skinRatio[0])+120));
#endif
        loadSkin();
#if RL_VINTAGE_EQ_FACE
        updateTimer();
#elif RL_JUDGE_FACE
        updateJudgeTimer();
#elif RL_TWIST_CURVES
        updateTwistTimer();
#else
        startTimerHz(30);
#endif
    }
    ~Editor() override {
        stopTimer();
#if RL_JUDGE_FACE || RL_TWIST_CURVES
        skinMenu.setLookAndFeel(nullptr);presetMenu.setLookAndFeel(nullptr);bypass.setLookAndFeel(nullptr);
#endif
#if RL_VINTAGE_EQ_FACE
        finishBandDrag();
        for(auto* menu:{&modelMenu,&skinMenu,&presetMenu})menu->setLookAndFeel(nullptr);
        bypass.setLookAndFeel(nullptr);
        analog.setLookAndFeel(nullptr);
#endif
        p.license.closePanel();
        for(auto& knob:knobs) knob.setLookAndFeel(nullptr);
    }

    void resized() override {
#if RL_TWIST_CURVES
        layoutTwist();
        return;
#endif
#if RL_JUDGE_FACE
        const auto bounds=getLocalBounds().reduced(5).toFloat();
        const float width=std::min(bounds.getWidth(),bounds.getHeight()*device::skinRatio[skin]);
        art=Rectangle<float>(width,width/device::skinRatio[skin]).withCentre(bounds.getCentre());
        constexpr float W=680.f,H=580.f;
        const auto mount=[this](juce::Component& c,Area area){c.setBounds(visuals::box(art,area).toNearestInt());};
        mount(presetMenu,{52.f/W,68.f/H,274.f/W,28.f/H});
        mount(skinMenu,{354.f/W,68.f/H,274.f/W,28.f/H});
        mount(bypass,{522.f/W,502.f/H,106.f/W,30.f/H});
        mount(license,{52.f/W,502.f/H,100.f/W,28.f/H});
        for(size_t i=0;i<knobs.size();++i)
            mount(knobs[i],{(58.f+static_cast<float>(i)*121.f)/W,364.f/H,80.f/W,80.f/H});
        return;
#endif
#if RL_VINTAGE_EQ_FACE
        const auto margin=getLocalBounds().reduced(5);
        std::array<bool,parameterCount> fitted{};
        for(const auto& item:device::slots[skin])if(item.radius>0)fitted[static_cast<size_t>(item.parameter)]=true;
        int extraCount=0;
        for(size_t i=1;i<parameterCount;++i)if(device::parameters[i].show&&!fitted[i])++extraCount;
        const int rows=extraCount>8?2:1;
        const int reserve=119+(rows-1)*49;
        const int columnsForFace=std::max(1,(extraCount+rows-1)/rows);
        const float width=std::min(float(margin.getWidth()),(margin.getHeight()-reserve)*device::skinRatio[skin]);
        const float imageHeight=width/device::skinRatio[skin];
        shell=Rectangle<float>(width,imageHeight+reserve).withCentre(margin.toFloat().getCentre());
        art=shell.withTrimmedTop(35).withHeight(imageHeight);
#else
        size_t shown=0;
        {
            std::array<bool,parameterCount> used{};
            for(const auto& item:device::slots[skin]) if(item.radius>0) used[static_cast<size_t>(item.parameter)]=true;
            for(size_t i=0;i<parameterCount;++i) if(!used[i]&&device::parameters[i].show) ++shown;
        }
        const int bar=33, rows=std::max(2,static_cast<int>((shown+columns-1)/columns));
#if RL_TWIST_CURVES
        constexpr int rhythmHeight=115;
#else
        constexpr int rhythmHeight=0;
#endif
        const auto content=getLocalBounds().withTrimmedBottom(bar+rows*rowHeight+22+rhythmHeight);
        const int controlTop=content.getBottom()+rhythmHeight;
#if RL_TWIST_CURVES
        curves=getLocalBounds().reduced(8).toFloat().withY(float(content.getBottom()+4)).withHeight(106);
#endif
        const float ratio=device::skinRatio[skin];
        const float w=std::min(static_cast<float>(content.getWidth()),content.getHeight()*ratio);
        art=Rectangle<float>(w,w/ratio).withCentre(content.toFloat().getCentre());
#endif
        inPanel.fill(false);
        for(const auto& item:device::slots[skin]) {
            if(item.radius<=0) continue;
            const auto i=static_cast<size_t>(item.parameter);
            const float size=item.radius*2*art.getWidth();
            knobs[i].setBounds(Rectangle<float>(size,size).withCentre({art.getX()+art.getWidth()*item.x,
                                  art.getY()+art.getHeight()*item.y}).toNearestInt());
            inPanel[i]=true;
        }
        size_t extra=0;
#if RL_VINTAGE_EQ_FACE
        const float knobCell=(art.getWidth()-18)/columnsForFace;
        supplementLabelWidth=knobCell;
#endif
        for(size_t i=0;i<parameterCount;++i) {
            if(inPanel[i]||!device::parameters[i].show) continue;
#if RL_VINTAGE_EQ_FACE
            if(i==0)continue;
            const float size=std::min(29.f,knobCell*.62f);
            const float x=art.getX()+9+knobCell*(static_cast<float>(extra%columnsForFace)+.5f);
            const float y=art.getBottom()+25+49*static_cast<float>(extra/columnsForFace);
            knobs[i].setBounds(Rectangle<float>(size,size).withCentre({x,y}).toNearestInt());
#else
            const int column=static_cast<int>(extra)%columns, row=static_cast<int>(extra)/columns;
            const int width=getWidth()/columns;
            knobs[i].setBounds(column*width+6,controlTop+bar+row*rowHeight+5,28,28);
#endif
            ++extra;
        }
#if RL_VINTAGE_EQ_FACE
        const int menuWidth=juce::roundToInt(shell.getWidth()*.26f);
        const auto frame=shell.toNearestInt();
        skinMenu.setBounds(frame.getX()+8,frame.getY()+6,menuWidth,24);
        presetMenu.setBounds(skinMenu.getRight()+6,frame.getY()+6,menuWidth,24);
        modelMenu.setBounds(frame.getRight()-menuWidth-8,frame.getY()+6,menuWidth,24);
        bypass.setBounds(frame.getRight()-74,frame.getBottom()-22,65,17);
        analog.setBounds(bypass.getX()-87,frame.getBottom()-22,82,17);
        license.setBounds(frame.getX()+7,frame.getBottom()-22,56,17);
#else
        const int y=controlTop+4;
        skinMenu.setBounds(7,y,juce::jmin(174,getWidth()/3),25);
        presetMenu.setBounds(skinMenu.getRight()+6,y,juce::jmin(165,getWidth()/3),25);
        bypass.setBounds(getWidth()-79,y,76,25);
        if(analog.isVisible())analog.setBounds(bypass.getX()-100,y,96,25);
        license.setBounds(presetMenu.getRight()+5,y,59,25);
#endif
    }
    void paint(Graphics& g) override {
        g.fillAll(Colour(0xff171619));
#if RL_TWIST_CURVES
        // Continuous Storm Chaser chassis renders full-bleed inside art without separated split box
#endif
#if RL_VINTAGE_EQ_FACE
        g.setGradientFill(juce::ColourGradient(look.metal.brighter(.21f),shell.getTopLeft(),
                                               look.metal.darker(.48f),shell.getBottomLeft(),false));
        g.fillRoundedRectangle(shell,7);
        g.setColour(look.accent.withAlpha(.42f));
        g.drawRoundedRectangle(shell.reduced(.9f),7,1);
#endif
        g.setImageResamplingQuality(Graphics::highResamplingQuality);
        g.drawImage(images[skin],art);
#if RL_JUDGE_FACE
        constexpr float W=680.f,H=580.f;
        visuals::paintCourt(g,art,skin,gavels[static_cast<size_t>(skin)],blocks[static_cast<size_t>(skin)],display[2],look.accent);
        const Colour labelInk=skin==1?Colour(0xff2c1e12):Colour(0xfff6dfc2);
        const Colour valInk=skin==1?Colour(0xff5e4122):look.accent.brighter(.25f);
        for(size_t i=0;i<knobs.size();++i){
            const auto b=knobs[i].getBounds().toFloat();
            const float cw=108.f/W*art.getWidth();
            text(g,knobs[i].getName(),Rectangle<float>(cw,18.f/H*art.getHeight()).withCentre({b.getCentreX(),art.getY()+348.f/H*art.getHeight()}),
                 std::max(12.f,art.getHeight()*.022f),labelInk);
            text(g,knobs[i].getTextFromValue(knobs[i].getValue()),Rectangle<float>(cw,18.f/H*art.getHeight()).withCentre({b.getCentreX(),art.getY()+460.f/H*art.getHeight()}),
                 std::max(12.f,art.getHeight()*.021f),valInk);
        }
        rl::paintBadge(g,visuals::box(art,{414.f/W,540.f/H,214.f/W,22.f/H}),labelInk,
                       BinaryData::rl_eprouvette_mask_png,BinaryData::rl_eprouvette_mask_pngSize);
        return;
#endif
        g_rlBypassed=bypass.getToggleState();
        visuals::paint(g,art,skin,p.controls(),display,displayStep,look.accent);
#if RL_TWIST_CURVES
        paintRhythm(g);
        for(size_t i=0;i<parameterCount;++i){
            if(!knobs[i].isVisible())continue;
            const auto b=knobs[i].getBounds().toFloat();
            const float cw=(i<5?98.f:80.f)/visuals::W_TW*art.getWidth();
            const float labelY=art.getY()+416.f/visuals::H_TW*art.getHeight();
            const float valY=art.getY()+522.f/visuals::H_TW*art.getHeight();
            text(g,knobs[i].getName(),Rectangle<float>(cw,18.f/visuals::H_TW*art.getHeight()).withCentre({b.getCentreX(),labelY}),
                 std::max(12.f,art.getHeight()*.021f),Colour(0xfff3e5d1));
            text(g,knobs[i].getTextFromValue(knobs[i].getValue()),Rectangle<float>(cw,18.f/visuals::H_TW*art.getHeight()).withCentre({b.getCentreX(),valY}),
                 std::max(12.f,art.getHeight()*.020f),look.accent.brighter(.2f));
        }
        rl::paintBadge(g,visuals::box(art,visuals::pxArea(804.f,574.f,234.f,24.f)),look.accent.brighter(.25f),
                       BinaryData::rl_eprouvette_mask_png,BinaryData::rl_eprouvette_mask_pngSize);
        return;
#endif
        for(size_t i=0;i<parameterCount;++i) {
            if(inPanel[i]||!device::parameters[i].show) continue;
            const auto b=knobs[i].getBounds();
            const auto name=knobs[i].getName();
#if RL_VINTAGE_EQ_FACE
            if(i==0)continue;
            const auto cell=Rectangle<float>(supplementLabelWidth-3,13).withCentre({float(b.getCentreX()),float(b.getY()-5)});
            text(g,name,cell,9.5f,Colour(0xfff3e5d1));
            text(g,knobs[i].getTextFromValue(knobs[i].getValue()),cell.withY(float(b.getBottom()+1)),10,look.accent.brighter(.5f));
#else
            text(g,name,{static_cast<float>(b.getRight()+2),static_cast<float>(b.getY()),getWidth()/static_cast<float>(columns)-38,13},
                 12,Colour(0xffe4dbca));
            text(g,knobs[i].getTextFromValue(knobs[i].getValue()),
                 {static_cast<float>(b.getRight()+2),static_cast<float>(b.getY()+14),getWidth()/static_cast<float>(columns)-38,13},
                 12,look.accent.brighter(.3f));
#endif
        }
#if RL_VINTAGE_EQ_FACE
        rl::paintBadge(g,shell.withTop(shell.getBottom()-21).withTrimmedRight(166).reduced(10,1),
                       look.accent.brighter(.25f), BinaryData::rl_eprouvette_mask_png,
                       BinaryData::rl_eprouvette_mask_pngSize);
#else
        rl::paintBadge(g, getLocalBounds().removeFromBottom(21).reduced(12,1).toFloat(),
                       look.accent.brighter(.25f), BinaryData::rl_eprouvette_mask_png,
                       BinaryData::rl_eprouvette_mask_pngSize);
#endif
    }
    void mouseDown(const juce::MouseEvent& event) override {
#if RL_TWIST_CURVES
        if(twistClick(event.position,true))return;
        if(editRhythm(event.position))return;
#endif
#if RL_VINTAGE_EQ_FACE
        finishBandDrag();
        if(skin==0){
            dragBand=visuals::hitBand(art,event.position,p.controls());
            if(dragBand>=0){
                for(int offset=0;offset<2;++offset)bandParameter(offset)->beginChangeGesture();
                return;
            }
        }
#endif
        select(event.position);
    }
    void mouseDrag(const juce::MouseEvent& event) override {
#if RL_TWIST_CURVES
        if(twistDragBpm(event.position))return;
        if(editRhythm(event.position))return;
#endif
#if RL_VINTAGE_EQ_FACE
        if(dragBand>=0){
            const auto values=visuals::bandValue(art,event.position,dragBand);
            auto* gain=bandParameter(0);auto* frequency=bandParameter(1);
            gain->setValueNotifyingHost(gain->convertTo0to1(values.y));
            frequency->setValueNotifyingHost(frequency->convertTo0to1(values.x));
        }else visuals::drag(fraction(event.position),skin,[this](int i,float v){p.change(i,v);});
#else
        visuals::drag(fraction(event.position),skin,[this](int i,float v){p.change(i,v);});
#endif
    }
#if RL_VINTAGE_EQ_FACE
    void mouseUp(const juce::MouseEvent&) override {finishBandDrag();}
#endif

private:
#if RL_TWIST_CURVES
    void visibilityChanged() override {updateTwistTimer();}
    void parentHierarchyChanged() override {updateTwistTimer();}
    void updateTwistTimer(){if(isShowing())startTimerHz(24);else stopTimer();}
    void layoutTwist(){
        const auto bounds=getLocalBounds().reduced(5).toFloat();
        const float aspect=device::skinRatio[skin];
        const float w=std::min(bounds.getWidth(),bounds.getHeight()*aspect);
        art=Rectangle<float>(w,w/aspect).withCentre(bounds.getCentre());
        const auto mount=[this](juce::Component& c,Area a){c.setBounds(visuals::box(art,a).toNearestInt());};
        mount(presetMenu,visuals::pxArea(306.f,17.f,254.f,30.f));
        mount(skinMenu,visuals::pxArea(572.f,17.f,206.f,30.f));
        curves=visuals::box(art,visuals::editorWell);
        inPanel.fill(true);
        const std::array<std::pair<size_t,float>,9> rowKnobs {{{0,74.f},{1,178.f},{2,282.f},{3,386.f},{4,490.f},
                                                              {8,600.f},{9,684.f},{16,768.f},{15,852.f}}};
        const float kw=64.f/visuals::W_TW*art.getWidth();
        const float cy=art.getY()+474.f/visuals::H_TW*art.getHeight();
        for(const auto& [idx,cx]:rowKnobs){
            knobs[idx].setVisible(true);
            knobs[idx].setBounds(Rectangle<float>(kw,kw).withCentre({art.getX()+cx/visuals::W_TW*art.getWidth(),cy}).toNearestInt());
            inPanel[idx]=false;
        }
        mount(bypass,visuals::pxArea(928.f,428.f,104.f,34.f));
        mount(license,visuals::pxArea(928.f,478.f,104.f,28.f));
    }
    bool twistClick(juce::Point<float> pt,bool isDown){
        const auto f=fraction(pt);
        for(int t=0;t<3;++t)if(visuals::inside(visuals::viewTabs[t],f)){
            if(isDown){activeTwistTab=t;repaint();}
            return true;
        }
        const auto vals=p.controls();
        if(isDown&&visuals::inside(visuals::playBtnArea,f)){p.change(10,vals[10]>.5f?0.f:1.f);return true;}
        if(isDown&&visuals::inside(visuals::syncBtnArea,f)){p.change(7,vals[7]>.5f?0.f:1.f);return true;}
        if(isDown&&visuals::inside(visuals::divBoxArea,f)){p.change(5,float((int(vals[5])+1)%10));return true;}
        if(isDown&&visuals::inside(visuals::bpmBoxArea,f)){bpmDragStartY=pt.y;bpmDragBase=vals[6];draggingBpm=true;return true;}
        draggingBpm=false;
        return false;
    }
    bool twistDragBpm(juce::Point<float> pt){
        if(!draggingBpm)return false;
        p.change(6,std::clamp(bpmDragBase+(bpmDragStartY-pt.y)*.5f,30.f,300.f));
        return true;
    }
    bool editRhythm(juce::Point<float> pt){
        if(!curves.contains(pt))return false;
        const auto values=p.controls();
        const int step=juce::jlimit(0,15,static_cast<int>((pt.x-curves.getX())*16/curves.getWidth()));
        if(activeTwistTab==2){
            const int lane=juce::jlimit(0,3,static_cast<int>((pt.y-curves.getY())*4/curves.getHeight()));
            auto mask=device::pattern(values);
            mask[static_cast<size_t>(lane)]^=1u<<step;
            for(int j=0;j<4;++j)p.change(11+j,static_cast<float>(mask[static_cast<size_t>(j)]));
            p.change(3,0.f);repaint();return true;
        }
        const int value=juce::jlimit(0,15,juce::roundToInt((pt.y-curves.getY())*15/curves.getHeight()));
        const int base=(activeTwistTab==0?17:21);
        const int id=base+step/4,shift=(step%4)*4;
        const auto old=static_cast<unsigned>(values[static_cast<size_t>(id)]);
        const auto updated=(old&~(15u<<shift))|(static_cast<unsigned>(value)<<shift);
        if(updated!=old)p.change(id,static_cast<float>(updated));
        repaint();return true;
    }
    void paintRhythm(Graphics& g){
        const auto values=p.controls();
        const char* const tabNames[]{"TEMPS","VOLUME","GRILLE 16 PAS"};
        for(int t=0;t<3;++t){
            const auto r=visuals::box(art,visuals::viewTabs[t]);
            const bool active=(activeTwistTab==t);
            const auto& spr=active?twistTabOn[static_cast<size_t>(skin)]:twistTabOff[static_cast<size_t>(skin)];
            if(spr.isValid())g.drawImage(spr,r,juce::RectanglePlacement::stretchToFit);
            text(g,tabNames[t],r,std::max(12.f,r.getHeight()*.42f),active?Colour(0xff140f0c):Colour(0xfff1e2cd));
        }
        g.setImageResamplingQuality(Graphics::highResamplingQuality);
        const float dx=curves.getWidth()/16.f;
        if(displayStep>=0){
            g.setColour(look.accent.withAlpha(.15f));
            g.fillRect(curves.getX()+displayStep*dx,curves.getY(),dx,curves.getHeight());
        }
        for(int h=1;h<4;++h){
            const float yy=curves.getY()+curves.getHeight()*(h/4.f);
            g.setColour(look.accent.withAlpha(.16f));
            g.drawLine(curves.getX(),yy,curves.getRight(),yy,1.f);
        }
        for(int step=0;step<16;++step){
            const float x=curves.getX()+step*dx;
            g.setColour(look.accent.withAlpha(step%4==0?.42f:.16f));
            g.drawLine(x,curves.getY(),x,curves.getBottom(),step%4==0?1.3f:0.8f);
        }
        if(activeTwistTab==2){
            const auto mask=device::pattern(values);
            const char* const lanes[]{"STUTTER","REVERSE","GATE","ACTIFS"};
            const float rh=curves.getHeight()/4.f;
            for(int lane=0;lane<4;++lane){
                for(int step=0;step<16;++step){
                    const bool on=(mask[static_cast<size_t>(lane)]&(1u<<step))!=0;
                    const auto cell=Rectangle<float>(curves.getX()+step*dx,curves.getY()+lane*rh,dx,rh).reduced(3.f);
                    g.setColour(on?look.accent.withAlpha(step==displayStep?.98f:.78f):Colour(0x33ffffff));
                    g.fillRoundedRectangle(cell,3.f);
                }
                text(g,lanes[lane],{curves.getX()+6,curves.getY()+lane*rh,86,rh},12,Colour(0xffeef2f6));
            }
            return;
        }
        const int ghostBase=(activeTwistTab==0?21:17);
        const int activeBase=(activeTwistTab==0?17:21);
        juce::Path ghostLine,activeLine;
        for(int step=0;step<16;++step){
            const float px=curves.getX()+(step+.5f)*dx;
            const float gy=curves.getY()+device::curvePoint(values,ghostBase,step)*curves.getHeight();
            const float ay=curves.getY()+device::curvePoint(values,activeBase,step)*curves.getHeight();
            if(step==0){ghostLine.startNewSubPath(px,gy);activeLine.startNewSubPath(px,ay);}
            else{ghostLine.lineTo(px,gy);activeLine.lineTo(px,ay);}
        }
        g.setColour(look.accent.withAlpha(.28f));g.strokePath(ghostLine,juce::PathStrokeType(1.4f));
        g.setColour(look.accent);g.strokePath(activeLine,juce::PathStrokeType(2.4f));
        for(int step=0;step<16;++step){
            const float px=curves.getX()+(step+.5f)*dx;
            const float ay=curves.getY()+device::curvePoint(values,activeBase,step)*curves.getHeight();
            g.setColour(step==displayStep?Colour(0xffffffff):look.accent);
            g.fillEllipse(px-4.f,ay-4.f,8.f,8.f);
        }
        if(displayStep>=0){
            const float sx=curves.getX()+(displayStep+.5f)*dx;
            g.setColour(Colour(0xc8ffffff));
            g.drawLine(sx,curves.getY(),sx,curves.getBottom(),1.6f);
        }
    }
    Rectangle<float> curves;
    std::array<juce::Image,3> twistKnobBases,twistKnobNeedles,twistTabOff,twistTabOn,twistBypassOff,twistBypassOn;
    int activeTwistTab=0;
    bool draggingBpm=false;
    float bpmDragStartY=0,bpmDragBase=128.f;
#endif
#if RL_JUDGE_FACE
    void visibilityChanged() override {updateJudgeTimer();}
    void parentHierarchyChanged() override {updateJudgeTimer();}
    void updateJudgeTimer(){if(isShowing())startTimerHz(24);else stopTimer();}
    std::array<juce::Image,3> gavels,blocks,knobBases,knobNeedles,bypassOff,bypassOn;
#endif
#if RL_VINTAGE_EQ_FACE
    void visibilityChanged() override {updateTimer();}
    void parentHierarchyChanged() override {updateTimer();}
    void updateTimer() {if(isShowing())startTimerHz(24);else stopTimer();}
    juce::RangedAudioParameter* bandParameter(int offset) {
        return p.state.getParameter(device::parameters[3+3*dragBand+offset].id);
    }
    void finishBandDrag() {
        if(dragBand<0)return;
        for(int offset=0;offset<2;++offset)bandParameter(offset)->endChangeGesture();
        dragBand=-1;
    }
    void selectModelSkin(int model) {
        shownModel=model;
        const auto match=std::find(device::skinModel.begin(),device::skinModel.end(),model);
        const int fallback=model<=1?0:model==3?1:2;
        const int target=match==device::skinModel.end()?fallback:static_cast<int>(match-device::skinModel.begin());
        if(target!=skin){p.skin.store(target);loadSkin();}
    }
    Rectangle<float> shell;
    float supplementLabelWidth=0;
    juce::ComboBox modelMenu;
    int dragBand=-1,shownModel=-1;
#endif
    using Attachment=juce::AudioProcessorValueTreeState::SliderAttachment;
    static constexpr int rowHeight=38, columns=6;
    juce::Point<float> fraction(juce::Point<float> pos) const {
        return {(pos.x-art.getX())/std::max(1.0f,art.getWidth()),(pos.y-art.getY())/std::max(1.0f,art.getHeight())};
    }
    void select(juce::Point<float> pos) {
        visuals::click(fraction(pos),skin,p.controls(),[this](int i,float v){
            if(i<0){ // bouton EQ IN / BYPASS dessiné sur la façade
                if(auto* b=p.state.getParameter("bypass")){b->beginChangeGesture();b->setValueNotifyingHost(b->getValue()>.5f?0.0f:1.0f);b->endChangeGesture();}
                repaint();return;
            }
            p.change(i,v);});
    }
    void loadSkin() {
#if RL_VINTAGE_EQ_FACE
        finishBandDrag();
#endif
        skin=juce::jlimit(0,static_cast<int>(skinCount)-1,p.skin.load());
        skinMenu.setSelectedId(skin+1,juce::dontSendNotification);
        look.accent=Colour(device::accent[skin]);
#if RL_VINTAGE_EQ_FACE
        look.metal=Colour(skin==0?0xff383336u:skin==1?0xff123649u:0xff4b3529u).interpolatedWith(look.accent.darker(.85f),.18f);
#elif RL_TWIST_CURVES
        look.metal=Colour(skin==0?0xff262529u:skin==1?0xff3d2a1eu:0xff1c242eu).interpolatedWith(look.accent.darker(.85f),.20f);
        look.twistKnobBase=twistKnobBases[static_cast<size_t>(skin)];
        look.twistKnobNeedle=twistKnobNeedles[static_cast<size_t>(skin)];
        look.twistBypassOff=twistBypassOff[static_cast<size_t>(skin)];
        look.twistBypassOn=twistBypassOn[static_cast<size_t>(skin)];
#endif
        look.caps.fill({});
#if !RL_JUDGE_FACE
        const auto& image=images[skin];
        for(const auto& dial:device::slots[skin]) {
            if(dial.radius<=0) continue;
            const int size=juce::roundToInt(dial.radius*image.getWidth()*2);
            const int x=juce::roundToInt(dial.x*image.getWidth())-size/2;
            const int y=juce::roundToInt(dial.y*image.getHeight())-size/2;
            look.caps[static_cast<size_t>(dial.parameter)]=image.getClippedImage({x,y,size,size});
        }
#else
        look.metal=Colour(skin==1?0xff5c4936u:0xff281c18u).interpolatedWith(look.accent.darker(.85f),.20f);
        look.judgeLightTheme=(skin==1);
        look.judgeKnobBase=knobBases[static_cast<size_t>(skin)];
        look.judgeKnobNeedle=knobNeedles[static_cast<size_t>(skin)];
        look.judgeBypassOff=bypassOff[static_cast<size_t>(skin)];
        look.judgeBypassOn=bypassOn[static_cast<size_t>(skin)];
#endif
        resized();
        repaint();
    }
    void timerCallback() override {
#if RL_VINTAGE_EQ_FACE
        const int model=juce::roundToInt(p.controls()[0]);
        if(shownModel!=model){
            modelMenu.setSelectedId(model+1,juce::dontSendNotification);
            selectModelSkin(model);
        }
#endif
        if(skin!=p.skin.load()) loadSkin();
        for(size_t i=0;i<display.size();++i) display[i]+=.45f*(p.readings[i].load()-display[i]);
        displayStep=p.step.load();
        repaint();
    }
    Processor& p;
    static constexpr size_t skinCount=device::skinNames.size();
    std::array<juce::Image,skinCount> images;
    PanelLook look;
    std::array<juce::Slider,parameterCount> knobs;
    std::array<std::unique_ptr<Attachment>,parameterCount> attachments;
    std::array<bool,parameterCount> inPanel {};
    juce::ComboBox skinMenu,presetMenu;
    juce::ToggleButton bypass {"Bypass"},analog {"Analogique"};
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> analogAttachment;
    juce::TextButton license {"Licence"};
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> bypassAttachment;
    Rectangle<float> art;
    std::array<float,3> display {};
    int skin=0,displayStep=-1;
};
juce::AudioProcessorEditor* Processor::createEditor() { return new Editor(*this); }
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new Processor; }
