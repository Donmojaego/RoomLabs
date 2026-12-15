#include <juce_audio_utils/juce_audio_utils.h>
#include "BinaryData.h"
#include "Engine.h"
#include "MojoOrbit.h"
#include <tuple>
#include "../common/brand/RoomLabsBadge.h"

namespace {
using namespace juce;
using State=AudioProcessorValueTreeState;
constexpr std::array params{
    toon::Parameter{"input","Input",-24,24,0,.1f," dB"},toon::Parameter{"output","Output",-24,24,0,.1f," dB"},
    toon::Parameter{"mojo","Mojo Drive",0,100,0,.1f," %"},toon::Parameter{"low","Low",-12,12,0,.1f," dB"},
    toon::Parameter{"mid","Mid",-12,12,0,.1f," dB"},toon::Parameter{"high","High",-12,12,0,.1f," dB"},
    toon::Parameter{"loud","Loudness",0,100,0,.1f," %"},toon::Parameter{"warm","Warmth",0,100,0,.1f," %"},
    toon::Parameter{"density","Density",0,100,0,.1f," %"},toon::Parameter{"width","Width",0,200,100,.1f," %"},
    toon::Parameter{"field","Field",0,100,50,.1f," %"},toon::Parameter{"ceil","Ceiling",-24,0,-1,.1f," dB"},
    toon::Parameter{"release","Release",10,500,65,1," ms",true}};
constexpr size_t waveSize=128;
State::ParameterLayout layout(){
    State::ParameterLayout result;
    for(const auto& p:params){
        auto range=NormalisableRange<float>(p.minimum,p.maximum,p.interval,p.logarithmic?.60f:1.f);
        result.add(std::make_unique<AudioParameterFloat>(ParameterID{p.id,1},p.name,range,p.initial,
                   AudioParameterFloatAttributes{}.withLabel(p.unit)));
    }
    result.add(std::make_unique<AudioParameterBool>(ParameterID{"power",1},"Power",true));
    result.add(std::make_unique<AudioParameterBool>(ParameterID{"bypass",1},"Bypass",false));
    result.add(std::make_unique<AudioParameterBool>(ParameterID{"clip",1},"Clip",false));
    result.add(std::make_unique<AudioParameterChoice>(ParameterID{"os",1},"Oversampling",StringArray{"2x","4x"},0));
    result.add(std::make_unique<AudioParameterChoice>(ParameterID{"character",1},"Limiter Character",StringArray{"Punchy","Transparent"},1));
    return result;
}

class Processor final:public AudioProcessor {
public:
    Processor():AudioProcessor(BusesProperties().withInput("Input",AudioChannelSet::stereo(),true)
                                             .withOutput("Output",AudioChannelSet::stereo(),true)),
        state(*this,nullptr,"TheDon",layout()){
        for(size_t i=0;i<params.size();++i)values[i]=state.getRawParameterValue(params[i].id);
    }
    const String getName()const override{return JucePlugin_Name;}
    bool acceptsMidi()const override{return false;}
    bool producesMidi()const override{return false;}
    bool isMidiEffect()const override{return false;}
    bool hasEditor()const override{return true;}
    double getTailLengthSeconds()const override{return .006;}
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
    void prepareToPlay(double rate,int)override{
        engine.prepare(rate);sampleRate.store(float(rate));setLatencySamples(engine.latency());
        auto waveInterval=std::max(1,int(rate/320.0));
        framesPerPoint=waveInterval;accumulated=0;written=0;waveMin=0;waveMax=0;
        for(auto& bin:wave){bin[0].store(0);bin[1].store(0);}
        waveIndex.store(0);
    }
    void reset()override{engine.reset();}
    void releaseResources()override{}
    void processBlock(AudioBuffer<float>& audio,MidiBuffer&)override{process(audio,false);}
    void processBlockBypassed(AudioBuffer<float>& audio,MidiBuffer&)override{process(audio,true);}
    float read(int i)const{return values[size_t(i)]->load(std::memory_order_relaxed);}
    void getStateInformation(MemoryBlock& out)override{
        auto snapshot=state.copyState();
        snapshot.setProperty("widthUi",widthUi.load(),nullptr);
        if(auto xml=snapshot.createXml())copyXmlToBinary(*xml,out);
    }
    void setStateInformation(const void* data,int bytes)override{
        if(auto xml=getXmlFromBinary(data,bytes);xml&&xml->hasTagName(state.state.getType())){
            auto snapshot=ValueTree::fromXml(*xml);
            widthUi.store(jlimit(0,1400,int(snapshot.getProperty("widthUi",0))));
            state.replaceState(snapshot);
        }
    }
    AudioProcessorEditor* createEditor()override;
    State state;
    std::array<std::array<std::atomic<float>,2>,waveSize> wave{};
    std::atomic<int> waveIndex{},widthUi{};
    std::array<std::atomic<float>,2> inputMeter{},outputMeter{};
    std::atomic<float> rmsMid{},rmsSide{},reduction{},lufs{-100},peak{},sampleRate{};
    std::atomic<bool> clearMeters{};
private:
    static float finite(float x){return std::isfinite(x)?std::clamp(x,-32.f,32.f):0.f;}
    void process(AudioBuffer<float>& audio,bool hostBypassed){
        ScopedNoDenormals noDenormals;
        if(audio.getNumChannels()==0||sampleRate.load()<=0)return;
        if(clearMeters.exchange(false))engine.resetMeters();
        engine.configure({read(0),read(1),read(2)*.01f,read(3),read(4),read(5),read(6)*.01f,
                         read(7)*.01f,read(8)*.01f,read(9)*.01f,read(10)*.01f,read(11),read(12),
                         hostBypassed||bypass->load()>.5f||power->load()<.5f,clip->load()>.5f,
                         character->load()<.5f,os->load()>.5f});
        const float inputGain=toon::toGain(read(0));
        auto* left=audio.getWritePointer(0);
        auto* right=audio.getNumChannels()>1?audio.getWritePointer(1):nullptr;
        std::array<float,2> inPeak{},outPeak{};
        float blockMaxRed=0.f,midPower=0.f,sidePower=0.f;
        for(int i=0;i<audio.getNumSamples();++i){
            const auto x=finite(left[i]),y=right?finite(right[i]):x;
            inPeak[0]=std::max(inPeak[0],std::abs(x)*inputGain);
            inPeak[1]=std::max(inPeak[1],std::abs(y)*inputGain);
            const auto out=engine.tick({x,y},right?2:1);
            left[i]=out[0];
            if(right)right[i]=out[1];
            const float r=right?out[1]:out[0];
            const float mid=(out[0]+r)*.5f,side=(out[0]-r)*.5f;
            midPower+=mid*mid;sidePower+=side*side;
            waveMin=std::min(waveMin,mid);waveMax=std::max(waveMax,mid);
            if(++accumulated==framesPerPoint){
                wave[written][0].store(waveMin,std::memory_order_relaxed);
                wave[written][1].store(waveMax,std::memory_order_relaxed);
                written=(written+1)%waveSize;
                waveIndex.store(int(written),std::memory_order_release);
                waveMax=waveMin=0;accumulated=0;
            }
            outPeak[0]=std::max(outPeak[0],std::abs(out[0]));
            outPeak[1]=std::max(outPeak[1],std::abs(r));
            blockMaxRed=std::max(engine.reduction,blockMaxRed);
        }
        const float hold=std::exp(-audio.getNumSamples()/(sampleRate.load()*.18f));
        for(int ch=0;ch<2;++ch){
            inputMeter[ch].store(std::max(inPeak[ch],inputMeter[ch].load()*hold),std::memory_order_relaxed);
            outputMeter[ch].store(std::max(outPeak[ch],outputMeter[ch].load()*hold),std::memory_order_relaxed);
        }
        const float frames=float(std::max(1,audio.getNumSamples()));
        rmsMid.store(std::lerp(midPower/frames,rmsMid.load(),hold));
        rmsSide.store(std::lerp(sidePower/frames,rmsSide.load(),hold));
        reduction.store(std::max(blockMaxRed,reduction.load()*hold));
        peak.store(engine.truePeak);lufs.store(engine.lufs);
    }
    std::array<std::atomic<float>*,params.size()> values{};
    std::atomic<float>* power=state.getRawParameterValue("power");
    std::atomic<float>* bypass=state.getRawParameterValue("bypass");
    std::atomic<float>* clip=state.getRawParameterValue("clip");
    std::atomic<float>* character=state.getRawParameterValue("character");
    std::atomic<float>* os=state.getRawParameterValue("os");
    don::Engine engine;
    size_t written=0;
    int framesPerPoint=1,accumulated=0;
    float waveMin=0,waveMax=0;
};

class Knobs final:public LookAndFeel_V4{
public:
    Image cap;
    Font getComboBoxFont(ComboBox& b)override{
        return Font(FontOptions(jlimit(9.f,14.f,b.getHeight()*.49f),Font::plain));
    }
    void drawToggleButton(Graphics& g,ToggleButton& b,bool,bool)override{
        const auto bounds=b.getLocalBounds().toFloat();
        const auto size=std::max(9.f,bounds.getHeight()*.44f);
        const auto ink=b.getToggleState()?Colour(0xffffca76):Colour(0xffc5b7a5);
        g.setColour(Colour(0xff17191f));g.fillRoundedRectangle(bounds.reduced(1.f),4.f);
        g.setColour(ink.withAlpha(.65f));g.drawRoundedRectangle(bounds.reduced(1.f),4.f,1.f);
        g.setColour(ink);g.setFont(Font(FontOptions(size,Font::bold)));
        g.drawFittedText(b.getButtonText(),b.getLocalBounds().reduced(3,0),Justification::centred,1);
    }
    void drawRotarySlider(Graphics& g,int x,int y,int w,int h,float value,float lo,float hi,Slider& slider)override{
        const bool mojo=slider.getComponentID()=="mojo";
        const Colour ink=mojo?Colour(0xffcc89fd):Colour(0xffedbe75);
        const Point<float> c(x+w*.5f,y+h*.5f);
        const float r=std::min(w,h)*(mojo?.47f:.40f);
        auto pt=[&](float a,float f){return c+Point<float>(std::sin(a),-std::cos(a))*(f*r);};
        for(int i=0;i<=22;++i){
            const float part=float(i)/22.f,a=jmap(part,lo,hi);
            g.setColour(ink.withAlpha(part<=value?.94f:.32f));
            g.drawLine(Line<float>{pt(a,1.04f),pt(a,i%5==0?1.19f:1.13f)},1.25f);
        }
        const auto circle=Rectangle<float>(r*2,r*2).withCentre(c);
        g.setOpacity(1.f);
        g.drawImage(cap,circle,RectanglePlacement::centred);
        if(mojo){
            g.setColour(ink.withAlpha(.22f));g.fillEllipse(circle.reduced(r*.17f));
        }
        g.setColour(ink);
        const float a=jmap(value,lo,hi);
        g.drawLine(Line<float>{pt(a,.48f),pt(a,.81f)},std::max(1.6f,r*.068f));
    }
};

class Editor final:public AudioProcessorEditor,private Timer{
public:
    explicit Editor(Processor& processor):AudioProcessorEditor(processor),p(processor){
        look.cap=ImageCache::getFromMemory(BinaryData::dial_png,BinaryData::dial_pngSize);
        for(size_t i=0;i<params.size();++i){
            auto& d=dials[i];
            d.setSliderStyle(Slider::RotaryHorizontalVerticalDrag);
            d.setRotaryParameters(3.9f,8.65f,true);
            d.setTextBoxStyle(Slider::TextBoxBelow,false,61,17);
            d.setColour(Slider::textBoxTextColourId,gold);
            d.setColour(Slider::textBoxBackgroundColourId,Colours::transparentBlack);
            d.setColour(Slider::textBoxOutlineColourId,Colours::transparentBlack);
            d.setComponentID(params[i].id);d.setTitle(params[i].name);
            d.setLookAndFeel(&look);addAndMakeVisible(d);
            sliders[i]=std::make_unique<State::SliderAttachment>(p.state,params[i].id,d);
            const auto def=params[i];
            d.textFromValueFunction=[def](double value){return String(value,def.interval>=1?0:1)+def.unit;};
            d.updateText();
        }
        for(auto* c:std::array<Component*,6>{&power,&bypass,&clip,&oversampling,&character,&reset})addAndMakeVisible(c);
        for(auto* c:std::array<Component*,5>{&power,&bypass,&clip,&oversampling,&character})c->setLookAndFeel(&look);
        powerBind=std::make_unique<State::ButtonAttachment>(p.state,"power",power);
        bypassBind=std::make_unique<State::ButtonAttachment>(p.state,"bypass",bypass);
        clipBind=std::make_unique<State::ButtonAttachment>(p.state,"clip",clip);
        oversampling.addItemList({"2x","4x"},1);
        character.addItemList({"Punchy","Transparent"},1);
        osBind=std::make_unique<State::ComboBoxAttachment>(p.state,"os",oversampling);
        charBind=std::make_unique<State::ComboBoxAttachment>(p.state,"character",character);
        reset.onClick=[this]{p.clearMeters.store(true);};
        setResizable(true,true);setResizeLimits(530,530,1400,1400);getConstrainer()->setFixedAspectRatio(1);
        const auto* screen=Desktop::getInstance().getDisplays().getPrimaryDisplay();
        const int room=screen?std::min(screen->userArea.getWidth(),screen->userArea.getHeight()):900;
        const int width=std::clamp(p.widthUi.load()>0?p.widthUi.load():int(room*.83f),530,1400);
        setSize(width,width);
        startTimerHz(30);
    }
    ~Editor()override{
        for(auto& d:dials)d.setLookAndFeel(nullptr);
        for(auto* c:std::array<Component*,5>{&power,&bypass,&clip,&oversampling,&character})c->setLookAndFeel(nullptr);
    }
    void resized()override{
        p.widthUi.store(getWidth());
        constexpr std::array<std::array<float,4>,13> placement{{
            {71,82,94,105},{631,82,94,105},{501,207,110,112},
            {41,518,108,76},{142,518,108,76},{243,518,108,76},
            {419,443,110,124},{535,436,86,75},{626,436,86,75},
            {293,649,80,59},{293,713,80,53},{428,672,86,95},{514,672,86,95}
        }};
        for(size_t i=0;i<dials.size();++i){const auto& a=placement[i];place(dials[i],a[0],a[1],a[2],a[3]);}
        place(power,8,98,63,29);place(bypass,724,98,69,29);
        place(oversampling,239,357,79,25);place(clip,323,358,57,23);
        place(reset,387,358,66,23);place(character,590,691,123,28);
    }
    void paint(Graphics& g)override{
        g.fillAll(Colour(0xff121419));
        g.setImageResamplingQuality(Graphics::highResamplingQuality);
        g.drawImage(panel,getLocalBounds().toFloat(),RectanglePlacement::stretchToFit);
        title(g,"INPUT",box(74,65,89,20),15);title(g,"OUTPUT",box(635,65,89,20),15);

        title(g,"SATURATION",box(489,370,132,13),10);
        title(g,"OVERSAMPLING",box(151,358,84,23),10);
        orbit.paint(g, box(465,153,182,182), p.read(2) * .01f);
        title(g,"MOJO DRIVE",box(468,346,175,24),17,violet);
        display(g);meters(g,47,181,p.inputMeter,1);meters(g,694,181,p.outputMeter,-1);
        eqGraph(g);
        panelTitle(g,"EQUALIZER (3-BAND)",25,403);
        panelTitle(g,"SPECIAL LOUDNESS",407,403);
        panelTitle(g,"SPATIALIZER",25,613);
        panelTitle(g,"LIMITER",407,613);
        for(const auto [i,x,y]:labels)
            title(g,String(params[size_t(i)].name).toUpperCase(),box(float(x)-43,float(y),86,18),13);
        title(g,"CHARACTER",box(596,665,105,19),11);
        loudGraph(g);
        radar(g);
        bar(g,714,650,97,15,-p.reduction.load(),-24,0,false,true);
        for(int db:{0,-6,-12,-18,-24})title(g,String(db),box(733,645+float(-db)*4,32,14),9);
        g.setColour(Colour(0xff17191e));g.fillRect(box(30,777,740,20));
        rl::paintBadge(g,box(594,778,179,17),gold,BinaryData::rl_eprouvette_mask_png,BinaryData::rl_eprouvette_mask_pngSize);
    }
    void mouseDown(const MouseEvent& e)override{adjustEq(e.position,true);}
    void mouseDrag(const MouseEvent& e)override{adjustEq(e.position,false);}
    void mouseUp(const MouseEvent&)override{
        if(editBand>=0)p.state.getParameter(params[size_t(editBand)+3].id)->endChangeGesture();
        editBand=-1;
    }
private:
    struct Label{int i,x,y;};
    const std::array<Label,10> labels{{{3,95,502},{4,196,502},{5,297,502},{6,474,429},{7,578,428},
        {8,671,428},{9,333,637},{10,333,700},{11,471,655},{12,557,655}}};
    float px(float v)const{return v*getWidth()/800.f;}
    Rectangle<float> box(float x,float y,float w,float h)const{return {px(x),px(y),px(w),px(h)};}
    void place(Component& c,float x,float y,float w,float h){c.setBounds(box(x,y,w,h).toNearestInt());}
    void title(Graphics& g,const String& text,Rectangle<float> area,float size,Colour ink=Colour(0xffe5d6bd)){
        g.setColour(ink);g.setFont(Font(FontOptions(std::max(8.f,px(size)),Font::bold)));
        g.drawFittedText(text,area.toNearestInt(),Justification::centred,1);
    }
    void panelTitle(Graphics& g,const String& text,int x,int y){title(g,text,box(float(x),float(y),368,22),17,gold);}
    void timerCallback() override {
        const auto now = Time::getMillisecondCounterHiRes();
        const float elapsed = std::clamp(float((now - previousFrame) * .001), 0.f, .05f);
        previousFrame = now;
        if (!isShowing())
            return;
        const float peak = std::max(p.outputMeter[0].load(std::memory_order_relaxed),
                                    p.outputMeter[1].load(std::memory_order_relaxed));
        orbit.advance(p.read(2) * .01f, peak, elapsed);
        repaint();
    }
    void bar(Graphics& g,float x,float y,float h,float w,float value,float lo,float hi,bool multicolour,bool reductionMeter=false){
        constexpr int count=27;
        for(int i=0;i<count;++i){
            const float fraction=float(i)/float(count-1),db=jmap(fraction,lo,hi);
            const auto ink=multicolour?Colour::fromHSV(.36f*(1.f-fraction),.64f,.97f,1.f):gold;
            g.setColour(ink.withAlpha((reductionMeter?value<db:value>=db)?.95f:.14f));
            g.fillRoundedRectangle(box(x,y+h-(i+1)*h/count,w,h/count-1),px(1));
        }
    }
    void meters(Graphics& g,float x,float y,const std::array<std::atomic<float>,2>& readings,int side){
        for(int i=0;i<2;++i){
            bar(g,x+10+i*20,y+4,176,12,toon::toDb(readings[i].load()),-60,6,true);
            title(g,i==0?"L":"R",box(x+8+i*20,y+181,16,15),11);
        }
        for(int db:{6,0,-6,-12,-18,-24,-36,-48,-60}){
            const float offset=float(6-db)*176.f/66.f;
            const String label=db>0?"+"+String(db):String(db);
            title(g,label,box(side>0?x-25:x+44,y+offset-3,27,17),10);
        }
    }
    void display(Graphics& g){
        const auto scope=box(158,174,276,83);
        g.setColour(Colour(0xff0f1319));g.fillRoundedRectangle(scope,px(6));
        const int first=p.waveIndex.load(std::memory_order_acquire);
        for(int i=0;i<int(waveSize);++i){
            const auto& bin=p.wave[(first+i)%waveSize];
            const float x=scope.getX()+scope.getWidth()*float(i)/float(waveSize);
            const float a=scope.getCentreY()-std::clamp(bin[0].load()*1.25f,-1.f,1.f)*scope.getHeight()*.47f;
            const float b=scope.getCentreY()-std::clamp(bin[1].load()*1.25f,-1.f,1.f)*scope.getHeight()*.47f;
            g.setColour(Colour::fromHSV(std::fmod(.91f+float(i)/float(waveSize)*.77f,1.f),.60f,.96f,.86f));
            g.drawLine(x,a,x,b-px(.6f),px(1.3f));
        }
        const auto loud=p.lufs.load(),peak=p.peak.load();
        const std::array<String,3> values{loud<-90.f?"--":String(loud,1),
            "-"+String(p.reduction.load(),1),peak<=0.f?"--":String(toon::toDb(peak),1)};
        const std::array<String,3> labels{"LUFS I","GR dB","TRUE PEAK dBTP"};
        for(int i=0;i<3;++i){
            title(g,labels[i],box(156+i*94,269,92,20),11);
            title(g,values[i],box(156+i*94,289,92,35),24,gold);
        }
    }
    float eqX(float hz)const{return 53.f+313.f*std::log(hz/20.f)/std::log(1000.f);}
    float eqY(float gain)const{return 469.f-gain*2.35f;}
    void adjustEq(Point<float> point,bool down){
        const float x=point.x/px(1),y=point.y/px(1);
        if(down){
            if(x<49||x>371||y<438||y>499)return;
            editBand=0;
            for(int i=1;i<3;++i)
                if(std::abs(x-eqX(don::eqFrequency[i]))<std::abs(x-eqX(don::eqFrequency[editBand])))editBand=i;
            p.state.getParameter(params[size_t(editBand)+3].id)->beginChangeGesture();
        }
        if(editBand<0)return;
        auto& param=*p.state.getParameter(params[size_t(editBand)+3].id);
        param.setValueNotifyingHost(param.convertTo0to1(jlimit(-12.f,12.f,(469.f-y)/2.35f)));
    }
    void eqGraph(Graphics& g){
        for(int d:{-12,-6,0,6,12}){
            g.setColour(gold.withAlpha(d==0?.33f:.16f));
            g.fillRect(box(53,eqY(float(d)),313,1));
            if(d%12==0)title(g,String(d),box(30,eqY(float(d))-6,21,12),9);
        }
        for(float f:{20.f,100.f,1000.f,10000.f,20000.f}){
            const float x=eqX(f);
            g.setColour(gold.withAlpha(.20f));g.fillRect(box(x,440,1,55));
        }
        const float sampleRate=std::max(32000.f,p.sampleRate.load());
        std::array<toon::Coeff,3> filter{};
        for(int n=0;n<3;++n)filter[n]=toon::makeFilter(don::eqTypes[n],sampleRate,don::eqFrequency[n],.707f,p.read(3+n));
        Path graph;
        for(int i=0;i<=120;++i){
            const float f=std::min(sampleRate*.49f,20.f*std::pow(1000.f,float(i)/120.f));
            const float w=2.f*toon::pi*f/sampleRate;
            float response=0;
            for(const auto& c:filter){
                const float re=c.b0+c.b1*std::cos(w)+c.b2*std::cos(w*2.f),im=c.b1*std::sin(w)+c.b2*std::sin(w*2.f);
                const float denRe=1.f+c.a1*std::cos(w)+c.a2*std::cos(w*2.f),denIm=c.a1*std::sin(w)+c.a2*std::sin(w*2.f);
                response+=toon::toDb(std::hypot(re,im)/std::hypot(denRe,denIm));
            }
            const auto point=box(53.f+313.f*i/120.f,eqY(jlimit(-12.f,12.f,response)),0,0).getPosition();
            if(i==0)graph.startNewSubPath(point);else graph.lineTo(point);
        }
        g.setGradientFill(ColourGradient(violet,px(55),0,Colour(0xff54d3ed),px(368),0,false));
        g.strokePath(graph,PathStrokeType(px(2)));
        for(int i=0;i<3;++i){
            const auto point=box(eqX(don::eqFrequency[i]),eqY(p.read(i+3)),0,0).getPosition();
            const auto ink=i==0?violet:i==1?gold:Colour(0xff54d3ed);
            g.setColour(ink);g.fillEllipse(Rectangle<float>(px(10),px(10)).withCentre(point));
        }
    }
    void loudGraph(Graphics& g){
        const auto rect=box(599,513,153,76);
        g.setColour(Colour(0xff0e141b));g.fillRoundedRectangle(rect,px(7));
        for(int i=1;i<5;++i){
            g.setColour(gold.withAlpha(.18f));g.fillRect(box(599+i*30,519,1,62));
            if(i<4)g.fillRect(box(604,520+i*15,143,1));
        }
        Path path;
        for(int n=0;n<=50;++n){
            const float x=float(n)*.02f;
            const float y=don::Engine::curve(x,p.read(6)*.01f,p.read(8)*.01f);
            const auto point=box(604+x*143,583-y*24,0,0).getPosition();
            if(n==0)path.startNewSubPath(point);else path.lineTo(point);
        }
        g.setGradientFill(ColourGradient(violet,px(604),0,gold,px(747),0,false));
        g.strokePath(path,PathStrokeType(px(2)));
    }
    void radar(Graphics& g){
        const auto center=box(156,758,0,0).getPosition();
        const auto arc=[&](float r,float start,float end,float width,Colour c){
            Path line;
            for(int i=0;i<=48;++i){
                const auto a=jmap(float(i)/48.f,start,end);
                const auto point=center+Point<float>(std::sin(a),-std::cos(a))*px(r);
                if(i==0)line.startNewSubPath(point);else line.lineTo(point);
            }
            g.setColour(c);g.strokePath(line,PathStrokeType(px(width)));
        };
        for(int i=1;i<=5;++i)arc(float(i)*21,-toon::pi*.5f,toon::pi*.5f,1,gold.withAlpha(.23f));
        for(int i=-2;i<=2;++i){
            const float a=i*toon::pi*.25f;
            g.setColour(gold.withAlpha(.25f));
            g.drawLine(Line<float>{center,center+Point<float>(std::sin(a),-std::cos(a))*px(105)},px(1));
        }
        const float mid=std::sqrt(p.rmsMid.load()),side=std::sqrt(p.rmsSide.load());
        const float angle=std::atan2(side,mid+1.e-6f);
        if(mid+side>.0003f){
            arc(93,-angle,angle,4,violet);
            arc(45,-1.45f,1.45f,2,gold.withAlpha(jlimit(.15f,.95f,mid*2.f)));
        }
    }
    Processor& p;
    const Colour gold{0xffeec37e},violet{0xffca7cf6};
    Image panel=ImageCache::getFromMemory(BinaryData::panel_jpg,BinaryData::panel_jpgSize);
    don::MojoOrbit orbit;
    double previousFrame = Time::getMillisecondCounterHiRes();
    Knobs look;
    std::array<Slider,params.size()> dials;
    std::array<std::unique_ptr<State::SliderAttachment>,params.size()> sliders;
    ToggleButton power{"POWER"},bypass{"BYPASS"},clip{"CLIP"};
    ComboBox oversampling,character;
    TextButton reset{"RESET"};
    std::unique_ptr<State::ButtonAttachment> powerBind,bypassBind,clipBind;
    std::unique_ptr<State::ComboBoxAttachment> osBind,charBind;
    int editBand=-1;
};
AudioProcessorEditor* Processor::createEditor(){return new Editor(*this);}
}
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter(){return new Processor;}
