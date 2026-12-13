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

inline bool g_rlBypassed=false; // état du bypass, lu par les façades qui ont un bouton EQ IN / BYPASS
#include "Visual.h"

class PanelLook final : public juce::LookAndFeel_V4 {
public:
    std::array<juce::Image,parameterCount> caps;
    Colour accent{0xffe6b07f};
    void drawRotarySlider(Graphics& g,int x,int y,int width,int height,float pos,float lo,float hi,juce::Slider& slider) override {
        const auto& cap=caps[static_cast<size_t>(slider.getComponentID().getIntValue())];
        const Rectangle<float> box(static_cast<float>(x),static_cast<float>(y),static_cast<float>(width),static_cast<float>(height));
        const auto centre=box.getCentre();
        const float angle=juce::jmap(pos,lo,hi)-2*pi;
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
            if(param.show) addAndMakeVisible(knob);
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
            p.skin.store(skinMenu.getSelectedId()-1);
#ifdef RL_SKIN_MODEL
            if(const int m=device::skinModel[static_cast<size_t>(skinMenu.getSelectedId()-1)];m>=0) p.change(0,static_cast<float>(m));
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
        bypassAttachment=std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(p.state,"bypass",bypass);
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
        setSize(maxWidth,juce::jmin(maxHeight,static_cast<int>(maxWidth/device::skinRatio[0])+120));
        loadSkin();
        startTimerHz(30);
    }
    ~Editor() override {
        stopTimer();
        p.license.closePanel();
        for(auto& knob:knobs) knob.setLookAndFeel(nullptr);
    }

    void resized() override {
        size_t shown=0;
        {
            std::array<bool,parameterCount> used{};
            for(const auto& item:device::slots[skin]) if(item.radius>0) used[static_cast<size_t>(item.parameter)]=true;
            for(size_t i=0;i<parameterCount;++i) if(!used[i]&&device::parameters[i].show) ++shown;
        }
        const int bar=33, rows=std::max(2,static_cast<int>((shown+columns-1)/columns));
        const auto content=getLocalBounds().withTrimmedBottom(bar+rows*rowHeight+22);
        const float ratio=device::skinRatio[skin];
        const float w=std::min(static_cast<float>(content.getWidth()),content.getHeight()*ratio);
        art=Rectangle<float>(w,w/ratio).withCentre(content.toFloat().getCentre());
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
        for(size_t i=0;i<parameterCount;++i) {
            if(inPanel[i]||!device::parameters[i].show) continue;
            const int column=static_cast<int>(extra)%columns, row=static_cast<int>(extra)/columns;
            const int width=getWidth()/columns;
            knobs[i].setBounds(column*width+6,content.getBottom()+bar+row*rowHeight+5,28,28);
            ++extra;
        }
        const int y=content.getBottom()+4;
        skinMenu.setBounds(7,y,juce::jmin(174,getWidth()/3),25);
        presetMenu.setBounds(skinMenu.getRight()+6,y,juce::jmin(165,getWidth()/3),25);
        bypass.setBounds(getWidth()-79,y,76,25);
        if(analog.isVisible()) analog.setBounds(bypass.getX()-100,y,96,25);
        license.setBounds(presetMenu.getRight()+5,y,59,25);
    }
    void paint(Graphics& g) override {
        g.fillAll(Colour(0xff171619));
        g.setImageResamplingQuality(Graphics::highResamplingQuality);
        g.drawImage(images[skin],art);
        g_rlBypassed=p.state.getRawParameterValue("bypass")->load()>.5f;
        visuals::paint(g,art,skin,p.controls(),display,displayStep,look.accent);
        for(size_t i=0;i<parameterCount;++i) {
            if(inPanel[i]||!device::parameters[i].show) continue;
            const auto b=knobs[i].getBounds();
            const auto name=knobs[i].getName();
            text(g,name,{static_cast<float>(b.getRight()+2),static_cast<float>(b.getY()),getWidth()/static_cast<float>(columns)-38,13},
                 12,Colour(0xffe4dbca));
            text(g,knobs[i].getTextFromValue(knobs[i].getValue()),
                 {static_cast<float>(b.getRight()+2),static_cast<float>(b.getY()+14),getWidth()/static_cast<float>(columns)-38,13},
                 12,look.accent.brighter(.3f));
        }
        rl::paintBadge(g, getLocalBounds().removeFromBottom(21).reduced(12,1).toFloat(),
                       look.accent.brighter(.25f), BinaryData::rl_eprouvette_mask_png,
                       BinaryData::rl_eprouvette_mask_pngSize);
    }
    void mouseDown(const juce::MouseEvent& event) override { select(event.position); }
    void mouseDrag(const juce::MouseEvent& event) override { visuals::drag(fraction(event.position),skin,[this](int i,float v){p.change(i,v);}); }

private:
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
        skin=juce::jlimit(0,static_cast<int>(skinCount)-1,p.skin.load());
        skinMenu.setSelectedId(skin+1,juce::dontSendNotification);
        look.accent=Colour(device::accent[skin]);
        look.caps.fill({});
        const auto& image=images[skin];
        for(const auto& dial:device::slots[skin]) {
            if(dial.radius<=0) continue;
            const int size=juce::roundToInt(dial.radius*image.getWidth()*2);
            const int x=juce::roundToInt(dial.x*image.getWidth())-size/2;
            const int y=juce::roundToInt(dial.y*image.getHeight())-size/2;
            look.caps[static_cast<size_t>(dial.parameter)]=image.getClippedImage({x,y,size,size});
        }
        resized();
        repaint();
    }
    void timerCallback() override {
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
    juce::ToggleButton bypass {"Bypass"};
    juce::ToggleButton analog {"Analogique"};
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
