#pragma once
#include "../toontoy-collection/Dsp.h"
#include <memory>
#include <vector>

namespace studio {
struct ToneSettings {
    float tone=.55f,body=.40f,motion=.25f,space=.18f,morph=.35f,blend=.5f,level=.75f;
    float attack=.012f,decay=.28f,sustain=.72f,release=.43f,sub=.26f,noise=.025f,fm=.06f;
    float glide=0,detune=7,resonance=.23f,modFilter=.23f,modPitch=.05f,delay=.14f,chorus=.16f;
    int a=1,b=2,lfo=0,filter=0;
};
struct VoxSettings {
    float tone=.44f,color=.25f,comp=.36f,space=.16f,hpf=72,lpf=19500,deEss=.28f,width=1,mix=1;
    float body=0,presence=0,air=0,drive=0,doubler=.30f,threshold=-19,ratio=3,attack=12,release=112;
    float makeup=0,echo=.38f,reverb=.52f,duck=.55f,delayTime=145;
    bool toneOn=true,colorOn=true,compOn=true,spaceOn=true;
};
constexpr float soundPi=toon::pi;

class Ambience {
public:
    void prepare(float rate){
        sampleRate=rate;
        const auto size=static_cast<size_t>(rate*1.35f)+16;
        for(auto& c:line)c.assign(size,0);
        position=0;phase=0;feedback={};
    }
    void reset(){for(auto& channel:line)std::fill(channel.begin(),channel.end(),0.0f);position=0;feedback={};phase=0;}
    std::array<float,2> process(std::array<float,2> dry,float chorus,float delay,float reverb,float delayMilliseconds,float duck) {
        std::array<float,2> output{};
        if(line[0].empty())return output;
        const int size=static_cast<int>(line[0].size());
        const auto tap=[&](int ch,float millis){
            float at=static_cast<float>(position)-millis*.001f*sampleRate;
            if(at<0)at+=size;
            const int back=static_cast<int>(at);
            return std::lerp(line[ch][back],line[ch][(back+1)%size],at-back);
        };
        for(int ch=0;ch<2;++ch){
            const float wide=tap(ch,13.0f+ch*6+3.1f*std::sin(phase+2.6f*ch));
            const float echo=tap(ch,delayMilliseconds*(ch?1.09f:1.0f));
            const float room=(tap(ch,38+ch*13)+tap(1-ch,71+ch*15)+tap(ch,111+ch*23))*.30f;
            feedback[ch]+=.13f*((echo*.27f*delay+room*.44f*reverb)-feedback[ch]);
            output[ch]=(wide*chorus*.38f+echo*delay*.55f+room*reverb*.47f)*duck;
        }
        for(int ch=0;ch<2;++ch)line[ch][position]=dry[ch]+feedback[ch];
        position=(position+1)%size;
        phase+=2*soundPi*.37f/sampleRate;if(phase>2*soundPi)phase-=2*soundPi;
        return output;
    }
private:
    std::array<std::vector<float>,2> line;
    std::array<float,2> feedback{};
    float phase=0,sampleRate=48000;
    int position=0;
};

class Vox {
public:
    void prepare(float sr){rate=sr;fx.prepare(rate);reset();}
    void reset(){state={};envelope=0;essEnv=0;fx.reset();}
    void configure(const VoxSettings& p){
        settings=p;
        using toon::Filter;
        hp=toon::makeFilter(Filter::highpass,rate,p.hpf,.707f);
        lp=toon::makeFilter(Filter::lowpass,rate,p.lpf,.707f);
        low=toon::makeFilter(Filter::lowShelf,rate,260,.75f,p.body+(p.tone-.5f)*3.2f);
        mid=toon::makeFilter(Filter::peak,rate,2900,.88f,p.presence+(p.tone-.38f)*4.5f);
        high=toon::makeFilter(Filter::highShelf,rate,8400,.7f,p.air+(p.tone-.4f)*3.6f);
        sibilance=toon::makeFilter(Filter::highpass,rate,5800,.68f);
        attack=coefficient(p.attack);release=coefficient(p.release);
        esAttack=coefficient(1.7f);esRelease=coefficient(55.0f);
    }
    std::array<float,2> process(std::array<float,2> dry){
        const auto& p=settings;
        std::array<float,2> clean{},ess{};
        for(int ch=0;ch<2;++ch){
            auto& s=state[ch];
            clean[ch]=s.hp.tick(hp,dry[ch]);
            clean[ch]=s.lp.tick(lp,clean[ch]);
            if(p.toneOn)clean[ch]=s.high.tick(high,s.mid.tick(mid,s.low.tick(low,clean[ch])));
            ess[ch]=s.ess.tick(sibilance,clean[ch]);
        }
        follow(essEnv,std::max(std::abs(ess[0]),std::abs(ess[1])),esAttack,esRelease);
        const float essReduction=p.deEss*std::clamp((toon::toDb(essEnv)+39)*.032f,0.0f,.84f);
        for(int ch=0;ch<2;++ch)clean[ch]-=essReduction*ess[ch];
        follow(envelope,std::max(std::abs(clean[0]),std::abs(clean[1])),attack,release);
        const float reduction=toon::curve(toon::toDb(envelope)-p.threshold,p.ratio,7);
        const float compGain=toon::toGain(-reduction+p.makeup+p.comp*2.9f);
        for(auto& x:clean){
            if(p.compOn)x=std::lerp(x,x*compGain,p.comp*.91f);
            if(p.colorOn){
                const float drive=1+p.color*2.0f+p.drive;
                x=std::lerp(x,std::tanh(drive*x)/std::sqrt(drive),p.color*.68f);
            }
        }
        const auto ambience=fx.process(clean,p.colorOn?p.doubler*p.color:0,
            p.spaceOn?p.space*p.echo:0,p.spaceOn?p.space*p.reverb:0,p.delayTime,
            1.0f/(1+envelope*p.duck*5.4f));
        const float center=(clean[0]+clean[1])*.5f,side=(clean[0]-clean[1])*.5f;
        for(int ch=0;ch<2;++ch){
            const float wet=center+(ch==0?side:-side)*p.width+ambience[ch];
            clean[ch]=std::lerp(dry[ch],wet,p.mix);
        }
        return clean;
    }
    std::array<toon::Coeff,5> response() const {return {hp,lp,settings.toneOn?low:toon::Coeff{},settings.toneOn?mid:toon::Coeff{},settings.toneOn?high:toon::Coeff{}};}
private:
    struct Channel {toon::State hp,lp,low,mid,high,ess;};
    std::array<Channel,2> state{};
    VoxSettings settings;
    Ambience fx;
    toon::Coeff hp,lp,low,mid,high,sibilance;
    float rate=48000,envelope=0,essEnv=0,attack=0,release=0,esAttack=0,esRelease=0;
    float coefficient(float ms) const {return std::exp(-1000/(rate*std::max(.15f,ms)));}
    static void follow(float& value,float target,float up,float down){value=target+(target>value?up:down)*(value-target);}
};

class Tables {
public:
    static constexpr int size=1024,tierCount=9,shapeCount=5;
    Tables(){
        for(int tier=0;tier<tierCount;++tier)for(int shape=0;shape<shapeCount;++shape){
            float peak=0;auto& wave=forms[tier][shape];
            const int harmonics=std::max(1,80>>tier);
            for(int i=0;i<size;++i){
                const float phase=2*soundPi*i/size;
                for(int h=1;h<=harmonics;++h){
                    const float weight=shape==0?(h==1?1.0f:0.0f):shape==1?1.0f/h:
                      shape==2?(h%2?1.0f/h:0.0f):shape==3?(h%2?((h%4==1?1.0f:-1.0f)/(h*h)):0.0f):
                      std::sin(h*.82f)*std::exp(-h*.062f)/std::sqrt(static_cast<float>(h));
                    wave[i]+=weight*std::sin(h*phase);
                }
                peak=std::max(peak,std::abs(wave[i]));
            }
            for(auto& x:wave)x/=std::max(.001f,peak);
        }
    }
    float wave(int shape,float phase,float hz,float rate) const {
        const float tierf=std::clamp(std::log2(std::max(1.0f,80*hz/(rate*.39f))),0.0f,float(tierCount-1));
        const int level=static_cast<int>(tierf);
        phase-=std::floor(phase);
        const float at=phase*size;
        const int index=static_cast<int>(at)%size;
        const auto interpolate=[&](int n){
            const auto& row=forms[n][shape];
            return std::lerp(row[index],row[(index+1)%size],at-std::floor(at));
        };
        return std::lerp(interpolate(level),interpolate(std::min(level+1,tierCount-1)),tierf-level);
    }
private:
    std::array<std::array<std::array<float,size>,shapeCount>,tierCount> forms{};
};

class Synth {
public:
    void prepare(float sampleRate){rate=sampleRate;ambience.prepare(rate);reset();}
    void reset(){voices={};ambience.reset();globalPhase=0;last=0;sustainOn.fill(false);}
    void configure(const ToneSettings& p,float bpm){settings=p;tempo=bpm;}
    void noteOn(int note,int channel,float velocity){
        auto* voice=&voices[0];
        for(auto& v:voices){
            if(v.stage==0){voice=&v;break;}
            if((v.stage==4&&voice->stage!=4)||((v.stage==4)==(voice->stage==4)&&v.envelope<voice->envelope))voice=&v;
        }
        const float old=voice->last;
        const float target=440*std::exp2((note-69)/12.0f);
        *voice={};
        voice->stage=1;voice->note=note;voice->channel=channel;voice->velocity=velocity;
        voice->hz=settings.glide>0&&last>0?last:target;voice->target=target;
        voice->fade=old;voice->phaseA=.13f;voice->phaseB=.34f;
        last=target;
    }
    void noteOff(int note,int channel){
        for(auto& v:voices)if(v.note==note&&v.channel==channel&&v.stage&&v.stage!=4){
            if(sustainOn[channel])v.held=false;
            else v.stage=4;
        }
    }
    void sustain(int channel,bool down){
        sustainOn[channel]=down;
        if(!down)for(auto& v:voices)if(v.channel==channel&&!v.held&&v.stage)v.stage=4;
    }
    void allOff(int channel,bool immediate){
        for(auto& v:voices)if(v.channel==channel&&v.stage){if(immediate)v={};else v.stage=4;}
    }
    void pressure(int channel,float value){aftertouch[channel]=value;}
    void bend(int channel,float value){pitchBend[channel]=value;}
    std::array<float,2> tick(){
        const auto& p=settings;
        std::array<float,2> output{};
        const float lfo=std::sin(globalPhase);
        const float lfoHz=p.lfo==0?.14f+p.motion*4.3f:tempo/60*(p.lfo==1?.25f:1.0f);
        globalPhase+=2*soundPi*lfoHz/rate;if(globalPhase>=2*soundPi)globalPhase-=2*soundPi;
        for(auto& v:voices)if(v.stage){
            if(v.stage==1){v.envelope+=1/(std::max(.001f,p.attack)*rate);if(v.envelope>=1){v.envelope=1;v.stage=2;}}
            if(v.stage==2){v.envelope=p.sustain+(v.envelope-p.sustain)*std::exp(-4.3f/(std::max(.005f,p.decay)*rate));
                if(v.envelope-p.sustain<.004f)v.stage=3;}
            if(v.stage==3)v.envelope=p.sustain;
            if(v.stage==4){v.envelope*=std::exp(-5.4f/(std::max(.007f,p.release)*rate));if(v.envelope<.00012f){v.stage=0;continue;}}
            v.hz+=(v.target-v.hz)*(p.glide>0?1-std::exp(-1/(p.glide*rate)):1);
            const float hz=v.hz*std::exp2((pitchBend[v.channel]*2+lfo*p.modPitch+aftertouch[v.channel]*.15f)/12);
            const float bhz=hz*std::exp2(p.detune/1200);
            v.phaseA+=hz/rate;v.phaseB+=bhz/rate;v.subPhase+=hz*.5f/rate;
            v.phaseA-=std::floor(v.phaseA);v.phaseB-=std::floor(v.phaseB);v.subPhase-=std::floor(v.subPhase);
            const float phaseMod=std::sin(2*soundPi*v.phaseB)*p.fm*.16f*std::clamp(8000.0f/hz,0.0f,1.0f);
            const float a=std::lerp(tables.wave(p.a,v.phaseA+phaseMod,hz,rate),tables.wave(4,v.phaseA,hz,rate),p.morph*.65f);
            const float b=std::lerp(tables.wave(p.b,v.phaseB,bhz,rate),tables.wave(3,v.phaseB,bhz,rate),p.morph*.55f);
            noise=noise*1664525u+1013904223u;
            const float n=(static_cast<float>(noise>>9)/8388608.0f-.5f)*2;
            const float source=std::lerp(a,b,p.blend)*.63f+std::sin(2*soundPi*v.subPhase)*p.sub*p.body*.49f+n*p.noise*.19f;
            const float cutoff=std::min(rate*.38f,120*std::exp2(p.tone*7.0f+v.envelope*p.modFilter*2.3f+lfo*p.motion*.45f));
            const float filt=std::tan(soundPi*cutoff/rate);
            const float k=1.86f-1.42f*p.resonance;
            const float v1=(v.ic1+filt*(source-v.ic2))/(1+filt*(filt+k)),v2=v.ic2+filt*v1;
            v.ic1=2*v1-v.ic1;v.ic2=2*v2-v.ic2;
            const float filtered=p.filter==0?v2:p.filter==1?v1:source-k*v1-v2;
            v.fade*=.992f;
            const float sample=.26f*filtered*v.envelope*(.28f+.72f*v.velocity)+v.fade*.13f;
            v.last=sample;
            const float pan=std::sin(v.note*2.399f)*p.space*.55f;
            output[0]+=sample*(1-pan);
            output[1]+=sample*(1+pan);
        }
        const auto tail=ambience.process(output,p.chorus*p.space,p.delay*p.space,p.space*.63f,60000/tempo*.5f,1);
        for(int ch=0;ch<2;++ch)output[ch]=.93f*std::tanh((output[ch]+tail[ch])*p.level);
        return output;
    }
    float displayWave(int shape,float phase) const{return tables.wave(shape,phase,220,48000);}
private:
    struct Voice {
        int note=0,channel=0,stage=0;
        float velocity=0,envelope=0,hz=0,target=0,phaseA=0,phaseB=0,subPhase=0,ic1=0,ic2=0,fade=0,last=0;
        bool held=true;
    };
    Tables tables;
    Ambience ambience;
    std::array<Voice,16> voices{};
    std::array<float,17> pitchBend{},aftertouch{};
    std::array<bool,17> sustainOn{};
    ToneSettings settings;
    float rate=48000,tempo=120,globalPhase=0,last=0;
    unsigned noise=20517;
};
}
