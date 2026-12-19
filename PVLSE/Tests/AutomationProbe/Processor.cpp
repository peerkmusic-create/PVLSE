#include <juce_audio_processors/juce_audio_processors.h>
#include "pluginterfaces/vst/ivsteditcontroller.h"
#include <cstdlib>
using namespace juce;
class Probe final:public AudioProcessor,private VST3ClientExtensions{
 struct Late:AudioParameterFloat {bool enabled=false;Late():AudioParameterFloat(ParameterID{"late",1},"Host slot",0.f,1.f,.25f){}bool isAutomatable()const override{return enabled;}String getName(int n)const override{return (enabled?String("Enabled cutoff"):String("Host slot")).substring(0,n);}};
 std::atomic<Steinberg::Vst::IComponentHandler*> handler{nullptr};
 const String exercise=SystemStats::getEnvironmentVariable("PVLSE_TEST_MASTERING_CASE",{});
 int prepareCalls=0;
 bool insidePrepare=false;
 VST3ClientExtensions* getVST3ClientExtensions() override {return this;}
 void setIComponentHandler(Steinberg::FUnknown* h) override {
     handler.store(static_cast<Steinberg::Vst::IComponentHandler*>(h));
 }
 AudioParameterFloat* gain;Late* late;
 public:
 Probe():AudioProcessor(BusesProperties().withInput("Input",AudioChannelSet::stereo(),true).withOutput("Output",AudioChannelSet::stereo(),true)){
  addParameter(gain=new AudioParameterFloat(ParameterID{"gain",1},"Gain",0.f,1.f,.5f));addParameter(late=new Late);
  for(int i=0;i<80;i++)addParameter(new AudioParameterFloat(ParameterID{"slot"+String(i),1},"Slot "+String(i),0.f,1.f,.5f));
 }
 const String getName()const override{return "PVLSE Automation Probe";}bool acceptsMidi()const override{return false;}bool producesMidi()const override{return false;}double getTailLengthSeconds()const override{return 0;}
 int getNumPrograms()override{return 2;}int getCurrentProgram()override{return late->enabled?1:0;}
 void setCurrentProgram(int n)override{late->enabled=n==1;updateHostDisplay(ChangeDetails().withParameterInfoChanged(true));}
 const String getProgramName(int n)override{return n==1?"Host automation enabled":"Initial";}void changeProgramName(int,const String&)override{}
 void prepareToPlay(double,int)override{
  if(exercise=="stall")Thread::sleep(30000);
  if(exercise=="exit")std::_Exit(47);
  if(exercise!="restart")return;
  if(insidePrepare||++prepareCalls>4)std::_Exit(48);
  ScopedValueSetter<bool> guard(insidePrepare,true);
  if(auto* h=handler.load()){
   auto trace=SystemStats::getEnvironmentVariable("PVLSE_TEST_MASTERING_TRACE",{});
   if(trace.isNotEmpty())File(trace).appendText("restart requested\n");
   h->restartComponent(Steinberg::Vst::kIoChanged|Steinberg::Vst::kLatencyChanged);
  }
 }void releaseResources()override{}
 void processBlock(AudioBuffer<float>& b,MidiBuffer&)override{for(int ch=0;ch<b.getNumChannels();++ch)FloatVectorOperations::fill(b.getWritePointer(ch),gain->get()*.1f,b.getNumSamples());}
 bool hasEditor()const override{return SystemStats::getEnvironmentVariable("PVLSE_QA_MIXER","")=="1";}
 struct Editor:AudioProcessorEditor{Slider slider;Probe& owner;Editor(Probe& p):AudioProcessorEditor(p),owner(p){slider.setRange(0,1);slider.setValue(p.gain->get());slider.onDragStart=[this]{owner.gain->beginChangeGesture();};slider.onDragEnd=[this]{owner.gain->endChangeGesture();};slider.onValueChange=[this]{owner.gain->setValueNotifyingHost(float(slider.getValue()));};addAndMakeVisible(slider);setSize(420,100);}void resized()override{slider.setBounds(getLocalBounds().reduced(20));}};
 AudioProcessorEditor* createEditor()override{return hasEditor()?new Editor(*this):nullptr;}
 void getStateInformation(MemoryBlock& b)override{MemoryOutputStream o(b,false);o.writeFloat(gain->get());o.writeFloat(late->get());o.writeBool(late->enabled);}
 void setStateInformation(const void* d,int n)override{MemoryInputStream i(d,size_t(n),false);gain->setValueNotifyingHost(i.readFloat());late->setValueNotifyingHost(i.readFloat());late->enabled=i.readBool();updateHostDisplay(ChangeDetails().withParameterInfoChanged(true));}
};
AudioProcessor* JUCE_CALLTYPE createPluginFilter(){return new Probe;}
