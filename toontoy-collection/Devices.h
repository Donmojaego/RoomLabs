#pragma once
#include "Dsp.h"
namespace toon {
#if TOON_DEVICE == 0
inline constexpr auto product=Type::preamp;
inline constexpr std::array parameters{
    Parameter{"input","Gain",-12,24,0,0.1f,"dB",false},
    Parameter{"drive","Transformateur",0,6,1,0.01f,"",false},
    Parameter{"mode","MIC / LINE",0,1,0,1,"",false},
    Parameter{"band_gain_0","LF",-16,16,0,0.1f,"dB",false},
    Parameter{"band_gain_1","MF",-16,16,0,0.1f,"dB",false},
    Parameter{"band_gain_3","HF",-16,16,0,0.1f,"dB",false},
    Parameter{"f1","Fréquence MF",120,7200,720,1,"Hz",true},
    Parameter{"highpass","Coupe-bas",0,320,0,1,"Hz",false},
    Parameter{"output","Sortie",-24,12,-2,0.1f,"dB",false},
};
#endif
#if TOON_DEVICE == 1
inline constexpr auto product=Type::strip;
inline constexpr std::array parameters{
    Parameter{"highpass","Coupe-bas",0,420,0,1,"Hz",false},
    Parameter{"lowpass","Coupe-haut",1500,22000,22000,1,"Hz",true},
    Parameter{"band_gain_0","Gain B1",-18,18,0,0.1f,"dB",false},
    Parameter{"band_gain_1","Gain B2",-18,18,0,0.1f,"dB",false},
    Parameter{"band_gain_2","Gain B3",-18,18,0,0.1f,"dB",false},
    Parameter{"band_gain_3","Gain B4",-18,18,0,0.1f,"dB",false},
    Parameter{"eq","EQ IN",0,1,1,1,"",false},
    Parameter{"threshold","Seuil",-60,0,-18,0.1f,"dB",false},
    Parameter{"ratio","Ratio",1,20,3,0.1f,":1",false},
    Parameter{"attack","Attaque",0.1f,150,12,0.1f,"ms",true},
    Parameter{"release","Relâchement",20,2000,160,1,"ms",true},
    Parameter{"dynamics","Dynamique",0,1,1,1,"",false},
    Parameter{"routing","DYN → EQ",0,1,0,1,"",false},
    Parameter{"output","Sortie",-24,12,0,0.1f,"dB",false},
};
#endif
#if TOON_DEVICE == 2
inline constexpr auto product=Type::console;
inline constexpr std::array parameters{
    Parameter{"highpass","Coupe-bas",0,420,0,1,"Hz",false},
    Parameter{"lowpass","Coupe-haut",1500,22000,22000,1,"Hz",true},
    Parameter{"band_gain_0","LF",-18,18,0,0.1f,"dB",false},
    Parameter{"f0","Fréq. B1",20,20000,65,1,"Hz",true},
    Parameter{"q0","Q B1",0.18f,12,1,0.01f,"",true},
    Parameter{"band_gain_1","LMF",-18,18,0,0.1f,"dB",false},
    Parameter{"f1","Fréq. B2",20,20000,240,1,"Hz",true},
    Parameter{"q1","Q B2",0.18f,12,1,0.01f,"",true},
    Parameter{"band_gain_2","HMF",-18,18,0,0.1f,"dB",false},
    Parameter{"f2","Fréq. B3",20,20000,900,1,"Hz",true},
    Parameter{"q2","Q B3",0.18f,12,1,0.01f,"",true},
    Parameter{"band_gain_3","HF",-18,18,0,0.1f,"dB",false},
    Parameter{"f3","Fréq. B4",20,20000,2600,1,"Hz",true},
    Parameter{"q3","Q B4",0.18f,12,1,0.01f,"",true},
    Parameter{"eq","EQ IN",0,1,1,1,"",false},
    Parameter{"output","Sortie",-24,12,0,0.1f,"dB",false},
};
#endif
#if TOON_DEVICE == 3
inline constexpr auto product=Type::bus;
inline constexpr std::array parameters{
    Parameter{"threshold","Seuil",-60,0,-18,0.1f,"dB",false},
    Parameter{"output","Sortie",-24,12,0,0.1f,"dB",false},
    Parameter{"attack","Attaque",0.1f,150,12,0.1f,"ms",true},
    Parameter{"release","Relâchement",20,2000,160,1,"ms",true},
    Parameter{"ratio","Ratio",1,20,3,0.1f,":1",false},
    Parameter{"sidechain","SC coupe-bas",0,300,0,1,"Hz",false},
    Parameter{"mix","Mix",0,100,100,0.1f,"%",false},
    Parameter{"mode","Auto Release",0,1,0,1,"",false},
    Parameter{"link","Stéréo liée",0,1,1,1,"",false},
};
#endif
#if TOON_DEVICE == 4
inline constexpr auto product=Type::optical;
inline constexpr std::array parameters{
    Parameter{"threshold","Peak Reduction",0,100,30,0.1f,"%",false},
    Parameter{"output","Sortie",-24,12,0,0.1f,"dB",false},
    Parameter{"mode","Compress / Limit",0,1,0,1,"",false},
    Parameter{"mix","Mix",0,100,100,0.1f,"%",false},
};
#endif
#if TOON_DEVICE == 5
inline constexpr auto product=Type::tube;
inline constexpr std::array parameters{
    Parameter{"output","Sortie",-24,12,0,0.1f,"dB",false},
    Parameter{"ratio","Ratio",1,20,3,0.1f,":1",false},
    Parameter{"threshold","Seuil",-60,0,-18,0.1f,"dB",false},
    Parameter{"attack","Attaque",0.1f,150,12,0.1f,"ms",true},
    Parameter{"release","Relâchement",20,2000,160,1,"ms",true},
    Parameter{"mode","Manual / Fixed",0,1,0,1,"",false},
    Parameter{"mix","Mix",0,100,100,0.1f,"%",false},
};
#endif
#if TOON_DEVICE == 6
inline constexpr auto product=Type::parametric;
inline constexpr std::array parameters{
    Parameter{"band_gain_0","Gain B1",-18,18,0,0.1f,"dB",false},
    Parameter{"f0","Fréq. B1",20,20000,65,1,"Hz",true},
    Parameter{"q0","Q B1",0.18f,12,1,0.01f,"",true},
    Parameter{"band_gain_1","Gain B2",-18,18,0,0.1f,"dB",false},
    Parameter{"f1","Fréq. B2",20,20000,240,1,"Hz",true},
    Parameter{"q1","Q B2",0.18f,12,1,0.01f,"",true},
    Parameter{"band_gain_2","Gain B3",-18,18,0,0.1f,"dB",false},
    Parameter{"f2","Fréq. B3",20,20000,900,1,"Hz",true},
    Parameter{"q2","Q B3",0.18f,12,1,0.01f,"",true},
    Parameter{"band_gain_3","Gain B4",-18,18,0,0.1f,"dB",false},
    Parameter{"f3","Fréq. B4",20,20000,2600,1,"Hz",true},
    Parameter{"q3","Q B4",0.18f,12,1,0.01f,"",true},
    Parameter{"band_gain_4","Gain B5",-18,18,0,0.1f,"dB",false},
    Parameter{"f4","Fréq. B5",20,20000,6200,1,"Hz",true},
    Parameter{"q4","Q B5",0.18f,12,1,0.01f,"",true},
    Parameter{"band_gain_5","Gain B6",-18,18,0,0.1f,"dB",false},
    Parameter{"f5","Fréq. B6",20,20000,12200,1,"Hz",true},
    Parameter{"q5","Q B6",0.18f,12,1,0.01f,"",true},
    Parameter{"highpass","Coupe-bas",0,420,0,1,"Hz",false},
    Parameter{"lowpass","Coupe-haut",1500,22000,22000,1,"Hz",true},
    Parameter{"eq","EQ IN",0,1,1,1,"",false},
    Parameter{"dynamics","EQ dynamique",0,1,0,1,"",false},
    Parameter{"threshold","Seuil",-60,0,-18,0.1f,"dB",false},
    Parameter{"midSide","M/S",0,1,0,1,"",false},
    Parameter{"output","Sortie",-24,12,0,0.1f,"dB",false},
};
#endif
#if TOON_DEVICE == 7
inline constexpr auto product=Type::spectrum;
inline constexpr std::array parameters{
    Parameter{"a0","B1",-12,12,0,0.1f,"dB",false},
    Parameter{"a1","B2",-12,12,0,0.1f,"dB",false},
    Parameter{"a2","B3",-12,12,0,0.1f,"dB",false},
    Parameter{"a3","B4",-12,12,0,0.1f,"dB",false},
    Parameter{"a4","B5",-12,12,0,0.1f,"dB",false},
    Parameter{"a5","B6",-12,12,0,0.1f,"dB",false},
    Parameter{"x0","Crossover 1",30,180,95,1,"Hz",true},
    Parameter{"x1","Crossover 2",130,550,280,1,"Hz",true},
    Parameter{"x2","Crossover 3",420,1800,950,1,"Hz",true},
    Parameter{"x3","Crossover 4",1500,5400,2900,1,"Hz",true},
    Parameter{"x4","Crossover 5",4500,14500,7800,1,"Hz",true},
    Parameter{"input","Entrée",-18,18,0,0.1f,"dB",false},
    Parameter{"output","Sortie",-24,12,0,0.1f,"dB",false},
    Parameter{"mix","Mix",0,100,100,0.1f,"%",false},
    Parameter{"mode","Comp / Exp / EQ / Sat",0,3,0,1,"",false},
};
#endif
#if TOON_DEVICE == 8
inline constexpr auto product=Type::mastering;
inline constexpr std::array parameters{
    Parameter{"band_gain_0","Gain B1",-18,18,0,0.1f,"dB",false},
    Parameter{"band_gain_1","Gain B2",-18,18,0,0.1f,"dB",false},
    Parameter{"band_gain_2","Gain B3",-18,18,0,0.1f,"dB",false},
    Parameter{"band_gain_3","Gain B4",-18,18,0,0.1f,"dB",false},
    Parameter{"band_gain_4","Gain B5",-18,18,0,0.1f,"dB",false},
    Parameter{"band_gain_5","Gain B6",-18,18,0,0.1f,"dB",false},
    Parameter{"t0","Seuil B1",-60,0,-18,0.1f,"dB",false},
    Parameter{"r0","Ratio B1",1,12,2,0.1f,":1",false},
    Parameter{"at0","Attaque B1",0.1f,150,12,0.1f,"ms",true},
    Parameter{"re0","Release B1",20,2000,160,1,"ms",true},
    Parameter{"t1","Seuil B2",-60,0,-18,0.1f,"dB",false},
    Parameter{"r1","Ratio B2",1,12,2,0.1f,":1",false},
    Parameter{"at1","Attaque B2",0.1f,150,12,0.1f,"ms",true},
    Parameter{"re1","Release B2",20,2000,160,1,"ms",true},
    Parameter{"t2","Seuil B3",-60,0,-18,0.1f,"dB",false},
    Parameter{"r2","Ratio B3",1,12,2,0.1f,":1",false},
    Parameter{"at2","Attaque B3",0.1f,150,12,0.1f,"ms",true},
    Parameter{"re2","Release B3",20,2000,160,1,"ms",true},
    Parameter{"t3","Seuil B4",-60,0,-18,0.1f,"dB",false},
    Parameter{"r3","Ratio B4",1,12,2,0.1f,":1",false},
    Parameter{"at3","Attaque B4",0.1f,150,12,0.1f,"ms",true},
    Parameter{"re3","Release B4",20,2000,160,1,"ms",true},
    Parameter{"t4","Seuil B5",-60,0,-18,0.1f,"dB",false},
    Parameter{"r4","Ratio B5",1,12,2,0.1f,":1",false},
    Parameter{"at4","Attaque B5",0.1f,150,12,0.1f,"ms",true},
    Parameter{"re4","Release B5",20,2000,160,1,"ms",true},
    Parameter{"t5","Seuil B6",-60,0,-18,0.1f,"dB",false},
    Parameter{"r5","Ratio B6",1,12,2,0.1f,":1",false},
    Parameter{"at5","Attaque B6",0.1f,150,12,0.1f,"ms",true},
    Parameter{"re5","Release B6",20,2000,160,1,"ms",true},
    Parameter{"x0","Crossover 1",30,180,95,1,"Hz",true},
    Parameter{"x1","Crossover 2",130,550,280,1,"Hz",true},
    Parameter{"x2","Crossover 3",420,1800,950,1,"Hz",true},
    Parameter{"x3","Crossover 4",1500,5400,2900,1,"Hz",true},
    Parameter{"x4","Crossover 5",4500,14500,7800,1,"Hz",true},
    Parameter{"input","Entrée",-18,18,0,0.1f,"dB",false},
    Parameter{"output","Sortie",-24,12,0,0.1f,"dB",false},
    Parameter{"mix","Mix",0,100,100,0.1f,"%",false},
    Parameter{"mode","Comp / Exp / EQ / Sat",0,3,0,1,"",false},
    Parameter{"attack","Attaque",0.1f,150,12,0.1f,"ms",true},
    Parameter{"release","Relâchement",20,2000,160,1,"ms",true},
    Parameter{"knee","Knee",0,18,4,0.1f,"dB",false},
    Parameter{"enhancer","Enhancer",0,100,0,0.1f,"%",false},
    Parameter{"width","Spatializer",0,200,100,0.1f,"%",false},
    Parameter{"loudness","Loudness",0,100,0,0.1f,"%",false},
    Parameter{"lookahead","Lookahead",0,18,0,0.1f,"ms",false},
    Parameter{"link","Link",0,1,1,1,"",false},
    Parameter{"midSide","M/S",0,1,0,1,"",false},
};
#endif
#if TOON_DEVICE == 9
inline constexpr auto product=Type::headshot;
inline constexpr std::array parameters{
    Parameter{"drive","Drive",0,12,1,0.01f,"",false},
    Parameter{"tone","Tone",-12,12,0,0.1f,"dB",false},
    Parameter{"mix","Mix",0,100,100,0.1f,"%",false},
    Parameter{"output","Sortie",-24,12,0,0.1f,"dB",false},
    Parameter{"mode","Tube / British / Tape / Extreme",0,3,0,1,"",false},
};
#endif

using Values=std::array<float,parameters.size()>;
inline Controls configure(const Values& values) {
    const auto value=[&](std::string_view id,float fallback) {
        for(size_t i=0;i<parameters.size();++i)if(id==parameters[i].id)return values[i];
        return fallback;
    };
    constexpr const char* gains[]{"band_gain_0","band_gain_1","band_gain_2","band_gain_3","band_gain_4","band_gain_5"};
    constexpr const char* frequencies[]{"f0","f1","f2","f3","f4","f5"};
    constexpr const char* qs[]{"q0","q1","q2","q3","q4","q5"};
    constexpr const char* amounts[]{"a0","a1","a2","a3","a4","a5"};
    constexpr const char* thresholds[]{"t0","t1","t2","t3","t4","t5"};
    constexpr const char* ratios[]{"r0","r1","r2","r3","r4","r5"};
    constexpr const char* attacks[]{"at0","at1","at2","at3","at4","at5"};
    constexpr const char* releases[]{"re0","re1","re2","re3","re4","re5"};
    constexpr const char* crossovers[]{"x0","x1","x2","x3","x4"};
    constexpr float consoleF[]{90,380,2100,9800,13200,17000}, cross[]{95,280,950,2900,7800};
    Controls p;
    p.input=value("input",0);p.output=value("output",0);p.mix=value("mix",100)*.01f;
    p.threshold=value("threshold",-18);p.ratio=value("ratio",3);
    p.attack=value("attack",12);p.release=value("release",160);p.knee=value("knee",4);
    p.highpass=value("highpass",0);p.lowpass=value("lowpass",22000);p.sidechain=value("sidechain",0);
    p.drive=value("drive",0);p.tone=value("tone",0);p.width=value("width",100)*.01f;
    p.enhancer=value("enhancer",0)*.01f;p.loudness=value("loudness",0)*.01f;
    p.lookahead=value("lookahead",0);
    p.mode=static_cast<int>(value("mode",0));p.eq=value("eq",1)>.5f;p.dynamics=value("dynamics",1)>.5f;
    p.link=value("link",1)>.5f;p.midSide=value("midSide",0)>.5f;p.routing=value("routing",0)>.5f;
    if constexpr(product==Type::preamp){p.input+=p.mode==0?6:0;if(p.drive<.01f)p.input-=2;}
    if constexpr(product==Type::optical){p.threshold*=-.58f;p.attack=10;p.release=340;p.ratio=p.mode==1?12:3;p.knee=p.mode==1?1.5f:9;}
    if constexpr(product==Type::tube){p.knee=8;if(p.mode==1){p.attack=1;p.release=85;}}
    if constexpr(product==Type::headshot)p.output-=2;
    for(size_t i=0;i<p.bands.size();++i) {
        auto& b=p.bands[i];
        b.frequency=value(frequencies[i],consoleF[i]);b.q=value(qs[i],.8f);b.gain=value(gains[i],0);
        b.threshold=value(thresholds[i],-18);b.ratio=value(ratios[i],2);
        b.attack=value(attacks[i],12)*p.attack/12;b.release=value(releases[i],160)*p.release/160;
        if constexpr(product==Type::spectrum) {
            const float amount=value(amounts[i],0);
            b.gain=amount;b.ratio=1+std::abs(amount)*.15f;
        }
    }
    float previous=18;
    for(size_t i=0;i<p.crossover.size();++i){
        previous=std::clamp(value(crossovers[i],cross[i]),previous*1.3f,18000.0f);
        p.crossover[i]=previous;
    }
    return p;
}
}
