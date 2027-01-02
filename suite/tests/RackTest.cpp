#include "../plugins/rack/RackDSP.h"
#include <cmath>
#include <cstdio>
#include <vector>
using namespace rl::rack;
static int fails=0; static void ok(bool c,const char*m){std::printf("%s %s\n",c?"OK  ":"FAIL",m); if(!c)++fails;}
static void run(Engine& e,std::vector<float>& L,std::vector<float>& R,int bs){ double q=0; for(size_t o=0;o<L.size();o+=bs){ int n=(int)std::min<size_t>(bs,L.size()-o); float* io[2]={L.data()+o,R.data()+o}; e.setTransport(120,q,true); e.process(io,2,n); q+=n*2.0/48000; } }
int main(int argc,char**argv){
  const int N=96000; auto sig=[&](std::vector<float>& L,std::vector<float>& R){ L.resize(N); R.resize(N); for(int i=0;i<N;++i) L[i]=R[i]=0.5f*(float)std::sin(i*0.02); };
  { Engine e; e.prepare(48000,1024); Params p; e.setParams(p); e.reset(); std::vector<float> L,R,L0; sig(L,R); L0=L; run(e,L,R,512); double d=0; for(int i=0;i<N;++i) d=std::max(d,(double)std::fabs(L[i]-L0[i])); ok(d<1e-6,"rack vide = signal intact (0 dB)"); }
  { Engine e; e.prepare(48000,1024); Params p; p.slot[0].module=Reverb; p.slot[1].module=Comp; p.slot[1].b=.7f; p.slot[2].module=Noise; p.slot[2].a=.3f; e.setParams(p); e.reset();
    std::vector<float> L,R; sig(L,R); bool fin=true; float pk=0;
    for(int pass=0;pass<6;++pass){ p.slot[pass%3].module=(pass*7)%NumModules; p.slot[(pass+1)%3].on=pass%2; e.setParams(p); std::vector<float> a=L,b=R; run(e,a,b,333); for(float v:a){ if(!std::isfinite(v)) fin=false; pk=std::max(pk,std::fabs(v)); } }
    ok(fin,"changements de modules : sortie finie"); ok(pk<=2.f,"crête bornée"); }
  { Engine e; e.prepare(48000,1024); Params p; p.slot[0].module=Reverb; p.slot[0].b=.6f; e.setParams(p); e.reset(); std::vector<float> L(48000,0.f),R(48000,0.f); L[10]=R[10]=1; run(e,L,R,256);
    p.slot[0].on=false; e.setParams(p); std::vector<float> a(24000,0.f),b(24000,0.f); run(e,a,b,256); double t=0; for(float v:a) t+=std::fabs(v); std::printf("     queue OFF : %g\n",t); ok(t>1e-3,"Reverb en OFF : la queue continue"); }
  // chaque module seul : sortie finie, crête ≤ −1 dBFS avec un signal à −6 dBFS, tailles de bloc 1 / 61 / 512 identiques
  { const char* nm[NumModules]={"Vide","Noise","Reverb","Compresseur","De-esser","Delay","Chorus","Flanger","Phaser","Distorsion","Autotune","Expander","Gate"};
    for(int m=3;m<NumModules;++m){ float pk=0; bool fin=true; std::vector<float> ref;
      for(int bs: {1,61,512}){ Engine e; e.prepare(48000,1024); Params p; p.slot[0].module=m; p.slot[0].a=p.slot[0].b=p.slot[0].c=.5f; e.setParams(p); e.reset();
        std::vector<float> L(48000),R(48000); for(int i=0;i<48000;++i){ L[i]=.5f*(float)std::sin(i*0.0575)+.05f*(float)std::sin(i*1.3); R[i]=L[i]; }
        run(e,L,R,bs); for(float v:L){ if(!std::isfinite(v)) fin=false; pk=std::max(pk,std::fabs(v)); }
        if(ref.empty()) ref=L; else { double d=0; for(size_t i=0;i<L.size();++i) d=std::max(d,(double)std::fabs(L[i]-ref[i])); if(d>1e-4){ std::printf("     %s bloc %d : écart %g\n",nm[m],bs,d); fin=false; } } }
      char msg[96]; std::snprintf(msg,96,"%s : sortie finie, indépendante du bloc, crête %.2f dBFS",nm[m],20*std::log10(std::max(pk,1e-9f))); ok(fin && pk<=0.891f,msg); } }
  { Engine e; e.prepare(48000,1024); Params p; p.slot[1].module=Tune; e.setParams(p); ok(e.latency()>0,"Autotune : latence annoncée"); p.slot[1].module=Empty; e.setParams(p); ok(e.latency()==0,"sans Autotune : latence nulle"); }
  if(argc>1){ if(FILE*f=std::fopen(argv[1],"a")){ std::fprintf(f,"\n## 7 Room Rack\n%s\n",fails?"ÉCHEC":"Tous les tests passent"); std::fclose(f);} }
  return fails?1:0; }
