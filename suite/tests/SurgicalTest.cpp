#include "../plugins/surgical/SurgicalDSP.h"
#include <cmath>
#include <cstdio>
#include <vector>
using namespace rl::sx;
static int fails=0; static void ok(bool c,const char*m){std::printf("%s %s\n",c?"OK  ":"FAIL",m); if(!c)++fails;}
static void run(Engine& e,std::vector<float>& L,std::vector<float>& R,int bs){ for(size_t o=0;o<L.size();o+=bs){ int n=(int)std::min<size_t>(bs,L.size()-o); float* io[2]={L.data()+o,R.data()+o}; e.process(io,2,n);} }
int main(int argc,char**argv){
  const double sr=48000; const int N=48000*6, lat=Engine::latency();
  auto sig=[&](std::vector<float>& L,std::vector<float>& R,float a){ L.resize(N); R.resize(N); for(int i=0;i<N;++i){ L[i]=a*(float)(std::sin(i*0.031)+0.5*std::sin(i*0.0071)); R[i]=a*(float)std::sin(i*0.023);} };
  { Engine e; e.prepare(sr,1024); Params p; p.on={false,false,false,false}; e.setParams(p); e.reset(); std::vector<float> L,R,L0; sig(L,R,.3f); L0=L; run(e,L,R,512);
    double d=0; for(int i=lat+10;i<N;++i) d=std::max(d,(double)std::fabs(L[i]-L0[i-lat])); std::printf("   latence %d échantillons (%.1f ms)\n",lat,lat*1000.0/sr); ok(d<1e-4,"blocs coupés = signal intact, latence fixe"); }
  { bool fin=true; float pk=0; for(int o=0;o<24;o+=5){ Engine e; e.prepare(sr,1024); Params p; p.order=o; p.on={true,true,true,true}; p.lowDb=12; p.highDb=12; p.hpHz=200; p.dnAmount=24; p.hum=1; e.setParams(p); e.reset();
      std::vector<float> L,R; sig(L,R,.9f); for(int i=0;i<N;i+=4000) L[i]=1; p.order=(o+7)%24; run(e,L,R,333); e.setParams(p); run(e,L,R,333);
      for(int i=lat;i<N;++i){ if(!std::isfinite(L[i])) fin=false; pk=std::max(pk,std::fabs(L[i])); } }
    ok(fin,"permutations + réglages extrêmes : sortie finie"); std::printf("   crête %.3f\n",pk); ok(pk<=std::pow(10.f,-1.f/20.f)+1e-4f,"plafond -1 dB respecté (Loudness actif)"); }
  { Engine e; e.prepare(sr,1024); Params p; p.on={false,false,false,true}; p.targetLufs=-14; e.setParams(p); e.reset(); std::vector<float> L,R; sig(L,R,.03f); run(e,L,R,512);
    std::printf("   LUFS mesuré %.1f, gain %.1f dB\n",e.meter.lufs.load(),e.meter.loudGainDb.load()); ok(e.meter.loudGainDb.load()>6,"Loudness remonte un signal faible"); }
  { Engine e; e.prepare(sr,1024); Params p; p.on={false,false,false,false}; e.setParams(p); e.reset(); std::vector<float> L,R; sig(L,R,.3f);
    for(int i=0;i<N/2;i+=480){ float* io[2]={L.data()+i,R.data()+i}; e.process(io,2,480);} p.order=13; e.setParams(p); for(int i=N/2;i<N;i+=480){ float* io[2]={L.data()+i,R.data()+i}; e.process(io,2,480);}
    double mx=0; int at=0; for(int i=N/2;i<N-1;++i){ double v=std::fabs(L[i+1]-L[i]); if(v>mx){mx=v;at=i;} } std::printf("   at %d (N/2=%d) %f %f\n",at,N/2,L[at],L[at+1]); std::printf("   saut max %.4f\n",mx); ok(mx<0.05,"permutation sans clic"); }
  for (const int rate : {44100, 48000, 96000}) {
    Engine e; e.prepare(rate, 512); Params p; p.on={false,false,false,false}; p.invert=true; p.balance=.5f;
    e.setParams(p); e.reset();
    std::vector<float> l(rate/2,.27f),r(rate/2,.27f);
    l[64]=1.f;l[65]=1.f;l[180]=1.f;
    run(e,l,r,127);
    ok(std::abs(l.back()+.135f)<.004f && std::abs(r.back()+.27f)<.004f,"polarité et balance L/R");
    ok(e.clipRuns.load()==2 && e.inputPeak.load()>.98f,"deux plateaux d’entrée mesurés");
    ok(std::isfinite(e.integrated.load())&&e.outputPeak.load()>0.f,"LUFS et true peak mesurés");
  }
  if(argc>1){ if(FILE*f=std::fopen(argv[1],"a")){ std::fprintf(f,"\n## 7th Surgical Labs\n%s\n",fails?"ÉCHEC":"Tous les tests passent"); std::fclose(f);} }
  return fails?1:0; }
