#include <juce_audio_utils/juce_audio_utils.h>
#include "BinaryData.h"
#include "Engine.h"
#include "../common/brand/RoomLabsBadge.h"

namespace {
using namespace juce;
using State=AudioProcessorValueTreeState;
constexpr std::array notes{"C","C#","D","D#","E","F","F#","G","G#","A","A#","B"};
constexpr std::array skins{"Palladium","Ember","Iris"};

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
    return result;
}

class Processor final:public AudioProcessor {
public:
    Processor():AudioProcessor(BusesProperties().withInput("Input",AudioChannelSet::stereo(),true)
                                             .withOutput("Output",AudioChannelSet::stereo(),true)),
        state(*this,nullptr,"Tune7",layout()) {
        for(int i=0;i<12;++i)degrees[i]=state.getRawParameterValue("degree"+String(i));
    }
    const String getName()const override{return JucePlugin_Name;}
    bool acceptsMidi()const override{return false;}
    bool producesMidi()const override{return false;}
    bool isMidiEffect()const override{return false;}
    bool hasEditor()const override{return true;}
    double getTailLengthSeconds()const override{return .05;}
    int getNumPrograms()override{return 1;}
    int getCurrentProgram()override{return 0;}
    void setCurrentProgram(int)override{}
    const String getProgramName(int)override{return "Current";}
    void changeProgramName(int,const String&)override{}
    bool isBusesLayoutSupported(const BusesLayout& bus)const override{
        const auto out=bus.getMainOutputChannelSet();
        return out==bus.getMainInputChannelSet()&&(out==AudioChannelSet::mono()||out==AudioChannelSet::stereo());
    }
    AudioProcessorParameter* getBypassParameter()const override{return state.getParameter("bypass");}
    void prepareToPlay(double rate,int)override{engine.prepare(rate);setLatencySamples(engine.latency());}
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
    void getStateInformation(MemoryBlock& out)override{
        auto snapshot=state.copyState();
        snapshot.setProperty("skin",skin.load(),nullptr);
        snapshot.setProperty("width",width.load(),nullptr);
        if(auto xml=snapshot.createXml())copyXmlToBinary(*xml,out);
    }
    void setStateInformation(const void* data,int bytes)override{
        if(auto xml=getXmlFromBinary(data,bytes);xml&&xml->hasTagName(state.state.getType())){
            auto snapshot=ValueTree::fromXml(*xml);
            skin.store(jlimit(0,2,int(snapshot.getProperty("skin",0))));
            width.store(jlimit(0,1500,int(snapshot.getProperty("width",0))));
            state.replaceState(snapshot);
        }
    }
    AudioProcessorEditor* createEditor()override;
    State state;
    std::atomic<int> note{-1},skin{},width{};
    std::atomic<float> cents{},level{};
private:
    void process(AudioBuffer<float>& audio,bool hostBypassed){
        ScopedNoDenormals noDenormals;
        if(audio.getNumChannels()==0||engine.latency()==0)return;
        auto s=read();
        s.bypass=s.bypass||hostBypassed;
        auto* left=audio.getWritePointer(0);
        auto* right=audio.getNumChannels()>1?audio.getWritePointer(1):nullptr;
        float peak=0.f;
        for(int i=0;i<audio.getNumSamples();++i){
            const auto v=engine.tick(left[i],right?right[i]:left[i],s);
            left[i]=v[0];
            if(right)right[i]=v[1];
            peak=std::max({peak,std::abs(v[0]),std::abs(v[1])});
        }
        note.store(engine.targetNote(),std::memory_order_relaxed);
        cents.store(engine.deviation(),std::memory_order_relaxed);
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
    tune::Engine engine;
};

struct Palette{Colour top,bottom,ink,muted,light;};
const std::array<Palette,3> palettes{{
    {Colour(0xffe6e9eb),Colour(0xff86939d),Colour(0xff152936),Colour(0xff314958),Colour(0xff83e5ff)},
    {Colour(0xff41494f),Colour(0xff171d22),Colour(0xffe1f4f9),Colour(0xffa4c1cc),Colour(0xff5fe1f8)},
    {Colour(0xff393e59),Colour(0xff141728),Colour(0xffe6ecff),Colour(0xffc0bfe9),Colour(0xffbdadff)}
}};
Image bitmap(const String& requested){
    for(int i=0;i<BinaryData::namedResourceListSize;++i)
        if(requested==BinaryData::originalFilenames[i]){
            int size=0;
            const auto bytes=BinaryData::getNamedResource(BinaryData::namedResourceList[i],size);
            return ImageCache::getFromMemory(bytes,size);
        }
    return {};
}

class DialLook final:public LookAndFeel_V4 {
public:
    Image cap;
    Font getComboBoxFont(ComboBox& box)override{
        return Font(FontOptions(jlimit(10.f,15.f,box.getHeight()*.49f),Font::plain));
    }
    void drawButtonText(Graphics& g,TextButton& b,bool,bool)override{
        g.setColour(b.findColour(b.getToggleState()?TextButton::textColourOnId:TextButton::textColourOffId));
        g.setFont(Font(FontOptions(std::max(9.f,b.getHeight()*.48f),Font::bold)));
        g.drawFittedText(b.getButtonText(),b.getLocalBounds().reduced(2,0),Justification::centred,1);
    }
    Colour light;
    void drawRotarySlider(Graphics& g,int x,int y,int w,int h,float value,float lo,float hi,Slider&)override{
        const float radius=std::min(w,h)*.40f;
        const Point<float> c(x+w*.5f,y+h*.5f);
        const auto polar=[&](float a,float r){return c+Point<float>(std::sin(a),-std::cos(a))*r;};
        for(int i=0;i<=16;++i){
            const float p=float(i)/16.f;
            const float a=jmap(p,lo,hi);
            g.setColour(light.withAlpha(p<=value?.94f:.30f));
            g.drawLine(Line<float>{polar(a,radius*1.07f),polar(a,radius*(i%4==0?1.23f:1.15f))},i%4==0?1.6f:1.f);
        }
        g.setOpacity(1.f);
        g.drawImage(cap,Rectangle<float>(radius*2,radius*2).withCentre(c),RectanglePlacement::centred);
        g.setColour(light);
        const float a=jmap(value,lo,hi);
        g.drawLine(Line<float>{polar(a,radius*.46f),polar(a,radius*.79f)},std::max(1.7f,radius*.063f));
    }
};

class Editor final:public AudioProcessorEditor,private Timer {
public:
    explicit Editor(Processor& processor):AudioProcessorEditor(processor),p(processor){
        for(int i=0;i<3;++i){
            cap[i]=bitmap("cap"+String(i)+".png");bezel[i]=bitmap("bezel"+String(i)+".png");
            skin.addItem(skins[i],i+1);
        }
        metal=bitmap("classic_metal.png");
        setOpaque(true);
        for(int i=0;i<12;++i){
            root.addItem(notes[i],i+1);
            piano[i].setButtonText(notes[i]);piano[i].onClick=[this,i]{p.toggleDegree(i);};
            piano[i].setLookAndFeel(&look);addAndMakeVisible(piano[i]);
        }
        scale.addItemList({"Chromatic","Major","Minor","Custom"},1);
        for(auto* c:std::array<Component*,4>{&root,&scale,&skin,&bypass})addAndMakeVisible(c);
        for(auto* c:{&root,&scale,&skin})c->setLookAndFeel(&look);
        rootBinding=std::make_unique<State::ComboBoxAttachment>(p.state,"root",root);
        scaleBinding=std::make_unique<State::ComboBoxAttachment>(p.state,"scale",scale);
        bypassBinding=std::make_unique<State::ButtonAttachment>(p.state,"bypass",bypass);
        skin.onChange=[this]{p.skin.store(skin.getSelectedItemIndex());syncSkin();};
        for(int i=0;i<4;++i){
            auto& d=dials[i];
            d.setSliderStyle(Slider::RotaryHorizontalVerticalDrag);
            d.setRotaryParameters(3.9f,8.65f,true);
            d.setTextBoxStyle(Slider::TextBoxBelow,false,62,18);
            d.setColour(Slider::textBoxTextColourId,Colour(0xfff0f7ff));
            d.setColour(Slider::textBoxBackgroundColourId,Colour(0xff141922));
            d.setLookAndFeel(&look);d.setTitle(labels[i]);
            addAndMakeVisible(d);
            bindings[i]=std::make_unique<State::SliderAttachment>(p.state,ids[i],d);
            if(i==0){d.textFromValueFunction=[](double value){return String(value,0)+" ms";};}
            else {
                d.textFromValueFunction=[](double value){return String(value*100.,0)+" %";};
                d.valueFromTextFunction=[](const String& value){return value.getDoubleValue()/100.;};
            }
            d.updateText();
        }
        setResizable(true,true);
        setResizeLimits(390,370,1500,1425);
        getConstrainer()->setFixedAspectRatio(600.0/570.0);
        const auto* display=Desktop::getInstance().getDisplays().getPrimaryDisplay();
        const auto area=display?display->userArea:Rectangle<int>(1500,900);
        const int room=int(std::min(area.getWidth()*.30,area.getHeight()*.30*600./570.));
        const int w=jlimit(390,std::min(1500,area.getWidth()),p.width.load()>0?p.width.load():room);
        setSize(w,int(std::round(w*570./600.)));
        syncSkin();
        timerCallback();
    }
    void visibilityChanged() override { if(isShowing())startTimerHz(24);else stopTimer(); }
    void parentHierarchyChanged() override { visibilityChanged(); }
    ~Editor()override{
        stopTimer();
        for(auto& dial:dials)dial.setLookAndFeel(nullptr);
        for(auto& key:piano)key.setLookAndFeel(nullptr);
        for(auto* c:{&root,&scale,&skin})c->setLookAndFeel(nullptr);
    }
    void resized()override{
        p.width.store(getWidth());
        place(root,49,79,99,29);place(scale,157,79,136,29);
        place(skin,309,79,140,29);place(bypass,453,79,101,29);
        for(int i=0;i<4;++i)place(dials[i],53+i*125,i==0||i==3?392:405,115,80);
        for(int i=0;i<12;++i){
            const bool black=i==1||i==3||i==6||i==8||i==10;
            place(piano[i],49+i*42,496,40,black?28:40);
        }
    }
    void paint(Graphics& g)override{
        const auto& c=palettes[skinIndex];
        g.fillAll(c.bottom.darker());
        const auto panel=box(10,9,580,551);
        g.setGradientFill(ColourGradient(c.top,panel.getTopLeft(),c.bottom,panel.getBottomRight(),false));
        g.fillRoundedRectangle(panel,px(23));
        if(skinIndex==0&&metal.isValid()){
            const Graphics::ScopedSaveState save(g);
            Path outline;outline.addRoundedRectangle(panel.reduced(px(3)),px(19));
            g.reduceClipRegion(outline);
            g.setImageResamplingQuality(Graphics::highResamplingQuality);
            g.setOpacity(.64f);
            g.drawImage(metal,panel,RectanglePlacement::stretchToFit);
        }
        g.setColour(c.bottom.darker(.8f));
        g.fillRoundedRectangle(box(43,72,514,41),px(6));
        g.fillRoundedRectangle(box(43,491,514,49),px(6));
        const auto drawRail=[&](float y){
            Path rail;
            rail.startNewSubPath(px(23),px(y));rail.lineTo(px(117),px(y));
            rail.quadraticTo(px(137),px(y),px(166),px(y+18));
            rail.startNewSubPath(px(577),px(y));rail.lineTo(px(483),px(y));
            rail.quadraticTo(px(463),px(y),px(434),px(y+18));
            g.setColour(c.bottom.darker(.8f));g.strokePath(rail,PathStrokeType(px(7)));
            g.setColour(c.light.withAlpha(.72f));g.strokePath(rail,PathStrokeType(px(2)));
        };
        drawRail(145.f);drawRail(323.f);
        g.setColour(c.muted.withAlpha(.77f));g.drawRoundedRectangle(panel.reduced(px(5)),px(19),px(1));
        for(auto x:{31,569})for(auto y:{31,539}){
            const auto screw=box(x-5,y-5,10,10);
            g.setColour(c.bottom.darker(.7f));g.fillEllipse(screw);
            g.setColour(c.top.brighter(.3f));g.drawLine(screw.getX()+px(2),screw.getCentreY(),screw.getRight()-px(2),screw.getCentreY(),px(1));
        }
        title(g,"TUNE 7",box(47,25,255,42),35,c.ink,Justification::centredLeft);
        title(g,"VOCAL PITCH PROCESSOR",box(270,36,284,24),13,c.ink,Justification::centredRight);
        title(g,"KEY",box(47,59,100,13),10,c.muted);
        title(g,"SCALE",box(159,59,131,13),10,c.muted);
        title(g,"SKIN",box(308,59,130,13),10,c.muted);
        const auto dial=box(166,116,268,268);
        g.setImageResamplingQuality(Graphics::highResamplingQuality);
        g.drawImage(bezel[skinIndex],dial,RectanglePlacement::centred);
        const auto center=dial.getCentre();
        for(int i=0;i<=36;++i){
            const float a=float(i)*.1389f-2.50f;
            const Point<float> direction(std::sin(a),-std::cos(a));
            g.setColour(c.light.withAlpha(i%6==0?.76f:.31f));
            g.drawLine(Line<float>{center+direction*px(i%6==0?77:85),center+direction*px(92)},px(1.6f));
        }
        if(current>=0){
            const float a=jlimit(-100.f,100.f,drift)*.025f;
            const Point<float> direction(std::sin(a),-std::cos(a));
            g.setColour(c.light);
            g.fillEllipse(Rectangle<float>(px(8),px(8)).withCentre(center+direction*px(101)));
        }
        const String note=current<0?String(CharPointer_UTF8("—")):String(notes[tune::pitchClass(current)])+String(current/12-1);
        title(g,note,box(226,201,148,65),55,c.light);
        const String detail=current<0?"LISTENING":(drift>=0?"+":"")+String(drift,1)+" ct";
        title(g,detail,box(228,265,144,24),16,c.light.withAlpha(.81f));
        title(g,"OUTPUT",box(444,181,106,22),12,c.ink);
        for(int i=0;i<15;++i){
            const bool lit=Decibels::gainToDecibels(vol,-60.f)>-53.f+3.6f*i;
            g.setColour(lit?c.light:c.muted.withAlpha(.42f));
            g.fillRoundedRectangle(box(454,298-i*6,85,3.8f),px(1.8f));
        }
        title(g,"TARGET",box(51,201,95,22),11,c.ink);
        title(g,current<0?"STANDBY":"TRACKING",box(51,225,95,26),13,c.ink);
        for(int i=0;i<4;++i)title(g,labels[i],box(53+i*125,i==0||i==3?376:390,115,17),13,c.ink);
        rl::paintBadge(g,box(350,535,203,21),c.ink,BinaryData::rl_eprouvette_mask_png,BinaryData::rl_eprouvette_mask_pngSize);
    }
private:
    Rectangle<float> box(float x,float y,float w,float h)const{return {px(x),px(y),px(w),px(h)};}
    float px(float v)const{return getWidth()*v/600.f;}
    void place(Component& c,float x,float y,float w,float h){c.setBounds(box(x,y,w,h).toNearestInt());}
    void title(Graphics& g,const String& s,Rectangle<float> r,float size,Colour ink,Justification j=Justification::centred){
        g.setColour(ink);g.setFont(Font(FontOptions(std::max(8.f,px(size)),Font::bold)));
        g.drawFittedText(s,r.toNearestInt(),j,1);
    }
    void syncSkin(){
        skinIndex=p.skin.load();
        skin.setSelectedItemIndex(skinIndex,dontSendNotification);
        look.cap=cap[skinIndex];look.light=palettes[skinIndex].light;
        for(auto& d:dials)d.repaint();
        repaint();
    }
    void timerCallback()override{
        if(skinIndex!=p.skin.load())syncSkin();
        current=p.note.load();drift=p.cents.load();vol=std::max(p.level.load(),vol*.89f);
        const auto s=p.read();
        const auto mask=tune::mask(s);
        for(int i=0;i<12;++i){
            const bool enabled=(mask&(1u<<tune::pitchClass(i-s.root)))!=0;
            const bool active=current>=0&&tune::pitchClass(current)==i;
            const bool black=i==1||i==3||i==6||i==8||i==10;
            piano[i].setColour(TextButton::buttonColourId, black?Colour(0xff17212b):enabled?Colour(0xffe0ecf0):Colour(0xff85949d));
            piano[i].setColour(TextButton::textColourOffId,black?Colour(0xffdfeef2):Colour(0xff182730));
            piano[i].setColour(TextButton::buttonOnColourId,palettes[skinIndex].light);
            piano[i].setColour(TextButton::textColourOnId,Colour(0xff111a23));
            piano[i].setToggleState(active,dontSendNotification);
        }
        if(isShowing())repaint();
    }
    const std::array<const char*,4> labels{"RETUNE","HUMANIZE","CORRECTION","MIX"};
    const std::array<const char*,4> ids{"retune","human","amount","mix"};
    Processor& p;
    DialLook look;
    ComboBox root,scale,skin;
    ToggleButton bypass{"BYPASS"};
    std::array<Slider,4> dials;
    std::array<TextButton,12> piano;
    std::array<Image,3> cap,bezel;
    Image metal;
    std::array<std::unique_ptr<State::SliderAttachment>,4> bindings;
    std::unique_ptr<State::ComboBoxAttachment> rootBinding,scaleBinding;
    std::unique_ptr<State::ButtonAttachment> bypassBinding;
    int skinIndex=0,current=-1;
    float drift=0.f,vol=0.f;
};
AudioProcessorEditor* Processor::createEditor(){return new Editor(*this);}
}
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter(){return new Processor;}
