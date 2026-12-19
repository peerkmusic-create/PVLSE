#include <juce_audio_processors/juce_audio_processors.h>
#include "Engine.h"
#include "Clock.h"
#include <atomic>
#include "EmbeddedAssets.h"
using namespace juce;
using State = AudioProcessorValueTreeState;
const char* const nodes[]={"p0","p1","p2","p3"};

class GhostProcessor final : public AudioProcessor {
public:
    State state;
    ghost::Engine engine; ghost::Clock clock; std::atomic<float> tempo{120};
    std::atomic<float> keyPeak{0}, reduction{0}, phase{1};
    std::atomic<unsigned> hits{0};
    static State::ParameterLayout makeLayout() {
        State::ParameterLayout params;
        params.add(std::make_unique<AudioParameterChoice>(ParameterID{"mode",1},"Modo",StringArray{"Sigue","Curva"},1));
        auto add=[&](const char* id,String name,float lo,float hi,float def,float step){
            params.add(std::make_unique<AudioParameterFloat>(ParameterID{id,1},name,NormalisableRange<float>(lo,hi,step),def));
        };
        add("depth","Reduccion maxima",0,36,9,.1f);
        add("threshold","Umbral",-60,0,-24,.1f);
        add("time","Tiempo",15,1000,180,1);
        const float defaults[]={100,85,38,10};
        for(int i=0;i<4;++i)add(nodes[i],"Curva "+String(i+1),0,100,defaults[i],1);
        params.add(std::make_unique<AudioParameterChoice>(ParameterID{"source",1},"Fuente",StringArray{"Interno","Sidechain","Hibrido"},0));
        params.add(std::make_unique<AudioParameterChoice>(ParameterID{"division",1},"Pulso",StringArray{"1/2","1/4","1/8","1/16"},1));
        return params;
    }
    GhostProcessor():AudioProcessor(BusesProperties().withInput("Principal",AudioChannelSet::stereo(),true)
        .withInput("Ghost Sidechain",AudioChannelSet::stereo(),true).withOutput("Salida",AudioChannelSet::stereo(),true)),
        state(*this,nullptr,"GhostKickState",makeLayout()) {}
    float value(const char* id)const{return state.getRawParameterValue(id)->load();}
    ghost::Settings settings()const{
        ghost::Settings s;s.curve=value("mode")>.5f;s.depth=value("depth");s.threshold=value("threshold");s.timeMs=value("time");
        for(int i=0;i<4;++i)s.points[i]=value(nodes[i])*.01f;
        return s;
    }
    const String getName()const override{return "Ghost Kick";}
    bool acceptsMidi()const override{return false;} bool producesMidi()const override{return false;}
    double getTailLengthSeconds()const override{return 0;}
    int getNumPrograms()override{return 1;}int getCurrentProgram()override{return 0;}
    void setCurrentProgram(int)override{}const String getProgramName(int)override{return {};}
    void changeProgramName(int,const String&)override{}
    bool isBusesLayoutSupported(const BusesLayout& l)const override{
        auto allowed=[](const AudioChannelSet& c){return c==AudioChannelSet::mono()||c==AudioChannelSet::stereo();};
        return allowed(l.getMainInputChannelSet())&&l.getMainInputChannelSet()==l.getMainOutputChannelSet()
            &&(l.getChannelSet(true,1).isDisabled()||allowed(l.getChannelSet(true,1)));
    }
    void prepareToPlay(double rate,int)override{engine.reset(rate);clock.reset();keyPeak=0;reduction=0;phase=1;hits=0;}
    void releaseResources()override{}
    static void peak(std::atomic<float>& target,float v){float prev=target.load();while(v>prev&&!target.compare_exchange_weak(prev,v)){}}
    void processBlock(AudioBuffer<float>& all,MidiBuffer&)override{
        ScopedNoDenormals guard;engine.configure(settings());
        const int source=int(value("source"));
        double bpm=120,ppq=std::numeric_limits<double>::quiet_NaN();bool run=true;
        if(auto* host=getPlayHead())if(auto info=host->getPosition()){
            run=info->getIsPlaying();
            if(auto v=info->getBpm())if(std::isfinite(*v)&&*v>0)bpm=*v;
            if(auto v=info->getPpqPosition())ppq=*v;
        }
        constexpr double divisions[]={2,1,.5,.25};
        clock.begin(getSampleRate(),bpm,ppq,run,divisions[jlimit(0,3,int(value("division")))]);
        tempo.store(float(bpm));
        auto main=getBusBuffer(all,false,0);
        int nk=source==0?0:getChannelCountOfBus(true,1);
        if(nk && getChannelIndexInProcessBlockBuffer(true,1,nk-1)>=all.getNumChannels())nk=0;
        const float* left=nk?all.getReadPointer(getChannelIndexInProcessBlockBuffer(true,1,0)):nullptr;
        const float* right=nk>1?all.getReadPointer(getChannelIndexInProcessBlockBuffer(true,1,1)):left;
        float loudest=0,minGain=1;unsigned count=0;
        for(int i=0;i<main.getNumSamples();i++){
            float key=left?std::max(std::abs(left[i]),std::abs(right[i])):0;
            float gain=engine.tick(key,clock.tick(),source);
            count+=engine.hit;loudest=std::max(loudest,key);minGain=std::min(minGain,gain);
            for(int c=0;c<main.getNumChannels();++c)main.getWritePointer(c)[i]*=gain;
        }
        peak(keyPeak,loudest);peak(reduction,-Decibels::gainToDecibels(minGain));
        hits.fetch_add(count);phase.store(engine.position());
    }
    void processBlockBypassed(AudioBuffer<float>&,MidiBuffer&)override{engine.reset(getSampleRate()>0?getSampleRate():48000);clock.reset();keyPeak=0;reduction=0;phase=1;}
    void getStateInformation(MemoryBlock& b)override{auto xml=state.copyState().createXml();copyXmlToBinary(*xml,b);}
    void setStateInformation(const void* d,int n)override{if(auto xml=getXmlFromBinary(d,n))if(xml->hasTagName("GhostKickState")){auto restored=ValueTree::fromXml(*xml);const bool legacy=!restored.getChildWithProperty("id","source").isValid();state.replaceState(restored);
        if(legacy){
            auto* source=state.getParameter("source");source->setValueNotifyingHost(source->convertTo0to1(2.f));}}}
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
class Stage final:public AudioProcessorEditor,private Timer{
 GhostProcessor& p;Vintage look;Image ghost,back;
 std::array<ComboBox,3> choices;std::array<Slider,3> knobs;
 std::array<std::unique_ptr<State::ComboBoxAttachment>,3> ca;
 std::array<std::unique_ptr<State::SliderAttachment>,3> sa;
 Rectangle<float> plot{86,581,828,69};int drag=-1;unsigned last=0;float kick=0,gr=0,t=0;std::array<float,120> history{};
 void timerCallback()override{
    const auto hits=p.hits.load();kick=hits!=last?1.f:kick*.85f;last=hits;t+=1.f/30;
    float recent=p.reduction.exchange(0);gr=std::max(recent,gr-.7f);
    std::move(history.begin()+1,history.end(),history.begin());history.back()=recent;
    bool showThreshold=p.value("source")>.5f;
    knobs[0].setEnabled(showThreshold);choices[1].setEnabled(int(p.value("source"))!=1);repaint();
 }
 void word(Graphics& g,const String& s,Rectangle<int> r,float size,Colour colour){g.setColour(colour);g.setFont(look.font(size));g.drawFittedText(s,r,Justification::centred,1);}
public:
 Stage(GhostProcessor& proc):AudioProcessorEditor(proc),p(proc){
    back=ImageFileFormat::loadFrom(stage_png,size_t(stage_png_end-stage_png));ghost=ImageFileFormat::loadFrom(ghost_png,size_t(ghost_png_end-ghost_png));
    setLookAndFeel(&look);const char* ids[]={"source","division","mode"};
    choices[0].addItemList({"Interno","Sidechain","Hibrido"},1);choices[1].addItemList({"1/2","1/4","1/8","1/16"},1);choices[2].addItemList({"Sigue","Curva"},1);
    for(int i=0;i<3;i++){auto& c=choices[i];c.setColour(ComboBox::textColourId,art::paper);addAndMakeVisible(c);ca[i]=std::make_unique<State::ComboBoxAttachment>(p.state,ids[i],c);}
    const char* kids[]={"threshold","depth","time"};const char* units[]={" dB"," dB"," ms"};
    for(int i=0;i<3;i++){auto& k=knobs[i];k.setSliderStyle(Slider::RotaryHorizontalVerticalDrag);k.setTextBoxStyle(Slider::TextBoxRight,false,73,24);k.setColour(Slider::textBoxTextColourId,art::ink);k.setColour(Slider::textBoxOutlineColourId,Colours::transparentBlack);k.setTextValueSuffix(units[i]);addAndMakeVisible(k);sa[i]=std::make_unique<State::SliderAttachment>(p.state,kids[i],k);}
    setSize(1000,685);startTimerHz(30);
 }
 ~Stage()override{if(drag>=0)p.state.getParameter(nodes[drag])->endChangeGesture();setLookAndFeel(nullptr);}
 void resized()override{for(int i=0;i<3;i++){choices[i].setBounds(64,251+89*i,173,39);knobs[i].setBounds(754,238+95*i,176,62);}}
 void paint(Graphics& g)override{
    using namespace art;g.drawImage(back,0,0,getWidth(),getHeight(),0,0,back.getWidth(),back.getHeight());
    const float bob=3*std::sin(t*3);int height=int(354+kick*24),width=int(407+kick*12);
    g.setColour(ink.withAlpha(.17f));g.fillEllipse(406,515,185,14);
    g.drawImageWithin(ghost,(1000-width)/2,167+int(bob+kick*9),width,height,RectanglePlacement::centred);
    const char* left[]={"Disparo","Pulso","Respuesta"};const char* right[]={"Umbral externo","Profundidad","Tiempo"};
    for(int i=0;i<3;i++){word(g,left[i],{58,215+i*89,185,35},27,ink);word(g,right[i],{738,210+i*95,201,32},26,ink);}
    word(g,String(p.tempo.load(),1)+" BPM",{70,486,167,32},25,teal);
    word(g,String(gr,1)+" dB",{750,488,184,39},35,red);
    word(g,"Reduccion",{752,519,180,22},18,ink);
    g.setColour(ink);g.fillRoundedRectangle(57,548,887,118,16);g.setColour(teal);g.fillRoundedRectangle(60,549,880,113,15);
    auto settings=p.settings();word(g,settings.curve?"Curva de volumen  /  mueve los puntos":"Volumen del bajo  /  ultimos 4 segundos",{72,551,847,26},22,paper);
    for(int n=0;n<5;n++){float x=plot.getX()+n*plot.getWidth()/4;g.setColour(paper.withAlpha(.30f));g.drawVerticalLine(int(x),plot.getY(),plot.getBottom());}
    Path trace;for(int i=0;i<120;i++){float q=i/119.f;float amt=settings.curve?ghost::shaped(settings.points,q):std::clamp(history[i]/std::max(1.f,settings.depth),0.f,1.f);
      float x=plot.getX()+q*plot.getWidth(),y=plot.getY()+amt*plot.getHeight();if(i==0)trace.startNewSubPath(x,y);else trace.lineTo(x,y);}
    g.setColour(gold);g.strokePath(trace,PathStrokeType(3));
    if(settings.curve){for(int i=0;i<5;i++){float x=plot.getX()+i*plot.getWidth()/4,y=plot.getY()+settings.points[i]*plot.getHeight();g.setColour(i==4?paper:red);g.fillEllipse(x-6,y-6,12,12);g.setColour(paper);g.drawEllipse(x-6,y-6,12,12,2);}
      g.setColour(paper.withAlpha(.6f));g.drawVerticalLine(int(plot.getX()+p.phase.load()*plot.getWidth()),plot.getY(),plot.getBottom());}
 }
 void mouseDown(const MouseEvent&e)override{if(!p.settings().curve||!plot.expanded(9).contains(e.position))return;int i=roundToInt((e.position.x-plot.getX())*4/plot.getWidth());if(i<0||i>3)return;drag=i;p.state.getParameter(nodes[i])->beginChangeGesture();mouseDrag(e);}
 void mouseDrag(const MouseEvent&e)override{if(drag>=0)p.state.getParameter(nodes[drag])->setValueNotifyingHost(jlimit(0.f,1.f,(e.position.y-plot.getY())/plot.getHeight()));}
 void mouseUp(const MouseEvent&)override{if(drag>=0){p.state.getParameter(nodes[drag])->endChangeGesture();drag=-1;}}
};
AudioProcessorEditor* GhostProcessor::createEditor(){return new Stage(*this);}
AudioProcessor* JUCE_CALLTYPE createPluginFilter(){return new GhostProcessor();}
