#pragma once

namespace visuals {
inline Rectangle<float> box(Rectangle<float> art,Area a) {
    return {art.getX()+a.x*art.getWidth(),art.getY()+a.y*art.getHeight(),a.w*art.getWidth(),a.h*art.getHeight()};
}
inline juce::Image artImage(const char* resourceName) {
    int size=0;
    if(const char* data=BinaryData::getNamedResource(resourceName,size))
        return juce::ImageCache::getFromMemory(data,size);
    return {};
}
inline auto loadKnobBases(){return std::array{artImage("knob_a_base_png"),artImage("knob_b_base_png"),artImage("knob_c_base_png")};}
inline auto loadKnobNeedles(){return std::array{artImage("knob_a_needle_png"),artImage("knob_b_needle_png"),artImage("knob_c_needle_png")};}
inline auto loadTabOff(){return std::array{artImage("tab_a_off_png"),artImage("tab_b_off_png"),artImage("tab_c_off_png")};}
inline auto loadTabOn(){return std::array{artImage("tab_a_on_png"),artImage("tab_b_on_png"),artImage("tab_c_on_png")};}
inline auto loadBypassOff(){return std::array{artImage("bypass_a_off_png"),artImage("bypass_b_off_png"),artImage("bypass_c_off_png")};}
inline auto loadBypassOn(){return std::array{artImage("bypass_a_on_png"),artImage("bypass_b_on_png"),artImage("bypass_c_on_png")};}

constexpr float W_TW=1060.f,H_TW=620.f;
inline Area pxArea(float x,float y,float w,float h){return {x/W_TW,y/H_TW,w/W_TW,h/H_TW};}
constexpr std::array<Area,3> viewTabs {{
    {416.f/W_TW,72.f/H_TW,110.f/W_TW,28.f/H_TW},
    {534.f/W_TW,72.f/H_TW,110.f/W_TW,28.f/H_TW},
    {652.f/W_TW,72.f/H_TW,120.f/W_TW,28.f/H_TW}
}};
constexpr Area editorWell {416.f/W_TW,108.f/H_TW,610.f/W_TW,268.f/H_TW};
constexpr Area playBtnArea {32.f/W_TW,344.f/H_TW,72.f/W_TW,32.f/H_TW};
constexpr Area bpmBoxArea  {112.f/W_TW,344.f/H_TW,88.f/W_TW,32.f/H_TW};
constexpr Area syncBtnArea {208.f/W_TW,344.f/H_TW,72.f/W_TW,32.f/H_TW};
constexpr Area divBoxArea  {288.f/W_TW,344.f/H_TW,88.f/W_TW,32.f/H_TW};

inline bool inside(Area a,juce::Point<float> pt) {
    return pt.x>=a.x&&pt.x<a.x+a.w&&pt.y>=a.y&&pt.y<a.y+a.h;
}
template<class F> inline void drag(juce::Point<float>,int,F){}
template<class P,class F> inline void click(juce::Point<float>,int,const P&,F){}

template<class P> void paint(Graphics& g,Rectangle<float> art,int skin,const P& p,const std::array<float,3>& levels,int step,Colour accent) {
    static const juce::Image sky=artImage("storm_sky_png");
    static const juce::Image terrain=artImage("storm_terrain_png");
    static const juce::Image vortex=artImage("storm_vortex_png");
    static const juce::Image plasma=artImage("vortex_plasma_png");
    g.setImageResamplingQuality(Graphics::highResamplingQuality);

    // 1. Compact Tornado Scene (24, 66, 360, 256)
    const auto scene=box(art,pxArea(24.f,66.f,360.f,256.f));
    const double tSec=juce::Time::getMillisecondCounterHiRes()*.001;
    const float drive=std::clamp(.35f+levels[2]*1.25f,0.f,1.f);
    if(skin==0){
        Graphics::ScopedSaveState sclip(g);
        g.reduceClipRegion(scene.toNearestInt());
        if(sky.isValid())g.drawImage(sky,scene.withHeight(scene.getHeight()*.76f),juce::RectanglePlacement::stretchToFit);
        if(vortex.isValid()){
            const float sway=static_cast<float>(std::sin(tSec*1.8))*scene.getWidth()*.032f*drive;
            const float vw=scene.getWidth()*.56f;
            const float vh=scene.getHeight()*.72f;
            // Funnel sits in distant background reaching perspective road horizon (~76% height)
            const auto vRect=Rectangle<float>(vw,vh).withCentre({scene.getCentreX()+sway,scene.getY()+scene.getHeight()*.43f});
            g.drawImage(vortex,vRect,juce::RectanglePlacement::stretchToFit);
        }
        if(terrain.isValid()){
            const auto tRect=scene.withTop(scene.getY()+scene.getHeight()*.64f);
            g.drawImage(terrain,tRect,juce::RectanglePlacement::stretchToFit);
        }
    }else if(skin==2){
        Graphics::ScopedSaveState vclip(g);
        g.reduceClipRegion(scene.toNearestInt());
        if(plasma.isValid()){
            const float sway=static_cast<float>(std::sin(tSec*2.4))*scene.getWidth()*.022f*drive;
            const float pulse=0.88f+0.12f*static_cast<float>(std::sin(tSec*5.2));
            const auto pRect=Rectangle<float>(scene.getWidth()*.58f*pulse,scene.getHeight()*.76f).withCentre({scene.getCentreX()+sway,scene.getY()+scene.getHeight()*.49f});
            g.drawImage(plasma,pRect,juce::RectanglePlacement::stretchToFit);
        }
    }

    // 2. Transport & Tempo strip under Tornado (32..376, 344..376)
    const auto drawSmallBtn=[&](Area a,const juce::String& label,bool active){
        const auto r=box(art,a);
        g.setColour(active?accent:Colour(0xff18161a));
        g.fillRoundedRectangle(r,5);
        g.setColour(accent.withAlpha(active?.98f:.52f));
        g.drawRoundedRectangle(r.reduced(.5f),5,1.2f);
        text(g,label,r,std::max(12.f,r.getHeight()*.40f),active?Colour(0xff140f0c):Colour(0xfff1e4d1));
    };
    drawSmallBtn(playBtnArea,p[10]>.5f?"STOP":"PLAY",p[10]>.5f);
    drawSmallBtn(bpmBoxArea,juce::String(p[6],1)+" BPM",false);
    drawSmallBtn(syncBtnArea,"SYNC",p[7]>.5f);
    drawSmallBtn(divBoxArea,device::divisions[juce::jlimit(0,9,static_cast<int>(p[5]))],false);

    // 3. Synchronized Playhead Step Info on Editor Header (785..1024, 72..100)
    const auto infoBox=box(art,pxArea(782.f,72.f,242.f,28.f));
    const int stepNum=(step>=0?step:0)+1;
    const auto stepStr="PAS "+juce::String(stepNum).paddedLeft('0',2)+"/"+juce::String(int(p[9])).paddedLeft('0',2)
                       +juce::String::fromUTF8(" • ")+juce::String(device::divisions[juce::jlimit(0,9,static_cast<int>(p[5]))])
                       +juce::String::fromUTF8(" • ")+juce::String(p[6],1)+" BPM";
    text(g,stepStr,infoBox,std::max(12.f,art.getHeight()*.0195f),accent.brighter(.25f));
}
}
