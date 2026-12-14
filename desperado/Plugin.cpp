#include "../roomlabs-studio/Interface.h"
#include "../common/brand/RoomLabsBadge.h"
#include "Guitar.h"
#include "RLLicense.h"

namespace {
using namespace studio;
struct Def {const char* id;const char* name;float min,max,def,step;};
constexpr std::array definitions{
 Def{"type","Guitar",0,2,0,1},Def{"playing","Playing",0,2,0,1},
 Def{"human","Humanize",0,1,.20f,.001f},Def{"slide","Slide",0,1,0,.001f},
 Def{"vib","Vibrato",0,1,.16f,.001f},Def{"gain","Gain",0,1,.35f,.001f},
 Def{"tone","Tone",0,1,.58f,.001f},Def{"presence","Presence",0,1,.35f,.001f},
 Def{"mix","Mix",0,1,.68f,.001f},
 Def{"comp","Comp",0,1,0,1},Def{"eq","EQ",0,1,0,1},Def{"mod","Mod",0,1,0,1},
 Def{"delay","Delay",0,1,0,1},Def{"reverb","Reverb",0,1,1,1}
};
constexpr std::array skins{"Black Armory Case","Leather Mariachi","Flight Case Deluxe","Red Velvet Duel"};
constexpr std::array guitars{"Nylon","Steel","Electric"};
constexpr std::array modes{"Strum","Pick","Chord"};

juce::AudioProcessorValueTreeState::ParameterLayout makeLayout(){
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    for(const auto& d:definitions)
        layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{d.id,1},d.name,
                   juce::NormalisableRange<float>(d.min,d.max,d.step),d.def));
    return layout;
}
class Processor final:public juce::AudioProcessor {
public:
    Processor():juce::AudioProcessor(BusesProperties().withOutput("Output",juce::AudioChannelSet::stereo(),true)),
        state(*this,nullptr,"Desperado",makeLayout()){
        for(size_t i=0;i<definitions.size();++i)values[i]=state.getRawParameterValue(definitions[i].id);
    }
    const juce::String getName()const override{return JucePlugin_Name;}
    bool acceptsMidi()const override{return true;}bool producesMidi()const override{return false;}
    bool isMidiEffect()const override{return false;}bool hasEditor()const override{return true;}
    double getTailLengthSeconds()const override{return 6;}
    bool isBusesLayoutSupported(const BusesLayout& layout)const override{
        const auto out=layout.getMainOutputChannelSet();
        return out==juce::AudioChannelSet::mono()||out==juce::AudioChannelSet::stereo();
    }
    int getNumPrograms()override{return 1;}int getCurrentProgram()override{return 0;}
    void setCurrentProgram(int)override{}const juce::String getProgramName(int)override{return "Current";}
    void changeProgramName(int,const juce::String&)override{}
    void prepareToPlay(double rate,int)override{sampleRate=float(rate);engine.prepare(sampleRate);}
    void reset()override{engine.reset();}
    void releaseResources()override{}
    void processBlock(juce::AudioBuffer<float>& out,juce::MidiBuffer& midi)override{
        juce::ScopedNoDenormals guard;
        out.clear();
        const int channels=out.getNumChannels();
        if(channels<1||!license.allowed())return;
        float tempo=120;
        if(auto* clock=getPlayHead())if(const auto pos=clock->getPosition())
            tempo=std::clamp(float(pos->getBpm().orFallback(120)),35.f,300.f);
        engine.configure({int(read(0)),int(read(1)),read(2),read(3),read(4),read(5),read(6),read(7),read(8),read(9),read(10),read(11),read(12),read(13)});
        auto it=midi.begin();float result=0;
        for(int i=0;i<out.getNumSamples();++i){
            while(it!=midi.end()&&(*it).samplePosition<=i){
                const auto data=*it++;
                if(data.numBytes>3)continue;
                const auto m=data.getMessage();const int ch=m.getChannel();
                if(m.isNoteOn())engine.noteOn(m.getNoteNumber(),ch,m.getFloatVelocity());
                else if(m.isNoteOff())engine.noteOff(m.getNoteNumber(),ch);
                else if(m.isSustainPedalOn()||m.isSustainPedalOff())engine.sustain(ch,m.isSustainPedalOn());
                else if(m.isAllNotesOff()||m.isAllSoundOff())engine.allOff(ch,m.isAllSoundOff());
                else if(m.isPitchWheel())engine.bend(ch,(m.getPitchWheelValue()-8192)/8192.f);
                else if(m.isChannelPressure())engine.pressure(ch,m.getChannelPressureValue()/127.f);
            }
            const auto v=engine.tick();
            if(channels==1)out.setSample(0,i,(v[0]+v[1])*.5f);
            else{out.setSample(0,i,v[0]);out.setSample(1,i,v[1]);}
            result=std::max({result,std::abs(v[0]),std::abs(v[1])});
        }
        energy.store(std::max(result,energy.load(std::memory_order_relaxed)*std::exp(-out.getNumSamples()/(sampleRate*.21f))),std::memory_order_relaxed);
        midi.clear();
    }
    float read(int i)const{return values[static_cast<size_t>(i)]->load(std::memory_order_relaxed);}
    void set(int i,float v){
        auto* parameter=state.getParameter(definitions[static_cast<size_t>(i)].id);
        parameter->beginChangeGesture();parameter->setValueNotifyingHost(parameter->convertTo0to1(v));parameter->endChangeGesture();
    }
    void getStateInformation(juce::MemoryBlock& b)override{
        auto tree=state.copyState();tree.setProperty("skin",skin.load(),nullptr);tree.setProperty("preset",preset.load(),nullptr);
        if(auto xml=tree.createXml())copyXmlToBinary(*xml,b);
    }
    void setStateInformation(const void* data,int n)override{
        if(auto xml=getXmlFromBinary(data,n);xml&&xml->hasTagName(state.state.getType())){
            auto tree=juce::ValueTree::fromXml(*xml);skin.store(juce::jlimit(0,3,int(tree.getProperty("skin",0))));
            preset.store(juce::jlimit(0,3,int(tree.getProperty("preset",0))));state.replaceState(tree);
        }
    }
    juce::AudioProcessorEditor* createEditor()override;

