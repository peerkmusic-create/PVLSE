
#include "Engine.h"
#include "MockupImage.h"
#include "UiFont.h"
using namespace juce;
class Processor:public AudioProcessor {
public:
 AudioProcessorValueTreeState state; Engine engine; double clock=0; std::atomic<double> displayBpm{130}; std::array<std::atomic<float>,512> waveLo{},waveHi{}; std::atomic<float> playPosition{0},displaySeconds{0}; std::atomic<bool> displayLoop{false}; int displaySamples=0;
 void updateWave(double bpm,int div,bool reverse){
  const int size=(int)engine.ring[0].size(); if(size==0)return;
  const int bar=(int)std::llround(engine.sr*60/std::clamp(bpm,20.0,400.0)*4);
  const bool looping=engine.active;
  const int n=looping?std::max(1,std::min(engine.captured,bar/(1<<std::min(7,div+engine.roll)))):std::min(engine.valid,bar);
  displaySeconds.store(n/(float)engine.sr);
  const int first=looping?(engine.start+engine.captured-n)%size:(engine.head-n+size)%size;
  for(int i=0;i<512;++i){float lo=0,hi=0;int a=i*n/512,b=std::min(n,std::max(a+1,(i+1)*n/512));
   for(int j=a;j<b;++j){int idx=(first+j)%size;for(int c=0;c<2;++c){float v=engine.ring[c][idx];lo=std::min(lo,v);hi=std::max(hi,v);}}
   waveLo[i].store(lo,std::memory_order_relaxed);waveHi[i].store(hi,std::memory_order_relaxed);
  }
  float pos=n>0?(engine.pos%n)/(float)n:0;playPosition.store(looping?(reverse?1-pos:pos):1);displayLoop.store(looping);
 }
 static AudioProcessorValueTreeState::ParameterLayout layout(){AudioProcessorValueTreeState::ParameterLayout p;
 p.add(std::make_unique<AudioParameterBool>(ParameterID{"loop",1},"Loop",false));
 p.add(std::make_unique<AudioParameterInt>(ParameterID{"division",1},"Division",0,7,2));
 p.add(std::make_unique<AudioParameterInt>(ParameterID{"quant",1},"Quantization (0 free)",0,6,3));
 for(auto id:{"reverse","roll","hold","bypass"})p.add(std::make_unique<AudioParameterBool>(ParameterID{id,1},id,false));
 p.add(std::make_unique<AudioParameterFloat>(ParameterID{"wet",1},"Dry Wet",0.f,1.f,1.f));
 p.add(std::make_unique<AudioParameterFloat>(ParameterID{"fade",1},"Fade ms",1.f,30.f,5.f));
 p.add(std::make_unique<AudioParameterFloat>(ParameterID{"gain",1},"Output dB",-24.f,6.f,0.f));return p;}
 Processor():AudioProcessor(BusesProperties().withInput("Input",AudioChannelSet::stereo(),true).withOutput("Output",AudioChannelSet::stereo(),true)),state(*this,nullptr,"LOOPER",layout()){}
 float v(const char* id){return state.getRawParameterValue(id)->load();}
 void set(const char* id,float val){auto* p=state.getParameter(id);p->beginChangeGesture();p->setValueNotifyingHost(p->convertTo0to1(val));p->endChangeGesture();}
 const String getName()const override{return "LOOPEERK";}bool acceptsMidi()const override{return false;}bool producesMidi()const override{return false;}double getTailLengthSeconds()const override{return 0;}
 int getNumPrograms()override{return 1;}int getCurrentProgram()override{return 0;}void setCurrentProgram(int)override{}const String getProgramName(int)override{return "Default";}void changeProgramName(int,const String&)override{}
 void prepareToPlay(double s,int)override{engine.prepare(s);clock=0;}void releaseResources()override{}
 bool isBusesLayoutSupported(const BusesLayout& b)const override{return b.getMainInputChannelSet()==b.getMainOutputChannelSet() && (b.getMainOutputChannelSet()==AudioChannelSet::mono()||b.getMainOutputChannelSet()==AudioChannelSet::stereo());}
 void processBlock(AudioBuffer<float>& b,MidiBuffer&)override{ScopedNoDenormals nd;double bpm=130,beat=clock;bool playing=true;if(auto* ph=getPlayHead())if(auto t=ph->getPosition()){bpm=t->getBpm().orFallback(130);beat=t->getPpqPosition().orFallback(clock);playing=t->getIsPlaying();}
 displayBpm.store(bpm); const bool gate=v("loop")>.5f&&playing; const int division=(int)v("division"),quantisation=(int)v("quant"); const bool reverse=v("reverse")>.5f, autoRoll=v("roll")>.5f, bypassed=v("bypass")>.5f; const float mix=v("wet"),fadeMs=v("fade"),gainLinear=Decibels::decibelsToGain(v("gain"));for(int i=0;i<b.getNumSamples();++i){float l=b.getSample(0,i),r=b.getSample(b.getNumChannels()>1?1:0,i);
 auto o=engine.tick(l,r,beat,bpm,gate,division,quantisation,reverse,autoRoll,mix,fadeMs,gainLinear,bypassed);b.setSample(0,i,o[0]);if(b.getNumChannels()>1)b.setSample(1,i,o[1]);beat+=bpm/(60*getSampleRate());}clock=beat;displaySamples+=b.getNumSamples();if(displaySamples>=getSampleRate()/30){displaySamples=0;updateWave(bpm,division,reverse);}}
 void getStateInformation(MemoryBlock& b)override{auto xml=state.copyState().createXml();copyXmlToBinary(*xml,b);}
 void setStateInformation(const void* d,int n)override{if(auto xml=getXmlFromBinary(d,n))if(xml->hasTagName("LOOPER"))state.replaceState(ValueTree::fromXml(*xml));}
 bool hasEditor()const override{return true;}AudioProcessorEditor* createEditor()override;
};
class Editor:public AudioProcessorEditor,private Timer {
 Processor& p; Image art=ImageFileFormat::loadFrom(mockupPng,sizeof(mockupPng));
 Image cap; float capAngle=0; String dragging; float dragStart=0; int startY=0; bool holding=false;
 Colour ink{0xff111210},paper{0xffe6e3dc},green{0xff087907};
 Rectangle<int> area(int x,int y,int w,int h){return {x,y,w,h};}
 Point<int> point(const MouseEvent& e){return {(int)(e.x*1536.f/getWidth()),(int)(e.y*1024.f/getHeight())};}
 bool hit(Point<int> q,int x,int y,int w,int h){return area(x,y,w,h).contains(q);}
 void clean(Graphics& g,int x,int y,int w,int h){g.setColour(paper);g.fillRect(x,y,w,h);}
 void text(Graphics& g,String s,int x,int y,int w,int h,float fs,Colour col,Justification j=Justification::centredLeft){g.setColour(col);static const auto face=Typeface::createSystemTypefaceFor(uiFont,sizeof(uiFont));g.setFont(Font(face).withHeight(fs));g.drawText(s,x,y,w,h,j);}
 void box(Graphics& g,int x,int y,int w,int h,bool active,String label,float fs=32){g.setColour(active?ink:paper);g.fillRect(x,y,w,h);g.setColour(ink);g.drawRect(x,y,w,h,2);text(g,label,x,y,w,h,fs,active?paper:ink,Justification::centred);}
 void toggle(Graphics& g,int y,bool active){clean(g,1406,y-2,101,54);g.setColour(active?green:ink);g.fillRoundedRectangle(1415.f,(float)y,83.f,42.f,21.f);g.setColour(paper);g.fillEllipse(active?1460.f:1420.f,y+5.f,32.f,32.f);}
 void edit(const char* id,float value){p.set(id,value);repaint();}
public:
 Editor(Processor& proc):AudioProcessorEditor(proc),p(proc){setSize(1152,768);setResizable(true,true);setResizeLimits(768,512,1536,1024);if(auto* c=getConstrainer())c->setFixedAspectRatio(1.5);setWantsKeyboardFocus(true);
  cap=Image(Image::ARGB,480,480,true);{Graphics cg(cap);cg.drawImage(art, -119,-340,1536,1024,0,0,art.getWidth(),art.getHeight());}
  for(int y=0;y<480;++y)for(int x=0;x<480;++x){float r=std::hypot(x-239.5f,y-239.5f);cap.setPixelAt(x,y,cap.getPixelAt(x,y).withMultipliedAlpha(jlimit(0.f,1.f,(240-r)/2)));}
  capAngle=(p.v("division")-2)*.32f;startTimerHz(60);}
 ~Editor()override{if(holding)p.set("loop",0);}
 void timerCallback()override{float target=(p.v("division")-2)*.32f;capAngle+=(target-capAngle)*.35f;if(std::abs(target-capAngle)<.001f)capAngle=target;repaint();}
 void paint(Graphics& g)override{
  g.addTransform(AffineTransform::scale(getWidth()/1536.f,getHeight()/1024.f));g.drawImage(art,0,0,1536,1024,0,0,art.getWidth(),art.getHeight());
  clean(g,75,11,1385,69);text(g,"LOOPEERK",94,6,505,76,71,ink);
  clean(g,1190,20,268,48);
  clean(g,70,280,246,39);text(g,"LENGTH",76,278,245,42,38,ink);
  clean(g,758,281,370,40);text(g,"DIVISION",766,277,500,47,38,ink);
  clean(g,758,428,300,44);text(g,"MODE",766,426,350,45,38,ink);
  clean(g,758,716,540,49);text(g,"QUANTIZATION",766,716,540,48,35,ink);
  clean(g,745,926,230,50);text(g,"FADE",754,927,130,47,28,ink);
  clean(g,1037,926,231,50);text(g,"OUTPUT",1043,927,160,47,28,ink);
  // Live waveform and transport display replace the illustrative buffer.
  g.setColour(ink);g.fillRect(13,84,1510,185);text(g,"BUFFER",36,87,650,45,38,paper);
  text(g,String(p.displayBpm.load(),2)+" BPM",1080,88,244,44,33,paper,Justification::centredRight);
  g.setColour(green);g.fillRect(1375,93,126,34);text(g,"SYNC",1375,90,126,39,28,ink,Justification::centred);
  g.setColour(paper.withAlpha(.65f));g.drawLine(35,135,1501,135,1);
  for(int i=0;i<4;++i){int x=36+i*366;g.drawLine((float)x,145,(float)x,170,1);text(g,String(i*p.displaySeconds.load()/4,2)+" s",x+20,137,160,30,20,paper);}
  if(p.displayLoop.load()){g.setColour(green.withAlpha(.15f));g.fillRect(36,174,1464,83);}
  g.setColour(paper);for(int i=0;i<512;++i){float x=36+i*1464.f/511;float hi=jlimit(-1.f,1.f,p.waveHi[i].load()),lo=jlimit(-1.f,1.f,p.waveLo[i].load());g.drawLine(x,215-hi*40,x,215-lo*40,2.f);}
  if(p.displayLoop.load()){float x=36+p.playPosition.load()*1464;g.setColour(Colour(0xff36db21));g.drawLine(x,174,x,257,2);}
  // Rotate the photographic cap itself around its centre, including its printed star.
  {Graphics::ScopedSaveState saved(g);Path disk;disk.addEllipse(119,340,480,480);g.reduceClipRegion(disk);g.setColour(paper);g.fillRect(119,340,480,480);g.setImageResamplingQuality(Graphics::highResamplingQuality);g.drawImageTransformed(cap,AffineTransform::translation(-240,-240).rotated(capAngle).translated(359,580));}
  float angle=capAngle;g.setColour(paper);g.drawLine(359+std::sin(angle)*220,580-std::cos(angle)*220,359+std::sin(angle)*245,580-std::cos(angle)*245,7);
  clean(g,241,824,213,77);text(g,"1/"+String(1<<(int)p.v("division")),235,820,230,82,75,ink,Justification::centred);
  for(int i=0;i<8;++i)box(g,720+i*99,336,99,64,(int)p.v("division")==i,"1/"+String(1<<i));
  box(g,724,481,388,60,p.v("hold")>.5f,"HOLD",38);box(g,1112,481,396,60,p.v("hold")<.5f,"LATCH",38);
  toggle(g,578,p.v("reverse")>.5f);toggle(g,646,p.v("roll")>.5f);
  int q=(int)p.v("quant");box(g,1342,718,166,46,false,q==0?"FREE":"1/"+String(1<<(q-1)),32);
  clean(g,745,829,767,51);g.setColour(green);g.fillRect(754,844,626,19);int wx=754+(int)(626*p.v("wet"));g.setColour(paper);g.fillRect(wx-10,833,22,42);g.setColour(ink);g.drawRect(wx-10,833,22,42,3);text(g,String((int)(p.v("wet")*100))+"%",1400,830,107,48,33,ink,Justification::centredRight);
  text(g,String((int)p.v("fade"))+" ms",877,927,94,47,27,ink,Justification::centredRight);text(g,String(p.v("gain"),1)+" dB",1180,927,80,47,23,ink,Justification::centredRight);
  g.setColour(paper);g.fillRect(1470,934,30,32);g.setColour(ink);g.drawRect(1468,932,34,36,3);if(p.v("bypass")>.5f){g.drawLine(1473,938,1497,962,3);g.drawLine(1497,938,1473,962,3);}
  bool active=p.v("loop")>.5f;g.setColour(active?Colour(0xff0ba409):Colour(0xff075d06));g.fillRect(36,916,537,79);g.setColour(paper);g.drawArrow(Line<float>(62,955,112,955),3,14,14);text(g,"LOOP",143,914,414,79,69,paper);
  g.setColour(active?Colour(0xff35d416):Colour(0xff155112));g.fillRect(610,939,31,30);
 }
 void mouseDown(const MouseEvent& e)override{
  auto q=point(e);dragging.clear();
  if(hit(q,36,916,537,79)){if(p.v("hold")>.5f){holding=true;edit("loop",1);}else edit("loop",1-p.v("loop"));return;}
  if(hit(q,720,336,792,64)){edit("division",jlimit(0,7,(q.x-720)/99));return;}
  if(hit(q,724,481,784,60)){edit("hold",q.x<1112?1:0);return;}
  if(hit(q,710,566,801,65)){edit("reverse",1-p.v("reverse"));return;}
  if(hit(q,710,635,801,65)){edit("roll",1-p.v("roll"));return;}
  if(hit(q,1342,718,166,46)){PopupMenu m;m.addItem(1,"FREE");for(int i=0;i<6;++i)m.addItem(i+2,"1/"+String(1<<i));m.showMenuAsync(PopupMenu::Options().withTargetComponent(this),[safe=Component::SafePointer<Editor>(this)](int n){if(safe&&n)safe->edit("quant",(float)(n-1));});return;}
  if(hit(q,1290,920,220,70)){edit("bypass",1-p.v("bypass"));return;}
  if(hit(q,95,325,530,493))dragging="division";
  else if(hit(q,745,824,765,60))dragging="wet";
  else if(hit(q,745,920,230,70))dragging="fade";
  else if(hit(q,1040,920,228,70))dragging="gain";
  if(dragging.isNotEmpty()){dragStart=p.v(dragging.toRawUTF8());startY=q.y;mouseDrag(e);}
 }
 void mouseDrag(const MouseEvent& e)override{auto q=point(e);float d=(startY-q.y)*.01f;if(dragging=="wet")edit("wet",jlimit(0.f,1.f,(q.x-754)/626.f));else if(dragging=="division")edit("division",jlimit(0.f,7.f,std::round(dragStart+d*4)));else if(dragging=="fade")edit("fade",jlimit(1.f,30.f,dragStart+d*10));else if(dragging=="gain")edit("gain",jlimit(-24.f,6.f,dragStart+d*10));}
 void mouseUp(const MouseEvent&)override{if(holding){holding=false;edit("loop",0);}dragging.clear();}
};
AudioProcessorEditor* Processor::createEditor(){return new Editor(*this);}AudioProcessor* JUCE_CALLTYPE createPluginFilter(){return new Processor();}
