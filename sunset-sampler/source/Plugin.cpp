#include <juce_audio_utils/juce_audio_utils.h>
#include "BinaryData.h"
#include "RLLicense.h"
#include "../../common/brand/RoomLabsBadge.h"
#include "Sampler.h"
#include <mutex>

namespace {
constexpr std::array names{"Beach Keys","Golden Hour Piano","Sunset Plucks","Twilight Pads","Cassette Coast","Import"};
constexpr std::array skins{"SAMPLER • Tape Beach","SAMPLER • Night Pads","SAMPLER • Sun Deck"};
struct Param{const char* id;const char* name;float min,max,step,value;};
constexpr std::array params{
 Param{"bank","Banque",0,5,1,0},Param{"start","Début",0,.995f,.001f,0},Param{"end","Fin",.005f,1,.001f,1},
 Param{"pitch","Pitch",-24,24,.01f,0},Param{"level","Niveau",0,1.4f,.001f,.75f},
 Param{"attack","Attaque",.002f,1,.001f,.008f},Param{"release","Relâchement",.01f,2,.001f,.14f},
 Param{"filter","Filtre",0,1,.001f,1},Param{"loop","Boucle",0,1,1,0}
};
juce::AudioProcessorValueTreeState::ParameterLayout layout(){
 juce::AudioProcessorValueTreeState::ParameterLayout r;
 for(const auto& p:params)r.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{p.id,1},
    juce::String::fromUTF8(p.name),juce::NormalisableRange<float>{p.min,p.max,p.step},p.value));
 return r;
}
class Processor final:public juce::AudioProcessor {
public:
 Processor():AudioProcessor(BusesProperties().withOutput("Output",juce::AudioChannelSet::stereo(),true)),
                       state(*this,nullptr,"SunsetSampler",layout()){
  for(size_t i=0;i<params.size();++i)values[i]=state.getRawParameterValue(params[i].id);
  for(int i=0;i<5;++i)factory[i]=sunset::generate(i);
 }
 const juce::String getName()const override{return "Sunset Sampler";}
 bool acceptsMidi()const override{return true;}bool producesMidi()const override{return false;}
 bool isMidiEffect()const override{return false;}double getTailLengthSeconds()const override{return 2;}
 bool hasEditor()const override{return true;}juce::AudioProcessorEditor* createEditor()override;
 int getNumPrograms()override{return 1;}int getCurrentProgram()override{return 0;}
 void setCurrentProgram(int)override{} const juce::String getProgramName(int)override{return "Current";}
 void changeProgramName(int,const juce::String&)override{}
 bool isBusesLayoutSupported(const BusesLayout& b)const override{
  const auto out=b.getMainOutputChannelSet();return out==juce::AudioChannelSet::mono()||out==juce::AudioChannelSet::stereo();
 }
 void prepareToPlay(double sr,int)override{engine.prepare(sr);rate=sr;previewCount=0;}
 void releaseResources()override{}void reset()override{engine.stopAll(true);previewCount=0;playhead.store(-1.f,std::memory_order_relaxed);}
 void processBlock(juce::AudioBuffer<float>& buffer,juce::MidiBuffer& midi)override{
  juce::ScopedNoDenormals no;
  buffer.clear();if(buffer.getNumChannels()<1||!license.allowed())return;
  const auto p=controls();const auto* source=sample();
  const int demo=preview.exchange(-2);
  if(demo==-3){engine.stop(60,0);previewCount=0;}
  const unsigned backwards=reversePads.load(std::memory_order_relaxed), effects=stampPads.load(std::memory_order_relaxed);
  const auto trigger=[&](int note,int channel,float velocity,int slice){
   const auto bit=slice>=0?1u<<slice:0u;
   engine.start(*source,note,channel,velocity,p,slice,(backwards&bit)!=0,(effects&bit)!=0);
  };
  if(demo>=-1){trigger(60,0,.8f,demo);previewCount=demo<0?static_cast<int>(rate*.8):0;}
  auto it=midi.begin();const auto end=midi.end();
  for(int i=0;i<buffer.getNumSamples();++i){
   while(it!=end&&(*it).samplePosition<=i){
    const auto data=*it;++it;if(data.numBytes>3)continue;
    const auto m=data.getMessage();
    if(m.isNoteOn()){
     const int key=m.getNoteNumber();
     trigger(key,m.getChannel(),m.getFloatVelocity(),bank()==5&&key>=36&&key<52?key-36:-1);
    }
    else if(m.isNoteOff()) engine.stop(m.getNoteNumber(),m.getChannel());
    else if(m.isAllNotesOff()||m.isAllSoundOff())engine.stopAll(m.isAllSoundOff());
   }
   if(previewCount>0&&--previewCount==0)engine.stop(60,0);
   const auto x=engine.tick(p);
   if(buffer.getNumChannels()==1)buffer.setSample(0,i,(x[0]+x[1])*.5f);
   else{buffer.setSample(0,i,x[0]);buffer.setSample(1,i,x[1]);}
  }
  playhead.store(engine.playhead(),std::memory_order_relaxed);
 }
 sunset::Controls controls()const{
  return {values[1]->load(),values[2]->load(),values[3]->load(),values[5]->load(),values[6]->load(),
          values[7]->load(),values[4]->load(),values[8]->load()>.5f};
 }
 const sunset::Sample* sample()const noexcept{
  const int which=static_cast<int>(values[0]->load());
  if(which==5)if(auto* s=imported.load(std::memory_order_acquire))return s;
  return &factory[static_cast<size_t>(juce::jlimit(0,4,which))];
 }
 int bank()const{return static_cast<int>(values[0]->load());}
 void set(int i,float value){
  auto* p=state.getParameter(params[static_cast<size_t>(i)].id);
  p->beginChangeGesture();p->setValueNotifyingHost(p->convertTo0to1(value));p->endChangeGesture();
 }
 bool load(const juce::File& file){
  juce::AudioFormatManager manager;manager.registerBasicFormats();
  std::unique_ptr<juce::AudioFormatReader> reader(manager.createReaderFor(file));
  if(!reader||reader->lengthInSamples<8||reader->lengthInSamples>960000||reader->sampleRate<8000||
     reader->sampleRate>192000||reader->lengthInSamples>reader->sampleRate*20)return false;
  const int count=static_cast<int>(reader->lengthInSamples);
  juce::AudioBuffer<float> data(2,count);if(!reader->read(&data,0,count,0,true,true))return false;
  auto s=std::make_unique<sunset::Sample>();s->rate=static_cast<float>(reader->sampleRate);
  s->l.assign(data.getReadPointer(0),data.getReadPointer(0)+count);
  const auto* right=data.getReadPointer(reader->numChannels>1?1:0);s->r.assign(right,right+count);
  sunset::findTransients(*s);
  if(!publish(std::move(s),file.getFileNameWithoutExtension()))return false;
  reversePads.store(0);stampPads.store(0);
  set(0,5);return true;
 }
 void getStateInformation(juce::MemoryBlock& block)override{
  auto tree=state.copyState();tree.setProperty("skin",skin.load(),nullptr);tree.setProperty("fav",favorites.load(),nullptr);
  tree.setProperty("reversePads",static_cast<int>(reversePads.load()),nullptr);
  tree.setProperty("stampPads",static_cast<int>(stampPads.load()),nullptr);
  const std::lock_guard lock(mutex);
  if(const auto* s=imported.load()){
   juce::MemoryOutputStream stream;
   stream.writeFloat(s->rate);stream.writeInt(static_cast<int>(s->l.size()));
   for(size_t i=0;i<s->l.size();++i){stream.writeFloat(s->l[i]);stream.writeFloat(s->r[i]);}
   tree.setProperty("sample",stream.getMemoryBlock().toBase64Encoding(),nullptr);
   tree.setProperty("sampleName",importName,nullptr);
  }
  if(auto xml=tree.createXml())copyXmlToBinary(*xml,block);
 }
 void setStateInformation(const void* bytes,int size)override{
  auto xml=getXmlFromBinary(bytes,size);if(!xml||!xml->hasTagName(state.state.getType()))return;
  auto tree=juce::ValueTree::fromXml(*xml);skin.store(juce::jlimit(0,2,static_cast<int>(tree.getProperty("skin",0))));
  favorites.store(static_cast<int>(tree.getProperty("fav",0))&63);
  reversePads.store(static_cast<unsigned>(static_cast<int>(tree.getProperty("reversePads",0)))&65535u);
  stampPads.store(static_cast<unsigned>(static_cast<int>(tree.getProperty("stampPads",0)))&65535u);
  const auto encoded=tree.getProperty("sample").toString();
  if(encoded.isEmpty()){
   const std::lock_guard lock(mutex);imported.store(nullptr,std::memory_order_release);importName.clear();
  }else if(encoded.length()<10400000){
   juce::MemoryBlock sampleBytes;
   if(sampleBytes.fromBase64Encoding(encoded)&&sampleBytes.getSize()>=8){
    juce::MemoryInputStream stream(sampleBytes,false);const float sr=stream.readFloat();const int n=stream.readInt();
    if(sr>=8000&&sr<=192000&&n>=8&&n<=960000&&sampleBytes.getSize()==8+static_cast<size_t>(n)*8){
     auto s=std::make_unique<sunset::Sample>();s->rate=sr;s->l.resize(n);s->r.resize(n);
     const auto sanitise=[](float v){return std::isfinite(v)?std::clamp(v,-4.0f,4.0f):0.0f;};
     for(int i=0;i<n;++i){s->l[i]=sanitise(stream.readFloat());s->r[i]=sanitise(stream.readFloat());}
     sunset::findTransients(*s);
     publish(std::move(s),tree.getProperty("sampleName").toString());
    }
   }
  }
  tree.removeProperty("sample",nullptr);tree.removeProperty("sampleName",nullptr);state.replaceState(tree);
 }
 juce::String name()const{const std::lock_guard lock(mutex);return importName;}
 juce::AudioProcessorValueTreeState state;rl::License license;
 std::atomic<int> skin{0},favorites{0},preview{-2};
 std::atomic<unsigned> reversePads{0},stampPads{0};
 std::atomic<float> playhead{-1.f};
private:
 bool publish(std::unique_ptr<sunset::Sample> s,juce::String name){
  const std::lock_guard lock(mutex);
  const auto bytes=s->l.size()*2*sizeof(float);
  if(retained+bytes>128u*1024u*1024u)return false;
  auto* const raw=s.get();samples.push_back(std::move(s));retained+=bytes;
  imported.store(raw,std::memory_order_release);importName=std::move(name);return true;
 }
 std::array<sunset::Sample,5> factory{};
 std::vector<std::unique_ptr<sunset::Sample>> samples;
 std::atomic<const sunset::Sample*> imported{nullptr};
 mutable std::mutex mutex;juce::String importName;
 size_t retained=0;std::array<std::atomic<float>*,params.size()> values{};
 sunset::Engine engine;int previewCount=0;double rate=48000;
};

