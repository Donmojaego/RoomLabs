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
inline void aboutWindow(const juce::String& name) {
    class About final : public juce::Component {
    public:
        explicit About(juce::String product):title(std::move(product)){setSize(360,220);}
        void paint(Graphics& g)override{
            g.fillAll(Colour(0xff141820));
            logo(g,Rectangle<float>(65,16,230,141));
            write(g,title,{15,167,330,32},20,Colour(0xfff8efff));
        }
    private:
        juce::String title;
    };
    juce::DialogWindow::LaunchOptions launch;
    launch.content.setOwned(new About(name+" 0.1.0"));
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
