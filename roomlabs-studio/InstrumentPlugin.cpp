#include "Interface.h"
#include "Sound.h"
#include "RLLicense.h"
#include <atomic>
#include <complex>

namespace {
using namespace studio;
constexpr bool synth=LAB_DEVICE==2;
struct Def {const char* id;const char* name;float low,high,initial,step;};
#if LAB_DEVICE == 2
constexpr std::array definitions{
 Def{"tone","Tone",0,1,.55f,.001f},Def{"body","Body",0,1,.40f,.001f},Def{"motion","Motion",0,1,.25f,.001f},Def{"space","Space",0,1,.18f,.001f},
 Def{"morph","Morph",0,1,.35f,.001f},Def{"blend","Blend A/B",0,1,.5f,.001f},Def{"mix","Mix",0,1,.75f,.001f},
 Def{"oscA","Osc. A",0,4,1,1},Def{"oscB","Osc. B",0,4,2,1},Def{"attack","Attaque",.002f,2,.012f,.001f},
 Def{"decay","Decay",.02f,3,.28f,.001f},Def{"sustain","Sustain",0,1,.72f,.001f},Def{"release","Release",.01f,4,.43f,.001f},
 Def{"sub","Sub",0,1,.26f,.001f},Def{"noise","Bruit",0,.45f,.025f,.001f},Def{"fm","FM",0,1,.06f,.001f},
 Def{"glide","Glide",0,.5f,0,.001f},Def{"detune","Detune",0,34,7,.1f},Def{"resonance","Résonance",0,.91f,.23f,.001f},
 Def{"modFilter","Env → filtre",0,1,.23f,.001f},Def{"modPitch","LFO → pitch",0,2,.05f,.001f},
 Def{"chorus","Chorus",0,1,.16f,.001f},Def{"delay","Delay",0,1,.14f,.001f},
 Def{"filter","Type de filtre",0,2,0,1},Def{"lfo","Sync LFO",0,2,0,1}
};
#else
constexpr std::array definitions{
 Def{"tone","Tone",0,1,.44f,.001f},Def{"color","Color",0,1,.25f,.001f},Def{"comp","Comp",0,1,.36f,.001f},Def{"space","Space",0,1,.16f,.001f},
 Def{"hpf","HPF",35,450,72,1},Def{"lpf","LPF",3800,22000,19500,1},Def{"deEss","De-Ess",0,1,.28f,.001f},
 Def{"width","Width",0,1.8f,1,.001f},Def{"mix","Mix",0,1,1,.001f},
 Def{"bodyEq","Corps",-6,6,0,.1f},Def{"presence","Présence",-6,8,0,.1f},Def{"air","Air",-6,8,0,.1f},
 Def{"drive","Drive",0,2,0,.001f},Def{"doubler","Double",0,1,.30f,.001f},
 Def{"threshold","Seuil",-48,0,-19,.1f},Def{"ratio","Ratio",1,12,3,.1f},
 Def{"attack","Attaque",.2f,80,12,.1f},Def{"release","Relâchement",20,750,112,1},Def{"makeup","Makeup",-7,7,0,.1f},
 Def{"echo","Delay",0,1,.38f,.001f},Def{"reverb","Reverb",0,1,.52f,.001f},
 Def{"duck","Duck",0,1,.55f,.001f},Def{"delayTime","Temps",40,450,145,1},
 Def{"toneOn","Tone actif",0,1,1,1},Def{"colorOn","Color actif",0,1,1,1},Def{"compOn","Comp actif",0,1,1,1},Def{"spaceOn","Space actif",0,1,1,1}
};
#endif
constexpr std::array synthNames{"Velvet Horizon","Palma Pluck","Sub on Silk","Night Current","Honey Lead","Ivory Keys","Glass Mallet","Blue Dust","Cloud Organ","Amber Pulse","Soft Circuit","Coral Tide"};
constexpr std::array voxNames{"Lead Vocal","Rap","Chant doux","Backs","Ad-libs"};
constexpr std::array oscillatorNames{"Sine","Saw","Pulse","Triangle","Wavetable"};
constexpr std::array moduleNames{"TONE","COLOR","COMP","SPACE"};
struct SoundPreset {float tone,body,motion,space,morph,blend,attack,decay,sustain,release,sub,noise,fm;int a,b;};
constexpr std::array synthPresets{
 SoundPreset{.56f,.44f,.22f,.28f,.48f,.36f,.021f,.43f,.68f,.53f,.24f,.024f,.09f,3,4},
 SoundPreset{.72f,.26f,.33f,.21f,.31f,.58f,.004f,.19f,.12f,.29f,.30f,.035f,.15f,1,3},
 SoundPreset{.31f,.91f,.08f,.04f,.05f,.24f,.008f,.2f,.81f,.15f,.84f,.004f,.04f,0,3},
 SoundPreset{.55f,.39f,.66f,.75f,.64f,.50f,.56f,1.32f,.85f,1.5f,.19f,.075f,.15f,4,2},
 SoundPreset{.61f,.48f,.37f,.29f,.17f,.41f,.024f,.31f,.77f,.41f,.31f,.022f,.11f,3,1},
 SoundPreset{.61f,.62f,.13f,.20f,.22f,.33f,.008f,.39f,.29f,.48f,.35f,.062f,.16f,0,4},
 SoundPreset{.76f,.27f,.46f,.40f,.40f,.69f,.003f,.26f,.19f,.62f,.12f,.038f,.28f,4,0},
 SoundPreset{.41f,.67f,.42f,.42f,.33f,.56f,.085f,.62f,.51f,.40f,.48f,.21f,.12f,2,3},
 SoundPreset{.63f,.73f,.48f,.68f,.51f,.40f,.034f,.32f,.88f,.30f,.28f,.041f,.12f,0,2},
 SoundPreset{.59f,.42f,.71f,.49f,.65f,.35f,.012f,.37f,.34f,.78f,.29f,.031f,.31f,2,4},
 SoundPreset{.74f,.43f,.16f,.34f,.27f,.53f,.015f,.58f,.49f,.41f,.27f,.005f,.18f,1,4},
 SoundPreset{.62f,.53f,.49f,.78f,.67f,.53f,.41f,1.10f,.76f,1.67f,.22f,.052f,.10f,4,3}
};

int indexOf(std::string_view id){
    for(size_t i=0;i<definitions.size();++i)if(definitions[i].id==id)return static_cast<int>(i);
    return -1;
}
juce::AudioProcessorValueTreeState::ParameterLayout layout(){
    juce::AudioProcessorValueTreeState::ParameterLayout p;
    for(const auto& d:definitions){
        const auto id=std::string_view(d.id);
        const auto name=juce::String::fromUTF8(d.name);
        if(id=="oscA"||id=="oscB"){
            juce::StringArray values;for(auto* oscillator:oscillatorNames)values.add(oscillator);
            p.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{d.id,1},name,values,static_cast<int>(d.initial)));
        }else if(d.low==0&&d.high==1&&d.step==1){
            p.add(std::make_unique<juce::AudioParameterBool>(juce::ParameterID{d.id,1},name,d.initial>.5f));
        }else{
            juce::NormalisableRange<float> r{d.low,d.high,d.step};
            if(id=="attack"||id=="release"||id=="hpf"||id=="lpf")r.setSkewForCentre(std::sqrt(d.low*d.high));
            p.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{d.id,1},name,r,d.initial));
        }
    }
    if constexpr(!synth)p.add(std::make_unique<juce::AudioParameterBool>(juce::ParameterID{"bypass",1},"Bypass",false));
    return p;
}