using juce::Colour;using juce::Rectangle;
constexpr float W_UI=780.f,H_UI=690.f;
const Rectangle<float> waveSlot{28.f/W_UI,202.f/H_UI,724.f/W_UI,132.f/H_UI};
class PanelLook final:public juce::LookAndFeel_V4{
public:
 Colour accent{0xffffb95b};
 juce::Image knobBase,knobNeedle,padRest,padSelected,padTriggered;
 int triggeredPad=-1;
 void drawRotarySlider(juce::Graphics& g,int x,int y,int w,int h,float pos,float lo,float hi,juce::Slider& slider)override{
  g.setImageResamplingQuality(juce::Graphics::highResamplingQuality);
  const auto bounds=Rectangle<float>(float(x),float(y),float(w),float(h));
  const auto center=bounds.getCentre();
  const float side=std::min(bounds.getWidth(),bounds.getHeight());
  if(knobBase.isValid()&&knobNeedle.isValid()){
   const auto r=Rectangle<float>(side,side).withCentre(center);
   g.drawImage(knobBase,r,juce::RectanglePlacement::stretchToFit);
   const float angle=juce::jmap(pos,lo,hi)-juce::MathConstants<float>::twoPi;
   g.drawImageTransformed(knobNeedle,juce::AffineTransform::translation(-knobNeedle.getWidth()*.5f,-knobNeedle.getHeight()*.5f)
                          .scaled(side/knobNeedle.getWidth(),side/knobNeedle.getHeight())
                          .rotated(angle).translated(center.x,center.y));
   return;
  }
  const float radius=side*.43f;
  const Rectangle<float> cap(radius*1.65f,radius*1.65f);
  g.setColour(accent);g.fillEllipse(cap.withCentre(center));
 }
 void drawLinearSlider(juce::Graphics& g,int x,int y,int w,int h,float pos,float,float,juce::Slider::SliderStyle,juce::Slider&)override{
  g.setColour(Colour(0xff17110c));g.fillRoundedRectangle(x+w*.5f-4,float(y),8,float(h),4);
  g.setColour(accent.darker(.4f));g.fillRoundedRectangle(x+w*.5f-2,pos,4,std::max(0.0f,y+h-pos),2);
  juce::Rectangle<float> cap(x+w*.5f-13,pos-7,26,14);
  g.setGradientFill(juce::ColourGradient(Colour(0xfff8e6cb),cap.getTopLeft(),Colour(0xff4c4039),cap.getBottomLeft(),false));
  g.fillRoundedRectangle(cap,2);
 }
 void drawButtonBackground(juce::Graphics& g,juce::Button& b,const Colour&,bool hover,bool down)override{
  g.setImageResamplingQuality(juce::Graphics::highResamplingQuality);
  const auto r=b.getLocalBounds().toFloat();
  if(b.getComponentID().startsWith("pad_")){
   const int idx=b.getComponentID().fromFirstOccurrenceOf("pad_",false,false).getIntValue();
   const bool trig=down||(idx==triggeredPad);
   const auto& sprite=trig&&padTriggered.isValid()?padTriggered:(b.getToggleState()&&padSelected.isValid()?padSelected:padRest);
   if(sprite.isValid()){g.drawImage(sprite,r,juce::RectanglePlacement::stretchToFit);return;}
  }
  const auto rr=r.reduced(1);
  g.setColour(b.getToggleState()?accent.withAlpha(.52f):Colour(0xdd1b1316));g.fillRoundedRectangle(rr,5);
  g.setColour(accent.withAlpha(down||hover||b.getToggleState()?.92f:.45f));g.drawRoundedRectangle(rr,5,1.2f);
 }
};
class Editor final:public juce::AudioProcessorEditor,public juce::FileDragAndDropTarget,private juce::Timer{
 using Attach=juce::AudioProcessorValueTreeState::SliderAttachment;
public:
 explicit Editor(Processor& processor):AudioProcessorEditor(processor),p(processor),images{
  load(BinaryData::panel_a_png,BinaryData::panel_a_pngSize),load(BinaryData::panel_b_png,BinaryData::panel_b_pngSize),
  load(BinaryData::panel_c_png,BinaryData::panel_c_pngSize)}{
  for(int i=0;i<7;++i){
   auto& dial=dials[i];dial.setName(juce::String::fromUTF8(params[i+1].name));dial.setTitle(dial.getName());
   dial.setSliderStyle(juce::Slider::RotaryVerticalDrag);dial.setTextBoxStyle(juce::Slider::NoTextBox,false,0,0);
   dial.setPopupDisplayEnabled(true,true,this);addAndMakeVisible(dial);
   links[i]=std::make_unique<Attach>(p.state,params[i+1].id,dial);
   dial.setDoubleClickReturnValue(true,params[i+1].value);dial.onValueChange=[this]{repaint();};
  }
  for(int i=0;i<3;++i)skinMenu.addItem(juce::String::fromUTF8(skins[i]),i+1);
  skinMenu.onChange=[this]{p.skin.store(skinMenu.getSelectedId()-1);applySkin();};
  bank.onChange=[this]{if(bank.getSelectedId()>0)p.set(0,static_cast<float>(bank.getSelectedId()-1));};
  search.setTextToShowWhenEmpty("Rechercher",Colour(0xffaf9aa8));search.onTextChange=[this]{banks();};
  status.setText(juce::String::fromUTF8("16 tranches prêtes • WAV / AIFF"),juce::dontSendNotification);
  status.setFont(juce::Font(juce::FontOptions(12.5f)));
  for(auto* c:std::array<juce::Component*,10>{&skinMenu,&bank,&search,&favorite,&favoritesOnly,&open,&listen,&stop,&license,&status})addAndMakeVisible(*c);
  open.onClick=[this]{choose();};listen.onClick=[this]{p.preview.store(-1);};stop.onClick=[this]{p.preview.store(-3);};
  favorite.onClick=[this]{p.favorites.fetch_xor(1<<p.bank());banks();};
  favoritesOnly.onClick=[this]{banks();};
  license.setVisible(RL_LICENSING!=0);license.onClick=[this]{p.license.showPanel(*this);};p.license.start();
  for(size_t i=0;i<pads.size();++i){
   pads[i].setComponentID("pad_"+juce::String(static_cast<int>(i)));
   pads[i].setLookAndFeel(&panelLook);
   pads[i].setButtonText(juce::String(static_cast<int>(i+1)));
   pads[i].onClick=[this,i]{selectedPad=static_cast<int>(i);triggeredPad=selectedPad;triggerTimer=8;p.preview.store(selectedPad);refreshFromProcessor();};
   addAndMakeVisible(pads[i]);
  }
  addAndMakeVisible(loop);loop.setLookAndFeel(&panelLook);loop.setButtonText(juce::String::fromUTF8("Boucle ∞"));loop.onClick=[this]{p.set(8,p.controls().loop?0:1);refreshFromProcessor();};
  for(auto* button:{&open,&listen,&stop,&favorite,&license,&reverse,&stamp}){
   button->setLookAndFeel(&panelLook);addAndMakeVisible(*button);
  }
  reverse.onClick=[this]{p.reversePads.fetch_xor(1u<<selectedPad);refreshFromProcessor();};
  stamp.onClick=[this]{p.stampPads.fetch_xor(1u<<selectedPad);refreshFromProcessor();};
  reverse.setTooltip("Inverser la lecture de la tranche sélectionnée");
  stamp.setTooltip("Appliquer une saturation douce à la tranche sélectionnée");
  setOpaque(true);setResizable(true,true);
  if(auto* c=getConstrainer())c->setFixedAspectRatio(double(W_UI)/double(H_UI));
  setResizeLimits(520,460,1170,1035);
  {
   int w=780,h=690;
   if(const auto* d=juce::Desktop::getInstance().getDisplays().getPrimaryDisplay()){
    const auto area=d->userArea;
    if(area.getWidth()>0&&area.getHeight()>0){
     const double maxPx=area.getWidth()*area.getHeight()*0.45;
     const double scale=std::min({1.0,std::sqrt(maxPx/(780.0*690.0)),(area.getWidth()*0.90)/780.0,(area.getHeight()*0.88)/690.0});
     w=juce::jlimit(520,780,int(780.0*scale));
     h=std::max(460,juce::roundToInt(w*(double(H_UI)/double(W_UI))));
    }
   }
   setSize(w,h);
  }
  applySkin();refreshFromProcessor();updateTimer();
 }
 ~Editor()override{stopTimer();p.license.closePanel();for(auto& dial:dials)dial.setLookAndFeel(nullptr);for(auto& pad:pads)pad.setLookAndFeel(nullptr);
  for(auto* button:{&loop,&open,&listen,&stop,&favorite,&license,&reverse,&stamp})button->setLookAndFeel(nullptr);}
 void resized()override{
  art=getLocalBounds().reduced(8).toFloat();
  panelLook.accent=Colour(skin==1?0xffe6a3ff:0xffffb95b);
  const auto mount=[this](juce::Component& c,float x,float y,float w,float h){c.setBounds(project({x/W_UI,y/H_UI,w/W_UI,h/H_UI}).toNearestInt());};
  for(int i=0;i<7;++i){
   mount(dials[i],28.f+i*105.f,345.f,94.f,66.f);dials[i].setLookAndFeel(&panelLook);
  }
  for(int i=0;i<16;++i)mount(pads[i],28.f+(i%8)*91.f,468.f+(i/8)*54.f,84.f,46.f);
  mount(skinMenu,500.f,16.f,252.f,32.f);
  mount(open,28.f,160.f,96.f,30.f);mount(search,132.f,160.f,144.f,30.f);
  mount(bank,284.f,160.f,206.f,30.f);mount(favorite,498.f,160.f,32.f,30.f);
  mount(favoritesOnly,538.f,160.f,82.f,30.f);mount(loop,628.f,160.f,124.f,30.f);
  mount(listen,28.f,584.f,90.f,32.f);mount(stop,126.f,584.f,72.f,32.f);
  mount(reverse,206.f,584.f,96.f,32.f);mount(stamp,310.f,584.f,92.f,32.f);
  mount(status,410.f,584.f,342.f,32.f);mount(license,28.f,635.f,98.f,26.f);
 }
 void paint(juce::Graphics& g)override{
  g.fillAll(Colour(0xff140f13));g.setImageResamplingQuality(juce::Graphics::highResamplingQuality);
  g.drawImage(images[skin],art,juce::RectanglePlacement::stretchToFit);
  const Colour accent(skin==1?0xffe6a3ff:0xffffb95b);
  const Colour headerInk(skin==0?0xff2e1c0e:(skin==1?0xffe6a3ff:0xffffd494));
  g.setColour(headerInk);g.setFont(juce::Font(juce::FontOptions(art.getWidth()*.028f,juce::Font::bold)));
  g.drawText("SUNSET SAMPLER",project({28.f/W_UI,14.f/H_UI,320.f/W_UI,36.f/H_UI}),juce::Justification::centredLeft);
  const auto wave=project(waveSlot);
  const auto& peaks=waveform;const auto p0=p.controls();
  const float start=std::min(p0.start,p0.end-.001f),end=std::max(p0.end,p0.start+.001f);
  g.setColour(accent.withAlpha(.20f));
  g.fillRect(wave.getX()+start*wave.getWidth(),wave.getY(),(end-start)*wave.getWidth(),wave.getHeight());
  for(size_t i=0;i<peaks.size();++i){
   const float f=static_cast<float>(i)/peaks.size();g.setColour(accent.withAlpha(f>=start&&f<=end?1.0f:.42f));
   const float x=wave.getX()+f*wave.getWidth(),height=peaks[i]*wave.getHeight()*.76f;
   g.drawLine(x,wave.getCentreY()-height*.5f,x,wave.getCentreY()+height*.5f,1.2f);
  }
  for(float f:{start,end}){
   g.setColour(accent.brighter(.6f));g.drawLine(wave.getX()+f*wave.getWidth(),wave.getY(),wave.getX()+f*wave.getWidth(),wave.getBottom(),1.8f);
  }
  if(waveSource){
   for(int i=0;i<16;++i){
    const float a=std::lerp(start,end,waveSource->cuts[i]),b=std::lerp(start,end,waveSource->cuts[i+1]);
    const float x=wave.getX()+wave.getWidth()*a;
    g.setColour(accent.withAlpha(i==selectedPad?.27f:.10f));g.fillRect(x,wave.getY(),wave.getWidth()*(b-a),i==selectedPad?wave.getHeight():4.f);
    g.setColour(accent.withAlpha(i%4==0?.88f:.42f));g.drawLine(x,wave.getY(),x,wave.getBottom(),i%4==0?1.4f:.8f);
   }
  }
  if(const float ph=p.playhead.load(std::memory_order_relaxed);ph>=0.f){
   const float px=wave.getX()+std::clamp(ph,0.f,1.f)*wave.getWidth();
   g.setColour(Colour(0xdfffffff));
   g.drawLine(px,wave.getY(),px,wave.getBottom(),2.2f);
   juce::Path tri;tri.addTriangle(px-4.5f,wave.getY(),px+4.5f,wave.getY(),px,wave.getY()+6.5f);
   g.fillPath(tri);
  }
  const Colour trayInk=skin==0?Colour(0xff24160b):accent;
  for(int i=0;i<7;++i){
   g.setFont(juce::Font(juce::FontOptions(std::max(12.f,art.getHeight()*.018f),juce::Font::bold)));g.setColour(trayInk);
   g.drawFittedText(dials[i].getName(),project({(28.f+i*105.f)/W_UI,412.f/H_UI,94.f/W_UI,22.f/H_UI}).toNearestInt(),juce::Justification::centred,1);
  }
  g.setColour(trayInk);g.setFont(juce::Font(juce::FontOptions(std::max(12.f,art.getHeight()*.0185f),juce::Font::bold)));
  g.drawText("16 TRANCHES  /  MIDI 36-51",project({28.f/W_UI,442.f/H_UI,360.f/W_UI,20.f/H_UI}),juce::Justification::centredLeft);
  const auto rev=(p.reversePads.load()&(1u<<selectedPad))!=0;
  const auto stmp=(p.stampPads.load()&(1u<<selectedPad))!=0;
  const auto padInfo="Tranche "+juce::String(selectedPad+1).paddedLeft('0',2)
      +(rev?juce::String::fromUTF8(" • Reverse"):"")+(stmp?juce::String::fromUTF8(" • Stamp"):"");
  g.drawText(padInfo,project({400.f/W_UI,442.f/H_UI,352.f/W_UI,20.f/H_UI}),juce::Justification::centredRight);
  rl::paintBadge(g,project({498.f/W_UI,634.f/H_UI,254.f/W_UI,28.f/H_UI}),trayInk,
                 BinaryData::rl_eprouvette_mask_png,BinaryData::rl_eprouvette_mask_pngSize);
 }
 bool isInterestedInFileDrag(const juce::StringArray& files)override{
  return files.size()==1&&juce::File(files[0]).hasFileExtension("wav;aif;aiff");
 }
 void filesDropped(const juce::StringArray& files,int,int)override{
  if(isInterestedInFileDrag(files))importFile(juce::File(files[0]));
 }
 void mouseDown(const juce::MouseEvent& event)override{
  const auto wave=project(waveSlot);
  if(!waveSource||!wave.contains(event.position))return;
  const auto controls=p.controls();
  const float start=std::min(controls.start,controls.end-.001f),end=std::max(controls.end,controls.start+.001f);
  const float offset=((event.position.x-wave.getX())/wave.getWidth()-start)/(end-start);
  if(offset<0||offset>=1)return;
  const auto& cuts=waveSource->cuts;
  selectedPad=static_cast<int>(std::upper_bound(cuts.begin(),cuts.end(),offset)-cuts.begin())-1;
  p.preview.store(selectedPad);refreshFromProcessor();
 }
private:
 void visibilityChanged()override{updateTimer();}
 void parentHierarchyChanged()override{updateTimer();}
 void updateTimer(){if(isShowing())startTimerHz(24);else stopTimer();}
 static juce::Image load(const void* d,int n){return juce::ImageCache::getFromMemory(d,n);}
 Rectangle<float> project(Rectangle<float> r)const{
  return {art.getX()+r.getX()*art.getWidth(),art.getY()+r.getY()*art.getHeight(),r.getWidth()*art.getWidth(),r.getHeight()*art.getHeight()};
 }
 void banks(){
  bank.clear(juce::dontSendNotification);
  const auto query=search.getText().trim();
  for(int i=0;i<6;++i){
   auto name=i==5?p.name():juce::String(names[i]);if(name.isEmpty()||(!query.isEmpty()&&!name.containsIgnoreCase(query)))continue;
   if(favoritesOnly.getToggleState()&&!(p.favorites.load()&(1<<i)))continue;
   bank.addItem(name,i+1);
  }
  bank.setSelectedId(p.bank()+1,juce::dontSendNotification);
 }
 void applySkin(){
  skin=juce::jlimit(0,2,p.skin.load());skinMenu.setSelectedId(skin+1,juce::dontSendNotification);
  const std::string tag=std::array{"a","b","c"}[skin];
  const auto loadNamed=[](const std::string& name){
   for(int i=0;i<BinaryData::namedResourceListSize;++i)if(BinaryData::originalFilenames[i]==name){
    int sz=0;const auto* d=BinaryData::getNamedResource(BinaryData::namedResourceList[i],sz);
    return load(d,sz);
   }
   return juce::Image{};
  };
  panelLook.knobBase=loadNamed("knob_"+tag+"_base.png");
  panelLook.knobNeedle=loadNamed("knob_"+tag+"_needle.png");
  panelLook.padRest=loadNamed("pad_"+tag+"_rest.png");
  panelLook.padSelected=loadNamed("pad_"+tag+"_selected.png");
  panelLook.padTriggered=loadNamed("pad_"+tag+"_triggered.png");
  const Colour favInk(skin==0?0xff24160b:(skin==1?0xffe6a3ff:0xffffb95b));
  favoritesOnly.setColour(juce::ToggleButton::textColourId,favInk);
  favoritesOnly.setColour(juce::ToggleButton::tickColourId,favInk);
  favoritesOnly.setColour(juce::ToggleButton::tickDisabledColourId,favInk.withAlpha(.5f));
  for(auto* m:{&skinMenu,&bank}){
   m->setColour(juce::ComboBox::backgroundColourId,Colour(skin==1?0xff1a0e22:0xff1d140f));
   m->setColour(juce::ComboBox::outlineColourId,panelLook.accent.withAlpha(.65f));
   m->setColour(juce::ComboBox::textColourId,Colour(0xfff5e8d6));
  }
  search.setColour(juce::TextEditor::backgroundColourId,Colour(skin==1?0xff1a0e22:0xff1d140f));
  search.setColour(juce::TextEditor::outlineColourId,panelLook.accent.withAlpha(.55f));
  search.setColour(juce::TextEditor::textColourId,Colour(0xfff5e8d6));
  status.setColour(juce::Label::textColourId,Colour(skin==1?0xffe6a3ff:0xffffd89c));
  status.setColour(juce::Label::backgroundColourId,Colour(skin==1?0xd81a0e22:0xd81d140f));
  status.setColour(juce::Label::outlineColourId,panelLook.accent.withAlpha(.55f));
  resized();repaint();
 }
 void importFile(const juce::File& file){
  const bool success=p.load(file);
  status.setText(juce::String::fromUTF8(success?"Importé":"Import refusé (format, 20 s ou mémoire)"),juce::dontSendNotification);
  banks();
 }
 void choose(){
  chooser=std::make_unique<juce::FileChooser>("Importer un échantillon WAV ou AIFF",juce::File{},"*.wav;*.aif;*.aiff");
  chooser->launchAsync(juce::FileBrowserComponent::openMode|juce::FileBrowserComponent::canSelectFiles,[safe=juce::Component::SafePointer<Editor>(this)](const auto& c){
   if(safe==nullptr)return;
   const auto f=c.getResult();
   if(f!=juce::File{})safe->importFile(f);
   safe->chooser.reset();
  });
 }
 void timerCallback()override{
  if(!isShowing())return;
  refreshFromProcessor();
 }
 void refreshFromProcessor(){
  if(skin!=p.skin.load())applySkin();
  if(const auto* s=p.sample();s!=waveSource){
   waveSource=s;
   const size_t stride=std::max<size_t>(1,s->l.size()/waveform.size());waveform.fill(0);
   for(size_t i=0;i<waveform.size();++i)
    for(size_t j=i*stride;j<std::min(s->l.size(),(i+1)*stride);++j)waveform[i]=std::max(waveform[i],std::abs(s->l[j]));
   banks();
  }
  loop.setToggleState(p.controls().loop,juce::dontSendNotification);
  const auto reversed=p.reversePads.load(),stamped=p.stampPads.load();
  reverse.setToggleState((reversed&(1u<<selectedPad))!=0,juce::dontSendNotification);
  stamp.setToggleState((stamped&(1u<<selectedPad))!=0,juce::dontSendNotification);
  for(size_t i=0;i<pads.size();++i){
   const auto bit=1u<<i;
   pads[i].setToggleState(static_cast<int>(i)==selectedPad,juce::dontSendNotification);
   pads[i].setButtonText(juce::String(static_cast<int>(i+1))+(reversed&bit?" R":"")+(stamped&bit?" S":""));
  }
  if(triggerTimer>0&&--triggerTimer==0)triggeredPad=-1;
  panelLook.triggeredPad=triggeredPad;
  favorite.setButtonText(p.favorites.load()&(1<<p.bank())?"-":"+");repaint();
 }
 PanelLook panelLook;
 Processor& p;
 std::array<juce::Image,3> images;
 std::array<juce::Slider,7> dials;
 std::array<std::unique_ptr<Attach>,7> links;
 std::array<juce::TextButton,16> pads;
 juce::ComboBox skinMenu,bank;
 juce::TextEditor search;
 juce::TextButton open{"Importer"},listen{juce::String::fromUTF8("Écouter")},stop{"Stop"},loop{"Boucle"},favorite{"+"},license{"Licence"},reverse{"Reverse"},stamp{"Stamp"};
 juce::ToggleButton favoritesOnly{"Favoris"};
 juce::Label status;std::unique_ptr<juce::FileChooser> chooser;
 std::array<float,256> waveform{};const sunset::Sample* waveSource=nullptr;
 Rectangle<float> art;int skin=0,selectedPad=0,triggeredPad=-1,triggerTimer=0;
};
juce::AudioProcessorEditor* Processor::createEditor(){return new Editor(*this);}
}
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter(){return new Processor;}
