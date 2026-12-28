#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_gui_extra/juce_gui_extra.h>
#include "BinaryData.h"
#include "RLLicense.h"
#include "Synth.h"
#include <cstring>

namespace {
struct Control { const char* id; const char* name; float low,high,step,initial; };
constexpr std::array controls {
    Control{"bank","Banque",0,19,1,0}, Control{"preset","Preset",0,19,1,0},
    Control{"pulse","Pulse",0,1,.001f,1}, Control{"wave","Wave",0,1,.001f,1},
    Control{"noise","Noise",0,1,.001f,1}, Control{"master","Master",0,1,.001f,.72f},
    Control{"color","Caractere",-1,1,.001f,0}, Control{"filter","Filtre",.1f,1,.001f,1},
    Control{"attack","Attaque",.15f,3,.001f,1}, Control{"release","Relachement",.15f,3,.001f,1},
    Control{"lofi","Lo-Fi",0,1,1,0},Control{"mono","Mono",0,1,1,0},Control{"gameVolume","Volume du jeu",0,1,.001f,.35f}
};
juce::AudioProcessorValueTreeState::ParameterLayout layout() {
    juce::AudioProcessorValueTreeState::ParameterLayout result;
    for(const auto& p:controls)
        result.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{p.id,1},p.name,
                    juce::NormalisableRange<float>{p.low,p.high,p.step},p.initial));
    return result;
}