class Processor final:public juce::AudioProcessor {
public:
    Processor():juce::AudioProcessor(buses()),state(*this,nullptr,"RoomLabsStudio",layout()){
        for(size_t i=0;i<values.size();++i)values[i]=state.getRawParameterValue(definitions[i].id);
        if constexpr(!synth)bypass=state.getRawParameterValue("bypass");
        if constexpr(synth)loadPreset(0);
    }
    static BusesProperties buses(){
        auto b=BusesProperties().withOutput("Output",juce::AudioChannelSet::stereo(),true);
        if constexpr(!synth)b=b.withInput("Input",juce::AudioChannelSet::stereo(),true);
        return b;
    }
    const juce::String getName()const override{return JucePlugin_Name;}
    bool acceptsMidi()const override{return synth;}
    bool producesMidi()const override{return false;}
    bool isMidiEffect()const override{return false;}
    double getTailLengthSeconds()const override{return synth?5.0:1.75;}
    bool isBusesLayoutSupported(const BusesLayout& bus)const override{
        const auto output=bus.getMainOutputChannelSet();
        return (output==juce::AudioChannelSet::mono()||output==juce::AudioChannelSet::stereo())&&
           (synth||output==bus.getMainInputChannelSet());
    }
    bool hasEditor()const override{return true;}
    juce::AudioProcessorEditor* createEditor()override;
    juce::AudioProcessorParameter* getBypassParameter()const override{return synth?nullptr:state.getParameter("bypass");}
    int getNumPrograms()override{return 1;}int getCurrentProgram()override{return 0;}
    void setCurrentProgram(int)override{} const juce::String getProgramName(int)override{return "Current";}
    void changeProgramName(int,const juce::String&)override{}
    void prepareToPlay(double newRate,int)override{
        sampleRate.store(static_cast<float>(newRate));engine.prepare(static_cast<float>(newRate));
    }
    void releaseResources()override{}
    void reset()override{engine.reset();}
    void processBlock(juce::AudioBuffer<float>& audio,juce::MidiBuffer& midi)override{
        juce::ScopedNoDenormals guard;
        const int channels=audio.getNumChannels(),count=audio.getNumSamples();
        if(channels<1||count==0)return;
        if constexpr(synth)audio.clear();
        const bool active=license.allowed()&&(synth||bypass->load(std::memory_order_relaxed)<.5f);
        if(!active)return;
        float tempo=120;
        if constexpr(synth)if(auto* head=getPlayHead())if(const auto pos=head->getPosition())
            tempo=std::clamp(static_cast<float>(pos->getBpm().orFallback(120.0)),36.f,300.f);
#if LAB_DEVICE == 2
        engine.configure(toneSettings(),tempo);
#else
        engine.configure(voxSettings());
#endif
        auto iter=midi.begin();
        float in=0,out=0;
        for(int i=0;i<count;++i){
            std::array<float,2> x{};
#if LAB_DEVICE == 2
            while(iter!=midi.end()&&(*iter).samplePosition<=i){
                const auto data=*iter++;
                if(data.numBytes>3)continue;
                const auto m=data.getMessage();const int ch=m.getChannel();
                if(m.isNoteOn())engine.noteOn(m.getNoteNumber(),ch,m.getFloatVelocity());
                else if(m.isNoteOff())engine.noteOff(m.getNoteNumber(),ch);
                else if(m.isSustainPedalOn()||m.isSustainPedalOff())engine.sustain(ch,m.isSustainPedalOn());
                else if(m.isAllNotesOff()||m.isAllSoundOff())engine.allOff(ch,m.isAllSoundOff());
                else if(m.isPitchWheel())engine.bend(ch,(m.getPitchWheelValue()-8192)/8192.f);
                else if(m.isChannelPressure())engine.pressure(ch,m.getChannelPressureValue()/127.f);
            }
            x=engine.tick();
#else
            const std::array dry{audio.getSample(0,i),audio.getSample(channels-1,i)};
            in=std::max({in,std::abs(dry[0]),std::abs(dry[1])});
            x=engine.process(dry);
#endif
            if(channels==1)audio.setSample(0,i,(x[0]+x[1])*.5f);
            else{audio.setSample(0,i,x[0]);audio.setSample(1,i,x[1]);}
            out=std::max({out,std::abs(x[0]),std::abs(x[1])});
            if((scopeSample++&31)==0){
                auto writer=scopeFifo.write(1);
                if(writer.blockSize1)wave[writer.startIndex1]=(x[0]+x[1])*.5f;
                else if(writer.blockSize2)wave[writer.startIndex2]=(x[0]+x[1])*.5f;
            }
        }
        const float decay=std::exp(-count/(sampleRate.load(std::memory_order_relaxed)*.25f));
        input.store(std::max(in,input.load(std::memory_order_relaxed)*decay),std::memory_order_relaxed);
        output.store(std::max(out,output.load(std::memory_order_relaxed)*decay),std::memory_order_relaxed);
        midi.clear();
    }
    void getStateInformation(juce::MemoryBlock& block)override{
        auto tree=state.copyState();tree.setProperty("skin",skin.load(),nullptr);tree.setProperty("orbit",orbit.load(),nullptr);
        tree.setProperty("reduced",reduced.load(),nullptr);tree.setProperty("favorites",favorites.load(),nullptr);
        tree.setProperty("preset",preset.load(),nullptr);
        if(auto xml=tree.createXml())copyXmlToBinary(*xml,block);
    }
    void setStateInformation(const void* data,int n)override{
        if(auto xml=getXmlFromBinary(data,n);xml&&xml->hasTagName(state.state.getType())){
            auto tree=juce::ValueTree::fromXml(*xml);
            skin.store(juce::jlimit(0,1,static_cast<int>(tree.getProperty("skin",0))));
            orbit.store(static_cast<bool>(tree.getProperty("orbit",false)));reduced.store(static_cast<bool>(tree.getProperty("reduced",false)));
            favorites.store(static_cast<int>(tree.getProperty("favorites",0)));preset.store(static_cast<int>(tree.getProperty("preset",0)));
            state.replaceState(tree);
        }
    }
    float read(std::string_view id)const{
        const int i=indexOf(id);return i>=0?values[static_cast<size_t>(i)]->load(std::memory_order_relaxed):0;
    }
    void set(std::string_view id,float value){
        const int i=indexOf(id);if(i<0)return;
        auto* p=state.getParameter(definitions[static_cast<size_t>(i)].id);
        p->beginChangeGesture();p->setValueNotifyingHost(p->convertTo0to1(value));p->endChangeGesture();
    }
    void loadPreset(int selected){
        const int count=synth?static_cast<int>(synthNames.size()):static_cast<int>(voxNames.size());
        if(selected<0||selected>=count)return;
        for(const auto& d:definitions)set(d.id,d.initial);
        if constexpr(synth){
            const auto v=synthPresets[selected];
            set("tone",v.tone);set("body",v.body);set("motion",v.motion);set("space",v.space);set("morph",v.morph);
            set("blend",v.blend);set("attack",v.attack);set("decay",v.decay);set("sustain",v.sustain);set("release",v.release);
            set("sub",v.sub);set("noise",v.noise);set("fm",v.fm);set("oscA",float(v.a));set("oscB",float(v.b));
        }else{
            constexpr float macro[][4]{{.44f,.25f,.36f,.16f},{.58f,.34f,.65f,.10f},{.40f,.11f,.30f,.33f},
                                        {.47f,.31f,.48f,.45f},{.62f,.62f,.49f,.57f}};
            set("tone",macro[selected][0]);set("color",macro[selected][1]);set("comp",macro[selected][2]);set("space",macro[selected][3]);
            if(selected==1){set("hpf",91);set("threshold",-25);}
            if(selected>2){set("width",1.24f);set("hpf",119);}
        }
        preset.store(selected);
    }
    ToneSettings toneSettings()const {
        return {read("tone"),read("body"),read("motion"),read("space"),read("morph"),read("blend"),read("mix"),
             read("attack"),read("decay"),read("sustain"),read("release"),read("sub"),read("noise"),read("fm"),
             read("glide"),read("detune"),read("resonance"),read("modFilter"),read("modPitch"),read("delay"),read("chorus"),
             int(read("oscA")),int(read("oscB")),int(read("lfo")),int(read("filter"))};
    }
    VoxSettings voxSettings()const {
        return {read("tone"),read("color"),read("comp"),read("space"),read("hpf"),read("lpf"),read("deEss"),read("width"),read("mix"),
             read("bodyEq"),read("presence"),read("air"),read("drive"),read("doubler"),read("threshold"),read("ratio"),
             read("attack"),read("release"),read("makeup"),read("echo"),read("reverb"),read("duck"),read("delayTime"),
             read("toneOn")>.5f,read("colorOn")>.5f,read("compOn")>.5f,read("spaceOn")>.5f};
    }
    float displayWave(int shape,float phase)const {
#if LAB_DEVICE == 2
        return engine.displayWave(shape,phase);
#else
        return 0;
#endif
    }
    juce::AudioProcessorValueTreeState state;
    rl::License license;
    std::atomic<float> input{0},output{0},sampleRate{48000};
    std::atomic<int> skin{0},preset{0},favorites{0};
    std::atomic<bool> orbit{false},reduced{false};
    juce::AbstractFifo scopeFifo{2048};
    std::array<float,2048> wave{};
private:
    std::array<std::atomic<float>*,definitions.size()> values{};
    std::atomic<float>* bypass=nullptr;
    std::conditional_t<synth,Synth,Vox> engine;
    unsigned scopeSample=0;
};

