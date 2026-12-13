#pragma once

// Habillage d'après la maquette « EQ VINTAGE LABS » : A British 4000, B 1073, C Console Library.
namespace visuals {
Rectangle<float> area(Rectangle<float> r,Area b){
 return {r.getX()+r.getWidth()*b.x,r.getY()+r.getHeight()*b.y,r.getWidth()*b.w,r.getHeight()*b.h};
}
bool inside(juce::Point<float> p,Area a){return p.x>=a.x&&p.x<a.x+a.w&&p.y>=a.y&&p.y<a.y+a.h;}
constexpr Area charts[3]{{.541f,.181f,.431f,.452f},{0,0,0,0},{.189f,.303f,.509f,.302f}};
constexpr Area meters[3]{{.539f,.832f,.309f,.101f},{.749f,.144f,.164f,.329f},{.358f,.872f,.382f,.090f}};
constexpr Area eqIn[3]{{.554f,.706f,.083f,.053f},{.757f,.518f,.150f,.058f},{.056f,.882f,.083f,.056f}};
// Bascule des bandes : libellés LF/LMF/HMF/HF de la façade A et bandeaux colorés de la façade C.
constexpr Area bandA[4]{{.09f,.31f,.07f,.06f},{.09f,.40f,.07f,.06f},{.09f,.54f,.07f,.06f},{.09f,.67f,.07f,.06f}};
constexpr Area bandC[4]{{.056f,.632f,.196f,.040f},{.287f,.632f,.196f,.040f},{.518f,.632f,.196f,.040f},{.749f,.632f,.196f,.040f}};
// Plaques de modèle de la façade C : 4000, 1073, 550, 32C.
constexpr Area plates[4]{{.100f,.148f,.185f,.099f},{.308f,.148f,.185f,.099f},{.519f,.148f,.185f,.099f},{.731f,.148f,.185f,.099f}};
constexpr int plateModel[4]{0,2,4,6};
constexpr Area modelA{.820f,.054f,.122f,.048f},modelC{.049f,.374f,.108f,.049f};

template<class P> void curvePaint(Graphics& g,Rectangle<float> rect,const P& p,Colour ink){
 g.setColour(Colour(0xff0c1013));g.fillRoundedRectangle(rect,4);
 const auto display=rect.reduced(rect.getWidth()*.02f,rect.getHeight()*.05f).withTrimmedLeft(rect.getWidth()*.07f).withTrimmedBottom(rect.getHeight()*.09f);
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
  if(!(static_cast<int>(p[17])&(1<<b)))continue;
  const float f=std::clamp(p[4+3*b],20.0f,20000.0f);
  const juce::Point<float> c(map(f),display.getCentreY()-dbAt(f)*display.getHeight()/36);
  const float r=std::max(4.0f,rect.getHeight()*.022f);
  g.setColour(dots[b]);g.fillEllipse(c.x-r,c.y-r,2*r,2*r);g.setColour(Colour(0xffffffff).withAlpha(.8f));g.drawEllipse(c.x-r,c.y-r,2*r,2*r,1.2f);
 }
}

template<class P> void paint(Graphics& g,Rectangle<float> art,int skin,const P& p,const std::array<float,3>& levels,int,Colour ink) {
 if(skin!=1)curvePaint(g,area(art,charts[skin]),p,ink);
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
 // EQ IN : éteint quand le plugin est contourné.
 if(g_rlBypassed){const auto r=area(art,eqIn[skin]);g.setColour(Colour(0xc8141210));g.fillRoundedRectangle(r,5);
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
}
template<class P,class Set> void click(juce::Point<float> pt,int skin,const P& p,Set set){
 if(inside(pt,eqIn[skin])){set(-1,0);return;}
 const int enabled=static_cast<int>(p[17]);
 for(int b=0;b<4;++b){
  if((skin==0&&inside(pt,bandA[b]))||(skin==2&&inside(pt,bandC[b]))){set(17,static_cast<float>(enabled^(1<<b)));return;}
 }
 if((skin==0&&inside(pt,modelA))||(skin==2&&inside(pt,modelC))){set(0,static_cast<float>((static_cast<int>(p[0])+1)%9));return;}
 if(skin==2)for(int i=0;i<4;++i)if(inside(pt,plates[i])){set(0,static_cast<float>(plateModel[i]));return;}
}
template<class Set> void drag(juce::Point<float>,int,Set){}
}
