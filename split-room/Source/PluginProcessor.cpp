#include "PluginProcessor.h"
#include "UI/PluginEditor.h"
namespace split {
using namespace juce;
using State=AudioProcessorValueTreeState;
const std::array<String,stemCount>& stemNames(){static const std::array<String,stemCount> names{"DRUMS","BASS","KEYS / HARMONY","PERC","VOCAL / LEAD"};return names;}
String stemId(int stem,StringRef suffix){return "stem"+String(stem)+"_"+suffix;}
static constexpr std::array trackIds{"pitch","volume","mute","solo","fx"};
static constexpr std::array controlIds{"stutter","division","reverse","speed","depth","mix","attack","decay","sustain","release","masterA","masterB","ab","melody","skin"};
static State::ParameterLayout layout(){
    State::ParameterLayout p;
    const auto number=[&](String id,String name,float lo,float hi,float value) {
        p.add(std::make_unique<AudioParameterFloat>(ParameterID{id,1},name,NormalisableRange<float>(lo,hi,.001f),value));
    };
    const auto flag=[&](String id,String name,bool value){
        p.add(std::make_unique<AudioParameterBool>(ParameterID{id,1},name,value));
    };
    const auto choice=[&](String id,String name,StringArray values,int value){
        p.add(std::make_unique<AudioParameterChoice>(ParameterID{id,1},name,values,value));
    };
    for(int s=0;s<stemCount;++s){
        const auto n=stemNames()[s]+" ";
        number(stemId(s,"pitch"),n+"Pitch",-24,24,0);
        number(stemId(s,"volume"),n+"Volume",0,1.5f,.8f);
        flag(stemId(s,"mute"),n+"Mute",false);flag(stemId(s,"solo"),n+"Solo",false);flag(stemId(s,"fx"),n+"FX",true);
        flag(stemId(s,"reverse"),n+"Reverse",false);
    }
    flag("stutter","Stutter",false);choice("division","Division",{"1/4","1/8","1/16","1/32"},2);
    choice("reverse","Reverse",{"Off","Loop","1 Beat","Half Bar"},0);
    number("speed","Chorus Speed",.05f,5,.45f);number("depth","Chorus Depth",0,1,.28f);number("mix","Chorus Mix",0,1,0);
    number("attack","Attack",.002f,2,.005f);number("decay","Decay",.005f,2,.15f);
    number("sustain","Sustain",0,1,.9f);number("release","Release",.005f,2,.12f);
    number("masterA","Master A",-36,6,-6);number("masterB","Master B",-36,6,-6);
    flag("ab","Master B Active",false);
    choice("melody","Melody Scale",{"Chromatic","C Major","C Minor"},0);
    choice("skin","Skin",{"Cyber Dark & Gold","Titanium & Cyan-Cobalt","Bronze, Copper & Emerald"},0);
    return p;
}
Processor::Processor():AudioProcessor(BusesProperties().withOutput("Output",AudioChannelSet::stereo(),true)),state(*this,nullptr,"SplitRoom",layout()){
    for(int s=0;s<stemCount;++s)for(int f=0;f<5;++f)trackParams[s][f]=state.getRawParameterValue(stemId(s,trackIds[f]));
    for(int i=0;i<int(controlIds.size());++i)controls[i]=state.getRawParameterValue(controlIds[i]);
    for(int s=0;s<stemCount;++s)reverseParams[s]=state.getRawParameterValue(stemId(s,"reverse"));
}
bool Processor::isBusesLayoutSupported(const BusesLayout& b)const{return b.getMainOutputChannelSet()==AudioChannelSet::stereo();}
void Processor::prepareToPlay(double sr,int){
    rate=sr;setLatencySamples(0);rack.prepare(rate);master.reset(rate,.02);master.setCurrentAndTargetValue(.5f);
    for(auto& voice:voices)voice.reset();standaloneBeat=0;previousCell=-1;
}
bool Processor::separate(const File& file){
    const auto root=File::getSpecialLocation(File::userApplicationDataDirectory).getChildFile("Room Labs Audio/Split Room/Models");
    auto model=root.getChildFile("split-room.onnx");
    if(!model.existsAsFile())model=root.getChildFile("split-room.ort");
    if(!separator.request(file,model))return false;
    state.state.setProperty("sourceFile",file.getFullPathName(),nullptr);
    return true;
}
void Processor::trigger(int note,float velocity,bool start){
    const auto slot=keyboardQueue.write(1);
    if(slot.blockSize1)keys[slot.startIndex1]={note,velocity,start};else if(!start)clearKeys.store(true);
}
void Processor::dispatch(int channel,int note,float velocity,bool on,const Bank* bank,const std::array<VoiceSettings,5>& settings,const ADSR::Parameters& adsr){
    if(!on){for(auto& v:voices)if(v.triggerNote==note&&v.channel==channel)v.envelope.noteOff();return;}
    if(!bank||note<36||note>=96)return;
    const int row=(note-36)/12;
    const int original=note;
    const int melody=int(controls[13]->load());
    if(melody&&row>=2){
        const int mask=melody==1?0xab5:0x5ad;
        while(note>36+row*12&&!(mask&(1<<(note%12))))--note;
    }
    auto& voice=voices[nextVoice];nextVoice=(nextVoice+1)%int(voices.size());
    voice.start(note,channel,row,velocity,rate,adsr,bank->stems[row].getNumSamples(),settings[row].reverse);
    voice.triggerNote=original;
    voice.setPitch(settings[row].pitch,rate);
}
void Processor::processBlock(AudioBuffer<float>& audio,MidiBuffer& midi){
    ScopedNoDenormals noDenormals;
    audio.clear();
    if(audio.getNumChannels()<2)return;
    const Bank* bank=separator.acquireOnAudioThread();
    if(bank!=loaded){for(auto& voice:voices)voice.reset();loaded=bank;}
    if(clearKeys.exchange(false))for(auto& voice:voices)if(voice.channel==0)voice.reset();
    bool solo=false;
    for(const auto& track:trackParams)solo|=track[3]->load()>.5f;
    std::array<VoiceSettings,stemCount> settings{};
    const int reverse=int(controls[2]->load());
    for(int s=0;s<stemCount;++s){
        const auto& t=trackParams[s];const bool fx=t[4]->load()>.5f;
        const bool reversed=reverseParams[s]->load()>.5f;
        const bool audible=t[2]->load()<.5f&&(!solo||t[3]->load()>.5f);
        settings[s]={t[0]->load(),audible?t[1]->load():0.f,reversed||(fx&&reverse==1),fx};
    }
    for(auto& voice:voices)if(voice.note>=0)voice.setPitch(settings[voice.stem].pitch,rate);
    const ADSR::Parameters adsr{controls[6]->load(),controls[7]->load(),controls[8]->load(),controls[9]->load()};
    {
        const auto slot=keyboardQueue.read(keyboardQueue.getNumReady());
        for(int i=0;i<slot.blockSize1+slot.blockSize2;++i){
            const auto key=keys[i<slot.blockSize1?slot.startIndex1+i:slot.startIndex2+i-slot.blockSize1];
            dispatch(0,key.note,key.velocity,key.on,bank,settings,adsr);
        }
    }
    double bpm=120, beat=standaloneBeat, bar=4;
    if(const auto* playhead=getPlayHead())if(const auto p=playhead->getPosition()){
        if(const auto value=p->getBpm();value&&std::isfinite(*value))bpm=jlimit(30.,320.,*value);
        if(const auto value=p->getPpqPosition();value&&std::isfinite(*value))beat=*value;
        if(const auto sig=p->getTimeSignature();sig&&sig->denominator>0)bar=4.0*sig->numerator/sig->denominator;
    }
    const auto beatStep=bpm/(60*rate);
    const int division=jlimit(0,3,int(controls[1]->load()));
    const bool requested=controls[0]->load()>.5f;
    const float speed=controls[3]->load(),depth=controls[4]->load(),mix=controls[5]->load();
    master.setTargetValue(Decibels::decibelsToGain(controls[controls[12]->load()>.5f?11:10]->load()));
    std::array<float,2> peak{};
    auto event=midi.begin();
    for(int i=0;i<audio.getNumSamples();++i){
        while(event!=midi.end()&&(*event).samplePosition<=i){
            const auto meta=*event;
            if(meta.numBytes==3){
                const int type=meta.data[0]&0xf0,ch=1+(meta.data[0]&0xf);
                if(type==0x90||type==0x80)dispatch(ch,meta.data[1],meta.data[2]/127.f,type==0x90&&meta.data[2]!=0,bank,settings,adsr);
                if(type==0xb0&&(meta.data[1]==120||meta.data[1]==123))
                    for(auto& v:voices)if(v.channel==ch)v.reset();
            }
            ++event;
        }
        const auto cell=static_cast<long long>(std::floor(beat*(1<<division)));
        if(cell!=previousCell){stuttering=requested;currentDivision=division;previousCell=cell;}
        std::array<float,2> clean{},routed{};
        if(bank)for(auto& v:voices)if(v.note>=0){
            const auto s=settings[v.stem];
            const auto y=v.tick(*bank,s,rate,stuttering,currentDivision,reverse>1?reverse-1:0,60/bpm,bar);
            auto& destination=s.fx?routed:clean;
            destination[0]+=y[0];destination[1]+=y[1];
        }
        const auto wet=rack.tick(routed,speed,depth,mix);const float gain=master.getNextValue();
        for(int ch=0;ch<2;++ch){
            const float value=(wet[ch]+clean[ch])*gain;audio.setSample(ch,i,value);peak[ch]=std::max(peak[ch],std::abs(value));
        }
        beat+=beatStep;
    }
    standaloneBeat=beat;
    for(int ch=0;ch<2;++ch)levels[ch].store(std::max(peak[ch],levels[ch].load()*.85f));
}
void Processor::getStateInformation(MemoryBlock& out){if(const auto xml=state.copyState().createXml())copyXmlToBinary(*xml,out);}
void Processor::setStateInformation(const void* data,int bytes){
    if(const auto xml=getXmlFromBinary(data,bytes);xml&&xml->hasTagName(state.state.getType())){
        state.replaceState(ValueTree::fromXml(*xml));
        const auto path=state.state.getProperty("sourceFile").toString();
        if(path.isNotEmpty()){
            const File file(path);
            if(file.existsAsFile())separate(file);
        }
    }
}
AudioProcessorEditor* Processor::createEditor(){return new Editor(*this);}
}
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter(){return new split::Processor;}
