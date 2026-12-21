#include "../roomlabs-studio/Interface.h"
#include "../common/brand/RoomLabsBadge.h"
#include "Engine.h"
#include "RLLicense.h"

namespace {
using namespace studio;
using spaghetti::Patch;
constexpr std::array familyNames{"Bolognese","Carbonara","Pesto","Arrabbiata","Funghi","Tartufo","Salmone","Frutti"};
constexpr std::array sourceNames{"Voix","OSC A","OSC B","LFO 1","ENV 2","Vélocité"};
constexpr std::array destinationNames{"Sortie","Entrée filtre","Entrée VCA","Cutoff","Gain VCA","Macro"};
constexpr std::array portY{188,240,296,350,405,438};
constexpr unsigned long long defaultRoute=1ull<<1;
struct Preset{juce::String name;Patch patch;};

const std::array<Preset,160>& bank(){
    static const auto data=[]{
        std::array<Preset,160> result{};
        const auto json=juce::JSON::parse(juce::String::fromUTF8(BinaryData::Presets_json,BinaryData::Presets_jsonSize));
        const auto* rows=json.getArray();
        if(rows==nullptr)return result;
        for(int i=0;i<std::min(160,rows->size());++i){
            const auto v=rows->getReference(i);
            auto& row=result[i];
            row.name=v["id"].toString()+"  "+v["nom"].toString();
            auto& patch=row.patch;
            patch.family=i/20;
            patch.attack=float(v["attaque_ms"])*.001f;patch.decay=float(v["decay_ms"])*.001f;
            patch.sustain=float(v["sustain_pct"])*.01f;patch.release=float(v["release_ms"])*.001f;
            patch.cutoff=float(v["cutoff_Hz"]);patch.macro=float(v["macro_pct"])*.01f;
            patch.division=juce::jlimit(2,32,v["division"].toString().fromLastOccurrenceOf("/",false,false).getIntValue());
            const int steps=v["pas"].toString().getIntValue();
            patch.steps=steps>0?juce::jlimit(1,32,steps):16;
            const int gate=v["gate_pct"].toString().getIntValue();
            patch.gate=gate>0?juce::jlimit(1,100,gate):70;
            const auto pattern=v["motif"].toString().retainCharacters("01");
            if(pattern.isNotEmpty()){
                patch.pattern=0;
                for(int k=0;k<std::min(pattern.length(),32);++k)if(pattern[k]=='1')patch.pattern|=1u<<k;
            }
        }
        for(const auto [target,source]:std::array<std::pair<int,int>,4>{{{156,20},{157,40},{158,80},{159,121}}}){
            auto& to=result[target].patch;
            const auto& from=result[source].patch;
            to.source=from.family;
            to.attack=from.attack;to.decay=from.decay;to.sustain=from.sustain;to.release=from.release;
        }
        return result;
    }();
    return data;
}

class Processor final:public juce::AudioProcessor {
public:
    Processor():juce::AudioProcessor(BusesProperties().withOutput("Output",juce::AudioChannelSet::stereo(),true)),
      state(*this,nullptr,"Spaghetti7",layout()) {bank();}
    static juce::AudioProcessorValueTreeState::ParameterLayout layout(){
        juce::AudioProcessorValueTreeState::ParameterLayout result;
        juce::StringArray names;
        for(const auto& item:bank())names.add(item.name);
        result.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{"program",1},"Program",names,0));
        result.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{"level",1},"Output",0.f,1.f,.78f));
        result.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{"macro",1},"Al Dente",0.f,1.f,.15f));
        return result;
    }
    const juce::String getName()const override{return JucePlugin_Name;}
    bool acceptsMidi()const override{return true;}
    bool producesMidi()const override{return false;}
    bool isMidiEffect()const override{return false;}
    bool hasEditor()const override{return true;}
    double getTailLengthSeconds()const override{return 6;}
    bool isBusesLayoutSupported(const BusesLayout& bus)const override{
        const auto s=bus.getMainOutputChannelSet();
        return s==juce::AudioChannelSet::mono()||s==juce::AudioChannelSet::stereo();
    }
    int getNumPrograms()override{return 160;}
    int getCurrentProgram()override{return int(program->load());}
    const juce::String getProgramName(int i)override{return bank()[juce::jlimit(0,159,i)].name;}
    void changeProgramName(int,const juce::String&)override{}
    void setCurrentProgram(int i)override{
        i=juce::jlimit(0,159,i);
        auto* m=state.getParameter("macro");
        auto* p=state.getParameter("program");
        m->setValueNotifyingHost(m->convertTo0to1(bank()[i].patch.macro));
        p->setValueNotifyingHost(p->convertTo0to1(float(i)));
    }
    void prepareToPlay(double rate,int)override{sampleRate=float(rate);engine.prepare(sampleRate);wasPlaying=false;clock=0;}
    void releaseResources()override{reset();}
    void reset()override{engine.reset();wasPlaying=false;clock=0;}
    void processBlock(juce::AudioBuffer<float>& out,juce::MidiBuffer& midi)override{
        juce::ScopedNoDenormals noDenormals;
        out.clear();
        if(out.getNumChannels()==0||!license.allowed())return;
        auto patch=bank()[getCurrentProgram()].patch;
        patch.macro=macro->load();
        double tempo=120;
        if(stopVoices.exchange(false,std::memory_order_relaxed))engine.releaseAll(true);
        if(auto* host=getPlayHead())if(const auto pos=host->getPosition()){
            tempo=juce::jlimit(36.,300.,pos->getBpm().orFallback(120.));
            const bool playing=pos->getIsPlaying();
            if(wasPlaying&&!playing)engine.releaseAll(false);
            if(playing)clock=pos->getPpqPosition().orFallback(clock);
            wasPlaying=playing;
        }
        if(clock<0)clock=0;
        const auto edges=connections.load();
        engine.configure(patch,float(tempo),float(clock),edges!=0,edges!=0,level->load(),edges);
        auto event=midi.begin();
        float amplitude=0;
        for(int i=0;i<out.getNumSamples();++i){
            while(event!=midi.end()&&(*event).samplePosition<=i){
                const auto data=*event++;
                if(data.numBytes>3)continue;
                const auto m=data.getMessage();
                const int ch=m.getChannel();
                if(m.isNoteOn())engine.noteOn(m.getNoteNumber(),ch,m.getFloatVelocity());
                else if(m.isNoteOff())engine.noteOff(m.getNoteNumber(),ch);
                else if(m.isSustainPedalOn()||m.isSustainPedalOff())engine.sustain(ch,m.isSustainPedalOn());
                else if(m.isAllNotesOff()||m.isAllSoundOff())engine.allOff(ch,m.isAllSoundOff());
                else if(m.isController()&&m.getControllerNumber()==121)engine.resetControllers(ch);
                else if(m.isPitchWheel())engine.bend(ch,(m.getPitchWheelValue()-8192)/8192.f);
            }
            const auto audio=engine.tick();
            if(out.getNumChannels()==1)out.setSample(0,i,(audio[0]+audio[1])*.5f);
            else{out.setSample(0,i,audio[0]);out.setSample(1,i,audio[1]);}
            amplitude=std::max({amplitude,std::abs(audio[0]),std::abs(audio[1])});
        }
        meter.store(amplitude,std::memory_order_relaxed);
        clock+=tempo*out.getNumSamples()/(60.*sampleRate);
        midi.clear();
    }
    void getStateInformation(juce::MemoryBlock& block)override{
        auto snapshot=state.copyState();
        snapshot.setProperty("connections",juce::String(juce::int64(connections.load())),nullptr);
        if(const auto xml=snapshot.createXml())copyXmlToBinary(*xml,block);
    }
    void setStateInformation(const void* data,int size)override{
        if(auto xml=getXmlFromBinary(data,size);xml&&xml->hasTagName(state.state.getType())){
            auto snapshot=juce::ValueTree::fromXml(*xml);
            connections.store(static_cast<unsigned long long>(snapshot.getProperty("connections","2").toString().getLargeIntValue())&0xfffffffffull);
            state.replaceState(snapshot);
        }
    }
    juce::AudioProcessorEditor* createEditor()override;
    juce::AudioProcessorValueTreeState state;
    std::atomic<unsigned long long> connections{defaultRoute};
    std::atomic<float> meter{};
    std::atomic<bool> stopVoices{false};
