#include "../roomlabs-studio/Interface.h"
#include "../roomlabs-studio/Sound.h"
#include "RLLicense.h"
#include "../common/brand/RoomLabsBadge.h"

namespace {
using namespace studio;
struct Def {const char* id;const char* name;float min,max,def,step;};
constexpr std::array definitions{
 Def{"oscA","Oscillator A",0,4,1,1},Def{"oscB","Oscillator B",0,4,4,1},Def{"fm","FM",0,1,.14f,.001f},
 Def{"cut","Filter",0,1,.52f,.001f},Def{"mix","Mix A/B",0,1,.48f,.001f},Def{"fx","FX",0,1,.32f,.001f},
 Def{"motion","Motion",0,1,.31f,.001f},Def{"level","Output",0,1,.74f,.001f},
 Def{"spread","Unison Spread",0,1,.20f,.001f},Def{"attack","Attack",.002f,2,.014f,.001f},
 Def{"decay","Decay",.02f,2.4f,.30f,.001f},Def{"sustain","Sustain",0,1,.73f,.001f},
 Def{"release","Release",.012f,3.8f,.59f,.001f},Def{"sub","Sub",0,1,.21f,.001f},
 Def{"cutMode","Filter mode",0,2,0,1},Def{"sync","LFO sync",0,2,0,1}
};
constexpr std::array skins{"Fountain Core","Brussels Lab","Porcelain Flux"};
constexpr std::array names{"Brussels Flow","Brussels Lab 01","Porcelain Flux","Blue Conduit","Grand Place",
                           "Gilded Valve","Velvet Fountain","Ceramic Drops"};
constexpr std::array waves{"Sine","Saw","Pulse","Triangle","Wavetable"};
constexpr std::array filters{"LP","BP","HP"};
constexpr std::array syncModes{"Free","Bar","Beat"};
constexpr std::array<std::array<float,8>,8> presets{{
 {{1,4,.14f,.52f,.48f,.32f,.31f,.74f}},{{4,1,.35f,.48f,.65f,.52f,.61f,.72f}},
 {{0,3,.06f,.69f,.38f,.46f,.28f,.72f}},{{2,4,.37f,.59f,.46f,.34f,.65f,.71f}},
 {{1,2,.20f,.28f,.34f,.12f,.09f,.76f}},{{4,3,.11f,.63f,.58f,.33f,.19f,.73f}},
 {{3,2,.18f,.41f,.42f,.70f,.42f,.74f}},{{0,4,.24f,.72f,.42f,.43f,.50f,.70f}}
}};
juce::AudioProcessorValueTreeState::ParameterLayout makeLayout(){
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    for(size_t i=0;i<definitions.size();++i){
        const auto& d=definitions[i];
        if(i<2||i>=14){
            juce::StringArray labels;
            if(i<2)for(auto* name:waves)labels.add(name);
            else if(i==14)for(auto* name:filters)labels.add(name);
            else for(auto* name:syncModes)labels.add(name);
            layout.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{d.id,1},d.name,labels,int(d.def)));
        }else layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{d.id,1},d.name,
                     juce::NormalisableRange<float>(d.min,d.max,d.step),d.def));
    }
    return layout;
}

