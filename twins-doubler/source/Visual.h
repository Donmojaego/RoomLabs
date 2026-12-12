#pragma once

namespace visuals {
Rectangle<float> box(Rectangle<float> art,Area a) {
    return {art.getX()+a.x*art.getWidth(),art.getY()+a.y*art.getHeight(),a.w*art.getWidth(),a.h*art.getHeight()};
}
template<class P> void paint(Graphics& g,Rectangle<float> art,int skin,const P& p,const std::array<float,3>& levels,int,Colour accent) {
    const auto rect=box(art,device::displays[skin]);
    const Colour blue(0xff73f2ff), pink(skin==0?0xffffbb56:0xffff73ad);
    if(skin==1) {
        g.setColour(Colour(0xff071217));
        g.fillRoundedRectangle(rect,4);
        const auto floor=rect.getBottom()-5;
        g.setColour(Colour(0xff41676e));
        g.drawHorizontalLine(static_cast<int>(floor),rect.getX()+5,rect.getRight()-5);
        for(int tick=0;tick<=10;++tick) {
            const float x=rect.getX()+5+(rect.getWidth()-10)*tick/10.0f;
            g.drawVerticalLine(static_cast<int>(x),floor-(tick%5==0?7:4),floor);
        }
        juce::Path pan;
        pan.startNewSubPath(rect.getX()+5,floor);
        pan.quadraticTo(rect.getCentreX(),rect.getY()-4,rect.getRight()-5,floor);
        g.strokePath(pan,juce::PathStrokeType(1));
        for(int voice=0;voice<2;++voice) {
            float position=voice==0?p[2]:(p[12]>.5f?-p[2]:p[5]);
            position=std::clamp(position*p[8]*.0001f,-1.0f,1.0f);
            const float u=(position+1)*.5f;
            const float x=rect.getX()+5+u*(rect.getWidth()-10);
            const float y=floor-2*u*(1-u)*(floor-rect.getY()+4);
            const auto ink=voice==0?blue:pink;
            g.setColour(ink.withAlpha(.22f+std::min(.55f,levels[voice])));
            g.fillEllipse(x-8,y-8,16,16);
            g.setColour(ink);
            g.fillEllipse(x-3,y-3,6,6);
        }
        return;
    }
    if(skin==2) {
        for(int voice=0;voice<2;++voice) {
            const auto window=box(art,{voice==0?.061f:.640f,.553f,.292f,.123f});
            g.setGradientFill(juce::ColourGradient(Colour(0xffffdf93),window.getBottomLeft(),
                                                   Colour(0xffbd823b),window.getTopRight(),false));
            g.fillRoundedRectangle(window,4);
            const auto centre=juce::Point<float>(window.getCentreX(),window.getBottom()-1);
            const float value=(std::clamp(rlpanel::db(levels[voice]),-24.0f,3.0f)+24)/27.0f;
            const float turn=-1.05f+2.10f*value;
            const float rx=window.getWidth()*.48f, ry=window.getHeight()*.66f;
            juce::Path scale;
            for(int i=0;i<9;++i) {
                const float a=-1.05f+i*.2625f;
                const auto point=centre+juce::Point<float>(rx*std::sin(a),-ry*std::cos(a));
                const auto vector=point-centre;
                const auto direction=vector/vector.getDistanceFromOrigin();
                g.setColour(Colour(0xff54320e));
                g.drawLine({point,point+direction*(i%2==0?5.0f:3.0f)},1);
                if(i==0||i==4||i==8) {
                    const auto label=point+direction*9.5f;
                    text(g,i==0?"−24":(i==4?"−10":"+3"),{label.x-9,label.y-6,18,12},9,Colour(0xff563914));
                }
                if(i==0) scale.startNewSubPath(point);else scale.lineTo(point);
            }
            g.strokePath(scale,juce::PathStrokeType(1));
            g.drawLine({centre,centre+juce::Point<float>(rx*std::sin(turn),-ry*std::cos(turn))},1.6f);
            text(g,voice==0?"A":"B",window.withTrimmedTop(window.getHeight()*.61f),12,Colour(0xff59330e));
        }
        return;
    }
    const auto link=box(art,{.450f,.522f,.117f,.044f});
    const bool joined=p[12]>.5f;
    g.setColour(Colour(0xff211914));
    g.fillRoundedRectangle(link,5);
    g.setColour(joined?Colour(0xffffc676):Colour(0xff896742));
    g.drawRoundedRectangle(link,5,1.3f);
    text(g,"LIER",link,12,joined?Colour(0xffffe0a1):Colour(0xffb7a08a));
    for(int voice=0;voice<2;++voice) {
        const auto lamp=box(art,{voice==0?.130f:.720f,.934f,.153f,.013f});
        g.setColour((voice==0?blue:pink).withAlpha(std::min(.92f,.12f+levels[voice])));
        g.fillRoundedRectangle(lamp,3);
    }
}
template<class P,class Set> void click(juce::Point<float> pt,int skin,const P& p,Set set) {
    if(skin==0&&pt.x>.45f&&pt.x<.57f&&pt.y>.518f&&pt.y<.57f) set(12,p[12]>.5f?0:1);
    if(skin==1&&pt.x>.16f&&pt.x<.84f&&pt.y>.604f&&pt.y<.688f)
        set(pt.x<.5f?2:5,std::clamp((pt.x-.5f)/.34f,-1.0f,1.0f)*100);
}
template<class Set> void drag(juce::Point<float> pt,int skin,Set set) {
    if(skin==1&&pt.x>.16f&&pt.x<.84f&&pt.y>.604f&&pt.y<.688f)
        set(pt.x<.5f?2:5,std::clamp((pt.x-.5f)/.34f,-1.0f,1.0f)*100);
}
}
