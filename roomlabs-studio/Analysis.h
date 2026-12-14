#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <complex>
#include <numeric>
#include <vector>

namespace studio {
constexpr float pi=3.141592653589793f;
constexpr std::array<int,12> fifths{0,7,2,9,4,11,6,1,8,3,10,5};
constexpr std::array<const char*,12> noteNames{"C","C#","D","Eb","E","F","F#","G","Ab","A","Bb","B"};
constexpr std::array<int,7> majorScale{0,2,4,5,7,9,11}, minorScale{0,2,3,5,7,8,10};
constexpr std::array<int,12> camelotMajor{8,3,10,5,12,7,2,9,4,11,6,1};
struct Ranked {int root=-1;bool minor=false;float score=0;};
struct Findings {
    float tempo=0,tempoConfidence=0,comb=0,autocorrelation=0,kick=0,level=0;
    std::array<float,256> waveform{},onsets{};
    std::array<float,12> chroma{};
    std::array<Ranked,4> keys{};
    Ranked alternateMethod;
    float keyConfidence=0;
};

inline float correlation(const std::array<float,12>& input,const std::array<float,12>& profile,int root){
    const float iMean=std::accumulate(input.begin(),input.end(),0.0f)/12;
    const float pMean=std::accumulate(profile.begin(),profile.end(),0.0f)/12;
    float cross=0,iPower=0,pPower=0;
    for(int i=0;i<12;++i){
        const float x=input[(i+root)%12]-iMean,y=profile[i]-pMean;
        cross+=x*y;iPower+=x*x;pPower+=y*y;
    }
    return cross/std::sqrt(std::max(1.0e-12f,iPower*pPower));
}

class Analysis {
public:
    void reset(double sampleRate) {
        rate=std::max(8000.0,sampleRate);
        frameCount=0;energy=kickEnergy=previous=previousKick=low=0;
        history.fill(0);events.fill(0);lowEvents.fill(0);trace.fill(0);marks.fill(0);
        chroma.fill(0);bass.fill(0);position=wavePosition=fftPosition=populated=0;
        audioSamples=0;fftFrames=0;fftInput.fill(0);
        lowFactor=1-std::exp(-2*pi*145/static_cast<float>(rate));
        fftHop=static_cast<int>(rate*.16);
    }
    void push(const float* left,const float* right,int count,bool pitch) {
        for(int i=0;i<count;++i) {
            const float l=left[i],r=right?right[i]:l;
            const float input=(l+r)*.5f;
            const float amplitude=(l*l+r*r)*.5f;
            low+=lowFactor*(input-low);
            energy+=amplitude;kickEnergy+=low*low;
            if(pitch) {
                fftInput[fftPosition]=std::abs(l)>std::abs(input)*1.8f?l:input;
                fftPosition=(fftPosition+1)%fftN;
                if(++fftFrames>=fftHop){if(audioSamples>=fftN)chromaFrame();fftFrames=0;}
            }
            ++audioSamples;
            if(++frameCount>=static_cast<int>(rate*.01)) {
                const float amplitudeNow=std::sqrt(energy/frameCount),body=std::sqrt(kickEnergy/frameCount);
                events[position]=std::max(0.0f,amplitudeNow-previous*1.04f);
                lowEvents[position]=std::max(0.0f,body-previousKick*1.07f);
                history[position]=amplitudeNow;
                trace[wavePosition]=amplitudeNow;
                marks[wavePosition]=events[position]>.018f&&amplitudeNow>previous*1.4f?1.0f:0.0f;
                previous=amplitudeNow;previousKick=body;
                position=(position+1)%historySize;
                wavePosition=(wavePosition+1)%trace.size();
                populated=std::min(historySize,populated+1);
                energy=kickEnergy=0;frameCount=0;
            }
        }
    }
    Findings result() const {
        Findings f;
        f.level=previous;
        for(size_t i=0;i<trace.size();++i) {
            f.waveform[i]=trace[(wavePosition+i)%trace.size()];
            f.onsets[i]=marks[(wavePosition+i)%marks.size()];
        }
        if(populated>230) {
            const auto broad=estimate(events);
            const auto pulse=estimate(lowEvents);
            if(broad.lag>0){
                f.autocorrelation=6000.0f/broad.lag;
                f.comb=6000.0f/broad.comb;
                f.kick=pulse.lag>0?6000.0f/pulse.lag:0;
                f.tempo=f.comb;
                f.tempoConfidence=broad.confidence;
            }
        }
        const float max=*std::max_element(chroma.begin(),chroma.end());
        if(max>.000001f) {
            for(size_t i=0;i<chroma.size();++i)f.chroma[i]=chroma[i]/max;
            chooseKeys(f);
        }
        return f;
    }

private:
    static constexpr int historySize=1300,fftN=8192;
    struct Estimate {float lag=0,comb=0,confidence=0;};
    using Track=std::array<float,historySize>;
    Estimate estimate(const Track& track) const {
        std::array<float,141> curve{};
        const int start=(position+historySize-populated)%historySize;
        float total=0;
        for(int n=0;n<populated;++n){const float x=track[(start+n)%historySize];total+=x*x;}
        if(total<.00005f)return {};
        for(int lag=25;lag<=140;++lag) {
            float cross=0,a=0,b=0;
            for(int n=lag;n<populated;++n){
                const float x=track[(start+n)%historySize],y=track[(start+n-lag)%historySize];
                cross+=x*y;a+=x*x;b+=y*y;
            }
            curve[lag]=cross/std::sqrt(std::max(.0000001f,a*b));
        }
        int single=0,combLag=0;float best=0,bestComb=0;
        for(int lag=27;lag<139;++lag) {
            if(curve[lag]<curve[lag-1]||curve[lag]<curve[lag+1])continue;
            const float preference=1-.13f*std::abs(std::log2(55.0f/lag));
            const float score=curve[lag]*preference;
            if(score>best){best=score;single=lag;}
            const float harmonic=2*lag<=140?curve[2*lag]:0;
            const float combScore=(.84f*curve[lag]+.16f*harmonic)*preference;
            if(combScore>bestComb){bestComb=combScore;combLag=lag;}
        }
        if(best<.12f||combLag==0)return {};
        const auto refine=[&](int k){
            const float a=curve[k-1],b=curve[k],c=curve[k+1],den=a-2*b+c;
            return k+(std::abs(den)>1e-6f?std::clamp(.5f*(a-c)/den,-.5f,.5f):0);
        };
        return {refine(single),refine(combLag),std::clamp(bestComb,0.0f,1.0f)};
    }
    void chromaFrame(){
        float power=0;
        for(int i=0;i<fftN;++i) {
            const float x=fftInput[(fftPosition+i)%fftN];
            power+=x*x;fft[i]=x*(.5f-.5f*std::cos(2*pi*i/(fftN-1)));
        }
        if(power/fftN<1e-7f)return;
        for(int i=1,j=0;i<fftN;++i){
            int bit=fftN>>1;
            for(;j&bit;bit>>=1)j^=bit;
            j^=bit;if(i<j)std::swap(fft[i],fft[j]);
        }
        for(int n=2;n<=fftN;n*=2) {
            const auto step=std::polar(1.0f,-2*pi/n);
            for(int start=0;start<fftN;start+=n){
                std::complex<float> factor(1);
                for(int offset=0;offset<n/2;++offset){
                    const auto a=fft[start+offset],b=fft[start+offset+n/2]*factor;
                    fft[start+offset]=a+b;fft[start+offset+n/2]=a-b;factor*=step;
                }
            }
        }
        const int high=std::min(fftN/2-2,static_cast<int>(2100*fftN/rate));
        for(int k=1;k<=high+1;++k)magnitudes[k]=std::abs(fft[k]);
        const auto loudest=*std::max_element(magnitudes.begin()+1,magnitudes.begin()+high+1);
        for(auto& c:chroma)c*=.985f;
        for(auto& c:bass)c*=.985f;
        for(int k=2;k<high;++k){
            const float middle=magnitudes[k];
            if(middle<loudest*.055f||middle<=magnitudes[k-1]||middle<=magnitudes[k+1])continue;
            const float a=std::log(std::max(.000001f,magnitudes[k-1]));
            const float b=std::log(middle),c=std::log(std::max(.000001f,magnitudes[k+1]));
            const float f=static_cast<float>((k+std::clamp(.5f*(a-c)/(a-2*b+c),-.5f,.5f))*rate/fftN);
            if(f<45)continue;
            const float midi=69+12*std::log2(f/440);
            const int rounded=static_cast<int>(std::lround(midi));
            const float amp=(middle/loudest)*(1-.7f*std::abs(midi-rounded));
            chroma[rounded%12]+=amp;
            if(f<265)bass[rounded%12]+=amp;
        }
    }
    void chooseKeys(Findings& f) const {
        constexpr std::array<float,12> kMajor{6.35f,2.23f,3.48f,2.33f,4.38f,4.09f,2.52f,5.19f,2.39f,3.66f,2.29f,2.88f};
        constexpr std::array<float,12> kMinor{6.33f,2.68f,3.52f,5.38f,2.60f,3.53f,2.54f,4.75f,3.98f,2.69f,3.34f,3.17f};
        constexpr std::array<float,12> tMajor{5,.4f,3.5f,.5f,4.6f,4,.5f,4.7f,.4f,3.5f,1.0f,4};
        constexpr std::array<float,12> tMinor{5,.4f,3.5f,4.6f,.5f,4,.5f,4.7f,3.8f,.5f,3,2.8f};
        const float bassMax=std::max(.001f,*std::max_element(bass.begin(),bass.end()));
        std::array<Ranked,24> ranks{};
        f.alternateMethod.score=-10;
        for(int n=0;n<24;++n){
            const int root=n%12;const bool minor=n>=12;
            const float kk=correlation(chroma,minor?kMinor:kMajor,root);
            const float t=correlation(chroma,minor?tMinor:tMajor,root);
            const float anchor=.11f*bass[root]/bassMax;
            ranks[n]={root,minor,.68f*kk+.32f*t+anchor};
            if(t>f.alternateMethod.score)f.alternateMethod={root,minor,t};
        }
        std::partial_sort(ranks.begin(),ranks.begin()+4,ranks.end(),[](auto a,auto b){return a.score>b.score;});
        std::copy_n(ranks.begin(),4,f.keys.begin());
        f.keyConfidence=std::clamp(.37f*ranks[0].score+1.65f*(ranks[0].score-ranks[1].score),0.0f,1.0f);
    }
    Track history{},events{},lowEvents{};
    std::array<float,256> trace{},marks{};
    std::array<float,12> chroma{},bass{};
    std::array<float,fftN> fftInput{},magnitudes{};
    std::array<std::complex<float>,fftN> fft{};
    double rate=48000;
    int frameCount=0,populated=0,position=0,fftPosition=0,fftFrames=0,fftHop=7680;
    size_t wavePosition=0,audioSamples=0;
    float energy=0,kickEnergy=0,previous=0,previousKick=0,low=0,lowFactor=0;
};
}