class Processor final:public juce::AudioProcessor {
public:
    Processor():AudioProcessor(BusesProperties().withOutput("Output",juce::AudioChannelSet::stereo(),true)),
                state(*this,nullptr,"RetroTape",layout()) {
        for(size_t i=0;i<controls.size();++i)values[i]=state.getRawParameterValue(controls[i].id);
    }
    const juce::String getName() const override{return "Retro Tape";}
    bool acceptsMidi() const override{return true;}
    bool producesMidi() const override{return false;}
    bool isMidiEffect() const override{return false;}
    double getTailLengthSeconds() const override{return 1.6;}
    int getNumPrograms() override{return 1;}
    int getCurrentProgram() override{return 0;}
    void setCurrentProgram(int) override{}
    const juce::String getProgramName(int) override{return "Current";}
    void changeProgramName(int,const juce::String&) override{}
    bool hasEditor() const override{return true;}
    juce::AudioProcessorEditor* createEditor() override;
    bool isBusesLayoutSupported(const BusesLayout& b) const override {
        const auto out=b.getMainOutputChannelSet();
        return out==juce::AudioChannelSet::mono()||out==juce::AudioChannelSet::stereo();
    }
    void prepareToPlay(double sr,int) override {
        rate=static_cast<float>(std::max(sr,1.0)); synth.prepare(sr); audition.prepare(sr);
        previewSamples=0;fxEnv=0;fxPhase=0;
    }
    void releaseResources() override{}
    void reset() override {synth.allOff(true);audition.allOff(true);previewSamples=0;fxEnv=0;}
    void processBlock(juce::AudioBuffer<float>& buffer,juce::MidiBuffer& midi) override {
        juce::ScopedNoDenormals denormals;
        buffer.clear();
        const int channels=buffer.getNumChannels();
        if(channels==0)return;
        if(!license.allowed()){synth.allOff(true);audition.allOff(true);return;}
        const retro::Params p=read();
        const int request=preview.exchange(-1,std::memory_order_relaxed);
        if(request>=0) {
            audition.allOff(true);
            auditionParams=p;
            auditionParams.game=(request>>5)&31;
            auditionParams.preset=request&31;
            auditionParams.character=static_cast<float>(request>>10)*.001f-1.0f;
            audition.noteOn(60,0,.76f,false);
            previewSamples=static_cast<int>(rate*.44f);
        }
        const int sound=gameSound.exchange(-1,std::memory_order_relaxed);
        if(sound>=0){fxEnv=1;fxFreq=sound==1?880.0f:164.0f;fxPhase=0;}
        const float fxDecay=std::exp(-26/rate),fxGain=.056f*values[12]->load();
        auto event=midi.begin();
        const auto end=midi.end();
        float peak=0;
        for(int i=0;i<buffer.getNumSamples();++i) {
            while(event!=end&&(*event).samplePosition<=i) {
                const auto data=*event;
                ++event;
                if(data.numBytes>3)continue;
                const auto message=data.getMessage();
                if(message.isNoteOn()) synth.noteOn(message.getNoteNumber(),message.getChannel(),message.getFloatVelocity(),p.mono);
                else if(message.isNoteOff()) synth.noteOff(message.getNoteNumber(),message.getChannel());
                else if(message.isAllNotesOff()||message.isAllSoundOff()) synth.allOff(message.isAllSoundOff());
            }
            if(previewSamples>0&&--previewSamples==0)audition.noteOff(60,0);
            auto signal=synth.sample(p);
            const auto extra=audition.sample(auditionParams);
            fxPhase=std::fmod(fxPhase+fxFreq/rate,1.0f);
            fxEnv*=fxDecay;
            if(fxEnv<.0001f)fxEnv=0;
            const float eventAudio=(fxPhase<.4f?1.0f:-1.0f)*fxEnv*fxGain;
            for(size_t ch=0;ch<signal.size();++ch)
                signal[ch]=std::clamp(signal[ch]+extra[ch]*.44f+eventAudio,-.88f,.88f);
            buffer.setSample(0,i,channels==1?(signal[0]+signal[1])*.5f:signal[0]);
            if(channels>1)buffer.setSample(1,i,signal[1]);
            peak=std::max(peak,std::max(std::abs(signal[0]),std::abs(signal[1])));
        }
        meter.store(peak,std::memory_order_relaxed);
    }
    void getStateInformation(juce::MemoryBlock& block) override {
        auto tree=state.copyState();tree.setProperty("skin",skin.load(),nullptr);
        if(auto xml=tree.createXml())copyXmlToBinary(*xml,block);
    }
    void setStateInformation(const void* bytes,int size) override {
        if(auto xml=getXmlFromBinary(bytes,size);xml&&xml->hasTagName(state.state.getType())){
            auto tree=juce::ValueTree::fromXml(*xml);skin.store(juce::jlimit(0,2,static_cast<int>(tree.getProperty("skin",0))));
            state.replaceState(tree);
        }
    }
    juce::var params() const {
        auto obj=std::make_unique<juce::DynamicObject>();
        for(size_t i=0;i<controls.size();++i)obj->setProperty(controls[i].id,values[i]->load());
        obj->setProperty("skin",skin.load());
        return juce::var(obj.release());
    }
    juce::AudioProcessorValueTreeState state;
    rl::License license;
    std::atomic<int> skin{0},preview{-1},gameSound{-1};
    std::atomic<float> meter{0};
private:
    retro::Params read() const {
        return {static_cast<int>(values[0]->load()),static_cast<int>(values[1]->load()),values[2]->load(),values[3]->load(),
            values[4]->load(),values[5]->load(),values[6]->load(),values[7]->load(),values[8]->load(),values[9]->load(),
            values[11]->load()>.5f,values[10]->load()>.5f};
    }
    retro::Synth synth,audition;
    retro::Params auditionParams;
    std::array<std::atomic<float>*,controls.size()> values{};
    float rate=48000,fxEnv=0,fxFreq=220,fxPhase=0;
    int previewSamples=0;
};

juce::PropertiesFile& profile() {
    static juce::PropertiesFile file([]{
        juce::PropertiesFile::Options option;
        option.applicationName="Retro Tape";option.filenameSuffix="xml";option.folderName="Room Labs Audio";
        option.osxLibrarySubFolder="Application Support";option.millisecondsBeforeSaving=-1;
        return option;
    }());
    return file;
}
using Browser=juce::WebBrowserComponent;

