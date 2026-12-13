#pragma once
#include "Controls.h"
#include <complex>

namespace device {
using namespace rlpanel;
constexpr double tail=0;
constexpr std::array models{"4000","9000","1073","1081","550","A-Range","32C","69","ISA"};
constexpr std::array parameters{
 Parameter{"model","Console",0,8,1,0,"",models.data()},
 Parameter{"hpf","Passe-haut",0,400,1,0,"Hz"}, Parameter{"lpf","Passe-bas",2500,22000,1,22000,"Hz"},
 Parameter{"lfGain","Grave",-15,15,.1f,0,"dB"},Parameter{"lfFreq","Freq. grave",25,450,1,90,"Hz"},Parameter{"lfQ","Q grave",.25f,4,.01f,.70f,""},
 Parameter{"lmGain","Bas médium",-15,15,.1f,0,"dB"},Parameter{"lmFreq","Freq. bas médium",100,2400,1,420,"Hz"},Parameter{"lmQ","Q bas médium",.25f,4,.01f,1,""},
 Parameter{"hmGain","Haut médium",-15,15,.1f,0,"dB"},Parameter{"hmFreq","Freq. haut médium",450,8500,1,2500,"Hz"},Parameter{"hmQ","Q haut médium",.25f,4,.01f,1,""},
 Parameter{"hfGain","Aigu",-15,15,.1f,0,"dB"},Parameter{"hfFreq","Freq. aigu",1500,18000,1,9500,"Hz"},Parameter{"hfQ","Q aigu",.25f,4,.01f,.70f,""},
 Parameter{"output","Sortie",-24,12,.1f,0,"dB"},Parameter{"bell","Grave/aigu cloche",0,1,1,0,""},
 Parameter{"enabled","Bandes actives",0,15,1,15,"",nullptr,false}
};
constexpr std::array presets{
 Preset<18>{"Vocal Presence",{1,85,22000,-2,110,.7f,-3,360,.85f,3,3000,1.05f,2,10000,.7f,-2,0,15}},
 Preset<18>{"Drum Bus",{4,31,19000,2.4f,72,.72f,-2.5f,410,1.1f,2,2400,1.1f,1,9300,.7f,-4,0,15}},
 Preset<18>{"Warm Bass",{2,27,10500,3,105,.7f,-2,450,1,1,1150,.8f,-2,9000,.7f,-4,0,15}},
 Preset<18>{"Console Punch",{0,38,19000,2,125,.8f,-2,570,1.1f,3,2400,1.2f,1.2f,10300,.7f,-4,0,15}},
 Preset<18>{"Airy Mix",{8,25,22000,-1.2f,65,.7f,-1,290,.8f,.3f,2900,1,2.7f,13800,.7f,-3,0,15}},
 Preset<18>{"Cut Mud",{6,73,17000,-1.7f,120,.7f,-5,290,1.5f,-1.6f,720,1.25f,.2f,10000,.7f,-1,0,15}}
};
constexpr std::array skinNames{"British 4000","Bleu 1073","Console Library"};
constexpr std::array skinRatio{1.309f,.793f,1.414f};
constexpr std::array<unsigned,3> accent{0xffffb347,0xffffc96b,0xffffb347};
// Positions d'après la maquette « EQ VINTAGE LABS » (A British 4000, B 1073, C Console Library).
constexpr std::array<std::array<Slot,15>,3> slots{{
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
   {15,.909f,.900f,.030f}}}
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
 constexpr std::array widths{1.05f,1.45f,.68f,.84f,1.21f,.54f,.95f,.61f,1.18f};
 constexpr std::array scales{1.0f,.95f,1.05f,1.09f,1.13f,1.03f,1.075f,1.16f,.98f};
 const auto model=static_cast<int>(p[0]);
 for(int b=0;b<4;++b) if(static_cast<int>(p[17])&(1<<b)){
  const int i=3+3*b;
  const float boost=p[i]*scales[model], variable=(model==4?1+std::abs(boost)*.038f:1.0f);
  result[b+2]=make(p[i+1],rate,p[i+2]*widths[model]*variable,boost,
                   (b==0||b==3)&&p[16]<.5f?(b==0?3:4):2);
 }
 return result;
}
class Engine {
 struct Filter {float d1=0,d2=0;float tick(float in,const Coeff& c){
  const float out=in*c.b0+d1;
  d1=in*c.b1-out*c.a1+d2;d2=in*c.b2-out*c.a2;
  return out;
 }};
public:
 void prepare(double sr){rate=static_cast<float>(std::max(sr,1.0));filters={};primed=false;counter=0;}
 template<class P> Meter process(float* const* audio,int channels,int samples,const P& p,const Transport&,bool bypass) {
  Meter m;
  if(channels<1)return m;
  if(!primed){
   for(size_t j=0;j<p.size();++j)smoothed[j]=p[j];
   coefficients=curve(smoothed,rate);enabled=bypass?0:1;primed=true;
  }
  const float speed=-std::expm1(-1/(.017f*rate));
  for(int i=0;i<samples;++i){
   enabled+=speed*((bypass?0.0f:1.0f)-enabled);
   for(size_t j=0;j<p.size();++j)
    if(j==0||j>=16)smoothed[j]=p[j];else smoothed[j]+=speed*(p[j]-smoothed[j]);
   if(counter++%16==0)coefficients=curve(smoothed,rate);
   const float volume=gain(smoothed[15]);
   for(int ch=0;ch<channels;++ch){
    const float dry=audio[ch][i];float wet=dry;
    for(size_t j=0;j<coefficients.size();++j)wet=filters[ch][j].tick(wet,coefficients[j]);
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
 float rate=48000,enabled=1;
 unsigned counter=0;
 bool primed=false;
};
}
