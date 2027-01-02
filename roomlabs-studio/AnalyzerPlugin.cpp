#include "Interface.h"
#include "Analysis.h"
#include "RLLicense.h"
#include <mutex>

namespace {
using namespace studio;
constexpr bool keyLab=LAB_DEVICE==0;
const juce::String inWait=juce::String::fromUTF8("En attente de signal");
const char* major="majeur";
const char* minor="mineur";
juce::String keyName(Ranked k){return k.root<0?u("—"):juce::String(noteNames[k.root])+" "+(k.minor?minor:major);}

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
        juce::ScopedNoDenormals noDenormals;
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
    rl::License license;
    std::atomic<int> skin{0};
    std::atomic<double> lockedTempo{0},tapTempo{0};
    std::atomic<bool> fileSource{false},playing{false};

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

class SkinBtnLook final : public juce::LookAndFeel_V4 {
public:
    enum class Role { large, small, round, tap, lock };
    juce::Image img0, img1;
    Colour ink{ 0xffeef3ff }, litInk{ 0xffffffff };
    bool drawText = true;
    void drawButtonBackground(Graphics& g, juce::Button& b, const Colour&, bool hover, bool down) override {
        g.setImageResamplingQuality(Graphics::highResamplingQuality);
        const bool lit = down || hover || b.getToggleState();
        const auto& im = (lit && img1.isValid()) ? img1 : img0;
        const auto r = b.getLocalBounds().toFloat();
        if (im.isValid()) {
            g.drawImage(im, r, juce::RectanglePlacement::stretchToFit);
            return;
        }
        g.setColour(lit ? Colour(0xff2c384e) : Colour(0xff1b2230));
        g.fillRoundedRectangle(r.reduced(1.f), 6.f);
    }
    void drawButtonText(Graphics& g, juce::TextButton& b, bool hover, bool down) override {
        if (!drawText) return;
        const bool lit = down || hover || b.getToggleState();
        g.setColour(lit ? litInk : ink);
        g.setFont(juce::Font(juce::FontOptions(std::max(12.f, b.getHeight() * 0.42f), juce::Font::bold)));
        g.drawFittedText(b.getButtonText(), b.getLocalBounds().reduced(6, 2), juce::Justification::centred, 1);
    }
};

class Editor final:public LabEditor,private juce::Timer,public juce::FileDragAndDropTarget {
public:
    Editor(Processor& processor):LabEditor(processor,2),p(processor){
        design(1000,500);
        for(int i=0;i<3;++i){
            plates[i]=asset("panel",i);rings[i]=asset("ring",i);spheres[i]=asset("sphere",i);
            screws[i]=asset("screw",i);counter[i]=asset("counter",i);frame[i]=asset("veil",i);plaque[i]=asset("tag",i);
            btnLarge0[i]=asset("bouton_large_0_",i);btnLarge1[i]=asset("bouton_large_1_",i);
            btnSmall0[i]=asset("bouton_petit_0_",i);btnSmall1[i]=asset("bouton_petit_1_",i);
            btnRound0[i]=asset("bouton_rond_0_",i); btnRound1[i]=asset("bouton_rond_1_",i);
            if constexpr(keyLab){
                cadreTone[i]=asset("cadre_tonalite_",i);cadreSmall[i]=asset("cadre_petit_",i);
                cadreRel[i]=asset("cadre_relative_",i);cadreKeys[i]=asset("cadre_clavier_",i);
                wKey0[i]=asset("touche_blanche_0_",i);wKey1[i]=asset("touche_blanche_1_",i);
                bKey0[i]=asset("touche_noire_0_",i);  bKey1[i]=asset("touche_noire_1_",i);
                ledOff[i]=asset("led_0_",i);ledOn[i]=asset("led_1_",i);
            }else{
                cadreBpm[i]=asset("cadre_bpm_",i);cadreSmall[i]=asset("cadre_petit_",i);
                cadrePulse[i]=asset("cadre_pulsation_",i);
                tap0[i]=asset("bouton_tap_0_",i);tap1[i]=asset("bouton_tap_1_",i);
                lock0[i]=asset("bouton_lock_0_",i);lock1[i]=asset("bouton_lock_1_",i);
                ledOff[i]=asset("led_temps_0_",i);ledOn[i]=asset("led_temps_1_",i);
            }
        }
        lookLarge.drawText=true; lookSmall.drawText=true; lookRound.drawText=true;
        lookTap.drawText=true; lookLock.drawText=false;
        info.setLookAndFeel(&lookRound);
        skin.setLookAndFeel(&lookSmall); about.setLookAndFeel(&lookSmall); license.setLookAndFeel(&lookSmall);
        back.setLookAndFeel(&lookLarge); bus.setLookAndFeel(&lookLarge); open.setLookAndFeel(&lookLarge); listen.setLookAndFeel(&lookLarge);
        tap.setLookAndFeel(&lookTap); lock.setLookAndFeel(&lookLock);
        lock.setTooltip(u("Verrouiller / déverrouiller le tempo"));

        for(auto* c:std::array<juce::Component*,11>{&info,&back,&skin,&bus,&open,&tap,&lock,&listen,&batch,&about,&license})addChildComponent(*c);
        addAndMakeVisible(info);addAndMakeVisible(skin);addAndMakeVisible(bus);addAndMakeVisible(open);addAndMakeVisible(about);
        info.setTooltip(juce::String::fromUTF8("Voir l’analyse détaillée"));info.onClick=[this]{details=true;resized();back.grabKeyboardFocus();repaint();};
        back.onClick=[this]{closeDetails();};
        skin.onClick=[this]{p.skin.store((p.skin.load()+1)%3);applySkinLook();repaint();};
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
        setWantsKeyboardFocus(true);startSize();applySkinLook();refresh();updateTimer();
    }
    ~Editor()override{
        stopTimer();p.license.closePanel();
        for(auto* b:{&info,&skin,&about,&license,&back,&bus,&open,&listen,&tap,&lock})b->setLookAndFeel(nullptr);
    }
    bool isInterestedInFileDrag(const juce::StringArray& files)override{return files.size()>0;}
    void filesDropped(const juce::StringArray& files,int,int)override{batch.clear();p.load(files);}
    bool keyPressed(const juce::KeyPress& k)override{
        if(k==juce::KeyPress::escapeKey&&details){closeDetails();return true;}return false;
    }
    void resized()override{
        place(skin,24,458,96,30);place(about,128,458,48,30);place(license,184,458,76,30);
        info.setVisible(!details);back.setVisible(details);
        place(back,28,64,116,32);
        tap.setVisible(!keyLab&&!details);lock.setVisible(!keyLab&&!details);
        listen.setVisible(keyLab&&!details&&p.fileSource.load());
        batch.setVisible(keyLab&&!details&&current.batch.size()>1);
        bus.setVisible(!details);open.setVisible(!details);
        if constexpr(keyLab){
            place(info,916,120,34,34);place(open,780,50,186,34);place(bus,612,50,156,34);
            place(listen,868,420,96,28);place(batch,554,420,302,28);
        }else{
            place(info,486,124,36,36);place(tap,44,376,174,64);place(lock,230,376,72,64);
            place(bus,588,382,166,52);place(open,766,382,200,52);
        }
    }
    void paint(Graphics& g)override{
        const int i=p.skin.load();const auto theme=colors(i);
        g.setImageResamplingQuality(Graphics::highResamplingQuality);
        g.fillAll(theme.background);
        if(plates[i].isValid())g.drawImage(plates[i],at(0,0,1000,500),juce::RectanglePlacement::stretchToFit);
        const auto title=keyLab?"KEY LAB":"TEMPO LAB";
        write(g,title,at(26,10,420,44),font(36),theme.ink,juce::Justification::centredLeft);
        write(g,u(keyLab?"DÉTECTION DE TONALITÉ":"DÉTECTION DE TEMPO"),at(28,54,420,20),std::max(12.f,font(13)),theme.ink,juce::Justification::centredLeft);
        if constexpr(keyLab){
            const bool active=current.f.level>.0002f;
            const auto& ledImg=active?ledOn[i]:ledOff[i];
            if(ledImg.isValid())g.drawImage(ledImg,at(222,22,20,20),juce::RectanglePlacement::centred);
        }
        logo(g,at(786,14,184,28),theme.ink);
        if(details){detail(g,theme);return;}
        if constexpr(keyLab)drawKey(g,theme,i);else drawTempo(g,theme,i);
    }

private:
    void closeDetails(){details=false;resized();info.grabKeyboardFocus();repaint();}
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
        const auto bpmBox=at(34,92,496,124);
        if(cadreBpm[selected].isValid())g.drawImage(cadreBpm[selected],bpmBox,juce::RectanglePlacement::stretchToFit);
        else card(g,bpmBox,selected==0?Colour(0xff0b1c36):t.glass,t.line);
        const auto bpm=tempo();const auto n=bpm>0?juce::String(static_cast<int>(std::floor(bpm+.5))):u("—");
        if(selected==1){
            if(counter[selected].isValid())g.drawImage(counter[selected],at(46,102,430,104),juce::RectanglePlacement::stretchToFit);
            const auto digits=bpm>0?n.paddedLeft('0',3):juce::String("---");
            for(int j=0;j<3;++j) {
                const auto panel=at(60+j*104,108,94,90);
                card(g,panel,Colour(0xff211810),Colour(0xff8a6232),5);
                const auto glyph=juce::String::charToString(digits[j]);
                const float f=std::max(.17f,1.0f-flip*.77f);
                write(g,glyph,panel.withSizeKeepingCentre(panel.getWidth(),panel.getHeight()*f),font(74)*f,t.primary);
                g.setColour(Colour(0xff090705).withAlpha(.62f));g.drawHorizontalLine(int(panel.getCentreY()),panel.getX(),panel.getRight());
            }
        }else write(g,n,at(54,96,340,114),font(82),t.primary);
        write(g,"BPM",at(400,122,82,64),font(22),ColoursNearWhite);

