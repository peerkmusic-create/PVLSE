#include <juce_audio_processors/juce_audio_processors.h>
#include "Engine.h"
#include <complex>
using namespace juce;
using namespace rack;
class Racks final : public AudioProcessor {
public:
 static AudioProcessorValueTreeState::ParameterLayout layout(){
  AudioProcessorValueTreeState::ParameterLayout v;
  for(int i=0;i<Count;++i){const auto& s=spec[i];ParameterID id{s.id,i==MasterGain?2:1};
   if(i>=EqOff&&i<=Compare)v.add(std::make_unique<AudioParameterBool>(id,s.name,false));
   else {
    NormalisableRange<float> range(s.lo,s.hi,.01f);
    if(i==MasterGain)range.setSkewForCentre(0.f);
    v.add(std::make_unique<AudioParameterFloat>(id,s.name,range,s.initial,AudioParameterFloatAttributes().withLabel(s.unit)));
   }
  }return v;
 }
 AudioProcessorValueTreeState state{*this,nullptr,"PeerkRacks",layout()};
 Engine dsp;std::array<std::atomic<float>*,Count> params{};
 std::atomic<float> meter[2]{{0},{0}},held[2]{{0},{0}},reduction{1};
 std::atomic<bool> clip{false},clearMeters{false};
 int holdRemaining[2]{};
 Racks():AudioProcessor(BusesProperties().withInput("Input",AudioChannelSet::stereo(),true).withOutput("Output",AudioChannelSet::stereo(),true)){
  for(int i=0;i<Count;++i)params[i]=state.getRawParameterValue(spec[i].id);
 }
 const String getName()const override{return "Peerk Racks";}
 bool isBusesLayoutSupported(const BusesLayout& b)const override{
  auto o=b.getMainOutputChannelSet();return o==b.getMainInputChannelSet()&&(o==AudioChannelSet::stereo()||o==AudioChannelSet::mono());}
 void prepareToPlay(double rate,int)override{
  dsp.prepare(rate);setLatencySamples(int(dsp.delay.size()));for(int i=0;i<Count;++i)dsp.sm[i]=params[i]->load();
  resetMeters();reduction.store(1,std::memory_order_relaxed);
 }
 void releaseResources()override{}
 void resetMeters(){
  for(int c=0;c<2;++c){holdRemaining[c]=0;held[c].store(0,std::memory_order_relaxed);meter[c].store(0,std::memory_order_relaxed);}
  clip.store(false,std::memory_order_relaxed);
 }
 void run(AudioBuffer<float>& buffer,bool hostBypassed){
  if(buffer.getNumChannels()==0||buffer.getNumSamples()==0||dsp.delay.empty())return;
  ScopedNoDenormals guard;Values v;for(int i=0;i<Count;++i)v[i]=params[i]->load();
  if(clearMeters.exchange(false,std::memory_order_relaxed))resetMeters();
  const bool stereo=buffer.getNumChannels()>1;auto* left=buffer.getWritePointer(0);auto* right=stereo?buffer.getWritePointer(1):left;
  float peaks[2]{},minGain=1.f;
  for(int i=0;i<buffer.getNumSamples();++i){
   double l=left[i],r=right[i]; dsp.tick(l,r,v,stereo);
   if(hostBypassed){l=dsp.dryOutL;r=dsp.dryOutR;}
   else minGain=std::min(minGain,float(dsp.limiterGain));
   left[i]=float(l); if(stereo)right[i]=float(r);
   peaks[0]=std::max(peaks[0],float(std::abs(l)));
   peaks[1]=std::max(peaks[1],float(std::abs(stereo?r:l)));
  }
  const float decay=float(std::exp(-buffer.getNumSamples()/(.4*dsp.rate)));
  const float prevReduction=reduction.load(std::memory_order_relaxed);
  reduction.store(hostBypassed?1.f:std::min(minGain,1.f-(1.f-prevReduction)*decay),std::memory_order_relaxed);
  if(std::max(peaks[0],peaks[1])>=1.f)clip.store(true,std::memory_order_relaxed);
  for(int c=0;c<2;++c){
   const float peak=std::max(peaks[c],meter[c].load(std::memory_order_relaxed)*decay);
   meter[c].store(peak,std::memory_order_relaxed);
   const float old=held[c].load(std::memory_order_relaxed);
   holdRemaining[c]=std::max(0,holdRemaining[c]-buffer.getNumSamples());
   if(peaks[c]>0.f&&peaks[c]>=old)holdRemaining[c]=int(dsp.rate*1.2);
   held[c].store(holdRemaining[c]>0?std::max(old,peaks[c]):std::max(peak,old*decay),std::memory_order_relaxed);
  }
 }
 void processBlock(AudioBuffer<float>& buffer,MidiBuffer&)override{run(buffer,false);}
 void processBlockBypassed(AudioBuffer<float>& buffer,MidiBuffer&)override{run(buffer,true);}
 bool acceptsMidi()const override{return false;}bool producesMidi()const override{return false;}bool isMidiEffect()const override{return false;}
 double getTailLengthSeconds()const override{return 0;}int getNumPrograms()override{return 1;}int getCurrentProgram()override{return 0;}
 void setCurrentProgram(int)override{}const String getProgramName(int)override{return {};}void changeProgramName(int,const String&)override{}
 void getStateInformation(MemoryBlock& dest)override{if(auto xml=state.copyState().createXml())copyXmlToBinary(*xml,dest);}
 void setStateInformation(const void* data,int size)override{
  if(auto x=getXmlFromBinary(data,size))if(x->hasTagName(state.state.getType())){
   auto restored=ValueTree::fromXml(*x);
   if(!restored.getChildWithProperty("id",spec[MasterGain].id).isValid()){
    ValueTree master("PARAM");master.setProperty("id",spec[MasterGain].id,nullptr);
    master.setProperty("value",spec[MasterGain].initial,nullptr);restored.appendChild(master,nullptr);
   }
   state.replaceState(restored);
  }
 }
 bool hasEditor()const override{return true;}AudioProcessorEditor* createEditor()override;
};
#include "Editor.h"
AudioProcessorEditor* Racks::createEditor(){return new Panel(*this);}
AudioProcessor* JUCE_CALLTYPE createPluginFilter(){return new Racks;}