class Processor final:public juce::AudioProcessor {
public:
    Processor():juce::AudioProcessor(BusesProperties().withOutput("Output",juce::AudioChannelSet::stereo(),true)),
        state(*this,nullptr,"MannekenPis",makeLayout()){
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
        ToneSettings cfg;
        cfg.a=int(read(0));cfg.b=int(read(1));cfg.fm=read(2);cfg.tone=read(3);cfg.blend=read(4);cfg.space=read(5);
        cfg.motion=read(6);cfg.level=read(7);cfg.detune=read(8)*34;cfg.attack=read(9);cfg.decay=read(10);
        cfg.sustain=read(11);cfg.release=read(12);cfg.sub=read(13);cfg.filter=int(read(14));cfg.lfo=int(read(15));
        cfg.body=.66f;cfg.resonance=.32f;cfg.chorus=.31f;cfg.delay=.19f;
        engine.configure(cfg,tempo);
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
    void selectPreset(int i){
        if(i<0||i>=static_cast<int>(presets.size()))return;
        for(int j=0;j<8;++j)set(j,presets[i][j]);
        for(int j=8;j<static_cast<int>(definitions.size());++j)set(j,definitions[j].def);
        if(i==2||i==7){set(9,.063f);set(12,.81f);}
        if(i==4){set(13,.68f);set(12,.16f);}
        if(i==6){set(9,.35f);set(12,1.30f);}
        preset.store(i);
    }
    void getStateInformation(juce::MemoryBlock& b)override{
        auto tree=state.copyState();tree.setProperty("skin",skin.load(),nullptr);tree.setProperty("preset",preset.load(),nullptr);
        if(auto xml=tree.createXml())copyXmlToBinary(*xml,b);
    }
    void setStateInformation(const void* data,int n)override{
        if(auto xml=getXmlFromBinary(data,n);xml&&xml->hasTagName(state.state.getType())){
            auto tree=juce::ValueTree::fromXml(*xml);skin.store(juce::jlimit(0,2,int(tree.getProperty("skin",0))));
            preset.store(juce::jlimit(0,7,int(tree.getProperty("preset",0))));state.replaceState(tree);
        }
    }
    juce::AudioProcessorEditor* createEditor()override;
    float oscillator(int i,float phase)const{return engine.displayWave(int(read(i)),phase);}
    juce::AudioProcessorValueTreeState state;
    rl::License license;
    std::atomic<int> skin{},preset{};
    std::atomic<float> energy{};
private:
    std::array<std::atomic<float>*,definitions.size()> values{};
    Synth engine;
    float sampleRate=48000;
};

class PanelLook final:public juce::LookAndFeel_V4{
public:
    Colour ink{0xffffbb65};
    void drawRotarySlider(Graphics& g,int x,int y,int w,int h,float pos,float lo,float hi,juce::Slider&)override{
        const auto center=juce::Point<float>(x+w*.5f,y+h*.5f);
        const float radius=std::min(w,h)*.42f;
        const auto cap=Rectangle<float>(radius*2,radius*2).withCentre(center);
        g.setColour(Colour(0xff171413));g.fillEllipse(cap.expanded(2));
        g.setGradientFill(juce::ColourGradient(ink.brighter(.65f),cap.getTopLeft(),ink.darker(1.0f),cap.getBottomRight(),false));
        g.fillEllipse(cap);
        const float angle=juce::jmap(pos,lo,hi);
        const auto arm=juce::Point<float>(std::sin(angle),-std::cos(angle))*radius;
        g.setColour(Colour(0xff241811));g.drawLine({center+arm*.45f,center+arm*.84f},2);
        g.setColour(ink.brighter(.65f));g.drawEllipse(cap,1.25f);
    }
};

class Editor final:public LabEditor,private juce::Timer {
public:
    explicit Editor(Processor& processor):LabEditor(processor,475.0f/619),p(processor){
        design(475,619);
        images[0]=juce::ImageCache::getFromMemory(BinaryData::fountain_core_hidpi_png,
                                                  BinaryData::fountain_core_hidpi_pngSize);
        for(int i=1;i<3;++i)images[i]=asset("panel",i);
        for(size_t i=0;i<definitions.size();++i){
            auto& control=controls[i];const auto& d=definitions[i];
            control.setName(d.name);control.setTooltip(d.name);
            control.setLookAndFeel(&look);control.setSliderStyle(juce::Slider::RotaryVerticalDrag);
            control.setTextBoxStyle(juce::Slider::NoTextBox,false,0,0);control.setPopupDisplayEnabled(true,true,this);
            addChildComponent(control);
            attach[i]=std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(p.state,d.id,control);
            control.setDoubleClickReturnValue(true,d.def);
        }
        for(size_t i=0;i<names.size();++i)presets.addItem(names[i],int(i+1));
        for(size_t i=0;i<skins.size();++i)skin.addItem(skins[i],int(i+1));
        addAndMakeVisible(presets);addAndMakeVisible(skin);addAndMakeVisible(settings);addChildComponent(license);
        presets.onChange=[this]{p.selectPreset(presets.getSelectedId()-1);};
        skin.onChange=[this]{if(skin.getSelectedId()>0)p.skin.store(skin.getSelectedId()-1);};
        settings.onClick=[this]{advanced=!advanced;resized();repaint();};
        license.setVisible(RL_LICENSING!=0);license.onClick=[this]{p.license.showPanel(*this);};p.license.start();
        setOpaque(true);
        startSize();timerCallback();
    }
    void visibilityChanged() override { if(isShowing())startTimerHz(30);else stopTimer(); }
    void parentHierarchyChanged() override { visibilityChanged(); }
    ~Editor()override{stopTimer();p.license.closePanel();for(auto& c:controls)c.setLookAndFeel(nullptr);}
    void resized()override{
        const int s=p.skin.load();
        constexpr float start[]{60,56,55},distance[]{58.5f,53.f,53.f};
        const float y=s==2?505:508;
        for(size_t i=0;i<8;++i){
            controls[i].setVisible(s!=0||i<7);
            place(controls[i],start[s]+distance[s]*i-22,y-3,44,44);
        }
        if(s==0)place(controls[7],419,465,35,35);
        controls[7].setVisible(true);
        place(presets,34,558,243,31);place(skin,289,558,121,31);place(settings,418,557,34,34);
        place(license,24,52,66,21);
        for(size_t i=8;i<controls.size();++i){
            controls[i].setVisible(advanced);const int n=int(i)-8;
            place(controls[i],106+(n%4)*69,303+(n/4)*83,47,44);
        }
    }
    void paint(Graphics& g)override{
        const int s=p.skin.load();
        const bool white=s==2;
        const Colour ink=white?Colour(0xff183c66):s==0?Colour(0xffffd6a0):Colour(0xffe6f4ff);
        const Colour aqua{0xff54ddff};
        g.fillAll(Colour(0xff11131a));g.setImageResamplingQuality(Graphics::highResamplingQuality);
        g.drawImage(images[s],getLocalBounds().toFloat(),juce::RectanglePlacement::stretchToFit);
        write(g,"MANNEKEN PIS",at(106,25,263,29),font(26),ink);
        write(g,"WAVETABLE SYNTH",at(106,54,263,16),font(12),ink);
        rl::paintBadge(g, at(345, 598, 108, 12), ink, BinaryData::rl_eprouvette_mask_png, BinaryData::rl_eprouvette_mask_pngSize);
        const float waveY=white?158:169;
        const float leftX=white?27:40,rightX=white?368:354;
        const Colour screenInk{0xffe6f4ff};
        wave(g,at(leftX,waveY,77,73),0,aqua);
        wave(g,at(rightX,waveY,77,73),1,s==1?Colour(0xffc477ff):aqua);
        const char* left[]{"FM","LFO","MOD"};
        const char* right[]{"UNISON","ENV","FX"};
        for(int i=0;i<3;++i){
            write(g,left[i],at(leftX-5,white?266+67*i:287+65*i,88,21),font(13),aqua);
            write(g,right[i],at(rightX-5,white?266+67*i:287+65*i,88,21),font(13),aqua);
            const std::array<juce::String,3> l{juce::String(int(p.read(2)*100))+" %",syncModes[int(p.read(15))],juce::String(int(p.read(6)*100))+" %"};
            const std::array<juce::String,3> r{juce::String(int(p.read(8)*34))+" ct",juce::String(p.read(12),2)+" s",juce::String(int(p.read(5)*100))+" %"};
            write(g,l[i],at(leftX-5,(white?286:309)+65*i,88,19),font(12),screenInk);
            write(g,r[i],at(rightX-5,(white?286:309)+65*i,88,19),font(12),screenInk);
        }
        const auto h=at(174,white?374:376,126,69);
        write(g,"FILTER  "+juce::String(filters[int(p.read(14))]),h.withHeight(font(21)),font(14),aqua);
        juce::Path response;
        for(int i=0;i<100;++i){
            const float x=i/99.f,point=p.read(3);
            const int mode=int(p.read(14));const float low=1/(1+std::exp((x-point)*12));
            const float v=mode==0?low:mode==1?std::exp(-std::pow((x-point)*4,2)):1-low;
            const float y=h.getBottom()-(.16f+.53f*v)*h.getHeight();
            if(i==0)response.startNewSubPath(h.getX(),y);else response.lineTo(h.getX()+x*h.getWidth(),y);
        }
        g.setColour(aqua);g.strokePath(response,juce::PathStrokeType(1.7f));
        if(heat>.003f){
            for(int j=0;j<11;++j){
                const float f=std::fmod(phase+j*.098f,1.0f);
                const float x=237+43*std::sin(f*1.56f),y=(white?185:200)+f*123;
                const auto p0=at(x,y,0,0).getPosition();
                const float r=font(1.7f+heat*8.5f);
                g.setGradientFill(juce::ColourGradient(aqua.withAlpha(heat*.82f),p0,aqua.withAlpha(0.f),p0.translated(r*2,0),true));
                g.fillEllipse(Rectangle<float>(r*3,r*3).withCentre(p0));
            }
        }
        if(advanced){
            card(g,at(96,275,282,179),Colour(0xe6162336),aqua,9);
            write(g,"MODULATION  /  ADSR",at(108,278,257,22),font(15),aqua);
        }
        for(size_t i=0;i<definitions.size();++i)if(controls[i].isVisible()){
            const auto b=controls[i].getBounds().toFloat();
            constexpr const char* shortNames[]{"OSC A","OSC B","FM","FILTER","MIX","FX","MOTION","OUT"};
            write(g,i<8?shortNames[i]:definitions[i].name,
                  b.withY(b.getBottom()-2).withHeight(font(13)).expanded(font(8),0),font(10),i<8?ink:Colour(0xffe7f7ff));
        }
    }
private:
    void wave(Graphics& g,Rectangle<float> box,int index,Colour light){
        write(g,index==0?"OSC A":"OSC B",box.withHeight(font(18)),font(12),light);
        write(g,waves[int(p.read(index))],box.withTrimmedTop(box.getHeight()*.73f),font(11),light);
        juce::Path trace;
        for(int j=0;j<80;++j){
            const float s=j/79.f;const auto x=box.getX()+s*box.getWidth();
            const auto y=box.getCentreY()-p.oscillator(index,s*2+phase*.18f)*box.getHeight()*.23f;
            if(j==0)trace.startNewSubPath(x,y);else trace.lineTo(x,y);
        }
        g.setColour(light);g.strokePath(trace,juce::PathStrokeType(1.3f));
    }
    void timerCallback()override{
        const int s=p.skin.load();
        if(s!=displaySkin){displaySkin=s;look.ink=s==0?Colour(0xffd5a155):s==1?Colour(0xff8c9ca3):Colour(0xffe1caa0);resized();}
        skin.setSelectedId(s+1,juce::dontSendNotification);
        presets.setSelectedId(p.preset.load()+1,juce::dontSendNotification);
        const float target=std::clamp(p.energy.load()*5.0f,0.f,1.f);
        heat+=(target-heat)*(target>heat?.40f:.095f);
        if(heat>.003f)phase=std::fmod(phase+.016f+.040f*p.read(6),100.f);
        repaint();
    }
    Processor& p;
    PanelLook look;
    std::array<juce::Image,3> images;
    std::array<juce::Slider,definitions.size()> controls;
    std::array<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>,definitions.size()> attach;
    juce::ComboBox presets,skin;
    juce::TextButton settings{"+"},license{"Licence"};
    int displaySkin=-1;
    bool advanced=false;
    float phase=0,heat=0;
};
juce::AudioProcessorEditor* Processor::createEditor(){return new Editor(*this);}
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter(){return new Processor;}
