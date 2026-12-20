#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

namespace sunset {
constexpr float pi=3.14159265358979f;
struct Sample {
 std::vector<float> l,r;float rate=44100;int root=60;
 std::array<float,17> cuts=[] {std::array<float,17> grid{};for(size_t i=0;i<grid.size();++i)grid[i]=i/16.f;return grid;}();
};
inline void findTransients(Sample& sample){
 if(sample.l.size()<1024)return;
 const size_t hop=std::max<size_t>(16,static_cast<size_t>(sample.rate*.004f));
 std::vector<float> flux(sample.l.size()/hop);
 float previous=0;
 for(size_t i=0;i<flux.size();++i){
  float energy=0;
  for(size_t j=i*hop;j<(i+1)*hop;++j)energy+=sample.l[j]*sample.l[j]+sample.r[j]*sample.r[j];
  const float rms=std::sqrt(energy/(2*hop));flux[i]=std::max(0.f,rms-previous);previous=rms;
 }
 for(size_t i=1;i<16;++i){
  const auto nominal=sample.l.size()*i/16/hop;
  const auto reach=sample.l.size()/64/hop;
  if(reach==0||nominal<=reach||nominal+reach>=flux.size())continue;
  auto best=std::max_element(flux.begin()+nominal-reach,flux.begin()+nominal+reach+1);
  if(*best>.006f)sample.cuts[i]=static_cast<float>((best-flux.begin())*hop)/sample.l.size();
 }
}
inline Sample generate(int preset) {
 Sample sample;sample.l.resize(88200);sample.r.resize(sample.l.size());
 unsigned rng=71321+static_cast<unsigned>(preset)*7231;
 for(size_t i=0;i<sample.l.size();++i){
  const float t=static_cast<float>(i)/sample.rate,w=2*pi*261.6256f*t;
  const float white=(static_cast<float>((rng=1664525u*rng+1013904223u)>>8)/8388608.0f)-1;
  const float decay=std::exp(-t*(preset==2?4.7f:(preset==3?.54f:1.55f)));
  const float rise=std::min(1.0f,t*(preset==3?5.0f:140.0f));
  float a=std::sin(w);
  if(preset==0)a=.65f*a+.25f*std::sin(2*w+.8f*std::exp(-3*t))+.1f*std::sin(3*w);
  if(preset==1)a=.60f*a+.24f*std::sin(2.003f*w)+.10f*std::sin(3.008f*w)+.06f*white*std::exp(-40*t);
  if(preset==2)a=.66f*a+.22f*std::sin(3*w)+.12f*std::sin(7*w)*std::exp(-3*t);
  if(preset==3)a=.59f*a+.22f*std::sin(w*1.003f)+.19f*std::sin(w*.997f);
  if(preset==4)a=.72f*std::sin(w+std::sin(2*pi*t*2.7f)*.24f)+.24f*std::sin(2*w)+.04f*white;
  const float edge=std::min(1.0f,static_cast<float>(sample.l.size()-i)/280.0f);
  sample.l[i]=.63f*a*rise*decay*edge;
  sample.r[i]=.63f*(a*.94f+std::sin(w*1.002f)*.06f)*rise*decay*edge;
 }
 return sample;
}
struct Controls {float start=0,end=1,pitch=0,attack=.008f,release=.14f,filter=1,level=.75f;bool loop=false;};
class Engine {
 struct Voice { const Sample* sample=nullptr;double pos=0,inc=1,end=0,begin=0;float level=0,env=0,left=0,right=0;int key=-1,channel=0;bool held=false,loop=false,reverse=false,stamp=false; };
public:
 void prepare(double sr){rate=std::max(sr,1.0);voices={};}
 void start(const Sample& sample,int key,int channel,float velocity,const Controls& p,int slice=-1,bool reverse=false,bool stamp=false) {
  if(sample.l.size()<8)return;
  auto* voice=&voices[0];
  for(auto& item:voices){
   if(!item.sample||(item.key==key&&item.channel==channel)){voice=&item;break;}
   if(item.env<voice->env)voice=&item;
  }
  const auto left=std::min(p.start,p.end-.001f),right=std::max(p.start+.001f,p.end);
  const double size=sample.l.size()-2;
  const double first=slice<0?left:std::lerp(left,right,sample.cuts[slice]);
  const double last=slice<0?right:std::lerp(left,right,sample.cuts[slice+1]);
  const float pitch=(slice<0?key-sample.root:0)+p.pitch;
  *voice={};
  voice->sample=&sample;voice->begin=voice->pos=std::clamp(first*size,0.0,size-2);
  voice->end=std::clamp(last*size,voice->begin+2,size);voice->inc=std::exp2(pitch/12.0f)*sample.rate/rate;
  voice->key=key;voice->channel=channel;voice->level=velocity;voice->held=true;voice->loop=p.loop&&slice<0;
  voice->reverse=reverse;voice->stamp=stamp;
  if(reverse){voice->pos=voice->end-1;voice->inc=-voice->inc;}
 }
 void stop(int key,int channel){for(auto& it:voices)if(it.key==key&&it.channel==channel)it.held=false;}
 void stopAll(bool force){for(auto& it:voices){it.held=false;if(force)it.sample=nullptr;}}
 std::array<float,2> tick(const Controls& p){
  std::array<float,2> mixed{};
  const float lp=-std::expm1(-2*pi*(350+17500*p.filter)/static_cast<float>(rate));
  for(auto& v:voices){
   if(!v.sample)continue;
   if(v.held)v.env=std::min(1.0f,v.env+1/(static_cast<float>(rate)*p.attack));
   else v.env*=std::exp(-6.0f/(static_cast<float>(rate)*p.release));
   if(!v.held&&v.env<.0004f){v.sample=nullptr;continue;}
   if(v.reverse?v.pos<v.begin:v.pos>=v.end){
    if(v.loop&&v.held)v.pos=v.begin+std::fmod(v.pos-v.begin,v.end-v.begin);
    else {v.sample=nullptr;continue;}
   }
   const auto at=[&](const std::vector<float>& data,double pos){
    const auto i=static_cast<size_t>(pos);return std::lerp(data[i],data[i+1],static_cast<float>(pos-i));
   };
   const float edge=static_cast<float>(std::min(1.0,(v.reverse?v.pos-v.begin:v.end-v.pos)/(v.sample->rate*.006)));
   const double fade=std::min<double>((v.end-v.begin)*.22,v.sample->rate*.007);
   const float cross=v.loop&&v.held?static_cast<float>(std::clamp(1.0-(v.end-v.pos)/fade,0.0,1.0)):0;
   const double wrapped=v.begin+std::max(0.0,fade-(v.end-v.pos));
   const float left=std::lerp(at(v.sample->l,v.pos),at(v.sample->l,wrapped),cross);
   const float right=std::lerp(at(v.sample->r,v.pos),at(v.sample->r,wrapped),cross);
   v.left+=lp*(left-v.left);v.right+=lp*(right-v.right);
   const float amount=v.level*v.env*(v.loop?1.0f:edge);
   mixed[0]+=(v.stamp?std::tanh(v.left*3.f)*.78f:v.left)*amount;
   mixed[1]+=(v.stamp?std::tanh(v.right*3.f)*.78f:v.right)*amount;
   v.pos+=v.inc;
  }
  for(auto& s:mixed)s=.85f*std::tanh(s*p.level*.72f);
  return mixed;
 }
 float playhead()const noexcept{
  const Voice* active=nullptr;
  for(const auto& v:voices){
   if(!v.sample)continue;
   if(!active||(v.held&&!active->held)||v.env>active->env)active=&v;
  }
  if(!active||active->sample->l.size()<4)return -1.f;
  const double span=static_cast<double>(active->sample->l.size()-2);
  return static_cast<float>(std::clamp(active->pos/span,0.0,1.0));
 }
private:
 double rate=48000;
 std::array<Voice,16> voices{};
};
}
