#pragma once
#include "Controls.h"
#include <complex>

namespace device {
using namespace rlpanel;
constexpr double tail=0;
#define RL_SKIN_MODEL 1
constexpr std::array models{"4000","9000","1073","1081","7550 API","A Range","732C Harrison","69","ISA","TG 12345","8078","Abbey Roots"};
constexpr std::array parameters{
 Parameter{"model","Console",0,11,1,0,"",models.data()},
 Parameter{"hpf","Passe-haut",0,400,1,0,"Hz"}, Parameter{"lpf","Passe-bas",2500,22000,1,22000,"Hz"},
 Parameter{"lfGain","Grave",-15,15,.1f,0,"dB"},Parameter{"lfFreq","Freq. grave",25,450,1,90,"Hz"},Parameter{"lfQ","Q grave",.25f,4,.01f,.70f,""},
 Parameter{"lmGain","Bas médium",-15,15,.1f,0,"dB"},Parameter{"lmFreq","Freq. bas médium",100,2400,1,420,"Hz"},Parameter{"lmQ","Q bas médium",.25f,4,.01f,1,""},
 Parameter{"hmGain","Haut médium",-15,15,.1f,0,"dB"},Parameter{"hmFreq","Freq. haut médium",450,8500,1,2500,"Hz"},Parameter{"hmQ","Q haut médium",.25f,4,.01f,1,""},
 Parameter{"hfGain","Aigu",-15,15,.1f,0,"dB"},Parameter{"hfFreq","Freq. aigu",1500,18000,1,9500,"Hz"},Parameter{"hfQ","Q aigu",.25f,4,.01f,.70f,""},
 Parameter{"output","Sortie",-24,12,.1f,0,"dB"},Parameter{"bell","Grave/aigu cloche",0,1,1,0,""},
 Parameter{"enabled","Bandes actives",0,15,1,15,"",nullptr,false},
 Parameter{"analog","Analogique",0,1,1,1,"",nullptr,false}
};
constexpr std::array presets{
 Preset<19>{"Vocal Presence",{1,85,22000,-2,110,.7f,-3,360,.85f,3,3000,1.05f,2,10000,.7f,-2,0,15,1}},
 Preset<19>{"Drum Bus",{4,31,19000,2.4f,72,.72f,-2.5f,410,1.1f,2,2400,1.1f,1,9300,.7f,-4,0,15,1}},
 Preset<19>{"Warm Bass",{2,27,10500,3,105,.7f,-2,450,1,1,1150,.8f,-2,9000,.7f,-4,0,15,1}},
 Preset<19>{"Console Punch",{0,38,19000,2,125,.8f,-2,570,1.1f,3,2400,1.2f,1.2f,10300,.7f,-4,0,15,1}},
 Preset<19>{"Airy Mix",{8,25,22000,-1.2f,65,.7f,-1,290,.8f,.3f,2900,1,2.7f,13800,.7f,-3,0,15,1}},
 Preset<19>{"Cut Mud",{6,73,17000,-1.7f,120,.7f,-5,290,1.5f,-1.6f,720,1.25f,.2f,10000,.7f,-1,0,15,1}}
};
constexpr std::array skinNames{"British 4000","1073","Console Library","TG 12345","British 8078","A Range","Abbey Roots","7550 API","732C Harrison"};
// Console choisie automatiquement quand on passe sur la façade (-1 = garder la console actuelle).
constexpr std::array skinModel{-1,2,-1,9,10,5,11,4,6};
constexpr std::array skinRatio{1.309f,.793f,1.414f,1.692f,1.733f,1.549f,1.586f,1.017f,1.067f};
constexpr std::array<unsigned,9> accent{0xffffb347,0xffffc96b,0xffffb347,0xffff5a4a,0xfff3e1a8,0xffffd27a,0xffe84a3a,0xffffc35a,0xff9bea3a};
// Positions d'après la maquette « EQ VINTAGE LABS » (A British 4000, B 1073, C Console Library).
constexpr std::array<std::array<Slot,15>,9> slots{{
 {{{1,.106f,.239f,.031f},{2,.106f,.876f,.031f},
   {3,.236f,.304f,.030f},{4,.349f,.311f,.025f},{5,.469f,.304f,.030f},
   {6,.236f,.442f,.030f},{7,.349f,.448f,.025f},{8,.469f,.442f,.030f},
   {9,.236f,.577f,.030f},{10,.349f,.584f,.025f},{11,.469f,.577f,.030f},
   {12,.236f,.715f,.030f},{13,.349f,.721f,.025f},{14,.469f,.715f,.030f},
   {15,.909f,.859f,.034f}}},
 {{{15,.332f,.215f,.098f},{13,.207f,.461f,.064f},{12,.565f,.461f,.044f},
   {7,.213f,.643f,.064f},{6,.565f,.643f,.044f},{4,.213f,.830f,.064f},{3,.565f,.832f,.044f}}},
 {{{1,.773f,.461f,.028f},{2,.908f,.461f,.028f},
   {3,.083f,.732f,.026f},{4,.154f,.732f,.026f},{5,.226f,.732f,.026f},
   {6,.314f,.732f,.026f},{7,.385f,.732f,.026f},{8,.456f,.732f,.026f},
   {9,.545f,.732f,.026f},{10,.616f,.732f,.026f},{11,.687f,.732f,.026f},
   {12,.776f,.732f,.026f},{13,.847f,.732f,.026f},{14,.919f,.732f,.026f},
   {15,.909f,.900f,.030f}}},
 // TG 12345 : BASS, PRESENCE (fréquence), TREBLE ; OUTPUT = fader dessiné
 {{{3,.196f,.738f,.040f},{10,.433f,.769f,.032f},{12,.666f,.738f,.040f}}},
 // British 8078
 {{{15,.121f,.396f,.046f},{1,.123f,.741f,.022f},
   {4,.295f,.356f,.029f},{3,.295f,.617f,.034f},{7,.447f,.356f,.029f},{6,.447f,.617f,.034f},
   {10,.599f,.356f,.029f},{9,.599f,.617f,.034f},{13,.749f,.356f,.029f},{12,.749f,.617f,.034f},
   {2,.896f,.330f,.023f}}},
 // A Range : fréquences ; gains = faders dessinés
 {{{13,.159f,.236f,.038f},{10,.159f,.430f,.038f},{7,.159f,.621f,.038f},{4,.159f,.818f,.038f}}},
 // Abbey Roots
 {{{1,.101f,.336f,.026f},{2,.101f,.616f,.026f},
   {13,.336f,.264f,.030f},{12,.514f,.259f,.030f},{10,.336f,.445f,.030f},{9,.514f,.445f,.030f},
   {7,.336f,.631f,.030f},{6,.514f,.631f,.030f},{4,.336f,.818f,.030f},{3,.514f,.818f,.030f},
   {15,.862f,.271f,.035f}}},
 // 7550 API : gains (anneau bleu)
 {{{12,.322f,.237f,.062f},{9,.322f,.522f,.062f},{3,.322f,.811f,.062f}}},
 // 732C Harrison
 {{{13,.353f,.232f,.040f},{12,.573f,.232f,.036f},{10,.353f,.432f,.040f},{9,.573f,.432f,.036f},
   {7,.353f,.627f,.040f},{6,.573f,.627f,.036f},{4,.353f,.827f,.040f},{3,.573f,.827f,.036f},
   {1,.843f,.226f,.036f},{2,.843f,.414f,.036f}}}
}};
struct Coeff {float b0=1,b1=0,b2=0,a1=0,a2=0;};
inline Coeff make(float hz,float rate,float q,float amount,int kind) {
 hz=std::clamp(hz,10.0f,.475f*rate);q=std::max(.22f,q);
 const float w=2*pi*hz/rate,c=std::cos(w),s=std::sin(w),alpha=s/(2*q),A=gain(amount*.5f);
 float b0,b1,b2,a0,a1,a2;
 if(kind==0||kind==1){
  const float d=kind==0?(1+c)*.5f:(1-c)*.5f;
  b0=b2=d;b1=kind==0?-2*d:2*d;a0=1+alpha;a1=-2*c;a2=1-alpha;
 }else if(kind==2){
  b0=1+alpha*A;b1=-2*c;b2=1-alpha*A;a0=1+alpha/A;a1=b1;a2=1-alpha/A;
 }else{
  const float x=A+1,y=A-1,k=2*std::sqrt(A)*alpha;
  if(kind==3){
   b0=A*(x-y*c+k);b1=2*A*(y-x*c);b2=A*(x-y*c-k);
   a0=x+y*c+k;a1=-2*(y+x*c);a2=x+y*c-k;
  }else{
   b0=A*(x+y*c+k);b1=-2*A*(y+x*c);b2=A*(x+y*c-k);
   a0=x-y*c+k;a1=2*(y-x*c);a2=x-y*c-k;
  }
 }
 return {b0/a0,b1/a0,b2/a0,a1/a0,a2/a0};
}
template<class P> auto curve(const P& p,float rate) {
 std::array<Coeff,6> result{};
 if(p[1]>0)result[0]=make(p[1],rate,.707f,0,0);
 if(p[2]<21999)result[1]=make(p[2],rate,.707f,0,1);
 constexpr std::array widths{1.05f,1.45f,.68f,.84f,1.21f,.54f,.95f,.61f,1.18f,.72f,.66f,1.30f};
 constexpr std::array scales{1.0f,.95f,1.05f,1.09f,1.13f,1.03f,1.075f,1.16f,.98f,1.08f,1.06f,.97f};
 const auto model=std::clamp(static_cast<int>(p[0]),0,11);
 for(int b=0;b<4;++b) if(static_cast<int>(p[17])&(1<<b)){
  const int i=3+3*b;
  const float boost=p[i]*scales[model], variable=(model==4?1+std::abs(boost)*.038f:1.0f);
  result[b+2]=make(p[i+1],rate,p[i+2]*widths[model]*variable,boost,
                   (b==0||b==3)&&p[16]<.5f?(b==0?3:4):2);
 }
 return result;
}
// Couleur de chaque console (mode Analogique) : saturation, asymétrie (harmoniques paires),
// couleur fixe du transformateur / des circuits, et souffle très léger.
struct Character { float drive, asym, lowDb, lowHz, midDb, midHz, airDb, airHz, rollHz, noiseDb; };
constexpr std::array<Character,12> characters{{
 {.30f,.015f, .25f, 70, .00f, 800, .35f,14000,30000,-104}, // 4000 : nerveux, haut clair
 {.18f,.008f, .10f, 60, .00f, 800, .15f,16000,32000,-108}, // 9000 : propre, transparent
 {.62f,.075f, .70f, 60, .25f,350, -.20f,12000,21000,-100}, // 1073 : transfo, graves ronds
 {.52f,.060f, .45f, 60, .20f,400, -.10f,12000,22000,-101}, // 1081
 {.55f,.030f, .30f, 90, .35f,1500, .20f,10000,24000,-102}, // 7550 API : médiums poussés, punch
 {.45f,.050f, .20f, 80, .10f,600, .55f,12000,26000,-101}, // A Range : aigus soyeux
 {.35f,.040f, .30f, 70, .15f,500, -.20f,10000,22000,-103}, // 732C Harrison : doux, rond
 {.30f,.030f, .20f, 70, .10f,700, .10f,12000,25000,-104}, // 69
 {.22f,.012f, .15f, 70, .00f,800, .30f,14000,30000,-106}, // ISA : propre et ouvert
 {.70f,.095f, .50f, 70, .40f,2800, -.35f,11000,18500,-99}, // TG 12345 : chaleur, présence
 {.72f,.090f, .85f, 80, .35f,400, -.15f,12000,20500,-99}, // 8078 : graves riches, médiums chauds
 {.20f,.012f, .05f, 50, .00f,800, .10f,16000,34000,-110}, // Abbey Roots : précision mastering
}};
template<class P> auto colour(const P& p,float rate) {
 const auto& c=characters[static_cast<size_t>(std::clamp(static_cast<int>(p[0]),0,11))];
 return std::array<Coeff,4>{make(c.lowHz,rate,.7f,c.lowDb,3),make(c.midHz,rate,.6f,c.midDb,2),
                             make(c.airHz,rate,.7f,c.airDb,4),make(std::min(c.rollHz,.45f*rate),rate,.6f,0,1)};
}
class Engine {
 struct Filter {float d1=0,d2=0;float tick(float in,const Coeff& c){
  const float out=in*c.b0+d1;
  d1=in*c.b1-out*c.a1+d2;d2=in*c.b2-out*c.a2;
  return out;
 }};
public:
 void prepare(double sr){rate=static_cast<float>(std::max(sr,1.0));filters={};tone={};dc={};noiseSeed=22222u;primed=false;counter=0;}
 template<class P> Meter process(float* const* audio,int channels,int samples,const P& p,const Transport&,bool bypass) {
  Meter m;
  if(channels<1)return m;
  if(!primed){
   for(size_t j=0;j<p.size();++j)smoothed[j]=p[j];
   coefficients=curve(smoothed,rate);tint=colour(smoothed,rate);analog=p[18];enabled=bypass?0:1;primed=true;
  }
  const float speed=-std::expm1(-1/(.017f*rate));
  for(int i=0;i<samples;++i){
   enabled+=speed*((bypass?0.0f:1.0f)-enabled);
   for(size_t j=0;j<p.size();++j)
    if(j==0||j>=16)smoothed[j]=p[j];else smoothed[j]+=speed*(p[j]-smoothed[j]);
   if(counter++%16==0){coefficients=curve(smoothed,rate);tint=colour(smoothed,rate);}
   analog+=speed*(p[18]-analog);
   const auto& c=characters[static_cast<size_t>(std::clamp(static_cast<int>(p[0]),0,11))];
   const float drive=1+c.drive*1.6f, hiss=gain(c.noiseDb)*analog;
   const float volume=gain(smoothed[15]);
   for(int ch=0;ch<channels;++ch){
    const float dry=audio[ch][i];float wet=dry;
    for(size_t j=0;j<coefficients.size();++j)wet=filters[ch][j].tick(wet,coefficients[j]);
    if(analog>.0001f){
     // Circuit analogique : couleur du transfo, saturation douce compensée, souffle très fin.
     float t=wet;for(size_t j=0;j<tint.size();++j)t=tone[ch][j].tick(t,tint[j]);
     const float x=t*drive,shaped=(std::tanh(x+c.asym*x*x)-std::tanh(0.0f))/drive;
     const float blocked=shaped-dc[ch][0]+.9995f*dc[ch][1];dc[ch][0]=shaped;dc[ch][1]=blocked;
     noiseSeed=noiseSeed*1664525u+1013904223u;
     const float white=static_cast<float>(noiseSeed>>8)*(1.0f/8388608.0f)-1;
     wet=std::lerp(wet,blocked+white*hiss,analog);
    }
    audio[ch][i]=std::lerp(dry,wet*volume,enabled);
    auto& meter=ch==0?m.left:m.right;meter=std::max(meter,std::abs(audio[ch][i]));
   }
  }
  if(channels==1)m.right=m.left;
  return m;
 }
private:
 std::array<std::array<Filter,6>,2> filters{};
 std::array<float,parameters.size()> smoothed{};
 std::array<Coeff,6> coefficients{};
 std::array<std::array<Filter,4>,2> tone{};
 std::array<Coeff,4> tint{};
 std::array<std::array<float,2>,2> dc{};
 float analog=1;
 unsigned noiseSeed=22222u;
 float rate=48000,enabled=1;
 unsigned counter=0;
 bool primed=false;
};
}