class Editor final:public juce::AudioProcessorEditor,private juce::Timer {
public:
    explicit Editor(Processor& processor):AudioProcessorEditor(processor),p(processor),web(options()) {
        addAndMakeVisible(web);setWantsKeyboardFocus(true);setResizable(true,true);setResizeLimits(460,360,2600,1700);
        const auto* display=juce::Desktop::getInstance().getDisplays().getPrimaryDisplay();
        const auto area=display?display->userArea:juce::Rectangle<int>{0,0,1050,760};
        const int w=juce::jmin(660,juce::roundToInt(area.getWidth()*.56));
        setSize(w,juce::jmin(655,juce::roundToInt(w/1.129+74)));
        p.license.start();
        web.goToURL(Browser::getResourceProviderRoot());
        startTimerHz(20);
    }
    ~Editor() override {p.license.closePanel();}
    void resized() override {web.setBounds(getLocalBounds());}
private:
    Browser::Options options() {
        auto opts=Browser::Options{}.withNativeIntegrationEnabled()
            .withResourceProvider([](const juce::String& url)->std::optional<Browser::Resource>{
                const auto name=url=="/"?juce::String("index.html"):url.fromLastOccurrenceOf("/",false,false);
                for(int i=0;i<BinaryData::namedResourceListSize;++i){
                    if(name!=BinaryData::originalFilenames[i])continue;
                    int count=0;const char* data=BinaryData::getNamedResource(BinaryData::namedResourceList[i],count);
                    if(!data||count<=0)return std::nullopt;
                    std::vector<std::byte> bytes(static_cast<size_t>(count));std::memcpy(bytes.data(),data,bytes.size());
                    return Browser::Resource{std::move(bytes),name.endsWith(".html")?"text/html; charset=utf-8":
                       name.endsWith(".js")?"text/javascript; charset=utf-8":"image/png"};
                }
                return std::nullopt;
            })
            .withNativeFunction("state",[this](const auto&,auto done){done(p.params());})
            .withNativeFunction("param",[this](const auto& a,auto done){
                if(a.size()==2)if(auto* parameter=p.state.getParameter(a[0].toString())){
                    parameter->beginChangeGesture();
                    parameter->setValueNotifyingHost(parameter->convertTo0to1(static_cast<float>(a[1])));
                    parameter->endChangeGesture();
                }
                done({});
            })
            .withNativeFunction("skin",[this](const auto& a,auto done){if(a.size()==1)p.skin.store(juce::jlimit(0,2,static_cast<int>(a[0])));done({});})
            .withNativeFunction("audition",[this](const auto& a,auto done){
                if(a.size()==3){
                    const int game=juce::jlimit(0,19,static_cast<int>(a[0]));
                    const int patch=juce::jlimit(0,19,static_cast<int>(a[1]));
                    const int character=juce::roundToInt((1+juce::jlimit(-1.0f,1.0f,static_cast<float>(a[2])))*1000);
                    p.preview.store(patch|(game<<5)|(character<<10));
                }
                done({});
            })
            .withNativeFunction("sound",[this](const auto& a,auto done){if(a.size()==1)p.gameSound.store(juce::jlimit(0,1,static_cast<int>(a[0])));done({});})
            .withNativeFunction("getProfile",[](const auto&,auto done){done(profile().getValue("arcade","{}"));})
            .withNativeFunction("setProfile",[](const auto& a,auto done){
                bool ok=false;
                if(a.size()==1&&a[0].isString()&&a[0].toString().length()<=98304){
                    profile().setValue("arcade",a[0]);ok=profile().saveIfNeeded();
                }
                done(ok);
            })
            .withNativeFunction("license",[this](const auto& a,auto done){
                if(a.size()==1)p.license.showPanel(*this);
                done(p.license.status());
            })
            .withNativeFunction("fullscreen",[this](const auto& a,auto done){
                const bool on=a.size()==1&&static_cast<bool>(a[0]);
                if(auto* window=findParentComponentOfClass<juce::ResizableWindow>();
                   window&&window->isOnDesktop()&&p.wrapperType==juce::AudioProcessor::wrapperType_Standalone){
                    window->setFullScreen(on);
                } else if(on&&!expanded){
                    original=getLocalBounds();
                    if(const auto* display=juce::Desktop::getInstance().getDisplays().getDisplayForRect(getScreenBounds()))
                        setSize(juce::jmin(2400,display->userArea.getWidth()),juce::jmin(1600,display->userArea.getHeight()));
                } else if(!on&&expanded&&!original.isEmpty()){setSize(original.getWidth(),original.getHeight());}
                expanded=on;done(true);
            });
#if JUCE_WINDOWS
        opts=opts.withBackend(Browser::Options::Backend::webview2);
#endif
        return opts;
    }
    void timerCallback() override {
        if(!isShowing())return;
        auto state=p.params();auto json=juce::JSON::toString(state,true);
        if(json!=last){
            last=json;web.emitEventIfBrowserIsVisible("params",state);
        }
        web.emitEventIfBrowserIsVisible("meter",p.meter.load(std::memory_order_relaxed));
    }
    Processor& p;
    Browser web;
    juce::String last;
    juce::Rectangle<int> original;
    bool expanded=false;
};
juce::AudioProcessorEditor* Processor::createEditor(){return new Editor(*this);}
}
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter(){return new Processor;}
