#pragma once

namespace visuals {
Rectangle<float> box(Rectangle<float> art,Area a) {
    return {art.getX()+a.x*art.getWidth(),art.getY()+a.y*art.getHeight(),a.w*art.getWidth(),a.h*art.getHeight()};
}
template<class P> void paint(Graphics& g,Rectangle<float> art,int skin,const P& p,const std::array<float,3>& levels,int,Colour accent) {
    const std::array gavel {
        juce::ImageCache::getFromMemory(BinaryData::gavel_a_png,BinaryData::gavel_a_pngSize),
        juce::ImageCache::getFromMemory(BinaryData::gavel_b_png,BinaryData::gavel_b_pngSize),
        juce::ImageCache::getFromMemory(BinaryData::gavel_c_png,BinaryData::gavel_c_pngSize)
    };
    constexpr std::array<Area,3> wells {{{.168f,.457f,.694f,.174f},{.098f,.728f,.802f,.211f},{.054f,.185f,.358f,.217f}}};
    constexpr std::array<Area,3> hammers {{{.342f,.440f,.496f,.198f},{.167f,.725f,.695f,.223f},{.073f,.210f,.295f,.182f}}};
    const auto chamber=box(art,wells[skin]);
    const auto hammer=box(art,hammers[skin]);
    {
        Graphics::ScopedSaveState save(g);
        g.reduceClipRegion(chamber.toNearestInt());
        const Colour mid(skin==0?0xff653b1c:(skin==1?0xff807463:0xff5d2f16));
        const Colour dark(skin==0?0xff2a130c:(skin==1?0xff493d34:0xff170a06));
        g.setGradientFill(juce::ColourGradient(mid,chamber.getCentreX(),chamber.getBottom(),dark,chamber.getCentreX(),chamber.getY(),false));
        g.fillRect(chamber);
        if(skin==0) {
            const auto floor=chamber.withTrimmedTop(chamber.getHeight()*.79f);
            g.setGradientFill(juce::ColourGradient(Colour(0xffa26027),floor.getX(),floor.getY(),
                                                   Colour(0xff462615),floor.getX(),floor.getBottom(),false));
            g.fillRect(floor);
            const auto block=box(art,{.296f,.585f,.205f,.046f});
            g.setGradientFill(juce::ColourGradient(Colour(0xfff0bf71),block.getX(),block.getY(),
                                                   Colour(0xff654021),block.getRight(),block.getBottom(),false));
            g.fillEllipse(block);
        }
        const float reduction=std::min(1.0f,levels[2]/10.0f);
        const auto pivot=skin==2?hammer.getBottomLeft():hammer.getBottomRight();
        const auto& image=gavel[skin];
        g.drawImageTransformed(image,juce::AffineTransform::scale(hammer.getWidth()/image.getWidth(),hammer.getHeight()/image.getHeight())
          .translated(hammer.getX(),hammer.getY()).rotated((skin==2?-.12f:.12f)*(1.0f-reduction),pivot.x,pivot.y));
    }
    const auto meter=box(art,skin==0?Area{.228f,.242f,.563f,.190f}:skin==1?Area{.325f,.182f,.597f,.179f}:Area{.199f,.468f,.624f,.138f});
    if(skin==0) {
        const auto pivot=juce::Point<float>(meter.getCentreX(),meter.getBottom()+meter.getHeight()*.13f);
        const float radius=meter.getHeight()*.70f;
        g.setGradientFill(juce::ColourGradient(Colour(0xffffe4a0),meter.getCentreX(),meter.getBottom(),
                                               Colour(0xffc78032),meter.getX(),meter.getY(),false));
        g.fillRoundedRectangle(meter,7);
        text(g,juce::String::fromUTF8("RÉDUCTION"),meter.withHeight(18),12,Colour(0xff4b2b14));
        g.setColour(Colour(0xff5a3113));
        juce::Path arc;
        arc.addCentredArc(pivot.x,pivot.y,radius*2.7f,radius,0,-1.03f,1.03f,true);
        g.strokePath(arc,juce::PathStrokeType(1));
        for(int i=0;i<=5;++i){
            const float a=-1.03f+2.06f*i/5;
            const auto tip=pivot+juce::Point<float>(2.7f*radius*std::sin(a),-radius*std::cos(a));
            g.drawVerticalLine(static_cast<int>(tip.x),tip.y-5,tip.y);
            text(g,juce::String(i*4),{tip.x-9,tip.y-17,18,12},10,Colour(0xff59340f));
        }
        const float a=-1.03f+2.06f*std::min(1.0f,levels[2]/20.0f);
        const auto tip=pivot+juce::Point<float>(2.7f*radius*std::sin(a),-radius*std::cos(a));
        g.setColour(Colour(0xff5a3113));
        g.drawLine({{pivot.x,meter.getBottom()-2},tip},2);
    } else {
        g.setColour(Colour(0xff161111));
        g.fillRoundedRectangle(meter,4);
        text(g,juce::String::fromUTF8("RÉDUCTION   ")+juce::String(levels[2],1)+" dB",meter.withHeight(meter.getHeight()*.43f),13,Colour(0xffeed9bd));
        const float bars=std::min(1.0f,levels[2]/20.0f);
        const auto track=meter.reduced(meter.getWidth()*.06f,meter.getHeight()*.22f).withTrimmedTop(meter.getHeight()*.26f);
        for(int i=0;i<32;++i) {
            const float width=track.getWidth()/32;
            g.setColour(i<bars*32?accent:accent.withAlpha(.13f));
            g.fillRect(track.getX()+width*i,track.getY(),width-1.6f,track.getHeight());
        }
        if(skin==1) {
            const auto slot=box(art,{.161f,.226f,.035f,.442f});
            const auto oldThumb=box(art,{.139f,.372f,.075f,.103f});
            g.setGradientFill(juce::ColourGradient(Colour(0xffe6d2b7),oldThumb.getTopLeft(),
                                                   Colour(0xffdac0a0),oldThumb.getBottomRight(),false));
            g.fillRect(oldThumb);
            g.setColour(Colour(0xff261b13));
            g.fillRoundedRectangle(slot,5);
            const auto knob=slot.withHeight(slot.getWidth()*1.08f).withCentre({slot.getCentreX(),
                slot.getY()+(.5f-p[0]/24.0f)*slot.getHeight()});
            g.setGradientFill(juce::ColourGradient(Colour(0xffffe9c5),knob.getTopLeft(),Colour(0xff8f785f),knob.getBottomLeft(),false));
            g.fillRoundedRectangle(knob.expanded(4,0),3);
            for(int i=1;i<=2;++i) {
                const auto readout=box(art,{i==1?.390f:.705f,.642f,.176f,.046f});
                g.setColour(Colour(0xff22170f));
                g.fillRoundedRectangle(readout,6);
                text(g,juce::String(p[i],1)+" dB",readout,12,Colour(0xffeadac6));
            }
        }
        if(skin==2) {
            const auto screen=box(art,{.438f,.214f,.472f,.177f});
            g.setColour(Colour(0xff1a1311));
            g.fillRect(screen);
            for(int row=0;row<2;++row) {
                const auto y=screen.getY()+screen.getHeight()*(row==0?.23f:.71f);
                const auto value=levels[row];
                text(g,row==0?juce::String::fromUTF8("ENTRÉE"):juce::String("SORTIE"), {screen.getX(),y-8,screen.getWidth()*.27f,16},11,Colour(0xffeadac6));
                for(int i=0;i<24;++i) {
                    const float x=screen.getX()+screen.getWidth()*(.30f+i*.028f);
                    g.setColour(i/24.0f<std::min(1.0f,value*1.25f)?(row==0?Colour(0xffe7d2ba):accent):Colour(0xff503432));
                    g.fillRect(x,y-3,screen.getWidth()*.023f,6.0f);
                }
            }
        }
    }
}
template<class Set> void drag(juce::Point<float> pt,int skin,Set set) {
    if(skin==1&&pt.x>.12f&&pt.x<.22f&&pt.y>.20f&&pt.y<.69f)
        set(0,std::clamp((.5f-(pt.y-.226f)/.442f)*24,-12.0f,12.0f));
}
template<class P,class Set> void click(juce::Point<float> pt,int skin,const P&,Set set) { drag(pt,skin,set); }
}
