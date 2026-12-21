#include "Interface.h"
#include "Analysis.h"
#include "RLLicense.h"
#include "../common/brand/RoomLabsBadge.h"
#include <mutex>

namespace {
using namespace studio;
constexpr bool keyLab=LAB_DEVICE==0;
const juce::String inWait=juce::String::fromUTF8("En attente de signal");
const char* major="majeur";
const char* minor="mineur";
constexpr std::array<const char*,12> sharpNames{"C","C#","D","D#","E","F","F#","G","G#","A","A#","B"};
inline bool usesSharps(Ranked k){
    if(k.root<0)return true;
    const int r=k.minor?((k.root+3)%12):k.root;
    return r==7||r==2||r==9||r==4||r==11||r==6||r==1;
}
inline const char* noteSpelling(int note,Ranked k){
    return (usesSharps(k)?sharpNames:noteNames)[(note%12+12)%12];
}
juce::String keyName(Ranked k){return k.root<0?u("—"):juce::String(noteSpelling(k.root,k))+" "+(k.minor?minor:major);}

class Processor final:public juce::AudioProcessor,private juce::Thread {
public:
    Processor():juce::AudioProcessor(BusesProperties().withInput("Input",juce::AudioChannelSet::stereo(),true)
          .withOutput("Output",juce::AudioChannelSet::stereo(),true)),Thread("Room Labs analysis"){
        formats.registerBasicFormats();startThread(juce::Thread::Priority::low);
    }
    ~Processor()override{signalThreadShouldExit();notify();stopThread(4000);}
    const juce::String getName()const override{return JucePlugin_Name;}
    void prepareToPlay(double rate,int)override{sampleRate.store(rate);session.fetch_add(1);}
    void releaseResources()override{}
    bool acceptsMidi()const override{return false;}
    bool producesMidi()const override{return false;}
    bool isMidiEffect()const override{return false;}
    double getTailLengthSeconds()const override{return 0;}
    bool supportsDoublePrecisionProcessing()const override{return false;}
    bool isBusesLayoutSupported(const BusesLayout& b)const override{
        const auto out=b.getMainOutputChannelSet();
        return out==b.getMainInputChannelSet()&&(out==juce::AudioChannelSet::mono()||out==juce::AudioChannelSet::stereo());
    }
    void processBlock(juce::AudioBuffer<float>& b,juce::MidiBuffer&)override{
        if(b.getNumChannels()==0||!license.allowed())return;
        const int n=b.getNumSamples(),channels=b.getNumChannels();
        const auto* l=b.getReadPointer(0);const auto* r=b.getReadPointer(channels-1);
        if(fileSource.load(std::memory_order_relaxed)&&playing.load(std::memory_order_relaxed)){
            const auto* audio=audition.load(std::memory_order_acquire);
            if(audio){
                auto cursor=playCursor.load(std::memory_order_relaxed);
                const double step=audio->rate/sampleRate.load(std::memory_order_relaxed);
                for(int i=0;i<n;++i){
                    const int j=static_cast<int>(cursor);
                    if(j>=audio->buffer.getNumSamples()-1){playing.store(false);break;}
                    const float t=static_cast<float>(cursor-j);
                    for(int ch=0;ch<channels;++ch){
                        const auto* data=audio->buffer.getReadPointer(std::min(ch,1));
                        b.addSample(ch,i,std::lerp(data[j],data[j+1],t)*.45f);
                    }
                    cursor+=step;
                }
                playCursor.store(cursor,std::memory_order_relaxed);
            }
        }
        if(keyLab){
            const int rem=chordEnv.load(std::memory_order_relaxed);
            if(rem>0){
                const int sr=std::max(8000,static_cast<int>(sampleRate.load(std::memory_order_relaxed)));
                const float f0=chordHz[0].load(std::memory_order_relaxed),f1=chordHz[1].load(std::memory_order_relaxed),f2=chordHz[2].load(std::memory_order_relaxed);
                int cur=rem;
                for(int i=0;i<n&&cur>0;++i){
                    const float pNorm=1.0f-static_cast<float>(cur)/static_cast<float>(chordLen.load(std::memory_order_relaxed));
                    const float atk=std::min(1.0f,pNorm*42.0f),rel=std::exp(-pNorm*3.2f);
                    const float s=(std::sin(chordPh[0])+std::sin(chordPh[1])+std::sin(chordPh[2]))*0.045f*atk*rel;
                    chordPh[0]+=2*pi*f0/sr;chordPh[1]+=2*pi*f1/sr;chordPh[2]+=2*pi*f2/sr;
                    for(int ch=0;ch<channels;++ch)b.addSample(ch,i,s);
                    --cur;
                }
                chordEnv.store(cur,std::memory_order_relaxed);
            }
        }
        auto write=fifo.write(n);
        for(int i=0;i<write.blockSize1;++i){input[0][i+write.startIndex1]=l[i];input[1][i+write.startIndex1]=r[i];}
        for(int i=0;i<write.blockSize2;++i){
            const int from=i+write.blockSize1;
            input[0][i+write.startIndex2]=l[from];input[1][i+write.startIndex2]=r[from];
        }
    }
    void getStateInformation(juce::MemoryBlock& b)override{
        juce::XmlElement state("RoomLabsAnalysis");
        state.setAttribute("skin",skin.load());state.setAttribute("lock",lockedTempo.load());
        state.setAttribute("tap",tapTempo.load());
        copyXmlToBinary(state,b);
    }
    void setStateInformation(const void* data,int n)override{
        if(auto xml=getXmlFromBinary(data,n);xml&&xml->hasTagName("RoomLabsAnalysis")){
            skin.store(juce::jlimit(0,2,xml->getIntAttribute("skin")));
            lockedTempo.store(juce::jlimit(0.0,480.0,xml->getDoubleAttribute("lock")));
            tapTempo.store(juce::jlimit(0.0,480.0,xml->getDoubleAttribute("tap")));
            if(xml->getBoolAttribute("demo",false))setDemoPreview({6,true,0.94f},0.94f,124.0f);
            previewDetail.store(xml->getBoolAttribute("detail",false));
        }
    }
    bool hasEditor()const override{return true;}
    juce::AudioProcessorEditor* createEditor()override;
    int getNumPrograms()override{return 1;}int getCurrentProgram()override{return 0;}
    void setCurrentProgram(int)override{} const juce::String getProgramName(int)override{return "Current";}
    void changeProgramName(int,const juce::String&)override{}
    struct Snapshot {Findings f;juce::String label;bool busy=false;std::vector<std::pair<juce::String,Findings>> batch;};
    Snapshot snapshot(){
        std::lock_guard lock(mutex);
        return fileSource.load()?fileResult:busResult;
    }
    void load(juce::StringArray paths){
        std::lock_guard lock(mutex);
        files=std::move(paths);if(files.size()>50)files.removeRange(50,files.size()-50);
        playing.store(false);request.fetch_add(1);fileResult={{},u("Analyse…"),true,{}};fileSource.store(true);
        notify();
    }
    void selectBatch(int index){
        std::lock_guard lock(mutex);
        if(juce::isPositiveAndBelow(index,static_cast<int>(fileResult.batch.size()))){
            fileResult.label=fileResult.batch[index].first;fileResult.f=fileResult.batch[index].second;
        }
    }
    void bus(){
        std::lock_guard lock(mutex);fileSource.store(false);playing.store(false);request.fetch_add(1);files.clear();
    }
    void toggleAudition(){
        if(!fileSource.load()||audition.load()==nullptr)return;
        if(playing.exchange(false))return;
        playCursor.store(0);playing.store(true);
    }
    void triggerChord(int r0,int r1,int r2){
        const auto hz=[](int semi){return 261.6256f*std::pow(2.0f,semi/12.0f);};
        chordHz[0].store(hz(r0),std::memory_order_relaxed);
        chordHz[1].store(hz(r1),std::memory_order_relaxed);
        chordHz[2].store(hz(r2),std::memory_order_relaxed);
        const int len=std::max(8000,static_cast<int>(sampleRate.load()*1.15));
        chordLen.store(len,std::memory_order_relaxed);
        chordEnv.store(len,std::memory_order_relaxed);
    }
    void setDemoPreview(Ranked primary,float conf,float bpmVal){
        std::lock_guard lock(mutex);
        busResult.f={};
        busResult.f.keys[0]=primary;
        busResult.f.keys[0].score=conf;
        const int rel=(primary.root+(primary.minor?3:9))%12;
        busResult.f.keys[1]={rel,!primary.minor,conf*0.92f};
        busResult.f.keys[2]={(primary.root+5)%12,primary.minor,conf*0.86f};
        busResult.f.keys[3]={(primary.root+7)%12,primary.minor,conf*0.81f};
        busResult.f.alternateMethod=primary;
        busResult.f.keyConfidence=conf;
        busResult.f.tempo=bpmVal;
        busResult.f.level=0.35f;
        const auto& sc=primary.minor?minorScale:majorScale;
        for(int j=0;j<12;++j)busResult.f.chroma[j]=0.38f;
        for(int deg:sc)busResult.f.chroma[(primary.root+deg)%12]=0.74f;
        busResult.f.chroma[primary.root]=1.0f;
        busResult.label="Track.wav";
        fileResult=busResult;
    }
    rl::License license;
    std::atomic<int> skin{0};
    std::atomic<double> lockedTempo{0},tapTempo{0};
    std::atomic<bool> fileSource{false},playing{false};
    std::atomic<int> chordEnv{0},chordLen{48000};
    std::array<std::atomic<float>,3> chordHz{{{261.63f},{329.63f},{392.0f}}};
    std::array<float,3> chordPh{};
    std::atomic<bool> previewDetail{false};

private:
    static constexpr int fifoSize=65536;
    struct Clip {juce::AudioBuffer<float> buffer;double rate=48000;};
    void analyzeFiles(juce::StringArray pending,int token){
        Snapshot result;
        auto analysis=std::make_unique<Analysis>();
        std::unique_ptr<Clip> newClip;
        juce::AudioBuffer<float> block(2,8192);
        for(auto& path:pending){
            std::unique_ptr<juce::AudioFormatReader> reader(formats.createReaderFor(juce::File(path)));
            if(!reader||reader->sampleRate<8000||reader->lengthInSamples<1)continue;
            analysis->reset(reader->sampleRate);
            const auto limit=std::min(reader->lengthInSamples,static_cast<juce::int64>(reader->sampleRate*300));
            for(juce::int64 offset=0;offset<limit;offset+=8192){
                if(threadShouldExit()||request.load()!=token)return;
                const int gain=static_cast<int>(std::min<juce::int64>(8192,limit-offset));
                if(!reader->read(&block,0,gain,offset,true,true))break;
                analysis->push(block.getReadPointer(0),block.getReadPointer(1),gain,keyLab);
            }
            const auto data=analysis->result();
            const auto name=juce::File(path).getFileName();
            if(result.batch.empty()){
                result.f=data;result.label=name;
                if(pending.size()==1&&clips.size()<8){
                    newClip=std::make_unique<Clip>();newClip->rate=reader->sampleRate;
                    const int n=static_cast<int>(std::min<juce::int64>(reader->lengthInSamples,static_cast<juce::int64>(reader->sampleRate*25)));
                    newClip->buffer.setSize(2,n);
                    if(!reader->read(&newClip->buffer,0,n,0,true,true))newClip.reset();
                }
            }
            result.batch.emplace_back(name,data);
        }
        if(result.batch.empty())result.label="Aucun fichier audio lisible";
        const std::lock_guard lock(mutex);
        if(request.load()==token&&fileSource.load()){
            if(newClip){clips.push_back(std::move(newClip));audition.store(clips.back().get(),std::memory_order_release);}
            else audition.store(nullptr,std::memory_order_release);
            fileResult=std::move(result);
        }
    }
    void run()override{
        auto analysis=std::make_unique<Analysis>();
        int state=-1,iteration=0;
        Findings stable;
        while(!threadShouldExit()){
            if(state!=session.load()){
                state=session.load();analysis->reset(sampleRate.load());stable={};
            }
            const int amount=std::min(fifo.getNumReady(),32768);
            if(amount>0){
                auto read=fifo.read(amount);
                analysis->push(input[0].data()+read.startIndex1,input[1].data()+read.startIndex1,read.blockSize1,keyLab);
                analysis->push(input[0].data()+read.startIndex2,input[1].data()+read.startIndex2,read.blockSize2,keyLab);
            }
            juce::StringArray next;
            int token=0;
            {
                std::lock_guard lock(mutex);
                next.swapWith(files);token=request.load();
            }
            if(!next.isEmpty())analyzeFiles(std::move(next),token);
            if(++iteration>=5){
                iteration=0;
                auto latest=analysis->result();
                if(latest.level>.0002f&&(latest.tempo>0||latest.keys[0].root>=0))stable=latest;
                if(latest.tempo<=0){latest.tempo=stable.tempo;latest.tempoConfidence=stable.tempoConfidence;}
                if(latest.keys[0].root<0){latest.keys=stable.keys;latest.keyConfidence=stable.keyConfidence;}
                std::lock_guard lock(mutex);busResult.f=latest;busResult.label=latest.level>.00015f?"Bus":inWait;
            }
            wait(24);
        }
    }
    juce::AudioFormatManager formats;
    juce::AbstractFifo fifo{fifoSize};
    std::array<std::array<float,fifoSize>,2> input{};
    std::atomic<double> sampleRate{48000},playCursor{0};
    std::atomic<int> session{0},request{0};
    std::mutex mutex;
    juce::StringArray files;
    std::vector<std::unique_ptr<Clip>> clips;
    std::atomic<const Clip*> audition{nullptr};
    Snapshot busResult,fileResult;
};

class SpriteButton final : public juce::Button {
public:
    explicit SpriteButton(const juce::String& name={}):juce::Button(name){}
    void setSprites(juce::Image offImg,juce::Image onImg={}){bgOff=offImg;bgOn=onImg;repaint();}
    void setBadge(juce::Image b){badge=b;repaint();}
    void setLabel(juce::String txt,Colour inkCol,float fontPx,juce::Justification just=juce::Justification::centred,float leftPad=0.f,float rightPad=0.f){
        label=std::move(txt);textInk=inkCol;fontSize=fontPx;align=just;padL=leftPad;padR=rightPad;repaint();
    }
    void setActive(bool a){if(active!=a){active=a;repaint();}}
    void setPlayOverlay(bool showStop){playStop=showStop;repaint();}
    void paintButton(Graphics& g,bool hover,bool down)override{
        const auto bounds=getLocalBounds().toFloat();
        const auto& img=(active&&bgOn.isValid())?bgOn:bgOff;
        if(img.isValid()){
            drawMip(g,img,bounds,juce::RectanglePlacement::stretchToFit,down?0.84f:(hover?1.0f:0.96f));
            if(hover&&!down){
                g.setColour(juce::Colours::white.withAlpha(0.08f));
                g.fillRoundedRectangle(bounds.reduced(1.0f),std::min(bounds.getHeight()*0.45f,10.0f));
            }
        }
        if(badge.isValid()){
            const float bh=bounds.getHeight()*0.66f;
            drawMip(g,badge,Rectangle<float>(bounds.getX()+bounds.getHeight()*0.25f,bounds.getCentreY()-bh*0.5f,bh,bh),juce::RectanglePlacement::centred);
        }
        if(playStop){
            const float sz=bounds.getHeight()*0.30f;
            g.setColour(Colour(0xfff8fbff));
            g.fillRoundedRectangle(Rectangle<float>(sz,sz).withCentre(bounds.getCentre()),2.0f);
        }
        if(label.isNotEmpty()){
            auto tb=bounds;
            if(padL>0)tb.removeFromLeft(padL);
            if(padR>0)tb.removeFromRight(padR);
            write(g,label,tb,fontSize,textInk,align);
        }
    }
private:
    juce::Image bgOff,bgOn,badge;
    juce::String label;
    Colour textInk{0xfff5ecff};
    float fontSize=13.0f,padL=0.f,padR=0.f;
    juce::Justification align{juce::Justification::centred};
    bool active=false,playStop=false;
};

class Editor final:public LabEditor,private juce::Timer,public juce::FileDragAndDropTarget {
public:
    Editor(Processor& processor):LabEditor(processor,2),p(processor){
        design(1000,500);
        setOpaque(true);
        for(int i=0;i<3;++i){
            const auto part=[i](const char* name){return image(std::string(1,"ABC"[i])+"_"+name+".png");};
            plates[i]=part("fond");rings[i]=asset("ring",i);spheres[i]=asset("sphere",i);
            screws[i]=asset("screw",i);counter[i]=asset("counter",i);frame[i]=asset("veil",i);plaque[i]=asset("tag",i);
            if constexpr(keyLab){
                divs[i]=asset("div",i);sectors[i]=asset("sector",i);ornaments[i]=asset("ornament",i);
                cardKey[i]=part("cadre_tonalite");cardCam[i]=part("cadre_petit");cardConf[i]=cardCam[i];
                cardRel[i]=part("cadre_relative");kbdTray[i]=part("cadre_clavier");cardDet[i]=asset("card_det",i);
                cardDConf[i]=asset("card_dconf",i);cardScale[i]=asset("card_scale",i);cardProf[i]=asset("card_prof",i);
                btnBus[i]=asset("btn_bus",i);btnFile[i]=asset("btn_file",i);btnRel[i]=asset("btn_rel",i);
                btnPlay[i]=asset("btn_play",i);btnInfo[i]=asset("btn_info",i);btnBack[i]=asset("btn_back",i);
                btnSkin[i]=asset("btn_skin",i);btnChOff[i]=asset("btn_ch_off",i);btnChOn[i]=asset("btn_ch_on",i);
                btnAltOff[i]=asset("btn_alt_off",i);btnAltOn[i]=asset("btn_alt_on",i);
                keyWOff[i]=asset("key_w_off",i);keyWOn[i]=asset("key_w_on",i);
                keyBOff[i]=asset("key_b_off",i);keyBOn[i]=asset("key_b_on",i);
                segConf[i]=asset("seg_conf",i);barNote[i]=asset("bar_note",i);barTon[i]=asset("bar_ton",i);gauge[i]=asset("gauge",i);
            }else{
                tempoBpm[i]=part("cadre_bpm");tempoSmall[i]=part("cadre_petit");tempoBeats[i]=part("cadre_pulsation");
                beatOff[i]=part("led_temps_0");beatOn[i]=part("led_temps_1");
                constexpr const char* names[]{"bouton_tap","bouton_lock","bouton_moitie","bouton_double","bouton_large","bouton_petit"};
                for(size_t j=0;j<tempoButtons.size();++j){
                    const std::string name=names[j];
                    tempoButtons[j][i][0]=part((name+"_0").c_str());
                    tempoButtons[j][i][1]=part((name+"_1").c_str());
                }
            }
        }
        for(auto* c:std::array<juce::Component*,11>{&info,&back,&skin,&bus,&open,&tap,&lock,&listen,&batch,&about,&license})addChildComponent(*c);
        if constexpr(keyLab){
            for(auto* c:std::array<juce::Component*,8>{&kBus,&kOpen,&kInfo,&kBack,&kRel,&kListen,&kSkin,&kAbout}){
                addChildComponent(*c);c->setVisible(true);
            }
            for(auto& cb:kChords){addChildComponent(cb);cb.setVisible(true);}
            kInfo.setTooltip(u("Voir l’analyse détaillée"));
            kInfo.onClick=[this]{details=true;resized();kBack.grabKeyboardFocus();repaint();};
            kBack.onClick=[this]{closeDetails();};
            kSkin.onClick=[this]{p.skin.store((p.skin.load()+1)%3);syncKeyLabSprites();repaint();};
            kAbout.onClick=[this]{showAbout();};
            kBus.onClick=[this]{p.bus();batch.clear(juce::dontSendNotification);syncKeyLabSprites();repaint();};
            kOpen.onClick=[this]{openFiles();};
            kRel.onClick=[this]{relativeFocus=!relativeFocus;selectedChord=-1;syncKeyLabSprites();repaint();};
            kListen.onClick=[this]{auditionAction();};
            for(int j=0;j<6;++j){
                kChords[j].onClick=[this,j]{onChordClicked(j);};
            }
            details=p.previewDetail.load();
        }else{
            addAndMakeVisible(info);addAndMakeVisible(skin);addAndMakeVisible(bus);addAndMakeVisible(open);addAndMakeVisible(about);
            addChildComponent(half);addChildComponent(twice);
            half.onClick=[this]{setTempoRatio(.5);};
            twice.onClick=[this]{setTempoRatio(2.0);};
        }
        info.setTooltip(u("Voir l’analyse détaillée"));info.onClick=[this]{details=true;resized();back.grabKeyboardFocus();repaint();};
        back.onClick=[this]{closeDetails();};
        skin.onClick=[this]{p.skin.store((p.skin.load()+1)%3);repaint();};
        bus.onClick=[this]{p.bus();batch.clear(juce::dontSendNotification);};
        open.onClick=[this]{openFiles();};
        listen.onClick=[this]{p.toggleAudition();};
        batch.onChange=[this]{p.selectBatch(batch.getSelectedId()-1);};
        tap.onClick=[this]{tapBeat();};
        lock.onClick=[this]{
            const double last=p.lockedTempo.load();
            p.lockedTempo.store(last>0?0:tempo());
        };
        about.onClick=[this]{showAbout();};
        license.setVisible(RL_LICENSING!=0);license.onClick=[this]{p.license.showPanel(*this);};p.license.start();
        setWantsKeyboardFocus(true);startSize();timerCallback();
        if constexpr(keyLab)syncKeyLabSprites();
        refreshTimer();
    }
    void visibilityChanged()override{refreshTimer();}
    void parentHierarchyChanged()override{refreshTimer();}
    ~Editor()override{stopTimer();p.license.closePanel();}
    bool isInterestedInFileDrag(const juce::StringArray& files)override{return files.size()>0;}
    void filesDropped(const juce::StringArray& files,int,int)override{batch.clear();p.load(files);}
    bool keyPressed(const juce::KeyPress& k)override{
        if(k==juce::KeyPress::escapeKey&&details){closeDetails();return true;}return false;
    }
    void resized()override{
        if constexpr(keyLab){
            info.setVisible(false);back.setVisible(false);skin.setVisible(false);bus.setVisible(false);
            open.setVisible(false);tap.setVisible(false);lock.setVisible(false);listen.setVisible(false);about.setVisible(false);
            kInfo.setVisible(!details);kBack.setVisible(details);
            kBus.setVisible(!details);kOpen.setVisible(!details);
            kRel.setVisible(!details);kListen.setVisible(!details);
            for(auto& cb:kChords)cb.setVisible(!details);
            batch.setVisible(!details&&p.fileSource.load()&&current.batch.size()>1);
            place(kSkin,18,463,72,26);place(kAbout,96,463,28,26);place(license,132,463,68,26);
            place(kBus,540,34,198,42);place(kOpen,752,34,224,42);
            place(kInfo,930,112,34,34);place(kBack,836,22,138,42);
            place(kRel,918,280,58,40);
            for(int j=0;j<6;++j)place(kChords[j],548+j*63,416,58,36);
            place(kListen,930,412,44,44);
            place(batch,414,462,360,26);
            syncKeyLabSprites();
            return;
        }
        place(skin,18,458,91,29);place(about,117,458,42,29);place(license,170,458,66,29);
        info.setVisible(!details);back.setVisible(details);
        place(back,28,64,100,30);
        tap.setVisible(!details);lock.setVisible(!details);
        listen.setVisible(false);batch.setVisible(false);
        bus.setVisible(!details);open.setVisible(!details);
        half.setVisible(!details);twice.setVisible(!details);
        place(info,557,86,33,30);place(tap,695,106,155,155);place(lock,866,139,74,74);
        place(bus,620,31,135,40);place(open,768,31,200,40);
        place(half,61,243,120,42);place(twice,190,243,120,42);
    }
    void paint(Graphics& g)override{
        const int i=p.skin.load();const auto theme=colors(i);
        g.fillAll(theme.background);
        g.setImageResamplingQuality(Graphics::highResamplingQuality);
        if(plates[i].isValid())g.drawImage(plates[i],at(0,0,1000,500),juce::RectanglePlacement::stretchToFit);
        if constexpr(keyLab){
            rl::paintBadge(g,at(800,462,172,26),theme.ink,BinaryData::rl_eprouvette_mask_png,BinaryData::rl_eprouvette_mask_pngSize);
            paintKeyLabHeader(g,theme,i);
            if(details){detailKeyLab(g,theme,i);return;}
            drawKey(g,theme,i);
            return;
        }
        if(i==1){
            if(plaque[i].isValid())g.drawImage(plaque[i],at(19,12,322,44),juce::RectanglePlacement::stretchToFit);
            if(screws[i].isValid())for(int x:{12,967})for(int y:{13,466})
                g.drawImage(screws[i],at(x,y,20,20),juce::RectanglePlacement::centred);
        }
        write(g,"TEMPO LAB",at(26,9,465,52),font(39),theme.ink,juce::Justification::centredLeft);
        write(g,u("DÉTECTION DE TEMPO"),at(29,57,465,20),font(12),theme.ink,juce::Justification::centredLeft);
        rl::paintBadge(g,at(755,456,216,29),theme.ink,BinaryData::rl_eprouvette_mask_png,BinaryData::rl_eprouvette_mask_pngSize);
        if(details){detail(g,theme);return;}
        drawTempo(g,theme,i);
    }

private:
    void refreshTimer(){if(isShowing())startTimerHz(24);else stopTimer();}
    void setTempoRatio(double factor){
        const auto value=tempo()*factor;
        if(value<25||value>480)return;
        if(p.lockedTempo.load()>0)p.lockedTempo.store(value);
        else p.tapTempo.store(value);
        repaint();
    }
    struct ChordInfo {juce::String name;std::array<int,3> notes{0,4,7};};
    Ranked activeKey()const{
        const auto k=current.f.keys[0];
        if(!relativeFocus||k.root<0)return k;
        return {(k.root+(k.minor?3:9))%12,!k.minor,k.score};
    }
    std::array<ChordInfo,6> buildChords(Ranked key)const{
        std::array<ChordInfo,6> out{};
        if(key.root<0){for(int j=0;j<6;++j)out[j]={u("—"),{0,4,7}};return out;}
        const auto& scale=key.minor?minorScale:majorScale;
        const std::array<int,6> degs=key.minor?std::array<int,6>{0,3,4,5,6,0}:std::array<int,6>{0,1,2,3,4,5};
        for(int j=0;j<6;++j){
            const int idx=degs[j];
            const int root=(key.root+scale[idx])%12;
            const int third=(scale[(idx+2)%7]-scale[idx]+12)%12;
            const int fifth=(scale[(idx+4)%7]-scale[idx]+12)%12;
            out[j].name=juce::String(noteSpelling(root,key))+(fifth==6?"dim":third==3?"m":"");
            out[j].notes={root,root+third,root+fifth};
        }
        return out;
    }
    void onChordClicked(int j){
        const auto k=activeKey();
        if(k.root<0)return;
        selectedChord=(selectedChord==j?-1:j);
        const auto chords=buildChords(k);
        if(selectedChord>=0){
            const auto& n=chords[selectedChord].notes;
            p.triggerChord(n[0],n[1],n[2]);
        }
        syncKeyLabSprites();repaint();
    }
    void auditionAction(){
        if(p.fileSource.load()){p.toggleAudition();syncKeyLabSprites();repaint();return;}
        const auto k=activeKey();
        if(k.root<0)return;
        const auto chords=buildChords(k);
        const int idx=std::max(0,selectedChord);
        p.triggerChord(chords[idx].notes[0],chords[idx].notes[1],chords[idx].notes[2]);
    }
    void syncKeyLabSprites(){
        if constexpr(!keyLab)return;
        const int i=p.skin.load();
        const auto theme=colors(i);
        const Colour restingText=i==0?theme.ink:(i==1?Colour(0xfffdf3d6):Colour(0xfff2f6ff));
        const Colour activeText=i==0?Colour(0xfff8fbff):Colour(0xff0b1220);
        const auto k=activeKey();
        const bool isFile=p.fileSource.load();
        kBus.setSprites(btnBus[i]);
        kBus.setLabel("Bus 1 (Mix)",restingText.withAlpha(isFile?0.68f:1.0f),font(14.5f),juce::Justification::centredLeft,font(16),font(34));
        kOpen.setSprites(btnFile[i]);
        const auto fLabel=isFile?current.label:u("Importer audio...");
        kOpen.setLabel(fLabel,restingText.withAlpha(isFile?1.0f:0.75f),font(14.0f),juce::Justification::centredLeft,font(16),font(40));
        kInfo.setSprites(btnInfo[i]);
        kBack.setSprites(btnBack[i]);
        kBack.setLabel("Retour",restingText,font(14.5f),juce::Justification::centred,font(34),font(10));
        kRel.setSprites(btnRel[i],btnRel[i]);
        kRel.setActive(relativeFocus);
        kListen.setSprites(btnPlay[i]);
        kListen.setPlayOverlay(p.playing.load());
        kSkin.setSprites(btnAltOff[i]);
        kSkin.setBadge(btnSkin[i]);
        kSkin.setLabel("Skin",restingText,font(11.5f),juce::Justification::centred,font(24),font(4));
        kAbout.setSprites(btnAltOff[i]);
        kAbout.setLabel("?",restingText,font(13.0f),juce::Justification::centred);
        const auto chords=buildChords(k);
        for(int j=0;j<6;++j){
            const bool isOn=k.root>=0&&(selectedChord==j||(selectedChord<0&&j==0));
            kChords[j].setSprites(btnChOff[i],btnChOn[i]);
            kChords[j].setActive(isOn);
            kChords[j].setLabel(chords[j].name,isOn?activeText:restingText,font(12.5f));
        }
    }
    void paintKeyLabHeader(Graphics& g,const Palette& t,int i){
        if(i==1&&ornaments[1].isValid()){
            drawMip(g,ornaments[1],at(18,12,52,52),juce::RectanglePlacement::centred);
        }else{
            const auto colA=i==0?Colour(0xff0b82ff):Colour(0xff3ce8ff);
            const auto colB=i==0?Colour(0xff0058cc):Colour(0xff8e63ff);
            const std::array<float,4> hFrac{0.46f,0.78f,0.96f,0.58f};
            for(int b=0;b<4;++b){
                const float bh=36.0f*hFrac[b];
                const auto bar=at(24.0f+b*10.5f,36.0f-bh*0.5f,5.6f,bh);
                g.setGradientFill(juce::ColourGradient(colA,bar.getTopLeft(),colB,bar.getBottomLeft(),false));
                g.fillRoundedRectangle(bar,bar.getWidth()*0.5f);
            }
        }
        const Colour titleCol=i==0?t.ink:(i==1?Colour(0xfffdf6e2):Colour(0xffffffff));
        write(g,"KEY LAB.",at(75,9,245,42),font(34),titleCol,juce::Justification::centredLeft);
        if(details){
            write(g,u("|   Analyse détaillée"),at(252,16,320,30),font(21),titleCol.withAlpha(0.88f),juce::Justification::centredLeft);
            brandBadge(g,at(585,24,225,26),titleCol.withAlpha(0.92f));
        }else{
            write(g,u("Détection de tonalité et gamme."),at(76,50,255,19),font(12.0f),titleCol.withAlpha(0.82f),juce::Justification::centredLeft);
            brandBadge(g,at(316,24,205,24),titleCol.withAlpha(0.92f));
            const Colour capCol=titleCol.withAlpha(0.76f);
            write(g,"BUS",at(544,12,190,18),font(10.5f),capCol,juce::Justification::centredLeft);
            write(g,"FICHIER",at(756,12,216,18),font(10.5f),capCol,juce::Justification::centredLeft);
        }
        if(i==2&&!details){
            for(int b=0;b<10;++b){
                const float bh=8.f+12.f*std::abs(std::sin(b*0.72f+phase));
                const auto bar=at(20.f+b*8.f,454.f-bh,4.5f,bh);
                g.setColour((b<6?t.primary:t.secondary).withAlpha(0.78f));
                g.fillRoundedRectangle(bar,2.0f);
            }
        }
    }
    void closeDetails(){
        details=false;resized();
        if constexpr(keyLab)kInfo.grabKeyboardFocus();else info.grabKeyboardFocus();
        repaint();
    }
    void showAbout(){
        aboutWindow(JucePlugin_Name);
    }
    double tempo()const{
        const double locked=p.lockedTempo.load(),manual=p.tapTempo.load();
        return locked>0?locked:manual>0?manual:current.f.tempo;
    }
    void tapBeat(){
        const double now=juce::Time::getMillisecondCounterHiRes()*.001;
        if(now-lastTap>2.7){tapCount=0;lastTap=now;return;}
        intervals[tapCount%intervals.size()]=now-lastTap;lastTap=now;++tapCount;
        const auto n=std::min(tapCount,intervals.size());
        auto sorted=intervals;std::sort(sorted.begin(),sorted.begin()+static_cast<int>(n));
        const double measured=60/sorted[n/2];
        if(measured>=25&&measured<=480)p.tapTempo.store(measured);
    }
    void openFiles(){
        chooser=std::make_unique<juce::FileChooser>("Analyser un fichier audio",juce::File{},"*.wav;*.aiff;*.aif;*.flac;*.mp3;*.ogg");
        const int flags=juce::FileBrowserComponent::openMode|juce::FileBrowserComponent::canSelectFiles|
           (keyLab?juce::FileBrowserComponent::canSelectMultipleItems:0);
        chooser->launchAsync(flags,[safe=juce::Component::SafePointer<Editor>(this)](const auto& c){
            if(safe==nullptr)return;
            juce::StringArray paths;for(auto& file:c.getResults())paths.add(file.getFullPathName());
            if(!paths.isEmpty()){safe->batch.clear();safe->p.load(paths);}
        });
    }
    void drawTempo(Graphics& g,const Palette& t,int selected){
        const auto bpm=tempo();
        const auto value=bpm>0?juce::String(bpm,1):u("—");
        drawMip(g,tempoBpm[selected],at(35,76,555,155),juce::RectanglePlacement::stretchToFit);
        write(g,value,at(58,85,365,136),font(88),t.primary);
        write(g,"BPM",at(435,129,117,43),font(24),ColoursNearWhite);
        const juce::String readings[]{
            juce::String(juce::roundToInt(current.f.tempoConfidence*100))+" %",
            "4 / 4",
            bpm>0?juce::String(bpm*.5,1)+"  /  "+juce::String(bpm*2,1):u("—")
        };
        constexpr const char* labels[]{"CONFIANCE","GRILLE","ALTERNATIVES"};
        for(int j=0;j<3;++j){
            const int x=39+j*183;
            drawMip(g,tempoSmall[selected],at(x,302,176,77),juce::RectanglePlacement::stretchToFit);
            write(g,labels[j],at(x,310,176,20),font(12),ColoursNearWhite.withAlpha(.76f));
            write(g,readings[j],at(x,335,176,34),font(22),ColoursNearWhite);
        }
        write(g,current.label,at(616,291,340,49),font(14),t.ink);
        const auto chart=at(39,390,922,57);
        drawMip(g,tempoBeats[selected],chart,juce::RectanglePlacement::stretchToFit);
        constexpr int subdivisions=16;
        const double seconds=juce::Time::getMillisecondCounterHiRes()*.001;
        const auto beat=bpm>0?static_cast<long long>((seconds-lastTap)*bpm/15.0)%subdivisions:-1;
        for(int j=0;j<subdivisions;++j){
            const float x=63+j*56.1f;
            const auto marker=at(x,405,j%4==0?25:20,j%4==0?25:20);
            drawMip(g,j==beat?beatOn[selected]:beatOff[selected],marker,juce::RectanglePlacement::centred);
        }
    }
    void drawConfidenceGauge(Graphics& g,const Palette& t,int i,Rectangle<float> area,float conf,bool forceRing=false){
        const float clamped=std::clamp(conf,0.0f,1.0f);
        if(i==1&&!forceRing){
            const int total=13;
            const int lit=juce::roundToInt(clamped*total);
            const float gap=std::max(1.5f,area.getWidth()*0.024f),w=(area.getWidth()-(total-1)*gap)/total;
            for(int s=0;s<total;++s){
                const auto seg=Rectangle<float>(area.getX()+s*(w+gap),area.getY(),w,area.getHeight());
                if(segConf[1].isValid()){
                    drawMip(g,segConf[1],seg,juce::RectanglePlacement::stretchToFit,s<lit?1.0f:0.20f);
                }else{
                    g.setColour(s<lit?t.primary:t.line.withAlpha(0.35f));
                    g.fillRoundedRectangle(seg,2.0f);
                }
            }
            return;
        }
        const float d=std::min(area.getWidth(),area.getHeight());
        const auto ring=Rectangle<float>(d,d).withCentre(area.getCentre());
        const float stroke=std::max(4.0f,d*0.16f);
        g.setColour(i==0?Colour(0x28102240):Colour(0x40ffffff));
        g.drawEllipse(ring.reduced(stroke*0.5f),stroke);
        if(clamped>0.01f){
            juce::Path arc;
            arc.addCentredArc(ring.getCentreX(),ring.getCentreY(),ring.getWidth()*0.5f-stroke*0.5f,
                ring.getHeight()*0.5f-stroke*0.5f,0.0f,0.0f,clamped*2.0f*pi,true);
            const auto c1=i==0?Colour(0xff0068ff):(i==1?Colour(0xffffc84a):Colour(0xff3ce8ff));
            const auto c2=i==0?Colour(0xff36b9ff):(i==1?Colour(0xffdf8d1a):Colour(0xffcf5eff));
            g.setGradientFill(juce::ColourGradient(c1,ring.getTopLeft(),c2,ring.getBottomRight(),false));
            g.strokePath(arc,juce::PathStrokeType(stroke,juce::PathStrokeType::curved,juce::PathStrokeType::rounded));
        }
    }
    void drawKey(Graphics& g,const Palette& t,int i){
        auto circle=at(26,90,368,368);
        g.setColour(i==0?Colour(0xff081f38):t.glass);g.fillEllipse(circle.reduced(font(14)));
        if(divs[i].isValid())drawMip(g,divs[i],circle.withSizeKeepingCentre(circle.getWidth()*0.91f,circle.getHeight()*0.91f),juce::RectanglePlacement::centred);
        const auto k=activeKey();
        const auto center=circle.getCentre();
        if(k.root>=0){
            for(int n=0;n<12;++n){
                if(fifths[n]==k.root){
                    const float angle=n*pi/6.0f;
                    const auto wPos=center+juce::Point<float>(std::sin(angle),-std::cos(angle))*circle.getWidth()*0.382f;
                    if(sectors[i].isValid()){
                        const float sw=circle.getWidth()*0.23f,sh=circle.getWidth()*0.122f;
                        const auto sr=Rectangle<float>(sw,sh).withCentre(wPos);
                        juce::Graphics::ScopedSaveState ss(g);
                        g.addTransform(juce::AffineTransform::rotation(angle,wPos.x,wPos.y));
                        drawMip(g,sectors[i],sr,juce::RectanglePlacement::stretchToFit);
                    }
                    g.setColour(t.primary.withAlpha(0.32f));
                    g.fillEllipse(Rectangle<float>(font(44),font(44)).withCentre(wPos));
                }
            }
        }
        if(rings[i].isValid())drawMip(g,rings[i],circle,juce::RectanglePlacement::centred);
        const float amplitude=std::clamp(current.f.level*4.4f,0.0f,1.0f);
        auto ball=circle.withSizeKeepingCentre(circle.getWidth()*(.62f+.07f*amplitude),circle.getHeight()*(.62f+.07f*amplitude));
        if(spheres[i].isValid()){
            g.setOpacity(.68f+.32f*amplitude);drawMip(g,spheres[i],ball,juce::RectanglePlacement::centred);g.setOpacity(1);
        }
        for(int n=0;n<12;++n){
            const int note=fifths[n];
            const float angle=n*pi/6.0f;
            const auto pos=center+juce::Point<float>(std::sin(angle),-std::cos(angle))*circle.getWidth()*0.384f;
            const bool tonic=k.root==note;
            if(!tonic&&current.f.chroma[note]>0.25f){
                g.setColour(t.primary.withAlpha(current.f.chroma[note]*0.26f));
                g.fillEllipse(Rectangle<float>(font(28),font(28)).withCentre(pos));
            }
            write(g,n==7?"Db":noteNames[note],Rectangle<float>(font(34),font(26)).withCentre(pos),
                  font(tonic?19.5f:17.5f),tonic?Colour(0xffffffff):Colour(0xfff0f4ff));
        }
        if(amplitude>.015f){
            for(int j=0;j<6;++j){
                const float r=ball.getWidth()*(.18f+j*.050f);
                juce::Path ribbon;
                ribbon.addCentredArc(center.x,center.y,r,r*(.66f+.18f*std::sin(j+phase)),j*.47f,
                     phase+j*.8f,phase+j*.8f+1.45f,true);
                const auto rc=(i==0)?Colour(0xff42c4ff):((j%2?t.primary:t.secondary));
                g.setColour(rc.withAlpha(amplitude*.24f));
                g.strokePath(ribbon,juce::PathStrokeType(font(1.05f)));
            }
            g.setOpacity(1.0f);
        }

        const Colour onCardInk=i==1?Colour(0xfffdf6e2):Colour(0xfff1f7ff);
        const auto mainCard=at(414,90,562,92);
        if(cardKey[i].isValid())drawMip(g,cardKey[i],mainCard,juce::RectanglePlacement::stretchToFit);
        else card(g,mainCard,t.glass,t.primary.withAlpha(.65f));
        write(g,u("TONALITÉ DÉTECTÉE"),at(436,99,260,18),font(11.0f),Colour(0xffdce9ff).withAlpha(0.80f),juce::Justification::centredLeft);
        if(k.root>=0){
            drawTwoToneKey(g,k,at(435,118,480,56).toNearestInt(),font(40),
                           i==0?Colour(0xff1da1ff):(i==1?Colour(0xffffc64d):Colour(0xff3ce8ff)));
        }else{
            write(g,current.label.isNotEmpty()?current.label:inWait,at(436,120,470,50),font(23),Colour(0xffd0def5).withAlpha(0.85f),juce::Justification::centredLeft);
        }

        const auto camCard=at(414,192,224,80);
        if(cardCam[i].isValid())drawMip(g,cardCam[i],camCard,juce::RectanglePlacement::stretchToFit);
        else card(g,camCard,t.glass,t.line);
        const int relative=k.root<0?-1:(k.root+(k.minor?3:9))%12;
        const auto camelot=k.root<0?u("—"):juce::String(camelotMajor[k.minor?relative:k.root])+(k.minor?"A":"B");
        write(g,"CAMELOT",at(422,200,208,18),font(11.0f),onCardInk.withAlpha(0.76f));
        write(g,camelot,at(422,218,208,46),font(34),onCardInk);

        const auto confCard=at(648,192,328,80);
        if(cardConf[i].isValid())drawMip(g,cardConf[i],confCard,juce::RectanglePlacement::stretchToFit);
        else card(g,confCard,t.glass,t.line);
        write(g,"CONFIANCE",at(666,200,150,18),font(11.0f),onCardInk.withAlpha(0.76f));
        write(g,juce::String(juce::roundToInt(current.f.keyConfidence*100))+"%",at(666,218,150,46),font(33),onCardInk);
        drawConfidenceGauge(g,t,i,i==1?at(812,220,146,30):at(888,202,60,60),current.f.keyConfidence);

        const auto relCard=at(414,282,498,36);
        if(cardRel[i].isValid())drawMip(g,cardRel[i],relCard,juce::RectanglePlacement::stretchToFit);
        else card(g,relCard,t.glass,t.line,10);
        write(g,u("TONALITÉ RELATIVE"),at(428,282,165,36),font(11.0f),onCardInk.withAlpha(0.78f),juce::Justification::centredLeft);
        write(g,keyName({relative,!k.minor,0}),at(598,282,294,36),font(20.5f),onCardInk);
        if(relativeFocus){
            g.setColour(t.primary.withAlpha(0.85f));
            g.drawRoundedRectangle(at(918,280,58,40),10.f,1.8f);
        }

        piano(g,t,i,k);

        const auto chCap=k.root<0?u("ACCORDS (—)"):("ACCORDS ("+keyName(k)+")");
        write(g,chCap,at(414,416,130,36),font(10.5f),i==0?t.ink.withAlpha(0.86f):ColoursNearWhite.withAlpha(0.88f),juce::Justification::centredLeft);
    }
    void piano(Graphics& g,const Palette& t,int i,Ranked key){
        constexpr int white[]{5,7,9,11,0,2,4};
        if(kbdTray[i].isValid())drawMip(g,kbdTray[i],at(414,326,562,64),juce::RectanglePlacement::stretchToFit);
        else card(g,at(414,326,562,64),t.glass,t.line,6);
        std::array<int,3> selNotes{-1,-1,-1};
        if(key.root>=0&&selectedChord>=0){
            const auto chords=buildChords(key);
            for(int c=0;c<3;++c)selNotes[c]=(chords[selectedChord].notes[c])%12;
        }
        const auto active=[&](int note){
            if(key.root<0)return false;
            if(selectedChord>=0)return note==selNotes[0]||note==selNotes[1]||note==selNotes[2];
            const auto& scale=key.minor?minorScale:majorScale;
            return std::find(scale.begin(),scale.end(),(note-key.root+12)%12)!=scale.end();
        };
        const float startX=424.f,step=38.7f,kw=36.8f,ky=330.f,kh=54.f;
        for(int k=0;k<14;++k){
            const auto box=at(startX+k*step,ky,kw,kh);
            const int n=white[k%7];
            const bool isOn=active(n);
            const auto& img=isOn?keyWOn[i]:keyWOff[i];
            if(img.isValid())drawMip(g,img,box,juce::RectanglePlacement::stretchToFit);
            else card(g,box,isOn?t.primary.interpolatedWith(ColoursNearWhite,.53f):ColoursNearWhite,t.line,2);
        }
        for(int k=0;k<13;++k){
            const int n=white[k%7];
            if(n==4||n==11)continue;
            const int sharp=(n+1)%12;
            const auto box=at(startX+k*step+kw*0.68f,ky,23.f,32.f);
            const bool isOn=active(sharp);
            const auto& img=isOn?keyBOn[i]:keyBOff[i];
            if(img.isValid())drawMip(g,img,box,juce::RectanglePlacement::stretchToFit);
            else card(g,box,isOn?t.primary:Colour(0xff121927),t.line,2);
        }
        const Colour lblCol=i==0?t.ink.withAlpha(0.88f):ColoursNearWhite.withAlpha(0.90f);
        if(key.root<0){
            for(int k=0;k<9;++k){
                const int n=white[k%7];
                write(g,noteNames[n],at(startX+k*step,392,kw,15),font(10.0f),lblCol.withAlpha(0.6f));
            }
        }else{
            const auto& scale=key.minor?minorScale:majorScale;
            for(int d=0;d<7;++d){
                const int note=(key.root+scale[d])%12;
                const float xSlot=startX+(2.0f+d*1.85f)*step;
                const bool isRoot=(d==0);
                write(g,noteSpelling(note,key),at(xSlot,392,kw,15),font(isRoot?11.0f:10.0f),isRoot?t.primary:lblCol);
            }
        }
    }
    void drawTwoToneKey(Graphics& g,Ranked k,Rectangle<int> tb,float sz,Colour rootCol){
        const juce::String rootStr(noteSpelling(k.root,k));
        const juce::String modeStr(k.minor?" mineur":" majeur");
        const juce::Font fnt(juce::FontOptions(sz,juce::Font::bold));
        juce::GlyphArrangement ga;
        ga.addLineOfText(fnt,rootStr,0.f,0.f);
        const float rootW=ga.getBoundingBox(0,-1,true).getWidth()+sz*0.24f;
        g.setFont(fnt);
        g.setColour(rootCol);
        g.drawText(rootStr,tb,juce::Justification::centredLeft,false);
        g.setColour(Colour(0xfff8fbff));
        g.drawText(modeStr.trimStart(),tb.withTrimmedLeft(static_cast<int>(std::ceil(rootW))),juce::Justification::centredLeft,false);
    }
    void detailKeyLab(Graphics& g,const Palette& t,int i){
        const Colour onCardInk=i==0?t.ink:(i==1?Colour(0xfffdf6e2):Colour(0xffffffff));
        auto wheelArea=at(28,92,226,226);
        g.setColour(i==0?Colour(0xff081f38):t.glass);g.fillEllipse(wheelArea.reduced(font(10)));
        if(rings[i].isValid())drawMip(g,rings[i],wheelArea,juce::RectanglePlacement::centred);
        if(spheres[i].isValid())drawMip(g,spheres[i],wheelArea.withSizeKeepingCentre(wheelArea.getWidth()*0.72f,wheelArea.getHeight()*0.72f),juce::RectanglePlacement::centred);

        const auto k=activeKey();
        const auto mainCard=at(270,92,420,90);
        if(cardKey[i].isValid())drawMip(g,cardKey[i],mainCard,juce::RectanglePlacement::stretchToFit);
        else card(g,mainCard,t.glass,t.line);
        write(g,u("TONALITÉ DÉTECTÉE"),at(290,100,260,18),font(11.0f),Colour(0xffdce9ff).withAlpha(0.80f),juce::Justification::centredLeft);
        if(k.root>=0){
            drawTwoToneKey(g,k,at(290,118,340,54).toNearestInt(),font(38),
                           i==0?Colour(0xff1da1ff):(i==1?Colour(0xffffc64d):Colour(0xff3ce8ff)));
        }else{
            write(g,u("—  En attente"),at(290,120,340,50),font(24),Colour(0xffdce9ff));
        }
        if(btnInfo[i].isValid())drawMip(g,btnInfo[i],at(636,118,34,34),juce::RectanglePlacement::centred);

        const auto dcCard=at(702,92,272,90);
        if(cardDConf[i].isValid())drawMip(g,cardDConf[i],dcCard,juce::RectanglePlacement::stretchToFit);
        else card(g,dcCard,t.glass,t.line);
        write(g,"CONFIANCE",at(718,100,140,18),font(11.0f),onCardInk.withAlpha(0.76f),juce::Justification::centredLeft);
        write(g,juce::String(juce::roundToInt(current.f.keyConfidence*100))+" %",at(718,118,140,48),font(34),onCardInk,juce::Justification::centredLeft);
        drawConfidenceGauge(g,t,i,at(890,104,64,64),current.f.keyConfidence,true);

        const int relative=k.root<0?-1:(k.root+(k.minor?3:9))%12;
        const auto relBox=at(270,190,344,52),bpmBox=at(626,190,348,52);
        if(cardDet[i].isValid()){
            drawMip(g,cardDet[i],relBox,juce::RectanglePlacement::stretchToFit);
            drawMip(g,cardDet[i],bpmBox,juce::RectanglePlacement::stretchToFit);
        }else{card(g,relBox,t.glass,t.line);card(g,bpmBox,t.glass,t.line);}
        write(g,"RELATIVE",at(286,198,90,18),font(10.5f),onCardInk.withAlpha(0.75f),juce::Justification::centredLeft);
        write(g,keyName({relative,!k.minor,0}),at(382,190,218,52),font(21),onCardInk);
        write(g,"BPM",at(644,198,60,18),font(10.5f),onCardInk.withAlpha(0.75f),juce::Justification::centredLeft);
        write(g,current.f.tempo>0?juce::String(juce::roundToInt(current.f.tempo)):u("—"),at(720,190,234,52),font(24),onCardInk);

        const auto gBox=at(270,250,704,40);
        if(cardScale[i].isValid())drawMip(g,cardScale[i],gBox,juce::RectanglePlacement::stretchToFit);
        else card(g,gBox,t.glass,t.line);
        write(g,"GAMME",at(286,250,80,40),font(11.0f),onCardInk.withAlpha(0.78f),juce::Justification::centredLeft);
        juce::String scaleTxt=u("—");
        if(k.root>=0){
            scaleTxt.clear();
            const auto& sc=k.minor?minorScale:majorScale;
            for(int d=0;d<7;++d)scaleTxt+=juce::String(noteSpelling((k.root+sc[d])%12,k))+(d<6?"   ":"");
        }
        write(g,scaleTxt,at(376,250,580,40),font(16.5f),onCardInk);

        write(g,"ALTERNATIVES",at(274,300,110,34),font(11.0f),onCardInk.withAlpha(0.84f),juce::Justification::centredLeft);
        for(int a=1;a<4;++a){
            const auto pill=at(390+(a-1)*195,300,186,34);
            const auto& img=(a==1)?btnAltOn[i]:btnAltOff[i];
            if(img.isValid())drawMip(g,img,pill,juce::RectanglePlacement::stretchToFit);
            else card(g,pill,t.glass,t.line,14);
            const auto alt=current.f.keys[a];
            const int pct=k.root>=0?juce::roundToInt(100*std::max(0.0f,alt.score)/std::max(0.01f,current.f.keys[0].score)):0;
            const auto txt=alt.root>=0?(keyName(alt)+" "+juce::String(pct)+" %"):u("—");
            const Colour pInk=(a==1)?(i==0?Colour(0xfff8fbff):Colour(0xff0b1220)):onCardInk;
            write(g,txt,pill,font(13.0f),pInk);
        }

        const auto profBox=at(28,342,946,114);
        if(cardProf[i].isValid())drawMip(g,cardProf[i],profBox,juce::RectanglePlacement::stretchToFit);
        else card(g,profBox,t.glass,t.line);
        write(g,"PROFIL CHROMATIQUE",at(46,349,200,18),font(11.0f),onCardInk.withAlpha(0.82f),juce::Justification::centredLeft);
        const auto bars=at(240,356,716,74);
        const float bw=bars.getWidth()/12.0f;
        for(size_t b=0;b<12;++b){
            const float val=std::clamp(current.f.chroma[b],0.08f,1.0f);
            const float bh=val*bars.getHeight();
            const auto br=Rectangle<float>(bars.getX()+b*bw+4,bars.getBottom()-bh,bw-8,bh);
            const bool isRoot=static_cast<int>(b)==k.root;
            const auto& bImg=isRoot?barTon[i]:barNote[i];
            if(bImg.isValid())drawMip(g,bImg,br,juce::RectanglePlacement::stretchToFit);
            else{g.setColour(isRoot?t.secondary:t.primary);g.fillRoundedRectangle(br,4.f);}
            write(g,noteSpelling(static_cast<int>(b),k),Rectangle<float>(bars.getX()+b*bw,bars.getBottom()+2,bw,17),font(11.5f),
                  isRoot?t.primary:onCardInk);
        }
    }
    void detail(Graphics& g,const Palette& t){
        card(g,at(24,104,952,339),t.glass,t.line);
        write(g,u("ANALYSE DÉTAILLÉE"),at(156,61,650,32),font(22),t.ink,juce::Justification::centredLeft);
        const auto f=current.f;
        write(g,(tempo()>0?juce::String(tempo(),2)+" BPM":u("—"))+u("   •   ")+juce::String(juce::roundToInt(f.tempoConfidence*100))+" %",at(47,122,452,61),font(32),t.primary);
        write(g,"Comb     "+juce::String(f.comb,1),at(77,198,371,41),font(21),ColoursNearWhite);
        write(g,u("Autocorrélation     ")+juce::String(f.autocorrelation,1),at(77,245,371,41),font(21),ColoursNearWhite);
        write(g,"Kick     "+juce::String(f.kick,1),at(77,292,371,41),font(21),ColoursNearWhite);
        write(g,"ALTERNATIVES",at(548,145,346,45),font(20),t.secondary);
        const auto detected=tempo();
        write(g,"Demi-tempo     "+juce::String(detected*.5,1),at(542,203,350,55),font(21),ColoursNearWhite);
        write(g,"Double     "+juce::String(detected*2,1),at(542,262,350,55),font(21),ColoursNearWhite);
        write(g,u("La confiance mesure la régularité des attaques."),at(92,379,821,39),font(17),ColoursNearWhite);
    }
    void timerCallback()override{
        current=p.snapshot();
        if(p.fileSource.load()&&current.batch.size()>1&&batch.getNumItems()!=static_cast<int>(current.batch.size())){
            batch.clear(juce::dontSendNotification);
            for(size_t i=0;i<current.batch.size();++i)batch.addItem(current.batch[i].first,static_cast<int>(i+1));
            batch.setSelectedId(1,juce::dontSendNotification);
        }
        if(current.f.level>.0002f)phase+=.055f;
        const int roundedTempo=static_cast<int>(std::floor(tempo()+.5));
        if(roundedTempo!=previousTempo){previousTempo=roundedTempo;flip=.86f;}
        else flip=std::max(0.0f,flip-.17f);
        if constexpr(keyLab){
            syncKeyLabSprites();
            const bool list=!details&&p.fileSource.load()&&current.batch.size()>1;
            if(list!=batch.isVisible())resized();
        }else{
            listen.setButtonText(p.playing.load()?"Stop":u("Écouter"));
            const int i=p.skin.load();
            const auto placeSprite=[&,i](SpriteButton& button,int j,const char* name,bool enabled=false){
                button.setSprites(tempoButtons[j][i][0],tempoButtons[j][i][1]);
                button.setActive(enabled);
                button.setLabel(name,i==0?Colour(0xff10263a):Colour(0xff131924),font(j==0?23.f:12.f));
            };
            placeSprite(tap,0,"TAP");
            placeSprite(lock,1,"",p.lockedTempo.load()>0);
            placeSprite(half,2,"HALF");placeSprite(twice,3,"DOUBLE");
            placeSprite(bus,4,"BUS",!p.fileSource.load());placeSprite(open,4,"DROP AUDIO",p.fileSource.load());
            placeSprite(skin,5,"SKIN");placeSprite(about,5,"?");
        }
        repaint();
    }
    inline static const Colour ColoursNearWhite{0xfff5ecff};
    Processor& p;
    Processor::Snapshot current;
    std::array<juce::Image,3> plates,rings,spheres,screws,counter,frame,plaque;
    std::array<juce::Image,3> tempoBpm,tempoSmall,tempoBeats,beatOff,beatOn;
    std::array<std::array<std::array<juce::Image,2>,3>,6> tempoButtons;
    std::array<juce::Image,3> divs,sectors,ornaments,cardKey,cardCam,cardConf,cardRel,kbdTray,cardDet,cardDConf,cardScale,cardProf;
    std::array<juce::Image,3> btnBus,btnFile,btnRel,btnPlay,btnInfo,btnBack,btnSkin,btnChOff,btnChOn,btnAltOff,btnAltOn;
    std::array<juce::Image,3> keyWOff,keyWOn,keyBOff,keyBOn,segConf,barNote,barTon,gauge;
    juce::TextButton info{"i"},back{"Retour"},listen{u("Écouter")},license{"Licence"};
    SpriteButton skin{"Skin"},bus{"Bus"},open{"Drop Audio"},tap{"TAP"},lock{"Lock"},about{"?"},half{"Half"},twice{"Double"};
    SpriteButton kBus{"Bus"},kOpen{"Fichier"},kInfo{"Info"},kBack{"Retour"},kRel{"Relative"},kListen{"Ecouter"},kSkin{"Skin"},kAbout{"?"};
    std::array<SpriteButton,6> kChords;
    juce::ComboBox batch;
    std::unique_ptr<juce::FileChooser> chooser;
    std::array<double,6> intervals{};
    size_t tapCount=0;
    double lastTap=0;
    float phase=0;
    float flip=0;
    int previousTempo=0;
    int selectedChord=-1;
    bool relativeFocus=false;
    bool details=false;
};
juce::AudioProcessorEditor* Processor::createEditor(){return new Editor(*this);}
}
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter(){return new Processor;}
