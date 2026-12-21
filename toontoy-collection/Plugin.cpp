#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_dsp/juce_dsp.h>
#include "BinaryData.h"
#include "Devices.h"
#include "RLLicense.h"
#include "../common/brand/RoomLabsBadge.h"
#include <complex>

namespace {
using namespace toon;
using juce::Colour;
using juce::Graphics;
using juce::Rectangle;
constexpr bool spectral=product==Type::parametric||product==Type::spectrum||product==Type::mastering;
constexpr bool multi=product==Type::spectrum||product==Type::mastering;
constexpr bool analog=product==Type::bus||product==Type::tube||product==Type::optical;
constexpr bool heads=product==Type::headshot;
constexpr bool panelSwitch=product==Type::optical||product==Type::preamp||product==Type::tube;
constexpr bool srl=product==Type::strip||product==Type::console||product==Type::bus;
constexpr bool paged=product==Type::parametric||product==Type::mastering;
constexpr std::array modeNames{"Tube","British","Tape","Extreme"};
constexpr std::array multiModes{"Comp","Exp","EQ","Sat"};
constexpr std::array<std::array<const char*,4>,4> binaryModes{{
    {"MIC","LINE"},{"Compress","Limit"},{"Manual","Fixed"},{"Manual","Auto"}
}};
constexpr int fftOrder=11, fftSize=1<<fftOrder;

int indexOf(std::string_view id) {
    for(size_t i=0;i<parameters.size();++i) if(id==parameters[i].id)return static_cast<int>(i);
    return -1;
}
struct Position {const char* id;float x,y,radius;};
constexpr auto positions(){
    if constexpr(product==Type::preamp)return std::array<Position,8>{
        Position{"input",207.f/817,237.f/833,78.f/817},
        {"band_gain_3",584.f/817,208.f/833,39.f/817},
        {"band_gain_1",488.f/817,365.f/833,43.f/817},{"f1",672.f/817,365.f/833,43.f/817},
        {"band_gain_0",584.f/817,531.f/833,43.f/817},{"highpass",584.f/817,697.f/833,43.f/817},
        {"drive",207.f/817,568.f/833,35.f/817},{"output",207.f/817,701.f/833,35.f/817}};
    else if constexpr(product==Type::strip)return std::array<Position,10>{Position{"highpass",.137f,.272f,.048f},{"lowpass",.137f,.461f,.048f},
        {"ratio",.127f,.699f,.044f},{"threshold",.258f,.721f,.044f},{"attack",.127f,.869f,.045f},
        {"release",.257f,.869f,.045f},{"band_gain_3",.580f,.250f,.054f},{"band_gain_2",.580f,.448f,.054f},
        {"band_gain_1",.580f,.641f,.054f},{"band_gain_0",.580f,.836f,.054f}};
    else if constexpr(product==Type::console)return std::array<Position,10>{Position{"highpass",.133f,.397f,.048f},{"lowpass",.133f,.786f,.048f},
        {"f0",.317f,.506f,.043f},{"f1",.479f,.506f,.043f},{"f2",.639f,.506f,.043f},{"f3",.799f,.506f,.043f},
        {"band_gain_0",.317f,.784f,.043f},{"band_gain_1",.479f,.784f,.043f},
        {"band_gain_2",.639f,.784f,.043f},{"band_gain_3",.799f,.784f,.043f}};
    else if constexpr(product==Type::bus)return std::array<Position,7>{Position{"threshold",.210f,.477f,.056f},{"output",.811f,.477f,.056f},
        {"attack",.210f,.683f,.056f},{"release",.811f,.683f,.056f},
        {"ratio",.210f,.888f,.056f},{"mix",.577f,.888f,.056f},{"sidechain",.811f,.888f,.056f}};
    else if constexpr(product==Type::optical)return std::array<Position,2>{
        Position{"threshold",.20f,.704f,.108f},{"output",.804f,.704f,.108f}};
    else if constexpr(product==Type::tube)return std::array<Position,5>{
        Position{"output",.192f,.397f,.053f},{"ratio",.378f,.397f,.053f},{"threshold",.564f,.397f,.053f},
        {"attack",.192f,.756f,.053f},{"release",.378f,.756f,.053f}};
    else if constexpr(heads)return std::array<Position,4>{
        Position{"drive",.233f,.766f,.065f},{"tone",.384f,.766f,.056f},
        {"mix",.535f,.766f,.056f},{"output",.686f,.766f,.058f}};
    else return std::array<Position,0>{};
}
constexpr auto mounted=positions();

juce::String shownValue(const Parameter& p,float value) {
    if(std::string_view(p.id)=="mode"){
        const auto i=static_cast<int>(value);
        if constexpr(heads)return modeNames[static_cast<size_t>(i)];
        if constexpr(multi)return multiModes[static_cast<size_t>(i)];
        constexpr int row=product==Type::preamp?0:product==Type::optical?1:product==Type::tube?2:3;
        return binaryModes[static_cast<size_t>(row)][static_cast<size_t>(i)];
    }
    if(p.maximum==1&&p.interval==1)return value>.5f?"ON":"OFF";
    return juce::String(value,p.interval>=1?0:1)+(p.unit[0]==0?"":" ")+p.unit;
}

juce::AudioProcessorValueTreeState::ParameterLayout layout() {
    juce::AudioProcessorValueTreeState::ParameterLayout result;
    for(const auto& p:parameters){
        const auto id=std::string_view(p.id);
        const auto name=juce::String::fromUTF8(p.name);
        if(id=="mode"){
            juce::StringArray choices;
            for(int i=0;i<=static_cast<int>(p.maximum);++i)choices.add(shownValue(p,static_cast<float>(i)));
            result.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{p.id,1},name,
                       choices,static_cast<int>(p.initial)));
            continue;
        }
        if(p.minimum==0&&p.maximum==1&&p.interval==1){
            result.add(std::make_unique<juce::AudioParameterBool>(juce::ParameterID{p.id,1},name,p.initial>.5f));
            continue;
        }
        juce::NormalisableRange<float> range{p.minimum,p.maximum,p.interval};
        if(p.logarithmic)range.setSkewForCentre(std::sqrt(p.minimum*p.maximum));
        result.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{p.id,1},name,range,p.initial,
                       juce::AudioParameterFloatAttributes{}.withLabel(p.unit)));
    }
    result.add(std::make_unique<juce::AudioParameterBool>(juce::ParameterID{"bypass",1},"Bypass",false));
    return result;
}

