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
    void prepareToPlay(double rate,int)override{sampleRate=float(rate);engine.prepare(sampleRate);}
    void releaseResources()override{}
    void reset()override{engine.reset();}
    void processBlock(juce::AudioBuffer<float>& out,juce::MidiBuffer& midi)override{
        juce::ScopedNoDenormals noDenormals;
        out.clear();
        if(out.getNumChannels()==0||!license.allowed())return;
        auto patch=bank()[getCurrentProgram()].patch;
        patch.macro=macro->load();
        double tempo=120;
        if(auto* host=getPlayHead())if(const auto pos=host->getPosition()){
            tempo=juce::jlimit(36.,300.,pos->getBpm().orFallback(120.));
            if(pos->getIsPlaying())clock=pos->getPpqPosition().orFallback(clock);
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
private:
    std::atomic<float>* program=state.getRawParameterValue("program");
    std::atomic<float>* macro=state.getRawParameterValue("macro");
    std::atomic<float>* level=state.getRawParameterValue("level");
    spaghetti::Engine engine;
    rl::License license;
    double clock=0;
    float sampleRate=48000;
};

class Editor final:public LabEditor,private juce::Timer {
public:
    explicit Editor(Processor& processor):LabEditor(processor,2),p(processor){
        design(1200,600);
        for(int i=0;i<8;++i)family.addItem(familyNames[i],i+1);
        for(int i=0;i<160;++i)presets.addItem(p.getProgramName(i),i+1);
        family.onChange=[this]{p.setCurrentProgram(family.getSelectedItemIndex()*20);};
        presets.onChange=[this]{p.setCurrentProgram(presets.getSelectedItemIndex());};
        repair.onClick=[this]{previous=p.connections.exchange(defaultRoute|p.connections.load());};
        undo.onClick=[this]{previous=p.connections.exchange(previous);};
        help.onClick=[this]{showHelp=!showHelp;repaint();};
        for(auto* c:std::array<juce::Component*,7>{&family,&presets,&repair,&undo,&help,&macro,&level})
            addAndMakeVisible(c);
        for(auto* dial:{&macro,&level}){
            dial->setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
            dial->setTextBoxStyle(juce::Slider::TextBoxBelow,false,70,19);
        }
        macroBinding=std::make_unique<Attachment>(p.state,"macro",macro);
        levelBinding=std::make_unique<Attachment>(p.state,"level",level);
        startSize();
        timerCallback();
        startTimerHz(30);
    }
    void resized()override{
        place(help,351,15,32,30);place(presets,389,15,297,30);place(family,699,15,178,30);
        place(repair,421,535,102,31);place(undo,538,535,102,31);
        place(macro,540,332,125,82);place(level,818,332,125,82);
    }
    void paint(Graphics& g)override{
        g.fillAll(Colour(0xff17120e));
        if(backdrop.isValid())g.drawImage(backdrop,getLocalBounds().toFloat(),juce::RectanglePlacement::stretchToFit);
        g.setColour(Colour(0xe822170e));
        g.fillRect(at(0,0,1200,60));
        write(g,"SPAGHETTI 7",at(42,11,280,39),font(28),gold);
        const auto route=p.connections.load();
        const int recipe=p.getCurrentProgram()/20;
        const char* const modules[]{"OSC A","OSC B","FILTER","ENVELOPE","AL DENTE","OUTPUT"};
        for(int i=0;i<6;++i){
            const int x=202+(i%3)*275,y=146+(i/3)*153;
            card(g,at(x,y,254,123),Colour(0xd41b130d),gold,10);
            write(g,modules[i],at(x+8,y+7,238,28),font(17),gold);
            if(i==2){
                for(int cell=0;cell<16;++cell){
                    const float intensity=std::clamp(smoothed*4.8f*16.f-cell,0.f,1.f);
                    g.setColour(gold.withAlpha(.12f+.88f*intensity));
                    g.fillRect(at(x+24+cell*13,y+70,9,16));
                }
            }else if(i==0||i==1||i==3){
                juce::Path trace;
                for(int n=0;n<100;++n){
                    const float t=n/99.f;
                    const float value=i==3?std::min(t*6.f,std::exp(-t*2.7f))*.8f:
                        std::sin(t*(i==0?12.56f:18.85f)+phase)*(.65f+recipe*.035f);
                    auto point=at(x+19+t*216,y+76-value*22,0,0).getPosition();
                    if(n==0)trace.startNewSubPath(point);else trace.lineTo(point);
                }
                g.setColour(gold);g.strokePath(trace,juce::PathStrokeType(font(2)));
            }
        }
        drawUtensil(g,0);drawUtensil(g,1);
        for(int s=0;s<6;++s)for(int d=0;d<6;++d)if(route&(1ull<<(s*6+d)))
            drawCable(g,portPoint(s),portPoint(d+6),s>=3?Colour(0xffe69150):gold,smoothed);
        if(drag>=0)drawCable(g,portPoint(drag),pointer,Colour(0xfff8d795),0);
        for(int i=0;i<12;++i){
            const auto pos=portPoint(i);
            const auto circle=Rectangle<float>(font(20),font(20)).withCentre(pos);
            const bool valid=drag<0||acceptable(drag,i);
            g.setColour(valid?gold:gold.withAlpha(.26f));g.fillEllipse(circle);
            g.setColour(Colour(0xff403324));g.fillEllipse(circle.reduced(font(3)));
            if(i==hover&&hoverFrames>=3){
                const auto label=i<6?sourceNames[i]:destinationNames[i-6];
                const auto bounds=at(i<6?102:930,portY[i%6]-15,168,30);
                card(g,bounds,Colour(0xff1b130e),gold,6);
                write(g,u(label),bounds,font(14),gold);
            }
        }
        const juce::String status=route==0?"No input • No output":((route&7u)==0?u("Liaison automatique • OSC vers filtre"):smoothed<.002f?"En attente de MIDI":"Trajet audio actif");
        card(g,at(348,485,504,39),Colour(0xde21160e),gold,8);
        write(g,status,at(350,485,500,39),font(15),gold);
        if(showHelp){
            card(g,at(275,67,650,65),Colour(0xfa21160e),gold,9);
            write(g,u("Relie une prise de gauche et une de droite. Clic droit sur une prise pour la débrancher."),
                  at(290,70,620,59),font(16),gold);
        }
        rl::paintBadge(g,at(939,554,220,23),gold,BinaryData::rl_eprouvette_mask_png,BinaryData::rl_eprouvette_mask_pngSize);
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
        const int x=side==0?90:1110;
        g.setGradientFill(juce::ColourGradient(Colour(0xff37281b),at(x-26,92,0,0).getPosition(),
                            gold,at(x+22,92,0,0).getPosition(),false));
        g.fillRoundedRectangle(at(x-24,146,48,337),font(17));
        if(side==1)g.fillEllipse(at(x-41,74,82,121));
        else for(int i=0;i<4;++i)g.fillRoundedRectangle(at(x-34+i*18,78,13,116),font(5));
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
            backdrop=studio::image("recipe"+std::to_string(recipe)+".jpg");
            lastFamily=recipe;family.setSelectedItemIndex(recipe,juce::dontSendNotification);
        }
        presets.setSelectedItemIndex(patch,juce::dontSendNotification);
        smoothed=std::max(p.meter.load(),smoothed*.91f);
        phase=std::fmod(phase+.047f,juce::MathConstants<float>::twoPi);
        if(hover>=0)hoverFrames=std::min(3,hoverFrames+1);
        if(isShowing())repaint();
    }
    using Attachment=juce::AudioProcessorValueTreeState::SliderAttachment;
    Processor& p;
    juce::ComboBox family,presets;
    juce::TextButton help{"i"},repair{u("Réparer")},undo{"Annuler"};
    juce::Slider macro,level;
    std::unique_ptr<Attachment> macroBinding,levelBinding;
    juce::Image backdrop;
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
