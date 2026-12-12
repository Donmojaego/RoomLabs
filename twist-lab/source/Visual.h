#pragma once

namespace visuals {
Rectangle<float> box(Rectangle<float> art,Area a) {
    return {art.getX()+a.x*art.getWidth(),art.getY()+a.y*art.getHeight(),a.w*art.getWidth(),a.h*art.getHeight()};
}
constexpr std::array<Area,3> grids {{{.225f,.603f,.707f,.198f},{.172f,.780f,.625f,.147f},{.119f,.597f,.764f,.087f}}};
constexpr std::array<Area,3> plays {{{.087f,.529f,.118f,.041f},{.048f,.786f,.081f,.056f},{.097f,.914f,.135f,.047f}}};
constexpr std::array<Area,3> syncs {{{.566f,.529f,.133f,.041f},{.830f,.883f,.116f,.043f},{.571f,.914f,.139f,.047f}}};
bool inside(Area a,juce::Point<float> pt) {
    return pt.x>=a.x&&pt.x<a.x+a.w&&pt.y>=a.y&&pt.y<a.y+a.h;
}
template<class P> void paint(Graphics& g,Rectangle<float> art,int skin,const P& p,const std::array<float,3>& levels,int step,Colour accent) {
    const auto mask=device::pattern(p);
    const auto grid=box(art,grids[skin]);
    if(step>=0 && levels[2]>.01f) {
        const auto motion=box(art,skin==0?Area{.35f,.239f,.30f,.223f}:skin==1?Area{.30f,.229f,.51f,.269f}:Area{.262f,.258f,.51f,.263f});
        const float phase=static_cast<float>(std::fmod(juce::Time::getMillisecondCounterHiRes()*.00072,1.0));
        Graphics::ScopedSaveState save(g);
        g.reduceClipRegion(motion.toNearestInt());
        for(int band=0;band<7;++band) {
            const float proportion=static_cast<float>(band)/7.0f;
            const float rx=motion.getWidth()*(.40f-.30f*proportion);
            const float ry=rx*.24f, cy=motion.getY()+motion.getHeight()*(.18f+.76f*proportion);
            const float start=(phase+.16f*band)*2*pi;
            juce::Path streak;
            streak.addCentredArc(motion.getCentreX()+.08f*motion.getWidth()*(1-proportion),cy,rx,ry,
                                -.13f,start,start+1.6f,true);
            g.setColour(accent.withAlpha(std::min(.39f,levels[2]*(skin==2?.54f:.25f))));
            g.strokePath(streak,juce::PathStrokeType(skin==2?1.8f:1.0f));
        }
    }
    const int columns=skin==1?8:16, rows=skin==0?5:(skin==1?2:1);
    const float w=grid.getWidth()/columns,h=grid.getHeight()/rows;
    g.setColour(Colour(skin==0?0xff14100f:(skin==1?0xff2e1b14:0xff081720)));
    g.fillRoundedRectangle(grid,3);
    for(int row=0;row<rows;++row) for(int col=0;col<columns;++col) {
        const int i=skin==1?row*8+col:col;
        const int lane=skin==0?row:3;
        const bool on=lane==4 ? p[4]>0 : (mask[lane]&(1u<<i))!=0;
        auto area=Rectangle<float>{grid.getX()+col*w,grid.getY()+row*h,w,h}.reduced(skin==1?1.7f:1.0f);
        if(skin==2) {
            const float strength=on?std::clamp(.24f+levels[0]*.5f+(i==step?.4f:0),.15f,1.0f):.07f;
            area=area.withTrimmedTop(area.getHeight()*(1-strength));
        }
        if(skin==0&&row==4) area=area.withTrimmedTop(area.getHeight()*(1-p[4]*.01f));
        const auto fill=on?accent.withMultipliedBrightness(i==step?1.25f:.84f):Colour(0xff3d2c24);
        g.setColour(fill);
        g.fillRoundedRectangle(area,skin==1?3:1.3f);
        if(i==step){g.setColour(accent.brighter(.5f));g.drawRoundedRectangle(area,2,1.0f);}
    }
    const auto drawButton=[&](Area a,const juce::String& name,bool on) {
        const auto r=box(art,a);
        g.setColour(Colour(0xff171518));
        g.fillRoundedRectangle(r,4);
        g.setColour(on?accent:accent.darker(1.0f));
        g.drawRoundedRectangle(r,4,1.1f);
        text(g,name,r,juce::jmin(13.0f,r.getHeight()*.8f),on?accent.brighter(.6f):Colour(0xffe6d3bf));
    };
    drawButton(plays[skin],p[10]>.5f?"STOP":"PLAY",p[10]>.5f);
    drawButton(syncs[skin],"SYNC",p[7]>.5f);
    if(skin==0) {
        const auto bpm=box(art,{.343f,.529f,.157f,.042f});
        const auto div=box(art,{.788f,.529f,.131f,.042f});
        g.setColour(Colour(0xff171414));g.fillRoundedRectangle(bpm,3);g.fillRoundedRectangle(div,3);
        text(g,juce::String(p[6],1),bpm,13,Colour(0xfff1deca));
        text(g,device::divisions[static_cast<int>(p[5])],div,12,Colour(0xfff1deca));
    } else if(skin==1) {
        const auto bpm=box(art,{.831f,.792f,.114f,.057f});
        g.setColour(Colour(0xff322019));g.fillRoundedRectangle(bpm,4);
        text(g,juce::String(p[6],1),bpm,15,accent.brighter(.3f));
    } else {
        const auto bpm=box(art,{.352f,.914f,.150f,.042f});
        const auto div=box(art,{.778f,.914f,.126f,.042f});
        g.setColour(Colour(0xff121820));g.fillRoundedRectangle(bpm,3);g.fillRoundedRectangle(div,3);
        text(g,juce::String(p[6],1),bpm,13,Colour(0xfff1deca));
        text(g,device::divisions[static_cast<int>(p[5])],div,12,Colour(0xfff1deca));
    }
}
template<class P,class Set> void click(juce::Point<float> pt,int skin,const P& p,Set set) {
    if(inside(plays[skin],pt)){set(10,p[10]>.5f?0:1);return;}
    if(inside(syncs[skin],pt)){set(7,p[7]>.5f?0:1);return;}
    const auto a=grids[skin];
    if(!inside(a,pt)) return;
    const int col=static_cast<int>((pt.x-a.x)/a.w*(skin==1?8:16));
    const int row=static_cast<int>((pt.y-a.y)/a.h*(skin==0?5:(skin==1?2:1)));
    if(skin==0&&row==4){set(4,(col+1)*100.0f/16);return;}
    const int i=skin==1?row*8+col:col;
    const int lane=skin==0?row:3;
    auto mask=device::pattern(p);
    mask[lane]^=1u<<i;
    for(int j=0;j<4;++j) set(11+j,static_cast<float>(mask[j]));
    set(3,0);
}
template<class Set> void drag(juce::Point<float>,int,Set) {}
}
