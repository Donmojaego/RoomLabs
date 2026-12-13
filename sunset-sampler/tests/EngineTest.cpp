#include "Sampler.h"
#include <fstream>
int main(int argc,char** argv){
 std::ofstream out(argc>1?argv[1]:"RAPPORT-TESTS.md");
 for(double rate:{44100.,48000.,96000.,192000.}){
  for(int preset=0;preset<5;++preset){
   auto sample=sunset::generate(preset);sunset::Engine e;e.prepare(rate);
   sunset::Controls p;p.start=.09f;p.end=.84f;p.loop=true;
   for(int key:{48,55,60,67})e.start(sample,key,1,.85f,p);
   float peak=0;
   for(int i=0;i<12000;++i)for(float x:e.tick(p)){
    if(!std::isfinite(x)||std::abs(x)>.89f)return 1;
    peak=std::max(peak,std::abs(x));
   }
   if(peak<.01f)return 2;
   e.stopAll(true);if(e.tick(p)!=std::array<float,2>{})return 3;
   e.start(sample,60,1,.9f,p,15);
   for(int i=0;i<18000;++i)for(float x:e.tick(p))if(!std::isfinite(x))return 4;
  }
  out<<"- [OK] "<<rate<<" Hz : cinq banques jouables, accord MIDI, boucle, tranche et arret.\n";
 }
}