class Processor final : public juce::AudioProcessor {
public:
    Processor():AudioProcessor(BusesProperties().withInput("Input",juce::AudioChannelSet::stereo(),true)
                                               .withOutput("Output",juce::AudioChannelSet::stereo(),true)),
                state(*this,nullptr,"RoomLabsToonToy",layout()) {
        for(size_t i=0;i<values.size();++i)values[i]=state.getRawParameterValue(parameters[i].id);
        bypass=state.getRawParameterValue("bypass");
    }
    const juce::String getName() const override {return JucePlugin_Name;}
    double getTailLengthSeconds() const override {return 0;}
    bool acceptsMidi() const override {return false;}
    bool producesMidi() const override {return false;}
    bool isMidiEffect() const override {return false;}
    bool hasEditor() const override {return true;}
    juce::AudioProcessorEditor* createEditor() override;
    int getNumPrograms() override {return 1;}
    int getCurrentProgram() override {return 0;}
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override {return "Current";}
    void changeProgramName(int,const juce::String&) override {}
    bool isBusesLayoutSupported(const BusesLayout& bus) const override {
        const auto out=bus.getMainOutputChannelSet();
        return out==bus.getMainInputChannelSet()&&(out==juce::AudioChannelSet::mono()||out==juce::AudioChannelSet::stereo());
    }
    void prepareToPlay(double rate,int) override {
        engine.prepare(static_cast<float>(rate));peak.store(0);reduction.store(0);
        if constexpr(product==Type::mastering)setLatencySamples(Engine::masteringLatency(static_cast<float>(rate)));
    }
    void releaseResources() override {}
    void reset() override {engine.prepare(static_cast<float>(std::max(8000.0,getSampleRate())));}
    juce::AudioProcessorParameter* getBypassParameter() const override {return state.getParameter("bypass");}
    void processBlock(juce::AudioBuffer<float>& audio,juce::MidiBuffer&) override {process(audio,false);}
    void processBlockBypassed(juce::AudioBuffer<float>& audio,juce::MidiBuffer&) override {process(audio,true);}
    void getStateInformation(juce::MemoryBlock& block) override {
        auto tree=state.copyState();
        tree.setProperty("skin",skin.load(),nullptr);
        if(auto xml=tree.createXml())copyXmlToBinary(*xml,block);
    }
    void setStateInformation(const void* bytes,int size) override {
        if(auto xml=getXmlFromBinary(bytes,size);xml&&xml->hasTagName(state.state.getType())){
            auto tree=juce::ValueTree::fromXml(*xml);
            skin.store(juce::jlimit(0,1,static_cast<int>(tree.getProperty("skin",0))));
            state.replaceState(tree);
        }
    }
    float read(int index) const {return values[static_cast<size_t>(index)]->load(std::memory_order_relaxed);}
    Values snapshot() const {
        Values result;
        for(size_t i=0;i<result.size();++i)result[i]=read(static_cast<int>(i));
        return result;
    }
    void set(int index,float value) {
        if(index<0)return;
        auto* parameter=state.getParameter(parameters[static_cast<size_t>(index)].id);
        parameter->beginChangeGesture();
        parameter->setValueNotifyingHost(parameter->convertTo0to1(value));
        parameter->endChangeGesture();
    }
    void setDefault() {
        for(size_t i=0;i<parameters.size();++i)set(static_cast<int>(i),parameters[i].initial);
    }
    juce::AudioProcessorValueTreeState state;
    rl::License license;
    std::atomic<float> peak{},reduction{};
    std::array<std::atomic<float>,2> inputPeaks{},outputPeaks{};
    std::atomic<int> skin{};
    std::atomic<bool> displayOpen{};
    juce::AbstractFifo fifo{fftSize*4};
    std::array<float,fftSize*4> capture{};

private:
    void process(juce::AudioBuffer<float>& audio,bool hostBypass) {
        juce::ScopedNoDenormals noDenormals;
        const int channels=audio.getNumChannels(),count=audio.getNumSamples();
        if(channels<1||count==0)return;
        std::array<float,2> input{};
        if constexpr(heads)for(int ch=0;ch<2;++ch)input[ch]=audio.getMagnitude(std::min(ch,channels-1),0,count);
        const bool active=!hostBypass&&bypass->load(std::memory_order_relaxed)<.5f&&license.allowed();
        const auto meters=(active||product==Type::mastering)?engine.process(product,audio.getArrayOfWritePointers(),channels,count,configure(snapshot()),!active):
                                  Readings{audio.getMagnitude(0,count),0};
        const float decay=std::exp(-count/static_cast<float>(std::max(1.0,getSampleRate()*.22)));
        peak.store(std::max(meters.peak,peak.load(std::memory_order_relaxed)*decay),std::memory_order_relaxed);
        reduction.store(std::max(meters.reduction,reduction.load(std::memory_order_relaxed)*decay),std::memory_order_relaxed);
        if constexpr(heads)for(int ch=0;ch<2;++ch){
            inputPeaks[ch].store(std::max(input[ch],inputPeaks[ch].load(std::memory_order_relaxed)*decay));
            const float output=audio.getMagnitude(std::min(ch,channels-1),0,count);
            outputPeaks[ch].store(std::max(output,outputPeaks[ch].load(std::memory_order_relaxed)*decay));
        }
        if constexpr(spectral)if(displayOpen.load(std::memory_order_relaxed)){
            auto write=fifo.write(count);
            const auto* l=audio.getReadPointer(0);
            const auto* r=audio.getReadPointer(channels-1);
            for(int i=0;i<write.blockSize1;++i)capture[static_cast<size_t>(i+write.startIndex1)]=(l[i]+r[i])*.5f;
            for(int i=0;i<write.blockSize2;++i){
                const int source=i+write.blockSize1;
                capture[static_cast<size_t>(i+write.startIndex2)]=(l[source]+r[source])*.5f;
            }
        }
    }
    Engine engine;
    std::array<std::atomic<float>*,parameters.size()> values{};
    std::atomic<float>* bypass=nullptr;
};

class Knobs final : public juce::LookAndFeel_V4 {
public:
    Colour ink{0xffe6b369};
    std::array<juce::Image,4> caps;
    std::array<juce::Image,parameters.size()> preampCaps;
    void drawRotarySlider(Graphics& g,int x,int y,int w,int h,float pos,float lo,float hi,juce::Slider& slider) override {
        const auto box=Rectangle<float>(float(x),float(y),float(w),float(h)).withSizeKeepingCentre(
            float(std::min(w,h)),float(std::min(w,h))).reduced(3);
        const auto center=box.getCentre();
        const float radius=box.getWidth()*.48f;
        const auto cap=box.reduced(radius*.22f);
        const float angle=juce::jmap(pos,lo,hi);
        if constexpr(srl){
            const auto size=static_cast<size_t>(slider.getComponentID().getIntValue());
            const auto id=std::string_view(parameters[size].id);
            Colour finish(0xff9d9485);
            const char band=id.starts_with("band_gain_")||id.starts_with("f")?id.back():' ';
            if constexpr(product==Type::console){
                if(band=='0')finish=Colour(0xff1477ac);
                if(band=='1'||band=='2')finish=Colour(0xff198456);
                if(band=='3')finish=Colour(0xffa11d62);
            }
            if constexpr(product==Type::strip){
                if(band=='0'||band=='1')finish=Colour(0xff1279ad);
                if(band=='2')finish=Colour(0xff198456);
                if(band=='3')finish=Colour(0xffb8271d);
            }
            // Cover the baked cap while keeping the original chassis engravings.
            const auto disk=box.reduced(box.getWidth()*.045f);
            g.setColour(Colour(0xff171413));g.fillEllipse(box.expanded(1.0f));
            g.setGradientFill(juce::ColourGradient(finish.brighter(.52f),disk.getTopLeft(),
                                                   finish.darker(.70f),disk.getBottomRight(),false));
            g.fillEllipse(disk);
            g.setColour(finish.brighter(.8f));g.drawEllipse(disk,1.1f);
            const juce::Point<float> axis(std::sin(angle),-std::cos(angle));
            g.setColour(Colour(0xfff9eee1));g.drawLine({center+axis*radius*.39f,center+axis*radius*.82f},1.6f);
            return;
        }
        if constexpr(product==Type::preamp){
            const auto id=static_cast<size_t>(slider.getComponentID().getIntValue());
            const auto& image=preampCaps[id];
            if(image.isValid()){
                const std::string_view parameter=parameters[id].id;
                const float neutral=(parameter=="highpass"||parameter=="drive"||parameter=="output")?.48f:0.f;
                g.setImageResamplingQuality(Graphics::highResamplingQuality);
                g.drawImageTransformed(image,juce::AffineTransform::translation(-image.getWidth()*.5f,-image.getHeight()*.5f)
                    .scaled(box.getWidth()/image.getWidth(),box.getHeight()/image.getHeight())
                    .rotated(angle-2*pi-neutral).translated(center.x,center.y));
                return;
            }
        }
        if constexpr(heads) {
            const int id=slider.getComponentID().getIntValue();
            if(id>=0&&id<4&&caps[static_cast<size_t>(id)].isValid()){
                // DRIVE et OUTPUT : même capot neutre que TONE et MIX ; le rouge n'apparaît que quand on monte
                const auto& image=(id==0||id==3)&&caps[1].isValid()?caps[1]:caps[static_cast<size_t>(id)];
                if(id==0||id==3){
                    const float from=id==0?0.f:std::clamp((float)slider.valueToProportionOfLength(0.0),0.f,1.f);
                    const float amt=std::clamp((pos-from)/std::max(.05f,1.f-from),0.f,1.f);
                    if(amt>.001f){
                        const Graphics::ScopedSaveState s0(g);
                        const float a0=juce::jmap(from,lo,hi),rr=box.getWidth()*.405f;
                        juce::Path glow;glow.addCentredArc(center.x,center.y,rr,rr,0,a0,angle,true);
                        g.drawImage(image,box,juce::RectanglePlacement::stretchToFit);
                        g.setColour(Colour(0xffff2a1a).withAlpha(.18f+.22f*amt));g.strokePath(glow,juce::PathStrokeType(box.getWidth()*.11f,juce::PathStrokeType::curved,juce::PathStrokeType::rounded));
                        g.setColour(Colour(0xffff3b22).withAlpha(.55f+.4f*amt));g.strokePath(glow,juce::PathStrokeType(box.getWidth()*.045f,juce::PathStrokeType::curved,juce::PathStrokeType::rounded));
                        g.setColour(Colour(0xffffd2c4).withAlpha(.5f*amt));g.strokePath(glow,juce::PathStrokeType(box.getWidth()*.012f));
                        juce::Path disk;disk.addEllipse(box.reduced(box.getWidth()*.22f));
                        g.reduceClipRegion(disk);
                        g.drawImageTransformed(image,juce::AffineTransform::translation(-image.getWidth()*.5f,-image.getHeight()*.5f)
                            .scaled(box.getWidth()/image.getWidth(),box.getHeight()/image.getHeight())
                            .rotated(angle-2*pi).translated(center.x,center.y));
                        return;
                    }
                }
                g.drawImage(image,box,juce::RectanglePlacement::stretchToFit);
                juce::Path disk;
                disk.addEllipse(box.reduced(box.getWidth()*.22f));
                const Graphics::ScopedSaveState save(g);g.reduceClipRegion(disk);
                g.drawImageTransformed(image,juce::AffineTransform::translation(-image.getWidth()*.5f,-image.getHeight()*.5f)
                    .scaled(box.getWidth()/image.getWidth(),box.getHeight()/image.getHeight())
                    .rotated(angle-2*pi).translated(center.x,center.y));
                return;
            }
        }
        juce::Path arc;
        arc.addCentredArc(center.x,center.y,radius,radius,0,lo,hi,true);
        g.setColour(Colour(0xff171619));g.strokePath(arc,juce::PathStrokeType(3.2f));
        arc.clear();arc.addCentredArc(center.x,center.y,radius,radius,0,lo,angle,true);
        g.setColour(ink);g.strokePath(arc,juce::PathStrokeType(2));
        g.setColour(Colour(0xff08090a));g.fillEllipse(cap.expanded(1));
        g.setGradientFill(juce::ColourGradient(Colour(0xffe7e0d4),cap.getTopLeft(),
                                               Colour(0xff313137),cap.getBottomRight(),false));
        g.fillEllipse(cap);
        g.setColour(Colour(0xff272425));
        const juce::Point<float> axis(std::sin(angle),-std::cos(angle));
        g.drawLine({center+axis*radius*.38f,center+axis*radius*.75f},2.4f);
    }
};

