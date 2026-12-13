#include <juce_audio_utils/juce_audio_utils.h>
#include "BinaryData.h"
#include "RLLicense.h"
#include "../../common/brand/RoomLabsBadge.h"
#include "Sampler.h"
#include <mutex>

namespace {
constexpr std::array names{"Beach Keys","Golden Hour Piano","Sunset Plucks","Twilight Pads","Cassette Coast","Import"};
constexpr std::array skins{"Tape Beach","Night Pads","Sun Deck"};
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
 void releaseResources()override{}void reset()override{engine.stopAll(true);previewCount=0;}
 void processBlock(juce::AudioBuffer<float>& buffer,juce::MidiBuffer& midi)override{
  juce::ScopedNoDenormals no;
  buffer.clear();if(buffer.getNumChannels()<1||!license.allowed())return;
  const auto p=controls();const auto* source=sample();
  const int demo=preview.exchange(-2);
  if(demo==-3){engine.stop(60,0);previewCount=0;}
  if(demo>=-1){engine.start(*source,60,0,.8f,p,demo);previewCount=static_cast<int>(rate*.8);}
  auto it=midi.begin();const auto end=midi.end();
  for(int i=0;i<buffer.getNumSamples();++i){
   while(it!=end&&(*it).samplePosition<=i){
    const auto data=*it;++it;if(data.numBytes>3)continue;
    const auto m=data.getMessage();
    if(m.isNoteOn()) engine.start(*source,m.getNoteNumber(),m.getChannel(),m.getFloatVelocity(),p);
    else if(m.isNoteOff()) engine.stop(m.getNoteNumber(),m.getChannel());
    else if(m.isAllNotesOff()||m.isAllSoundOff())engine.stopAll(m.isAllSoundOff());
   }
   if(previewCount>0&&--previewCount==0)engine.stop(60,0);
   const auto x=engine.tick(p);
   if(buffer.getNumChannels()==1)buffer.setSample(0,i,(x[0]+x[1])*.5f);
   else{buffer.setSample(0,i,x[0]);buffer.setSample(1,i,x[1]);}
  }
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
  if(!publish(std::move(s),file.getFileNameWithoutExtension()))return false;
  set(0,5);return true;
 }
 void getStateInformation(juce::MemoryBlock& block)override{
  auto tree=state.copyState();tree.setProperty("skin",skin.load(),nullptr);tree.setProperty("fav",favorites.load(),nullptr);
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
     publish(std::move(s),tree.getProperty("sampleName").toString());
    }
   }
  }
  tree.removeProperty("sample",nullptr);tree.removeProperty("sampleName",nullptr);state.replaceState(tree);
 }
 juce::String name()const{const std::lock_guard lock(mutex);return importName;}
 juce::AudioProcessorValueTreeState state;rl::License license;
 std::atomic<int> skin{0},favorites{0},preview{-2};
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
struct Scene{std::array<juce::Point<float>,4> knobs;Rectangle<float> wave,loop,pads;};
const std::array scenes{
 Scene{{{{.170f,.754f},{.379f,.754f},{.600f,.754f},{0,0}}},{.057f,.435f,.887f,.190f},{.768f,.711f,.107f,.065f},{}},
 Scene{{{{.451f,.640f},{.603f,.640f},{.750f,.640f},{0,0}}},{.046f,.199f,.907f,.276f},{.857f,.604f,.105f,.068f},{.043f,.526f,.308f,.326f}},
 Scene{{{{.109f,.750f},{.228f,.750f},{.354f,.750f},{.725f,.777f}}},{.050f,.430f,.900f,.181f},{.441f,.708f,.095f,.074f},{}}
};
class PanelLook final:public juce::LookAndFeel_V4{
public:
 Colour accent{0xffffb95b};
 void drawRotarySlider(juce::Graphics& g,int x,int y,int w,int h,float pos,float lo,float hi,juce::Slider&)override{
  const auto center=juce::Point<float>(x+w*.5f,y+h*.5f);
  const float radius=std::min(w,h)*.43f;
  juce::Path arc;
  arc.addCentredArc(center.x,center.y,radius,radius,0,lo,juce::jmap(pos,lo,hi),true);
  g.setColour(accent);g.strokePath(arc,juce::PathStrokeType(2));
  const float angle=juce::jmap(pos,lo,hi);
  const juce::Point<float> axis(std::sin(angle),-std::cos(angle));
  g.drawLine({center+axis*radius*.68f,center+axis*radius},2.1f);
 }
 void drawLinearSlider(juce::Graphics& g,int x,int y,int w,int h,float pos,float,float,juce::Slider::SliderStyle,juce::Slider&)override{
  g.setColour(Colour(0xff17110c));g.fillRoundedRectangle(x+w*.5f-4,float(y),8,float(h),4);
  g.setColour(accent.darker(.4f));g.fillRoundedRectangle(x+w*.5f-2,pos,4,std::max(0.0f,y+h-pos),2);
  juce::Rectangle<float> cap(x+w*.5f-13,pos-7,26,14);
  g.setGradientFill(juce::ColourGradient(Colour(0xfff8e6cb),cap.getTopLeft(),Colour(0xff4c4039),cap.getBottomLeft(),false));
  g.fillRoundedRectangle(cap,2);
 }
 void drawButtonBackground(juce::Graphics& g,juce::Button& b,const Colour&,bool hover,bool down)override{
  const auto r=b.getLocalBounds().toFloat().reduced(1);
  g.setColour(accent.withAlpha(down||b.getToggleState()?.62f:hover?.42f:.16f));g.fillRoundedRectangle(r,4);
  g.setColour(accent.withAlpha(hover?.82f:.36f));g.drawRoundedRectangle(r,4,1);
 }
};
class Editor final:public juce::AudioProcessorEditor,private juce::Timer{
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
  for(int i=0;i<3;++i)skinMenu.addItem(skins[i],i+1);
  skinMenu.onChange=[this]{p.skin.store(skinMenu.getSelectedId()-1);applySkin();};
  bank.onChange=[this]{if(bank.getSelectedId()>0)p.set(0,static_cast<float>(bank.getSelectedId()-1));};
  search.setTextToShowWhenEmpty("Rechercher",Colour(0xffaf9aa8));search.onTextChange=[this]{banks();};
  for(auto* c:std::array<juce::Component*,10>{&skinMenu,&bank,&search,&favorite,&favoritesOnly,&open,&listen,&stop,&license,&status})addAndMakeVisible(*c);
  open.onClick=[this]{choose();};listen.onClick=[this]{p.preview.store(-1);};stop.onClick=[this]{p.preview.store(-3);};
  favorite.onClick=[this]{p.favorites.fetch_xor(1<<p.bank());banks();};
  favoritesOnly.onClick=[this]{banks();};
  license.setVisible(RL_LICENSING!=0);license.onClick=[this]{p.license.showPanel(*this);};p.license.start();
  for(size_t i=0;i<pads.size();++i){
   pads[i].setLookAndFeel(&panelLook);
   pads[i].setButtonText(juce::String(static_cast<int>(i+1)));pads[i].onClick=[this,i]{p.preview.store(static_cast<int>(i));};
   addChildComponent(pads[i]);
  }
  addAndMakeVisible(loop);loop.setLookAndFeel(&panelLook);loop.setButtonText(juce::String::fromUTF8("∞"));loop.onClick=[this]{p.set(8,p.controls().loop?0:1);timerCallback();};
  setResizable(true,true);setResizeLimits(470,540,1000,1040);setSize(655,690);
  applySkin();timerCallback();startTimerHz(16);
 }
 ~Editor()override{stopTimer();p.license.closePanel();for(auto& dial:dials)dial.setLookAndFeel(nullptr);for(auto& pad:pads)pad.setLookAndFeel(nullptr);loop.setLookAndFeel(nullptr);}
 void resized()override{
  auto content=getLocalBounds().withTrimmedBottom(124).toFloat();
  panelLook.accent=Colour(skin==1?0xffe6a3ff:0xffffb95b);
  const auto& im=images[skin];
  const float w=std::min(content.getWidth(),content.getHeight()*im.getWidth()/im.getHeight());
  art=Rectangle<float>(w,w*im.getHeight()/im.getWidth()).withCentre(content.getCentre());
  const auto& s=scenes[skin];
  for(int i=0;i<7;++i){
   auto& knob=dials[i];const auto point=i<4?s.knobs[i]:juce::Point<float>{};
   if(point.x>0){
    const float size=art.getWidth()*(skin==2&&i==3?.22f:(skin==0?.104f:.088f));
    knob.setBounds(Rectangle<float>(size,size).withCentre({art.getX()+point.x*art.getWidth(),art.getY()+point.y*art.getHeight()}).toNearestInt());
    if(skin==2&&i<3)knob.setBounds(Rectangle<float>(size*.64f,art.getHeight()*.235f)
       .withCentre({art.getX()+point.x*art.getWidth(),art.getY()+.786f*art.getHeight()}).toNearestInt());
    knob.setSliderStyle(skin==2&&i<3?juce::Slider::LinearVertical:juce::Slider::RotaryVerticalDrag);
    knob.setLookAndFeel(&panelLook);
   }else{
    knob.setSliderStyle(juce::Slider::RotaryVerticalDrag);
    knob.setBounds(9+(i-3)*getWidth()/4,static_cast<int>(content.getBottom())+66,31,31);
    knob.setLookAndFeel(&panelLook);
   }
  }
  loop.setBounds(project(s.loop).toNearestInt());
  loop.setTooltip("Activer la lecture en boucle");
  for(int i=0;i<16;++i){
   pads[i].setVisible(skin==1);
   pads[i].setBounds(project({s.pads.getX()+(i%4)*s.pads.getWidth()/4,s.pads.getY()+(i/4)*s.pads.getHeight()/4,
                                s.pads.getWidth()/4,s.pads.getHeight()/4}).toNearestInt().reduced(2));
  }
  const int y=static_cast<int>(content.getBottom()),w0=getWidth();
  skinMenu.setBounds(6,y+4,110,24);search.setBounds(122,y+4,w0/4,24);bank.setBounds(128+w0/4,y+4,w0-254-w0/4,24);
  favorite.setBounds(w0-122,y+4,33,24);favoritesOnly.setBounds(w0-84,y+4,80,24);
  open.setBounds(6,y+34,108,24);listen.setBounds(120,y+34,78,24);stop.setBounds(204,y+34,52,24);
  license.setBounds(262,y+34,58,24);status.setBounds(326,y+34,w0-334,24);
 }
 void paint(juce::Graphics& g)override{
  g.fillAll(Colour(0xff191317));g.setImageResamplingQuality(juce::Graphics::highResamplingQuality);
  g.drawImage(images[skin],art);
  const Colour accent(skin==1?0xffe6a3ff:0xffffb95b);
  const auto wave=project(scenes[skin].wave);
  g.setColour(Colour(0xff20141b));g.fillRoundedRectangle(wave,4);
  const auto& peaks=waveform;const auto p0=p.controls();
  const float start=std::min(p0.start,p0.end-.001f),end=std::max(p0.end,p0.start+.001f);
  g.setColour(accent.withAlpha(.22f));
  g.fillRect(wave.getX()+start*wave.getWidth(),wave.getY(),(end-start)*wave.getWidth(),wave.getHeight());
  for(size_t i=0;i<peaks.size();++i){
   const float f=static_cast<float>(i)/peaks.size();g.setColour(accent.withAlpha(f>=start&&f<=end?1.0f:.48f));
   const float x=wave.getX()+f*wave.getWidth(),height=peaks[i]*wave.getHeight()*.7f;
   g.drawLine(x,wave.getCentreY()-height*.5f,x,wave.getCentreY()+height*.5f,1);
  }
  for(float f:{start,end}){
   g.setColour(accent.brighter(.6f));g.drawLine(wave.getX()+f*wave.getWidth(),wave.getY(),wave.getX()+f*wave.getWidth(),wave.getBottom(),1.7f);
  }
  for(int i=0;i<7;++i)if(i>=4||scenes[skin].knobs[i].x==0){
   const auto b=dials[i].getBounds();g.setFont(12);g.setColour(accent);
   g.drawText(dials[i].getName(),b.getRight()+2,b.getY(),getWidth()/8-10,24,juce::Justification::centredLeft);
  }
  rl::paintBadge(g,getLocalBounds().removeFromBottom(21).reduced(9,1).toFloat(),accent,
                 BinaryData::rl_eprouvette_mask_png,BinaryData::rl_eprouvette_mask_pngSize);
 }
