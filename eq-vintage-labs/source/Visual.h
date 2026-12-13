#pragma once

namespace visuals {
Rectangle<float> area(Rectangle<float> r,Area b){
 return {r.getX()+r.getWidth()*b.x,r.getY()+r.getHeight()*b.y,r.getWidth()*b.w,r.getHeight()*b.h};
}
constexpr Area charts[3]{{.519f,.204f,.445f,.434f},{0,0,0,0},{.184f,.314f,.524f,.292f}};
template<class P> void paint(Graphics& g,Rectangle<float> art,int skin,const P& p,const std::array<float,3>& levels,int,Colour ink) {
 const auto rect=area(art,charts[skin]);
 if(skin!=1){
  g.setColour(Colour(0xff101518));g.fillRoundedRectangle(rect,4);
  const auto display=rect.reduced(6,7).withTrimmedLeft(19).withTrimmedBottom(12);
  const auto map=[&](float f){return display.getX()+display.getWidth()*std::log(f/20)/std::log(1000.0f);};
  g.setColour(Colour(0xff344144));
  for(float f:{20,50,100,200,500,1000,2000,5000,10000,20000})
   g.drawVerticalLine(static_cast<int>(map(f)),display.getY(),display.getBottom());
  for(int i=0;i<7;++i)g.drawHorizontalLine(static_cast<int>(display.getY()+i*display.getHeight()/6),display.getX(),display.getRight());
  g.setColour(ink.withAlpha(.76f));
  g.setFont(9);
  for(int db:{-18,-12,-6,0,6,12,18}) {
   const float y=display.getCentreY()-db*display.getHeight()/36;
   g.drawText(juce::String(db),Rectangle<float>(rect.getX()+2,y-5,20,10),juce::Justification::centredRight);
  }
  for(float hz:{20,100,1000,10000,20000}) {
   const auto label=hz<1000?juce::String(int(hz)):juce::String(int(hz/1000))+"k";
   g.drawText(label,Rectangle<float>(map(hz)-13,display.getBottom()+1,26,10),juce::Justification::centred);
  }
  juce::Path graph;
  const auto bank=device::curve(p,48000);
  for(int j=0;j<=190;++j){
   const float x=j/190.0f, frequency=20*std::pow(1000.0f,x);
   const auto z=std::polar(1.0f,-2*pi*frequency/48000);
   float db=0;
   for(const auto& c:bank)
    db+=20*std::log10(std::max(.000001f,std::abs((c.b0+c.b1*z+c.b2*z*z)/(1.0f+c.a1*z+c.a2*z*z))));
   const float y=display.getCentreY()-std::clamp(db,-18.0f,18.0f)*display.getHeight()/36;
   if(j==0)graph.startNewSubPath(display.getX(),y);
   else graph.lineTo(display.getX()+x*display.getWidth(),y);
  }
  g.setColour(ink.brighter(.3f));g.strokePath(graph,juce::PathStrokeType(1.8f));
 }
 if(skin==1){
  const auto meter=area(art,{.776f,.118f,.149f,.389f});
  g.setColour(Colour(0xff191310));g.fillRoundedRectangle(meter,4);
  const float peak=std::max(levels[0],levels[1]);
  for(int i=0;i<16;++i){
   const auto y=meter.getBottom()-(i+1)*meter.getHeight()/16;
   g.setColour(i<16*peak?ink:ink.withAlpha(.12f));g.fillRect(meter.getX()+4,y,meter.getWidth()-8,meter.getHeight()/16-2);
  }
 }
 if(skin!=1){
  const auto indicator=area(art,skin==0?Area{.534f,.868f,.305f,.079f}:Area{.371f,.877f,.370f,.087f});
  g.setColour(Colour(0xff171818));g.fillRoundedRectangle(indicator,4);
  for(int ch=0;ch<2;++ch)for(int bar=0;bar<18;++bar){
   const float w=indicator.getWidth()/18;
   g.setColour(bar<18*levels[ch]?ink:ink.withAlpha(.11f));
   g.fillRect(indicator.getX()+w*bar,indicator.getY()+ch*indicator.getHeight()*.49f+3,w-1.6f,indicator.getHeight()*.40f-2);
  }
 }
 for(int band=0;band<4;++band){
  const auto toggle=area(art,{.14f+band*.16f,.943f,.139f,.045f});
  const bool active=static_cast<int>(p[17])&(1<<band);
  g.setColour(Colour(0xff221c17));g.fillRoundedRectangle(toggle,3);
  g.setColour(ink.withAlpha(active?.8f:.25f));g.drawRoundedRectangle(toggle,3,1);
  text(g,std::array{"LF","LMF","HMF","HF"}[band],toggle,11,active?ink:ink.withAlpha(.45f));
 }
}
template<class P,class Set> void click(juce::Point<float> pt,int,const P& p,Set set){
 if(pt.x>=.14f&&pt.x<.78f&&pt.y>.943f&&pt.y<.988f){
  const int band=static_cast<int>((pt.x-.14f)/.16f);
  set(17,static_cast<float>(static_cast<int>(p[17])^(1<<band)));
 }
}
template<class Set> void drag(juce::Point<float>,int,Set){}
}
