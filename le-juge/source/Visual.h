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
inline auto loadGavels(){
    return std::array{artImage("gavel_a_png"),artImage("gavel_b_png"),artImage("gavel_c_png")};
}
inline auto loadBlocks(){
    return std::array{artImage("block_a_png"),artImage("block_b_png"),artImage("block_c_png")};
}
inline auto loadKnobBases(){
    return std::array{artImage("knob_a_base_png"),artImage("knob_b_base_png"),artImage("knob_c_base_png")};
}
inline auto loadKnobNeedles(){
    return std::array{artImage("knob_a_needle_png"),artImage("knob_b_needle_png"),artImage("knob_c_needle_png")};
}
inline auto loadBypassOff(){
    return std::array{artImage("bypass_a_off_png"),artImage("bypass_b_off_png"),artImage("bypass_c_off_png")};
}
inline auto loadBypassOn(){
    return std::array{artImage("bypass_a_on_png"),artImage("bypass_b_on_png"),artImage("bypass_c_on_png")};
}
inline void paintCourt(Graphics& g,Rectangle<float> art,int skin,const juce::Image& gavel,const juce::Image& block,float reduction,Colour accent){
    constexpr float W=680.f,H=580.f;
    g.setImageResamplingQuality(Graphics::highResamplingQuality);
    const auto chamber=box(art,{54.f/W,112.f/H,354.f/W,204.f/H});
    {
        Graphics::ScopedSaveState clipScope(g);
        g.reduceClipRegion(chamber.toNearestInt());
        if(block.isValid()){
            const float bw=132.f/W*art.getWidth();
            const float bh=bw*static_cast<float>(block.getHeight())/static_cast<float>(block.getWidth());
            const auto blockRect=Rectangle<float>(bw,bh).withCentre({art.getX()+148.f/W*art.getWidth(),art.getY()+274.f/H*art.getHeight()});
            g.drawImage(block,blockRect,juce::RectanglePlacement::stretchToFit);
        }
        if(gavel.isValid()){
            // Reduced gavel scale with generous headroom inside the chamber for both rest (+19 deg) and strike (0 deg)
            const float gw=214.f/W*art.getWidth();
            const float gh=gw*static_cast<float>(gavel.getHeight())/static_cast<float>(gavel.getWidth());
            // Documented handle pivot inside gavel image: (0.88, 0.50) -> placed at (318/W, 224/H)
            const float pivotImgX=gavel.getWidth()*0.88f;
            const float pivotImgY=gavel.getHeight()*0.50f;
            const float pivotScreenX=art.getX()+318.f/W*art.getWidth();
            const float pivotScreenY=art.getY()+224.f/H*art.getHeight();
            const float strike=std::clamp(reduction/10.f,0.f,1.f);
            const float tilt=0.34f*(1.f-strike); // +19.5 deg up at rest, 0 deg down on block at strike
            g.drawImageTransformed(gavel,
                juce::AffineTransform::translation(-pivotImgX,-pivotImgY)
                    .scaled(gw/static_cast<float>(gavel.getWidth()),gh/static_cast<float>(gavel.getHeight()))
                    .rotated(tilt)
                    .translated(pivotScreenX,pivotScreenY));
        }
    }
    // Dynamic VU needle inside the VU window (434..618, 118..258), pivot at (526, 248)
    const auto vuWindow=box(art,{434.f/W,118.f/H,184.f/W,140.f/H});
    {
        Graphics::ScopedSaveState vuClip(g);
        g.reduceClipRegion(vuWindow.toNearestInt());
        const float px=art.getX()+526.f/W*art.getWidth();
        const float py=art.getY()+248.f/H*art.getHeight();
        const float rLen=86.f/H*art.getHeight();
        const float norm=std::clamp(reduction/20.f,0.f,1.f);
        const float angle=-0.82f+norm*1.64f;
        const float tx=px+std::sin(angle)*rLen;
        const float ty=py-std::cos(angle)*rLen;
        g.setColour(skin==0?Colour(0xff23140b):Colour(0xffe64438));
        g.drawLine(px,py,tx,ty,std::max(1.8f,art.getWidth()*.0032f));
        g.setColour(Colour(0xff14110f));
        g.fillEllipse(Rectangle<float>(10.f,10.f).withCentre({px,py}));
    }
    // Dynamic reduction text + 20-segment LED bar inside (434..618, 268..310)
    const auto ledBox=box(art,{434.f/W,268.f/H,184.f/W,42.f/H});
    text(g,"REDUCTION  -"+juce::String(reduction,1)+" dB",ledBox.withHeight(ledBox.getHeight()*.50f),
         std::max(11.f,art.getHeight()*.019f),Colour(0xffffe5bc));
    const auto track=ledBox.withTrimmedTop(ledBox.getHeight()*.54f).reduced(8,4);
    const float step=track.getWidth()/20.f;
    for(int i=0;i<20;++i){
        const bool lit=i<(reduction/18.f)*20.f;
        const Colour segCol=i>=14?Colour(0xffea463b):(skin==1?Colour(0xffffc857):accent);
        g.setColour(segCol.withAlpha(lit?.94f:.16f));
        g.fillRoundedRectangle(track.getX()+i*step+1.f,track.getY(),std::max(2.f,step-2.f),track.getHeight(),1.2f);
    }
}
template<class P> void paint(Graphics&,Rectangle<float>,int,const P&,const std::array<float,3>&,int,Colour){}
template<class Set> void drag(juce::Point<float>,int,Set){}
template<class P,class Set> void click(juce::Point<float>,int,const P&,Set){}
}
