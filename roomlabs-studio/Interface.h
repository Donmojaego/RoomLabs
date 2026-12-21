#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "BinaryData.h"
#include <array>
#include <string_view>

namespace studio {
using juce::Colour;
using juce::Graphics;
using juce::Rectangle;
inline juce::String u(const char* utf8){return juce::String::fromUTF8(utf8);}
inline juce::Image image(std::string_view name){
    for(int i=0;i<BinaryData::namedResourceListSize;++i)if(BinaryData::originalFilenames[i]==name){
        int size=0;const auto* bytes=BinaryData::getNamedResource(BinaryData::namedResourceList[i],size);
        return juce::ImageCache::getFromMemory(bytes,size);
    }
    return {};
}
inline juce::Image asset(const char* type,int skin) {
    return image(std::string(type)+std::to_string(skin)+".png");
}
inline void write(Graphics& g,const juce::String& value,Rectangle<float> r,float size,Colour ink,
                  juce::Justification alignment=juce::Justification::centred){
    g.setColour(ink);g.setFont(juce::Font(juce::FontOptions(size,juce::Font::bold)));
    g.drawFittedText(value,r.toNearestInt(),alignment,1);
}
inline void card(Graphics& g,Rectangle<float> r,Colour base,Colour edge,float radius=8){
    g.setColour(base);g.fillRoundedRectangle(r,radius);g.setColour(edge);g.drawRoundedRectangle(r,radius,1);
}
inline void logo(Graphics& g,Rectangle<float> r){
    g.setImageResamplingQuality(Graphics::highResamplingQuality);
    g.drawImage(image("RL_Prestige.png"),r,juce::RectanglePlacement::centred);
}
inline juce::Image mipLevel(const juce::Image& src,int targetW,int targetH){
    if(!src.isValid()||targetW<=0||targetH<=0)return src;
    const int sw=src.getWidth(),sh=src.getHeight();
    if(sw<=targetW*2&&sh<=targetH*2)return src;
    // Build successive 2x mip-map steps on CPU using JUCE highResamplingQuality
    juce::Image cur=src;
    while(cur.getWidth()>targetW*2&&cur.getHeight()>targetH*2&&cur.getWidth()>32&&cur.getHeight()>32){
        const int nw=std::max(16,cur.getWidth()/2),nh=std::max(16,cur.getHeight()/2);
        juce::Image next(juce::Image::ARGB,nw,nh,true);
        juce::Graphics mg(next);
        mg.setImageResamplingQuality(juce::Graphics::highResamplingQuality);
        mg.drawImage(cur,0,0,nw,nh,0,0,cur.getWidth(),cur.getHeight());
        cur=next;
    }
    return cur;
}
inline void drawMip(Graphics& g,const juce::Image& src,Rectangle<float> r,
                    juce::RectanglePlacement place=juce::RectanglePlacement::stretchToFit,float opacity=1.0f){
    if(!src.isValid()||r.isEmpty())return;
    g.setColour(juce::Colours::white.withAlpha(opacity));
    g.setImageResamplingQuality(Graphics::highResamplingQuality);
    const auto m=mipLevel(src,std::max(8,static_cast<int>(std::ceil(r.getWidth()*1.5f))),
                               std::max(8,static_cast<int>(std::ceil(r.getHeight()*1.5f))));
    g.drawImage(m,r,place);
}
inline void brandBadge(Graphics& g,Rectangle<float> area,Colour ink){
    const auto mask=image("rl_eprouvette_mask.png");
    const float fontSize=std::max(9.f,area.getHeight()*.60f);
    const juce::Font fnt(juce::FontOptions(fontSize,juce::Font::bold));
    juce::GlyphArrangement ga;
    ga.addLineOfText(fnt,"ROOM LABS AUDIO",0.f,0.f);
    const float textW=std::min(area.getWidth()*0.82f,ga.getBoundingBox(0,-1,true).getWidth()+6.f);
    const auto label=Rectangle<float>(area.getRight()-textW,area.getY(),textW,area.getHeight());
    const float iconSz=area.getHeight()*.86f;
    const auto icon=Rectangle<float>(label.getX()-iconSz-fontSize*.28f,area.getCentreY()-iconSz*.5f,iconSz,iconSz);
    g.setColour(ink);
    g.setImageResamplingQuality(Graphics::highResamplingQuality);
    if(mask.isValid()){
        const auto m=mipLevel(mask,std::max(16,static_cast<int>(std::ceil(iconSz*2.f))),
                                   std::max(16,static_cast<int>(std::ceil(iconSz*2.f))));
        g.drawImage(m,icon,juce::RectanglePlacement::centred,true);
    }
    g.setFont(fnt);
    g.drawFittedText("ROOM LABS AUDIO",label.toNearestInt(),juce::Justification::centredRight,1);
}
inline void aboutWindow(const juce::String& name) {
    class About final : public juce::Component {
    public:
        explicit About(juce::String product):title(std::move(product)){
            setSize(430,320);
            site.setButtonText("www.roomlabsaudio.com");
            site.setURL(juce::URL("https://www.roomlabsaudio.com"));
            site.setFont(juce::FontOptions(14.0f,juce::Font::bold),false,juce::Justification::centred);
            site.setColour(juce::HyperlinkButton::textColourId,Colour(0xff38c8ff));
            addAndMakeVisible(site);
            site.setBounds(55,244,320,26);
        }
        void paint(Graphics& g)override{
            g.fillAll(Colour(0xff141820));
            g.setColour(Colour(0xff2c3a4f));
            g.drawRoundedRectangle(getLocalBounds().toFloat().reduced(6.0f),10.0f,1.2f);
            logo(g,Rectangle<float>(85,14,260,158));
            write(g,title,{20,174,390,28},19,Colour(0xfff8efff));
            write(g,u("Plugin créé par RoomLabsAudio • 7thRoom"),{20,204,390,20},13,Colour(0xffd2def0));
            write(g,u("Pour toute information, rendez-vous sur notre site :"),{20,224,390,18},11.5f,Colour(0xff9bb0cc));
            write(g,u("© 2026 Room Labs Audio — Tous droits réservés"),{20,282,390,18},10.5f,Colour(0xff7789a4));
        }
    private:
        juce::String title;
        juce::HyperlinkButton site{"www.roomlabsaudio.com",juce::URL("https://www.roomlabsaudio.com")};
    };
    juce::DialogWindow::LaunchOptions launch;
    launch.content.setOwned(new About(name+"  0.1.0"));
    launch.dialogTitle=name;
    launch.dialogBackgroundColour=Colour(0xff141820);
    launch.escapeKeyTriggersCloseButton=true;
    launch.useNativeTitleBar=true;
    launch.resizable=false;
    launch.launchAsync();
}
struct Palette {Colour background,ink,primary,secondary,glass,line;};
inline Palette colors(int skin,bool vox=false,bool synth=false){
    if((!vox&&!synth&&skin==0)||(vox||synth)&&skin==1)
        return {Colour(0xffe6e1d8),Colour(0xff142e50),Colour(0xff006bda),Colour(0xffde5739),Colour(0xff0a243f),Colour(0xff37566e)};
    if((!vox&&!synth&&skin==1)||(vox&&skin==0))
        return {Colour(0xff1a1714),Colour(0xffffe8b3),Colour(0xffffb746),Colour(0xff43c8ef),Colour(0xff141e24),Colour(0xff54432d)};
    return {Colour(0xff100c25),Colour(0xffe8ddff),Colour(0xff49dbff),Colour(0xffc15dfe),Colour(0xff10132a),Colour(0xff334466)};
}
class LabEditor : public juce::AudioProcessorEditor {
public:
    LabEditor(juce::AudioProcessor& p,float aspect):juce::AudioProcessorEditor(p),ratio(aspect) {
        setResizable(true,true);
        setResizeLimits(360,180,1800,1500);
        getConstrainer()->setFixedAspectRatio(ratio);
    }
    void startSize(){
        const auto* screen=juce::Desktop::getInstance().getDisplays().getDisplayForPoint(
            juce::Desktop::getMousePosition());
        const auto b=screen?screen->userArea:juce::Rectangle<int>(1500,900);
        const auto width=static_cast<int>(std::min({std::sqrt(.30*b.getWidth()*b.getHeight()*ratio),
              .95*b.getWidth(),.95*b.getHeight()*ratio}));
        setSize(std::max(360,width),static_cast<int>(std::max(360,width)/ratio));
    }
    void design(float w,float h){coordinateWidth=w;coordinateHeight=h;}
    Rectangle<float> at(float x,float y,float w,float h) const {
        const float sx=getWidth()/coordinateWidth,sy=getHeight()/coordinateHeight;
        return {x*sx,y*sy,w*sx,h*sy};
    }
    void place(juce::Component& c,float x,float y,float w,float h){
        auto b=at(x,y,w,h).toNearestInt();c.setBounds(b);
    }
    float font(float n) const {return std::max(8.f,n*getWidth()/coordinateWidth);}
protected:
    float coordinateWidth=1000,coordinateHeight=500;
private:
    float ratio;
};
}