        const auto altBox=at(546,92,420,124);
        if(cadreSmall[selected].isValid())g.drawImage(cadreSmall[selected],altBox,juce::RectanglePlacement::stretchToFit);
        else card(g,altBox,selected==0?Colour(0xff0b1c36):t.glass,t.line);
        write(g,bpm>0?juce::String(bpm*.5,1)+"   HALF":u("—   HALF"),at(570,100,360,38),font(24),t.primary);
        write(g,bpm>0?juce::String(bpm*2,1)+"   DOUBLE":u("—   DOUBLE"),at(570,140,360,38),font(24),t.secondary);
        write(g,"CONFIANCE  "+juce::String(juce::roundToInt(current.f.tempoConfidence*100))+" %",at(570,180,360,26),std::max(12.f,font(13)),ColoursNearWhite.withAlpha(.88f));

        const auto chart=at(34,226,932,136);
        if(cadrePulse[selected].isValid())g.drawImage(cadrePulse[selected],chart,juce::RectanglePlacement::stretchToFit);
        else card(g,chart,t.glass,t.primary.withAlpha(.60f));
        const int beatIdx=bpm>0?static_cast<int>(std::fmod(phase*2.5f,16.f)):0;
        for(int k=0;k<16;++k){
            const bool lit=bpm>0&&k==beatIdx;
            const auto& bLed=(lit&&ledOn[selected].isValid())?ledOn[selected]:ledOff[selected];
            const auto lr=at(58+k*56.5f,236,18,18);
            if(bLed.isValid())g.drawImage(bLed,lr,juce::RectanglePlacement::centred);
            else{g.setColour(lit?t.primary:t.line);g.fillEllipse(lr);}
        }
        const auto inner=at(48,262,904,88);
        g.setColour(t.line);g.drawHorizontalLine(int(inner.getCentreY()),inner.getX(),inner.getRight());
        for(size_t j=0;j<current.f.waveform.size();++j){
            const float x=inner.getX()+inner.getWidth()*(j+.5f)/current.f.waveform.size();
            const float y=std::min(.46f,std::sqrt(current.f.waveform[j])*.63f)*inner.getHeight();
            g.setColour(t.primary);g.drawLine(x,inner.getCentreY()-y,x,inner.getCentreY()+y,1.15f);
        }
        const auto& onsets=current.f.onsets;
        const auto last=std::find_if(onsets.rbegin(),onsets.rend(),[](float s){return s>.5f;});
        if(bpm>0&&last!=onsets.rend()&&std::distance(onsets.rbegin(),last)<95){
            const float beat=6000/static_cast<float>(bpm);
            for(float index=static_cast<float>(std::distance(last,onsets.rend())-1);index>=0;index-=beat){
                const float x=inner.getX()+inner.getWidth()*(index+.5f)/onsets.size();
                g.setColour(t.primary.withAlpha(.68f));g.drawVerticalLine(static_cast<int>(x),inner.getY()+2,inner.getBottom()-2);
            }
        }
        card(g,at(316,386,256,42),t.glass,t.line,8);
        write(g,p.fileSource.load()?current.label:u("Signal bus prêt"),at(322,386,244,42),std::max(12.f,font(13)),ColoursNearWhite);
    }
    void drawKey(Graphics& g,const Palette& t,int i){
        auto circle=at(35,91,366,366);
        g.setColour(t.glass);g.fillEllipse(circle);
        if(rings[i].isValid())g.drawImage(rings[i],circle,juce::RectanglePlacement::centred);
        const float amplitude=std::clamp(current.f.level*4.4f,0.0f,1.0f);
        auto ball=circle.withSizeKeepingCentre(circle.getWidth()*(.65f+.08f*amplitude),circle.getHeight()*(.65f+.08f*amplitude));
        if(spheres[i].isValid()){
            g.setOpacity(.63f+.37f*amplitude);g.drawImage(spheres[i],ball,juce::RectanglePlacement::centred);g.setOpacity(1);
        }
        const auto center=circle.getCentre();
        for(int n=0;n<12;++n){
            const int note=fifths[n];
            const float angle=n*pi/6;
            const auto pos=center+juce::Point<float>(std::sin(angle),-std::cos(angle))*circle.getWidth()*.425f;
            const bool tonic=current.f.keys[0].root==note;
            if(tonic||current.f.chroma[note]>.18f){
                g.setColour((tonic?t.secondary:t.primary).withAlpha(tonic?.8f:current.f.chroma[note]*.42f));
                g.fillEllipse(Rectangle<float>(font(27),font(27)).withCentre(pos));
            }
            write(g,n==7?"Db":noteNames[note],Rectangle<float>(font(32),font(26)).withCentre(pos),font(17),ColoursNearWhite);
        }
        if(amplitude>.015f)for(int j=0;j<7;++j){
            const float r=ball.getWidth()*(.18f+j*.050f);
            juce::Path ribbon;
            ribbon.addCentredArc(center.x,center.y,r,r*(.66f+.18f*std::sin(j+phase)),j*.47f,
                 phase+j*.8f,phase+j*.8f+1.53f,true);
            g.setColour((j%2?t.primary:t.secondary).withAlpha(amplitude*.51f));g.strokePath(ribbon,juce::PathStrokeType(font(1.35f)));
        }
        const auto k=current.f.keys[0];
        if(cadreTone[i].isValid())g.drawImage(cadreTone[i],at(426,94,540,92),juce::RectanglePlacement::stretchToFit);
        else card(g,at(426,94,540,92),t.glass,t.primary.withAlpha(.65f));
        write(g,keyName(k),at(450,104,450,68),font(42),ColoursNearWhite,juce::Justification::centredLeft);
        const int relative=k.root<0?-1:(k.root+(k.minor?3:9))%12;
        if(cadreSmall[i].isValid()){
            g.drawImage(cadreSmall[i],at(426,194,264,84),juce::RectanglePlacement::stretchToFit);
            g.drawImage(cadreSmall[i],at(702,194,264,84),juce::RectanglePlacement::stretchToFit);
        }else{
            card(g,at(426,194,264,84),t.glass,t.line);card(g,at(702,194,264,84),t.glass,t.line);
        }
        const auto camelot=k.root<0?u("—"):juce::String(camelotMajor[k.minor?relative:k.root])+(k.minor?"A":"B");
        write(g,"CAMELOT   "+camelot,at(436,204,244,64),font(19),ColoursNearWhite);
        write(g,"CONFIANCE   "+juce::String(juce::roundToInt(current.f.keyConfidence*100))+" %",at(710,204,248,64),font(18),ColoursNearWhite);
        if(cadreRel[i].isValid())g.drawImage(cadreRel[i],at(426,284,540,36),juce::RectanglePlacement::stretchToFit);
        write(g,"RELATIVE   "+keyName({relative,!k.minor,0}),at(438,284,516,36),font(17),cadreRel[i].isValid()?ColoursNearWhite:t.ink);
        piano(g,t,k,i);
        if(!batch.isVisible())write(g,p.fileSource.load()?current.label:u("Prêt • Bus audio"),at(430,446,420,24),std::max(12.f,font(13)),t.ink,juce::Justification::centredLeft);
    }
    void piano(Graphics& g,const Palette& t,Ranked key,int skinIdx){
        constexpr int white[]{0,2,4,5,7,9,11};
        const auto active=[&](int note){
            if(key.root<0)return false;const auto& scale=key.minor?minorScale:majorScale;
            return std::find(scale.begin(),scale.end(),(note-key.root+12)%12)!=scale.end();
        };
        if(cadreKeys[skinIdx].isValid())g.drawImage(cadreKeys[skinIdx],at(426,326,540,94),juce::RectanglePlacement::stretchToFit);
        for(int i=0;i<14;++i){
            auto box=at(436+i*37.2f,333,35.8f,78.f);
            const int n=white[i%7];
            const bool on=active(n);
            const auto& wk=(on&&wKey1[skinIdx].isValid())?wKey1[skinIdx]:wKey0[skinIdx];
            if(wk.isValid())g.drawImage(wk,box,juce::RectanglePlacement::stretchToFit);
            else card(g,box,on?t.primary.interpolatedWith(ColoursNearWhite,.53f):ColoursNearWhite,t.line,2);
            if(on)write(g,noteNames[n],box.withTrimmedTop(box.getHeight()*.64f),std::max(12.f,font(12)),Colour(0xff101c30));
        }
        for(int i=0;i<13;++i)if(i%7!=2&&i%7!=6){
            const int n=white[i%7]+1;
            const bool on=active(n);
            const auto br=at(461+i*37.2f,333,23.f,47.f);
            const auto& bk=(on&&bKey1[skinIdx].isValid())?bKey1[skinIdx]:bKey0[skinIdx];
            if(bk.isValid())g.drawImage(bk,br,juce::RectanglePlacement::stretchToFit);
            else card(g,br,on?t.primary:Colour(0xff121927),t.line,2);
        }
        if(key.root>=0){
            const auto& scale=key.minor?minorScale:majorScale;
            juce::String chords;
            for(int i=0;i<7;++i){
                const int root=(key.root+scale[i])%12;
                const int third=(scale[(i+2)%7]-scale[i]+12)%12;
                const int fifth=(scale[(i+4)%7]-scale[i]+12)%12;
                chords+=juce::String(noteNames[root])+(fifth==6?"dim":third==3?"m":"")+"   ";
            }
            write(g,chords,at(430,422,534,22),std::max(12.f,font(13)),t.ink);
        }
    }
    void detail(Graphics& g,const Palette& t){
        card(g,at(24,104,952,339),t.glass,t.line);
        write(g,u("ANALYSE DÉTAILLÉE"),at(156,61,650,32),font(22),t.ink,juce::Justification::centredLeft);
        if constexpr(keyLab){
            const auto k=current.f.keys[0];
            write(g,keyName(k)+u("  •  ")+juce::String(juce::roundToInt(current.f.keyConfidence*100))+" %",at(49,121,420,45),font(31),t.primary);
            write(g,"Temperley  "+keyName(current.f.alternateMethod),at(57,175,396,40),font(17),ColoursNearWhite);
            write(g,u("Tempo estimé  ")+juce::String(current.f.tempo,1)+" BPM",at(57,217,396,35),font(15),ColoursNearWhite);
            for(int i=1;i<4;++i){
                const auto alternative=current.f.keys[i];
                write(g,keyName(alternative)+"  "+juce::String(juce::roundToInt(100*std::max(0.0f,alternative.score)/std::max(.01f,k.score)))+" % relatif",
                    at(51,259+(i-1)*35,408,32),font(15),ColoursNearWhite);
            }
            const auto r=at(487,162,454,203);
            for(size_t i=0;i<12;++i){
                const float w=r.getWidth()/12,hh=current.f.chroma[i]*r.getHeight();
                g.setColour(static_cast<int>(i)==k.root?t.secondary:t.primary);
                g.fillRect(r.getX()+i*w+3,r.getBottom()-hh,w-7,hh);
                write(g,noteNames[i],{r.getX()+i*w,r.getBottom()+8,w,20},font(12),ColoursNearWhite);
            }
        }else{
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
    }
    void visibilityChanged()override{updateTimer();}
    void parentHierarchyChanged()override{updateTimer();}
    void updateTimer(){if(isShowing())startTimerHz(25);else stopTimer();}
    void applySkinLook(){
        const int s=juce::jlimit(0,2,p.skin.load());
        const Colour ink(s==0?0xff142e50:(s==1?0xffffe8b3:0xffe8ddff));
        lookLarge.img0=btnLarge0[s]; lookLarge.img1=btnLarge1[s]; lookLarge.ink=ink; lookLarge.litInk=ColoursNearWhite;
        lookSmall.img0=btnSmall0[s]; lookSmall.img1=btnSmall1[s]; lookSmall.ink=ink; lookSmall.litInk=ColoursNearWhite;
        lookRound.img0=btnRound0[s]; lookRound.img1=btnRound1[s]; lookRound.ink=ink; lookRound.litInk=ColoursNearWhite;
        lookTap.img0=tap0[s]; lookTap.img1=tap1[s]; lookTap.ink=ink; lookTap.litInk=ColoursNearWhite;
        lookLock.img0=lock0[s]; lookLock.img1=lock1[s]; lookLock.ink=ink; lookLock.litInk=ColoursNearWhite;
        for(auto* b:{&info,&skin,&about,&license,&back,&bus,&open,&listen,&tap,&lock})b->repaint();
    }
    void timerCallback()override{
        if(!isShowing())return;
        refresh();
    }
    void refresh(){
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
        listen.setButtonText(p.playing.load()?"Stop":u("Écouter"));
        lock.setToggleState(p.lockedTempo.load()>0,juce::dontSendNotification);
        if constexpr(keyLab){
            const bool show=!details&&p.fileSource.load(),list=show&&current.batch.size()>1;
            if(show!=listen.isVisible()||list!=batch.isVisible())resized();
        }
        repaint();
    }
    inline static const Colour ColoursNearWhite{0xfff5ecff};
    Processor& p;
    Processor::Snapshot current;
    SkinBtnLook lookLarge, lookSmall, lookRound, lookTap, lookLock;
    std::array<juce::Image,3> plates,rings,spheres,screws,counter,frame,plaque;
    std::array<juce::Image,3> btnLarge0,btnLarge1,btnSmall0,btnSmall1,btnRound0,btnRound1,ledOff,ledOn;
    std::array<juce::Image,3> cadreTone,cadreSmall,cadreRel,cadreKeys,wKey0,wKey1,bKey0,bKey1;
    std::array<juce::Image,3> cadreBpm,cadrePulse,tap0,tap1,lock0,lock1;
    juce::TextButton info{"i"},back{"Retour"},skin{"Skin"},bus{"Bus"},open{"Drop Audio"},tap{"TAP"},lock{"Lock"},listen{u("Écouter")},about{"?"},license{"Licence"};
    juce::ComboBox batch;
    std::unique_ptr<juce::FileChooser> chooser;
    std::array<double,6> intervals{};
    size_t tapCount=0;
    double lastTap=0;
    float phase=0;
    float flip=0;
    int previousTempo=0;
    bool details=false;
};
juce::AudioProcessorEditor* Processor::createEditor(){return new Editor(*this);}
}
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter(){return new Processor;}