private:
    std::atomic<float>* program=state.getRawParameterValue("program");
    std::atomic<float>* macro=state.getRawParameterValue("macro");
    std::atomic<float>* level=state.getRawParameterValue("level");
    spaghetti::Engine engine;
    rl::License license;
    double clock=0;
    bool wasPlaying=false;
    float sampleRate=48000;
};

class SpriteButton final : public juce::Button {
public:
    explicit SpriteButton(juce::String title={}):juce::Button(title),caption(std::move(title)){}
    void setSprites(juce::Image rest,juce::Image active,Colour inkColour){
        offImg=std::move(rest);onImg=std::move(active);ink=inkColour;repaint();
    }
    void setToggleVisual(bool v){toggled=v;repaint();}
    void paintButton(Graphics& g,bool hover,bool down)override{
        g.setImageResamplingQuality(Graphics::highResamplingQuality);
        const bool lit=down||hover||toggled;
        const auto& img=(lit&&onImg.isValid())?onImg:offImg;
        const auto b=getLocalBounds().toFloat();
        if(caption.isEmpty()){
            if(img.isValid())g.drawImage(img,b.reduced(1.f),juce::RectanglePlacement::centred);
            return;
        }
        g.setColour(lit?Colour(0xee3b2516):Colour(0xdd20150e));
        g.fillRoundedRectangle(b,6.f);
        g.setColour(lit?ink:ink.withAlpha(.58f));
        g.drawRoundedRectangle(b.reduced(.5f),6.f,1.2f);
        const float iconSize=std::min(b.getHeight()-6.f,24.f);
        if(img.isValid())g.drawImage(img,{b.getX()+7.f,b.getCentreY()-iconSize*.5f,iconSize,iconSize},juce::RectanglePlacement::centred);
        g.setColour(lit?Colour(0xfffff2d4):ink);
        g.setFont(juce::Font(juce::FontOptions(std::max(12.f,b.getHeight()*.42f),juce::Font::bold)));
        g.drawFittedText(caption,{int(b.getX()+iconSize+10),int(b.getY()),int(b.getWidth()-iconSize-14),int(b.getHeight())},
                         juce::Justification::centredLeft,1);
    }
private:
    juce::Image offImg,onImg;
    juce::String caption;
    Colour ink{0xffffd78d};
    bool toggled=false;
};

