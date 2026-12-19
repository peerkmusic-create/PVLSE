#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_utils/juce_audio_utils.h>
#include "Dsp.h"
using namespace juce;
namespace {
const char* ids[]={"stutter.speed","stutter.mix","stutter.shape","stutter.enabled","formant.shift","formant.enabled","filter.mode","filter.cutoff","filter.resonance","filter.enabled","reverb.size","reverb.amount","reverb.enabled","fakechain.speed","fakechain.depth","fakechain.recovery","fakechain.enabled","master.wet","master.gain","master.bypass","clock.manualTempo","midi.enabled","ui.reducedMotion","pitch.transpose","pitch.bend","pitch.range","pitch.enabled"};
const char* names[]={"Stutter speed","Stutter mix","Shape","Stutter enabled","Formant shift","Formant enabled","Filter mode","Cutoff","Resonance","Filter enabled","Size","Amount","Reverb enabled","Fakechain speed","Depth","Recovery","Fakechain enabled","Dry / Wet","Output","Bypass","Manual tempo","MIDI chop","Reduced motion","Transpose","Pitch bend","Bend range","Pitch enabled"};
StringArray rates(){return {"1/1","1/1 D","1/1 T","1/2","1/2 D","1/2 T","1/4","1/4 D","1/4 T","1/8","1/8 D","1/8 T","1/16","1/16 D","1/16 T","1/32","1/32 D","1/32 T","1/64","1/64 D","1/64 T"};}
StringArray choices(int i){if(i==chop::Speed||i==chop::ChainSpeed)return rates();if(i==chop::Shape)return {"Hard square","Soft square","Sine","Exponential pluck","Rising ramp"};return {"Low-pass","High-pass","Band-pass"};}
bool isChoice(int i){return i==chop::Speed||i==chop::ChainSpeed||i==chop::Shape||i==chop::FilterMode;}
bool isBool(int i){return i==chop::StutterOn||i==chop::FormantOn||i==chop::FilterOn||i==chop::ReverbOn||i==chop::ChainOn||i==chop::Bypass||i==chop::MidiOn||i==chop::Reduced||i==chop::PitchOn;}
AudioProcessorValueTreeState::ParameterLayout layout(){AudioProcessorValueTreeState::ParameterLayout l;auto d=chop::defaults();for(int i=0;i<chop::Count;++i){ParameterID id(ids[i],1);if(isChoice(i))l.add(std::make_unique<AudioParameterChoice>(id,names[i],choices(i),int(d[i])));else if(isBool(i))l.add(std::make_unique<AudioParameterBool>(id,names[i],d[i]>.5f));else {NormalisableRange<float> r(0,1,.001f);String unit="";if(i==chop::Pitch){r={-24,24,.01f};unit=" st";}if(i==chop::Bend){r={-1,1,.001f};}if(i==chop::BendRange){r={1,24,1};unit=" st";}if(i==chop::Formant){r={-12,12,.01f};unit=" st";}if(i==chop::Cutoff){r={40,18000,1};r.setSkewForCentre(1000);unit=" Hz";}if(i==chop::Res){r={.5f,8,.01f};unit=" Q";}if(i==chop::Gain){r={-24,6,.01f};unit=" dB";}if(i==chop::Tempo){r={30,300,.01f};unit=" BPM";}l.add(std::make_unique<AudioParameterFloat>(id,names[i],r,d[i],AudioParameterFloatAttributes().withLabel(unit)));}}return l;}
const char* presetNames[]={"Chop Service","Noodle Gate","Wok This Way","Slice Slice Baby","Lunch Breakbeat","Midnight Takeaway"};
}
class Processor:public AudioProcessor {
public:
 AudioProcessorValueTreeState state{*this,nullptr,"CHOP_SUEY_STATE",layout()};
 std::array<std::atomic<float>*,chop::Count> params{};chop::Engine engine;
 std::atomic<float> inMeter{0},outMeter{0},modulation{1},phaseMeter{0},hostBpm{130};std::atomic<int> selected{-1};
 MidiBuffer midiOut;struct Voice{int ch=0,note=0,vel=0;bool sounding=false,key=false;};std::array<Voice,32> voices{};std::array<bool,17>sustain{};double lastPpq=0,lastCycle=-1;bool wasPlaying=false,midiActive=false;float currentBend=0;
 Processor():AudioProcessor(BusesProperties().withInput("Input",AudioChannelSet::stereo(),true).withOutput("Output",AudioChannelSet::stereo(),true)){for(int i=0;i<chop::Count;++i)params[i]=state.getRawParameterValue(ids[i]);setLatencySamples(chop::N);}
 chop::Values values()const{chop::Values v;for(int i=0;i<chop::Count;++i)v[i]=params[i]->load(std::memory_order_relaxed);return v;}
 const String getName()const override{return "CHOP SUEY!";}bool acceptsMidi()const override{return true;}bool producesMidi()const override{return true;}bool isMidiEffect()const override{return false;}double getTailLengthSeconds()const override{return 12;}
 int getNumPrograms()override{return 1;}int getCurrentProgram()override{return 0;}void setCurrentProgram(int)override{}const String getProgramName(int)override{return "Default";}void changeProgramName(int,const String&)override{}
 bool isBusesLayoutSupported(const BusesLayout& l)const override{return (l.getMainInputChannelSet()==AudioChannelSet::mono()||l.getMainInputChannelSet()==AudioChannelSet::stereo())&&l.getMainInputChannelSet()==l.getMainOutputChannelSet();}
 void prepareToPlay(double sr,int)override{engine.prepare(sr,values());midiOut.ensureSize(1024*1024);midiOut.clear();voices={};sustain={};wasPlaying=midiActive=false;lastCycle=-1;currentBend=0;setLatencySamples(chop::N);}
 void releaseResources()override{}AudioProcessorParameter* getBypassParameter()const override{return state.getParameter(ids[chop::Bypass]);}
 void off(Voice&v,int sample){if(v.sounding){midiOut.addEvent(MidiMessage::noteOff(v.ch,v.note),sample);v.sounding=false;}}
 void flush(int sample){for(auto&v:voices){off(v,sample);v={};}sustain={};}
 void processMidi(MidiBuffer&m,int count,const chop::Values&v,double ppq,double bpm,bool playing,bool jumped){midiOut.clear();bool enabled=v[chop::MidiOn]>.5f&&v[chop::Bypass]<.5f&&v[chop::StutterOn]>.5f;
 if(!enabled){if(midiActive)flush(0);int bytes=0;for(const auto meta:m){if((bytes+=meta.numBytes+6)>900000)break;midiOut.addEvent(meta.data,meta.numBytes,meta.samplePosition);}m.swapWith(midiOut);midiActive=false;return;}
 if(jumped||(!playing&&wasPlaying))flush(0);if(!playing){m.swapWith(midiOut);midiActive=true;return;}
 auto it=m.cbegin(),end=m.cend();double step=bpm/(60*engine.sr),period=chop::division(int(v[chop::Speed]));int budget=0;
 for(int s=0;s<count;++s){double cycle=std::floor((ppq+s*step)/period);double ph=chop::phase((ppq+s*step)/period);bool restart=cycle!=lastCycle;lastCycle=cycle;bool open=chop::curve(ph,int(v[chop::Shape]))>.1f;
 while(it!=end&&(*it).samplePosition<=s){auto meta=*it++;if(meta.numBytes<1)continue;int status=meta.data[0]&0xf0,ch=(meta.data[0]&15)+1;int a=meta.numBytes>1?meta.data[1]:0,b=meta.numBytes>2?meta.data[2]:0;
 if(status==0x90&&b>0){Voice* found=nullptr;for(auto&n:voices)if(n.ch==ch&&n.note==a){found=&n;break;}if(!found)for(auto&n:voices)if(n.ch==0){found=&n;break;}if(found){off(*found,s);*found={ch,a,b,false,true};}}
 else if(status==0x80||(status==0x90&&b==0)){for(auto&n:voices)if(n.ch==ch&&n.note==a){n.key=false;if(!sustain[ch]){off(n,s);n={};}}}
 else if(status==0xb0&&a==64){sustain[ch]=b>=64;if(!sustain[ch])for(auto&n:voices)if(n.ch==ch&&!n.key){off(n,s);n={};}}
 else if(status==0xb0&&(a==120||a==123)){for(auto&n:voices)if(n.ch==ch){off(n,s);n={};}sustain[ch]=false;}
 else if(meta.numBytes<=256&&budget<8000){midiOut.addEvent(meta.data,meta.numBytes,s);++budget;}}
 if(budget>8000){flush(s);break;}
 for(auto&n:voices)if(n.ch){if((restart||!open)&&n.sounding){off(n,s);++budget;}if(open&&!n.sounding){midiOut.addEvent(MidiMessage::noteOn(n.ch,n.note,(uint8)n.vel),s);n.sounding=true;++budget;}}
 }
 m.swapWith(midiOut);midiActive=true;}
 void processBlock(AudioBuffer<float>&a,MidiBuffer&m)override{ScopedNoDenormals no;auto v=values();double bpm=v[chop::Tempo],ppq=engine.freePpq;bool playing=true,positionKnown=false;if(auto*h=getPlayHead())if(auto p=h->getPosition()){playing=p->getIsPlaying();if(auto b=p->getBpm())if(std::isfinite(*b)&&*b>0)bpm=*b;if(auto q=p->getPpqPosition())if(std::isfinite(*q)){ppq=*q;positionKnown=true;}}
 hostBpm.store(float(bpm),std::memory_order_relaxed);std::array<std::pair<int,float>,512> bends;int bendCount=0;for(auto meta:m)if(meta.numBytes==3&&(meta.data[0]&0xf0)==0xe0&&bendCount<512){int raw=meta.data[1]+128*meta.data[2];bends[bendCount++]={jlimit(0,a.getNumSamples(),meta.samplePosition),jlimit(-1.f,1.f,(raw-8192)/8192.f)};}bool jumped=positionKnown&&wasPlaying&&std::abs(ppq-lastPpq)>.02;processMidi(m,a.getNumSamples(),v,ppq,bpm,playing,jumped);
 int offset=0;float inputMax=0,outputMax=0;for(int b=0;b<=bendCount;++b){int end=b<bendCount?bends[b].first:a.getNumSamples();if(end>offset){float* ptrs[2]={a.getWritePointer(0)+offset,a.getNumChannels()>1?a.getWritePointer(1)+offset:nullptr};engine.process(ptrs,a.getNumChannels(),end-offset,v,ppq+offset*bpm/(60*engine.sr),bpm,playing,currentBend);inputMax=jmax(inputMax,engine.inputPeak);outputMax=jmax(outputMax,engine.outputPeak);}if(b<bendCount)currentBend=bends[b].second;offset=end;}engine.inputPeak=inputMax;engine.outputPeak=outputMax;lastPpq=engine.freePpq;wasPlaying=playing;
 inMeter.store(engine.inputPeak,std::memory_order_relaxed);outMeter.store(engine.outputPeak,std::memory_order_relaxed);modulation.store(engine.lastGate,std::memory_order_relaxed);phaseMeter.store(float(engine.lastPhase),std::memory_order_relaxed);}
 void processBlockBypassed(AudioBuffer<float>&a,MidiBuffer&m)override{processBlock(a,m);}
 bool hasEditor()const override{return true;}AudioProcessorEditor* createEditor()override;
 void getStateInformation(MemoryBlock&b)override{auto t=state.copyState();t.setProperty("presetIndex",selected.load(),nullptr);if(auto x=t.createXml())copyXmlToBinary(*x,b);}
 void setStateInformation(const void*d,int n)override{if(auto x=getXmlFromBinary(d,n))if(x->hasTagName("CHOP_SUEY_STATE")){auto t=ValueTree::fromXml(*x);selected.store(int(t.getProperty("presetIndex",-1)));state.replaceState(t);}}
 void preset(int i){auto v=chop::defaults();v[chop::Gain]=-2;v[chop::FilterOn]=1;v[chop::ReverbOn]=1;
 switch(i){case 0:v[chop::Speed]=12;v[chop::Cutoff]=6500;v[chop::Amount]=.12f;break;
 case 1:v[chop::Speed]=11;v[chop::Shape]=1;v[chop::Mix]=.85f;v[chop::Cutoff]=3200;v[chop::Res]=1.2f;v[chop::Amount]=.22f;break;
 case 2:v[chop::Speed]=9;v[chop::Shape]=3;v[chop::FormantOn]=1;v[chop::Formant]=4;v[chop::Cutoff]=10000;v[chop::Amount]=.18f;break;
 case 3:v[chop::Speed]=14;v[chop::Shape]=0;v[chop::FormantOn]=1;v[chop::Formant]=-3;v[chop::Cutoff]=8000;v[chop::Amount]=.1f;break;
 case 4:v[chop::Speed]=10;v[chop::Shape]=4;v[chop::ChainOn]=1;v[chop::Depth]=.35f;v[chop::Cutoff]=5500;v[chop::Amount]=.15f;break;
 default:v[chop::Speed]=3;v[chop::Shape]=2;v[chop::Mix]=.8f;v[chop::Size]=.85f;v[chop::Amount]=.65f;v[chop::ChainOn]=1;v[chop::Depth]=.7f;v[chop::Recovery]=.65f;v[chop::Cutoff]=4500;break;}
 v[chop::Reduced]=params[chop::Reduced]->load();for(int j=0;j<chop::Count;++j){auto*p=state.getParameter(ids[j]);p->beginChangeGesture();p->setValueNotifyingHost(p->convertTo0to1(v[j]));p->endChangeGesture();}selected=i;}
};
namespace {
const Colour paper(0xffeee9d9),ink(0xff171815),red(0xffe74427),acid(0xffdfed42);
class Skin:public LookAndFeel_V4 {public:Skin(){setColour(Label::textColourId,ink);setColour(TextEditor::textColourId,ink);setColour(ComboBox::arrowColourId,ink);setColour(Slider::textBoxTextColourId,ink);setColour(Slider::textBoxBackgroundColourId,paper);setColour(Slider::textBoxOutlineColourId,ink);setColour(ComboBox::backgroundColourId,paper);setColour(ComboBox::textColourId,ink);setColour(ComboBox::outlineColourId,ink);setColour(PopupMenu::backgroundColourId,paper);setColour(PopupMenu::textColourId,ink);setColour(ToggleButton::textColourId,ink);setColour(ToggleButton::tickColourId,red);setColour(TooltipWindow::backgroundColourId,acid);setColour(TooltipWindow::textColourId,ink);}
 void drawTickBox(Graphics&g,Component&,float x,float y,float w,float h,bool ticked,bool,bool,bool)override{g.setColour(ink);g.drawRect(x+1,y+1,w-2,h-2,1.5f);if(ticked){g.setColour(red);g.fillRect(x+4,y+4,w-8,h-8);}}
 void drawRotarySlider(Graphics&g,int x,int y,int w,int h,float p,float start,float end,Slider&)override{auto r=Rectangle<float>(float(x),float(y),float(w),float(h)).reduced(8);float size=jmin(r.getWidth(),r.getHeight());r=r.withSizeKeepingCentre(size,size);g.setColour(ink);g.fillEllipse(r);g.setColour(red);g.fillEllipse(r.reduced(size*.11f));g.setColour(ink);g.drawEllipse(r.reduced(size*.11f),3);auto c=r.getCentre();float angle=start+p*(end-start);g.setColour(paper);g.drawLine(c.x,c.y,c.x+std::sin(angle)*size*.34f,c.y-std::cos(angle)*size*.34f,size*.055f);Path arc;arc.addCentredArc(c.x,c.y,size*.47f,size*.47f,0,start,angle,true);g.setColour(red);g.strokePath(arc,PathStrokeType(3));}
 void drawLinearSlider(Graphics&g,int x,int y,int w,int h,float pos,float,float,Slider::SliderStyle,Slider&)override{g.setColour(ink);g.fillRect(x,y+h/2-2,w,4);g.setColour(red);g.fillRect(x,y+h/2-2,jmax(0,int(pos)-x),4);g.setColour(ink);g.fillRect(int(pos)-5,y+h/2-10,10,20);}
};
struct FineSlider:Slider {bool fine=false;int original=250;void mouseDown(const MouseEvent&e)override{fine=e.mods.isShiftDown();setMouseDragSensitivity(fine?2500:250);Slider::mouseDown(e);} };
}
class Editor:public AudioProcessorEditor,private Timer {
 Processor&p;Skin skin;Component canvas;TooltipWindow tooltip{this,600};
 std::array<std::unique_ptr<FineSlider>,chop::Count> sliders;std::array<std::unique_ptr<ComboBox>,chop::Count> combos;std::array<std::unique_ptr<ToggleButton>,chop::Count> buttons;std::array<std::unique_ptr<Label>,chop::Count> labels;
 std::vector<std::unique_ptr<AudioProcessorValueTreeState::SliderAttachment>> sa;std::vector<std::unique_ptr<AudioProcessorValueTreeState::ComboBoxAttachment>> ca;std::vector<std::unique_ptr<AudioProcessorValueTreeState::ButtonAttachment>> ba;
 ComboBox presets;float in=0,out=0,mod=1,ph=0;bool reduced=false;
 void timerCallback()override{in=jmax(p.inMeter.load(),in*.82f);out=jmax(p.outMeter.load(),out*.82f);mod=p.modulation.load();ph=p.phaseMeter.load();reduced=p.params[chop::Reduced]->load()>.5f;repaint();}
 void control(int i,Rectangle<int>r,bool rotary=false){if(isBool(i)){buttons[i]=std::make_unique<ToggleButton>(names[i]);auto&c=*buttons[i];canvas.addAndMakeVisible(c);c.setBounds(r);ba.push_back(std::make_unique<AudioProcessorValueTreeState::ButtonAttachment>(p.state,ids[i],c));c.setTooltip(i==chop::MidiOn?"Repite notas MIDI sostenidas. Salida a otra pista con instrumento; 32 voces. Audio y MIDI comparten ritmo.":i==chop::Reduced?"Detiene la animacion del personaje; conserva medidores y curva.":"Activa o desactiva este modulo. Estado automatizable.");return;}
 labels[i]=std::make_unique<Label>();labels[i]->setText(String(names[i]).toUpperCase(),dontSendNotification);labels[i]->setColour(Label::textColourId,ink);labels[i]->setFont(Font(12,Font::bold));canvas.addAndMakeVisible(*labels[i]);labels[i]->setBounds(r.removeFromTop(20));
 if(isChoice(i)){combos[i]=std::make_unique<ComboBox>();auto&c=*combos[i];c.addItemList(choices(i),1);canvas.addAndMakeVisible(c);c.setBounds(r);ca.push_back(std::make_unique<AudioProcessorValueTreeState::ComboBoxAttachment>(p.state,ids[i],c));c.setTooltip("D: puntillo. T: tresillo. Ritmo sincronizado a la posicion del DAW.");}
 else{sliders[i]=std::make_unique<FineSlider>();auto&s=*sliders[i];s.setLookAndFeel(&skin);s.setSliderStyle(rotary?Slider::RotaryHorizontalVerticalDrag:Slider::LinearHorizontal);s.setTextBoxStyle(Slider::TextBoxBelow,false,100,22);canvas.addAndMakeVisible(s);s.setBounds(r);sa.push_back(std::make_unique<AudioProcessorValueTreeState::SliderAttachment>(p.state,ids[i],s));auto*param=p.state.getParameter(ids[i]);s.setDoubleClickReturnValue(true,param->convertFrom0to1(param->getDefaultValue()));s.setTooltip(String(names[i])+". Shift: ajuste fino. Doble clic: valor inicial.");if(i==chop::Mix||i==chop::Size||i==chop::Amount||i==chop::Depth||i==chop::Recovery||i==chop::Wet){s.textFromValueFunction=[](double v){return String(v*100,1)+" %";};s.valueFromTextFunction=[](const String&t){return t.getDoubleValue()/100.;};}else s.setTextValueSuffix(param->getLabel());s.updateText();}
 }
 void panel(Graphics&g,int x,int y,int w,int h,const String&title){g.setColour(ink);g.drawRect(x,y,w,h,2);g.fillRect(x,y,w,26);g.setColour(paper);g.setFont(Font(14,Font::bold));g.drawText(title,x+10,y,w-20,26,Justification::centredLeft);}
public:
 Editor(Processor&proc):AudioProcessorEditor(proc),p(proc){setLookAndFeel(&skin);addAndMakeVisible(canvas);canvas.setInterceptsMouseClicks(false,true);canvas.setSize(1000,900);setResizable(true,true);setResizeLimits(800,720,1600,1440);getConstrainer()->setFixedAspectRatio(1000./900.);setSize(1000,900);
 canvas.addAndMakeVisible(presets);presets.addItemList({presetNames[0],presetNames[1],presetNames[2],presetNames[3],presetNames[4],presetNames[5]},1);presets.setTextWhenNothingSelected("FACTORY PRESETS");presets.setBounds(700,24,280,32);presets.setSelectedId(p.selected.load()+1,dontSendNotification);presets.onChange=[this]{p.preset(presets.getSelectedId()-1);};presets.setTooltip("Los presets sustituyen los parametros de audio. Guarda el proyecto para conservar tus cambios.");
 control(chop::Reduced,{700,62,280,24});
 control(chop::Speed,{35,140,265,54});control(chop::Shape,{35,202,265,54});control(chop::StutterOn,{35,360,265,26});
 control(chop::Mix,{360,116,280,255},true);
 control(chop::Formant,{695,320,270,66});control(chop::FormantOn,{695,390,270,24});
 control(chop::FilterMode,{35,460,265,50});control(chop::Cutoff,{35,518,180,68});control(chop::Res,{220,518,80,68});control(chop::FilterOn,{35,594,260,24});
 control(chop::Size,{355,460,135,126},true);control(chop::Amount,{510,460,135,126},true);control(chop::ReverbOn,{355,594,265,24});
 control(chop::ChainSpeed,{695,460,270,50});control(chop::Depth,{695,518,130,68});control(chop::Recovery,{840,518,125,68});control(chop::ChainOn,{695,594,270,24});
 control(chop::Pitch,{35,675,250,65});control(chop::Bend,{350,675,290,65});control(chop::BendRange,{700,675,130,65});control(chop::PitchOn,{840,698,130,25});sliders[chop::Bend]->onDragEnd=[this]{sliders[chop::Bend]->setValue(0,sendNotificationSync);};sliders[chop::Bend]->setTooltip("Pitch bend bipolar con retorno al centro. Tambien responde a la rueda MIDI. Rango en semitonos.");
 control(chop::Wet,{35,803,180,72});control(chop::Gain,{235,803,150,72});control(chop::Tempo,{405,803,160,72});control(chop::Bypass,{590,807,100,26});control(chop::MidiOn,{590,848,100,26});startTimerHz(30);}
 ~Editor()override{stopTimer();setLookAndFeel(nullptr);}
 void resized()override{canvas.setTransform(AffineTransform::scale(getWidth()/1000.f));}
 void paint(Graphics&g)override{g.fillAll(paper);Graphics::ScopedSaveState save(g);g.addTransform(AffineTransform::scale(getWidth()/1000.f));g.setColour(ink);g.setFont(Font(59,Font::bold));g.drawText("CHOP SUEY!",20,9,650,64,Justification::centredLeft);g.setFont(Font(11,Font::bold));g.drawText("PEERK   /   RHYTHMIC AUDIO PROCESSOR   /   VST3",24,73,650,20,Justification::centredLeft);g.fillRect(20,99,960,4);
 panel(g,20,114,295,296,"01 / STUTTER");panel(g,680,290,300,129,"02 / FORMANT");panel(g,20,430,295,194,"03 / FILTER");panel(g,340,430,320,194,"04 / REVERB");panel(g,680,430,300,194,"05 / FAKECHAIN");panel(g,20,636,960,132,"06 / PITCH");panel(g,20,780,960,108,"07 / MASTER");
 // Actual analytical modulation plus the same edge smoother used by the DSP.
 Rectangle<float>r(35,278,265,65);g.setColour(ink);g.fillRect(r);auto v=p.values();Path path;chop::Smooth smooth;double period=chop::division(int(v[chop::Speed]))*60/p.hostBpm.load();smooth.setup(265*8/period,.35);smooth.x=chop::curve(.999,int(v[chop::Shape]));float y=1;
 for(int x=0;x<265;++x){for(int sub=0;sub<8;++sub)y=smooth.run(chop::curve((x+sub/8.)/265,int(v[chop::Shape])));float yy=r.getBottom()-5-y*(r.getHeight()-10);if(x==0)path.startNewSubPath(r.getX(),yy);else path.lineTo(r.getX()+x,yy);}g.setColour(acid);g.strokePath(path,PathStrokeType(2));g.setColour(red);g.drawVerticalLine(int(r.getX()+ph*r.getWidth()),r.getY(),r.getBottom());
 // Original vector mascot: hinged jaw, teeth and waveform. No external artwork.
 float chew=reduced?0:jlimit(0.f,1.f,in*1.8f)*(1-mod)*18;Path head;head.startNewSubPath(710,130);head.lineTo(913,119);head.lineTo(965,162);head.lineTo(941,213);head.lineTo(708,205);head.closeSubPath();g.setColour(red);g.fillPath(head);g.setColour(ink);g.strokePath(head,PathStrokeType(5));Path jaw;jaw.startNewSubPath(713,210+chew);jaw.lineTo(943,216+chew);jaw.lineTo(918,267);jaw.lineTo(740,259);jaw.closeSubPath();g.setColour(acid);g.fillPath(jaw);g.setColour(ink);g.strokePath(jaw,PathStrokeType(5));
 for(int i=0;i<6;++i){Path tooth;float x=730.f+i*32;tooth.startNewSubPath(x,194);tooth.lineTo(x+27,195);tooth.lineTo(x+12,218);tooth.closeSubPath();g.setColour(paper);g.fillPath(tooth);g.setColour(ink);g.strokePath(tooth,PathStrokeType(2));}g.setColour(ink);g.fillRect(765,151,25,20);g.fillRect(870,143,25,20);g.drawLine(756,141,801,150,6);g.drawLine(860,143,907,131,6);Path wave;for(int x=700;x<969;++x){float yy=224+chew*.5f+std::sin((x-700)*.18f)*(reduced?4:jmin(12.f,in*30))*std::sin((x-700)*.037f);if(x==700)wave.startNewSubPath(float(x),yy);else wave.lineTo(float(x),yy);}g.setColour(ink);g.strokePath(wave,PathStrokeType(2));if(!reduced&&in>.02f){g.drawLine(682,154,668,143,3);g.drawLine(685,170,664,168,3);}
 for(int j=0;j<2;++j){float value=j?out:in;float db=Decibels::gainToDecibels(value,-60.f);int y=818+j*38;g.setFont(Font(11,Font::bold));g.setColour(ink);g.drawText(j?"OUT":"IN",715,y,34,16,Justification::centredLeft);g.fillRect(754,y,135,14);g.setColour(db>=0?red:acid);g.fillRect(756,y+2,int(jlimit(0.f,1.f,(db+60)/66)*131),10);g.setColour(ink);g.drawText(String(db,1)+" dBFS",897,y,70,16,Justification::centredRight);}
 g.setFont(Font(8.5f,Font::bold));g.drawText("FORMANT / PITCH > FILTER > STUTTER > REVERB > FAKECHAIN",340,400,330,18,Justification::centred);for(int i=0;i<36;++i){g.fillRect(344+i*8,382,(i%3)+1,10);} }
};
AudioProcessorEditor* Processor::createEditor(){return new Editor(*this);}AudioProcessor* JUCE_CALLTYPE createPluginFilter(){return new Processor();}
