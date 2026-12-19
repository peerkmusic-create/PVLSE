#include <juce_audio_processors/juce_audio_processors.h>
#include "Engine.h"
#include <atomic>
using namespace juce;
using State=AudioProcessorValueTreeState;
#include "EmbeddedAssets.h"
class Processor final:public AudioProcessor{
public:
 State state;pul::Engine engine;std::atomic<float> peak{0};
 static State::ParameterLayout layout(){
    State::ParameterLayout l;
    auto knob=[&](const char* id,const char* name,float lo,float hi,float init){l.add(std::make_unique<AudioParameterFloat>(ParameterID{id,1},name,NormalisableRange<float>(lo,hi,.1f),init));};
    auto choice=[&](const char* id,const char* name,StringArray items,int init){l.add(std::make_unique<AudioParameterChoice>(ParameterID{id,1},name,items,init));};
    choice("lf","Frecuencia grave",{"20 Hz","30 Hz","60 Hz","100 Hz"},2);
    knob("boost","Boost grave",0,13.5f,0);knob("atten","Atten grave",0,17.5f,0);
    choice("hf","Frecuencia de realce",{"3 kHz","4 kHz","5 kHz","8 kHz","10 kHz","12 kHz","16 kHz"},3);
    knob("air","Boost agudo",0,18,0);knob("width","Ancho de banda",0,100,60);
    choice("shelf","Frecuencia de atenuacion",{"5 kHz","10 kHz","20 kHz"},1);knob("roll","Atten agudo",0,16,0);
    knob("drive","Tube drive",0,18,0);knob("trim","Salida",-24,12,0);
    l.add(std::make_unique<AudioParameterBool>(ParameterID{"active",1},"Circuito activo",true));return l;
 }
 Processor():AudioProcessor(BusesProperties().withInput("Entrada",AudioChannelSet::stereo(),true).withOutput("Salida",AudioChannelSet::stereo(),true)),state(*this,nullptr,"PulPeerk",layout()){}
 float v(const char*id)const{return state.getRawParameterValue(id)->load();}
 pul::Params settings()const{
    pul::Params p;p.low=pul::lowHz[jlimit(0,3,int(v("lf")))];p.boost=v("boost");p.cut=v("atten");
    p.high=pul::highHz[jlimit(0,6,int(v("hf")))];p.air=v("air");p.width=v("width")*.01;
    p.cutFreq=pul::cutHz[jlimit(0,2,int(v("shelf")))];p.roll=v("roll");p.drive=v("drive");p.trim=v("trim");p.on=v("active");return p;
 }
 const String getName()const override{return "Pul Peerk";} bool acceptsMidi()const override{return false;}bool producesMidi()const override{return false;}
 int getNumPrograms()override{return 1;}int getCurrentProgram()override{return 0;}void setCurrentProgram(int)override{}const String getProgramName(int)override{return {};}void changeProgramName(int,const String&)override{}
 double getTailLengthSeconds()const override{return .5;}
 bool isBusesLayoutSupported(const BusesLayout& l)const override{return l.getMainOutputChannelSet()==l.getMainInputChannelSet()&&(l.getMainOutputChannelSet()==AudioChannelSet::mono()||l.getMainOutputChannelSet()==AudioChannelSet::stereo());}
 void prepareToPlay(double sr,int)override{engine.reset(sr,settings());setLatencySamples(64);peak=0;}void releaseResources()override{}
 void run(AudioBuffer<float>& b,bool bypass){ScopedNoDenormals guard;auto s=settings();if(bypass)s.on=0;engine.configure(s);engine.block(b.getArrayOfWritePointers(),b.getNumChannels(),b.getNumSamples());float m=0;for(int i=0;i<b.getNumChannels();++i)m=std::max(m,b.getMagnitude(i,0,b.getNumSamples()));float old=peak.load();while(old<m&&!peak.compare_exchange_weak(old,m)){}}
 void processBlock(AudioBuffer<float>& b,MidiBuffer&)override{run(b,false);}void processBlockBypassed(AudioBuffer<float>&b,MidiBuffer&)override{run(b,true);}
 void getStateInformation(MemoryBlock& b)override{auto x=state.copyState().createXml();copyXmlToBinary(*x,b);}void setStateInformation(const void*d,int n)override{if(auto x=getXmlFromBinary(d,n))if(x->hasTagName("PulPeerk"))state.replaceState(ValueTree::fromXml(*x));}
 bool hasEditor()const override{return true;}AudioProcessorEditor* createEditor()override;
};
namespace art{
const Colour ink(0xff36251d),paper(0xffffe5ad),gold(0xffffbc4b),teal(0xff225b50),red(0xffa43c25);
}
class Vintage final:public LookAndFeel_V4{
public:
 Typeface::Ptr lettering=Typeface::createSystemTypefaceFor(vintage_ttf,size_t(vintage_ttf_end-vintage_ttf));
 Font font(float s)const{Font f(lettering);f.setHeight(s);return f;}
 Font getComboBoxFont(ComboBox&)override{return font(22);}
 void drawComboBox(Graphics& g,int w,int h,bool,int,int,int,int,ComboBox&)override{
    g.setColour(art::ink);g.fillRoundedRectangle(2,3,w-2,h-3,8);
    g.setColour(art::teal);g.fillRoundedRectangle(1,1,w-4,h-6,7);
    g.setColour(art::paper);Path a;a.addTriangle(w-24,h*.41f,w-12,h*.41f,w-18,h*.60f);g.fillPath(a);
 }
 void drawRotarySlider(Graphics& g,int x,int y,int w,int h,float v,float first,float last,Slider&)override{
    float r=std::min(w,h)*.38f,cx=x+w*.5f,cy=y+h*.49f;
    g.setColour(art::ink);g.fillEllipse(cx-r-1,cy-r+4,r*2+2,r*2);
    g.setColour(art::gold);g.fillEllipse(cx-r,cy-r,r*2,r*2);g.setColour(art::ink);g.drawEllipse(cx-r,cy-r,r*2,r*2,3);
    for(int i=0;i<=8;i++){float a=first+(last-first)*i/8;g.drawLine(cx+std::sin(a)*(r+3),cy-std::cos(a)*(r+3),cx+std::sin(a)*(r+6),cy-std::cos(a)*(r+6),2);}
    float a=first+v*(last-first);g.drawLine(cx+std::sin(a)*r*.24f,cy-std::cos(a)*r*.24f,cx+std::sin(a)*r*.86f,cy-std::cos(a)*r*.86f,5);
 }
};
class Panel final:public AudioProcessorEditor,private Timer{
 Processor& p;Vintage look;Image stage;
 std::array<Slider,7> knobs;std::array<ComboBox,3> choices;
 std::array<std::unique_ptr<State::SliderAttachment>,7> ka;std::array<std::unique_ptr<State::ComboBoxAttachment>,3> ca;
 TextButton trick{"TRUCO DE GRAVES"},active{"EQ IN"};std::unique_ptr<State::ButtonAttachment> ba;
 float level=-100;
 void timerCallback()override{level=std::max(level-.8f,Decibels::gainToDecibels(p.peak.exchange(0),-100.f));repaint();}
 void label(Graphics&g,String s,int x,int y,int w,int h,float size,Colour col){g.setColour(col);g.setFont(look.font(size));g.drawFittedText(s,x,y,w,h,Justification::centred,1);}
 void setValue(const char* id,float plain){auto* a=p.state.getParameter(id);a->beginChangeGesture();a->setValueNotifyingHost(a->convertTo0to1(plain));a->endChangeGesture();}
public:
 Panel(Processor& proc):AudioProcessorEditor(proc),p(proc){
    stage=ImageFileFormat::loadFrom(stage_png,size_t(stage_png_end-stage_png));setLookAndFeel(&look);
    const char* ids[]={"boost","atten","air","width","roll","drive","trim"};
    for(int i=0;i<7;i++){auto& k=knobs[i];k.setSliderStyle(Slider::RotaryHorizontalVerticalDrag);k.setTextBoxStyle(Slider::TextBoxBelow,false,82,20);
       k.setTextValueSuffix(i==3?" %":" dB");k.setColour(Slider::textBoxTextColourId,art::ink);k.setColour(Slider::textBoxOutlineColourId,Colours::transparentBlack);
       addAndMakeVisible(k);ka[i]=std::make_unique<State::SliderAttachment>(p.state,ids[i],k);}
    const char* ci[]={"lf","hf","shelf"};choices[0].addItemList({"20 Hz","30 Hz","60 Hz","100 Hz"},1);
    choices[1].addItemList({"3 kHz","4 kHz","5 kHz","8 kHz","10 kHz","12 kHz","16 kHz"},1);choices[2].addItemList({"5 kHz","10 kHz","20 kHz"},1);
    for(int i=0;i<3;i++){choices[i].setColour(ComboBox::textColourId,art::paper);addAndMakeVisible(choices[i]);ca[i]=std::make_unique<State::ComboBoxAttachment>(p.state,ci[i],choices[i]);}
    for(auto*b:{&trick,&active}){addAndMakeVisible(b);b->setColour(TextButton::buttonColourId,art::red);b->setColour(TextButton::buttonOnColourId,art::teal);b->setColour(TextButton::textColourOffId,art::paper);}
    active.setClickingTogglesState(true);ba=std::make_unique<State::ButtonAttachment>(p.state,"active",active);
    trick.onClick=[this]{setValue("lf",2);setValue("boost",10);setValue("atten",5);setValue("active",1);};
    setSize(960,680);startTimerHz(25);
 }
 ~Panel()override{setLookAndFeel(nullptr);}
 void resized()override{
    int xs[]={65,199,365,493,692,487,625};for(int i=0;i<7;i++)knobs[i].setBounds(xs[i],i<5?345:525,108,86);
    choices[0].setBounds(115,438,133,33);choices[1].setBounds(363,438,125,33);choices[2].setBounds(684,438,130,33);
    trick.setBounds(65,625,175,31);active.setBounds(810,622,85,32);
 }
 void paint(Graphics&g)override{
    using namespace art;g.drawImage(stage,0,0,960,680,0,0,stage.getWidth(),stage.getHeight());
    label(g,"GRAVES",60,277,243,35,32,red);label(g,"AGUDOS",353,277,480,35,32,red);
    g.setColour(ink.withAlpha(.42f));g.drawVerticalLine(333,304,471);g.drawHorizontalLine(485,44,916);
    const char* tags[]={"Boost","Atten","Boost","Ancho","Atten","Tube drive","Salida"};
    int xs[]={65,199,365,493,692,487,625};for(int i=0;i<7;i++)label(g,tags[i],xs[i]-5,i<5?316:493,118,30,24,ink);
    g.setColour(ink);g.fillRoundedRectangle(47,505,410,108,10);g.setColour(teal);g.fillRoundedRectangle(49,506,406,103,9);
    const auto s=p.settings();double sr=p.getSampleRate()>1000?p.getSampleRate():48000;auto filters=pul::bands(s,sr);
    constexpr int left=62,top=532,w=377,h=62;label(g,"CURVA EQ",64,507,91,23,17,paper);
    g.setColour(paper.withAlpha(.45f));g.drawHorizontalLine(top+h/2,left,left+w);
    Path path;for(int i=0;i<=w;i++){double hz=20*std::pow(std::min(20000.,sr*.475)/20.,double(i)/w),db=0;
      for(auto& f:filters)db+=f.db(hz,sr);float y=top+h*.5f-float(std::clamp(db,-24.,24.))*h/48;
      if(i==0)path.startNewSubPath(left,y);else path.lineTo(left+i,y);}
    g.setColour(gold);g.strokePath(path,PathStrokeType(2.6f));label(g,"20 Hz",60,589,53,20,15,paper);label(g,"20 kHz",385,589,57,20,15,paper);
    label(g,"PICO",755,495,153,38,25,ink);label(g,level<-90?"-- dBFS":String(level,1)+" dBFS",743,539,177,50,34,level>0?red:teal);
    label(g,active.getToggleState()?"CIRCUITO ACTIVO":"BYPASS",552,627,211,26,19,teal);
 }
};
AudioProcessorEditor* Processor::createEditor(){return new Panel(*this);}
AudioProcessor* JUCE_CALLTYPE createPluginFilter(){return new Processor();}