    juce::AudioProcessorValueTreeState state;
    rl::License license;
    std::atomic<int> skin{},preset{};
    std::atomic<float> energy{};
private:
    std::array<std::atomic<float>*,definitions.size()> values{};
    desperado::Guitar engine;
    float sampleRate=48000;
};


class CaseLook final:public juce::LookAndFeel_V4 {
public:
    juce::Image image;
    void drawRotarySlider(Graphics& g,int x,int y,int w,int h,float pos,float lo,float hi,juce::Slider&) override {
        const float side=std::min(w,h)*.86f;
        const auto center=juce::Point<float>(x+w*.5f,y+h*.5f);
        const auto box=Rectangle<float>(side,side).withCentre(center);
        juce::Graphics::ScopedSaveState save(g);
        g.addTransform(juce::AffineTransform::rotation(juce::jmap(pos,lo,hi)-juce::MathConstants<float>::twoPi,
                                                       center.x,center.y));
        g.drawImage(image,box,juce::RectanglePlacement::stretchToFit);
    }
};

class Editor final:public LabEditor,private juce::Timer {
public:
    explicit Editor(Processor& processor):LabEditor(processor,640.f/442.f),p(processor) {
        design(640,442);
        for(int i=0;i<4;++i)skin.addItem(skins[i],i+1);
        skin.onChange=[this]{p.skin.store(skin.getSelectedItemIndex());syncArt();};
        addAndMakeVisible(skin);
        for(int i=0;i<6;++i){
            auto& button=selectors[i];
            button.setButtonText(i<3?guitars[i]:modes[i-3]);
            button.onClick=[this,i]{p.set(i/3,float(i%3));};
            addAndMakeVisible(button);
        }
        for(int i=0;i<7;++i){
            auto& dial=dials[i];
            dial.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
            dial.setTextBoxStyle(juce::Slider::NoTextBox,false,0,0);
            dial.setRotaryParameters(3.9f,8.65f,true);
            dial.setLookAndFeel(&knob);
            dial.setTitle(definitions[i+2].name);
            addAndMakeVisible(dial);
            knobs[i]=std::make_unique<Attachment>(p.state,definitions[i+2].id,dial);
        }
        for(int i=0;i<5;++i){
            fx[i].setButtonText(definitions[i+9].name);
            fx[i].setClickingTogglesState(true);
            fx[i].onClick=[this,i]{p.set(i+9,fx[i].getToggleState()?1.f:0.f);};
            addAndMakeVisible(fx[i]);
        }
        const char* names[]{"tile2.png","tile3.png","tile4.png","tile5.png"};
        for(int i=0;i<4;++i){cap[i]=studio::image(names[i]);scene[i]=studio::image("scene"+std::to_string(i)+".jpg");}
        bg[0]=studio::image("tile1.png");
        bg[1]=studio::image("tile0.png");
        startSize();
        syncArt();
        startTimerHz(30);
    }
    ~Editor() override {for(auto& dial:dials)dial.setLookAndFeel(nullptr);}
    void resized() override {
        place(skin,415,36,172,26);
        for(int i=0;i<6;++i)place(selectors[i],39+i*78+(i>=3?18:0),249,75,24);
        for(int i=0;i<6;++i)place(dials[i],36+i*70,278,60,55);
        place(dials[6],476,277,63,59);
        for(int i=0;i<5;++i)place(fx[i],64+i*81,350,73,30);
    }
    void paint(Graphics& g) override {
        g.fillAll(Colour(0xff100c09));
        const int designIndex=p.skin.load();
        const auto ink=accent[designIndex];
        g.setImageResamplingQuality(Graphics::highResamplingQuality);
        g.drawImage(bg[designIndex==3?1:0],getLocalBounds().toFloat(),juce::RectanglePlacement::stretchToFit);
        if(designIndex!=3)
            write(g,"DESPERADO",at(88,91,460,60),font(43),ink);
        if(designIndex==1||designIndex==2){
            g.setColour(ink.withAlpha(.64f));
            g.drawRoundedRectangle(at(27,30,586,201),font(12),font(designIndex==2?5:3));
        }
        const auto landscape=at(399,148,174,70);
        g.drawImage(scene[designIndex],landscape,juce::RectanglePlacement::fillDestination);
        g.setColour(ink.withAlpha(.82f));
        g.drawRoundedRectangle(landscape,font(3),font(1));
        g.setColour(Colour(0xca28170d));
        g.fillRoundedRectangle(at(56,180,302,43),font(4));
        for(int i=0;i<6;++i){
            g.setColour(ink.withAlpha(.63f));
            g.drawLine(at(59,184+i*7,0,0).getPosition().x,at(59,184+i*7,0,0).getPosition().y,
                       at(352,184+i*7,0,0).getPosition().x,at(352,184+i*7,0,0).getPosition().y,font(.6f));
        }
        for(int i=0;i<12;++i){
            g.setColour(Colour(0xff9b8172));
            g.fillRect(at(60+290*(1.f-std::pow(.90f,float(i)))/(1.f-std::pow(.90f,12.f)),181,1.f,41));
        }
        card(g,at(28,243,584,144),Colour(0xf0161010),ink,8);
        for(int i=0;i<7;++i){
            const auto b=dials[i].getBounds().toFloat();
            write(g,juce::String(definitions[i+2].name).toUpperCase(),b.withY(b.getBottom()-5).withHeight(font(11)),font(10),ink);
        }
        float db=juce::Decibels::gainToDecibels(peak,-54.f);
        for(int i=0;i<12;++i){
            g.setColour(ink.withAlpha(db>-54.f+4.5f*i?1.f:.15f));
            g.fillRoundedRectangle(at(554,328-i*4,25,2.4f),1.f);
        }
        rl::paintBadge(g,at(452,402,137,18),ink,BinaryData::rl_eprouvette_mask_png,BinaryData::rl_eprouvette_mask_pngSize);
    }
private:
    void syncArt(){
        const auto i=p.skin.load();
        skin.setSelectedItemIndex(i,juce::dontSendNotification);
        knob.image=cap[i];
        repaint();
    }
    void timerCallback() override {
        if(skin.getSelectedItemIndex()!=p.skin.load())syncArt();
        for(int i=0;i<6;++i)selectors[i].setToggleState(int(p.read(i/3))==i%3,juce::dontSendNotification);
        for(int i=0;i<5;++i)fx[i].setToggleState(p.read(i+9)>.5f,juce::dontSendNotification);
        peak=std::max(p.energy.load(),peak*.87f);
        repaint();
    }
    using Attachment=juce::AudioProcessorValueTreeState::SliderAttachment;
    Processor& p;
    CaseLook knob;
    std::array<juce::Image,2> bg;
    std::array<juce::Image,4> cap,scene;
    const std::array<Colour,4> accent{Colour(0xffe6bc86),Colour(0xffffb44d),Colour(0xffddd8c9),Colour(0xffffcb80)};
    juce::ComboBox skin;
    std::array<juce::TextButton,6> selectors;
    std::array<juce::TextButton,5> fx;
    std::array<juce::Slider,7> dials;
    std::array<std::unique_ptr<Attachment>,7> knobs;
    float peak=0.f;
};
juce::AudioProcessorEditor* Processor::createEditor(){return new Editor(*this);}
}
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter(){return new Processor;}
