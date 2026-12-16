#include "PluginEditor.h"
#include "BinaryData.h"
namespace split {
using namespace juce;
namespace {
constexpr std::array gold{0xffe6b461u,0xff64cbffu,0xff6bdcb0u};
constexpr std::array shell{0xff211e1cu,0xff303840u,0xff3d2c24u};
constexpr std::array face{0xff14191du,0xff132936u,0xff142b24u};
Image loadArt(const String& name){
    for(int i=0;i<BinaryData::namedResourceListSize;++i)
        if(name==BinaryData::originalFilenames[i]){
            int length=0;const char* data=BinaryData::getNamedResource(BinaryData::namedResourceList[i],length);
            return ImageCache::getFromMemory(data,length);
        }
    return {};
}
}
void Editor::RotaryLook::drawRotarySlider(Graphics& g,int x,int y,int w,int h,float pos,float start,float end,Slider& slider){
    const auto cap=caps?(*caps)[int(slider.getProperties()["splitRoomCap"])]:Image{};
    if(!cap.isValid()){
        LookAndFeel_V4::drawRotarySlider(g,x,y,w,h,pos,start,end,slider);
        return;
    }
    g.setImageResamplingQuality(Graphics::highResamplingQuality);
    const auto scale=float(jmin(w,h)-4)/cap.getWidth();
    const auto transform=AffineTransform::translation(-cap.getWidth()*.5f,-cap.getHeight()*.5f)
        .scaled(scale).rotated(jmap(pos,start,end)-MathConstants<float>::twoPi).translated(x+w*.5f,y+h*.5f);
    g.drawImageTransformed(cap,transform);
}
Editor::Editor(Processor& processor):AudioProcessorEditor(processor),p(processor){
    const auto button=[&](ToggleButton& b,String id,String tooltip){
        addAndMakeVisible(b);b.setTooltip(tooltip);buttons.push_back(std::make_unique<ButtonAttachment>(p.state,id,b));
    };
    const auto combo=[&](ComboBox& b,String id,StringArray labels){
        b.addItemList(labels,1);addAndMakeVisible(b);choices.push_back(std::make_unique<ComboAttachment>(p.state,id,b));
    };
    const auto dial=[&](Slider& s,String id,String tooltip,bool rotary){
        s.setSliderStyle(rotary?Slider::RotaryVerticalDrag:Slider::LinearHorizontal);
        s.setTextBoxStyle(rotary?Slider::TextBoxBelow:Slider::TextBoxRight,false,48,18);
        if(rotary)s.setLookAndFeel(&rotaryLook);
        s.setTooltip(tooltip);addAndMakeVisible(s);sliders.push_back(std::make_unique<SliderAttachment>(p.state,id,s));
    };
    for(int i=0;i<stemCount;++i){
        auto& row=rows[i];
        dial(row.pitch,stemId(i,"pitch"),"Pitch in semitones",false);
        dial(row.volume,stemId(i,"volume"),"Stem volume",false);
        button(row.mute,stemId(i,"mute"),"Mute");button(row.solo,stemId(i,"solo"),"Solo");
        button(row.fx,stemId(i,"fx"),"Send this stem to the effects");
        button(row.reverse,stemId(i,"reverse"),"Play this stem backwards");
    }
    combo(skins,"skin",{"Cyber Dark & Gold","Titanium & Cyan-Cobalt","Bronze, Copper & Emerald"});
    combo(division,"division",{"1/4","1/8","1/16","1/32"});
    combo(reverse,"reverse",{"Off","Loop","1 Beat","Half Bar"});
    combo(melody,"melody",{"Chromatic","C Major","C Minor"});
    button(stutter,"stutter","Apply on the next rhythmic division");
    button(ab,"ab","Switch between master levels A and B");
    dial(speed,"speed","Chorus Speed (Hz)",true);dial(depth,"depth","Chorus Depth",true);
    dial(mix,"mix","Chorus Mix",true);dial(attack,"attack","Attack (seconds)",true);
    dial(decay,"decay","Decay (seconds)",true);dial(sustain,"sustain","Sustain",true);dial(release,"release","Release (seconds)",true);
    dial(masterA,"masterA","Master A (dB)",true);dial(masterB,"masterB","Master B (dB)",true);
    int capIndex=0;
    for(auto* slider:{&speed,&depth,&mix,&attack,&decay,&sustain,&release,&masterA,&masterB})
        slider->getProperties().set("splitRoomCap",capIndex++);
    for(int i=0;i<3;++i){
        headers[i]=loadArt("header"+String(i)+".png");bezels[i]=loadArt("drop"+String(i)+".png");caps[i]=loadArt("cap"+String(i)+".png");
    }
    logo=loadArt("rl_eprouvette_mask.png");
    addAndMakeVisible(drop);addAndMakeVisible(separate);addAndMakeVisible(keyboard);
    keyboard.setAvailableRange(36,95);keyboard.setScrollButtonsVisible(false);
    keyboardState.addListener(this);
    drop.onClick=[this]{
        chooser=std::make_unique<FileChooser>("Choose an audio file",selected,"*.wav;*.mp3;*.aiff;*.aif;*.flac");
        chooser->launchAsync(FileBrowserComponent::openMode|FileBrowserComponent::canSelectFiles,
            [safe=Component::SafePointer<Editor>(this)](const FileChooser& c){if(safe&&c.getResult().existsAsFile())safe->setFile(c.getResult());});
    };
    separate.onClick=[this]{if(selected.existsAsFile())p.separate(selected);};
    separate.setEnabled(false);
    const auto source=p.state.state.getProperty("sourceFile").toString();
    if(source.isNotEmpty())setFile(File(source));
    setOpaque(true);
    int maxWidth=1440;
    if(const auto* display=Desktop::getInstance().getDisplays().getPrimaryDisplay()){
        const auto room=display->userArea.reduced(24);
        maxWidth=jlimit(1,1440,jmin(room.getWidth(),int(room.getHeight()*960./700.)));
    }
    const auto heightFor=[](int width){return roundToInt(width*700./960.);};
    const int minWidth=jmin(760,maxWidth);
    setResizable(true,true);setResizeLimits(minWidth,heightFor(minWidth),maxWidth,heightFor(maxWidth));
    getConstrainer()->setFixedAspectRatio(960./700.);
    const int opening=jmin(960,maxWidth);
    setSize(opening,heightFor(opening));
    skins.onChange=[this]{refreshDisplay();repaint();};
    refreshDisplay();
    visibility=std::make_unique<VisibilityWatcher>(*this);
    updateTimer();
}
Editor::~Editor(){
    visibility.reset();
    stopTimer();
    keyboardState.allNotesOff(0);keyboardState.removeListener(this);
    for(auto* slider:{&speed,&depth,&mix,&attack,&decay,&sustain,&release,&masterA,&masterB})
        slider->setLookAndFeel(nullptr);
}
Rectangle<int> Editor::at(int x,int y,int w,int h)const{return {roundToInt(x*getWidth()/960.f),roundToInt(y*getHeight()/700.f),roundToInt(w*getWidth()/960.f),roundToInt(h*getHeight()/700.f)};}
void Editor::resized(){
    skins.setBounds(at(660,15,279,28));
    drop.setBounds(at(46,189,174,37));separate.setBounds(at(29,438,209,40));
    for(int i=0;i<stemCount;++i){
        auto& r=rows[i];const int y=65+i*84;
        r.pitch.setBounds(at(269,y+51,223,21));r.volume.setBounds(at(617,y+23,177,25));
        r.reverse.setBounds(at(803,y+46,64,24));r.mute.setBounds(at(803,y+17,45,25));
        r.solo.setBounds(at(848,y+17,39,25));r.fx.setBounds(at(887,y+17,52,25));
    }
    stutter.setBounds(at(25,531,110,25));division.setBounds(at(25,562,103,23));
    reverse.setBounds(at(155,552,110,26));melody.setBounds(at(489,507,132,22));
    speed.setBounds(at(278,533,59,61));depth.setBounds(at(342,533,59,61));mix.setBounds(at(405,533,61,61));
    attack.setBounds(at(482,534,58,60));decay.setBounds(at(544,534,58,60));
    sustain.setBounds(at(606,534,58,60));release.setBounds(at(668,534,58,60));
    masterA.setBounds(at(745,534,58,60));masterB.setBounds(at(806,534,58,60));ab.setBounds(at(874,538,58,24));
    keyboard.setBounds(at(23,622,914,57));keyboard.setKeyWidth(keyboard.getWidth()/35.f);
    cacheImages();
}
void Editor::updateTimer(){
    if(isShowing()){
        if(!isTimerRunning()){refreshDisplay();repaint();startTimerHz(24);}
    }else stopTimer();
}
void Editor::cacheImages(){
    const auto scale=Component::getApproximateScaleFactorForComponent(this);
    const auto size=getLocalBounds().getBottomRight();
    if(size==cachedSize&&scale==cachedScale)return;
    cachedSize=size;cachedScale=scale;
    const auto cache=[scale](const Image& image,Rectangle<int> area){
        return image.isValid()?image.rescaled(jmax(1,roundToInt(area.getWidth()*scale)),
            jmax(1,roundToInt(area.getHeight()*scale)),Graphics::highResamplingQuality):Image{};
    };
    for(int i=0;i<3;++i){
        cachedHeaders[i]=cache(headers[i],at(18,12,249,42));
        cachedBezels[i]=cache(bezels[i],at(27,76,214,278));
        int knob=0;
        for(auto* slider:{&speed,&depth,&mix,&attack,&decay,&sustain,&release,&masterA,&masterB}){
            const auto body=rotaryLook.getSliderLayout(*slider).sliderBounds;
            const int diameter=jmax(1,jmin(body.getWidth(),body.getHeight())-4);
            cachedCaps[i][knob++]=cache(caps[i],{0,0,diameter,diameter});
        }
    }
    cachedLogo=cache(logo,at(791,681,14,13));
}
void Editor::paint(Graphics& g){
    const int skin=std::clamp(skins.getSelectedItemIndex(),0,2);
    const Colour accent(gold[skin]), panel(shell[skin]), well(face[skin]);
    const auto plate=[&](Rectangle<int> b,Colour colour){
        g.setColour(colour);g.fillRoundedRectangle(b.toFloat(),7);
        g.setColour(accent.withAlpha(.38f));g.drawRoundedRectangle(b.toFloat().reduced(.6f),7,1);
    };
    const auto line=[&](String label,Rectangle<int> b,Colour color,float size){
        g.setColour(color);g.setFont(FontOptions(size*getWidth()/960.f,Font::bold));g.drawFittedText(label,b,Justification::centredLeft,1);
    };
    g.fillAll(Colour(0xff100f10));plate(at(5,5,950,690),panel);
    g.setImageResamplingQuality(Graphics::highResamplingQuality);
    g.setOpacity(1.f);
    if(cachedHeaders[skin].isValid())g.drawImage(cachedHeaders[skin],at(18,12,249,42).toFloat());
    else line("SPLIT ROOM",at(23,11,245,39),accent,25);
    plate(at(19,63,230,425),well);
    g.setOpacity(1.f);
    if(cachedBezels[skin].isValid())g.drawImage(cachedBezels[skin],at(27,76,214,278).toFloat());
    if(selected!=File{})line(selected.getFileName(),at(31,366,205,20),accent,12);
    line(displayedStatus,at(31,392,205,32),Colours::white,11);
    g.setColour(accent.withAlpha(.7f));g.fillRect(at(30,426,progressPixels,3));
    for(int row=0;row<stemCount;++row){
        const int y=65+84*row;plate(at(258,y,688,77),well);
        line(stemNames()[row],at(270,y+2,300,18),accent,13);
        const auto wave=at(270,y+23,335,23);
        g.setColour(Colours::black.withAlpha(.4f));g.fillRoundedRectangle(wave.toFloat(),3);
        g.setColour(accent);
        for(int i=0;i<previewSize;++i){
            const auto peak=jlimit(0.f,1.f,waveform[row][i]);const float x=wave.getX()+i*wave.getWidth()/float(previewSize);
            const float mid=wave.getCentreY(), size=peak*wave.getHeight()*.5f;
            g.drawLine(x,mid-size,x,mid+size,1.15f);
        }
        line("PITCH",at(501,y+51,62,20),accent,9);line("VOL",at(618,y+47,62,20),accent,9);
    }
    plate(at(19,495,927,118),well);
    for(const auto& l:std::array<std::pair<const char*,int>,13>{{{"STUTTER",25},{"REVERSE",155},{"CHORUS / MOD",278},{"MELODY / ADSR",482},{"MASTER",745},{"SPD",286},{"DEP",352},{"MIX",415},{"A",495},{"D",557},{"S",619},{"R",681},{"A / B",758}}}){
        const auto y=l.second==482?491:l.second>=286&&l.second!=745&&l.second!=482&&l.second!=278?593:501;
        line(l.first,at(l.second,y,130,17),accent,10);
    }
    for(int ch=0;ch<2;++ch){
        g.setColour(accent.withAlpha(.18f));g.fillRect(at(885+ch*11,568,7,30));
        const int lit=meterPixels[ch];
        g.setColour(accent);g.fillRect(at(885+ch*11,598-lit,7,lit));
    }
    // The transparent logo mask uses the skin accent as its fill colour.
    g.setColour(accent);
    if(cachedLogo.isValid())g.drawImage(cachedLogo,at(791,681,14,13).toFloat(),RectanglePlacement::centred,true);
    line("ROOM LABS AUDIO",at(810,681,121,13),accent,9);
}
bool Editor::isInterestedInFileDrag(const StringArray& files){return files.size()==1&&File(files[0]).hasFileExtension("wav;mp3;aif;aiff;flac");}
void Editor::filesDropped(const StringArray& files,int,int){if(isInterestedInFileDrag(files))setFile(File(files[0]));}
void Editor::setFile(File file){selected=std::move(file);separate.setEnabled(selected.existsAsFile());repaint();}
void Editor::timerCallback(){
    if(!isShowing()){stopTimer();return;}
    refreshDisplay();
    MidiBuffer discarded;
    keyboardState.processNextMidiBuffer(discarded,0,1,false);
}
void Editor::refreshDisplay(){
    const auto oldScale=cachedScale;
    cacheImages();
    auto status=p.separator.status();
    if(status.isEmpty())status="WAV / MP3 / AIFF / FLAC";
    const auto nextWave=p.separator.previews();
    const int skin=std::clamp(skins.getSelectedItemIndex(),0,2);
    const int progress=roundToInt(p.separator.progress.load()*204);
    std::array<int,2> meters;
    for(int ch=0;ch<2;++ch){
        const auto db=Decibels::gainToDecibels(p.levels[ch].load(),-60.f);
        meters[ch]=roundToInt(jlimit(0.f,1.f,(db+60.f)/60.f)*30);
    }
    if(skin!=displayedSkin){
        rotaryLook.caps=&cachedCaps[skin];
        for(auto* slider:{&speed,&depth,&mix,&attack,&decay,&sustain,&release,&masterA,&masterB})slider->repaint();
    }
    const bool changed=oldScale!=cachedScale||status!=displayedStatus||nextWave!=waveform
        ||skin!=displayedSkin||progress!=progressPixels||meters!=meterPixels;
    displayedStatus=std::move(status);waveform=nextWave;displayedSkin=skin;progressPixels=progress;meterPixels=meters;
    if(changed)repaint();
}
void Editor::handleNoteOn(MidiKeyboardState*,int,int note,float velocity){p.trigger(note,velocity,true);}
void Editor::handleNoteOff(MidiKeyboardState*,int,int note,float){p.trigger(note,0,false);}
}