private:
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
 void applySkin(){skin=juce::jlimit(0,2,p.skin.load());skinMenu.setSelectedId(skin+1,juce::dontSendNotification);resized();repaint();}
 void choose(){
  chooser=std::make_unique<juce::FileChooser>("Importer un échantillon WAV ou AIFF",juce::File{},"*.wav;*.aif;*.aiff");
  chooser->launchAsync(juce::FileBrowserComponent::openMode|juce::FileBrowserComponent::canSelectFiles,[safe=juce::Component::SafePointer<Editor>(this)](const auto& c){
   if(safe==nullptr)return;
   const auto f=c.getResult();
   if(f!=juce::File{}){
    const bool success=safe->p.load(f);
    safe->status.setText(juce::String::fromUTF8(success?"Importé":"Import refusé (format, 20 s ou mémoire)"),juce::dontSendNotification);
    safe->banks();
   }
   safe->chooser.reset();
  });
 }
 void timerCallback()override{
  if(skin!=p.skin.load())applySkin();
  if(const auto* s=p.sample();s!=waveSource){
   waveSource=s;
   const size_t stride=std::max<size_t>(1,s->l.size()/waveform.size());waveform.fill(0);
   for(size_t i=0;i<waveform.size();++i)
    for(size_t j=i*stride;j<std::min(s->l.size(),(i+1)*stride);++j)waveform[i]=std::max(waveform[i],std::abs(s->l[j]));
   banks();
  }
  loop.setToggleState(p.controls().loop,juce::dontSendNotification);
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
 juce::TextButton open{"Importer"},listen{juce::String::fromUTF8("Écouter")},stop{"Stop"},loop{"Boucle"},favorite{"+"},license{"Licence"};
 juce::ToggleButton favoritesOnly{"Favoris"};
 juce::Label status;std::unique_ptr<juce::FileChooser> chooser;
 std::array<float,256> waveform{};const sunset::Sample* waveSource=nullptr;
 Rectangle<float> art;int skin=0;
};
juce::AudioProcessorEditor* Processor::createEditor(){return new Editor(*this);}
}
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter(){return new Processor;}