// boutons de Headshot : métal sombre en relief, texte gras ; actif = rouge éclairé ; bypass = voyant rouge
class HeadLook final : public juce::LookAndFeel_V4 {
public:
    static void metal(Graphics& g,Rectangle<float> b,bool on,bool hover,bool down){
        const float r=b.getHeight()*.22f;
        g.setColour(Colour(0xaa000000));g.fillRoundedRectangle(b.translated(0,2),r);                       // ombre portée
        juce::ColourGradient body=on?juce::ColourGradient(Colour(0xffe8392e),0,b.getY(),Colour(0xff8e0f0c),0,b.getBottom(),false)
                                    :juce::ColourGradient(Colour(0xff4a4d52),0,b.getY(),Colour(0xff1b1c1f),0,b.getBottom(),false);
        if(down)body.multiplyOpacity(.85f);
        g.setGradientFill(body);g.fillRoundedRectangle(b,r);
        if(on){g.setColour(Colour(0x55ff3b2a));g.drawRoundedRectangle(b.expanded(1.5f),r+1.5f,3);}           // lueur
        g.setColour(Colour(on?0x66ffd7cf:0x40ffffff));g.drawLine(b.getX()+r,b.getY()+1.2f,b.getRight()-r,b.getY()+1.2f,1.2f);   // reflet haut
        g.setColour(Colour(0xff0a0a0b));g.drawRoundedRectangle(b,r,1.2f);                                    // bord
        if(hover&&!on){g.setColour(Colour(0x14ffffff));g.fillRoundedRectangle(b.reduced(1),r);}
    }
    void drawButtonBackground(Graphics& g,juce::Button& b,const Colour&,bool hover,bool down) override {
        metal(g,b.getLocalBounds().toFloat().reduced(1.5f,2.5f),b.getToggleState(),hover,down);
    }
    juce::Font getTextButtonFont(juce::TextButton&,int h) override { return juce::Font(juce::FontOptions(std::max(12.0f,h*.46f),juce::Font::bold)); }
    void drawToggleButton(Graphics& g,juce::ToggleButton& b,bool hover,bool down) override {
        const auto r=b.getLocalBounds().toFloat().reduced(1.5f,2.5f);
        metal(g,r,false,hover,down);
        const float d=r.getHeight()*.42f;const auto led=Rectangle<float>(d,d).withCentre({r.getX()+r.getHeight()*.55f,r.getCentreY()});
        g.setColour(b.getToggleState()?Colour(0xffff3020):Colour(0xff3a0d0b));g.fillEllipse(led);
        if(b.getToggleState()){g.setColour(Colour(0x66ff3020));g.fillEllipse(led.expanded(d*.45f));}
        g.setColour(Colour(0xff050505));g.drawEllipse(led,1);
        g.setColour(Colour(0xffeee8e0));g.setFont(juce::Font(juce::FontOptions(12.0f,juce::Font::bold)));
        g.drawFittedText(b.getButtonText().toUpperCase(),r.withTrimmedLeft(r.getHeight()*.95f).toNearestInt(),juce::Justification::centred,1);
    }
};

class FaceKey final : public juce::TextButton {
public:
    using juce::TextButton::TextButton;
    juce::Image released, engaged;
    void paintButton(Graphics& g,bool hovered,bool pressed) override {
        const auto& image=getToggleState()||pressed?engaged:released;
        if(!image.isValid()){juce::TextButton::paintButton(g,hovered,pressed);return;}
        g.setImageResamplingQuality(Graphics::highResamplingQuality);
        g.drawImage(image,getLocalBounds().toFloat(),juce::RectanglePlacement::stretchToFit);
        if(hasKeyboardFocus(true)){
            g.setColour(Colour(0xffffdf93));
            g.drawRoundedRectangle(getLocalBounds().toFloat().reduced(1),4,1);
        }
    }
};

