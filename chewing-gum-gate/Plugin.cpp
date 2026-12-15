#include <juce_audio_utils/juce_audio_utils.h>
#include "BinaryData.h"
#include "Engine.h"
#include "../common/brand/RoomLabsBadge.h"

namespace {
using namespace juce;
using State=AudioProcessorValueTreeState;
struct Control {const char* id;const char* name;const char* label;float lo,hi,value,step;const char* unit;};
constexpr std::array controls{
    Control{"threshold","Threshold","SEUIL",-80,-4,-35,.1f," dB"},
    Control{"attack","Attack","ATTAQUE",.05f,80,7,.01f," ms"},
    Control{"hold","Hold","MAINTIEN",0,500,55,1," ms"},
    Control{"release","Release","RELÂCHEMENT",5,1600,115,1," ms"},
    Control{"range","Range","RÉDUCTION MAX.",0,80,45,.1f," dB"},
    Control{"ratio","Ratio","RATIO",1,12,2,.1f,":1"},
    Control{"filter","Detector HPF","FILTRE",0,600,85,1," Hz"},
    Control{"output","Output","SORTIE",-18,18,0,.1f," dB"}
};
constexpr std::array skins{"Futuriste","Classique","ToonToy","Insolite"};

State::ParameterLayout layout(){
    State::ParameterLayout state;
    for(const auto& def:controls)
        state.add(std::make_unique<AudioParameterFloat>(ParameterID{def.id,1},def.name,
            NormalisableRange<float>(def.lo,def.hi,def.step),def.value,AudioParameterFloatAttributes{}.withLabel(def.unit)));
    state.add(std::make_unique<AudioParameterChoice>(ParameterID{"mode",1},"Mode",StringArray{"Gate","Expander"},0));
    state.add(std::make_unique<AudioParameterBool>(ParameterID{"listen",1},"Detector Listen",false));
    state.add(std::make_unique<AudioParameterBool>(ParameterID{"bypass",1},"Bypass",false));
    return state;
}
class Processor final:public AudioProcessor {
public:
    Processor():AudioProcessor(BusesProperties().withInput("Input",AudioChannelSet::stereo(),true)
                                              .withOutput("Output",AudioChannelSet::stereo(),true)),
        state(*this,nullptr,"ChewingGumGate",layout()) {
        for(size_t i=0;i<controls.size();++i)values[i]=state.getRawParameterValue(controls[i].id);
    }
    const String getName()const override{return JucePlugin_Name;}
    bool acceptsMidi()const override{return false;}
    bool producesMidi()const override{return false;}
    bool isMidiEffect()const override{return false;}
    bool hasEditor()const override{return true;}
    double getTailLengthSeconds()const override{return .002;}
    int getNumPrograms()override{return 1;}
    int getCurrentProgram()override{return 0;}
    void setCurrentProgram(int)override{}
    const String getProgramName(int)override{return "Current";}
    void changeProgramName(int,const String&)override{}
    bool isBusesLayoutSupported(const BusesLayout& bus)const override{
        const auto channel=bus.getMainOutputChannelSet();
        return channel==bus.getMainInputChannelSet()&&(channel==AudioChannelSet::mono()||channel==AudioChannelSet::stereo());
    }
    AudioProcessorParameter* getBypassParameter()const override{return state.getParameter("bypass");}
    void prepareToPlay(double rate,int)override{engine.prepare(rate);setLatencySamples(engine.latency());sampleRate=float(rate);}
    void reset()override{engine.reset();}
    void releaseResources()override{}
    void processBlock(AudioBuffer<float>& audio,MidiBuffer&)override{process(audio,false);}
    void processBlockBypassed(AudioBuffer<float>& audio,MidiBuffer&)override{process(audio,true);}
    void getStateInformation(MemoryBlock& out)override{
        auto snapshot=state.copyState();
        snapshot.setProperty("skin",skin.load(),nullptr);
        snapshot.setProperty("width",width.load(),nullptr);
        if(auto xml=snapshot.createXml())copyXmlToBinary(*xml,out);
    }
    void setStateInformation(const void* bytes,int size)override{
        if(auto xml=getXmlFromBinary(bytes,size);xml&&xml->hasTagName(state.state.getType())){
            auto snapshot=ValueTree::fromXml(*xml);
            skin.store(jlimit(0,3,int(snapshot.getProperty("skin",0))));
            width.store(jlimit(0,1500,int(snapshot.getProperty("width",0))));
            state.replaceState(snapshot);
        }
    }
    AudioProcessorEditor* createEditor()override;
    State state;
    std::atomic<int> width{},skin{};
    std::atomic<float> opening{},in{},out{},gr{};
private:
    void process(AudioBuffer<float>& audio,bool bypassed){
        ScopedNoDenormals noDenormals;
        if(audio.getNumChannels()==0||engine.latency()==0)return;
        auto get=[this](size_t i){return values[i]->load(std::memory_order_relaxed);};
        engine.configure({get(0),get(1),get(2),get(3),get(4),get(5),get(6),get(7),
            mode->load()>.5f,bypassed||bypass->load()>.5f,listen->load()>.5f});
        auto* left=audio.getWritePointer(0);
        auto* right=audio.getNumChannels()>1?audio.getWritePointer(1):nullptr;
        float inputPeak=0,outputPeak=0;
        for(int i=0;i<audio.getNumSamples();++i){
            const auto v=engine.tick(left[i],right?right[i]:left[i]);
            left[i]=v[0];if(right)right[i]=v[1];
            inputPeak=std::max(inputPeak,engine.inputPeak);
            outputPeak=std::max(outputPeak,engine.outputPeak);
        }
        const float decay=std::exp(-float(audio.getNumSamples())/(sampleRate*.17f));
        in.store(std::max(inputPeak,in.load()*decay));out.store(std::max(outputPeak,out.load()*decay));
        opening.store(engine.opening());gr.store(engine.reduction());
    }
    std::array<std::atomic<float>*,controls.size()> values{};
    std::atomic<float>* mode=state.getRawParameterValue("mode");
    std::atomic<float>* bypass=state.getRawParameterValue("bypass");
    std::atomic<float>* listen=state.getRawParameterValue("listen");
    chewing::Engine engine;
    float sampleRate=48000;
};

Image asset(int number){
    const auto name="part"+String(number)+".png";
    for(int i=0;i<BinaryData::namedResourceListSize;++i)
        if(name==BinaryData::originalFilenames[i]){
            int size=0;const auto bytes=BinaryData::getNamedResource(BinaryData::namedResourceList[i],size);
            return ImageCache::getFromMemory(bytes,size);
        }
    return {};
}
struct Palette{Colour top,bottom,ink,light;};
const std::array<Palette,4> colours{{
    {Colour(0xff34404a),Colour(0xff101720),Colour(0xffe6f4f4),Colour(0xffc7fa56)},
    {Colour(0xffc3b9a2),Colour(0xff786b55),Colour(0xff242016),Colour(0xffffb953)},
    {Colour(0xff44515c),Colour(0xff252c32),Colour(0xfff3ece7),Colour(0xffff8db8)},
    {Colour(0xff514639),Colour(0xff211d1a),Colour(0xfff1debe),Colour(0xffe8a455)}
}};
class RotaryLook final:public LookAndFeel_V4{
public:
    Colour accent{0xffcdfb68};
    void drawRotarySlider(Graphics& g,int x,int y,int w,int h,float value,float lo,float hi,Slider&)override{
        const auto c=Point<float>(x+w*.5f,y+h*.5f);
        const float r=std::min(w,h)*.40f;
        const auto p=[&](float a,float radius){return c+Point<float>(std::sin(a),-std::cos(a))*radius;};
        for(int i=0;i<=16;++i){
            const float normalized=float(i)/16.f;
            const float a=jmap(normalized,lo,hi);
            g.setColour(accent.withAlpha(normalized<=value?.94f:.22f));
            g.drawLine(Line<float>{p(a,r*1.03f),p(a,r*1.25f)},1.35f);
        }
        const auto shell=Rectangle<float>(r*2,r*2).withCentre(c);
        g.setColour(Colour(0xff0a0d10));g.fillEllipse(shell);
        g.setGradientFill(ColourGradient(Colour(0xffa3aeb6),shell.getTopLeft(),Colour(0xff171c23),shell.getBottomRight(),false));
        g.fillEllipse(shell.reduced(r*.11f));
        g.setGradientFill(ColourGradient(Colour(0xff111a23),shell.getTopLeft(),Colour(0xff52616d),shell.getBottomRight(),false));
        g.fillEllipse(shell.reduced(r*.21f));
        const float a=jmap(value,lo,hi);
        g.setColour(accent);g.drawLine(Line<float>{p(a,r*.43f),p(a,r*.71f)},2.f);
    }
};

class Editor final:public AudioProcessorEditor,private Timer {
public:
    explicit Editor(Processor& proc):AudioProcessorEditor(proc),p(proc){
        for(int i=0;i<8;++i)parts[i]=asset(i);
        for(int i=0;i<4;++i)skin.addItem(skins[i],i+1);
        skin.onChange=[this]{p.skin.store(skin.getSelectedItemIndex());syncSkin();};
        mode.addItemList({"Gate","Expander"},1);
        for(auto* c:std::array<Component*,4>{&skin,&mode,&listen,&bypass})addAndMakeVisible(c);
        modeBinding=std::make_unique<State::ComboBoxAttachment>(p.state,"mode",mode);
        listenBinding=std::make_unique<State::ButtonAttachment>(p.state,"listen",listen);
        bypassBinding=std::make_unique<State::ButtonAttachment>(p.state,"bypass",bypass);
        for(size_t i=0;i<controls.size();++i){
            auto& d=dials[i];const auto def=controls[i];
            d.setSliderStyle(Slider::RotaryHorizontalVerticalDrag);
            d.setTextBoxStyle(Slider::TextBoxBelow,false,71,18);
            d.setRotaryParameters(3.9f,8.65f,true);
            d.setLookAndFeel(&look);d.setTitle(def.name);
            d.setColour(Slider::textBoxTextColourId,Colour(0xfff4f2e7));
            d.setColour(Slider::textBoxBackgroundColourId,Colour(0xff181c21));
            d.setColour(Slider::textBoxOutlineColourId,Colours::transparentBlack);
            addAndMakeVisible(d);
            sliders[i]=std::make_unique<State::SliderAttachment>(p.state,def.id,d);
            d.textFromValueFunction=[def](double value){return String(value,def.step>=1?0:1)+def.unit;};
            d.updateText();
        }
        syncSkin();
        setResizable(true,true);setResizeLimits(610,280,1500,695);getConstrainer()->setFixedAspectRatio(2.16);
        const auto* screen=Desktop::getInstance().getDisplays().getPrimaryDisplay();
        const int room=screen?std::min(1040,int(screen->userArea.getWidth()*.66f)):960;
        const int size=std::clamp(p.width.load()>0?p.width.load():room,610,1500);
        setSize(size,int(float(size)/2.16f));
        startTimerHz(30);
    }
    ~Editor()override{for(auto& d:dials)d.setLookAndFeel(nullptr);}
    void resized()override{
        p.width.store(getWidth());
        place(skin,753,26,135,31);
        place(mode,528,332,105,29);place(listen,645,332,128,29);place(bypass,785,332,105,29);
        for(int i=0;i<8;++i)place(dials[i],524+(i%4)*92,110+(i/4)*112,88,83);
    }
    void paint(Graphics& g)override{
        const auto& c=colours[size_t(index)];
        g.setImageResamplingQuality(Graphics::highResamplingQuality);
        const auto face=getLocalBounds().toFloat();
        g.fillAll(c.bottom.darker());
        const auto panel=face.reduced(px(6));
        g.setGradientFill(ColourGradient(c.top,panel.getTopLeft(),c.bottom,panel.getBottomRight(),false));
        g.fillRoundedRectangle(panel,px(14));
        g.setColour(c.ink.withAlpha(.25f));g.drawRoundedRectangle(panel.reduced(px(4)),px(11),px(1.7f));
        for(auto x:{20,880})for(auto y:{22,392}){
            const auto screw=box(float(x)-4,float(y)-4,8,8);
            g.setColour(c.bottom.darker(.8f));g.fillEllipse(screw);
            g.setColour(c.ink.withAlpha(.55f));g.drawLine(screw.getX(),screw.getCentreY(),screw.getRight(),screw.getCentreY(),px(1.2f));
        }
        title(g,"CHEWING-GUM GATE",box(520,25,228,35),20,c.ink);
        title(g,"GATE & EXPANDER",box(537,60,205,20),13,c.ink);
        auto chamber=box(101,38,331,323);
        g.setGradientFill(ColourGradient(c.bottom.brighter(.22f),chamber.getTopLeft(),Colour(0xff090c11),chamber.getBottomRight(),false));
        g.fillRoundedRectangle(chamber,px(12));
        drawDoor(g,chamber,c);
        meter(g,box(57,65,21,253),p.in.load(),c.light);
        meter(g,box(455,65,21,253),p.out.load(),c.light);
        title(g,"IN",box(50,319,35,23),12,c.ink);title(g,"OUT",box(445,319,41,23),12,c.ink);
        const auto status=String::fromUTF8(visibleOpen>.80f?"OUVERT":visibleOpen<.14f?"FERMÉ":"TRANSITION");
        title(g,status+String::fromUTF8("   ·   ")+String(p.gr.load(),1)+" dB",box(123,367,288,25),14,c.ink);
        for(int i=0;i<8;++i)title(g,String::fromUTF8(controls[i].label),box(524+(i%4)*92,90+(i/4)*112,88,15),11,c.ink);
        rl::paintBadge(g,box(701,383,182,21),c.ink,BinaryData::rl_eprouvette_mask_png,BinaryData::rl_eprouvette_mask_pngSize);
    }
private:
    float px(float n)const{return n*float(getWidth())/900.f;}
    Rectangle<float> box(float x,float y,float w,float h)const{return {px(x),px(y),px(w),px(h)};}
    void place(Component& c,float x,float y,float w,float h){c.setBounds(box(x,y,w,h).toNearestInt());}
    void title(Graphics& g,String text,Rectangle<float> area,float size,Colour ink){
        g.setColour(ink);g.setFont(Font(FontOptions(std::max(8.f,px(size)),Font::bold)));
        g.drawFittedText(text,area.toNearestInt(),Justification::centred,1);
    }
    void meter(Graphics& g,Rectangle<float> b,float peak,Colour ink){
        g.setColour(Colour(0xff13191e));g.fillRoundedRectangle(b,px(5));
        const float normalized=jlimit(0.f,1.f,(chewing::db(peak)+57.f)/57.f);
        for(int i=0;i<29;++i){
            const float fraction=float(i)/29.f;
            const auto c=fraction>.86f?Colour(0xffff9556):ink;
            g.setColour(c.withAlpha(fraction<normalized?.94f:.105f));
            g.fillRoundedRectangle({b.getX()+px(4),b.getBottom()-(fraction+.032f)*b.getHeight(),b.getWidth()-px(8),b.getHeight()*.024f},px(1));
        }
    }
    void drawDoor(Graphics& g,Rectangle<float> chamber,const Palette& c){
        Graphics::ScopedSaveState save(g);
        g.reduceClipRegion(chamber.toNearestInt());
        const auto center=chamber.getCentre();
        const auto aperture=chamber.reduced(px(20));
        g.setGradientFill(ColourGradient(c.light.withAlpha(.15f+.44f*visibleOpen),center,Colour(0x0005080c),
                                         center.translated(aperture.getWidth()*.55f,0),true));
        g.fillRoundedRectangle(aperture,px(12));
        if(index==0){
            g.drawImage(parts[0],chamber,RectanglePlacement::stretchToFit);
            auto plate=aperture.reduced(px(13));
            const float width=plate.getWidth()*.52f;
            const float shift=visibleOpen*plate.getWidth()*.31f;
            g.drawImage(parts[4],{plate.getX()-shift,plate.getY(),width,plate.getHeight()},RectanglePlacement::stretchToFit);
            g.drawImage(parts[5],{plate.getRight()-width+shift,plate.getY(),width,plate.getHeight()},RectanglePlacement::stretchToFit);
        }else if(index==1){
            auto door=aperture;
            const float width=door.getWidth()*(1.f-.78f*visibleOpen);
            door.setLeft(door.getRight()-width);
            g.drawImage(parts[1],door,RectanglePlacement::stretchToFit);
        }else{
            const float width=aperture.getWidth()*(.56f+.43f*visibleOpen);
            const float height=aperture.getHeight()*(.62f-.25f*visibleOpen);
            g.drawImage(parts[index==2?6:7],Rectangle<float>(width,height).withCentre(center),RectanglePlacement::stretchToFit);
            g.drawImage(parts[index],chamber,RectanglePlacement::stretchToFit);
        }
        g.setColour(c.light.withAlpha(.18f+.36f*visibleOpen));
        g.drawRoundedRectangle(aperture,px(8),px(1.3f));
    }
    void syncSkin(){
        index=p.skin.load();skin.setSelectedItemIndex(index,dontSendNotification);
        look.accent=colours[size_t(index)].light;
        for(auto& d:dials)d.repaint();
        repaint();
    }
    void timerCallback()override{
        if(index!=p.skin.load())syncSkin();
        if(!isShowing())return;
        visibleOpen+=.28f*(p.opening.load()-visibleOpen);
        repaint();
    }
    Processor& p;
    RotaryLook look;
    std::array<Slider,8> dials;
    std::array<Image,8> parts;
    ComboBox skin,mode;
    ToggleButton listen{String::fromUTF8("ÉCOUTE")},bypass{"BYPASS"};
    std::array<std::unique_ptr<State::SliderAttachment>,8> sliders;
    std::unique_ptr<State::ComboBoxAttachment> modeBinding;
    std::unique_ptr<State::ButtonAttachment> listenBinding,bypassBinding;
    int index=0;
    float visibleOpen=0;
};
AudioProcessorEditor* Processor::createEditor(){return new Editor(*this);}
}
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter(){return new Processor;}
