#pragma once
#include "../maximiser-m77/source/Engine.h"
#include "../toontoy-collection/Dsp.h"
#include <numeric>

namespace don {
struct Settings {
    float input=0,output=0,mojo=0,low=0,mid=0,high=0,loudness=0,warmth=0,density=0,
          width=1,field=.5f,ceiling=-1,release=65;
    bool bypass=false,clip=false,punch=false,four=false;
};
constexpr std::array<float,3> eqFrequency{120.f,1350.f,8200.f};
constexpr std::array<toon::Filter,3> eqTypes{toon::Filter::lowShelf,toon::Filter::peak,toon::Filter::highShelf};

class Loudness {
public:
    void prepare(float rate){
        step=std::max(1,int(rate*.1f+.5f));
        const double k=std::tan(3.141592653589793*1681.974450955533/rate);
        const double v=std::pow(10.,3.99984385397/20.),vb=std::pow(v,.499666774155);
        const double q=.707175236955,kk=k*k,n=1.+k/q+kk;
        shelf={float((v+vb*k/q+kk)/n),float(2.*(kk-v)/n),float((v-vb*k/q+kk)/n),
               float(2.*(kk-1.)/n),float((1.-k/q+kk)/n)};
        hp=toon::makeFilter(toon::Filter::highpass,rate,38.13547f,.50032704f);
        const float normalize=1.f/hp.b0;
        hp.b0*=normalize;hp.b1*=normalize;hp.b2*=normalize;
        reset();
    }
    void reset(){states={};hist={};count={};blocks={};samples=0;index=0;filled=0;power=0.;value=-100.f;}
    void push(const std::array<float,2>& audio,int channels){
        for(int ch=0;ch<channels;++ch){
            const auto v=states[ch][1].tick(hp,states[ch][0].tick(shelf,audio[ch]));
            power+=double(v)*v;
        }
        if(++samples<step)return;
        blocks[index]=power/double(step);
        index=(index+1)%4;filled=std::min(4,filled+1);power=0.;samples=0;
        if(filled<4)return;
        const double average=std::accumulate(blocks.begin(),blocks.end(),0.)*.25;
        const auto lufs=[](double e){return -.691+10.*std::log10(std::max(e,1.e-12));};
        const double level=lufs(average);
        if(level<-70.)return;
        const int bucket=std::clamp(int((level+70.)*10.),0,899);
        hist[bucket]+=average;++count[bucket];
        const double absSum=std::accumulate(hist.begin(),hist.end(),0.);
        const auto absCount=std::accumulate(count.begin(),count.end(),uint64_t{});
        const int relative=std::clamp(int(std::ceil((lufs(absSum/double(absCount))+60.)*10.)),0,899);
        const double accepted=std::accumulate(hist.begin()+relative,hist.end(),0.);
        const auto used=std::accumulate(count.begin()+relative,count.end(),uint64_t{});
        if(used>0)value=float(lufs(accepted/double(used)));
    }
    float result()const{return value;}
private:
    std::array<std::array<toon::State,2>,2> states{};
    std::array<double,900> hist{};
    std::array<uint64_t,900> count{};
    std::array<double,4> blocks{};
    toon::Coeff shelf,hp;
    double power=0.;
    float value=-100.f;
    int samples=0,step=4800,index=0,filled=0;
};

// Windowed-sinc interpolation and anti-alias reconstruction of the nonlinear residual.
class Mojo {
public:
    static constexpr int radius=10,latency=2*radius;
    Mojo(){
        auto sinc=[](float x){return std::abs(x)<1.e-6f?1.f:std::sin(toon::pi*x)/(toon::pi*x);};
        auto weight=[](float x){
            return std::abs(x)>radius?0.f:.42f+.5f*std::cos(toon::pi*x/radius)+.08f*std::cos(2.f*toon::pi*x/radius);
        };
        for(int phase=0;phase<4;++phase){
            float total=0;
            for(int j=0;j<=2*radius;++j){
                const float x=float(j-radius)+float(phase)*.25f;
                up[phase][j]=sinc(x)*weight(x);total+=up[phase][j];
            }
            for(auto& coefficient:up[phase])coefficient/=total;
        }
        for(int path=0;path<2;++path){
            const int stride=path==0?2:1;
            float total=0;
            for(int n=0;n<length;n+=stride){
                const float x=float(n)*.25f-radius;
                down[path][n]=.87f*sinc(x*.87f)*weight(x);total+=down[path][n];
            }
            for(auto& c:down[path])c/=total;
        }
    }
    void clear(){channels={};}
    float tick(int channel,float x,float drive,float clip,float mode){
        auto& state=channels[channel];
        state.dry[state.head]=x;
        const float linear=state.dry[(state.head+1)%state.dry.size()];
        for(int phase=0;phase<4;++phase){
            float sample=0;
            for(int j=0;j<=latency;++j)
                sample+=state.dry[(state.head+state.dry.size()-j)%state.dry.size()]*up[phase][j];
            const float colored=saturation(sample,drive);
            const float clipped=std::lerp(colored,std::clamp(colored,-.86f,.86f),clip);
            state.residual[state.write]=clipped-sample;
            state.write=(state.write+1)%state.residual.size();
        }
        const int newest=int(state.write)+int(state.residual.size())-4;
        float compensation2=0,compensation4=0;
        for(int i=0;i<length;++i){
            const auto v=state.residual[(newest-i+int(state.residual.size()))%int(state.residual.size())];
            compensation2+=v*down[0][i];compensation4+=v*down[1][i];
        }
        state.head=(state.head+1)%state.dry.size();
        return linear+std::lerp(compensation2,compensation4,mode);
    }
    static float saturation(float x,float drive){
        if(drive<.00001f)return x;
        const float a=1.f+3.5f*drive;
        const float boosted=x*a;
        return std::lerp(x,boosted/std::sqrt(1.f+boosted*boosted),drive*.82f);
    }
private:
    static constexpr int length=radius*8+1;
    struct Channel {
        std::array<float,latency+1> dry{};
        std::array<float,length+3> residual{};
        size_t head=0,write=0;
    };
    std::array<Channel,2> channels{};
    std::array<std::array<float,latency+1>,4> up{};
    std::array<std::array<float,length>,2> down{};
};

class Engine {
public:
    void prepare(double sr){
        rate=float(std::clamp(sr,8000.,384000.));
        lookahead=std::max(1,int(.004f*rate+.5f));
        queue.assign(size_t(lookahead)+2,{});
        history.assign(size_t(latency())+1,{});
        smoothing=1.f-std::exp(-1.f/(.014f*rate));
        loudness.prepare(rate);
        warmAlpha=1.f-std::exp(-2.f*toon::pi*175.f/rate);
        reset();
    }
    void reset(){
        std::fill(history.begin(),history.end(),Frame{});
        filters={};warm={};mojo.clear();detectors={};meters={};loudness.reset();
        sample=0;head=tail=0;gain=1;env=0;ceiling=1;ready=false;phase=0;
        lufs=-100.f;truePeak=0;reduction=0;
    }
    void resetMeters(){loudness.reset();truePeak=0;}
    int latency()const{return Mojo::latency+lookahead+m77::TruePeak::delay;}
    void configure(Settings requested){target=requested;}
    static float curve(float input,float loud,float density){
        const float boost=1.f+1.50f*loud;
        const float r=1.f+2.5f*loud*density;
        return input*boost/std::pow(1.f+std::abs(input)*boost*1.7f*loud*density,1.f-1.f/r);
    }
    std::array<float,2> tick(std::array<float,2> input,int channels){
        if(!ready){current=target;os=target.four?1.f:0.f;bypass=target.bypass?1.f:0.f;clip=target.clip?1.f:0.f;ready=true;}
        auto slew=[this](float& a,float b){a+=(b-a)*smoothing;};
        slew(current.input,target.input);slew(current.output,target.output);slew(current.mojo,target.mojo);
        slew(current.low,target.low);slew(current.mid,target.mid);slew(current.high,target.high);
        slew(current.loudness,target.loudness);slew(current.warmth,target.warmth);slew(current.density,target.density);
        slew(current.width,target.width);slew(current.field,target.field);slew(current.ceiling,target.ceiling);
        slew(current.release,target.release);slew(os,target.four?1.f:0.f);slew(bypass,target.bypass?1.f:0.f);
        slew(clip,target.clip?1.f:0.f);
        if(phase==0){
            const std::array gains{current.low,current.mid,current.high};
            for(int i=0;i<3;++i)eq[i]=toon::makeFilter(eqTypes[i],rate,eqFrequency[i],.707f,gains[i]);
            release=1.f-std::exp(-1.f/(rate*.001f*current.release*(target.punch?.61f:1.35f)));
            loudRelease=1.f-std::exp(-1.f/(rate*(.048f+.12f*(1.f-current.density))));
        }
        phase=(phase+1)&15;
        const float inputGain=toon::toGain(current.input),outputGain=toon::toGain(current.output);
        const auto position=size_t(sample%history.size());
        auto& slot=history[position];
        slot.dry=input;
        std::array<float,2> wet{};
        for(int ch=0;ch<channels;++ch){
            float signal=input[ch]*inputGain;
            for(int i=0;i<3;++i)signal=filters[ch][i].tick(eq[i],signal);
            signal=mojo.tick(ch,signal,current.mojo,clip,os);
            warm[ch]+=warmAlpha*(signal-warm[ch]);
            wet[ch]=signal+warm[ch]*current.warmth*current.loudness*.65f;
        }
        const float peak=std::max(std::abs(wet[0]),std::abs(wet[1]));
        env=std::max(peak,env+(peak-env)*loudRelease);
        const float dynamicGain=env>1.e-6f?curve(env,current.loudness,current.density)/env:1.f;
        if(channels==2){
            const float mid=(wet[0]+wet[1])*.5f;
            const float side=(wet[0]-wet[1])*.5f*current.width*(.70f+.60f*current.field);
            wet={mid+side,mid-side};
        }
        float reconstruction=0;
        for(int ch=0;ch<channels;++ch){
            slot.wet[ch]=wet[ch]*dynamicGain*outputGain;
            reconstruction=std::max(reconstruction,detectors[ch].push(slot.wet[ch],kernel));
        }
        const auto size=queue.size();
        while(head!=tail&&queue[head].index+uint64_t(lookahead)<sample)head=(head+1)%size;
        while(head!=tail&&queue[(tail+size-1)%size].value<=reconstruction)tail=(tail+size-1)%size;
        queue[tail]={sample,reconstruction};tail=(tail+1)%size;
        ++sample;
        const auto& wetFrame=history[(position+history.size()-size_t(latency()-Mojo::latency))%history.size()];
        const auto& dryFrame=history[(position+1)%history.size()];
        ceiling=toon::toGain(std::min(current.ceiling,target.ceiling)-.28f);
        const float safe=ceiling/std::max(ceiling,queue[head].value);
        gain=std::min(safe,gain+(safe-gain)*release);
        float applied=gain;
        for(int ch=0;ch<channels;++ch)
            applied=std::min(applied,ceiling/std::max(ceiling,std::abs(wetFrame.wet[ch])));
        reduction=-toon::toDb(std::lerp(applied,1.f,bypass));
        std::array<float,2> out{};
        for(int ch=0;ch<channels;++ch){
            out[ch]=std::lerp(wetFrame.wet[ch]*applied,dryFrame.dry[ch],bypass);
            truePeak=std::max(truePeak,meters[ch].push(out[ch],kernel));
        }
        loudness.push(out,channels);
        lufs=loudness.result();
        return out;
    }
    float lufs=-100.f,truePeak=0,reduction=0;
private:
    struct Frame{std::array<float,2> dry{},wet{};};
    struct Peak{uint64_t index=0;float value=0;};
    std::vector<Frame> history;
    std::vector<Peak> queue;
    std::array<std::array<toon::State,3>,2> filters{};
    std::array<toon::Coeff,3> eq{};
    std::array<float,2> warm{};
    std::array<m77::TruePeak,2> detectors{},meters{};
    m77::TruePeak::Kernel kernel;
    Mojo mojo;
    Loudness loudness;
    Settings current,target;
    uint64_t sample=0;
    size_t head=0,tail=0;
    int lookahead=0,phase=0;
    float rate=48000.f,smoothing=0,gain=1,env=0,ceiling=1,release=0,warmAlpha=0,loudRelease=0,
          os=0,bypass=0,clip=0;
    bool ready=false;
};
}
