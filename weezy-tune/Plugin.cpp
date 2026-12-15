#include <juce_audio_utils/juce_audio_utils.h>
#include "BinaryData.h"
#include "Engine.h"
#include "../common/brand/RoomLabsBadge.h"

namespace {
using namespace juce;
using State=AudioProcessorValueTreeState;
constexpr std::array notes{"C","C#","D","D#","E","F","F#","G","G#","A","A#","B"};
constexpr std::array skins{"Noir Chrome","Verre émeraude"};
constexpr std::array effects{"FLANGER","REVERB","EQ / PHONE","DRIVE","STUTTER","SLIDE","GLITCH","VOICE FOLLOW"};
constexpr std::array presetNames{"Clean Lead","Mixtape Snap","Robot R&B","Ad-lib Phone","Late Night","Emerald Harmony"};
constexpr const char* labels[8][3]{
    {"Rate","Depth","Mix"},{"Predelay","Decay","Mix"},{"Low Cut","High Cut","Mix"},{"Drive","Tone","Mix"},
    {"Time","Division","Mix"},{"Interval","Time","Amount"},{"Probability","Rate","Mix"},{"Level","Duck","Mix"}
};

State::ParameterLayout layout(){
    State::ParameterLayout result;
    result.add(std::make_unique<AudioParameterChoice>(ParameterID{"root",1},"Root",StringArray(notes.data(),int(notes.size())),0));
    result.add(std::make_unique<AudioParameterChoice>(ParameterID{"scale",1},"Scale",StringArray{"Chromatic","Major","Minor","Custom"},0));
    result.add(std::make_unique<AudioParameterFloat>(ParameterID{"retune",1},"Retune Speed",NormalisableRange<float>(0.f,220.f,1.f,.55f),32.f,AudioParameterFloatAttributes{}.withLabel("ms")));
    result.add(std::make_unique<AudioParameterFloat>(ParameterID{"human",1},"Humanize",0.f,1.f,.25f));
    result.add(std::make_unique<AudioParameterFloat>(ParameterID{"amount",1},"Correction",0.f,1.f,1.f));
    result.add(std::make_unique<AudioParameterFloat>(ParameterID{"mix",1},"Mix",0.f,1.f,1.f));
    result.add(std::make_unique<AudioParameterBool>(ParameterID{"bypass",1},"Bypass",false));
    for(int i=0;i<12;++i)
        result.add(std::make_unique<AudioParameterBool>(ParameterID{"degree"+String(i),1},"Scale degree "+String(i),true));
    result.add(std::make_unique<AudioParameterChoice>(ParameterID{"mode",1},"Mode",StringArray{"Correct","Tune","Hard"},0));
    result.add(std::make_unique<AudioParameterFloat>(ParameterID{"master",1},"Master",NormalisableRange<float>(-24.f,6.f,.1f),-.5f));
    for (int i=0;i<8;++i){
        result.add(std::make_unique<AudioParameterBool>(ParameterID{"fx"+String(i),1},effects[i],false));
        for(int k=0;k<3;++k)result.add(std::make_unique<AudioParameterFloat>(
            ParameterID{"fx"+String(i)+"_"+String(k),1},String(effects[i])+" "+labels[i][k],0.f,1.f,k==2?.4f:.5f));
    }
    return result;
}

class Processor final:public AudioProcessor {
public:
    Processor():AudioProcessor(BusesProperties().withInput("Input",AudioChannelSet::stereo(),true)
                                             .withOutput("Output",AudioChannelSet::stereo(),true)),
        state(*this,nullptr,"WeezyTune",layout()) {
        for(int i=0;i<12;++i)degrees[i]=state.getRawParameterValue("degree"+String(i));
        for(int i=0;i<8;++i){
            enabled[i]=state.getRawParameterValue("fx"+String(i));
            for(int k=0;k<3;++k)fxValues[i][k]=state.getRawParameterValue("fx"+String(i)+"_"+String(k));
        }
    }
    const String getName()const override{return JucePlugin_Name;}
    bool acceptsMidi()const override{return false;}
    bool producesMidi()const override{return false;}
    bool isMidiEffect()const override{return false;}
    bool hasEditor()const override{return true;}
    double getTailLengthSeconds()const override{return .05;}
    int getNumPrograms()override{return 6;}
    int getCurrentProgram()override{return preset.load();}
    void setCurrentProgram(int i)override{setPreset(i);}
    const String getProgramName(int i)override{return presetNames[size_t(jlimit(0,5,i))];}
    void changeProgramName(int,const String&)override{}
    bool isBusesLayoutSupported(const BusesLayout& bus)const override{
        const auto out=bus.getMainOutputChannelSet();
        return out==bus.getMainInputChannelSet()&&(out==AudioChannelSet::mono()||out==AudioChannelSet::stereo());
    }
    AudioProcessorParameter* getBypassParameter()const override{return state.getParameter("bypass");}
    void prepareToPlay(double rate,int)override{sampleRate=rate;engine.prepare(rate);setLatencySamples(engine.latency());}
    void reset()override{engine.reset();}
    void releaseResources()override{}
    void processBlock(AudioBuffer<float>& audio,MidiBuffer&)override{process(audio,false);}
    void processBlockBypassed(AudioBuffer<float>& audio,MidiBuffer&)override{process(audio,true);}
    tune::Settings read()const{
        tune::Settings s;
        s.root=int(root->load());s.scale=int(scale->load());s.bypass=bypass->load()>.5f;
        s.retuneMs=retune->load();s.human=human->load();s.amount=amount->load();s.mix=mix->load();
        s.custom=0;
        for(int i=0;i<12;++i)if(degrees[i]->load()>.5f)s.custom|=1u<<i;
        return s;
    }
    void toggleDegree(int key){
        const auto settings=read();
        if(settings.scale!=3)return;
        auto& param=*state.getParameter("degree"+String(tune::pitchClass(key-settings.root)));
        param.beginChangeGesture();
        param.setValueNotifyingHost(param.getValue()>.5f?0.f:1.f);
        param.endChangeGesture();
    }
    void setPreset(int requested){
        const int i=jlimit(0,5,requested);
        preset.store(i);
        const auto set=[this](const String& id,float value){
            auto& param=*state.getParameter(id);
            param.beginChangeGesture();param.setValueNotifyingHost(param.convertTo0to1(value));param.endChangeGesture();
        };
        set("mode",float(i==1||i==2?2:i==3?1:0));
        set("retune",i==1?4.f:i==2?8.f:i==4?65.f:32.f);
        set("human",i==4?.64f:.25f);
        for(int j=0;j<8;++j)set("fx"+String(j),j==1&&i==4||j==2&&i==3||j==5&&i==1||j==7&&i==5?1.f:0.f);
    }
    void getStateInformation(MemoryBlock& out)override{
        auto snapshot=state.copyState();
        snapshot.setProperty("preset",preset.load(),nullptr);
        snapshot.setProperty("skin",skin.load(),nullptr);
        snapshot.setProperty("width",width.load(),nullptr);
        if(auto xml=snapshot.createXml())copyXmlToBinary(*xml,out);
    }
    void setStateInformation(const void* data,int bytes)override{
        if(auto xml=getXmlFromBinary(data,bytes);xml&&xml->hasTagName(state.state.getType())){
            auto snapshot=ValueTree::fromXml(*xml);
            preset.store(jlimit(0,5,int(snapshot.getProperty("preset",0))));
            skin.store(jlimit(0,1,int(snapshot.getProperty("skin",0))));
            width.store(jlimit(0,1500,int(snapshot.getProperty("width",0))));
            state.replaceState(snapshot);
            for(const auto& item:snapshot){
                if(auto* parameter=state.getParameter(item.getProperty("id").toString())){
                    const auto value=parameter->convertTo0to1(float(item.getProperty("value")));
                    if(parameter->getValue()!=value)
                        parameter->setValueNotifyingHost(value);
                }
            }
        }
    }
    AudioProcessorEditor* createEditor()override;
    State state;
    std::atomic<int> note{-1},skin{},width{},preset{};
    std::atomic<float> cents{},level{};
private:
    void process(AudioBuffer<float>& audio,bool hostBypassed){
        ScopedNoDenormals noDenormals;
        if(audio.getNumChannels()==0||engine.latency()==0)return;
        weezy::Settings s;s.pitch=read();
        s.pitch.bypass=s.pitch.bypass||hostBypassed;
        s.mode=int(mode->load());s.master=master->load();
        for(size_t fx=0;fx<enabled.size();++fx){
            s.enabled[fx]=enabled[fx]->load()>.5f&&!s.pitch.bypass;
            for(size_t k=0;k<3;++k)s.controls[fx][k]=fxValues[fx][k]->load();
        }
        if(s.pitch.bypass){s.master=0;s.mode=0;}
        double bpm=120;
        if(auto* ph=getPlayHead())if(const auto head=ph->getPosition()){
            bpm=std::clamp(head->getBpm().orFallback(120.),35.,300.);
            if(head->getIsPlaying())beat=head->getPpqPosition().orFallback(beat);
        }
        const double increment=bpm/(60.0*sampleRate);
        engine.configure(s);
        auto* left=audio.getWritePointer(0);
        auto* right=audio.getNumChannels()>1?audio.getWritePointer(1):nullptr;
        float peak=0.f;
        for(int i=0;i<audio.getNumSamples();++i){
            const auto v=engine.tick(left[i],right?right[i]:left[i],beat);
            beat+=increment;
            left[i]=v[0];
            if(right)right[i]=v[1];
            peak=std::max({peak,std::abs(v[0]),std::abs(v[1])});
        }
        note.store(engine.note(),std::memory_order_relaxed);
        cents.store(engine.cents(),std::memory_order_relaxed);
        level.store(peak,std::memory_order_relaxed);
    }
    std::atomic<float>* root=state.getRawParameterValue("root");
    std::atomic<float>* scale=state.getRawParameterValue("scale");
    std::atomic<float>* retune=state.getRawParameterValue("retune");
    std::atomic<float>* human=state.getRawParameterValue("human");
    std::atomic<float>* amount=state.getRawParameterValue("amount");
    std::atomic<float>* mix=state.getRawParameterValue("mix");
    std::atomic<float>* bypass=state.getRawParameterValue("bypass");
    std::array<std::atomic<float>*,12> degrees{};
    weezy::Engine engine;
    std::atomic<float>* mode=state.getRawParameterValue("mode");
    std::atomic<float>* master=state.getRawParameterValue("master");
    std::array<std::atomic<float>*,8> enabled{};
    std::array<std::array<std::atomic<float>*,3>,8> fxValues{};
    double sampleRate=48000,beat=0;
};


Image bitmap(const String& requested){
    for(int i=0;i<BinaryData::namedResourceListSize;++i)
        if(requested==BinaryData::originalFilenames[i]){
            int size=0;const auto bytes=BinaryData::getNamedResource(BinaryData::namedResourceList[i],size);
            return ImageCache::getFromMemory(bytes,size);
        }
    return {};
}
class PanelLook final:public LookAndFeel_V4{
public:
    Image cap,needle,button;
    Colour light;
    Font getComboBoxFont(ComboBox& b)override{
        return Font(FontOptions(jlimit(10.f,15.f,b.getHeight()*.50f),Font::plain));
    }
    void drawButtonBackground(Graphics& g,Button& b,const Colour&,bool over,bool down)override{
        const auto bounds=b.getLocalBounds().toFloat();
        g.setColour(Colour(0xff141923));g.fillRoundedRectangle(bounds.reduced(1.f),5.f);
        g.setOpacity(1.f);g.drawImage(button,bounds,RectanglePlacement::stretchToFit);
        g.setColour(light.withAlpha(b.getToggleState()||down?.9f:over?.6f:.26f));
        g.drawRoundedRectangle(bounds.reduced(1.f),5.f,b.getToggleState()?1.8f:1.f);
    }
    void drawRotarySlider(Graphics& g,int x,int y,int w,int h,float value,float lo,float hi,Slider&)override{
        const auto center=Point<float>(x+w*.5f,y+h*.5f);
        const float radius=std::min(w,h)*.42f;
        const auto area=Rectangle<float>(radius*2,radius*2).withCentre(center);
        g.setColour(Colour(0xff090c11));g.fillEllipse(area);
        g.setOpacity(1.f);g.drawImage(cap,area,RectanglePlacement::centred);
        Path arc;arc.addCentredArc(center.x,center.y,radius,radius,0.f,lo,jmap(value,lo,hi),true);
        g.setColour(light);g.strokePath(arc,PathStrokeType(2.f,PathStrokeType::curved,PathStrokeType::rounded));
        const auto angle=jmap(value,lo,hi);
        Graphics::ScopedSaveState save(g);
        g.addTransform(AffineTransform::rotation(angle-MathConstants<float>::twoPi,center.x,center.y));
        g.drawImage(needle,area,RectanglePlacement::centred);
        g.setColour(light);g.drawLine(center.x,center.y-radius*.42f,center.x,center.y-radius*.71f,2.f);
    }
};
class Editor final:public AudioProcessorEditor,private Timer {
public:
    explicit Editor(Processor& processor):AudioProcessorEditor(processor),p(processor){
        for(int i=0;i<2;++i){
            backgrounds[i]=bitmap("panel"+String(i)+".png");
            caps[i]=bitmap("cap"+String(i)+".png");
            needles[i]=bitmap("needle"+String(i)+".png");
            buttons[i]=bitmap("button"+String(i)+".png");
            skin.addItem(String::fromUTF8(skins[i]),i+1);
        }
        for(int i=0;i<12;++i)root.addItem(notes[i],i+1);
        scale.addItemList({"Chromatique","Majeur","Mineur",String::fromUTF8("Personnalisée")},1);
        for(int i=0;i<6;++i)presets.addItem(presetNames[i],i+1);
        mode.addItemList({"Correct","Tune","Hard"},1);
        for(auto* c:{&root,&scale,&skin,&presets,&mode}){c->setLookAndFeel(&look);addAndMakeVisible(c);}
        for(auto* c:{&close,&settings}){c->setLookAndFeel(&look);addAndMakeVisible(c);}
        rootBinding=std::make_unique<State::ComboBoxAttachment>(p.state,"root",root);
        scaleBinding=std::make_unique<State::ComboBoxAttachment>(p.state,"scale",scale);
        modeBinding=std::make_unique<State::ComboBoxAttachment>(p.state,"mode",mode);
        presets.onChange=[this]{p.setPreset(presets.getSelectedItemIndex());};
        skin.onChange=[this]{p.skin.store(skin.getSelectedItemIndex());syncSkin();};
        for(int i=0;i<3;++i){
            setup(dials[i]);
            bindings[i]=std::make_unique<State::SliderAttachment>(p.state,mainIds[i],dials[i]);
            dials[i].textFromValueFunction=[i](double x){
                if(i==0)return String(x,0)+" ms";
                if(i==2)return String(x,1)+" dB";
                return String(x*100.,0)+" %";
            };
            if(i==1)dials[i].valueFromTextFunction=[](const String& x){return x.getDoubleValue()/100.;};
            dials[i].updateText();
        }
        for(int i=0;i<8;++i){
            auto& btn=fx[i];btn.setButtonText(effects[i]);btn.setLookAndFeel(&look);
            btn.onClick=[this,i]{changeDrawer(active==i?-1:i);};
            addAndMakeVisible(btn);
        }
        drawerPower.setLookAndFeel(&look);addAndMakeVisible(drawerPower);
        for(auto& d:fxDials){
            setup(d);
            d.textFromValueFunction=[](double x){return String(x*100.,0)+" %";};
            d.valueFromTextFunction=[](const String& x){return x.getDoubleValue()/100.;};
        }
        close.onClick=[this]{changeDrawer(-1);};
        settings.onClick=[this]{showSettings=!showSettings;repaint();};
        setResizable(true,true);setResizeLimits(720,306,1500,880);
        const auto* screen=Desktop::getInstance().getDisplays().getPrimaryDisplay();
        const int room=screen?std::min(1040,int(screen->userArea.getWidth()*.66f)):960;
        const int w=jlimit(720,1500,p.width.load()>0?p.width.load():room);
        setSize(w,int(float(w)*.44f));
        syncSkin();changeDrawer(-1);startTimerHz(30);
    }
    ~Editor()override{
        for(auto* c:{&root,&scale,&skin,&presets,&mode})c->setLookAndFeel(nullptr);
        for(auto* c:std::array<Component*,3>{&close,&settings,&drawerPower})c->setLookAndFeel(nullptr);
        for(auto& b:fx)b.setLookAndFeel(nullptr);
        for(auto& d:dials)d.setLookAndFeel(nullptr);
        for(auto& d:fxDials)d.setLookAndFeel(nullptr);
    }
    void resized()override{
        p.width.store(getWidth());
        place(presets,285,30,137,30);place(root,451,30,72,30);place(scale,548,30,125,30);
        place(mode,708,30,119,30);place(settings,861,30,102,30);
        place(dials[0],26,92,126,101);place(dials[1],26,223,126,101);place(dials[2],633,139,145,131);
        for(int i=0;i<8;++i)place(fx[i],18+i*103,365,96,45);
        place(skin,862,366,112,39);
        place(drawerPower,30,468,133,30);
        for(int i=0;i<3;++i)place(fxDials[i],230+i*214,458,132,90);
        place(close,902,461,62,27);
    }
    void paint(Graphics& g)override{
        g.fillAll(Colour(0xff10151c));
        g.setImageResamplingQuality(Graphics::highResamplingQuality);
        g.drawImage(backgrounds[index],box(1,1,998,436),RectanglePlacement::stretchToFit);
        g.setColour(Colour(0xab0b1118));g.fillRoundedRectangle(box(8,9,984,74),px(9));
        g.setColour(look.light.withAlpha(.60f));g.drawRoundedRectangle(box(8,9,984,423),px(11),px(1.25f));
        title(g,"WEEZY TUNE",box(22,22,233,42),31,look.light);
        title(g,"PRESET",box(286,10,135,17),11,Colours::white);
        title(g,String::fromUTF8("TONALITÉ"),box(442,10,91,17),11,Colours::white);
        title(g,"GAMME",box(546,10,129,17),11,Colours::white);
        title(g,"MODE",box(711,10,116,17),11,Colours::white);
        title(g,"RETUNE",box(29,190,118,22),13,Colours::white);
        title(g,"HUMANIZE",box(29,321,118,22),13,Colours::white);
        title(g,"MASTER",box(648,270,115,22),13,Colours::white);
        paintPitch(g);paintOrb(g);
        rl::paintBadge(g,box(805,418,171,17),look.light,BinaryData::rl_eprouvette_mask_png,BinaryData::rl_eprouvette_mask_pngSize);
        if(active>=0){
            g.setColour(Colour(0xff171f28));g.fillRect(box(3,438,994,142));
            g.setColour(look.light.withAlpha(.37f));g.drawRect(box(8,443,984,132),px(1));
            title(g,effects[active],box(23,443,145,21),14,look.light);
            for(int i=0;i<3;++i)title(g,labels[active][i],box(230+i*214,545,132,24),13,Colours::white);
        }
        if(showSettings){
            const auto card=box(771,79,207,76);
            g.setColour(Colour(0xf51b2631));g.fillRoundedRectangle(card,px(6));
            title(g,"LATENCE AUDIO",box(777,86,195,22),12,look.light);
            title(g,String(p.getLatencySamples())+String::fromUTF8(" échantillons"),box(775,108,198,28),16,Colours::white);
        }
    }
    void mouseDown(const MouseEvent& e)override{
        if(!box(183,283,430,54).contains(e.position))return;
        const int key=jlimit(0,11,int((e.position.x-px(183))/px(430)*12.f));
        p.toggleDegree(key);
    }
private:
    void setup(Slider& d){
        d.setSliderStyle(Slider::RotaryHorizontalVerticalDrag);
        d.setTextBoxStyle(Slider::TextBoxBelow,false,78,19);
        d.setColour(Slider::textBoxTextColourId,Colours::white);
        d.setColour(Slider::textBoxBackgroundColourId,Colour(0xff111721));
        d.setLookAndFeel(&look);addAndMakeVisible(d);
    }
    void changeDrawer(int tab){
        for(auto& binding:fxBindings)binding.reset();
        drawerBinding.reset();
        active=tab;
        if(active>=0){
            const auto id="fx"+String(active);
            drawerBinding=std::make_unique<State::ButtonAttachment>(p.state,id,drawerPower);
            for(int i=0;i<3;++i)fxBindings[i]=std::make_unique<State::SliderAttachment>(p.state,id+"_"+String(i),fxDials[i]);
        }
        for(auto& d:fxDials)d.setVisible(active>=0);
        drawerPower.setVisible(active>=0);close.setVisible(active>=0);
        setSize(getWidth(),int(px(active>=0?580.f:440.f)));
        repaint();
    }
    float px(float v)const{return getWidth()*v*.001f;}
    Rectangle<float> box(float x,float y,float w,float h)const{return {px(x),px(y),px(w),px(h)};}
    void place(Component& c,float x,float y,float w,float h){c.setBounds(box(x,y,w,h).toNearestInt());}
    void title(Graphics& g,String text,Rectangle<float> box,float size,Colour ink){
        g.setColour(ink);g.setFont(Font(FontOptions(std::max(9.f,px(size)),Font::bold)));
        g.drawFittedText(text,box.toNearestInt(),Justification::centred,1);
    }
    void paintPitch(Graphics& g){
        const auto screen=box(177,96,440,115);
        g.setColour(Colour(0xf30a1016));g.fillRoundedRectangle(screen,px(8));
        g.setColour(look.light.withAlpha(.48f));g.drawRoundedRectangle(screen,px(8),px(1));
        for(int i=0;i<=20;++i){
            const float x=192.f+20.4f*i;
            g.setColour(look.light.withAlpha(i==10?.88f:i%5==0?.58f:.24f));
            g.fillRect(box(x,i%5==0?146.f:155.f,1,25));
            if(i%5==0)title(g,String(-100+i*10),box(x-24,118,48,21),12,Colours::white);
        }
        const float cents=p.cents.load();
        const float position=396.f+jlimit(-100.f,100.f,cents)*2.04f;
        if(note>=0){
            g.setColour(look.light);g.fillRoundedRectangle(box(position-2,147,4,36),px(2));
        }
        const auto name=[](int n){return String(notes[tune::pitchClass(n)])+String(n/12-1);};
        const auto detected=note+int(std::round(cents/100.f));
        title(g,note<0?String::fromUTF8("—"):name(note),box(304,214,178,65),55,look.light);
        title(g,note<0?"EN ATTENTE":name(detected)+"  /  "+String(cents,1)+" ct",box(179,233,121,33),12,Colours::white);
        const auto pitchSettings=p.read();
        for(int i=0;i<12;++i){
            const float keyWidth=430.f/12.f;
            const auto key=box(183+i*keyWidth,283,keyWidth-1.f,54);
            const bool black=i==1||i==3||i==6||i==8||i==10;
            const auto color=black?Colour(0xff30323c):Colour(0xffd9dedb);
            const bool allowed=(tune::mask(pitchSettings)&(1u<<tune::pitchClass(i-pitchSettings.root)))!=0;
            g.setColour(note>=0&&tune::pitchClass(note)==i?look.light:color.withAlpha(allowed?1.f:.55f));
            g.fillRoundedRectangle(key,px(3));
            title(g,notes[i],key,13,black?Colours::white:Colour(0xff1a1e26));
        }
    }
    void paintOrb(Graphics& g){
        const auto area=box(797,96,180,244);
        g.setColour(Colour(0xf0091118));g.fillRoundedRectangle(area,px(11));
        auto orb=box(815,127,142,142);
        {
            Graphics::ScopedSaveState save(g);
            g.addTransform(AffineTransform::rotation(float(phase),orb.getCentreX(),orb.getCentreY()));
            g.setOpacity(.72f+.25f*flash);
            g.drawImage(sphere,orb,RectanglePlacement::centred);
        }
        g.setGradientFill(ColourGradient(look.light.withAlpha(.18f*flash),orb.getCentre(),Colour(0x00101018),
                                        orb.getTopLeft(),true));
        g.fillEllipse(orb);
        constexpr std::array<int,12> lane{0,0,1,1,2,3,3,4,4,5,5,6};
        const int activeLane=note>=0?lane[tune::pitchClass(note)]:-1;
        const bool accidental=note>=0&&(tune::pitchClass(note)==1||tune::pitchClass(note)==3||tune::pitchClass(note)==6||tune::pitchClass(note)==8||tune::pitchClass(note)==10);
        for(int i=0;i<7;++i){
            const float sway=std::sin(float(phase)*2.f+float(i)*.67f)*2.2f;
            const auto strand=box(802+i*22+sway,239,24,90);
            g.setOpacity(.9f);g.drawImage(lock,strand,RectanglePlacement::stretchToFit);
            if(i==activeLane){
                const float y=239+(accidental?61.f:5.f)+(1.f-flash)*(accidental?21.f:76.f);
                const auto point=box(813+i*22+sway,y,0,0).getPosition();
                g.setGradientFill(ColourGradient(look.light.withAlpha(flash),point,look.light.withAlpha(0.f),point.translated(px(18),0),true));
                g.fillEllipse(Rectangle<float>(px(36),px(36)).withCentre(point));
            }
        }
        const auto level=p.level.load();
        g.setColour(look.light);g.fillRoundedRectangle(box(805,330,162*jlimit(0.f,1.f,level),3),px(2));
    }
    void syncSkin(){
        index=p.skin.load();
        skin.setSelectedItemIndex(index,dontSendNotification);
        look.cap=caps[index];look.needle=needles[index];look.button=buttons[index];
        look.light=index==0?Colour(0xffc694ff):Colour(0xff59f3bc);
        repaint();
    }
    void timerCallback()override{
        if(index!=p.skin.load())syncSkin();
        presets.setSelectedItemIndex(p.preset.load(),dontSendNotification);
        if(!isShowing())return;
        const auto next=p.note.load();
        if(next>=0&&next!=note)flash=1.f;
        else flash*=.945f;
        note=next;
        phase=std::fmod(phase+.014,6.283185307);
        for(int i=0;i<8;++i)fx[i].setToggleState(p.state.getRawParameterValue("fx"+String(i))->load()>.5f,dontSendNotification);
        repaint();
    }
    const std::array<const char*,3> mainIds{"retune","human","master"};
    Processor& p;
    PanelLook look;
    std::array<Image,2> backgrounds,caps,needles,buttons;
    Image sphere=bitmap("sphere.png"),lock=bitmap("lock.png");
    ComboBox root,scale,skin,presets,mode;
    TextButton close{"FERMER"},settings{String::fromUTF8("PARAMÈTRES")};
    ToggleButton drawerPower{String::fromUTF8("ACTIVER L’EFFET")};
    std::array<TextButton,8> fx;
    std::array<Slider,3> dials,fxDials;
    std::array<std::unique_ptr<State::SliderAttachment>,3> bindings,fxBindings;
    std::unique_ptr<State::ComboBoxAttachment> rootBinding,scaleBinding,modeBinding;
    std::unique_ptr<State::ButtonAttachment> drawerBinding;
    int index=0,active=-1,note=-1;
    double phase=0;
    float flash=0;
    bool showSettings=false;
};

AudioProcessorEditor* Processor::createEditor(){return new Editor(*this);}
}
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter(){return new Processor;}
