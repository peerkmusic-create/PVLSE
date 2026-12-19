#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_extra/juce_gui_extra.h>
#include "Meter.h"
#include "Skin.inc"
using namespace juce;
class Spectrum final:public AudioProcessor{
public:
 measure::Engine engine;
 static constexpr int cap=32768;
 std::atomic<float> ring[2][cap]{},readings[12]{};
 std::atomic<unsigned> head{0},colour{0xffef492b};
 std::atomic<int> mode{0},order{13};
 std::atomic<int> slope{2};
 std::atomic<bool> reset{false};
 std::atomic<double> rate{48000};
 Spectrum():AudioProcessor(BusesProperties().withInput("Input",AudioChannelSet::stereo(),true).withOutput("Output",AudioChannelSet::stereo(),true)){clearDisplay();}
 void clearDisplay(){for(int i=0;i<12;i++)readings[i].store(i<9?-240.f:0.f);}
 const String getName()const override{return "Peerk SpanK";}
 bool isBusesLayoutSupported(const BusesLayout& b)const override{auto s=b.getMainInputChannelSet();return s==b.getMainOutputChannelSet()&&(s==AudioChannelSet::mono()||s==AudioChannelSet::stereo());}
 void prepareToPlay(double sr,int)override{rate=sr;engine.init(sr);clearDisplay();head=0;for(auto& row:ring)for(auto& a:row)a.store(0,std::memory_order_relaxed);}
 void releaseResources()override{}
 void processBlock(AudioBuffer<float>& b,MidiBuffer&)override{
  ScopedNoDenormals guard;if(reset.exchange(false)){engine.init(rate);clearDisplay();}
  auto h=head.load();bool stereo=b.getNumChannels()>1;auto l=b.getReadPointer(0),r=b.getReadPointer(stereo?1:0);
  for(int i=0;i<b.getNumSamples();i++,h++){ring[0][h%cap].store(l[i],std::memory_order_relaxed);ring[1][h%cap].store(r[i],std::memory_order_relaxed);
   if(engine.push(l[i],r[i],stereo)){for(int c=0;c<2;c++){readings[c]=measure::db(engine.lastPeak[c]);readings[2+c]=measure::db(engine.rms[c]);readings[4+c]=measure::db(engine.trueMax[c]);readings[10+c]=float(engine.clips[c]);}
    readings[6]=engine.M;readings[7]=engine.S;readings[8]=engine.I;readings[9]=engine.correlation;}}
  head.store(h,std::memory_order_release);
 }
 bool acceptsMidi()const override{return false;}bool producesMidi()const override{return false;}bool isMidiEffect()const override{return false;}
 double getTailLengthSeconds()const override{return 0;}int getNumPrograms()override{return 1;}int getCurrentProgram()override{return 0;}
 void setCurrentProgram(int)override{}const String getProgramName(int)override{return {};}void changeProgramName(int,const String&)override{}
 void getStateInformation(MemoryBlock& b)override{MemoryOutputStream s(b,false);s.writeInt(colour.load());s.writeInt(mode);s.writeInt(order);s.writeInt(slope);}
 void setStateInformation(const void* d,int n)override{if(n<12)return;MemoryInputStream s(d,n,false);colour=unsigned(s.readInt())|0xff000000;mode=jlimit(0,4,s.readInt());order=jlimit(11,15,s.readInt());slope=n>=16?jlimit(0,3,s.readInt()):2;}
 bool hasEditor()const override{return true;}AudioProcessorEditor* createEditor()override;
};
class Screen final:public AudioProcessorEditor,private Timer,private ChangeListener {
 Spectrum& p;Image frame=ImageCache::getFromMemory(chassis,sizeof(chassis));
 ComboBox channels,size,slope;TextButton tint{"COLOUR"},pause{"FREEZE"},reset{"RESET"};
 Component::SafePointer<ColourSelector> picker;
 Path trace;int mouseX=-1;
 Rectangle<int> graph{226,126,528,335};
 Colour accent{0xffef492b},paper{0xffe4e1d7},ink{0xff171918};
 double top()const{return std::min(22000.,p.rate.load()*.5);}
 float fx(double hz)const{return graph.getX()+graph.getWidth()*std::log(hz/20.)/std::log(top()/20.);}
 double hz(int x)const{return 20*std::pow(top()/20.,(x-graph.getX())/double(graph.getWidth()));}
 void changeListenerCallback(ChangeBroadcaster*)override{if(picker)p.colour=picker->getCurrentColour().getARGB();}
 void timerCallback()override{
  if(!pause.getToggleState()){
   int n=1<<p.order.load(),mode=p.mode.load();unsigned end=p.head.load(std::memory_order_acquire);
   std::vector<std::complex<double>> a(n);
   for(int i=0;i<n;i++){int idx=(end-n+i)%Spectrum::cap;double l=p.ring[0][idx].load(std::memory_order_relaxed),r=p.ring[1][idx].load(std::memory_order_relaxed);
    double w=.5-.5*std::cos(2*measure::pi*i/n);
    a[i]=w*(mode==0?std::complex<double>(l,r):std::complex<double>(mode==1?l:mode==2?r:mode==3?(l+r)*.5:(l-r)*.5));}
   measure::transform(a);
   std::vector<double> bins(n/2+1);for(int i=0;i<=n/2;i++){double mag=std::abs(a[i]);if(mode==0){auto mirror=std::conj(a[(n-i)%n]);mag=std::sqrt((std::norm(a[i]+mirror)+std::norm(a[i]-mirror))*.125);} bins[i]=mag*(i==0||i==n/2?2.:4.)/n;}
   trace.clear();for(int x=graph.getX();x<=graph.getRight();x++){double bin=std::clamp(hz(x)*n/p.rate.load(),0.,double(n/2));int k=(int)bin;double v=bins[k]+(bins[std::min(n/2,k+1)]-bins[k])*(bin-k);
    for(int j=int(std::ceil(hz(x-1)*n/p.rate.load()));j<=k;j++)v=std::max(v,bins[j]);
    float y=graph.getY()+graph.getHeight()*(6-std::clamp(measure::db(v)+(std::array<double,4>{0.,3.,4.5,6.}[p.slope.load()]*std::log2(hz(x)/1000.)),-90.,6.))/96.;if(x==graph.getX())trace.startNewSubPath(x,y);else trace.lineTo(x,y);}
  }repaint();
 }
 void label(Graphics& g,String s,int x,int y,int w,int h,float sz,Colour c,bool centre=false){g.setColour(c);g.setFont(Font("Arial",sz,Font::bold));g.drawFittedText(s,x,y,w,h,centre?Justification::centred:Justification::centredLeft,1);}
 String val(int i){float v=p.readings[i];return v<=-200?String("--"):String(v,i>=10?0:i==9?2:1);}
public:
 Screen(Spectrum& proc):AudioProcessorEditor(proc),p(proc){
  channels.addItemList({"STEREO","LEFT","RIGHT","MID","SIDE"},1);channels.setSelectedId(p.mode+1);channels.onChange=[this]{p.mode=channels.getSelectedId()-1;};
  size.addItemList({"FFT 2048","FFT 4096","FFT 8192","FFT 16384","FFT 32768"},1);size.setSelectedId(p.order-10);size.onChange=[this]{p.order=size.getSelectedId()+10;};
  slope.addItemList({"SLOPE 0 dB/oct","SLOPE 3 dB/oct","SLOPE 4.5 dB/oct","SLOPE 6 dB/oct"},1);slope.setSelectedId(p.slope+1);slope.onChange=[this]{p.slope=slope.getSelectedId()-1;};
  pause.setClickingTogglesState(true);reset.onClick=[this]{p.reset=true;};
  tint.onClick=[this]{auto c=std::make_unique<ColourSelector>(ColourSelector::showColourAtTop|ColourSelector::showSliders|ColourSelector::showColourspace);picker=c.get();c->setCurrentColour(Colour(p.colour.load()));c->addChangeListener(this);c->setSize(300,330);CallOutBox::launchAsynchronously(std::move(c),tint.getScreenBounds(),nullptr);};
  for(Component* c:std::array<Component*,6>{&channels,&size,&pause,&tint,&reset,&slope})addAndMakeVisible(c);
  for(auto* b:{&pause,&tint,&reset}){b->setColour(TextButton::buttonColourId,Colour(0xffaaa79e));b->setColour(TextButton::textColourOffId,ink);b->setColour(TextButton::buttonOnColourId,accent);b->setColour(TextButton::textColourOnId,ink);}
  setSize(1000,600);startTimerHz(24);
 }
 ~Screen()override{stopTimer();if(picker)picker->removeChangeListener(this);}
 void resized()override{slope.setBounds(18,310,164,32);channels.setBounds(268,20,169,38);size.setBounds(439,20,169,38);tint.setBounds(611,20,169,38);pause.setBounds(783,20,178,38);reset.setBounds(337,540,128,28);}
 void mouseMove(const MouseEvent& e)override{mouseX=graph.contains(e.getPosition())?e.x:-1;}
 void mouseExit(const MouseEvent&)override{mouseX=-1;}
 void paint(Graphics& g)override{
  g.drawImage(frame,getLocalBounds().toFloat());g.setColour(ink);g.fillRect(18,8,222,60);label(g,"Peerk",46,6,170,34,34,paper);label(g,"SpanK",46,33,180,33,32,paper);
  label(g,"01",18,120,153,66,64,ink);label(g,"SPECTRUM",18,186,155,38,25,ink);
  label(g,"FFT ANALYSER",18,237,155,22,13,ink);label(g,String(p.rate.load()/1000.,1)+" kHz",18,265,138,24,18,ink);
  label(g,"FREQUENCY  /  Hz",215,88,250,25,15,paper);label(g,"AMPLITUDE  /  dBFS",558,88,193,25,13,paper);
  g.setColour(Colour(0xff101413));g.fillRect(graph.expanded(2));
  for(int db=0;db>=-90;db-=12){int y=graph.getY()+int((6-db)*graph.getHeight()/96.);g.setColour(Colour(0xff363b38));g.drawHorizontalLine(y,graph.getX(),graph.getRight());label(g,String(db),187,y-9,35,17,11,paper,true);}
  for(int f:{20,50,100,200,500,1000,2000,5000,10000,20000})if(f<=top()){int x=int(fx(f));g.setColour(Colour(0xff363b38));g.drawVerticalLine(x,graph.getY(),graph.getBottom());label(g,f>=1000?String(f/1000)+"k":String(f),x-18,464,36,18,11,paper,true);}
  if(!trace.isEmpty()){
   Path area(trace);
   area.lineTo(graph.getRight(),graph.getBottom());
   area.lineTo(graph.getX(),graph.getBottom());
   area.closeSubPath();
   g.setColour(Colour(p.colour.load()).withAlpha(0.30f));
   g.fillPath(area);
  }
  g.setColour(Colour(p.colour.load()));g.strokePath(trace,PathStrokeType(1.8f));if(mouseX>=0){g.setColour(paper.withAlpha(.65f));g.drawVerticalLine(mouseX,graph.getY(),graph.getBottom());label(g,String(hz(mouseX),1)+" Hz",600,491,150,20,15,paper);}
  label(g,"LUFS",197,493,65,23,15,paper);int x=263;for(int i=6;i<=8;i++){label(g,String(i==6?"M  ":i==7?"S  ":"I  ")+val(i),x,489,110,32,19,accent);x+=112;}
  g.setColour(ink);g.fillRect(326,527,342,55);label(g,"CORR   "+val(9),497,535,160,33,19,paper);
  g.setColour(ink);g.fillRect(800,92,185,482);label(g,"LEVEL",813,98,140,28,19,paper);label(g,"L",847,127,47,20,13,paper,true);label(g,"R",917,127,47,20,13,paper,true);
  for(int c=0;c<2;c++)for(int j=0;j<40;j++){float threshold=-1.5f*j;g.setColour(p.readings[c]>=threshold?Colour::fromHSV(.32f*std::min(1.f,j/14.f),.92f,.97f,1.f):Colour(0xff343733));g.fillRect(851+70*c,151+4*j,38,3);}
  int y=328;for(int i:{0,2,4,10}){label(g,i==0?"SAMPLE PEAK   dBFS":i==2?"RMS   dBFS":i==4?"TRUE PEAK MAX   dBTP":"FULL-SCALE SAMPLES",812,y,163,16,12,paper);for(int c=0;c<2;c++)label(g,val(i+c),810+82*c,y+17,80,27,21,accent,true);y+=56;}
 }
};
AudioProcessorEditor* Spectrum::createEditor(){return new Screen(*this);}
AudioProcessor* JUCE_CALLTYPE createPluginFilter(){return new Spectrum();}