class Dial final:public juce::LookAndFeel_V4 {
public:
    Colour ink{0xff61caff},body{0xff141820};
    juce::Image surface;
    void drawRotarySlider(Graphics& g,int x,int y,int w,int h,float pos,float lo,float hi,juce::Slider&)override{
        const float size=std::min(w,h)*.93f;
        const auto center=juce::Point<float>(x+w*.5f,y+h*.5f);
        const auto box=Rectangle<float>(size,size).withCentre(center);
        const auto cap=box.reduced(size*.14f);
        g.setColour(body.darker(.7f));g.fillEllipse(box);
        g.setGradientFill(juce::ColourGradient(body.brighter(.75f),cap.getTopLeft(),body.darker(.45f),cap.getBottomRight(),false));
        g.fillEllipse(cap);
        if(surface.isValid()){
            juce::Path clip;clip.addEllipse(cap);
            const Graphics::ScopedSaveState save(g);g.reduceClipRegion(clip);
            g.drawImage(surface,cap.expanded(size*.07f),juce::RectanglePlacement::centred);
        }
        const float current=juce::jmap(pos,lo,hi);
        juce::Path arc;arc.addCentredArc(center.x,center.y,size*.462f,size*.462f,0,lo,current,true);
        g.setColour(ink);g.strokePath(arc,juce::PathStrokeType(std::max(1.7f,size*.027f)));
        const auto axis=juce::Point<float>(std::sin(current),-std::cos(current));
        const auto start=center+axis*size*.17f,end=center+axis*size*.31f;
        g.setColour(body.getBrightness()>.53f?Colour(0xff171923):Colour(0xfff8efff));
        g.drawLine({start,end},std::max(1.5f,size*.024f));
    }
};

