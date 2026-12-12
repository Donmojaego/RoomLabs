#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

namespace retro {
constexpr int games=20, patches=20;
constexpr float pi=3.14159265358979f;
struct Patch { float pulse,wave,noise,duty,attack,decay,sustain,release,cutoff,octave,vibrato; int shape,arp,drum; };
constexpr std::array<Patch,patches> bank {{
 { .85f,.20f,0,.24f,.004f,.18f,.72f,.08f,6800,0,.002f,0,0,0 },
 { .65f,.38f,0,.49f,.008f,.17f,.73f,.12f,4800,-1,.001f,0,0,0 },
 { .10f,.83f,.06f,.49f,.001f,.14f,0,.065f,2400,-2,0,0,0,1 },
 { .61f,.48f,0,.12f,.004f,.22f,.70f,.16f,6700,0,.003f,1,1,0 },
 { .20f,.75f,.08f,.51f,.11f,.28f,.86f,.45f,4500,0,.006f,3,0,0 },
 { .75f,.51f,.03f,.28f,.009f,.12f,.44f,.13f,3400,-1,.003f,2,0,0 },
 { .09f,.89f,0,.49f,.003f,.30f,.15f,.23f,5700,1,.001f,2,0,0 },
 { .18f,.28f,.75f,.49f,.001f,.075f,0,.08f,7600,0,0,2,0,2 },
 { .92f,.08f,0,.75f,.006f,.13f,.64f,.08f,7300,0,.006f,1,0,0 },
 { .45f,.79f,.02f,.37f,.06f,.28f,.80f,.37f,3900,0,.004f,4,0,0 },
 { .26f,.80f,.05f,.52f,.002f,.22f,.24f,.17f,6900,1,.003f,3,2,0 },
 { .67f,.52f,0,.26f,.003f,.095f,.67f,.065f,3200,-2,.001f,4,1,0 },
 { .02f,.16f,.92f,.49f,.001f,.12f,0,.10f,9800,1,0,0,0,3 },
 { .64f,.64f,0,.44f,.011f,.24f,.50f,.20f,6600,0,.005f,2,2,0 },
 { .19f,.89f,0,.53f,.16f,.33f,.92f,.48f,2300,-1,.007f,1,0,0 },
 { .93f,.20f,.06f,.19f,.004f,.15f,.35f,.13f,8700,1,.008f,2,0,0 },
 { .16f,.66f,.22f,.32f,.009f,.14f,.38f,.26f,5300,0,.013f,3,2,0 },
 { .62f,.34f,.06f,.63f,.006f,.17f,.70f,.12f,2700,-1,.004f,3,0,0 },
 { .28f,.59f,.14f,.43f,.021f,.24f,.25f,.31f,8300,0,.011f,4,1,0 },
 { .35f,.54f,.28f,.31f,.001f,.29f,0,.16f,7500,1,.019f,4,2,1 }
}};
struct Params { int game=0,preset=0;float pulse=1,wave=1,noise=1,master=.72f,character=0,filter=1,attack=1,release=1;bool mono=false,lofi=false; };
class Synth {
    struct Voice { int key=-1,channel=0; float a=0,b=0,w=0,env=0,age=0,velocity=0,low=0,noiseClock=0,lastNoise=0;uint32_t lfsr=0x75b1;bool held=false; };
public:
    void prepare(double sr) { rate=static_cast<float>(std::max(sr,1.0)); voices={}; output=0; hold=0; mixInitial=true; heldOutput={}; }
    void noteOn(int key,int channel,float velocity,bool mono) {
        auto* pick=&voices.front();
        if(mono) allOff(true);
        for(auto& voice:voices) {
            if(voice.key==key&&voice.channel==channel){pick=&voice;break;}
            if(voice.key<0){pick=&voice;break;}
            if(voice.env<pick->env) pick=&voice;
        }
        *pick={};
        pick->key=key;pick->channel=channel;pick->velocity=velocity;pick->held=true;
        pick->lfsr=0x451fu+static_cast<uint32_t>(key*17+channel);
    }
    void noteOff(int key,int channel){for(auto& v:voices) if(v.key==key&&v.channel==channel)v.held=false;}
    void allOff(bool immediate=false){for(auto& v:voices){v.held=false;if(immediate)v.key=-1;}}
    std::array<float,2> sample(const Params& p) {
        Patch patch=bank[std::clamp(p.preset,0,19)];
        // Prime permutation gives a different palette for each game's bank.
        const float identity=(static_cast<float>((p.game*13)%20)-9.5f)/19.0f;
        patch.duty=std::clamp(patch.duty+identity*.14f+p.character*.09f,.10f,.82f);
        patch.cutoff=std::min(rate*.44f,patch.cutoff*std::exp2(identity*.85f+p.character*.42f)*p.filter);
        patch.vibrato+=std::max(0.0f,p.character)*.004f+std::abs(identity)*.002f;
        patch.attack*=p.attack;patch.release*=p.release;
        const float lp=-std::expm1(-2*pi*patch.cutoff/rate);
        const float slew=-std::expm1(-1.0f/(rate*.020f));
        if(mixInitial){mix={p.pulse,p.wave,p.noise,p.master};mixInitial=false;}
        const std::array targets{p.pulse,p.wave,p.noise,p.master};
        for(size_t i=0;i<targets.size();++i) mix[i]+=slew*(targets[i]-mix[i]);
        std::array<float,2> buffer{};
        int count=0;
        for(auto& v:voices) {
            if(v.key<0)continue;
            ++count;
            v.age+=1/rate;
            const float stage=v.age<patch.attack?v.age/patch.attack:
                std::lerp(1.0f,patch.sustain,std::clamp((v.age-patch.attack)/patch.decay,0.0f,1.0f));
            if(v.held) v.env=stage;
            else v.env*=std::exp(-5.0f/(rate*patch.release));
            if(v.env<.00008f && !v.held){v.key=-1;continue;}
            constexpr std::array<int,4> pattern{0,7,12,4};
            const int arp=patch.arp?pattern[static_cast<unsigned>(v.age*(patch.arp==1?11:16))%pattern.size()]:0;
            const float sweep=patch.drum==1?22*std::exp(-v.age*50):0;
            const float midi=v.key+patch.octave*12+arp+sweep+
                std::sin(v.age*2*pi*(5+identity))*patch.vibrato*12;
            const float inc=std::min(.40f,440.0f*std::exp2((midi-69)/12)/rate);
            v.a=wrap(v.a+inc);v.b=wrap(v.b+inc*(1.004f+identity*.003f));v.w=wrap(v.w+inc);
            const float pulse=pulseAt(v.a,patch.duty,inc)*.69f+pulseAt(v.b,1-patch.duty,inc)*.31f;
            const float triangle=1-4*std::abs(v.w-.5f);
            float wave=triangle;
            if(patch.shape==1) wave=std::sin(v.w*2*pi);
            else if(patch.shape==2) wave=.72f*std::sin(v.w*2*pi)+.28f*std::sin(v.w*4*pi);
            else if(patch.shape==3) wave=std::round((1-4*std::abs(std::floor(v.w*32)/32-.5f))*7)/7;
            else if(patch.shape==4) wave=.72f*triangle+.28f*std::sin(v.w*6*pi);
            v.noiseClock+=std::min(.9f,(patch.drum==3?13800.0f:3300.0f+inc*rate)/rate);
            if(v.noiseClock>=1) {
                v.noiseClock-=1;
                const uint32_t bit=(v.lfsr^(v.lfsr>>1))&1u;
                v.lfsr=(v.lfsr>>1)|(bit<<(patch.drum==3?6:14));
                if(v.lfsr==0)v.lfsr=1;
                v.lastNoise=(v.lfsr&1)?1.0f:-1.0f;
            }
            const float raw=(pulse*mix[0]*patch.pulse+wave*mix[1]*patch.wave+
                  v.lastNoise*mix[2]*patch.noise*std::exp(-v.age*(patch.drum?8:1)))*v.env*v.velocity;
            v.low+=lp*(raw-v.low);
            const float pan=static_cast<float>((v.key%5)-2)*.027f;
            buffer[0]+=v.low*(1-pan);
            buffer[1]+=v.low*(1+pan);
        }
        output+=slew*((count>1?1/std::sqrt(static_cast<float>(count)):1)-output);
        for(auto& s:buffer) s=.78f*std::tanh(s*output*mix[3]*.71f);
        if(p.lofi) {
            if(hold==0) for(size_t i=0;i<2;++i) heldOutput[i]=std::round(buffer[i]*31)/31;
            hold=(hold+1)%4;
            return heldOutput;
        }
        hold=0;
        return buffer;
    }
private:
    static float wrap(float x){return x>=1?x-1:x;}
    static float edge(float x,float step) {
        if(x<step){x/=step;return x+x-x*x-1;}
        if(x>1-step){x=(x-1)/step;return x*x+x+x+1;}
        return 0;
    }
    static float pulseAt(float phase,float duty,float step) {
        const float shifted=wrap(phase+1-duty);
        return (phase<duty?1.0f:-1.0f)+edge(phase,step)-edge(shifted,step);
    }
    std::array<Voice,16> voices{};
    std::array<float,2> heldOutput{};
    std::array<float,4> mix{};
    float rate=48000,output=0;
    int hold=0;
    bool mixInitial=true;
};
}