class Editor final : public juce::AudioProcessorEditor, private juce::Timer {
public:
    using Attachment=juce::AudioProcessorValueTreeState::SliderAttachment;
    explicit Editor(Processor& processor):AudioProcessorEditor(processor),p(processor) {
        plate[0]=load("panel_a.png");
        plate[1]=load("panel_b.png");
        plate[2]=load("panel_c.png");
        plate[3]=load("panel_d.png");
        if constexpr(product==Type::preamp){
            constexpr const char* names[]{"gain_red.png","hpf_gray.png",nullptr,"lf_blue.png",
                "mf_green.png","hf_red.png","mf_green.png","hpf_gray.png","hpf_gray.png"};
            for(size_t i=0;i<parameters.size();++i)
                if(names[i]!=nullptr)knobs.preampCaps[i]=load(names[i]);
            auto loadKey=[](FaceKey& key,const char* off,const char* on){key.released=load(off);key.engaged=load(on);};
            loadKey(switches[0],"key_mic_off.png","key_mic_on.png");
            loadKey(switches[1],"key_line_off.png","key_line_on.png");
            loadKey(faceBypass,"key_bypass_off.png","key_bypass_on.png");
            loadKey(reset,"key_reset_off.png","key_reset_on.png");
            faceBypass.setButtonText("Bypass");
            faceBypass.setClickingTogglesState(true);
            reset.setButtonText("Reset");
            setOpaque(true);
        }

        if constexpr(heads){
            constexpr const char* headFiles[]{"tube_head.png","british_head.png","tape_head.png","extreme_head.png"};
            constexpr const char* bodyFiles[]{"tube_body.png","british_body.png","tape_body.png","extreme_body.png"};
            constexpr const char* capFiles[]{"drive_cap.png","tone_cap.png","mix_cap.png","output_cap.png"};
            for(size_t i=0;i<4;++i){
                headFrames[i]=load(headFiles[i]);bodyFrames[i]=load(bodyFiles[i]);knobs.caps[i]=load(capFiles[i]);
            }
            scenery[0]=load("tube_scene.png");scenery[2]=load("tape_scene.png");
        }
        if constexpr(panelSwitch){
            constexpr int row=product==Type::preamp?0:product==Type::optical?1:2;
            for(size_t i=0;i<switches.size();++i){
                switches[i].setButtonText(binaryModes[row][i]);
                switches[i].onClick=[this,i]{p.set(indexOf("mode"),static_cast<float>(i));timerCallback();};
                addAndMakeVisible(switches[i]);
            }
        }
        for(size_t i=0;i<parameters.size();++i) {
            auto& control=controls[i];const auto& parameter=parameters[i];
            control.setName(juce::String::fromUTF8(parameter.name));
            control.setComponentID(juce::String(static_cast<int>(i)));
            control.setTitle(control.getName());
            control.setTooltip(control.getName());
            control.setSliderStyle(juce::Slider::RotaryVerticalDrag);
            control.setTextBoxStyle(juce::Slider::NoTextBox,false,0,0);
            control.setPopupDisplayEnabled(true,true,this);
            control.setLookAndFeel(&knobs);
            addChildComponent(control);
            links[i]=std::make_unique<Attachment>(p.state,parameter.id,control);
            control.setDoubleClickReturnValue(true,parameter.initial);
            control.onValueChange=[this]{repaint();};
        }
        auto& bypassControl=product==Type::preamp?static_cast<juce::Button&>(faceBypass):static_cast<juce::Button&>(bypass);
        addAndMakeVisible(bypassControl);
        bypassLink=std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(p.state,"bypass",bypassControl);
        if constexpr(product==Type::strip||product==Type::console){
            mountSrlSwitch(srlEq,"EQ IN","eq",srlEqLink);
            if constexpr(product==Type::strip)
                mountSrlSwitch(srlDynamics,"COMP","dynamics",srlDynamicsLink);
        }
        addAndMakeVisible(reset);
        reset.onClick=[this]{p.setDefault();};
        addChildComponent(license);
        license.setVisible(RL_LICENSING!=0);license.onClick=[this]{p.license.showPanel(*this);};p.license.start();
        if constexpr(product==Type::spectrum){
            bank.addItem("Clean Studio",1);bank.addItem("Platinum Luxury",2);
            bank.setSelectedId(p.skin.load()+1,juce::dontSendNotification);
            bank.onChange=[this]{p.skin.store(bank.getSelectedId()-1);};
            addAndMakeVisible(bank);
        }
        if constexpr(heads){
            for(auto* c:std::array<juce::Button*,3>{&bypass,&reset,&license})c->setLookAndFeel(&headLook);
            reset.setButtonText(juce::String::fromUTF8("DÉFAUT"));license.setButtonText("LICENCE");
            for(size_t i=0;i<modeNames.size();++i){
                headModes[i].setLookAndFeel(&headLook);
                headModes[i].setButtonText(modeNames[i]);
                headModes[i].onClick=[this,i]{p.set(indexOf("mode"),static_cast<float>(i));timerCallback();};
                addAndMakeVisible(headModes[i]);
            }
        }
        if constexpr(paged){
            for(size_t i=0;i<tabs.size();++i){
                tabs[i].setButtonText(i==6?"Global":"B"+juce::String(static_cast<int>(i+1)));
                tabs[i].onClick=[this,i]{selected=static_cast<int>(i);resized();repaint();};
                addAndMakeVisible(tabs[i]);
            }
            selected=6;
        }
        if constexpr(spectral){
            addAndMakeVisible(analyzer);
            analyzer.setToggleState(true,juce::dontSendNotification);
            analyzer.onClick=[this]{p.displayOpen.store(analyzer.getToggleState());};
            p.displayOpen.store(true);
            if constexpr(product==Type::parametric){
                addAndMakeVisible(compare);addAndMakeVisible(copy);
                compare.onClick=[this]{const auto previous=p.snapshot();if(alt)for(size_t i=0;i<alt->size();++i)p.set(static_cast<int>(i),(*alt)[i]);alt=previous;};
                copy.onClick=[this]{alt=p.snapshot();};
            }
        }
        setResizable(true,true);setResizeLimits(540,heads?390:480,1120,900);
        const int height=heads?480:product==Type::mastering?790:product==Type::spectrum?720:
                         product==Type::strip||product==Type::bus?655:595;
        if constexpr(product==Type::preamp){
            const auto area=juce::Desktop::getInstance().getDisplays().getPrimaryDisplay();
            const int heightLimit=area?juce::jlimit(450,900,area->userArea.getHeight()-100):900;
            const int widthLimit=area?juce::jlimit(440,900,area->userArea.getWidth()-32):900;
            getConstrainer()->setFixedAspectRatio(817.0/833.0);
            setResizeLimits(440,448,widthLimit,heightLimit);
            const int initial=std::min({760,heightLimit,int(widthLimit*833.0/817)});
            setSize(juce::roundToInt(initial*817.0/833),initial);
            updatePreampTimer();
        }else if constexpr(heads){
            // design 17/12 : la façade occupe toute la fenêtre, comme la maquette (ratio de la planche ~1,93)
            getConstrainer()->setFixedAspectRatio(602.0/312.0);
            setResizeLimits(560,290,1500,777);
            int w=780;
            if(auto* d=juce::Desktop::getInstance().getDisplays().getPrimaryDisplay())
                w=juce::jlimit(560,1500,int(std::sqrt(.45*d->userArea.getWidth()*d->userArea.getHeight()*602.0/312.0)));
            setSize(std::min(w,900),juce::roundToInt(std::min(w,900)*312.0/602));
            timerCallback();startTimerHz(30);
        }else{
            setSize(730,height);
            timerCallback();startTimerHz(30);
        }
    }
    ~Editor() override {
        stopTimer();p.displayOpen.store(false);p.license.closePanel();
        for(auto& c:controls)c.setLookAndFeel(nullptr);
        for(auto* c:std::array<juce::Button*,3>{&bypass,&reset,&license})c->setLookAndFeel(nullptr);
        for(auto& m:headModes)m.setLookAndFeel(nullptr);
    }
    void resized() override {
        if constexpr(product==Type::preamp){
            art=getLocalBounds().toFloat();
            for(size_t i=0;i<parameters.size();++i)
                controls[i].setVisible(std::string_view(parameters[i].id)!="mode");
            placeMounted();
            return;
        }
        if constexpr(heads){
            art=getLocalBounds().toFloat();
            for(size_t i=0;i<parameters.size();++i)controls[i].setVisible(std::string_view(parameters[i].id)!="mode");
            activeControls.clear();
            for(auto* c:std::array<juce::Button*,4>{&analyzer,&compare,&copy,&license})if(c!=&license)c->setVisible(false);
            placeMounted();
            const auto panel=physicalPanel();
            // petits boutons discrets en bas à gauche, dans le cadre (texte 12 px)
            // sous la marque, en haut à gauche (libre sur les 4 décors ; le titre est à droite sur la guillotine)
            int bx=int(panel.getX()+panel.getWidth()*(scene==1?.09f:.075f));const int by=int(panel.getY()+panel.getHeight()*.175f);
            for(auto* c:std::array<juce::Button*,3>{&bypass,&reset,&license})if(c->isVisible()){c->setBounds(bx,by,72,20);bx+=76;}
            return;
        }
        const int width=getWidth();
        int x=13;
        for(auto* c:std::array<juce::Button*,6>{&bypass,&reset,&license,&analyzer,&compare,&copy}){
            if(c->isVisible()){c->setBounds(x,50,73,24);x+=78;}
        }
        if(bank.isVisible())bank.setBounds(width-172,50,156,24);
        if constexpr(paged)for(size_t i=0;i<tabs.size();++i)tabs[i].setBounds(14+int(i)*69,getHeight()-202,63,24);
        activeControls.clear();
        for(size_t i=0;i<parameters.size();++i){
            const auto id=std::string_view(parameters[i].id);
            bool visible=!(heads||panelSwitch)||id!="mode";
            if constexpr(paged){
            const auto num=id.empty()?' ':id.back();
                const bool perBand=num>='0'&&num<='5'&&id.front()!='x';
                visible=selected==6?!perBand:perBand&&num==static_cast<char>('0'+selected);
            }
            if constexpr(product==Type::strip)if(id=="eq"||id=="dynamics")visible=false;
            if constexpr(product==Type::console)if(id=="eq")visible=false;
            controls[i].setVisible(visible);
            const bool inside=std::any_of(mounted.begin(),mounted.end(),[&](const Position& pos){return id==pos.id;});
            if(visible&&!inside)activeControls.push_back(static_cast<int>(i));
        }
        const int n=static_cast<int>(activeControls.size());
        const int columns=std::min(n,n>9?9:std::min(7,n)),rows=columns>0?(n+columns-1)/columns:0;
        const int rowHeight=76,rack=rows*rowHeight;
        art=Rectangle<float>(15,82,float(width-30),float(getHeight()-114-rack-(paged?26:0)));
        placeMounted();
        if constexpr(product==Type::strip||product==Type::console){
            const auto face=physicalPanel();
            if constexpr(product==Type::strip){
                srlEq.setBounds(relative(face,.429f,.109f,.055f,.065f).toNearestInt());
                srlDynamics.setBounds(relative(face,.209f,.590f,.087f,.067f).toNearestInt());
            }else{
                srlEq.setBounds(relative(face,.897f,.177f,.082f,.139f).toNearestInt());
            }
        }
        if constexpr(paged)for(auto& tab:tabs)tab.setTopLeftPosition(tab.getX(),static_cast<int>(art.getBottom()+3));
        if(n==0)return;
        for(int i=0;i<n;++i){
            const int row=i/columns,column=i%columns,inRow=std::min(columns,n-row*columns);
            const float cell=float(width-24)/inRow;
            auto& control=controls[static_cast<size_t>(activeControls[static_cast<size_t>(i)])];
            const float center=12+cell*(column+.5f);
            control.setBounds(Rectangle<float>(50,50).withCentre({center,float(getHeight()-rack-25+row*rowHeight+35)}).toNearestInt());
        }
    }
    void paint(Graphics& g) override {
        const auto accent=currentAccent();
        g.setGradientFill(juce::ColourGradient(Colour(0xff24262b),0,0,Colour(0xff0c0d0f),
                                               float(getWidth()),float(getHeight()),false));
        g.fillAll();
        const auto display=physicalPanel();
        if(const auto& image=plate[static_cast<size_t>(scene)];image.isValid()){
            g.setImageResamplingQuality(Graphics::highResamplingQuality);
            g.drawImage(image,display,juce::RectanglePlacement::stretchToFit);
        }
        if constexpr(product==Type::preamp){
            for(const auto& pos:mounted){
                const int index=indexOf(pos.id);
                const auto bounds=controls[static_cast<size_t>(index)].getBounds().toFloat();
                const auto value=p.read(index);
                const auto readout=std::string_view(pos.id)=="highpass"&&value<=10
                    ?juce::String("OFF"):shownValue(parameters[static_cast<size_t>(index)],value);
                label(g,readout,
                      bounds.withSizeKeepingCentre(display.getWidth()*.15f,display.getHeight()*.024f).withY(bounds.getBottom()),
                      display.getHeight()*.018f,Colour(0xffefdcc0));
            }
            return;
        }
        if constexpr(heads){
            paintNeedle(g,meterArea(),accent);
            paintHeadshot(g,display,accent);
            return;
        }
        const auto header=Rectangle<float>(16,7,float(getWidth()-32),34);
        label(g,JucePlugin_Name,header,27,Colour(0xfff5e5d4),juce::Justification::centredLeft);
        rl::paintBadge(g,header.withSizeKeepingCentre(header.getWidth(),29),accent,
                       BinaryData::prestige_eprouvette_png,BinaryData::prestige_eprouvette_pngSize);
        if constexpr(srl){
            const auto brand=relative(display,.142f,.018f,.366f,.102f);
            g.setGradientFill(juce::ColourGradient(Colour(0xff363532),brand.getTopLeft(),
                                                   Colour(0xff222321),brand.getBottomRight(),false));
            g.fillRoundedRectangle(brand,3.f);
            rl::paintBadge(g,brand.reduced(5.f,1.f),Colour(0xffeee0c8),
                           BinaryData::prestige_eprouvette_png,BinaryData::prestige_eprouvette_pngSize);
            if constexpr(product==Type::strip){
                const auto title=relative(display,.623f,.003f,.295f,.085f);
                g.setColour(Colour(0xff292a27));g.fillRoundedRectangle(title,3.f);
                label(g,"SRL 7000",title.withHeight(title.getHeight()*.56f),title.getHeight()*.43f,Colour(0xffeee0c8));
                label(g,"CHANNEL STRIP",title.withTrimmedTop(title.getHeight()*.57f),title.getHeight()*.27f,Colour(0xffeee0c8));
            }
        }
        if constexpr(spectral)paintGraph(g,screen(),accent);
        if constexpr(analog||heads)paintNeedle(g,meterArea(),accent);
        if constexpr(heads)paintHeadshot(g,display,accent);
        if constexpr(product==Type::tube) {
            const auto glow=relative(display,.865f,.775f,.125f,.23f);
            const float alpha=std::clamp(p.peak.load(),0.0f,1.0f)*.65f;
            g.setGradientFill(juce::ColourGradient(accent.withAlpha(alpha),glow.getCentre(),accent.withAlpha(0.0f),
                                                   glow.getTopRight(),true));
            g.fillEllipse(glow);
        }
        if constexpr(product==Type::strip||product==Type::console){
            const auto bar=product==Type::strip?relative(display,.772f,.176f,.037f,.500f):
                                                relative(display,.905f,.344f,.066f,.531f);
            paintOutput(g,bar);
        }
        if constexpr(!analog&&!heads&&product!=Type::strip&&product!=Type::console){
            auto bar=art.withY(art.getBottom()-5).withHeight(4).reduced(2,0);
            g.setColour(Colour(0xff34383a));g.fillRect(bar);
            g.setColour(accent);g.fillRect(bar.withWidth(bar.getWidth()*std::clamp((toDb(p.peak.load())+60)/60,0.0f,1.0f)));
        }
        for(int i:activeControls){
            const auto& c=controls[static_cast<size_t>(i)];const auto b=c.getBounds().toFloat();
            const auto& def=parameters[static_cast<size_t>(i)];
            label(g,juce::String::fromUTF8(def.name),b.withSizeKeepingCentre(85,13).withY(b.getY()-10),11,Colour(0xffefded1));
            label(g,shownValue(def,p.read(i)),b.withSizeKeepingCentre(85,13).withY(b.getBottom()-1),11,accent);
        }
        const auto footer=getLocalBounds().removeFromBottom(19).reduced(17,0).toFloat();
        label(g,juce::String("OUT  ")+juce::String(toDb(p.peak.load()),1)+" dBFS",footer,10,accent,juce::Justification::centredLeft);
    }
    void mouseDown(const juce::MouseEvent& e) override {
        if constexpr(product==Type::parametric){
            if(!screen().contains(e.position))return;
            const auto p0=configure(p.snapshot());
            int best=0;float bestDistance=1.0e8f;
            for(size_t i=0;i<p0.bands.size();++i){
                const float distance=node(screen(),p0.bands[i]).getDistanceFrom(e.position);
                if(distance<bestDistance){bestDistance=distance;best=static_cast<int>(i);}
            }
            selected=best;dragBand=best;resized();repaint();
        }
    }
    void mouseDrag(const juce::MouseEvent& e) override {
        if constexpr(product==Type::parametric)if(dragBand>=0){
            const auto r=screen().reduced(26,18);
            const auto x=juce::jlimit(0.0f,1.0f,(e.position.x-r.getX())/r.getWidth());
            const auto y=juce::jlimit(-18.0f,18.0f,(r.getCentreY()-e.position.y)*36/r.getHeight());
            p.set(indexOf("f"+std::to_string(dragBand)),20*std::pow(1000.0f,x));
            p.set(indexOf("band_gain_"+std::to_string(dragBand)),y);
        }
    }
    void mouseUp(const juce::MouseEvent&) override {dragBand=-1;}

private:
    void visibilityChanged() override {if constexpr(product==Type::preamp)updatePreampTimer();}
    void parentHierarchyChanged() override {if constexpr(product==Type::preamp)updatePreampTimer();}
    void updatePreampTimer(){
        if(isShowing())startTimerHz(24);
        else stopTimer();
    }
    static juce::Image load(const char* filename) {
        for(int i=0;i<BinaryData::namedResourceListSize;++i)
            if(std::string_view(BinaryData::originalFilenames[i])==filename){
                int size=0;
                if(auto* bytes=BinaryData::getNamedResource(BinaryData::namedResourceList[i],size))
                    return juce::ImageCache::getFromMemory(bytes,size);
            }
        return {};
    }
    static Rectangle<float> relative(Rectangle<float> r,float x,float y,float w,float h){
        return {r.getX()+x*r.getWidth(),r.getY()+y*r.getHeight(),w*r.getWidth(),h*r.getHeight()};
    }
    static void label(Graphics& g,const juce::String& text,Rectangle<float> r,float size,Colour ink,
                      juce::Justification align=juce::Justification::centred){
        g.setColour(ink);g.setFont(juce::Font(juce::FontOptions(size,juce::Font::bold)));
        g.drawFittedText(text,r.toNearestInt(),align,1);
    }
    Colour currentAccent() const {
        if constexpr(heads)return Colour(scene==3?0xff75c6ff:scene==2?0xffffa546:0xfff46045);
        if constexpr(product==Type::mastering)return Colour(0xff8aff64);
        if constexpr(product==Type::spectrum)return Colour(scene==0?0xff7dd7ff:0xffffcd81);
        if constexpr(product==Type::parametric)return Colour(0xff9bc5ff);
        return Colour(0xffffc984);
    }
    Rectangle<float> physicalPanel() const {
        const auto& selectedPlate=plate[static_cast<size_t>(scene)];
        if(!selectedPlate.isValid())return art;
        const float ratio=float(selectedPlate.getWidth())/selectedPlate.getHeight();
        const float w=std::min(art.getWidth(),art.getHeight()*ratio);
        return Rectangle<float>(w,w/ratio).withCentre(art.getCentre());
    }
    void mountSrlSwitch(FaceKey& key,const char* text,const char* parameter,
                        std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment>& attachment){
        key.setButtonText(text);
        key.setClickingTogglesState(true);
        key.setColour(juce::TextButton::buttonColourId,Colour(0xff41372a));
        key.setColour(juce::TextButton::buttonOnColourId,Colour(0xffbb7c34));
        addAndMakeVisible(key);
        attachment=std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(p.state,parameter,key);
    }
    void placeMounted(){
        const auto panel=physicalPanel();
        for(const auto& pos:mounted){
            const float size=pos.radius*2*panel.getWidth();
            controls[static_cast<size_t>(indexOf(pos.id))].setBounds(Rectangle<float>(size,size)
              .withCentre({panel.getX()+pos.x*panel.getWidth(),panel.getY()+pos.y*panel.getHeight()}).toNearestInt());
        }
        if constexpr(heads){
            constexpr float starts[]{.602f,.619f,.603f,.601f};
            constexpr float origins[]{.784f,.770f,.766f,.777f};
            for(size_t i=0;i<headModes.size();++i){
                auto& button=headModes[i];
                button.setColour(juce::TextButton::buttonColourId,Colour(0xff26292c));
                button.setColour(juce::TextButton::buttonOnColourId,Colour(0xffc4161c));   // actif rouge, comme la maquette
                button.setColour(juce::TextButton::textColourOffId,Colour(0xffe9e4de));
                button.setColour(juce::TextButton::textColourOnId,Colour(0xffffffff));
                button.setButtonText(juce::String(modeNames[i]).toUpperCase());
                button.setBounds(relative(panel,origins[scene],starts[scene]+static_cast<float>(i)*.079f,scene==2?.124f:.115f,.069f).toNearestInt());
                button.setToggleState(static_cast<int>(i)==scene,juce::dontSendNotification);
            }
        }
        if constexpr(product==Type::preamp){
            reset.setBounds(relative(panel,220.f/817,423.f/833,112.f/817,66.f/833).toNearestInt());
            faceBypass.setBounds(relative(panel,82.f/817,423.f/833,112.f/817,66.f/833).toNearestInt());
            license.setBounds(relative(panel,422.f/817,757.f/833,80.f/817,38.f/833).toNearestInt());
        }
        if constexpr(panelSwitch){
            const int mode=static_cast<int>(p.read(indexOf("mode")));
            for(size_t i=0;i<switches.size();++i){
                const float f=static_cast<float>(i);
                const auto box=product==Type::preamp?relative(panel,(82.f+138.f*f)/817,343.f/833,112.f/817,66.f/833):
                   product==Type::optical?relative(panel,.341f+f*.151f,.790f,.15f,.082f):
                                         relative(panel,.522f+f*.100f,.746f,.095f,.135f);
                switches[i].setBounds(box.toNearestInt());
                switches[i].setToggleState(static_cast<int>(i)==mode,juce::dontSendNotification);
                switches[i].setColour(juce::TextButton::buttonOnColourId,currentAccent().darker(.6f));
            }
        }
    }
    Rectangle<float> screen() const {
        const auto panel=physicalPanel();
        if constexpr(product==Type::parametric)return relative(panel,.032f,.145f,.922f,.74f);
        if constexpr(product==Type::mastering)return relative(panel,.155f,.172f,.745f,.225f);
        return relative(panel,.182f,.201f,.665f,.372f);
    }
    Rectangle<float> meterArea() const {
        const auto r=physicalPanel();
        if constexpr(heads){
            const float y=scene>=2?.300f:.288f;
            return relative(r,scene==1||scene==2?.635f:.685f,y,.181f,.172f);
        }
        if constexpr(product==Type::tube)return relative(r,.715f,.18f,.209f,.30f);
        if constexpr(product==Type::bus)return relative(r,.23f,.13f,.54f,.24f);
        return relative(r,.235f,.16f,.53f,.316f);
    }
    static float freqX(Rectangle<float> r,float f){
        return r.getX()+std::log(std::max(20.0f,f)/20)/std::log(1000.0f)*r.getWidth();
    }
    static juce::Point<float> node(Rectangle<float> r,const Band& b) {
        r=r.reduced(26,18);
        return {freqX(r,b.frequency),r.getCentreY()-b.gain*r.getHeight()/36};
    }
    void paintGraph(Graphics& g,Rectangle<float> box,Colour accent){
        const auto chart=box.reduced(26,18);
        g.setColour(Colour(0xff0c151c));g.fillRoundedRectangle(box,8);
        g.setColour(accent.withAlpha(.6f));g.drawRoundedRectangle(box,8,1.2f);
        for(float f:{20,50,100,200,500,1000,2000,5000,10000,20000}){
            const auto x=freqX(chart,f);
            g.setColour(Colour(0xff293a42));g.drawVerticalLine(static_cast<int>(x),chart.getY(),chart.getBottom());
            label(g,f>=1000?juce::String(f/1000,0)+"k":juce::String(f,0),{x-13,chart.getBottom()+3,26,12},9,accent);
        }
        for(int j=-18;j<=18;j+=6){
            const auto y=chart.getCentreY()-j*chart.getHeight()/36;
            g.setColour(Colour(0xff30434a));g.drawHorizontalLine(static_cast<int>(y),chart.getX(),chart.getRight());
            label(g,juce::String(j),{box.getX()+2,y-5,20,10},9,accent);
        }
        if(analyzer.getToggleState()){
            juce::Path plot;
            const float sr=static_cast<float>(std::max(8000.0,p.getSampleRate()));
            for(int i=0;i<=180;++i){
                const float t=i/180.0f;
                const float f=20*std::pow(1000.0f,t);
                const int bin=std::clamp(static_cast<int>(f*fftSize/sr+.5f),0,fftSize/2-1);
                const float d=std::clamp((toDb(spectrum[static_cast<size_t>(bin)])+78)/78,0.0f,1.0f);
                const float x=chart.getX()+t*chart.getWidth(),y=chart.getBottom()-d*chart.getHeight();
                if(i==0)plot.startNewSubPath(x,y);else plot.lineTo(x,y);
            }
            g.setColour(accent.withAlpha(.55f));g.strokePath(plot,juce::PathStrokeType(1.25f));
        }
        const auto p0=configure(p.snapshot());
        constexpr std::array<unsigned,6> colors{0xff63c2fd,0xff85e9ad,0xffdfd678,0xfff49e72,0xffec94dd,0xffa5a6fd};
        if constexpr(multi){
            for(size_t i=0;i<5;++i){
                const auto x=freqX(chart,p0.crossover[i]);
                g.setColour(Colour(colors[i]).withAlpha(.68f));g.drawVerticalLine(static_cast<int>(x),chart.getY(),chart.getBottom());
            }
            for(size_t i=0;i<6;++i) {
                const float left=i==0?20:p0.crossover[i-1],right=i==5?20000:p0.crossover[i];
                const float x=freqX(chart,left),end=freqX(chart,right),y=chart.getCentreY()-p0.bands[i].gain*chart.getHeight()/36;
                g.setColour(Colour(colors[i]));g.drawLine(x,y,end,y,2);
                label(g,"B"+juce::String(static_cast<int>(i+1)),{x,chart.getY(),std::max(1.0f,end-x),16},10,Colour(colors[i]));
            }
        }else{
            const float sr=static_cast<float>(std::max(44100.0,p.getSampleRate()));
            std::array<Coeff,8> parts{};
            if(p0.eq)for(size_t i=0;i<6;++i){
                const auto& band=p0.bands[i];
                parts[i]=makeFilter(Filter::peak,sr,band.frequency,band.q,band.gain);
            }
            if(p0.highpass>10)parts[6]=makeFilter(Filter::highpass,sr,p0.highpass,.707f);
            if(p0.lowpass<21000)parts[7]=makeFilter(Filter::lowpass,sr,p0.lowpass,.707f);
            juce::Path curvePath;
            for(int i=0;i<=200;++i){
                const float t=i/200.0f;
                const auto z=std::polar(1.0f,-2*pi*20*std::pow(1000.0f,t)/sr);
                float d=0;
                for(const auto& c:parts)d+=toDb(std::abs((c.b0+c.b1*z+c.b2*z*z)/(1.0f+c.a1*z+c.a2*z*z)));
                const auto x=chart.getX()+t*chart.getWidth(),y=chart.getCentreY()-std::clamp(d,-18.0f,18.0f)*chart.getHeight()/36;
                if(i==0)curvePath.startNewSubPath(x,y);else curvePath.lineTo(x,y);
            }
            g.setColour(Colour(0xfff9eee1));g.strokePath(curvePath,juce::PathStrokeType(1.6f));
            for(size_t i=0;i<6;++i){
                const auto dot=node(box,p0.bands[i]);
                const float radius=static_cast<int>(i)==selected?7:4.5f;
                g.setColour(Colour(colors[i]));g.fillEllipse(Rectangle<float>(radius*2,radius*2).withCentre(dot));
            }
        }
    }
    void paintNeedle(Graphics& g,Rectangle<float> r,Colour accent){
        if(r.isEmpty())return;
        if constexpr(!heads){
            g.setGradientFill(juce::ColourGradient(Colour(0xff6a3821),r.getTopLeft(),Colour(0xffffc979),r.getCentre(),false));
            g.fillRoundedRectangle(r,4);
        }
        const auto pivot=juce::Point<float>(r.getCentreX(),r.getBottom()-4);
        const float radius=std::min(r.getWidth()*.63f,r.getHeight()*.82f);
        const auto point=[&](float t,float rad){const float a=(t-.5f)*1.84f;return pivot+juce::Point<float>(std::sin(a),-std::cos(a))*rad;};
        if constexpr(heads){
            // échelle VU comme la maquette : -20 … 0 en noir, zone rouge de 0 à +6
            const float red=.72f;
            juce::Path arc;arc.addCentredArc(pivot.x,pivot.y,radius*.96f,radius*.96f,0,(red-.5f)*1.84f,.5f*1.84f,true);
            g.setColour(Colour(0xffc8261c));g.strokePath(arc,juce::PathStrokeType(3.0f));
            for(int i=0;i<=16;++i){const float t=i/16.0f;g.setColour(t>red?Colour(0xffc8261c):Colour(0xff2a160c));
                g.drawLine({point(t,radius*(i%4==0?.86f:.91f)),point(t,radius)},i%4==0?1.6f:.9f);}
            const char* marks[]{"-20","-10","-5","0","+6"};const float at[]{0.0f,.3f,.52f,.72f,1.0f};
            const float fs=std::max(12.0f,radius*.16f);
            for(int i=0;i<5;++i)label(g,marks[i],Rectangle<float>(fs*2.2f,fs).withCentre(point(at[i],radius*1.13f)),fs,i>=3?Colour(0xffb3241a):Colour(0xff2a160c));
        }else
        for(int i=0;i<=10;++i){
            const auto t=i*.1f;
            g.setColour(Colour(0xff471d0b));g.drawLine({point(t,radius*.92f),point(t,radius)},i%2==0?1.5f:.8f);
        }
        const float meter=std::clamp(p.reduction.load()/(heads?14:22),0.0f,1.0f);
        g.setColour(Colour(0xff29150e));g.drawLine({pivot,point(meter,radius*.91f)},1.4f);
        if constexpr(heads)label(g,"SATURATION",r.withTrimmedTop(r.getHeight()*.56f).withTrimmedBottom(r.getHeight()*.08f),std::max(12.0f,r.getHeight()*.13f),Colour(0xff2a160c));
        else label(g,"GR",r.withTrimmedTop(r.getHeight()*.58f),8,accent.darker(.85f));
    }
    void paintHeadshot(Graphics& g,Rectangle<float> r,Colour accent){
        // titre façon maquette : lettrage chromé, gras, contour sombre, cible rouge, « SATURATOR » rouge espacé
        const auto title=relative(r,scene==1?.555f:.27f,.045f,.33f,.115f);
        const float font=title.getHeight()*1.05f;
        juce::GlyphArrangement ga;ga.addFittedText(juce::Font(juce::FontOptions(font,juce::Font::bold|juce::Font::italic)).withExtraKerningFactor(-.02f),
                                                   "HEADSHOT",title.getX(),title.getY(),title.getWidth(),title.getHeight(),juce::Justification::centred,1);
        juce::Path tp;ga.createPath(tp);
        g.setColour(Colour(0xff160809));g.strokePath(tp,juce::PathStrokeType(font*.16f,juce::PathStrokeType::curved,juce::PathStrokeType::rounded),juce::AffineTransform::translation(2,3));
        g.setColour(Colour(0xff2a1010));g.strokePath(tp,juce::PathStrokeType(font*.12f,juce::PathStrokeType::curved,juce::PathStrokeType::rounded));
        juce::ColourGradient chrome(Colour(0xffffffff),0,title.getY(),Colour(0xff8d8d92),0,title.getBottom(),false);
        chrome.addColour(.48,Colour(0xffd9d9de));chrome.addColour(.52,Colour(0xffa4a4aa));
        g.setGradientFill(chrome);g.fillPath(tp);
        {   // cible rouge sur la lettre O (comme le « O » de la maquette)
            const int o=5;  // H E A D S H O T → index 6 ; on cherche le glyphe O
            for(int k=0;k<ga.getNumGlyphs();++k)if(ga.getGlyph(k).getCharacter()=='O'){
                const auto gb=ga.getGlyph(k).getBounds();const float rr=gb.getHeight()*.36f;const auto c=gb.getCentre().translated(gb.getWidth()*.04f,gb.getHeight()*.02f);
                g.setColour(Colour(0xffd21f1a));g.drawEllipse(Rectangle<float>(rr*2,rr*2).withCentre(c),rr*.28f);
                g.fillEllipse(Rectangle<float>(rr*.7f,rr*.7f).withCentre(c));
                g.drawLine(c.x-rr*1.35f,c.y,c.x+rr*1.35f,c.y,rr*.16f);g.drawLine(c.x,c.y-rr*1.35f,c.x,c.y+rr*1.35f,rr*.16f);
                juce::ignoreUnused(o);break;}
        }
        g.setColour(Colour(0xffe02a1f));
        g.setFont(juce::Font(juce::FontOptions(std::max(12.0f,title.getHeight()*.36f),juce::Font::bold|juce::Font::italic)).withExtraKerningFactor(.32f));
        g.drawFittedText("SATURATOR",title.withY(title.getBottom()-title.getHeight()*.06f).withHeight(title.getHeight()*.42f).toNearestInt(),juce::Justification::centred,1);
        constexpr float centers[]{.515f,.450f,.441f,.49f};
        const auto window=relative(r,centers[scene]-.13f,.176f,.26f,.49f);
        const auto level=std::clamp(p.reduction.load()*.07f,0.0f,1.0f);
        const float sway=std::sin(phase*(scene+1))*window.getHeight()*.13f*level;
        const auto& body=bodyFrames[static_cast<size_t>(scene)];
        const auto& head=headFrames[static_cast<size_t>(scene)];
        const auto& foreground=scenery[static_cast<size_t>(scene)];
        if(foreground.isValid()){
            const auto stage=relative(r,scene==0?.104f:.12f,.25f,.31f,.50f);
            const float scale=std::min(stage.getWidth()/foreground.getWidth(),stage.getHeight()/foreground.getHeight());
            const auto pivot=stage.getCentre().translated(-sway*.12f,0);
            g.drawImageTransformed(foreground,juce::AffineTransform::translation(-foreground.getWidth()*.5f,-foreground.getHeight()*.5f)
                 .scaled(scale).rotated(sway*.002f).translated(pivot.x,pivot.y));
        }
        if(body.isValid()&&head.isValid()){
            const float bodyHeight=window.getHeight()*.60f;
            const auto bodyBox=Rectangle<float>(window.getWidth(),bodyHeight).withCentre(
                {window.getCentreX(),window.getBottom()-bodyHeight*.5f});
            g.drawImage(body,bodyBox,juce::RectanglePlacement::centred);
            const float size=window.getHeight()*.61f;
            const float angle=sway/std::max(1.0f,size)*.8f;
            const juce::Point<float> center(window.getCentreX()+sway,bodyBox.getY()-size*.33f-level*size*.10f);
            const float scale=size/std::max(head.getWidth(),head.getHeight());
            g.drawImageTransformed(head,juce::AffineTransform::translation(-head.getWidth()*.5f,-head.getHeight()*.5f)
                   .scaled(scale).rotated(angle).translated(center.x,center.y));
        }
        paintLevel(g,relative(r,.062f,.289f,.047f,.367f),p.inputPeaks,"IN");
        paintLevel(g,relative(r,.902f,.289f,.047f,.367f),p.outputPeaks,"OUT");
        // marque en haut à gauche : éprouvette teintée + ROOM LABS AUDIO / TOONTOY
        {
            const auto brand=relative(r,scene==1?.085f:.07f,.075f,.2f,.09f);
            const float fs=std::max(12.0f,brand.getHeight()*.42f);
            const auto logo=juce::ImageCache::getFromMemory(BinaryData::prestige_eprouvette_png,BinaryData::prestige_eprouvette_pngSize);
            g.setColour(Colour(0xffe02a1f));g.setImageResamplingQuality(Graphics::highResamplingQuality);
            g.drawImage(logo,brand.withWidth(brand.getHeight()).reduced(1),juce::RectanglePlacement::centred,true);
            const auto t=brand.withTrimmedLeft(brand.getHeight()+4);
            label(g,"ROOM LABS AUDIO /",t.withHeight(t.getHeight()*.5f),fs,Colour(0xfff4ece2),juce::Justification::centredLeft);
            label(g,"/ TOONTOY",t.withTrimmedTop(t.getHeight()*.5f),fs,Colour(0xfff4ece2),juce::Justification::centredLeft);
        }
        static const char* knobNames[]{"DRIVE","TONE","MIX","OUTPUT"};
        for(const auto& pos:mounted){
            const int index=indexOf(pos.id);
            const auto& def=parameters[static_cast<size_t>(index)];
            const auto b=controls[static_cast<size_t>(index)].getBounds().toFloat();
            const auto id=std::string_view(pos.id);
            const char* nm=id=="drive"?knobNames[0]:id=="tone"?knobNames[1]:id=="mix"?knobNames[2]:id=="output"?knobNames[3]:def.name;
            const float fs=std::max(14.0f,r.getHeight()*.052f);
            const auto lb=b.withSizeKeepingCentre(b.getWidth()*1.8f,fs*1.2f).withY(b.getBottom()-fs*.55f);
            label(g,nm,lb.translated(1,1),fs,Colour(0xcc000000));
            label(g,nm,lb,fs,Colour(0xfff6efe6));
            juce::ignoreUnused(def);   // la valeur s'affiche en bulle pendant le réglage (comme la maquette, sans texte sous les boutons)
        }
        { const auto& m0=headModes[0].getBounds().toFloat();
          label(g,"MODE",m0.withY(m0.getY()-m0.getHeight()*1.02f).withHeight(m0.getHeight()),std::max(12.0f,m0.getHeight()*.55f),Colour(0xfff6efe6)); }
    }
    static void paintLevel(Graphics& g,Rectangle<float> box,const std::array<std::atomic<float>,2>& meter,const char* name){
        label(g,name,box.withSizeKeepingCentre(box.getWidth()*1.6f,14).withY(box.getY()-19),12,Colour(0xfff4e3d3));
        g.setColour(Colour(0xff110e0d));g.fillRoundedRectangle(box,2);
        auto face=box.reduced(3,3);
        // graduation 0 … -36 à droite des barres, comme la maquette
        const auto scale=face.removeFromRight(face.getWidth()*.46f);
        for(int db:{0,-6,-12,-18,-24,-36}){
            const float y=face.getBottom()-face.getHeight()*(db+48)/48.0f;
            label(g,juce::String(db),Rectangle<float>(scale.getWidth()+6,12).withCentre({scale.getCentreX()+1,y}),12,Colour(0xffd9d2c8));
        }
        const float led=face.getHeight()/20,w=face.getWidth()*.5f;
        for(int ch=0;ch<2;++ch){
            const int active=static_cast<int>(std::clamp((toDb(meter[ch].load())+48)/48,0.0f,1.0f)*20);
            for(int i=0;i<20;++i){
                const auto color=i>17?Colour(0xffff5138):i>13?Colour(0xffffc234):Colour(0xff75e83c);
                g.setColour(color.withAlpha(i<active?.96f:.15f));
                g.fillRect(face.getX()+ch*w,face.getBottom()-(i+1)*led,w-1.0f,led*.76f);
            }
        }
    }
    void paintOutput(Graphics& g,Rectangle<float> box) const {
        g.setColour(Colour(0xff17130f));g.fillRoundedRectangle(box,2);
        const auto face=box.reduced(2,2);
        const int active=static_cast<int>(std::clamp((toDb(p.peak.load())+48)/48,0.0f,1.0f)*20);
        for(int i=0;i<20;++i){
            const auto color=i>17?Colour(0xffff5138):i>13?Colour(0xffffc234):Colour(0xff75e83c);
            g.setColour(color.withAlpha(i<active?.96f:.15f));
            const float size=face.getHeight()/20;
            g.fillRect(face.getX(),face.getBottom()-(i+1)*size,face.getWidth(),size*.75f);
        }
    }
    void timerCallback() override {
        if constexpr(heads) {
            scene=juce::jlimit(0,3,static_cast<int>(p.read(indexOf("mode"))));
        }
        if constexpr(product==Type::spectrum) {
            scene=p.skin.load();
            bank.setSelectedId(scene+1,juce::dontSendNotification);
        }
        if constexpr(product==Type::preamp){
            const int mode=static_cast<int>(p.read(indexOf("mode")));
            for(size_t i=0;i<switches.size();++i)
                switches[i].setToggleState(static_cast<int>(i)==mode,juce::dontSendNotification);
            return;
        }
        if constexpr(heads||panelSwitch)placeMounted();
        knobs.ink=currentAccent();
        if constexpr(paged)for(size_t i=0;i<tabs.size();++i)tabs[i].setToggleState(static_cast<int>(i)==selected,juce::dontSendNotification);
        if constexpr(spectral) {
            const int ready=p.fifo.getNumReady();
            if(ready>=fftSize) {
                auto data=p.fifo.read(ready);
                for(int dst=0;dst<fftSize;++dst){
                    const int from=ready-fftSize+dst;
                    fftBuffer[static_cast<size_t>(dst)]=p.capture[static_cast<size_t>(from<data.blockSize1?
                         data.startIndex1+from:data.startIndex2+from-data.blockSize1)];
                }
                std::fill(fftBuffer.begin()+fftSize,fftBuffer.end(),0.0f);
                window.multiplyWithWindowingTable(fftBuffer.data(),fftSize);
                fft.performFrequencyOnlyForwardTransform(fftBuffer.data());
                for(size_t i=0;i<spectrum.size();++i)
                    spectrum[i]=std::max(fftBuffer[i]*(2.0f/fftSize),spectrum[i]*.80f);
            } else for(auto& bin:spectrum)bin*=.93f;
        }
        phase+=.096f;
        repaint();
    }
    Processor& p;
    Knobs knobs;
    HeadLook headLook;
    std::array<juce::Image,4> plate{};
    std::array<juce::Image,4> headFrames,bodyFrames,scenery;
    std::array<juce::Slider,parameters.size()> controls{};
    std::array<std::unique_ptr<Attachment>,parameters.size()> links;
    std::vector<int> activeControls;
    std::array<juce::TextButton,7> tabs;
    std::array<juce::TextButton,4> headModes;
    std::array<FaceKey,2> switches;
    FaceKey reset{juce::String::fromUTF8("Défaut")},faceBypass;
    FaceKey srlEq,srlDynamics;
    juce::TextButton license{"Licence"},compare{"A/B"},copy{"Copier"};
    juce::ToggleButton bypass{"Bypass"},analyzer{"FFT"};
    juce::ComboBox bank;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> bypassLink;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> srlEqLink,srlDynamicsLink;
    std::optional<Values> alt;
    juce::dsp::FFT fft{fftOrder};
    juce::dsp::WindowingFunction<float> window{fftSize,juce::dsp::WindowingFunction<float>::hann};
    std::array<float,fftSize*2> fftBuffer{};
    std::array<float,fftSize/2> spectrum{};
    Rectangle<float> art;
    int selected=0,scene=0,dragBand=-1;
    float phase=0;
};
juce::AudioProcessorEditor* Processor::createEditor(){return new Editor(*this);}
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter(){return new Processor;}
