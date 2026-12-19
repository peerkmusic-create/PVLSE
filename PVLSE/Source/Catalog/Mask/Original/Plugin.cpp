#include <juce_audio_processors/juce_audio_processors.h>
#include "Analysis.h"
#include <atomic>
class Processor;
class Editor : public juce::AudioProcessorEditor, private juce::Timer {
public:
 explicit Editor(Processor&);
 void paint(juce::Graphics&) override;
 void resized() override;
private:
 void timerCallback() override { repaint(); }
 Processor& p;
 juce::ComboBox monitor;
 juce::Slider band;
 juce::TextButton peakButton{"SELECCIONAR PICO"};
 juce::Label monitorLabel, bandLabel;
 std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> modeAttachment;
 std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> bandAttachment;
};
class Processor : public juce::AudioProcessor {
public:
 juce::AudioProcessorValueTreeState state;
 mask::Bank mainBank, sideBank;
 std::array<std::atomic<float>,mask::bands> mainPower{},sidePower{};
 std::atomic<bool> sideEnabled{false};
 juce::SmoothedValue<float> mainMix, sideMix, dryMix;
 Processor():AudioProcessor(BusesProperties().withInput("Principal",juce::AudioChannelSet::stereo(),true).withInput("Sidechain",juce::AudioChannelSet::stereo(),true).withOutput("Salida",juce::AudioChannelSet::stereo(),true)),
 state(*this,nullptr,"MASK",{
 std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{"monitor",1},"Escucha",juce::StringArray{"Original","Banda principal","Banda sidechain"},0),
 std::make_unique<juce::AudioParameterInt>(juce::ParameterID{"band",1},"Banda",0,mask::bands-1,5)}) {for(int i=0;i<mask::bands;++i){mainPower[i].store(0);sidePower[i].store(0);}}
 const juce::String getName() const override {return "PEERK MASK";}
 bool acceptsMidi() const override{return false;} bool producesMidi() const override{return false;}
 double getTailLengthSeconds() const override{return 0;}
 int getNumPrograms() override{return 1;} int getCurrentProgram() override{return 0;}
 void setCurrentProgram(int) override{} const juce::String getProgramName(int) override{return {};}
 void changeProgramName(int,const juce::String&) override{}
 bool isBusesLayoutSupported(const BusesLayout& l) const override {
  auto m=l.getMainInputChannelSet();auto s=l.getChannelSet(true,1);
  return (m==juce::AudioChannelSet::mono()||m==juce::AudioChannelSet::stereo())&&m==l.getMainOutputChannelSet()&&(s.isDisabled()||s==juce::AudioChannelSet::mono()||s==juce::AudioChannelSet::stereo());
 }
 void prepareToPlay(double sr,int) override {mainBank.setup(sr);sideBank.setup(sr);for(auto* v:{&mainMix,&sideMix,&dryMix})v->reset(sr,.025);mainMix.setCurrentAndTargetValue(0);sideMix.setCurrentAndTargetValue(0);dryMix.setCurrentAndTargetValue(1);}
 void releaseResources() override{}
 void processBlock(juce::AudioBuffer<float>& buffer,juce::MidiBuffer&) override {
  juce::ScopedNoDenormals noDenormals;
  auto main=getBusBuffer(buffer,true,0);auto side=getBusBuffer(buffer,true,1);
  bool hasSide=side.getNumChannels()>0;sideEnabled.store(hasSide);
  int mode=int(state.getRawParameterValue("monitor")->load()), selected=int(state.getRawParameterValue("band")->load());
  dryMix.setTargetValue(mode==0?1.f:0.f);mainMix.setTargetValue(mode==1?1.f:0.f);sideMix.setTargetValue(mode==2?1.f:0.f);
  for(int n=0;n<buffer.getNumSamples();++n){
   float l=main.getSample(0,n),r=main.getSample(main.getNumChannels()-1,n);
   float sl=hasSide?side.getSample(0,n):0.f,sr=hasSide?side.getSample(side.getNumChannels()-1,n):0.f;
   auto a=mainBank.tick(l,r,selected),b=sideBank.tick(sl,sr,selected);
   float d=dryMix.getNextValue(),ma=mainMix.getNextValue(),sc=sideMix.getNextValue();
   main.setSample(0,n,d*l+ma*a[0]+sc*b[0]);if(main.getNumChannels()>1)main.setSample(1,n,d*r+ma*a[1]+sc*b[1]);
  }
  for(int i=0;i<mask::bands;++i){mainPower[i].store(mainBank.power[i],std::memory_order_relaxed);sidePower[i].store(sideBank.power[i],std::memory_order_relaxed);}
 }
 bool hasEditor() const override{return true;} juce::AudioProcessorEditor* createEditor() override{return new Editor(*this);}
 void getStateInformation(juce::MemoryBlock& b) override {auto xml=state.copyState().createXml();copyXmlToBinary(*xml,b);}
 void setStateInformation(const void* data,int size) override {if(auto xml=getXmlFromBinary(data,size))if(xml->hasTagName("MASK"))state.replaceState(juce::ValueTree::fromXml(*xml));}
};
Editor::Editor(Processor& proc):AudioProcessorEditor(proc),p(proc){
 setSize(900,580);
 monitor.addItemList({"ORIGINAL / SIN PROCESAR","ESCUCHAR BANDA PRINCIPAL","ESCUCHAR BANDA SIDECHAIN"},1);
 addAndMakeVisible(monitor);monitorLabel.setText("01 / ESCUCHA",juce::dontSendNotification);addAndMakeVisible(monitorLabel);
 band.setSliderStyle(juce::Slider::LinearHorizontal);band.setTextBoxStyle(juce::Slider::TextBoxRight,false,95,28);
 band.textFromValueFunction=[](double v){return juce::String(mask::frequency(int(v)),0)+" Hz";};
 addAndMakeVisible(band);bandLabel.setText("02 / BANDA",juce::dontSendNotification);addAndMakeVisible(bandLabel);
 addAndMakeVisible(peakButton);peakButton.onClick=[this]{int best=0;float value=0;for(int i=0;i<mask::bands;++i){float v=mask::overlap(p.mainPower[i].load(),p.sidePower[i].load());if(v>value){value=v;best=i;}}band.setValue(best,juce::sendNotificationSync);};
 for(auto* c:{static_cast<juce::Component*>(&monitor),static_cast<juce::Component*>(&band)})c->setColour(juce::ComboBox::backgroundColourId,juce::Colour(0xff242424));
 band.setColour(juce::Slider::thumbColourId,juce::Colour(0xffd7ff36));
 modeAttachment=std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(p.state,"monitor",monitor);
 bandAttachment=std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(p.state,"band",band);
 startTimerHz(25);
}
void Editor::resized(){monitorLabel.setBounds(28,420,360,24);monitor.setBounds(28,450,390,36);bandLabel.setBounds(450,420,180,24);peakButton.setBounds(687,414,183,30);band.setBounds(450,450,420,36);}
void Editor::paint(juce::Graphics& g){
 g.fillAll(juce::Colour(0xff101010));g.setColour(juce::Colours::white);g.setFont(juce::Font(34.f,juce::Font::bold));g.drawText("PEERK / MASK",28,18,500,48,juce::Justification::left);
 g.setFont(juce::Font(12.f));g.setColour(juce::Colour(0xffd7ff36));g.drawText("SPECTRAL OVERLAP / 001 / ALPHA 0.1.0",510,30,360,24,juce::Justification::right);
 std::array<float,mask::bands>a{},b{};int best=0;float score=0,am=0,bm=0;
 for(int i=0;i<mask::bands;++i){a[i]=p.mainPower[i].load();b[i]=p.sidePower[i].load();am=std::max(am,a[i]);bm=std::max(bm,b[i]);float s=mask::overlap(a[i],b[i]);if(s>score){score=s;best=i;}}
 juce::String status;
 if(!p.sideEnabled.load()||mask::db(bm)<-65)status="SIN SENAL SIDECHAIN / Envia la segunda pista al sidechain.";
 else if(mask::db(am)<-65)status="SIN SENAL PRINCIPAL / Reproduce la pista que quieres analizar.";
 else if(mask::db(score)<-65)status="SIN SOLAPAMIENTO DESTACADO / Dentro del rango analizado.";
 else status="MAYOR ENERGIA COMPARTIDA / "+juce::String(mask::frequency(best),0)+" Hz / Escucha antes de corregir.";
 g.setColour(juce::Colours::white);g.setFont(juce::Font(15.f));g.drawText(status,28,82,844,38,juce::Justification::left);
 const float top=150,bottom=365,width=33;
 for(int db=-60;db<=0;db+=20){float y=bottom+(db+72)/72.f*(top-bottom);g.setColour(juce::Colour(0xff303030));g.drawHorizontalLine(int(y),28,870);}
 for(int i=0;i<mask::bands;++i){float x=46+i*width;float ha=juce::jlimit(0.f,1.f,(mask::db(a[i])+72)/72)*215;float hb=juce::jlimit(0.f,1.f,(mask::db(b[i])+72)/72)*215;
  if(i==int(band.getValue())){g.setColour(juce::Colour(0xff303522));g.fillRect(x-3,top,32.f,215.f);}
  g.setColour(juce::Colour(0xffd7ff36));g.fillRect(x,bottom-ha,11.f,ha);g.setColour(juce::Colour(0xffeeeeee));g.fillRect(x+12,bottom-hb,11.f,hb);
  if(i%3==0){g.setColour(juce::Colours::grey);g.setFont(juce::Font(11.f));g.drawText(juce::String(mask::frequency(i),0),int(x)-8,374,48,20,juce::Justification::centred);}
 }
 g.setFont(juce::Font(12.f));g.setColour(juce::Colour(0xffd7ff36));g.drawText("PRINCIPAL",28,120,110,20,juce::Justification::left);g.setColour(juce::Colours::white);g.drawText("SIDECHAIN",150,120,110,20,juce::Justification::left);
 g.setColour(juce::Colours::grey);g.drawText("35 Hz - 8 kHz / 24 bandas / dBFS por banda / Sin normalizacion automatica",28,505,844,24,juce::Justification::left);
 g.drawText("El solapamiento espectral no demuestra enmascaramiento perceptivo. Monitor de banda: sin compensacion de volumen.",28,535,844,24,juce::Justification::left);
}
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter(){return new Processor();}