class SpaghettiLook final : public juce::LookAndFeel_V4 {
public:
    juce::Image base,needle;
    void drawRotarySlider(Graphics& g,int x,int y,int w,int h,float pos,float lo,float hi,juce::Slider& slider) override {
        if(!base.isValid()&&!needle.isValid()){juce::LookAndFeel_V4::drawRotarySlider(g,x,y,w,h,pos,lo,hi,slider);return;}
        const auto bounds=Rectangle<float>(float(x),float(y),float(w),float(h));
        const auto centre=bounds.getCentre();
        const float side=std::min(bounds.getWidth(),bounds.getHeight());
        g.setImageResamplingQuality(Graphics::highResamplingQuality);
        if(base.isValid()){
            const auto dialRect=Rectangle<float>(side,side).withCentre(centre);
            g.drawImage(base,dialRect,juce::RectanglePlacement::stretchToFit);
        }
        if(needle.isValid()){
            const float angle=juce::jmap(pos,lo,hi)-juce::MathConstants<float>::twoPi;
            g.drawImageTransformed(needle,juce::AffineTransform::translation(-needle.getWidth()*.5f,-needle.getHeight()*.5f)
                                   .scaled(side/needle.getWidth(),side/needle.getHeight())
                                   .rotated(angle)
                                   .translated(centre.x,centre.y));
        }
    }
};

