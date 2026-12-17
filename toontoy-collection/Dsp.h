#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <string_view>

namespace toon {
enum class Type { preamp, strip, console, bus, optical, tube, parametric, spectrum, mastering, headshot };
struct Parameter {
    const char* id;
    const char* name;
    float minimum, maximum, initial, interval;
    const char* unit = "";
    bool logarithmic = false;
};
struct Band { float frequency, gain, q, threshold, ratio, attack, release; };
struct Controls {
    std::array<Band, 6> bands{};
    std::array<float, 5> crossover{};
    float input=0, output=0, mix=1, threshold=-18, ratio=3, attack=12, release=160;
    float knee=4, highpass=0, lowpass=22000, sidechain=0, drive=0, tone=0, width=1;
    float enhancer=0, loudness=0, lookahead=0;
    int mode=0;
    bool eq=true, dynamics=true, link=true, midSide=false, routing=false;
};

inline float toGain(float db) { return std::exp(db * .11512925465f); }
inline float toDb(float amplitude) { return 20 * std::log10(std::max(std::abs(amplitude), 1.0e-8f)); }
constexpr float pi = 3.14159265358979f;

struct Coeff { float b0=1,b1=0,b2=0,a1=0,a2=0; };
enum class Filter { peak, lowShelf, highShelf, highpass, lowpass };
inline Coeff makeFilter(Filter type, float rate, float hz, float q, float gainDb=0) {
    const float w=2*pi*std::clamp(hz,10.0f,.475f*rate)/rate;
    const float c=std::cos(w), s=std::sin(w), a=s/(2*std::max(.15f,q)), A=toGain(gainDb*.5f);
    float b0,b1,b2,a0,a1,a2;
    if(type==Filter::lowpass || type==Filter::highpass) {
        const float sign=type==Filter::lowpass?1.0f:-1.0f;
        b0=(1-sign*c)*.5f;b1=sign*2*b0;b2=b0;
        a0=1+a;a1=-2*c;a2=1-a;
    } else if(type==Filter::peak) {
        b0=1+a*A;b1=-2*c;b2=1-a*A;
        a0=1+a/A;a1=-2*c;a2=1-a/A;
    } else {
        const float sign=type==Filter::lowShelf?1.0f:-1.0f, beta=2*std::sqrt(A)*a;
        const float plus=A+1, minus=A-1;
        b0=A*(plus-sign*minus*c+beta);
        b1=2*sign*A*(minus-sign*plus*c);
        b2=A*(plus-sign*minus*c-beta);
        a0=plus+sign*minus*c+beta;
        a1=-2*sign*(minus+sign*plus*c);
        a2=plus+sign*minus*c-beta;
    }
    return {b0/a0,b1/a0,b2/a0,a1/a0,a2/a0};
}

struct State {
    float z1=0,z2=0;
    float tick(Coeff c,float x) {
        const float y=c.b0*x+z1;
        z1=c.b1*x-c.a1*y+z2;z2=c.b2*x-c.a2*y;
        return y;
    }
};

inline float curve(float over,float ratio,float knee) {
    const float scale=1-1/std::max(1.0f,ratio);
    if(knee<=.01f || std::abs(over)>=knee*.5f)return std::max(0.0f,over)*scale;
    const float bent=over+knee*.5f;
    return scale*bent*bent/(2*knee);
}

inline float saturation(float x, int mode, float amount, float bias) {
    const float factor=1+amount;
    float y=0;
    switch(mode) {
        case 0: y=std::tanh(x*factor+.14f)-std::tanh(.14f); break;
        case 1: y=std::atan(x*factor*1.35f)*.84f; break;
        case 2: y=std::tanh((x-bias*.14f)*factor)*.94f+bias*.14f; break;
        default: y=std::clamp(x*factor*1.4f,-.79f,.79f); break;
    }
    return y;
}

struct Readings { float peak=0,reduction=0; };

class Engine {
public:
    static int masteringLatency(float sampleRate) {return std::clamp(static_cast<int>(sampleRate*.018f),0,4095);}
    void prepare(float newRate) {
        rate=std::max(8000.0f,newRate);
        channels={};linkedEnvelope={};delay={};dryDelay={};delayIndex=0;
        preampPad=1.0f; preampPadReady=false;
    }
    Readings process(Type type,float* const* audio,int count,int samples,const Controls& p,bool bypass=false) {
        if(count<1||samples<1)return {};
        const bool multiband=type==Type::spectrum||type==Type::mastering;
        const bool parametric=type==Type::parametric;
        const bool withEq=type==Type::preamp||type==Type::strip||type==Type::console||parametric;
        const bool compressor=type==Type::strip||type==Type::bus||type==Type::tube||type==Type::optical;
        const float input=toGain(p.input), output=toGain(p.output);
        const bool preamp=type==Type::preamp;
        const float targetPad=p.mode==1?.25118864f:1.0f; // LINE pad, -12 dB before saturation.
        const float padSlew=preamp?1.0f-std::exp(-1.0f/(rate*.008f)):0.0f;
        if(preamp&&!preampPadReady){preampPad=targetPad;preampPadReady=true;}
        const auto hp=p.highpass>10?makeFilter(Filter::highpass,rate,p.highpass,.707f):Coeff{};
        const auto lp=p.lowpass<21000?makeFilter(Filter::lowpass,rate,p.lowpass,.707f):Coeff{};
        const auto sc=p.sidechain>10?makeFilter(Filter::highpass,rate,p.sidechain,.707f):Coeff{};
        const auto tone=makeFilter(Filter::highShelf,rate,2600,.65f,p.tone);
        std::array<Coeff,6> filters{};
        std::array<float,6> bandGain{},attack{},release{};
        std::array<float,5> poles{};
        float previous=18;
        for(size_t i=0;i<5;++i){
            previous=std::clamp(p.crossover[i],previous*1.3f,18000.0f);
            poles[i]=std::exp(-2*pi*previous/rate);
        }
        for(size_t i=0;i<6;++i) {
            const auto& b=p.bands[i];
            const auto kind=parametric?Filter::peak:i==0?Filter::lowShelf:i==3?Filter::highShelf:Filter::peak;
            filters[i]=makeFilter(kind,rate,b.frequency,b.q,b.gain);
            bandGain[i]=toGain(b.gain);
            attack[i]=coefficient(b.attack);release[i]=coefficient(b.release);
        }
        const float atk=coefficient(p.attack),rel=coefficient(p.release),slow=coefficient(p.release*3);
        const int latency=type==Type::mastering?masteringLatency(rate):0;
        const int advance=std::clamp(static_cast<int>(rate*p.lookahead*.001f),0,latency);
        const int bands=parametric?6:4;
        Readings meter;
        for(int i=0;i<samples;++i) {
            if(preamp)preampPad+=(targetPad-preampPad)*padSlew;
            const float inputGain=preamp?input*preampPad:input;
            std::array<float,2> dry{},wet{},detected{};
            for(int ch=0;ch<count;++ch){
                dry[ch]=audio[ch][i];
                wet[ch]=dry[ch]*inputGain;
            }
            if(count==2&&p.midSide){
                const float m=(wet[0]+wet[1])*.5f,s=(wet[0]-wet[1])*.5f;
                wet={m,s};
            }
            for(int ch=0;ch<count;++ch){
                auto& state=channels[ch];
                auto& x=wet[ch];
                if(withEq){
                    x=state.lowpass.tick(lp,state.highpass.tick(hp,x));
                    if(type==Type::preamp){
                        const float amount=std::max(0.0f,p.drive);
                        x=x+(saturation(x,1,amount,0)-x)*std::min(amount*.32f,1.0f);
                    }
                    if(p.eq&&(!compressor||!p.routing))for(int b=0;b<bands;++b)x=state.eq[b].tick(filters[b],x);
                }
                if(compressor)detected[ch]=std::abs(state.sidechain.tick(sc,x));
            }
            if(compressor&&p.dynamics) {
                if(p.link&&count==2)detected.fill(std::max(detected[0],detected[1]));
                for(int ch=0;ch<count;++ch) {
                    auto& state=channels[ch];
                    float& env=state.envelope;
                    const float useRelease=(type==Type::optical||type==Type::tube||p.mode==1)&&env>.18f?slow:rel;
                    follow(env,detected[ch],atk,useRelease);
                    const float reduction=curve(toDb(env)-p.threshold,p.ratio,p.knee);
                    wet[ch]*=toGain(-reduction);
                    meter.reduction=std::max(meter.reduction,reduction);
                }
            }
            for(int ch=0;ch<count;++ch) {
                auto& state=channels[ch];
                auto& x=wet[ch];
                if(type==Type::strip&&p.routing&&p.eq)for(int b=0;b<bands;++b)x=state.eq[b].tick(filters[b],x);
                if(type==Type::headshot){
                    state.memory+=.015f*(x-state.memory);
                    x=state.tone.tick(tone,saturation(x,p.mode,p.drive,state.memory));
                    meter.reduction=std::max(meter.reduction,std::abs(x-dry[ch])*20);
                } else if(type==Type::tube) {
                    x=.96f*x+.04f*saturation(x,0,1.5f,0);
                } else if(parametric&&p.eq&&p.dynamics){
                    follow(state.dynamicEnvelope,std::abs(x),atk,rel);
                    const float weight=std::clamp((toDb(state.dynamicEnvelope)-p.threshold)*.045f,0.0f,1.0f);
                    x=dry[ch]*input+(x-dry[ch]*input)*weight;
                }
            }
            if(multiband){
                std::array<std::array<float,6>,2> split{};
                for(int ch=0;ch<count;++ch){
                    auto& state=channels[ch];
                    float low=0;
                    for(size_t band=0;band<5;++band){
                        auto& crossover=state.crossovers[band];
                        crossover=wet[ch]+poles[band]*(crossover-wet[ch]);
                        split[ch][band]=crossover-low;low=crossover;
                    }
                    split[ch][5]=wet[ch]-low;
                }
                const auto signalIndex=(delayIndex+delaySize-latency)%delaySize;
                const auto detectorIndex=(signalIndex+advance)%delaySize;
                wet={};
                for(int ch=0;ch<count;++ch){
                    dryDelay[ch][delayIndex]=dry[ch];
                    dry[ch]=dryDelay[ch][signalIndex];
                }
                for(size_t b=0;b<6;++b){
                    const auto& band=p.bands[b];
                    std::array<float,2> detector{};
                    for(int ch=0;ch<count;++ch){
                        delay[ch][b][delayIndex]=split[ch][b];
                        detector[ch]=std::abs(delay[ch][b][detectorIndex]);
                    }
                    const float level=std::max(detector[0],detector[1]);
                    if(p.link)follow(linkedEnvelope[b],level,attack[b],release[b]);
                    for(int ch=0;ch<count;++ch){
                        auto& env=channels[ch].bandEnvelope[b];
                        if(!p.link)follow(env,detector[ch],attack[b],release[b]);
                        const float over=toDb(p.link?linkedEnvelope[b]:env)-band.threshold;
                        const float reduction=p.mode==1?-curve(over,band.ratio,p.knee):p.mode==2?0:curve(over,band.ratio,p.knee);
                        float component=delay[ch][b][signalIndex];
                        if(p.mode==3)component=.8f*component+.2f*saturation(component,1,band.ratio-1,0);
                        else component*=toGain(-reduction);
                        wet[ch]+=component*bandGain[b];
                        meter.reduction=std::max(meter.reduction,std::abs(reduction));
                    }
                }
                delayIndex=(delayIndex+1)%delaySize;
                for(int ch=0;ch<count;++ch){
                    auto& x=wet[ch];
                    x+=(saturation(x,1,1+p.enhancer,0)-x)*p.enhancer*.35f;
                    x=(1-p.loudness)*x+p.loudness*std::tanh(1.4f*x);
                }
            }
            if(count==2&&p.midSide){const float mid=wet[0];wet={mid+wet[1],mid-wet[1]};}
            if(count==2&&p.width!=1){
                const float mid=(wet[0]+wet[1])*.5f,side=(wet[0]-wet[1])*.5f*p.width;
                wet={mid+side,mid-side};
            }
            for(int ch=0;ch<count;++ch){
                const float out=dry[ch]+(wet[ch]-dry[ch])*p.mix;
                audio[ch][i]=bypass?dry[ch]:out*output;
                meter.peak=std::max(meter.peak,std::abs(audio[ch][i]));
            }
        }
        return meter;
    }

private:
    static constexpr size_t delaySize=4096;
    struct Channel {
        State highpass,lowpass,sidechain,tone;
        std::array<State,6> eq{};
        std::array<float,6> bandEnvelope{};
        std::array<float,5> crossovers{};
        float envelope=0,memory=0,dynamicEnvelope=0;
    };
    std::array<Channel,2> channels{};
    std::array<std::array<std::array<float,delaySize>,6>,2> delay{};
    std::array<std::array<float,delaySize>,2> dryDelay{};
    std::array<float,6> linkedEnvelope{};
    size_t delayIndex=0;
    float rate=48000;
    float preampPad=1.0f;
    bool preampPadReady=false;
    float coefficient(float ms) const {return std::exp(-1000/(rate*std::max(ms,.05f)));}
    static void follow(float& value,float target,float attack,float release) {
        value=target+(target>value?attack:release)*(value-target);
    }
};
}
