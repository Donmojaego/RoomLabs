#pragma once

// Habillage d'après la maquette « EQ VINTAGE LABS » : A British 4000, B 1073, C Console Library.
namespace visuals {
Rectangle<float> area(Rectangle<float> r,Area b){
 return {r.getX()+r.getWidth()*b.x,r.getY()+r.getHeight()*b.y,r.getWidth()*b.w,r.getHeight()*b.h};
}
bool inside(juce::Point<float> p,Area a){return p.x>=a.x&&p.x<a.x+a.w&&p.y>=a.y&&p.y<a.y+a.h;}
constexpr Area charts[9]{{.541f,.181f,.431f,.452f},{0,0,0,0},{.189f,.303f,.509f,.302f}};
constexpr Area meters[3]{{.539f,.832f,.309f,.101f},{.749f,.144f,.164f,.329f},{.358f,.872f,.382f,.090f}};
// Vumètres verticaux (L, R) des façades 8078, Abbey Roots et 732C.
constexpr Area barsL[9]{{},{},{},{},{.854f,.515f,.027f,.384f},{},{.802f,.414f,.029f,.435f},{},{.754f,.635f,.040f,.271f}};
constexpr Area barsR[9]{{},{},{},{},{.919f,.515f,.027f,.384f},{},{.901f,.414f,.029f,.435f},{},{.879f,.635f,.040f,.271f}};
// VU à aiguille : pivot (x,y), longueur (fraction de largeur), cadran à découper.
struct Vu{float px,py,len,a0,a1;Area face;};
constexpr Vu vuTG[2]{{.308f,.486f,.134f,-42,45.8f,{.187f,.204f,.251f,.198f}},{.622f,.486f,.134f,-42,45.8f,{.501f,.204f,.249f,.198f}}};
constexpr Vu vuAPI{.788f,.327f,.150f,-49.8f,45.9f,{.636f,.136f,.291f,.148f}};
constexpr Area eqIn[9]{{.554f,.706f,.083f,.053f},{.757f,.518f,.150f,.058f},{.056f,.882f,.083f,.056f},
 {.063f,.226f,.060f,.102f},{},{.854f,.639f,.083f,.132f},{},{.715f,.687f,.136f,.093f},{.854f,.518f,.085f,.079f}};
// Boutons de bande de la 8078 (LF, LMF, HMF, HF) et autres touches.
constexpr Area band8078[4]{{.269f,.820f,.052f,.090f},{.421f,.820f,.052f,.090f},{.573f,.820f,.052f,.090f},{.723f,.820f,.052f,.090f}};
constexpr Area hpf8078{.097f,.828f,.052f,.090f}, hpfA{.854f,.212f,.083f,.130f}, lpfA{.854f,.406f,.083f,.127f}, filter732{.729f,.518f,.086f,.079f};
// Inverseurs plateau / cloche (grave et aigu).
constexpr Area shapes[9][2]{{},{},{},{},{},{},{{.625f,.22f,.06f,.09f},{.625f,.78f,.06f,.09f}},{{.75f,.40f,.07f,.075f},{.75f,.555f,.07f,.075f}},{{.155f,.24f,.05f,.07f},{.155f,.82f,.05f,.07f}}};
// Texte du menu MODEL à réécrire avec la console active.
constexpr Area modelText[9]{{},{},{},{.845f,.040f,.105f,.048f},{.845f,.040f,.098f,.050f},{.845f,.029f,.103f,.045f},{.828f,.029f,.104f,.042f},{.868f,.026f,.078f,.028f},{.858f,.026f,.084f,.028f}};
// Faders : A Range (gains HF, HMF, LMF, LF) et sortie TG 12345.
constexpr float rowsA[4]{.252f,.442f,.631f,.823f};
constexpr int rowParamA[4]{12,9,6,3};
constexpr float fadeA0=.332f,fadeA1=.765f;
// Bascule des bandes : libellés LF/LMF/HMF/HF de la façade A et bandeaux colorés de la façade C.
constexpr Area bandA[4]{{.09f,.31f,.07f,.06f},{.09f,.40f,.07f,.06f},{.09f,.54f,.07f,.06f},{.09f,.67f,.07f,.06f}};
constexpr Area bandC[4]{{.056f,.632f,.196f,.040f},{.287f,.632f,.196f,.040f},{.518f,.632f,.196f,.040f},{.749f,.632f,.196f,.040f}};
// Plaques de modèle de la façade C : 4000, 1073, 550, 32C.
constexpr Area plates[4]{{.100f,.148f,.185f,.099f},{.308f,.148f,.185f,.099f},{.519f,.148f,.185f,.099f},{.731f,.148f,.185f,.099f}};
constexpr int plateModel[4]{0,2,4,6};
constexpr Area modelA{.820f,.054f,.122f,.048f},modelC{.049f,.374f,.108f,.049f};
// Fader de sortie courbe de la TG 12345 : graduations de la maquette (dB → hauteur).
constexpr float tgDb[8]{12,8,4,0,-4,-8,-18,-24}, tgY[8]{.285f,.362f,.433f,.509f,.588f,.672f,.756f,.835f};
inline juce::Point<float> tgFader(float db){
 db=std::clamp(db,-24.0f,12.0f);float y=tgY[7];
 for(int i=0;i<7;++i)if(db<=tgDb[i]&&db>=tgDb[i+1]){y=tgY[i]+(tgY[i+1]-tgY[i])*(tgDb[i]-db)/(tgDb[i]-tgDb[i+1]);break;}
 const float u=(y-.285f)/.55f;return {.914f-.10f*u*(1-u),y};
}
inline float tgFaderDb(float y){
 y=std::clamp(y,tgY[0],tgY[7]);
 for(int i=0;i<7;++i)if(y>=tgY[i]&&y<=tgY[i+1])return tgDb[i]+(tgDb[i+1]-tgDb[i])*(y-tgY[i])/(tgY[i+1]-tgY[i]);
 return -24;
}

inline Rectangle<float> chartPlot(Rectangle<float> r){
 return r.reduced(r.getWidth()*.02f,r.getHeight()*.05f).withTrimmedLeft(r.getWidth()*.07f).withTrimmedBottom(r.getHeight()*.09f);
}
inline Rectangle<float> plot(Rectangle<float> art,int skin) {
 return chartPlot(area(art,charts[skin]));
}
inline juce::Point<float> bandPoint(Rectangle<float> display,float hz,float db) {
 return {display.getX()+display.getWidth()*std::log(hz/20)/std::log(1000.f),
         display.getCentreY()-db*display.getHeight()/36};
}
template<class P> int hitBand(Rectangle<float> art,juce::Point<float> pt,const P& p) {
 const auto display=plot(art,0);
 int selected=-1;
 float distance=13.f;
 for(int b=0;b<4;++b){
  const int i=3+3*b;
  const float d=pt.getDistanceFrom(bandPoint(display,p[i+1],p[i]));
  if(d<distance){selected=b;distance=d;}
 }
 return selected;
}
inline juce::Point<float> bandValue(Rectangle<float> art,juce::Point<float> pt,int band) {
 const auto display=plot(art,0);
 const auto& gainParam=device::parameters[3+3*band];
 const auto& hzParam=device::parameters[4+3*band];
 const float x=std::clamp((pt.x-display.getX())/display.getWidth(),0.f,1.f);
 return {std::clamp(20*std::pow(1000.f,x),hzParam.low,hzParam.high),
         std::clamp((display.getCentreY()-pt.y)*36/display.getHeight(),gainParam.low,gainParam.high)};
}
template<class P> void curvePaint(Graphics& g,Rectangle<float> rect,const P& p,Colour ink){
 g.setColour(Colour(0xff0c1013));g.fillRoundedRectangle(rect,4);
 const auto display=chartPlot(rect);
 const auto map=[&](float f){return display.getX()+display.getWidth()*std::log(f/20)/std::log(1000.0f);};
 g.setColour(Colour(0xff263236));
 for(float f:{20,50,100,200,500,1000,2000,5000,10000,20000})
  g.drawVerticalLine(static_cast<int>(map(f)),display.getY(),display.getBottom());
 for(int i=0;i<7;++i)g.drawHorizontalLine(static_cast<int>(display.getY()+i*display.getHeight()/6),display.getX(),display.getRight());
 const float fs=std::max(12.0f,rect.getHeight()*.055f);
 for(int db:{-15,-10,-5,0,5,10,15}){
  const float y=display.getCentreY()-db*display.getHeight()/36;
  text(g,(db>0?"+":"")+juce::String(db),Rectangle<float>(rect.getX()+2,y-fs*.6f,display.getX()-rect.getX()-6,fs*1.2f),fs,Colour(0xffd8dee2));
 }
 for(float hz:{20,50,100,200,500,1000,2000,5000,10000,20000}){
  const auto label=hz<1000?juce::String(int(hz)):juce::String(int(hz/1000))+"k";
  text(g,label,Rectangle<float>(map(hz)-fs*1.3f,display.getBottom()+2,fs*2.6f,fs*1.2f),fs,Colour(0xffd8dee2));
 }
 const auto bank=device::curve(p,48000);
 const auto dbAt=[&](float frequency){
  const auto z=std::polar(1.0f,-2*pi*frequency/48000);float db=0;
  for(const auto& c:bank)db+=20*std::log10(std::max(.000001f,std::abs((c.b0+c.b1*z+c.b2*z*z)/(1.0f+c.a1*z+c.a2*z*z))));
  return std::clamp(db,-18.0f,18.0f);
 };
 juce::Path graph,fill;
 for(int j=0;j<=190;++j){
  const float x=j/190.0f,y=display.getCentreY()-dbAt(20*std::pow(1000.0f,x))*display.getHeight()/36;
  const float px=display.getX()+x*display.getWidth();
  if(j==0){graph.startNewSubPath(px,y);fill.startNewSubPath(px,display.getCentreY());}
  graph.lineTo(px,y);fill.lineTo(px,y);
 }
 fill.lineTo(display.getRight(),display.getCentreY());fill.closeSubPath();
 g.setColour(ink.withAlpha(.16f));g.fillPath(fill);
 g.setColour(Colour(0xfff3efc8));g.strokePath(graph,juce::PathStrokeType(2.2f));
 // Points des quatre bandes, aux couleurs de la maquette.
 const std::array<Colour,4> dots{Colour(0xff3b8fe0),Colour(0xff43b54a),Colour(0xffe0393b),Colour(0xffe8c43a)};
 for(int b=0;b<4;++b){
  const bool active=static_cast<int>(p[17])&(1<<b);
  const float f=std::clamp(p[4+3*b],20.0f,20000.0f);
  const auto c=bandPoint(display,f,p[3+3*b]);
  const float r=std::max(4.0f,rect.getHeight()*.022f);
  g.setColour(dots[b].withAlpha(active?1.f:.45f));g.fillEllipse(c.x-r,c.y-r,2*r,2*r);g.setColour(Colour(0xffffffff).withAlpha(.8f));g.drawEllipse(c.x-r,c.y-r,2*r,2*r,1.2f);
 }
}

template<class P> void paint(Graphics& g,Rectangle<float> art,int skin,const P& p,const std::array<float,3>& levels,int,Colour ink) {
 if(skin==0||skin==2)curvePaint(g,area(art,charts[skin]),p,ink);
 if(skin<3){
 // Vumètres : vert → jaune → orange, comme la maquette.
 const auto meter=area(art,meters[skin]);
 const auto shade=[](float t){return t<.6f?Colour(0xff5bd55a):t<.8f?Colour(0xffe8d84a):Colour(0xffffa23a);};
 if(skin==1){
  // Barre verticale : on éteint seulement les segments au-dessus du niveau.
  const auto inner=meter.reduced(meter.getWidth()*.20f,meter.getHeight()*.12f).withTrimmedLeft(meter.getWidth()*.42f);
  const float peak=std::max(levels[0],levels[1]);
  for(int i=0;i<13;++i){
   const auto y=inner.getBottom()-(i+1)*inner.getHeight()/13;
   if(i>=13*peak){g.setColour(Colour(0xcc120d08));g.fillRect(inner.getX(),y,inner.getWidth(),inner.getHeight()/13);}
  }
 }else{
  const auto inner=meter.reduced(meter.getWidth()*.05f,meter.getHeight()*.16f).withTrimmedLeft(meter.getWidth()*.08f);
  g.setColour(Colour(0xff0d0f10));g.fillRect(inner);
  for(int ch=0;ch<2;++ch)for(int bar=0;bar<26;++bar){
   const float w=inner.getWidth()/26,t=bar/26.0f;
   g.setColour(bar<26*levels[ch]?shade(t):shade(t).withAlpha(.13f));
   g.fillRect(inner.getX()+w*bar,inner.getY()+ch*inner.getHeight()*.52f,w-2,inner.getHeight()*.40f);
  }
 }
 }
 // EQ IN : éteint quand le plugin est contourné.
 if(skin<3&&g_rlBypassed){const auto r=area(art,eqIn[skin]);g.setColour(Colour(0xc8141210));g.fillRoundedRectangle(r,5);
  text(g,"EQ IN",r,std::max(12.0f,r.getHeight()*.42f),Colour(0xff8a8172));}
 // Bandes coupées : voile sur les libellés.
 for(int b=0;b<4;++b){
  if(static_cast<int>(p[17])&(1<<b))continue;
  if(skin==0){g.setColour(Colour(0xb0141414));g.fillRect(area(art,bandA[b]));}
  if(skin==2){g.setColour(Colour(0xa0302c28));g.fillRoundedRectangle(area(art,bandC[b]),4);}
 }
 // Modèle choisi.
 const int model=static_cast<int>(p[0]);
 if(skin==0){const auto r=area(art,modelA);g.setColour(Colour(0xff17130f));g.fillRoundedRectangle(r.reduced(4),5);
  text(g,juce::String(device::models[static_cast<size_t>(model)])+juce::String::fromUTF8(" ▾"),r,std::max(12.0f,r.getHeight()*.42f),ink);}
 if(skin==2){
  const auto r=area(art,modelC);g.setColour(Colour(0xff15120f));g.fillRoundedRectangle(r.reduced(3),5);
  text(g,juce::String(device::models[static_cast<size_t>(model)])+juce::String::fromUTF8(" ▾"),r,std::max(12.0f,r.getHeight()*.42f),ink);
  for(int i=0;i<4;++i)if(plateModel[i]!=model){g.setColour(Colour(0x7a000000));g.fillRoundedRectangle(area(art,plates[i]).reduced(6),5);}
  const auto out=area(art,{.769f,.888f,.081f,.045f});g.setColour(Colour(0xff0d1512));g.fillRoundedRectangle(out,4);
  text(g,(p[15]>0?"+":"")+juce::String(p[15],1)+" dB",out,std::max(12.0f,out.getHeight()*.5f),Colour(0xffd6f2e6));
 }

 // ---- façades 4 à 9 ----
 const auto rect=[&](Area b){return area(art,b);};
 const auto dbOf=[](float l){return 20*std::log10(std::max(l,.00001f));};
 const auto needle=[&](const Vu& v,float level){
  const float vu=std::clamp(dbOf(level)+18,-20.0f,3.0f),lin=std::pow(10.0f,vu/20);
  const float t=(lin-.1f)/(1.4125f-.1f),ang=(v.a0+(v.a1-v.a0)*t)*pi/180;
  const juce::Point<float> c(art.getX()+art.getWidth()*v.px,art.getY()+art.getHeight()*v.py);
  const float L=art.getWidth()*v.len;
  Graphics::ScopedSaveState save(g);g.reduceClipRegion(rect(v.face).toNearestInt());
  g.setColour(Colour(0xff1b1612));g.drawLine({c,c+juce::Point<float>(std::sin(ang),-std::cos(ang))*L},std::max(1.5f,art.getWidth()*.0018f));
 };
 if(skin==3){needle(vuTG[0],levels[0]);needle(vuTG[1],levels[1]);}
 if(skin==7)needle(vuAPI,std::max(levels[0],levels[1]));
 if(skin==4||skin==6||skin==8)for(int ch=0;ch<2;++ch){
  const auto r=rect(ch?barsR[skin]:barsL[skin]);const float t=std::clamp((dbOf(levels[ch])+42)/42,0.0f,1.0f);
  g.setColour(Colour(0xd8101208));g.fillRect(r.withTrimmedBottom(r.getHeight()*t));
 }
 if(skin==3||skin==5||skin==7||skin==8){ // EQ IN éteint
  if(g_rlBypassed){g.setColour(Colour(0xb8100c0a));g.fillRoundedRectangle(rect(eqIn[skin]),4);}
 }
 if(skin==4){
  for(int b=0;b<4;++b)if(!(static_cast<int>(p[17])&(1<<b))){g.setColour(Colour(0xb0151510));g.fillRoundedRectangle(rect(band8078[b]),3);}
  if(p[1]<1){g.setColour(Colour(0xb0151510));g.fillRoundedRectangle(rect(hpf8078),3);}
 }
 if(skin==5){
  if(p[1]<1){g.setColour(Colour(0x9a1a1410));g.fillRoundedRectangle(rect(hpfA),5);}
  if(p[2]>21999){g.setColour(Colour(0x9a1a1410));g.fillRoundedRectangle(rect(lpfA),5);}
 }
 if(skin==8&&p[1]<1&&p[2]>21999){g.setColour(Colour(0xb0100c0a));g.fillRoundedRectangle(rect(filter732),4);}
 if(skin>=6)for(int k=0;k<2;++k){ // témoin cloche
  const auto r=rect(shapes[skin][k]);if(r.isEmpty())continue;
  g.setColour(p[16]>.5f?ink:ink.withAlpha(.18f));const float d=std::max(5.0f,r.getHeight()*.14f);
  g.fillEllipse(r.getRight()-d,r.getY(),d,d);
 }
 if(skin>=3){ // nom de la console active
  const auto r=rect(modelText[skin]);g.setColour(Colour(0xff17140f));g.fillRoundedRectangle(r,3);
  text(g,juce::String(device::models[static_cast<size_t>(std::clamp(model,0,11))]),r,std::max(12.0f,r.getHeight()*.62f),Colour(0xffefe3c8));
 }
 // Faders dessinés
 const auto cap=[&](juce::Point<float> c,float w,float h,bool vertical){
  const Rectangle<float> r(c.x-w/2,c.y-h/2,w,h);
  g.setColour(Colour(0x66000000));g.fillRoundedRectangle(r.translated(0,h*.08f),w*.12f);
  g.setGradientFill(juce::ColourGradient(Colour(0xffe9e4da),r.getX(),r.getY(),Colour(0xff8f8b84),vertical?r.getRight():r.getX(),vertical?r.getY():r.getBottom(),false));
  g.fillRoundedRectangle(r,w*.12f);
  g.setColour(Colour(0xff4a4742));
  if(vertical)g.fillRect(r.getX()+w*.08f,c.y-h*.03f,w*.84f,h*.06f);else g.fillRect(c.x-w*.04f,r.getY()+h*.08f,w*.08f,h*.84f);
 };
 if(skin==5)for(int k=0;k<4;++k){
  const float v=std::clamp(p[rowParamA[k]],-12.0f,12.0f),x=fadeA0+(fadeA1-fadeA0)*(v+12)/24;
  cap({art.getX()+art.getWidth()*x,art.getY()+art.getHeight()*rowsA[k]},art.getWidth()*.071f,art.getHeight()*.088f,false);
 }
 if(skin==3){
  const auto pos=tgFader(p[15]);
  cap({art.getX()+art.getWidth()*pos.x,art.getY()+art.getHeight()*pos.y},art.getWidth()*.057f,art.getHeight()*.135f,true);
 }
}
template<class Set> bool fader(juce::Point<float> pt,int skin,Set set){
 if(skin==5&&pt.x>=fadeA0-.05f&&pt.x<=fadeA1+.05f)for(int k=0;k<4;++k)if(std::abs(pt.y-rowsA[k])<.06f){
  set(rowParamA[k],std::round(std::clamp((pt.x-fadeA0)/(fadeA1-fadeA0)*24-12,-12.0f,12.0f)*10)/10);return true;}
 if(skin==3&&pt.x>=.85f&&pt.x<=.97f&&pt.y>=.25f&&pt.y<=.87f){set(15,std::round(tgFaderDb(pt.y)*10)/10);return true;}
 return false;
}
template<class P,class Set> void click(juce::Point<float> pt,int skin,const P& p,Set set){
 if(eqIn[skin].w>0&&inside(pt,eqIn[skin])){set(-1,0);return;}
 if(skin==4){for(int b=0;b<4;++b)if(inside(pt,band8078[b])){set(17,static_cast<float>(static_cast<int>(p[17])^(1<<b)));return;}
  if(inside(pt,hpf8078)){set(1,p[1]<1?80.0f:0.0f);return;}}
 if(skin==5){if(inside(pt,hpfA)){set(1,p[1]<1?80.0f:0.0f);return;}if(inside(pt,lpfA)){set(2,p[2]>21999?12000.0f:22000.0f);return;}}
 if(skin==8&&inside(pt,filter732)){const bool on=p[1]>=1||p[2]<=21999;set(1,on?0.0f:40.0f);set(2,on?22000.0f:12000.0f);return;}
 if(skin>=6)for(int k=0;k<2;++k)if(shapes[skin][k].w>0&&inside(pt,shapes[skin][k])){set(16,p[16]>.5f?0.0f:1.0f);return;}
 if(skin>=3&&inside(pt,modelText[skin])){set(0,static_cast<float>((static_cast<int>(p[0])+1)%12));return;}
 if(fader(pt,skin,set))return;
 const int enabled=static_cast<int>(p[17]);
 for(int b=0;b<4;++b){
  if((skin==0&&inside(pt,bandA[b]))||(skin==2&&inside(pt,bandC[b]))){set(17,static_cast<float>(enabled^(1<<b)));return;}
 }
 if((skin==0&&inside(pt,modelA))||(skin==2&&inside(pt,modelC))){set(0,static_cast<float>((static_cast<int>(p[0])+1)%12));return;}
 if(skin==2)for(int i=0;i<4;++i)if(inside(pt,plates[i])){set(0,static_cast<float>(plateModel[i]));return;}
}
template<class Set> void drag(juce::Point<float> pt,int skin,Set set){fader(pt,skin,set);}
}