class Editor final:public LabEditor,private juce::Timer {
public:
    explicit Editor(Processor& processor):LabEditor(processor,synth?1000.f/530:860.f/832),p(processor) {
        design(synth?1000:860,synth?530:832);
        for(int i=0;i<2;++i){
            plates[i]=asset("panel",i);dials[i]=asset("dial",i);lamps[i]=asset("lamp",i);
            screws[i]=asset("screw",i);glass[i]=asset("glass",i);
        }
        addAndMakeVisible(presets);addAndMakeVisible(skin);addAndMakeVisible(about);addAndMakeVisible(advanced);addChildComponent(license);
        license.setVisible(RL_LICENSING!=0);license.onClick=[this]{p.license.showPanel(*this);};p.license.start();
        skin.onClick=[this]{p.skin.store(1-p.skin.load());setSkin();};
        advanced.onClick=[this]{showAdvanced=!showAdvanced;resized();repaint();};
        about.onClick=[this]{aboutWindow(JucePlugin_Name);};
        presets.onChange=[this]{const int id=presets.getSelectedId();if(id>0)p.loadPreset(id-1);};
        if constexpr(synth){
            for(auto* c:std::array<juce::Component*,7>{&waveView,&orbitView,&quiet,&previous,&favorite,&search,&favoritesOnly})addAndMakeVisible(*c);
            waveView.onClick=[this]{p.orbit.store(false);};orbitView.onClick=[this]{p.orbit.store(true);};
            quiet.onClick=[this]{p.reduced.store(quiet.getToggleState());};
            previous.onClick=[this]{p.loadPreset((p.preset.load()+static_cast<int>(synthNames.size())-1)%static_cast<int>(synthNames.size()));};
            favorite.onClick=[this]{p.favorites.fetch_xor(1<<p.preset.load());fillPresets();};
            search.setTextToShowWhenEmpty("Recherche",Colour(0xffa3acc2));search.onTextChange=[this]{fillPresets();};
            favoritesOnly.onClick=[this]{fillPresets();};
        }else{
            addAndMakeVisible(undo);addAndMakeVisible(bypass);
            bypassLink=std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(p.state,"bypass",bypass);
            undo.onClick=[this]{p.loadPreset(p.preset.load());};
            for(size_t i=0;i<modules.size();++i){
                modules[i].setButtonText(moduleNames[i]);modules[i].onClick=[this,i]{selected=static_cast<int>(i);showAdvanced=true;resized();repaint();};
                addAndMakeVisible(modules[i]);
            }
            addChildComponent(moduleBypass);
            moduleBypass.onClick=[this]{constexpr const char* ids[]{"toneOn","colorOn","compOn","spaceOn"};const auto id=ids[selected];p.set(id,p.read(id)>.5f?0:1);};
        }
        for(size_t i=0;i<definitions.size();++i){
            const auto& d=definitions[i];auto& dial=sliders[i];dial.setName(juce::String::fromUTF8(d.name));
            dial.setTitle(dial.getName());dial.setTooltip(dial.getName());
            dial.setSliderStyle(std::string_view(d.id)=="morph"?juce::Slider::LinearVertical:juce::Slider::RotaryVerticalDrag);
            dial.setTextBoxStyle(juce::Slider::NoTextBox,false,0,0);dial.setPopupDisplayEnabled(true,true,this);
            dial.setLookAndFeel(&look);addChildComponent(dial);
            links[i]=std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(p.state,d.id,dial);
            dial.setDoubleClickReturnValue(true,d.initial);
        }
        fillPresets();setSkin();startSize();refresh();updateTimer();
    }
    ~Editor()override{
        stopTimer();p.license.closePanel();for(auto& dial:sliders)dial.setLookAndFeel(nullptr);
    }
    void resized()override{
        for(auto& d:sliders)d.setVisible(false);
        if constexpr(synth){
            place(previous,240,15,28,31);place(presets,272,15,174,31);place(search,450,15,98,31);
            place(favorite,552,15,28,31);place(favoritesOnly,584,15,84,31);place(about,672,15,30,31);
            place(skin,17,489,76,25);place(license,101,489,68,25);place(advanced,181,489,111,25);place(quiet,311,489,136,25);
            place(waveView,765,66,79,28);place(orbitView,848,66,77,28);
            mount("morph",28,117,43,199);mount("blend",506,319,56,51);mount("mix",912,322,52,55);
            const char* ids[]{"tone","body","motion","space"};
            for(int i=0;i<4;++i)mount(ids[i],327+i*137,399,75,73);
            if(showAdvanced)for(size_t i=7;i<definitions.size();++i){
                const int n=static_cast<int>(i-7);
                mount(definitions[i].id,111+(n%9)*89,113+(n/9)*91,54,51);
            }
        }else{
            place(presets,501,24,202,36);place(undo,709,24,78,36);place(about,795,24,36,36);
            for(int i=0;i<4;++i)place(modules[static_cast<size_t>(i)],128+i*151,89,139,53);
            place(advanced,31,718,146,52);place(skin,27,788,70,25);place(license,104,788,70,25);place(bypass,188,787,91,27);
            const char* ids[]{"tone","color","comp","space"};
            for(int i=0;i<4;++i)mount(ids[i],106+i*183,542,115,112);
            const char* lower[]{"hpf","lpf","deEss","width","mix"};
            for(int i=0;i<5;++i)mount(lower[i],216+i*124,715,48,48);
            moduleBypass.setVisible(showAdvanced);
            if(showAdvanced){
                constexpr int begin[]{9,12,14,19},end[]{12,14,19,23};
                for(int i=begin[selected];i<end[selected];++i)mount(definitions[i].id,179+(i-begin[selected])*104,286,69,67);
                place(moduleBypass,320,389,216,39);
            }
        }
    }
    void paint(Graphics& g)override{
        const auto t=colors(p.skin.load(),!synth,synth);
        g.fillAll(t.background);
        if(const auto& plate=plates[p.skin.load()];plate.isValid())
            g.drawImage(plate,getLocalBounds().toFloat(),juce::RectanglePlacement::stretchToFit);
        if constexpr(synth)drawSynth(g,t);else drawVox(g,t);
        for(size_t i=0;i<definitions.size();++i)if(sliders[i].isVisible()){
            const auto b=sliders[i].getBounds().toFloat();
            const auto& d=definitions[i];
            write(g,juce::String::fromUTF8(d.name),b.withY(b.getBottom()-2).withHeight(font(15)).expanded(font(10),0),font(13),t.ink);
            if((synth&&i>=7)||(!synth&&i>=9)){
                juce::String value;
                const auto id=std::string_view(d.id);
                if(id=="oscA"||id=="oscB")value=oscillatorNames[juce::jlimit(0,4,int(p.read(d.id)))];
                else value=juce::String(p.read(d.id),d.step>=1?0:2);
                write(g,value,b.withY(b.getBottom()+font(12)).withHeight(font(14)),font(12),t.primary);
            }
        }
    }
private:
    void mount(std::string_view id,float x,float y,float w,float h){
        auto& control=sliders[static_cast<size_t>(indexOf(id))];control.setVisible(true);place(control,x,y,w,h);
    }
    void setSkin(){
        currentSkin=p.skin.load();
        const auto t=colors(currentSkin,!synth,synth);
        look.ink=t.primary;look.body=currentSkin==0?Colour(0xff262933):Colour(0xffdfd4c6);
        look.surface=dials[currentSkin];
        for(auto* tb:std::array<juce::ToggleButton*,3>{&favoritesOnly,&quiet,&bypass}){
            tb->setColour(juce::ToggleButton::textColourId,t.ink);
            tb->setColour(juce::ToggleButton::tickColourId,t.ink);
            tb->setColour(juce::ToggleButton::tickDisabledColourId,t.ink.withAlpha(0.45f));
        }
        repaint();
    }
    void fillPresets(){
        presets.clear(juce::dontSendNotification);
        const auto query=search.getText();
        const int count=synth?static_cast<int>(synthNames.size()):static_cast<int>(voxNames.size());
        for(int i=0;i<count;++i){
            const juce::String name=synth?synthNames[i]:voxNames[i];
            if(query.isNotEmpty()&&!name.containsIgnoreCase(query))continue;
            if(favoritesOnly.getToggleState()&&!(p.favorites.load()&(1<<i)))continue;
            presets.addItem(name,i+1);
        }
        presets.setSelectedId(p.preset.load()+1,juce::dontSendNotification);
    }
    void drawSynth(Graphics& g,const Palette& t){
        write(g,"LaMojance",at(23,8,210,45),font(32),t.ink,juce::Justification::centredLeft);
        write(g,u("SYNTHÉTISEUR HYBRIDE"),at(24,49,215,18),font(12),t.ink,juce::Justification::centredLeft);
        logo(g,at(754,12,228,36),t.ink);
        const auto view=at(98,69,872,247);
        card(g,view,p.skin.load()==1?Colour(0xffefe7dc):t.glass,t.line);
        if(showAdvanced)return;
        const auto config=p.toneSettings();
        if(p.orbit.load()){
            const auto center=view.getCentre();
            for(int j=0;j<3;++j){
                const float speed=.20f+config.motion*.38f;
                const float angle=phase*(speed+.13f*j)+j*2*soundPi/3;
                const auto c=center+juce::Point<float>(std::cos(angle)*view.getWidth()*.29f,std::sin(angle)*view.getHeight()*.25f);
                const auto orbit=Rectangle<float>(view.getWidth()*.62f,view.getHeight()*(.40f+j*.14f)).withCentre(center);
                const auto tint=j==0?t.primary:j==1?t.secondary:Colour(0xfff1b147);
                g.setColour(tint.withAlpha(.44f));g.drawEllipse(orbit,1);
                const float r=font(7+5*config.motion+j*2)+p.output.load()*font(25);
                g.setGradientFill(juce::ColourGradient(tint.brighter(.6f),c,tint.withAlpha(0.f),c.translated(r*1.6f,0),true));
                g.fillEllipse(Rectangle<float>(r*3.2f,r*3.2f).withCentre(c));
                g.setColour(tint);g.fillEllipse(Rectangle<float>(r,r).withCentre(c));
                write(g,juce::String::charToString(juce::juce_wchar('A'+j)),{c.x+r,c.y-r,24,18},font(14),t.ink);
            }
        }else{
            for(int j=0;j<32;++j){
                const float t0=j/31.f;
                juce::Path curve;
                for(int i=0;i<=150;++i){
                    const float x=i/150.f;
                    const float pa=x*1.28f+t0*.55f+phase*.040f,pb=x*1.56f+t0*.39f-phase*.035f;
                    const float a=.12f*p.displayWave(config.a,pa)+.88f*std::sin(2*soundPi*pa);
                    const float b=.12f*p.displayWave(config.b,pb)+.88f*std::sin(2*soundPi*pb);
                    const float v=std::lerp(a,b,std::clamp(x*.64f+config.blend*.39f,0.f,1.f));
                    const float y=view.getCentreY()+v*view.getHeight()*(.21f+t0*.07f)*(std::sin(soundPi*x)*.6f+.4f);
                    const float xp=view.getX()+x*view.getWidth();
                    if(i==0)curve.startNewSubPath(xp,y);else curve.lineTo(xp,y);
                }
                g.setColour(t.secondary.interpolatedWith(t.primary,t0).withAlpha(.45f));g.strokePath(curve,juce::PathStrokeType(1));
            }
        }
        drawOscillator(g,at(280,328,202,60),config.a,t.secondary);
        drawOscillator(g,at(629,328,227,60),config.b,t.primary);
    }
    void drawOscillator(Graphics& g,Rectangle<float> r,int oscillator,Colour tint){
        card(g,r,tint.withAlpha(.10f),tint.withAlpha(.65f),4);
        juce::Path line;
        for(int j=0;j<=81;++j){
            const float t=j/81.0f,x=r.getX()+r.getWidth()*t,y=r.getCentreY()+p.displayWave(oscillator,t*2)*r.getHeight()*.36f;
            if(j==0)line.startNewSubPath(x,y);else line.lineTo(x,y);
        }
        g.setColour(tint);g.strokePath(line,juce::PathStrokeType(1.4f));
    }
    void drawVox(Graphics& g,const Palette& t){
        write(g,"THE VOX",at(32,16,283,50),font(38),t.ink,juce::Justification::centredLeft);
        logo(g,at(320,16,162,34),t.ink);
        const auto graph=at(118,166,624,354);
        card(g,graph,t.glass,t.primary.withAlpha(.45f));
        const auto skinIndex=p.skin.load();
        if(glass[skinIndex].isValid())g.drawImage(glass[skinIndex],graph,juce::RectanglePlacement::stretchToFit);
        for(int x:{6,814})for(int y:{157,542})if(lamps[skinIndex].isValid()){
            const auto r=at(x,y,42,38);
            g.drawImage(lamps[skinIndex],r,juce::RectanglePlacement::centred);
            const float heat=std::clamp(p.output.load(),0.f,1.f);
            if(heat>.02f){
                g.setGradientFill(juce::ColourGradient(t.primary.withAlpha(heat*.54f),r.getCentre(),t.primary.withAlpha(0.f),r.getTopLeft(),true));
                g.fillEllipse(r.expanded(font(8)));
            }
        }
        for(int x:{14,827})for(int y:{13,798})if(screws[skinIndex].isValid())
            g.drawImage(screws[skinIndex],at(x,y,18,18),juce::RectanglePlacement::centred);
        meter(g,at(44,176,53,332),p.input.load(),"IN",t);
        meter(g,at(763,176,53,332),p.output.load(),"OUT",t);
        if(showAdvanced){
            write(g,moduleNames[selected],at(155,180,554,61),font(34),t.primary);
            return;
        }
        const auto body=graph.reduced(font(16));
        g.setColour(t.line);
        for(int n=1;n<9;++n)g.drawVerticalLine(int(body.getX()+body.getWidth()*n/9),body.getY(),body.getBottom());
        for(int n=1;n<6;++n)g.drawHorizontalLine(int(body.getY()+body.getHeight()*n/6),body.getX(),body.getRight());
        if(p.skin.load()==1){
            const auto cfg=p.voxSettings();
            const float sr=std::max(44100.f,p.sampleRate.load());
            using toon::Filter;
            const std::array filters{toon::makeFilter(Filter::highpass,sr,cfg.hpf,.707f),toon::makeFilter(Filter::lowpass,sr,cfg.lpf,.707f),
                toon::makeFilter(Filter::lowShelf,sr,260,.75f,cfg.toneOn?cfg.body+(cfg.tone-.5f)*3.2f:0),
                toon::makeFilter(Filter::peak,sr,2900,.88f,cfg.toneOn?cfg.presence+(cfg.tone-.38f)*4.5f:0),
                toon::makeFilter(Filter::highShelf,sr,8400,.7f,cfg.toneOn?cfg.air+(cfg.tone-.4f)*3.6f:0)};
            juce::Path response;
            for(int i=0;i<=130;++i) {
                const float x=i/130.f,f=20*std::pow(1000.f,x);
                const auto z=std::polar(1.f,-2*toon::pi*f/sr);
                float d=0;
                for(const auto a:filters)d+=toon::toDb(std::abs((a.b0+a.b1*z+a.b2*z*z)/(1.f+a.a1*z+a.a2*z*z)));
                const float y=body.getY()+body.getHeight()*(.31f-std::clamp(d,-22.f,14.f)/58);
                if(i==0)response.startNewSubPath(body.getX(),y);else response.lineTo(body.getX()+x*body.getWidth(),y);
            }
            g.setColour(t.primary.brighter(.7f));g.strokePath(response,juce::PathStrokeType(2));
            for(float f:{20,100,1000,10000})
                write(g,f<1000?juce::String(f,0):juce::String(f/1000,0)+"k",
                    {body.getX()+std::log(f/20)/std::log(1000.f)*body.getWidth(),body.getBottom()-14,34,14},font(12),Colour(0xffa0bdd7));
        }else{
            const auto center=body.getCentre();
            const auto radius=body.getHeight()*.40f;
            for(int i=0;i<4;++i){
                const float s=radius*(.50f+i*.17f);
                g.setColour(t.primary.withAlpha(.27f+i*.12f));g.drawEllipse(Rectangle<float>(s*2,s*2).withCentre(center),1.2f);
            }
            drawScope(g,body.withSizeKeepingCentre(body.getWidth()*.69f,body.getHeight()*.65f),t.primary,2.4f);
        }
        drawScope(g,body.withTrimmedTop(body.getHeight()*.64f),t.secondary,1.5f);
    }
    void drawScope(Graphics& g,Rectangle<float> rect,Colour tint,float width){
        juce::Path osc;
        for(size_t i=0;i<trace.size();++i){
            const float x=rect.getX()+rect.getWidth()*i/(trace.size()-1);
            const float y=rect.getCentreY()-trace[(cursor+i)%trace.size()]*rect.getHeight()*.48f;
            if(i==0)osc.startNewSubPath(x,y);else osc.lineTo(x,y);
        }
        g.setColour(tint);g.strokePath(osc,juce::PathStrokeType(width));
    }
    void meter(Graphics& g,Rectangle<float> r,float peak,const char* label,const Palette& t){
        card(g,r,t.glass,t.line,6);
        write(g,label,r.withHeight(font(23)),font(12),Colour(0xffeef3ff));
        const auto bar=r.reduced(font(10),font(8)).withTrimmedTop(font(21));
        const float n=juce::jlimit(0.f,1.f,(toon::toDb(peak)+48)/48);
        for(int i=0;i<25;++i){
            const auto color=i>21?t.primary.interpolatedWith(Colour(0xfff25e32),.75f):t.secondary;
            g.setColour(color.withAlpha(i<25*n?.98f:.21f));
            const float step=bar.getHeight()/25;
            g.fillRect(bar.getX(),bar.getBottom()-(i+1)*step,bar.getWidth(),step*.65f);
        }
    }
    void visibilityChanged()override{updateTimer();}
    void parentHierarchyChanged()override{updateTimer();}
    void updateTimer(){if(isShowing())startTimerHz(25);else stopTimer();}
    void timerCallback()override{
        if(!isShowing())return;
        refresh();
    }
    void refresh(){
        if(p.skin.load()!=currentSkin)setSkin();
        if constexpr(synth){
            waveView.setToggleState(!p.orbit.load(),juce::dontSendNotification);orbitView.setToggleState(p.orbit.load(),juce::dontSendNotification);
            quiet.setToggleState(p.reduced.load(),juce::dontSendNotification);
            if(!p.reduced.load()&&p.output.load()>.0004f)phase+=.09f;
            favorite.setButtonText(p.favorites.load()&(1<<p.preset.load())?u("★"):u("☆"));
        }else{
            constexpr const char* ids[]{"toneOn","colorOn","compOn","spaceOn"};
            for(int i=0;i<4;++i)modules[i].setToggleState(i==selected&&showAdvanced,juce::dontSendNotification);
            moduleBypass.setButtonText(p.read(ids[selected])>.5f?"Module actif":u("Module désactivé"));
        }
        const auto amount=p.scopeFifo.getNumReady();
        if(amount>0){
            auto read=p.scopeFifo.read(amount);
            for(int i=0;i<read.blockSize1;++i){trace[cursor]=p.wave[i+read.startIndex1];cursor=(cursor+1)%trace.size();}
            for(int i=0;i<read.blockSize2;++i){trace[cursor]=p.wave[i+read.startIndex2];cursor=(cursor+1)%trace.size();}
        }
        repaint();
    }
    Processor& p;
    Dial look;
    std::array<juce::Image,2> plates,dials,lamps,screws,glass;
    std::array<juce::Slider,definitions.size()> sliders;
    std::array<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>,definitions.size()> links;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> bypassLink;
    std::array<juce::TextButton,4> modules;
    juce::ComboBox presets;
    juce::TextEditor search;
    juce::ToggleButton favoritesOnly{"Favoris"},quiet{u("Mouvement réduit")},bypass{"Bypass"};
    juce::TextButton skin{"Skin"},advanced{"Advanced"},about{"i"},license{"Licence"},undo{"Reset"},
      waveView{"WAVE"},orbitView{"ORBIT"},favorite{u("☆")},previous{"<"},moduleBypass{"Module actif"};
    std::array<float,256> trace{};
    size_t cursor=0;
    int currentSkin=-1,selected=0;
    float phase=0;
    bool showAdvanced=false;
};
juce::AudioProcessorEditor* Processor::createEditor(){return new Editor(*this);}
}
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter(){return new Processor;}