class Editor final:public LabEditor,private juce::Timer {
public:
    explicit Editor(Processor& processor):LabEditor(processor,2),p(processor){
        design(1200,600);
        setOpaque(true);
        setResizeLimits(640,320,1920,960);
        frame=studio::image("Cadre.png"); chrome=studio::image("Cadre_Chrome.png");
        tabletop=studio::image("Table_Noyer.png"); dish=studio::image("Assiette_Ceramique.png");
        header=studio::image("Bandeau.png"); armor=studio::image("Armature.png");
        screen=studio::image("Ecran.png"); plug=studio::image("Fiche.png");
        fork=studio::image("Fourchette.png"); spoon=studio::image("Cuillere.png");
        help.setSprites(studio::image("Info_0.png"),studio::image("Info_1.png"),gold);
        repair.setSprites(studio::image("Check_0.png"),studio::image("Check_1.png"),gold);
        undo.setSprites(studio::image("Undo_0.png"),studio::image("Undo_1.png"),gold);
        stop.setSprites(studio::image("Stop_0.png"),studio::image("Stop_1.png"),gold);
        prevPreset.setSprites(studio::image("Prev_0.png"),studio::image("Prev_1.png"),gold);
        nextPreset.setSprites(studio::image("Next_0.png"),studio::image("Next_1.png"),gold);
        prevFamily.setSprites(studio::image("Prev_0.png"),studio::image("Prev_1.png"),gold);
        nextFamily.setSprites(studio::image("Next_0.png"),studio::image("Next_1.png"),gold);
        for(int i=0;i<8;++i)family.addItem(familyNames[i],i+1);
        for(int i=0;i<160;++i)presets.addItem(p.getProgramName(i),i+1);
        family.onChange=[this]{p.setCurrentProgram(family.getSelectedItemIndex()*20);};
        presets.onChange=[this]{p.setCurrentProgram(presets.getSelectedItemIndex());};
        prevPreset.onClick=[this]{const int n=p.getCurrentProgram();p.setCurrentProgram((n+159)%160);};
        nextPreset.onClick=[this]{const int n=p.getCurrentProgram();p.setCurrentProgram((n+1)%160);};
        prevFamily.onClick=[this]{const int f=(p.getCurrentProgram()/20+7)%8;p.setCurrentProgram(f*20);};
        nextFamily.onClick=[this]{const int f=(p.getCurrentProgram()/20+1)%8;p.setCurrentProgram(f*20);};
        repair.onClick=[this]{previous=p.connections.exchange(defaultRoute|p.connections.load());};
        undo.onClick=[this]{previous=p.connections.exchange(previous);};
        stop.onClick=[this]{p.stopVoices.store(true,std::memory_order_relaxed);};
        stop.setTooltip(u("Couper les notes en cours"));
        help.setTooltip(u("Aide câblage"));
        help.onClick=[this]{showHelp=!showHelp;help.setToggleVisual(showHelp);repaint();};
        for(auto* c:std::array<juce::Component*,12>{&family,&presets,&prevPreset,&nextPreset,&prevFamily,&nextFamily,&repair,&undo,&help,&macro,&level,&stop})
            addAndMakeVisible(c);
        macro.setLookAndFeel(&macroLook);
        level.setLookAndFeel(&levelLook);
        for(auto* dial:{&macro,&level}){
            dial->setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
            dial->setTextBoxStyle(juce::Slider::TextBoxBelow,false,76,18);
            dial->setColour(juce::Slider::textBoxBackgroundColourId,Colour(0xdd120c09));
            dial->setColour(juce::Slider::textBoxOutlineColourId,Colour(0xff8c6637));
            dial->setColour(juce::Slider::textBoxTextColourId,Colour(0xffffe5b4));
        }
        for(auto* menu:{&family,&presets}){
            menu->setColour(juce::ComboBox::backgroundColourId,Colour(0xff231710));
            menu->setColour(juce::ComboBox::outlineColourId,Colour(0xff8c6637));
            menu->setColour(juce::ComboBox::textColourId,Colour(0xffffe5b4));
            menu->setColour(juce::ComboBox::arrowColourId,gold);
        }
        macroBinding=std::make_unique<Attachment>(p.state,"macro",macro);
        levelBinding=std::make_unique<Attachment>(p.state,"level",level);
        startSize();
        timerCallback();
        updateTimer();
    }
    ~Editor()override{stopTimer();macro.setLookAndFeel(nullptr);level.setLookAndFeel(nullptr);}
    void resized()override{
        place(help,282,16,30,30);
        place(prevPreset,322,16,28,30);place(presets,354,16,276,30);place(nextPreset,634,16,28,30);
        place(prevFamily,676,16,28,30);place(family,708,16,196,30);place(nextFamily,908,16,28,30);
        place(repair,368,514,138,34);place(undo,531,514,138,34);place(stop,694,514,138,34);
        place(macro,260,382,96,79);place(level,844,382,96,79);
    }
    void paint(Graphics& g)override{
        g.fillAll(Colour(0xff140f0c));
        g.setImageResamplingQuality(Graphics::highResamplingQuality);
        drawArt(g,tabletop,at(10,56,1180,534));
        const auto bowl=at(451,106,298,298);
        drawArt(g,dish,bowl);
        if(backdrop.isValid()){
            const Graphics::ScopedSaveState save(g);
            const auto inner=bowl.reduced(font(38.f));
            juce::Path mask;mask.addEllipse(inner);
            g.reduceClipRegion(mask);
            const auto center=inner.getCentre();
            g.addTransform(juce::AffineTransform::rotation(std::sin(phase)*smoothed*.11f,center.x,center.y));
            g.drawImage(backdrop,inner.expanded(font(18.f)),juce::RectanglePlacement::fillDestination);
        }
        drawArt(g,header,at(12,8,1176,46));
        drawArt(g,header,at(12,503,1176,81));
        drawArt(g,lastFamily==1||lastFamily==6?chrome:frame,at(3,3,1194,594));
        write(g,"SPAGHETTI 7",at(30,10,235,28),font(23),gold,juce::Justification::centredLeft);
        write(g,u("SYNTHÉ MODULAIRE"),at(32,34,235,15),font(10.5f),gold.withAlpha(.78f),juce::Justification::centredLeft);
        const auto route=p.connections.load();
        const int patchIdx=p.getCurrentProgram();
        const int recipe=patchIdx/20;
        const auto& currentPatch=bank()[patchIdx].patch;
        write(g,juce::String(patchIdx+1)+juce::String::fromUTF8("/160 • ")+familyNames[recipe],at(950,18,214,26),font(12.5f),gold.withAlpha(.88f),juce::Justification::centredRight);
        const char* const modules[]{"OSC A","OSC B","FILTRE","ENVELOPPE","AL DENTE","SORTIE"};
        for(int i=0;i<6;++i){
            constexpr int columns[]{181,765,181,765,181,765};
            constexpr int rows[]{73,73,203,203,333,333};
            const int x=columns[i],y=rows[i];
            drawArt(g,plate,at(x,y,254,128));
            card(g,at(x+14,y+8,226,22),Colour(0xd817100b),gold.withAlpha(.42f),4);
            write(g,modules[i],at(x+18,y+8,196,22),font(13.5f),Colour(0xffffecc8),juce::Justification::centredLeft);
            if(led.isValid())g.drawImage(led,at(x+218,y+11,16,16),juce::RectanglePlacement::centred);
            if(i<4){
                const auto scr=at(x+16,y+34,222,84);
                drawArt(g,screen,scr);
                if(i==2){
                    for(int cell=0;cell<16;++cell){
                        const float cutoffNorm=std::clamp(std::log2(std::max(100.f,currentPatch.cutoff)/80.f)/7.f,.15f,1.f);
                        const float barLevel=cell<int(cutoffNorm*16.f)?(.35f+smoothed*2.5f):0.08f;
                        g.setColour(gold.withAlpha(std::clamp(barLevel,.12f,.95f)));
                        const float barH=font(10.f+((cell*5)%4)*7.f)*(cell<int(cutoffNorm*16.f)?1.f:.45f);
                        g.fillRoundedRectangle(Rectangle<float>(at(x+32+cell*12,y+96,8,0).getX(),at(0,y+96,0,0).getY()-barH,font(7.5f),barH),1.5f);
                    }
                }else{
                    juce::Path trace;
                    for(int n=0;n<100;++n){
                        const float t=n/99.f;
                        float value=0.f;
                        if(i==3){
                            const float a=std::clamp(currentPatch.attack*2.5f,.05f,.28f);
                            const float d=std::clamp(currentPatch.decay*.6f,.12f,.36f);
                            const float s=std::clamp(currentPatch.sustain,.15f,.9f);
                            if(t<a)value=t/a;
                            else if(t<a+d)value=1.f-(1.f-s)*((t-a)/d);
                            else if(t<.78f)value=s;
                            else value=s*std::max(0.f,1.f-(t-.78f)/.22f);
                            value=(value-.5f)*1.3f;
                        }else{
                            value=std::sin(t*(i==0?12.56f:18.85f)+phase)*(.62f+recipe*.03f);
                        }
                        auto point=at(x+28+t*198,y+76-value*22,0,0).getPosition();
                        if(n==0)trace.startNewSubPath(point);else trace.lineTo(point);
                    }
                    g.setColour(gold);g.strokePath(trace,juce::PathStrokeType(font(2.1f)));
                }
            }
        }
        drawUtensil(g,0);drawUtensil(g,1);
        for(int s=0;s<6;++s)for(int d=0;d<6;++d)if(route&(1ull<<(s*6+d)))
            drawCable(g,portPoint(s),portPoint(d+6),s>=3?Colour(0xffe69150):gold,smoothed);
        if(drag>=0)drawCable(g,portPoint(drag),pointer,Colour(0xfff8d795),0);
        for(int i=0;i<12;++i){
            const auto pos=portPoint(i);
            const auto jackArea=Rectangle<float>(font(24),font(24)).withCentre(pos);
            const bool valid=drag<0||acceptable(drag,i);
            const bool linked=i<6?((route&(0x3full<<(i*6)))!=0):((route&(0x041041041ull<<(i-6)))!=0);
            if(jack.isValid()){
                g.setColour(juce::Colours::white.withAlpha(valid?1.f:.38f));
                g.drawImage(jack,jackArea,juce::RectanglePlacement::centred);
            }else{
                g.setColour(valid?gold:gold.withAlpha(.26f));g.fillEllipse(jackArea);
            }
            if(linked){
                if(plug.isValid()){
                    const auto plugArea=Rectangle<float>(font(26),font(11)).withCentre(pos.translated(i<6?font(10):-font(10),0.f));
                    g.setColour(juce::Colours::white);
                    g.drawImage(plug,plugArea,juce::RectanglePlacement::stretchToFit);
                }
                if(led.isValid()){
                    const auto ledArea=Rectangle<float>(font(10),font(10)).withCentre(pos.translated(i<6?-font(16):font(16),0.f));
                    g.drawImage(led,ledArea,juce::RectanglePlacement::centred);
                }
            }
            if(i==hover&&hoverFrames>=3){
                const auto label=i<6?sourceNames[i]:destinationNames[i-6];
                const auto bounds=at(i<6?108:924,portY[i%6]-15,168,30);
                card(g,bounds,Colour(0xee1a120d),gold,6);
                write(g,u(label),bounds,font(13.5f),gold);
            }
        }
        const juce::String status=route==0?"No input • No output":((route&7u)==0?u("Liaison automatique • OSC vers filtre"):smoothed<.002f?"En attente de MIDI":"Trajet audio actif");
        drawArt(g,screen,at(340,446,520,40));
        write(g,status,at(346,446,508,40),font(14.5f),gold);
        drawArt(g,armor,at(260,492,680,14));
        if(showHelp){
            card(g,at(260,64,680,48),Colour(0xf620150e),gold,8);
            write(g,u("Relie une prise de la fourchette (gauche) à la cuillère (droite). Clic droit sur une prise pour débrancher."),
                  at(272,66,656,44),font(13.5f),gold);
        }
        rl::paintBadge(g,at(936,550,232,24),gold,BinaryData::rl_eprouvette_mask_png,BinaryData::rl_eprouvette_mask_pngSize);
    }
    void mouseMove(const juce::MouseEvent& e)override{
        const int next=portAt(e.position);
        if(next!=hover){hover=next;hoverFrames=0;repaint();}
    }
    void mouseExit(const juce::MouseEvent&)override{hover=-1;hoverFrames=0;repaint();}
    void mouseDown(const juce::MouseEvent& e)override{
        const int hit=portAt(e.position);
        if(hit<0)return;
        if(e.mods.isPopupMenu()){
            const auto edges=p.connections.load();auto trimmed=edges;
            for(int other=0;other<6;++other)trimmed&=~(1ull<<(hit<6?hit*6+other:other*6+hit-6));
            previous=p.connections.exchange(trimmed);
        }else{drag=hit;pointer=e.position;}
        repaint();
    }
    void mouseDrag(const juce::MouseEvent& e)override{pointer=e.position;mouseMove(e);repaint();}
    void mouseUp(const juce::MouseEvent& e)override{
        const int end=portAt(e.position);
        if(acceptable(drag,end)){
            const int a=std::min(drag,end),b=std::max(drag,end)-6;
            previous=p.connections.fetch_or(1ull<<(a*6+b));
        }
        drag=-1;repaint();
    }
private:
    void visibilityChanged()override{updateTimer();}
    void parentHierarchyChanged()override{updateTimer();}
    void updateTimer(){if(isShowing())startTimerHz(24);else stopTimer();}
    static void drawArt(Graphics& g,const juce::Image& image,Rectangle<float> area){
        if(image.isValid())g.drawImage(image,area,juce::RectanglePlacement::stretchToFit);
    }
    bool acceptable(int a,int b)const{
        return a>=0&&b>=0&&(a<6)!=(b<6)&&spaghetti::compatible(std::min(a,b),std::max(a,b)-6);
    }
    juce::Point<float> portPoint(int i)const{return at(i<6?90:1110,portY[i%6],0,0).getPosition();}
    int portAt(juce::Point<float> pos)const{
        const float x=pos.x*1200/getWidth(),y=pos.y*600/getHeight();
        for(int i=0;i<12;++i){
            const float dx=x-(i<6?90:1110),dy=y-portY[i%6];
            if(dx*dx+dy*dy<=100.f)return i;
        }
        return -1;
    }
    void drawUtensil(Graphics& g,int side){
        const int x=side==0?40:1060;
        const auto& image=side==0?fork:spoon;
        if(image.isValid())g.drawImage(image,at(x,70,100,400),juce::RectanglePlacement::centred);
    }
    void drawCable(Graphics& g,juce::Point<float> a,juce::Point<float> b,Colour colour,float intensity){
        juce::Path path;path.startNewSubPath(a);
        const float sag=font(42),distance=(b.x-a.x)*.34f;
        path.cubicTo(a.translated(distance,sag),b.translated(-distance,sag),b);
        g.setColour(Colour(0xaa1b0e05));g.strokePath(path,juce::PathStrokeType(font(7)));
        g.setColour(colour.withAlpha(.54f));g.strokePath(path,juce::PathStrokeType(font(3)));
        if(intensity>.003f){
            const auto point=path.getPointAlongPath(path.getLength()*(.5f+.45f*std::sin(phase)));
            g.setColour(colour.brighter().withAlpha(std::min(1.f,.48f+intensity*4.f)));
            g.fillEllipse(Rectangle<float>(font(10),font(10)).withCentre(point));
        }
    }
    void timerCallback()override{
        const int patch=p.getCurrentProgram(),recipe=patch/20;
        if(lastFamily!=recipe){
            const auto prefix=std::string(1,static_cast<char>('A'+recipe));
            backdrop=studio::image("recipe"+std::to_string(recipe)+".jpg");
            plate=studio::image(prefix+"_Module.png");
            jack=studio::image(prefix+"_Jack.png");
            led=studio::image(prefix+"_LED.png");
            macroLook.base=studio::image(prefix+"_Macro_Base.png");
            macroLook.needle=studio::image(prefix+"_Macro_Needle.png");
            levelLook.base=studio::image(prefix+"_Potard_Base.png");
            levelLook.needle=studio::image(prefix+"_Potard_Needle.png");
            lastFamily=recipe;family.setSelectedItemIndex(recipe,juce::dontSendNotification);
            macro.repaint();level.repaint();
        }
        presets.setSelectedItemIndex(patch,juce::dontSendNotification);
        smoothed=std::max(p.meter.load(),smoothed*.91f);
        phase=std::fmod(phase+.047f,juce::MathConstants<float>::twoPi);
        if(hover>=0)hoverFrames=std::min(3,hoverFrames+1);
        if(isShowing())repaint();
    }
    using Attachment=juce::AudioProcessorValueTreeState::SliderAttachment;
    Processor& p;
    SpaghettiLook macroLook,levelLook;
    juce::ComboBox family,presets;
    SpriteButton help,repair{u("Réparer")},undo{"Annuler"},stop{"Stop MIDI"},prevPreset,nextPreset,prevFamily,nextFamily;
    juce::Slider macro,level;
    std::unique_ptr<Attachment> macroBinding,levelBinding;
    juce::Image backdrop,tabletop,dish,frame,chrome,header,armor,screen,plug,fork,spoon,plate,jack,led;
    juce::Point<float> pointer;
    unsigned long long previous=defaultRoute;
    int drag=-1,hover=-1,hoverFrames=0,lastFamily=-1;
    float phase=0,smoothed=0;
    bool showHelp=false;
    Colour gold{0xffffd78d};
};

juce::AudioProcessorEditor* Processor::createEditor(){return new Editor(*this);}
}
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter(){return new Processor;}
